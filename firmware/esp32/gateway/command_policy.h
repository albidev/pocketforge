#ifndef PF_COMMAND_POLICY_H
#define PF_COMMAND_POLICY_H
#include <string.h>
/* Exact commands or explicit argument prefixes; unknown commands fail closed. */
static inline int pf_protected_command_allowed(const char *cmd){
    if(!cmd)return 0;
    const char *exact[]={"HELLO 1","STATUS","CFG MODE","NET STATUS","SCAN START","SCAN STATUS","PROFILE LIST","SERVICE LIST","VAULT STATUS","VAULT CHALLENGE","VAULT PROOF2","VAULT CANCEL","VAULT SAVE","REBOOT"};
    const char *prefix[]={"SCAN GET ","PROFILE GET ","SERVICE GET ","SERVICE READ ","SERVICE HEALTH ","VAULT CHALLENGE2 ","VAULT BEGIN ","VAULT DATA ","VAULT TIME "};
    for(unsigned i=0;i<sizeof exact/sizeof *exact;i++)if(!strcmp(cmd,exact[i]))return 1;
    for(unsigned i=0;i<sizeof prefix/sizeof *prefix;i++)if(!strncmp(cmd,prefix[i],strlen(prefix[i]))&&cmd[strlen(prefix[i])])return 1;
    return 0;
}
#endif
