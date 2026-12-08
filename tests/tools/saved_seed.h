#ifndef PF_TEST_SAVED_SEED_H
#define PF_TEST_SAVED_SEED_H
#include "pf_launcher.h"
#include <string.h>

/* Snapshot script commands. All stored IDs come from synthetic catalog fixtures. */
static inline int saved_seed(pf_launcher *s,char command){
    const char *gone="game:v1:away:0:Old collection/"
        "A missing game with a long title from another root.zip";
    if(command=='M'){
        return pf_gs_set_favorite(s->gaming,gone,1)==PF_GS_OK
            &&pf_gs_record_play(s->gaming,gone,PF_GS_SUCCESS)==PF_GS_OK;
    }
    if(command=='E'){
        s->gaming->next_seq=0;
        return 1;
    }
    /* I seeds Recent with two distinct Pixelrun IDs with the same title and platform on purpose. */
    uint32_t count=command=='I'?10u:2u;
    for(uint32_t i=0;i<count;i++){
        pf_game game;
        char path[PF_CATALOG_MAX_STRING+1u];
        char id[PF_GS_MAX_GAME_ID+1u];
        uint32_t record=command=='S'?2u*i:i;
        if(!pf_catalog_get(s->catalog,record,&game)
           ||!pf_catalog_string(s->catalog,game.path,path,sizeof path)
           ||pf_storage_game_id("main",game.system,path,strlen(path),id,sizeof id)!=PF_STORAGE_OK
           ||pf_gs_set_favorite(s->gaming,id,1)!=PF_GS_OK
           ||pf_gs_record_play(s->gaming,id,PF_GS_SUCCESS)!=PF_GS_OK){
            return 0;
        }
    }
    return 1;
}
#endif
