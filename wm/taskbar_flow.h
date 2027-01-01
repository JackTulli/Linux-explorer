/* Row-major task-button flow: use every available row before shrinking. */
#ifndef TASKBAR_FLOW_H
#define TASKBAR_FLOW_H

typedef struct { int x,row,w; } TaskbarFlow;
static int taskbar_flow_capacity(int rows,const int *left,const int *right,int width,int gap)
{
    int count=0;
    for(int row=0;row<rows;row++) {
        int room=right[row]-left[row];
        if(room>=width) count+=(room+gap)/(width+gap);
    }
    return count;
}
static int taskbar_flow(int rows,const int *left,const int *right,int count,
                        int normal,int gap,TaskbarFlow *out)
{
    int width=normal;
    if(count>taskbar_flow_capacity(rows,left,right,width,gap)) {
        int low=1,high=normal;
        while(low<high) {
            int mid=(low+high+1)/2;
            if(taskbar_flow_capacity(rows,left,right,mid,gap)>=count) low=mid;
            else high=mid-1;
        }
        width=low;
    }
    int index=0;
    for(int row=0;row<rows && index<count;row++) {
        for(int x=left[row];x+width<=right[row] && index<count;x+=width+gap)
            out[index++]=(TaskbarFlow){x,row,width};
    }
    return index;
}
#endif
