/* Pure C11: game ID derivation and path validation (STORAGE.md). No filesystem calls,
   so the portable launcher can link it without the persistence sources. */
#include "pf_storage.h"
#include "storage_internal.h"
#include <stdio.h>
#include <string.h>

int pf_storage_valid_utf8(const unsigned char *s,size_t n){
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
int pf_storage_valid_relative(const char *path,size_t length){
    size_t start=0;
    if(!path||!length||length>PF_STORAGE_MAX_RELATIVE||path[0]=='/'
       ||!pf_storage_valid_utf8((const unsigned char *)path,length))return 0;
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
    if(!valid_root_id(rom_root_id)||system_id>=PF_STORAGE_SYSTEM_COUNT
       ||!pf_storage_valid_relative(path,length))
        return PF_STORAGE_INVALID;
    n=snprintf(out,capacity,"game:v1:%s:%u:%.*s",rom_root_id,(unsigned)system_id,(int)length,path);
    if(n<0||(size_t)n>=capacity){out[0]='\0';return PF_STORAGE_INVALID;}
    return PF_STORAGE_OK;
}
