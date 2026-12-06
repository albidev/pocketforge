/* 64-bit off_t on 32-bit targets (MIPS): without it lstat/readdir fail with
   EOVERFLOW on files over 2 GiB and on 64-bit directory offsets. */
#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "pf_storage.h"
#include "storage_hooks.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static int open_dir_default(const char *path){ return open(path,O_RDONLY); }
static const pf_storage_ops default_ops={mkstemp,write,fsync,rename,open_dir_default};
static pf_storage_ops ops={mkstemp,write,fsync,rename,open_dir_default};
void pf_storage_set_ops(const pf_storage_ops *replacement){
    ops=replacement?*replacement:default_ops;
}
/* One errno policy for every stage; the Python mirror uses the same table. */
static pf_storage_status from_errno(int error){
    return error==EROFS||error==EACCES||error==EPERM?PF_STORAGE_READ_ONLY:PF_STORAGE_IO;
}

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
static int valid_root_id(const char *id){
    size_t n;
    if(!id)return 0;
    n=strlen(id);
    if(!n||n>PF_STORAGE_MAX_ROOT_ID)return 0;
    for(size_t i=0;i<n;i++){
        char c=id[i];
        int alnum=(c>='a'&&c<='z')||(c>='0'&&c<='9');
        if(!alnum&&(i==0||(c!='.'&&c!='_'&&c!='-')))return 0;
    }
    return 1;
}
pf_storage_status pf_storage_game_id(const char *rom_root_id,uint32_t system_id,const char *path,
                                      size_t length,char *out,size_t capacity){
    int n;
    if(!out||!capacity)return PF_STORAGE_INVALID;
    out[0]='\0';
    if(!valid_root_id(rom_root_id)||system_id>=PF_STORAGE_SYSTEM_COUNT||!valid_relative(path,length))
        return PF_STORAGE_INVALID;
    n=snprintf(out,capacity,"game:v1:%s:%u:%.*s",rom_root_id,(unsigned)system_id,(int)length,path);
    if(n<0||(size_t)n>=capacity){out[0]='\0';return PF_STORAGE_INVALID;}
    return PF_STORAGE_OK;
}
pf_storage_status pf_storage_join(const char *root,const char *relative,size_t length,
                                  char *out,size_t capacity){
    char *canonical; size_t root_len; int n; struct stat st;
    if(!out||!capacity)return PF_STORAGE_INVALID;
    out[0]='\0';
    if(!root||!*root||!valid_relative(relative,length))return PF_STORAGE_INVALID;
    canonical=realpath(root,NULL);
    if(!canonical)return PF_STORAGE_IO;
    if(stat(canonical,&st)||!S_ISDIR(st.st_mode)){free(canonical);return PF_STORAGE_IO;}
    root_len=strlen(canonical);
    if(root_len==1)root_len=0; /* root "/" joins as "/x", not "//x" */
    n=snprintf(out,capacity,"%.*s/%.*s",(int)root_len,canonical,(int)length,relative);
    free(canonical);
    if(n<0||(size_t)n>=capacity){out[0]='\0';return PF_STORAGE_INVALID;}
    /* Check every existing component. A missing component ends the walk: its
       descendants cannot exist until that directory is created. */
    for(size_t i=root_len+1;i<=(size_t)n;i++){
        int last=i==(size_t)n;
        if(!last&&out[i]!='/')continue;
        char saved=out[i]; out[i]='\0';
        if(lstat(out,&st)==0){
            int ok=!S_ISLNK(st.st_mode)&&(last?S_ISREG(st.st_mode)||S_ISDIR(st.st_mode):S_ISDIR(st.st_mode));
            if(!ok){out[0]='\0';return PF_STORAGE_INVALID;}
        }else if(errno==ENOENT){out[i]=saved;break;}
        else {out[0]='\0';return PF_STORAGE_IO;}
        out[i]=saved;
    }
    return PF_STORAGE_OK;
}
static int write_all(int fd,const unsigned char *data,size_t length){
    size_t done=0;
    while(done<length){
        ssize_t n=ops.write(fd,data+done,length-done);
        if(n<0&&errno==EINTR)continue;
        if(n<=0){if(!n)errno=EIO;return 0;}
        done+=(size_t)n;
    }
    return 1;
}
pf_storage_status pf_storage_atomic_write(const char *root,const char *relative,size_t relative_length,
                                          const void *data,size_t length,pf_storage_fault fault){
    char target[PF_STORAGE_MAX_PATH],directory[PF_STORAGE_MAX_PATH],temporary[PF_STORAGE_MAX_PATH];
    const char *slash; size_t directory_len; struct stat st; int fd,dirfd,error;
    pf_storage_status status;
    if((!data&&length)||fault<PF_STORAGE_FAULT_NONE||fault>PF_STORAGE_FAULT_BEFORE_RENAME)
        return PF_STORAGE_INVALID;
    status=pf_storage_join(root,relative,relative_length,target,sizeof target);
    if(status!=PF_STORAGE_OK)return status;
    if(lstat(target,&st)==0){ if(!S_ISREG(st.st_mode))return PF_STORAGE_INVALID; }
    else if(errno!=ENOENT)return from_errno(errno);
    slash=strrchr(target,'/');
    directory_len=(size_t)(slash-target);
    memcpy(directory,target,directory_len);
    directory[directory_len]='\0';
    if(!directory_len)strcpy(directory,"/");
    if(stat(directory,&st))return from_errno(errno);
    if(!S_ISDIR(st.st_mode))return PF_STORAGE_INVALID;
    /* Mode bits are checked first so that a read-only directory is reported the
       same way when running as root, which would bypass EACCES. */
    if(!(st.st_mode&(S_IWUSR|S_IWGRP|S_IWOTH)))return PF_STORAGE_READ_ONLY;
    /* Short name independent of the target, so that any valid basename fits NAME_MAX. */
    if(snprintf(temporary,sizeof temporary,"%.*s/.pf-tmp-XXXXXX",(int)directory_len,directory)>=(int)sizeof temporary)
        return PF_STORAGE_INVALID;
    fd=ops.mkstemp(temporary);
    if(fd<0)return from_errno(errno);
    if(!write_all(fd,(const unsigned char *)data,length)){
        error=errno; close(fd); unlink(temporary); return from_errno(error);
    }
    if(fault==PF_STORAGE_FAULT_AFTER_TEMP_WRITE){close(fd);return PF_STORAGE_INTERRUPTED;}
    if(ops.fsync(fd)){error=errno; close(fd); unlink(temporary); return from_errno(error);}
    if(close(fd)){error=errno; unlink(temporary); return from_errno(error);}
    if(fault==PF_STORAGE_FAULT_BEFORE_RENAME)return PF_STORAGE_INTERRUPTED;
    if(ops.rename(temporary,target)){error=errno; unlink(temporary); return from_errno(error);}
    /* Committed from here on: errors report lost durability, not lost data. */
    dirfd=ops.open_dir(directory);
    if(dirfd<0)return from_errno(errno);
    if(ops.fsync(dirfd)){error=errno; close(dirfd); return from_errno(error);}
    if(close(dirfd))return from_errno(errno);
    return PF_STORAGE_OK;
}
