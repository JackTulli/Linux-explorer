#include "w2kui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv)
{
    if(w2k_init("drive-dialog-test")<0) return 1;
    if(argc>1 && !strcmp(argv[1],"letters")) {
        W2kWin *parent=w2k_win_new("Test", "w2kdialog",100,50,0);
        const char *dev=argc>2?argv[2]:"/dev/disk/by-id/w2k-demo-floppy-missing";
        printf("changed=%d\n",w2k_drive_letter_dialog(parent,dev,"Floppy drive"));
    } else {
        int result=w2k_no_disk_dialog(NULL,'A');
        printf("result=%d expected-cancel=%d expected-retry=%d expected-continue=%d\n",result,ID_CANCEL,ID_TRYAGAIN,ID_CONTINUE);
    }
    return 0;
}
