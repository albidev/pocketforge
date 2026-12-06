#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "pf_storage.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static int valid_utf8(const unsigned char *s,size_t n){
    size_t i=0;
    while(i<n){
        unsigned c=s[i]; size_t len; uint32_t cp,min;
        if(c<0x80){i++;continue;}
        if(c>=0xc2&&c<=0xdf){len=2;cp=c&0x1f;min=0x80;}
        else if(c>=0xe0&&c<=0xef){len=3;cp=c&0x0f;min=0x800;}
        else if(c>=0xf0&&c<=0xf4){len=4;cp=c&0x07;min=0x10000;}
        else return 0;
        if(n-i<len)return 0;
        for(size_t j=1;j<len;j++){
            if((s[i+j]&0xc0)!=0x80)return 0;
            cp=(cp<<6)|(s[i+j]&0x3f);
        }
        if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return 0;
        i+=len;
    }
    return 1;
}
static int valid_relative(const char *path,size_t length){
    size_t start=0;
    if(!path||!length||length>PF_STORAGE_MAX_RELATIVE||path[0]=='/'||!valid_utf8((const unsigned char *)path,length))return 0;
    for(size_t i=0;i<=length;i++){
        if(i<length&&(path[i]=='\0'||path[i]=='\\'||path[i]==':'))return 0;
        if(i==length||path[i]=='/'){
            size_t segment=i-start;
            if(!segment||(segment==1&&path[start]=='.')
               ||(segment==2&&path[start]=='.'&&path[start+1]=='.'))return 0;
            start=i+1;
        }
    }
    return 1;
}
pf_storage_status pf_storage_game_id(uint32_t system_id,const char *path,size_t length,
                                      char *out,size_t capacity){
    int n;
    if(!out||!capacity)return PF_STORAGE_INVALID;
    out[0]='\0';
    if(system_id>=PF_STORAGE_SYSTEM_COUNT||!valid_relative(path,length))return PF_STORAGE_INVALID;
    n=snprintf(out,capacity,"game:v1:%u:%.*s",(unsigned)system_id,(int)length,path);
    if(n<0||(size_t)n>=capacity){out[0]='\0';return PF_STORAGE_INVALID;}
    return PF_STORAGE_OK;
}
pf_storage_status pf_storage_join(const char *root,const char *relative,size_t length,
                                  char *out,size_t capacity){
    char *canonical; size_t root_len; int n;
    if(!out||!capacity)return PF_STORAGE_INVALID;
    out[0]='\0';
    if(!root||!valid_relative(relative,length))return PF_STORAGE_INVALID;
    canonical=realpath(root,NULL);
    if(!canonical)return PF_STORAGE_IO;
    { struct stat st; if(stat(canonical,&st)||!S_ISDIR(st.st_mode)){free(canonical);return PF_STORAGE_IO;} }
    root_len=strlen(canonical);
    n=snprintf(out,capacity,"%s/%.*s",canonical,(int)length,relative);
    free(canonical);
    if(n<0||(size_t)n>=capacity){out[0]='\0';return PF_STORAGE_INVALID;}
    /* Reject every existing symlink component. A missing component terminates
       the walk: descendants cannot exist until that directory is created. */
    for(size_t i=root_len+1;i<=(size_t)n;i++){
        struct stat st;
        if(i<(size_t)n&&out[i]!='/')continue;
        char saved=out[i]; out[i]='\0';
        if(lstat(out,&st)==0){
            if(S_ISLNK(st.st_mode)){out[0]='\0';return PF_STORAGE_INVALID;}
            if(i<(size_t)n&&!S_ISDIR(st.st_mode)){out[0]='\0';return PF_STORAGE_INVALID;}
        }else if(errno==ENOENT){out[i]=saved;break;}
        else {out[0]='\0';return PF_STORAGE_IO;}
        out[i]=saved;
    }
    return PF_STORAGE_OK;
}
static int write_all(int fd,const unsigned char *data,size_t length){
    size_t done=0;
    while(done<length){
        ssize_t n=write(fd,data+done,length-done);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)return 0;
        done+=(size_t)n;
    }
    return 1;
}
pf_storage_status pf_storage_atomic_write(const char *target,const void *data,size_t length,
                                          pf_storage_fault fault){
    char temporary[PF_STORAGE_MAX_PATH],directory[PF_STORAGE_MAX_PATH];
    const char *slash; size_t directory_len; struct stat st; int fd=-1,dirfd=-1;
    if(!target||(!data&&length)||fault<PF_STORAGE_FAULT_NONE||fault>PF_STORAGE_FAULT_BEFORE_RENAME)
        return PF_STORAGE_INVALID;
    slash=strrchr(target,'/');
    if(!slash||slash==target||!slash[1])return PF_STORAGE_INVALID;
    directory_len=(size_t)(slash-target);
    if(directory_len>=sizeof directory)return PF_STORAGE_INVALID;
    memcpy(directory,target,directory_len);directory[directory_len]='\0';
    if(stat(directory,&st)||!S_ISDIR(st.st_mode))return PF_STORAGE_IO;
    if(!(st.st_mode&(S_IWUSR|S_IWGRP|S_IWOTH)))return PF_STORAGE_READ_ONLY;
    { int n=snprintf(temporary,sizeof temporary,"%.*s/.%s.pf-tmp-XXXXXX",(int)directory_len,directory,slash+1);
      if(n<0||(size_t)n>=sizeof temporary)return PF_STORAGE_INVALID; }
    fd=mkstemp(temporary);
    if(fd<0)return errno==EACCES?PF_STORAGE_READ_ONLY:PF_STORAGE_IO;
    if(!write_all(fd,(const unsigned char *)data,length)){
        close(fd);unlink(temporary);return PF_STORAGE_IO;
    }
    if(fault!=PF_STORAGE_FAULT_AFTER_TEMP_WRITE&&fsync(fd)){
        close(fd);unlink(temporary);return PF_STORAGE_IO;
    }
    if(close(fd)){unlink(temporary);return PF_STORAGE_IO;}
    fd=-1;
    if(fault==PF_STORAGE_FAULT_AFTER_TEMP_WRITE||fault==PF_STORAGE_FAULT_BEFORE_RENAME)
        return PF_STORAGE_INTERRUPTED;
    if(rename(temporary,target)){unlink(temporary);return PF_STORAGE_IO;}
    dirfd=open(directory,O_RDONLY);
    if(dirfd<0)return PF_STORAGE_IO;
    if(fsync(dirfd)){close(dirfd);return PF_STORAGE_IO;}
    if(close(dirfd))return PF_STORAGE_IO;
    return PF_STORAGE_OK;
}
