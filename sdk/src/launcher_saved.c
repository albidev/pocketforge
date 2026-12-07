#include "launcher_saved.h"
#include "gaming_state_internal.h"
#include <string.h>

uint32_t pf_saved_count(const pf_launcher *s){
    if (!s->gaming||!s->saved_list||!s->saved_list->valid){
        return 0;
    }
    int recent=s->opened==PF_SCREEN_RECENT;
    size_t count=recent?s->gaming->history_count:s->gaming->favorite_count;
    size_t limit=recent?PF_GS_MAX_HISTORY:PF_GS_MAX_FAVORITES;
    return count<=limit&&count==s->saved_list->count?(uint32_t)count:0;
}

static const char *stored_id(const pf_launcher *s,uint32_t row){
    return s->opened==PF_SCREEN_RECENT?s->gaming->history[row].game_id
        :s->gaming->favorites[row].game_id;
}

const char *pf_saved_id(const pf_launcher *s,uint32_t row){
    if (row>=pf_saved_count(s)){
        return NULL;
    }
    const char *id=stored_id(s,row);
    return memchr(id,0,PF_GS_MAX_GAME_ID+1u)?id:NULL;
}

void pf_saved_focus(pf_launcher *s,uint32_t row){
    uint32_t count=pf_saved_count(s);
    s->saved_index=row<count?row:count?count-1u:0;
    const char *id=pf_saved_id(s,s->saved_index);
    strcpy(s->saved_list->focus_id,id?id:"");
}

/* Favorites are already sorted by exact ID. For history, sort only row numbers so
 * display order stays newest first. Binary lookup needs at most ten comparisons. */
static void resolve(pf_launcher *s){
    pf_launcher_saved_list *list=s->saved_list;
    uint16_t order[PF_GS_MAX_HISTORY];
    int recent=s->opened==PF_SCREEN_RECENT;
    for (uint32_t i=0;i<list->count;i++){
        list->records[i]=UINT32_MAX;
        if (recent){
            unsigned j=i;
            const char *id=s->gaming->history[i].game_id;
            while (j&&strcmp(s->gaming->history[order[j-1u]].game_id,id)>0){
                order[j]=order[j-1u];
                j--;
            }
            order[j]=(uint16_t)i;
        }
    }
    uint32_t remaining=list->count;
    for (uint32_t i=0;remaining&&i<s->catalog->count;i++){
        pf_game game;
        char path[PF_CATALOG_MAX_STRING+1u];
        char id[PF_GS_MAX_GAME_ID+1u];
        if (!pf_catalog_get(s->catalog,i,&game)
            ||!pf_catalog_string(s->catalog,game.path,path,sizeof path)){
            list->valid=0;
            return;
        }
        const char *root=s->rom_root_id?s->rom_root_id:"main";
        if (pf_storage_game_id(root,game.system,path,strlen(path),id,sizeof id)!=PF_STORAGE_OK){
            continue;
        }
        uint32_t low=0;
        uint32_t high=list->count;
        while (low<high){
            uint32_t mid=low+(high-low)/2u;
            uint32_t row=recent?order[mid]:mid;
            int cmp=strcmp(id,stored_id(s,row));
            if (cmp==0){
                if (list->records[row]==UINT32_MAX){
                    list->records[row]=i;
                    remaining--;
                }
                break;
            }
            if (cmp<0){
                high=mid;
            }else{
                low=mid+1u;
            }
        }
    }
}

void pf_saved_refresh(pf_launcher *s,const char *preferred_id){
    pf_launcher_saved_list *list=s->saved_list;
    list->valid=pf_gs_validate_state(s->gaming)==PF_GS_OK;
    list->count=0;
    s->confirm_remove=0;
    if (list->valid){
        list->count=s->opened==PF_SCREEN_RECENT?s->gaming->history_count:s->gaming->favorite_count;
        resolve(s);
    }
    uint32_t row=s->saved_index;
    if (preferred_id){
        for (uint32_t i=0;i<pf_saved_count(s);i++){
            if (!strcmp(preferred_id,pf_saved_id(s,i))){
                row=i;
                break;
            }
        }
    }
    pf_saved_focus(s,row);
}
