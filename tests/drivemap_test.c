#include "w2k.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *floppy="/dev/disk/by-id/w2k-test-floppy-missing";
static const char *zip="/dev/disk/by-id/w2k-test-zip-missing";
static void fixture(const char *path,int visible)
{
    FILE *f=fopen(path,"w");assert(f);
    fprintf(f,"[general]\nversion=1\nreserved_letters=B,C\n"
              "[drive.floppy]\ndevice_id=%s\nletter=A\nkind=floppy\nvisible_when_empty=%s\n"
              "[drive.zip]\ndevice_id=%s\nletter=Z\nkind=zip\n",
            floppy,visible?"true":"false",zip);
    assert(!fclose(f));
}
int main(void)
{
    if(!geteuid()) {fputs("Run drivemap_test as an unprivileged user.\n",stderr);return 77;}

    char dir[]="/tmp/w2k-drive-map-test.XXXXXX";assert(mkdtemp(dir));
    char path[512];snprintf(path,sizeof path,"%s/drives.conf",dir);
    assert(!setenv("W2K_DRIVES_CONFIG",path,1));
    fixture(path,1);
    W2kDrive d[8]={0};int n=w2k_drive_map_apply(d,0,8,1);
    assert(n==2 && d[0].letter=='A' && d[1].letter=='Z');
    assert(d[0].kind==W2K_DRIVE_FLOPPY && !d[0].mounted && !d[0].path[0]);
    assert(w2k_drive_map_apply(d,0,8,0)==0);
    fixture(path,0);
    memset(d,0,sizeof d);strcpy(d[0].dev,floppy);
    n=w2k_drive_map_apply(d,1,8,1);assert(n==1 && d[0].letter=='Z');
    memset(d,0,sizeof d);strcpy(d[0].dev,floppy);d[0].mounted=1;
    strcpy(d[0].path,"/mnt/w2k-test-floppy");
    n=w2k_drive_map_apply(d,1,8,1);assert(n==2 && d[0].letter=='A' && d[0].mounted);
    n=w2k_drive_map_apply(d,1,8,0);assert(n==1 && d[0].letter=='A');
    fixture(path,1);
    char err[512];
    assert(w2k_drive_map_set(floppy,'F',err,sizeof err));
    memset(d,0,sizeof d);n=w2k_drive_map_apply(d,0,8,1);
    assert(n==2 && d[0].letter=='F' && d[1].letter=='Z');
    assert(!w2k_drive_map_set(floppy,'Z',err,sizeof err));
    assert(!w2k_drive_map_set(floppy,'C',err,sizeof err));
    assert(w2k_drive_map_available(floppy,'F'));
    assert(!w2k_drive_map_available(floppy,'Z'));
    assert(w2k_drive_map_set(floppy,0,err,sizeof err));
    n=w2k_drive_map_apply(d,0,8,1);assert(n==1 && d[0].letter=='Z');
    assert(w2k_drive_map_set(floppy,'B',err,sizeof err));
    memset(d,0,sizeof d);strcpy(d[0].dev,"/dev/w2k-generic-device-missing");
    n=w2k_drive_map_apply(d,1,8,1);assert(n==3);
    assert(d[0].letter=='B' && d[1].letter=='D' && d[2].letter=='Z');
    assert(w2k_drive_map_apply(d,0,1,1)==1);
    FILE *f=fopen(path,"a");assert(f);fprintf(f,"\n[drive.duplicate]\ndevice_id=/dev/w2k-other-missing\nletter=Z\n");fclose(f);
    n=w2k_drive_map_apply(d,0,8,1);assert(n==0 && w2k_drive_map_error()[0]);
    assert(!w2k_drive_map_set(zip,'Y',err,sizeof err));
    unlink(path);rmdir(dir);
    puts("PASS: empty-device visibility policy, mounted-only enumeration, persistent remapping, duplicate rejection, C: protection, removal, reserved letters, bounded enumeration, invalid-config rejection");
    return 0;
}
