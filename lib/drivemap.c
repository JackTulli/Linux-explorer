/* Persistent display letters. Enumeration reads cached OS metadata only;
 * it must never open a block device or make an empty floppy seek. */
#include "w2k.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <limits.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAP_MAX 64
typedef struct { char name[80], device[512], label[128]; char letter;
                 int kind, visible; } DriveMap;
typedef struct { DriveMap maps[MAP_MAX]; int n; unsigned reserved; } Maps;
static char map_error[256];
const char *w2k_drive_map_error(void) { return map_error; }

static char *trim(char *s)
{
    while (isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n-1])) s[--n] = 0;
    return s;
}
static uid_t owner(void)
{
    if (geteuid()) return geteuid();
    const char *s = getenv("PKEXEC_UID");
    if (!s || !*s) s = getenv("SUDO_UID");
    if (s && *s) {
        char *end; unsigned long n = strtoul(s, &end, 10);
        if (!*end && n && n < 65534) return (uid_t)n;
    }
    return geteuid();
}
static int config_path(char *out, size_t n)
{
    const char *test = geteuid() ? getenv("W2K_DRIVES_CONFIG") : NULL;
    if (test && *test) { snprintf(out, n, "%s", test); return 1; }
    struct passwd *pw = getpwuid(owner());
    if (!pw || !pw->pw_dir[0]) { errno = ENOENT; return 0; }
    snprintf(out, n, "%s/.w2k/drives.conf", pw->pw_dir);
    return 1;
}
unsigned long w2k_drive_map_stamp(void)
{
    char path[PATH_MAX];struct stat st;unsigned long stamp=0;
    if(!config_path(path,sizeof path)) return 0;
    if(!stat(path,&st)) stamp=(unsigned long)st.st_ino^(unsigned long)st.st_mtim.tv_sec^(unsigned long)st.st_mtim.tv_nsec^(unsigned long)st.st_size;
    if(!stat("/etc/linux2000/drives.conf",&st)) stamp^=(unsigned long)st.st_ino^(unsigned long)st.st_mtim.tv_sec^(unsigned long)st.st_mtim.tv_nsec;
    return stamp;
}
static void canonical(const char *dev, char *out, size_t n)
{
    char real[PATH_MAX];
    const char *source = realpath(dev, real) ? real : dev;
    if (!n) return;
    size_t len = strlen(source);
    if (len >= n) len = n - 1;
    memcpy(out, source, len); out[len] = 0;
}
static void disk_of(const char *dev, char *out, size_t n)
{
    canonical(dev, out, n);
    if (strncmp(out, "/dev/", 5)) return;
    char sys[PATH_MAX], resolved[PATH_MAX];
    const char *base = strrchr(out, '/');
    snprintf(sys, sizeof sys, "/sys/class/block/%s/partition", base+1);
    if (access(sys, F_OK)) return;
    snprintf(sys, sizeof sys, "/sys/class/block/%s", base+1);
    if (!realpath(sys, resolved)) return;
    char *slash = strrchr(resolved, '/');
    if (!slash) return;
    *slash = 0; slash = strrchr(resolved, '/');
    if (slash) snprintf(out, n, "/dev/%s", slash+1);
}
int w2k_drive_same_disk(const char *a, const char *b)
{
    char x[512], y[512];
    disk_of(a,x,sizeof x); disk_of(b,y,sizeof y);
    return *x && !strcmp(x,y);
}
static int matches(const DriveMap *m, const char *dev)
{
    char a[512], b[512];
    canonical(m->device,a,sizeof a); canonical(dev,b,sizeof b);
    return !strcmp(a,b) || (m->kind != W2K_DRIVE_VOLUME && w2k_drive_same_disk(a,b));
}
static int read_maps(Maps *m, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        if (errno == ENOENT) return 1;
        snprintf(map_error,sizeof map_error,"Cannot read drive configuration: %s",strerror(errno));
        return 0;
    }
    char line[1200]; DriveMap *cur = NULL; int general = 0, ok = 1, ln = 0;
    while (fgets(line,sizeof line,f)) {
        ln++;
        if (!strchr(line,'\n') && !feof(f)) { ok=0; break; }
        char *s=trim(line);
        if (!*s || *s=='#' || *s==';') continue;
        if (*s=='[') {
            char *end=strchr(s,']');
            if (!end || *trim(end+1)) { ok=0; break; }
            *end=0; general=!strcmp(s+1,"general"); cur=NULL;
            if (!general) {
                if (strncmp(s+1,"drive.",6) || strlen(s+1)>=sizeof m->maps[0].name) { ok=0; break; }
                for(int i=0;i<m->n;i++) if(!strcmp(m->maps[i].name,s+1)) cur=&m->maps[i];
                if(!cur) {
                    if(m->n==MAP_MAX) { ok=0;break; }
                    cur=&m->maps[m->n++]; memset(cur,0,sizeof *cur); cur->visible=1;
                    snprintf(cur->name,sizeof cur->name,"%s",s+1);
                }
            }
            continue;
        }
        char *eq=strchr(s,'='); if(!eq) { ok=0; break; }
        *eq=0; char *key=trim(s), *value=trim(eq+1);
        if(general) {
            if(!strcmp(key,"version") && strcmp(value,"1")) { ok=0; break; }
            if(!strcmp(key,"reserved_letters")) {
                m->reserved=1u<<('C'-'A');
                for(char *p=value;*p;p++) {
                    int c=toupper((unsigned char)*p);
                    if(c>='A'&&c<='Z') m->reserved|=1u<<(c-'A');
                }
            }
        } else if(cur) {
            if(!strcmp(key,"device_id") || !strcmp(key,"device_path")) {
                if(strncmp(value,"/dev/",5) || strlen(value)>=sizeof cur->device || strpbrk(value,"\r\n")) {ok=0;break;}
                snprintf(cur->device,sizeof cur->device,"%s",value);
            } else if(!strcmp(key,"letter")) {
                if(!strcmp(value,"none")) cur->letter=0;
                else if(strlen(value)==1 && toupper((unsigned char)*value)>='A' && toupper((unsigned char)*value)<='Z') cur->letter=(char)toupper((unsigned char)*value);
                else {ok=0;break;}
            } else if(!strcmp(key,"kind")) {
                if(!strcmp(value,"floppy")) cur->kind=W2K_DRIVE_FLOPPY;
                else if(!strcmp(value,"zip")) cur->kind=W2K_DRIVE_ZIP;
                else if(!strcmp(value,"volume")) cur->kind=W2K_DRIVE_VOLUME;
                else {ok=0;break;}
            } else if(!strcmp(key,"label")) snprintf(cur->label,sizeof cur->label,"%s",value);
            else if(!strcmp(key,"visible_when_empty")) {
                if(strcmp(value,"true") && strcmp(value,"false")) {ok=0;break;}
                cur->visible=!strcmp(value,"true");
            }
        } else { ok=0; break; }
    }
    if(ferror(f)) ok=0;
    fclose(f);
    if(!ok) snprintf(map_error,sizeof map_error,"Invalid drive configuration: %s, line %d",path,ln);
    return ok;
}
static int load_maps(Maps *m)
{
    memset(m,0,sizeof *m); m->reserved=(1u<<1)|(1u<<2); map_error[0]=0;
    char path[PATH_MAX]; if(!config_path(path,sizeof path)) return 0;
    if(!(geteuid() && getenv("W2K_DRIVES_CONFIG")) && !read_maps(m,"/etc/linux2000/drives.conf")) return 0;
    if(!read_maps(m,path)) return 0;
    unsigned used=1u<<2;
    for(int i=0;i<m->n;i++) {
        DriveMap *a=&m->maps[i];
        if(!a->device[0]) {snprintf(map_error,sizeof map_error,"Missing device in [%s].",a->name);return 0;}
        if(a->letter) {
            unsigned bit=1u<<(a->letter-'A');
            if(used&bit) {snprintf(map_error,sizeof map_error,"Drive letter %c: is already in use.",a->letter);return 0;}
            used|=bit;
        }
        for(int j=0;j<i;j++) if(matches(a,m->maps[j].device)) {
            snprintf(map_error,sizeof map_error,"The same device is configured more than once.");return 0;
        }
    }
    return 1;
}
static int is_system_disk(const char *dev)
{
    FILE *f=fopen("/proc/mounts","r"); if(!f) return 0;
    char line[1600], source[512], mount[512]; int yes=0;
    while(fgets(line,sizeof line,f))
        if(sscanf(line,"%511s %511s",source,mount)==2 && !strcmp(mount,"/") && !strncmp(source,"/dev/",5)) {
            yes=w2k_drive_same_disk(source,dev); break;
        }
    fclose(f); return yes;
}
static int by_letter(const void *a,const void *b)
{ return ((const W2kDrive*)a)->letter-((const W2kDrive*)b)->letter; }
int w2k_drive_map_apply(W2kDrive *out,int n,int max,int include_empty)
{
    Maps m; if(!load_maps(&m)) return n;
    W2kDrive result[MAP_MAX]; int taken[MAP_MAX]={0}, count=0;
    if(max>MAP_MAX) max=MAP_MAX;
    if(n>MAP_MAX) n=MAP_MAX;
    unsigned used=m.reserved;
    for(int k=0;k<m.n;k++) if(m.maps[k].letter) used|=1u<<(m.maps[k].letter-'A');
    for(int k=0;k<m.n && count<max;k++) {
        DriveMap *map=&m.maps[k]; int best=-1;
        if(is_system_disk(map->device)) continue;
        for(int i=0;i<n;i++) if(matches(map,out[i].dev)) {
            taken[i]=1;
            char base[512];canonical(map->device,base,sizeof base);
            if(best<0 || (!out[best].mounted && out[i].mounted) ||
               (!out[best].mounted && map->kind==W2K_DRIVE_ZIP && !strcmp(out[best].dev,base) && strcmp(out[i].dev,base))) best=i;
        }
        if(!map->letter) continue;
        if((best<0 || !out[best].mounted) && (!include_empty || !map->visible)) continue;
        W2kDrive *d=&result[count++]; memset(d,0,sizeof *d);
        if(best>=0) *d=out[best];
        snprintf(d->id,sizeof d->id,"%s",map->device);
        disk_of(map->device,d->disk,sizeof d->disk);
        if(best<0 || map->kind==W2K_DRIVE_FLOPPY) canonical(map->device,d->dev,sizeof d->dev);
        d->letter=map->letter; d->kind=map->kind;
        if(map->kind) {d->removable=1;d->ejectable=1;}
        if(map->label[0]) snprintf(d->label,sizeof d->label,"%s",map->label);
        else if(map->kind==W2K_DRIVE_FLOPPY) snprintf(d->label,sizeof d->label,"3½ Floppy");
        else if(map->kind==W2K_DRIVE_ZIP) snprintf(d->label,sizeof d->label,"ZIP Drive");
        else if(!d->label[0]) snprintf(d->label,sizeof d->label,"Removable Disk");
    }
    for(int i=0;i<n && count<max;i++) {
        if(taken[i] || is_system_disk(out[i].dev)) continue;
        int parent=0;
        for(int j=0;j<n;j++) if(i!=j && w2k_drive_same_disk(out[i].dev,out[j].dev)) {
            char disk[128];disk_of(out[i].dev,disk,sizeof disk);
            if(!strcmp(disk,out[i].dev) && strcmp(disk,out[j].dev)) parent=1;
        }
        if(parent) continue;
        int letter='D';while(letter<='Z' && (used&(1u<<(letter-'A')))) letter++;
        if(letter>'Z') break;
        result[count]=out[i];result[count].letter=(char)letter;
        if(!result[count].disk[0]) disk_of(result[count].dev,result[count].disk,sizeof result[count].disk);
        used|=1u<<(letter-'A');count++;
    }
    qsort(result,count,sizeof result[0],by_letter);
    memcpy(out,result,(size_t)count*sizeof *out);return count;
}
static void stable_device(const char *dev,char *out,size_t n)
{
    const char *dirs[]={"/dev/disk/by-id","/dev/disk/by-path"};
    char real[512]; canonical(dev,real,sizeof real);
    for(int k=0;k<2;k++) {
        struct dirent **entries=NULL;int num=scandir(dirs[k],&entries,NULL,alphasort);
        for(int i=0;i<num;i++) {
            char path[PATH_MAX],resolved[512];
            snprintf(path,sizeof path,"%s/%s",dirs[k],entries[i]->d_name);
            canonical(path,resolved,sizeof resolved);
            if(!out[0] && !strcmp(real,resolved)) snprintf(out,n,"%.*s",(int)n-1,path);
            free(entries[i]);
        }
        free(entries);if(out[0]) return;
    }
    snprintf(out,n,"%s",dev);
}
static int save_maps(const Maps *m,const char *path)
{
    char parent[PATH_MAX],tmp[PATH_MAX];snprintf(parent,sizeof parent,"%s",path);
    char *slash=strrchr(parent,'/');if(!slash) return EINVAL;*slash=0;
    if(mkdir(parent,0700) && errno!=EEXIST) return errno;
    if(snprintf(tmp,sizeof tmp,"%s.tmp-XXXXXX",path)>=(int)sizeof tmp) return ENAMETOOLONG;
    int fd=mkstemp(tmp);if(fd<0) return errno;
    FILE *f=fdopen(fd,"w");if(!f) {int e=errno;close(fd);unlink(tmp);return e;}
    fprintf(f,"; Linux 2000 drive display letters. Media contents are not changed.\n[general]\nversion = 1\nreserved_letters = ");
    int comma=0;for(int c='A';c<='Z';c++) if(m->reserved&(1u<<(c-'A'))) {fprintf(f,"%s%c",comma?",":"",c);comma=1;}
    fprintf(f,"\n");
    for(int i=0;i<m->n;i++) {
        const DriveMap *d=&m->maps[i];char letter[2]={d->letter,0};
        fprintf(f,"\n[%s]\ndevice_id = %s\nletter = %s\nkind = %s\nvisible_when_empty = %s\n",d->name,d->device,
                d->letter?letter:"none",d->kind==W2K_DRIVE_FLOPPY?"floppy":d->kind==W2K_DRIVE_ZIP?"zip":"volume",d->visible?"true":"false");
        if(d->label[0]) fprintf(f,"label = %s\n",d->label);
    }
    int error=0;
    if(fflush(f) || fsync(fd)) error=errno?errno:EIO;
    if(fclose(f) && !error) error=errno;
    if(!error && rename(tmp,path)) error=errno;
    if(error) unlink(tmp);
    return error;
}
int w2k_drive_map_available(const char *dev,char letter)
{
    Maps m;if(letter<'A'||letter>'Z'||letter=='C'||!load_maps(&m)) return 0;
    for(int i=0;i<m.n;i++) if(m.maps[i].letter==letter && !matches(&m.maps[i],dev)) return 0;
    return 1;
}
int w2k_drive_map_set(const char *dev,char letter,char *err,int errn)
{
    Maps m; char path[PATH_MAX];
    letter=(char)toupper((unsigned char)letter);
    if(letter && (letter<'A'||letter>'Z'||letter=='C')) {snprintf(err,errn,"This drive letter is not available.");return 0;}
    if(is_system_disk(dev)) {snprintf(err,errn,"The system drive keeps its current letter.");return 0;}
    if(!load_maps(&m) || !config_path(path,sizeof path)) {snprintf(err,errn,"%s",map_error[0]?map_error:strerror(errno));return 0;}
    int idx=-1;
    for(int i=0;i<m.n;i++) if(matches(&m.maps[i],dev)) idx=i;
    for(int i=0;i<m.n;i++) if(i!=idx && letter && m.maps[i].letter==letter) {snprintf(err,errn,"Drive letter %c: is already assigned.",letter);return 0;}
    if(idx<0) {
        if(m.n==MAP_MAX) {snprintf(err,errn,"Too many configured drives.");return 0;}
        idx=m.n++;memset(&m.maps[idx],0,sizeof m.maps[idx]);m.maps[idx].visible=1;
        for(int seq=1;;seq++) {
            int collision=0;snprintf(m.maps[idx].name,sizeof m.maps[idx].name,"drive.user%d",seq);
            for(int j=0;j<idx;j++) if(!strcmp(m.maps[j].name,m.maps[idx].name)) collision=1;
            if(!collision) break;
        }
        stable_device(dev,m.maps[idx].device,sizeof m.maps[idx].device);
    }
    m.maps[idx].letter=letter;
    int error=0;uid_t uid=owner();
    if(geteuid()==0 && uid) {
        struct passwd *pw=getpwuid(uid);if(!pw) error=ENOENT;
        else {
            pid_t pid=fork();
            if(pid==0) {
                if(initgroups(pw->pw_name,pw->pw_gid)||setgid(pw->pw_gid)||setuid(uid)) _exit(EACCES);
                _exit(save_maps(&m,path));
            }
            if(pid<0) error=errno;
            else {
                int status=0;pid_t done;
                do {done=waitpid(pid,&status,0);} while(done<0 && errno==EINTR);
                error=done<0?errno:(WIFEXITED(status)?WEXITSTATUS(status):EIO);
            }
        }
    } else error=save_maps(&m,path);
    if(error) {snprintf(err,errn,"%s",strerror(error));return 0;}
    if(errn) err[0]=0;
    return 1;
}
