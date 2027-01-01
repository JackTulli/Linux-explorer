#include "../wm/taskbar_flow.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    TaskbarFlow slots[64];
    int left[4]={166,67,0,0},right[4]={900,900,0,0};
    assert(taskbar_flow(2,left,right,4,160,3,slots)==4);
    for(int i=0;i<4;i++) assert(slots[i].row==0 && slots[i].w==160);
    assert(taskbar_flow(2,left,right,5,160,3,slots)==5);
    assert(slots[4].row==1 && slots[4].x==67 && slots[4].w==160);
    assert(taskbar_flow(2,left,right,9,160,3,slots)==9);
    for(int i=0;i<9;i++) assert(slots[i].w==160);
    assert(taskbar_flow(2,left,right,10,160,3,slots)==10);
    for(int i=0;i<10;i++) assert(slots[i].w<160 && slots[i].x>=67);
    int lower_left[4]={0,0,67,67},lower_right[4]={0,0,900,900};
    assert(taskbar_flow(4,lower_left,lower_right,6,160,3,slots)==6);
    assert(slots[0].row==2 && slots[4].row==2 && slots[5].row==3);
    int before_left[4]={67,67,67,0},before_right[4]={500,900,900,0};
    assert(taskbar_flow(3,before_left,before_right,8,160,3,slots)==8);
    assert(slots[0].x==67 && slots[1].row==0 && slots[2].row==1);
    for(int i=0;i<8;i++) assert(slots[i].x>=67 && slots[i].w==160);
    puts("PASS: fill before wrap, wrap before shrink, movable first row, task band before Quick Launch, reserved Start column");
    return 0;
}
