#include "pf_catalog.h"
#include <string.h>
/* Records validated per chunk at open; keeps stack use at 512 + 1024 bytes. */
#define PF_VALIDATE_CHUNK 32u
static const char *const system_keys[PF_CATALOG_SYSTEM_COUNT]={
    "arcade","atari","gamegear","gb","gba","gbc","megadrive",
    "nes","ngpc","pce","ps1","sms","snes","wonderswan"};
static const char *const status_names[]={
    "ok","io","header","layout","record","order","offset","string","utf8","path","pool"};
static uint32_t le(const unsigned char *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
const char *pf_catalog_system_key(uint32_t system){
    return system<PF_CATALOG_SYSTEM_COUNT?system_keys[system]:NULL;
}
const char *pf_catalog_status_name(pf_catalog_status status){
    return (unsigned)status<sizeof status_names/sizeof status_names[0]?status_names[status]:"unknown";
}
void pf_catalog_close(pf_catalog *c){
    if(!c)return;
    if(c->file) fclose(c->file);
    memset(c,0,sizeof *c);
}
/* Strict UTF-8: rejects overlong forms, surrogates and code points above U+10FFFF. */
static int utf8_valid(const unsigned char *s,size_t n){
    size_t i=0;
    while(i<n){
        unsigned c=s[i]; size_t len; uint32_t cp,min;
        if(c<0x80){i++;continue;}
        if(c>=0xc2&&c<=0xdf){len=2;cp=c&0x1f;min=0x80;}
        else if(c>=0xe0&&c<=0xef){len=3;cp=c&0x0f;min=0x800;}
        else if(c>=0xf0&&c<=0xf4){len=4;cp=c&0x07;min=0x10000;}
        else return 0;
        if(n-i<len)return 0;
        for(size_t k=1;k<len;k++){
            if((s[i+k]&0xc0)!=0x80)return 0;
            cp=(cp<<6)|(s[i+k]&0x3f);
        }
        if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return 0;
        i+=len;
    }
    return 1;
}
/* Relative '/'-separated path: no empty, "." or ".." segment, no '\\' or ':'. */
static int path_valid(const unsigned char *s,size_t n){
    size_t start=0;
    for(size_t i=0;i<=n;i++){
        if(i<n&&(s[i]=='\\'||s[i]==':'))return 0;
        if(i==n||s[i]=='/'){
            size_t len=i-start;
            if(!len)return 0;
            if(s[start]=='.'&&(len==1||(len==2&&s[start+1]=='.')))return 0;
            start=i+1;
        }
    }
    return 1;
}
/* Reads one NUL-terminated string at the current position, bounded by the pool. */
static pf_catalog_status read_string(FILE *f,uint32_t remaining,unsigned char *buf,size_t *len){
    size_t limit=remaining<PF_CATALOG_MAX_STRING+1u?remaining:PF_CATALOG_MAX_STRING+1u;
    for(size_t i=0;i<limit;i++){
        int ch=fgetc(f);
        if(ch==EOF)return PF_CATALOG_ERR_IO;
        if(!ch){buf[i]=0;*len=i;return i?PF_CATALOG_OK:PF_CATALOG_ERR_STRING;}
        buf[i]=(unsigned char)ch;
    }
    return PF_CATALOG_ERR_STRING; /* unterminated within pool or longer than the limit */
}
/* Single streaming pass: ranges, (system, rank) order, canonical string layout,
 * UTF-8 and path safety, and full pool coverage. */
static pf_catalog_status validate(pf_catalog *c){
    unsigned char recs[PF_VALIDATE_CHUNK*PF_CATALOG_RECORD_SIZE];
    unsigned char str[PF_CATALOG_MAX_STRING+1u];
    uint32_t cursor=0,prev_system=0,prev_rank=0,n;
    for(uint32_t base=0;base<c->count;base+=n){
        n=c->count-base<PF_VALIDATE_CHUNK?c->count-base:PF_VALIDATE_CHUNK;
        if(fseek(c->file,(long)(PF_CATALOG_HEADER_SIZE+(uint64_t)PF_CATALOG_RECORD_SIZE*base),SEEK_SET)
           ||fread(recs,PF_CATALOG_RECORD_SIZE,n,c->file)!=n
           ||fseek(c->file,(long)((uint64_t)c->pool+cursor),SEEK_SET))return PF_CATALOG_ERR_IO;
        for(uint32_t j=0;j<n;j++){
            const unsigned char *r=recs+PF_CATALOG_RECORD_SIZE*j;
            uint32_t system=le(r),rank=le(r+4),offsets[2]={le(r+8),le(r+12)};
            if(system>=PF_CATALOG_SYSTEM_COUNT||rank>=PF_CATALOG_RANK_COUNT)return PF_CATALOG_ERR_RECORD;
            if(base+j&&(system<prev_system||(system==prev_system&&rank<prev_rank)))return PF_CATALOG_ERR_ORDER;
            prev_system=system;prev_rank=rank;
            for(int field=0;field<2;field++){
                size_t len=0; pf_catalog_status st;
                if(offsets[field]!=cursor)return PF_CATALOG_ERR_OFFSET;
                if((st=read_string(c->file,c->size-cursor,str,&len))!=PF_CATALOG_OK)return st;
                if(!utf8_valid(str,len))return PF_CATALOG_ERR_UTF8;
                if(field==1&&!path_valid(str,len))return PF_CATALOG_ERR_PATH;
                cursor+=(uint32_t)len+1u;
            }
        }
    }
    return cursor==c->size?PF_CATALOG_OK:PF_CATALOG_ERR_POOL;
}
pf_catalog_status pf_catalog_open_status(pf_catalog *c,const char *path){
    unsigned char h[PF_CATALOG_HEADER_SIZE]; long length; pf_catalog_status st;
    if(!c)return PF_CATALOG_ERR_IO;
    memset(c,0,sizeof *c);
    if(!path)return PF_CATALOG_ERR_IO;
    c->file=fopen(path,"rb");
    if(!c->file)return PF_CATALOG_ERR_IO;
    if(fread(h,1,sizeof h,c->file)!=sizeof h||memcmp(h,"PFC1",4)){st=PF_CATALOG_ERR_HEADER;goto fail;}
    c->count=le(h+4);c->pool=le(h+8);c->size=le(h+12);
    st=PF_CATALOG_ERR_LAYOUT;
    if((uint64_t)PF_CATALOG_HEADER_SIZE+(uint64_t)PF_CATALOG_RECORD_SIZE*c->count!=c->pool
       || (uint64_t)c->pool+c->size>PF_CATALOG_MAX_BYTES)goto fail;
    if(fseek(c->file,0,SEEK_END)||(length=ftell(c->file))<0||(uint64_t)length!=(uint64_t)c->pool+c->size)goto fail;
    if((st=validate(c))!=PF_CATALOG_OK)goto fail;
    return PF_CATALOG_OK;
fail: pf_catalog_close(c);return st;
}
int pf_catalog_open(pf_catalog *c,const char *path){
    return pf_catalog_open_status(c,path)==PF_CATALOG_OK;
}
/* Per-access checks stay as defense in depth: the file may change after open. */
int pf_catalog_get(pf_catalog *c,uint32_t index,pf_game *g){
    unsigned char r[PF_CATALOG_RECORD_SIZE];
    if(!c||!g||!c->file||index>=c->count
       ||fseek(c->file,(long)(PF_CATALOG_HEADER_SIZE+(uint64_t)PF_CATALOG_RECORD_SIZE*index),SEEK_SET)
       ||fread(r,1,sizeof r,c->file)!=sizeof r)return 0;
    g->system=le(r);g->rank=le(r+4);g->title=le(r+8);g->path=le(r+12);
    return g->system<PF_CATALOG_SYSTEM_COUNT&&g->rank<PF_CATALOG_RANK_COUNT&&g->title<c->size&&g->path<c->size;
}
int pf_catalog_string(pf_catalog *c,uint32_t offset,char *out,size_t capacity){
    if(!out||!capacity)return 0;
    out[0]=0;
    if(!c||!c->file||offset>=c->size||fseek(c->file,(long)((uint64_t)c->pool+offset),SEEK_SET))return 0;
    for(size_t i=0;i<capacity && i<c->size-offset;i++){
        int ch=fgetc(c->file);
        if(ch==EOF)break;
        if(!ch){out[i]=0;return 1;}
        if(i+1==capacity)break;
        out[i]=(char)ch;
    }
    out[0]=0;return 0;
}
