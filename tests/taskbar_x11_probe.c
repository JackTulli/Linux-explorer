/* Used only by the isolated taskbar GUI tests. Refuse an unmarked display. */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/extensions/XTest.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <unistd.h>
int main(int argc,char **argv)
{
    const char *display=getenv("DISPLAY"),*guard=getenv("W2K_TASKBAR_TEST_DISPLAY");
    if(!display || !guard || strcmp(display,guard)) return 2;
    Display *d=XOpenDisplay(NULL);if(!d) return 3;
    Window root=DefaultRootWindow(d);
    if(argc>3 && !strcmp(argv[1],"motion")) {
        XTestFakeMotionEvent(d,-1,atoi(argv[2]),atoi(argv[3]),0);XSync(d,False);
    } else if(argc>3 && !strcmp(argv[1],"button")) {
        int button=atoi(argv[2]);
        if(!strcmp(argv[3],"click")) {
            XTestFakeButtonEvent(d,button,True,0);XTestFakeButtonEvent(d,button,False,30);
        } else XTestFakeButtonEvent(d,button,!strcmp(argv[3],"down"),0);
        XSync(d,False);
    } else if(argc>2 && !strcmp(argv[1],"key")) {
        for(int i=2;i<argc;i++) {
            KeyCode code=XKeysymToKeycode(d,XStringToKeysym(argv[i]));
            XTestFakeKeyEvent(d,code,True,0);XTestFakeKeyEvent(d,code,False,30);
        }
        XSync(d,False);
    } else if(argc>1 && !strcmp(argv[1],"clients")) {
        int count=argc>2?atoi(argv[2]):4;
        FILE *ids=argc>3?fopen(argv[3],"w"):NULL;
        for(int i=0;i<count;i++) {
            Window w=XCreateSimpleWindow(d,root,120+i*30,100+i*30,300,150,0,0,0xffffff);
            char name[32];snprintf(name,sizeof name,"Taskbar test %d",i+1);
            XStoreName(d,w,name);XMapWindow(d,w);
            if(ids) fprintf(ids,"%lu\n",w);
        }
        if(ids) fclose(ids);
        XFlush(d);
        for(;;) {XEvent event;XNextEvent(d,&event);}
    } else if(argc>4 && !strcmp(argv[1],"dnd")) {
        Window target=strtoul(argv[2],NULL,10);
        Window source=XCreateSimpleWindow(d,root,0,0,1,1,0,0,0);
        Atom enter=XInternAtom(d,"XdndEnter",False),position=XInternAtom(d,"XdndPosition",False);
        Atom status=XInternAtom(d,"XdndStatus",False),leave=XInternAtom(d,"XdndLeave",False);
        Atom uri=XInternAtom(d,"text/uri-list",False),copy=XInternAtom(d,"XdndActionCopy",False);
        XEvent e={0};e.xclient.type=ClientMessage;e.xclient.display=d;e.xclient.window=target;e.xclient.format=32;
        e.xclient.message_type=enter;e.xclient.data.l[0]=source;e.xclient.data.l[1]=5L<<24;e.xclient.data.l[2]=uri;
        XSendEvent(d,target,False,NoEventMask,&e);
        e.xclient.message_type=position;e.xclient.data.l[1]=0;
        e.xclient.data.l[2]=((unsigned long)atoi(argv[3])<<16)|(atoi(argv[4])&0xffff);
        e.xclient.data.l[3]=CurrentTime;e.xclient.data.l[4]=copy;
        XSendEvent(d,target,False,NoEventMask,&e);XFlush(d);
        int accepted=-1;
        for(int tries=0;tries<30 && accepted<0;tries++) {
            while(XPending(d)) {XEvent reply;XNextEvent(d,&reply);
                if(reply.type==ClientMessage && reply.xclient.message_type==status) accepted=!!(reply.xclient.data.l[1]&1);
            }
            if(accepted<0) {fd_set fds;FD_ZERO(&fds);FD_SET(ConnectionNumber(d),&fds);struct timeval timeout={0,100000};select(ConnectionNumber(d)+1,&fds,NULL,NULL,&timeout);}
        }
        e.xclient.message_type=leave;XSendEvent(d,target,False,NoEventMask,&e);XFlush(d);
        printf("%d\n",accepted);
    } else if(argc>2 && !strcmp(argv[1],"focus")) {
        XEvent e={0};e.xclient.type=ClientMessage;e.xclient.display=d;
        e.xclient.window=strtoul(argv[2],NULL,10);e.xclient.format=32;
        e.xclient.message_type=XInternAtom(d,"_NET_ACTIVE_WINDOW",False);
        e.xclient.data.l[0]=1;e.xclient.data.l[1]=CurrentTime;
        XSendEvent(d,root,False,SubstructureRedirectMask|SubstructureNotifyMask,&e);XSync(d,False);
    } else if(argc>1 && !strcmp(argv[1],"active")) {
        Atom type;int format;unsigned long count,left;unsigned char *data=NULL;
        XGetWindowProperty(d,root,XInternAtom(d,"_NET_ACTIVE_WINDOW",False),0,1,False,XA_WINDOW,&type,&format,&count,&left,&data);
        if(data && count==1 && format==32) printf("%lu\n",*(unsigned long *)data);
        if(data) XFree(data);
    } else if(argc>3 && !strcmp(argv[1],"pixel")) {
        XImage *image=XGetImage(d,root,atoi(argv[2]),atoi(argv[3]),1,1,AllPlanes,ZPixmap);
        if(image) {printf("%06lx\n",XGetPixel(image,0,0));XDestroyImage(image);}
    } else if(argc>1 && !strcmp(argv[1],"workarea")) {
        Atom type;int format;unsigned long count,left;unsigned char *data=NULL;
        XGetWindowProperty(d,root,XInternAtom(d,"_NET_WORKAREA",False),0,4,False,XA_CARDINAL,&type,&format,&count,&left,&data);
        if(data && count==4 && format==32) {unsigned long *v=(unsigned long *)data;printf("%lu %lu %lu %lu\n",v[0],v[1],v[2],v[3]);}
        if(data) XFree(data);
    } else if(argc>2 && !strcmp(argv[1],"snap")) {
        XWindowAttributes a;XGetWindowAttributes(d,root,&a);
        XImage *im=XGetImage(d,root,0,0,a.width,a.height,AllPlanes,ZPixmap);if(!im) return 4;
        FILE *f=fopen(argv[2],"wb");if(!f) return 5;
        fprintf(f,"P6\n%d %d\n255\n",a.width,a.height);
        for(int y=0;y<a.height;y++) for(int x=0;x<a.width;x++) {
            unsigned long p=XGetPixel(im,x,y);unsigned char rgb[3]={p>>16,p>>8,p};fwrite(rgb,1,3,f);
        }
        fclose(f);XDestroyImage(im);
    } else {
        Window parent,returned,*children=NULL;unsigned count;
        if(XQueryTree(d,root,&returned,&parent,&children,&count)) {
            for(unsigned i=0;i<count;i++) {
                XWindowAttributes a;if(XGetWindowAttributes(d,children[i],&a))
                    printf("%lu %d %d %d %d %d %d\n",children[i],a.x,a.y,a.width,a.height,a.override_redirect,a.map_state);
            }
            if(children) XFree(children);
        }
    }
    XCloseDisplay(d);return 0;
}
