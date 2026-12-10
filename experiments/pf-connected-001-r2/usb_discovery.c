#define _POSIX_C_SOURCE 200809L
#define _LARGEFILE64_SOURCE 1
#include "usb_discovery.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define ENTRY_CAP 128u
#define CANDIDATE_CAP 16u
#define NAME_CAP 64u
#define PATH_CAP 512u

/* Linux O32 readdir can fail with EOVERFLOW for large directory inode
 * numbers (including QEMU's host-backed fixtures). Use the large-inode
 * interface on Linux; the stock libc import must still pass deployment audit.
 * Other hosts retain the native POSIX directory interface. */
#if defined(__linux__)
typedef struct dirent64 pf_dirent;
#define pf_readdir readdir64
#else
typedef struct dirent pf_dirent;
#define pf_readdir readdir
#endif

static int path_join(char out[PATH_CAP],const char *root,const char *name,const char *tail){
    int n=snprintf(out,PATH_CAP,"%s/%s%s",root,name,tail);
    return n>=0&&(size_t)n<PATH_CAP;
}
static int read_id(const char *root,const char *name,const char *tail,char out[5]){
    char path[PATH_CAP],buf[16];
    if(!path_join(path,root,name,tail))return 0;
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    int ok=fgets(buf,sizeof buf,f)!=NULL;
    fclose(f);
    if(!ok||strlen(buf)<4)return 0;
    if(buf[4]!='\0'&&!(buf[4]=='\n'&&buf[5]=='\0'))return 0;
    for(unsigned i=0;i<4;i++){
        unsigned char c=(unsigned char)buf[i];
        if(c>='A'&&c<='F')c=(unsigned char)(c-'A'+'a');
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return 0;
        out[i]=(char)c;
    }
    out[4]='\0';return 1;
}
static int port_name(const char *name){
    return name[0]>='0'&&name[0]<='9';
}
static pf_usb_state acm_paths(const char *dev){
    DIR *d=opendir(dev);
    if(!d)return PF_USB_UNAVAILABLE;
    closedir(d);
    int partial=0;
    for(unsigned i=0;i<8;i++){
        char name[16],path[PATH_CAP];
        snprintf(name,sizeof name,"ttyACM%u",i);
        if(!path_join(path,dev,name,""))return PF_USB_UNKNOWN;
        if(access(path,F_OK)==0)return PF_USB_PRESENT;
        if(errno!=ENOENT&&errno!=ENOTDIR)partial=1;
    }
    return partial?PF_USB_UNKNOWN:PF_USB_ABSENT;
}
pf_usb_snapshot pf_usb_discover(const char *sys_usb,const char *dev){
    pf_usb_snapshot r={PF_USB_UNAVAILABLE,PF_USB_UNKNOWN,PF_USB_UNKNOWN,PF_USB_UNKNOWN};
    if(dev)r.acm_path=acm_paths(dev);
    if(!sys_usb)return r;
    DIR *d=opendir(sys_usb);
    if(!d)return r;
    char candidates[CANDIDATE_CAP][NAME_CAP];
    unsigned count=0,seen=0;
    int partial=0;
    for(;;){
        errno=0;
        pf_dirent *e=pf_readdir(d);
        if(!e){if(errno)partial=1;break;}
        if(++seen>ENTRY_CAP){partial=1;break;}
        const char *name=e->d_name;
        if(!port_name(name)||strchr(name,':'))continue;
        char vid[5],pid[5];
        if(!read_id(sys_usb,name,"/idVendor",vid)||!read_id(sys_usb,name,"/idProduct",pid)){
            partial=1;continue;
        }
        /* Shared Espressif USB Serial/JTAG VID/PID, not proof of chip identity. */
        if(strcmp(vid,"303a")||strcmp(pid,"1001"))continue;
        if(count==CANDIDATE_CAP||strlen(name)>=NAME_CAP){partial=1;continue;}
        memcpy(candidates[count++],name,strlen(name)+1);
    }
    r.inventory=partial?PF_USB_UNKNOWN:PF_USB_PRESENT;
    r.candidate=count?PF_USB_PRESENT:partial?PF_USB_UNKNOWN:PF_USB_ABSENT;
    if(!count){closedir(d);return r;}
    rewinddir(d);seen=0;
    int bound=0,interfaces=0,uncertain=partial;
    for(;;){
        errno=0;
        pf_dirent *e=pf_readdir(d);
        if(!e){if(errno)uncertain=1;break;}
        if(++seen>ENTRY_CAP){uncertain=1;break;}
        for(unsigned i=0;i<count;i++){
            size_t n=strlen(candidates[i]);
            if(strncmp(e->d_name,candidates[i],n)||e->d_name[n]!=':')continue;
            interfaces=1;
            char path[PATH_CAP],target[PATH_CAP];
            if(!path_join(path,sys_usb,e->d_name,"/driver")){uncertain=1;continue;}
            ssize_t len=readlink(path,target,sizeof target-1);
            if(len<0||len>=(ssize_t)(sizeof target-1)){uncertain=1;continue;}
            target[len]='\0';
            const char *last=strrchr(target,'/');
            if(!strcmp(last?last+1:target,"cdc_acm"))bound=1;
        }
    }
    closedir(d);
    r.cdc_binding=bound?PF_USB_PRESENT:interfaces&&!uncertain?PF_USB_ABSENT:PF_USB_UNKNOWN;
    return r;
}
