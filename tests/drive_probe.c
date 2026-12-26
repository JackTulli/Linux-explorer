#include "w2k.h"
#include <stdio.h>
int main(void)
{
    W2kDrive drives[64];int n=w2k_fs_drives_all(drives,64);
    if(w2k_drive_map_error()[0]) {fprintf(stderr,"%s\n",w2k_drive_map_error());return 1;}
    for(int i=0;i<n;i++) printf("%c: kind=%d mounted=%d device=%s id=%s path=%s label=%s\n",drives[i].letter,
        drives[i].kind,drives[i].mounted,drives[i].dev,drives[i].id,drives[i].path,drives[i].label);
    return 0;
}
