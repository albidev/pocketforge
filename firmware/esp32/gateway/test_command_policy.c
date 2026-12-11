#include "command_policy.h"
#include <assert.h>
int main(void){
    const char *yes[]={"HELLO 1","STATUS","CFG MODE","NET STATUS","SCAN START","SCAN STATUS","SCAN GET 0","PROFILE LIST","PROFILE GET 0","SERVICE LIST","SERVICE GET 0","SERVICE READ 0 HOST 0","SERVICE HEALTH hermes","VAULT STATUS","VAULT CHALLENGE","VAULT BEGIN wifi_config 32","VAULT DATA 0 ab","VAULT SAVE","VAULT CANCEL","VAULT TIME 1234567890 ab","REBOOT"};
    const char *no[]={"","AUTH","PROBE","OPEN","CLOSE","SEND aa","RECV","CFG PASS secret","CFG SAVE","PROFILE SELECT 0","PROFILE DELETE 0","SERVICE BEGIN x","SERVICE SET NAME x","SERVICE APPEND HOST x","SERVICE SAVE","SERVICE DELETE x","SERVICE CANCEL","SERVICE LIST extra","SERVICE HEALTH","VAULT EXPORT","LED TEST","LED ON","WIFI DETAIL","WIFI DETAIL extra","UNKNOWN"};
    for(unsigned i=0;i<sizeof yes/sizeof *yes;i++)assert(pf_protected_command_allowed(yes[i]));
    for(unsigned i=0;i<sizeof no/sizeof *no;i++)assert(!pf_protected_command_allowed(no[i]));
    assert(!pf_protected_command_allowed(0));
    return 0;
}
