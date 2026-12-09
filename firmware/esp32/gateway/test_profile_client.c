#include "profile_client.h"
#include <assert.h>
#include <string.h>
typedef struct {const char *cmd,*reply;} mock;
static int exchange(void *ctx,const char *cmd,char *r,size_t cap){
    mock *m=ctx;assert(!strcmp(cmd,m->cmd));if(!m->reply)return -1;
    size_t n=strlen(m->reply);assert(n<cap);memcpy(r,m->reply,n);return (int)n;
}
int main(void){
    mock m={"PROFILE LIST\n","PROFILES 2 1"};pf_client c={exchange,&m,1,0};unsigned count;int active;char ssid[33];
    assert(!pf_profile_list(&c,&count,&active)&&count==2&&active==1);
    m.reply="PROFILES 0 -1";assert(!pf_profile_list(&c,&count,&active)&&!count&&active==-1);
    m.reply="PROFILES 2 7";assert(pf_profile_list(&c,&count,&active)<0);
    m.cmd="PROFILE GET 1\n";m.reply="PROFILE 1 486f6d65";assert(!pf_profile_get(&c,1,ssid)&&!strcmp(ssid,"Home"));
    m.reply="PROFILE 1 00";assert(pf_profile_get(&c,1,ssid)<0&&!ssid[0]);
    m.cmd="PROFILE SELECT 1\n";m.reply="OK REBOOT_REQUIRED";assert(!pf_profile_select(&c,1));
    m.cmd="PROFILE DELETE 1\n";m.reply="ERR PROFILE";assert(pf_profile_delete(&c,1)==-1&&c.ready);
    m.reply=NULL;assert(pf_profile_delete(&c,1)==-2&&!c.ready);
    return 0;
}
