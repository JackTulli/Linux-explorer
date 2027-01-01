#!/usr/bin/env python3
# Starts its own Xvfb server and temporary HOME; never uses the current desktop.
import os,subprocess as sp,tempfile,time,signal,shlex
from pathlib import Path
repo=Path(__file__).resolve().parents[1]
probe=str(repo/'build/tests/taskbar_x11_probe')
def check_case(scale):
    profile=Path(tempfile.mkdtemp(prefix=f'w2k-taskbar-test-{scale}.',dir='/tmp'))
    (profile/'.w2k').mkdir();(profile/'runtime').mkdir(mode=0o700)
    marker=profile/'launched'
    (profile/'.w2k/pinned-taskbar').write_text(f'touch {shlex.quote(str(marker))}\tTest launch\ntrue\tSecond\ntrue\tThird\n')
    scheme=profile/'.w2k/scheme'
    scheme.write_text(f'Theme=classic\nUiScale={scale}\nTaskbarRows=1\nTaskbarEdge=bottom\nTaskbarQuickLaunch=1\nTaskbarQuickLaunchRow=-1\n')
    readfd,writefd=os.pipe()
    log=open(profile/'server.log','w')
    # Keep the server running when its last temporary probe disconnects.
    server=sp.Popen(['Xvfb','-displayfd',str(writefd),'-screen','0','1000x800x24','-nolisten','tcp','-noreset'],pass_fds=(writefd,),stdout=log,stderr=log)
    os.close(writefd)
    with os.fdopen(readfd) as ready:number=ready.readline().strip()
    assert number,'Xvfb did not start'
    display=':'+number
    env=os.environ.copy();env.update(DISPLAY=display,W2K_TASKBAR_TEST_DISPLAY=display,HOME=str(profile),XDG_CONFIG_HOME=str(profile/'config'),XDG_CACHE_HOME=str(profile/'cache'),XDG_RUNTIME_DIR=str(profile/'runtime'),W2K_SOUND_PLAYER='/bin/true',W2K_RESTARTED='1',W2K_UI_SCALE=str(scale))
    wm=clients=None
    def run(*args):return sp.check_output(args,env=env,text=True).strip()
    def mouse(x,y):run(probe,'motion',str(x),str(y))
    def key(*keys):run(probe,'key',*keys)
    def config():return dict(line.split('=',1) for line in scheme.read_text().splitlines() if '=' in line)
    def bar():
        for line in run(probe,'list').splitlines():
            v=list(map(int,line.split()))
            if v[5]==1 and v[6]==2 and ((v[3]==1000 and 20<=v[4]<=320) or(v[4]==800 and 40<=v[3]<=350)):
                return v[1:5]
        raise AssertionError('No taskbar')
    def wait_for(f):
        deadline=time.monotonic()+5
        while time.monotonic()<deadline:
            try:
                value=f()
                if value:return value
            except (AssertionError,sp.CalledProcessError):pass
            time.sleep(.05)
        raise AssertionError('Timeout: '+str(f))
    def drag(x,y,tx,ty,cancel=False):
        mouse(x,y);run(probe,'button','1','down');time.sleep(.06)
        mouse(tx,ty);time.sleep(.12)
        if cancel:key('Escape')
        run(probe,'button','1','up');time.sleep(.25)
    def savecheck(name):print(f'PASS {scale}%: {name}',flush=True)
    def startwm():
        wmlog=open(profile/'wm.log','a')
        return sp.Popen([str(repo/'bin/l2kwm')],env=env,stdout=wmlog,stderr=wmlog)
    px=lambda n:(n*scale+50)//100
    try:
        wm=startwm();wait_for(bar)
        clients=sp.Popen([probe,'clients','4',str(profile/'window-ids')],env=env)
        time.sleep(.25)
        x,y,w,h=bar();assert h==px(28),(scale,bar())
        edge=max(1,scale//100)
        top=px(6)-2*edge
        bottom=px(24)+2*edge-1
        def pixel(lx,py):return run(probe,'pixel',str(px(lx)),str(y+py))
        def check_task_padding(band_x,row):
            row_top=px(6+row*28)-2*edge
            for dx in (0,1,2):
                colour=pixel(band_x+dx,row_top)
                assert colour=='d4d0c8',('Task button touches its separator',scale,band_x+dx,row,colour,profile)
            assert pixel(band_x+5,row_top) in ('ffffff','808080'),'Task button is missing after the separator'
        assert pixel(26,top)=='ffffff','Start is not raised before opening'
        mouse(px(25),y+px(15));run(probe,'button','1','click')
        wait_for(lambda:pixel(26,top)=='808080')
        if scale==100:run(probe,'snap',str(profile/'start-open.ppm'))
        assert pixel(26,top+edge)=='404040','Start lacks its inner pressed shadow'
        assert pixel(26,bottom)=='ffffff','Start lacks its lower pressed highlight'
        assert pixel(26,bottom-edge)=='d4d0c8','Start lacks its inner lower edge'
        key('Escape');wait_for(lambda:pixel(26,top)=='ffffff')
        key('Super_L');wait_for(lambda:pixel(26,top)=='808080')
        key('Escape');wait_for(lambda:pixel(26,top)=='ffffff')
        savecheck('Start has a sunken edge while open and returns to raised after Escape')
        # Font hinting can move the Start column by one logical pixel.
        # Locate both grips in the rendered bar instead of fixing that column.
        def grip_band_x(low,high):
            strokes=((1,'ffffff'),(2,'808080'),(3,'d4d0c8'),(4,'ffffff'),(5,'808080'))
            for gx in range(low,high):
                if all(pixel(gx+dx,px(6))==colour for dx,colour in strokes):return gx+7
            raise AssertionError('No taskbar grip')
        toolbar_x=grip_band_x(50,70)
        task_band_x=grip_band_x(145,175)
        grip_x=toolbar_x-5
        # The task-band grip stays draggable; its trailing padding is empty.
        check_task_padding(task_band_x,0)
        savecheck('task buttons leave padding after the second Quick Launch separator')
        before=scheme.read_bytes()
        mouse(850,y+1);run(probe,'button','1','down');time.sleep(.05)
        mouse(850,y+1-px(28));time.sleep(.15)
        assert bar()[3]==px(56),bar()
        assert scheme.read_bytes()==before,'Saved during preview'
        run(probe,'button','1','up');time.sleep(.3)
        assert config()['TaskbarRows']=='2',config()
        assert tuple(map(int,run(probe,'workarea').split()))==(0,0,1000,800-px(56))
        savecheck('resize previews, saves on release, reserves correct work area')
        x,y,w,h=bar()
        ids=(profile/'window-ids').read_text().splitlines()
        # The second grip belongs to the task band, not Quick Launch.
        drag(px(task_band_x-4),y+px(12),px(task_band_x-4),y+px(40))
        assert config()['TaskbarTasksRow']=='1',config()
        assert config()['TaskbarQuickLaunchRow']=='-1',config()
        check_task_padding(toolbar_x,1)
        mouse(px(77),y+px(40));run(probe,'button','1','click')
        wait_for(lambda:run(probe,'active')==ids[0])
        savecheck('right-hand grip moves the task band to row two, including its click targets')
        # Add a third row and move the same band there.
        drag(850,y+1,850,y+1-px(28));x,y,w,h=bar()
        drag(px(grip_x),y+px(40),px(grip_x),y+px(68))
        assert config()['TaskbarTasksRow']=='2',config()
        check_task_padding(toolbar_x,2)
        savecheck('task band can start in an arbitrary available row')
        # Move the program band before Quick Launch in row zero.
        drag(px(grip_x),y+px(68),px(grip_x),y+px(12))
        assert config()['TaskbarTasksRow']=='0' and config()['TaskbarTasksOffset']=='0',config()
        assert int(config()['TaskbarQuickLaunchOffset'])>0,config()
        check_task_padding(toolbar_x,0)
        run(probe,'focus',ids[3]);time.sleep(.1)
        mouse(px(77),y+px(12));run(probe,'button','1','click')
        wait_for(lambda:run(probe,'active')==ids[0])
        for row in (1,2):
            assert run(probe,'pixel',str(px(10)),str(y+px(row*28+12)))=='d4d0c8'
        savecheck('tasks can precede Quick Launch; the full Start column stays empty')
        # Move Quick Launch back before the task band, independently.
        qx=toolbar_x+int(config()['TaskbarQuickLaunchOffset'])
        drag(px(qx-4),y+px(12),px(grip_x),y+px(12))
        assert config()['TaskbarQuickLaunchOffset']=='0',config()
        assert int(config()['TaskbarTasksOffset'])>0,config()
        assert not marker.exists(),'Moving a band launched a shortcut'
        savecheck('Quick Launch can be moved before the task band without launching an icon')
        # Move Quick Launch down; the program band stays in its own row.
        drag(px(grip_x),y+px(12),px(grip_x),y+px(40))
        assert config()['TaskbarQuickLaunchRow']=='1' and config()['TaskbarTasksRow']=='0'
        target=None
        for line in run(probe,'list').splitlines():
            v=list(map(int,line.split()))
            if v[1:5]==bar():target=str(v[0]);break
        assert target
        assert run(probe,'dnd',target,str(px(100)),str(y+px(40)))=='1'
        assert run(probe,'dnd',target,str(px(100)),str(y+px(12)))=='0'
        mouse(px(100),y+px(40));run(probe,'button','1','click');wait_for(marker.exists);marker.unlink()
        savecheck('independent Quick Launch movement, click targets and XDND row boundaries')
        # Put both bands back into row zero and move the task start left.
        drag(px(grip_x),y+px(40),px(grip_x),y+px(12))
        taskx=toolbar_x+int(config()['TaskbarTasksOffset'])
        drag(px(taskx-4),y+px(12),px(98),y+px(12))
        assert config().get('TaskbarQuickLaunchWidth','0')=='0',config()
        assert config()['TaskbarTasksRow']=='0'
        mouse(px(80),y+px(12));run(probe,'button','1','click');time.sleep(.1)
        key('Down','Down','Return');wait_for(marker.exists);marker.unlink()
        savecheck('moving the task-band boundary preserves Quick Launch overflow access')
        old=scheme.read_bytes();oldbar=bar()
        drag(850,y+1,850,y+1-px(28),True)
        assert bar()==oldbar,(bar(),oldbar)
        assert scheme.read_bytes()==old,'Escape saved changes'
        savecheck('Escape restores geometry and leaves saved settings unchanged')
        # Move the whole bar by its empty background.
        drag(850,y+px(40),500,1)
        assert config()['TaskbarEdge']=='top' and bar()[1]==0,(config(),bar())
        drag(850,px(40),1,400)
        assert config()['TaskbarEdge']=='left' and bar()[0]==0,(config(),bar())
        bx,by,bw,bh=bar()
        drag(bw-1,560,bw-1+px(24),560)
        assert config()['TaskbarRows']=='4',config()
        assert bar()[2]==px(136),bar()
        drag(px(30),560,999,400)
        assert config()['TaskbarEdge']=='right' and bar()[0]==1000-bar()[2],bar()
        bx,by,bw,bh=bar()
        drag(bx+px(30),560,500,799)
        assert config()['TaskbarEdge']=='bottom' and bar()[1]==800-bar()[3],bar()
        savecheck('move to all four edges and resize a vertical taskbar')
        before=config()
        wm.terminate();wm.wait(timeout=5);wm=startwm();wait_for(bar)
        assert config()['TaskbarEdge']==before['TaskbarEdge']
        assert config()['TaskbarQuickLaunchRow']==before['TaskbarQuickLaunchRow']
        assert bar()[3]==px(28)*int(before['TaskbarRows']),bar()
        savecheck('layout survives a WM restart')
        run(probe,'snap',str(profile/'finished.ppm'))
        print('PROFILE',profile,flush=True)
    finally:
        for p in (clients,wm,server):
            if p is not None and p.poll() is None:
                p.terminate()
                try:p.wait(timeout=5)
                except sp.TimeoutExpired:p.kill();p.wait()
        log.close()
for scale in (100,150,200):check_case(scale)
