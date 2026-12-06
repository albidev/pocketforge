#include "pf_catalog.h"
#include <string.h>
#include <limits.h>
static uint32_t le(const unsigned char *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
void pf_catalog_close(pf_catalog *c){
    if(c->file) fclose(c->file);
    memset(c,0,sizeof *c);
}
int pf_catalog_open(pf_catalog *c,const char *path){
    unsigned char h[16]; long length;
    memset(c,0,sizeof *c);
    c->file=fopen(path,"rb");
    if(!c->file)return 0;
    if(fread(h,1,16,c->file)!=16||memcmp(h,"PFC1",4))goto fail;
    c->count=le(h+4);c->pool=le(h+8);c->size=le(h+12);
    if(16ULL+16ULL*c->count!=c->pool || (uint64_t)c->pool+c->size>INT32_MAX)goto fail;
    if(fseek(c->file,0,SEEK_END)||(length=ftell(c->file))<0||(uint64_t)length!=(uint64_t)c->pool+c->size)goto fail;
    return 1;
fail: pf_catalog_close(c);return 0;
}
int pf_catalog_get(pf_catalog *c,uint32_t index,pf_game *g){
    unsigned char r[16];
    if(!c->file||index>=c->count||fseek(c->file,(long)(16ULL+16ULL*index),SEEK_SET)||fread(r,1,16,c->file)!=16)return 0;
    g->system=le(r);g->rank=le(r+4);g->title=le(r+8);g->path=le(r+12);
    return g->system<14&&g->rank<4&&g->title<c->size&&g->path<c->size;
}
int pf_catalog_string(pf_catalog *c,uint32_t offset,char *out,size_t capacity){
    if(!capacity)return 0;
    out[0]=0;
    if(!c->file||offset>=c->size||fseek(c->file,(long)(c->pool+offset),SEEK_SET))return 0;
    for(size_t i=0;i<capacity && i<c->size-offset;i++){
        int ch=fgetc(c->file);
        if(ch==EOF)break;
        if(!ch){out[i]=0;return 1;}
        if(i+1==capacity)break;
        out[i]=(char)ch;
    }
    out[0]=0;return 0;
}
