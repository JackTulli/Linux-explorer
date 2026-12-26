#include "w2kui.h"
#include "drive_text.h"
#include <stdio.h>
#include <string.h>

int w2k_no_disk_dialog(W2kWin *over,char letter)
{
    char text[256];snprintf(text,sizeof text,DRIVE_NO_DISK_TEXT,letter);
    return w2k_msgbox(over,DRIVE_NO_DISK_TITLE,text,MB_CANCELTRYCONTINUE|MB_ICONERROR);
}

typedef struct {
    W2kCombo *combo;
    W2kRect ok,cancel;
    int focus,down;
} LetterChoice;
static void choice_paint(W2kWin *w,Drawable d)
{
    LetterChoice *c=w->user;
    w2k_text(d,F_UI,12,16,DRIVE_LETTER_LABEL,C_TEXT);
    w2k_combo_draw(d,c->combo);
    w2k_draw_pushbutton(d,&c->ok,"OK",(c->focus==1?BS_FOCUS:0)|BS_DEFAULT|(c->down==1?BS_PRESSED:0));
    w2k_draw_pushbutton(d,&c->cancel,"Cancel",(c->focus==2?BS_FOCUS:0)|(c->down==2?BS_PRESSED:0));
}
static int choice_event(W2kWin *w,XEvent *e)
{
    LetterChoice *c=w->user;
    if(e->type==ButtonPress) {
        if(w2k_rect_hit(&c->combo->r,e->xbutton.x,e->xbutton.y)) {c->focus=0;w2k_combo_press(c->combo,&e->xbutton);}
        else if(w2k_rect_hit(&c->ok,e->xbutton.x,e->xbutton.y)) c->down=c->focus=1;
        else if(w2k_rect_hit(&c->cancel,e->xbutton.x,e->xbutton.y)) c->down=c->focus=2;
    } else if(e->type==ButtonRelease) {
        if(c->down==1 && w2k_rect_hit(&c->ok,e->xbutton.x,e->xbutton.y)) w2k_win_close(w,ID_OK);
        if(c->down==2 && w2k_rect_hit(&c->cancel,e->xbutton.x,e->xbutton.y)) w2k_win_close(w,ID_CANCEL);
        c->down=0;
    } else if(e->type==KeyPress) {
        KeySym key=XLookupKeysym(&e->xkey,0);
        if(key==XK_Escape) w2k_win_close(w,ID_CANCEL);
        else if(key==XK_Tab) c->focus=(c->focus+1)%3;
        else if(key==XK_Return || key==XK_KP_Enter) w2k_win_close(w,c->focus==2?ID_CANCEL:ID_OK);
        else if(!c->focus) {
            if(key==XK_Down || key==XK_Right) c->combo->sel=(c->combo->sel+1)%c->combo->n;
            else if(key==XK_Up || key==XK_Left) c->combo->sel=(c->combo->sel+c->combo->n-1)%c->combo->n;
            else if(key==XK_Home) c->combo->sel=0;
            else if(key==XK_End) c->combo->sel=c->combo->n-1;
            else if((key>=XK_a && key<=XK_z)||(key>=XK_A && key<=XK_Z)) {
                char letter=(char)(key>='a'?key-'a'+'A':key);
                for(int i=0;i<c->combo->n;i++) if(c->combo->items[i][0]==letter) c->combo->sel=i;
            }
        }
    } else return 0;
    c->combo->focused=!c->focus;w2k_win_dirty(w);return 1;
}
static void dialog_frame(W2kWin *w)
{
    Atom type=w2k.a_net_wm_wt_dialog;
    XChangeProperty(w2k.dpy,w->win,w2k.a_net_wm_window_type,XA_ATOM,32,
                    PropModeReplace,(unsigned char *)&type,1);
}
static char choose_letter(W2kWin *over,const char *dev,char current)
{
    LetterChoice c={0}; c.combo=w2k_combo_new(0);c.combo->r=(W2kRect){260,12,64,23};c.combo->focused=1;
    W2kDrive drives[64];int n=w2k_fs_drives_all(drives,64);
    for(char letter='A';letter<='Z';letter++) {
        int used=0;
        for(int i=0;i<n;i++) if(drives[i].letter==letter && strcmp(drives[i].dev,dev) &&
            (!drives[i].id[0] || strcmp(drives[i].id,dev))) used=1;
        if((!used || letter==current) && w2k_drive_map_available(dev,letter)) {
            char text[3]={letter,':',0};w2k_combo_add(c.combo,text);
            if(letter==current) c.combo->sel=c.combo->n-1;
        }
    }
    if(!c.combo->n) {w2k_combo_free(c.combo);return 0;}
    c.ok=(W2kRect){166,58,75,23};c.cancel=(W2kRect){249,58,75,23};
    W2kWin *w=w2k_win_new("Change Drive Letter", "w2kdialog",336,94,0);
    w->user=&c;w->paint=choice_paint;w->event=choice_event;dialog_frame(w);
    XSetTransientForHint(w2k.dpy,w->win,over->win);w2k_win_center(w,over);
    int result=w2k_win_modal(w);
    char letter=result==ID_OK?w2k_combo_text(c.combo)[0]:0;
    w2k_combo_free(c.combo);return letter;
}
typedef struct {
    W2kList *list;
    W2kRect buttons[4];
    char dev[512],name[256];char letter;
    int down,focus,changed;
} LetterDialog;
static void letter_reload(LetterDialog *g)
{
    g->letter=0;W2kDrive drives[64];int n=w2k_fs_drives_all(drives,64);
    for(int i=0;i<n;i++) if(!strcmp(drives[i].dev,g->dev) ||
        (drives[i].id[0] && !strcmp(drives[i].id,g->dev))) g->letter=drives[i].letter;
    w2k_list_clear(g->list);
    if(g->letter) {char text[4]={g->letter,':','\\',0};int row=w2k_list_add(g->list,ICO_DRIVE_HDD,NULL);w2k_list_set(g->list,row,0,text);g->list->sel=0;}
}
static int letter_enabled(LetterDialog *g,int i)
{ return i==3 || (i==0?!g->letter:!!g->letter); }
static void letters_paint(W2kWin *w,Drawable d)
{
    LetterDialog *g=w->user;
    w2k_text(d,F_UI,12,12,"Access this drive using the following drive letter:",C_TEXT);
    w2k_text(d,F_UI,12,34,g->name,C_TEXT);
    w2k_list_draw(d,g->list);
    const char *names[]={"Add...","Change...","Remove","Close"};
    for(int i=0;i<4;i++) w2k_draw_pushbutton(d,&g->buttons[i],names[i],
        (letter_enabled(g,i)?0:BS_DISABLED)|(g->down==i?BS_PRESSED:0)|(g->focus==i?BS_FOCUS:0));
}
static void letter_action(W2kWin *w,int action)
{
    LetterDialog *g=w->user;
    if(!letter_enabled(g,action)) return;
    if(action==3) {w2k_win_close(w,ID_OK);return;}
    char letter=action==2?0:choose_letter(w,g->dev,g->letter);
    if(action!=2 && !letter) return;
    if(action==2 && w2k_msgbox(w,DRIVE_LETTER_TITLE,"Remove the drive letter? The medium will not be changed.",MB_YESNO|MB_ICONQUESTION)!=ID_YES) return;
    char err[512];
    if(!w2k_drive_map_set(g->dev,letter,err,sizeof err)) w2k_msgbox(w,DRIVE_LETTER_TITLE,err,MB_OK|MB_ICONERROR);
    else {g->changed=1;letter_reload(g);}
    w2k_win_dirty(w);
}
static int letters_event(W2kWin *w,XEvent *e)
{
    LetterDialog *g=w->user;
    if(e->type==ButtonPress) {
        for(int i=0;i<4;i++) if(letter_enabled(g,i)&&w2k_rect_hit(&g->buttons[i],e->xbutton.x,e->xbutton.y)) g->down=g->focus=i;
        if(w2k_rect_hit(&g->list->r,e->xbutton.x,e->xbutton.y)) w2k_list_press(g->list,&e->xbutton);
    } else if(e->type==ButtonRelease) {
        int down=g->down;g->down=-1;
        if(down>=0 && w2k_rect_hit(&g->buttons[down],e->xbutton.x,e->xbutton.y)) letter_action(w,down);
    } else if(e->type==KeyPress) {
        KeySym key=XLookupKeysym(&e->xkey,0);
        if(key==XK_Escape) w2k_win_close(w,ID_CANCEL);
        else if(key==XK_Tab) {do {g->focus=(g->focus+1)%4;}while(!letter_enabled(g,g->focus));}
        else if(key==XK_Return || key==XK_KP_Enter || key==XK_space) letter_action(w,g->focus);
    } else return 0;
    w2k_win_dirty(w);return 1;
}
int w2k_drive_letter_dialog(W2kWin *over,const char *dev,const char *name)
{
    LetterDialog g={.down=-1,.focus=3};
    snprintf(g.dev,sizeof g.dev,"%s",dev);snprintf(g.name,sizeof g.name,"%s",name);
    g.list=w2k_list_new(LV_REPORT);g.list->r=(W2kRect){12,58,376,82};
    w2k_list_add_col(g.list,"Drive letter",355,0);
    for(int i=0;i<4;i++) g.buttons[i]=(W2kRect){12+i*97,158,85,23};
    W2kWin *w=w2k_win_new(DRIVE_LETTER_TITLE,"w2kdialog",400,195,0);
    w->user=&g;w->paint=letters_paint;w->event=letters_event;dialog_frame(w);
    w2k_scroll_bind(&g.list->vsb,w);letter_reload(&g);
    if(over) XSetTransientForHint(w2k.dpy,w->win,over->win);
    w2k_win_center(w,over);w2k_win_modal(w);w2k_list_free(g.list);
    return g.changed;
}
