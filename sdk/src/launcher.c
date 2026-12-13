#include "pf_launcher.h"
#include "pf_play.h"
#include "launcher_saved.h"
#include "launcher_apps.h"
#include "launcher_view.h"
#include "gaming_state_internal.h"
#include "pf_text.h"
#include "pf_theme.h"
#include "pf_widgets.h"
#include <stdio.h>
#include <string.h>
/* Launcher screens composed from the shared SDK (pf_text, pf_widgets, pf_theme).
 * Only launcher-specific content lives here: mode cards, mode and platform icons,
 * platform names and the screen state machine. */
#define TITLE_CELLS 47u /* scale-2 title cells ending at x=598, clear of the page thumb */
static const char *names[]={"GAMING","APPLICATIONS","DEVELOPER","CONNECTED"};
static const char *desc[]={"RETRO COLLECTION","NATIVE APPS","TOOLS AND TERMINAL","AI AND IOT"};
static const char *const systems[PF_CATALOG_SYSTEM_COUNT]={"ARCADE","ATARI","GAME GEAR","GAME BOY","GAME BOY ADVANCE","GAME BOY COLOR","MEGA DRIVE","NES","NEO GEO POCKET","PC ENGINE","PLAYSTATION","MASTER SYSTEM","SUPER NINTENDO","WONDERSWAN"};
static const char *const screen_names[]={
    "home","mode","platforms","games","search","global-results","details","favorites","recent",
    "apps", "app-details", "apps-error"
};
const char *pf_launcher_screen_name(pf_screen screen){
    return (unsigned)screen<sizeof screen_names/sizeof screen_names[0]
        ?screen_names[screen]:"unknown";
}
const char *pf_launcher_action_name(pf_action action){
    return pf_action_name(action);
}
static unsigned first_platform(const pf_launcher *s){
    return s->gaming&&s->saved_list?3u:1u;
}
static void focus_platform_row(pf_launcher *s,unsigned row){
    unsigned first=first_platform(s);
    s->platform_index=row;
    s->platform_tool_focused=row<first;
    s->platform=row<first?0:row-first;
}
static int details_parent(const pf_launcher *s){
    return saved_screen(s->saved_parent)?s->saved_parent:s->global_parent?4:2;
}
static uint32_t visible_game_count(const pf_launcher *s);
/* Identity key of a record: its Q07 ID (returns 1), else
 * "-:<system>:<root length>:<root>:<path>", which no Q07 ID can equal and which keeps the
 * root (returns 0). key holds PF_GS_MAX_GAME_ID + 1 bytes: a fallback key is cut only for
 * a root longer than about 35 bytes beside a path near PF_CATALOG_MAX_STRING. */
static int details_key(const pf_launcher *s,const pf_game *game,const char *path,
                       char *key,size_t size){
    const char *root=s->rom_root_id?s->rom_root_id:"main";
    if(pf_storage_game_id(root,game->system,path,strlen(path),key,size)==PF_STORAGE_OK){
        return 1;
    }
    snprintf(key,size,"-:%u:%u:%s:%s",(unsigned)game->system,(unsigned)strlen(root),root,
             path);
    return 0;
}
/* A record reads only when its title and path both decode; lists, footers, entry and
 * Details share this check. One buffer of PF_CATALOG_MAX_STRING + 1 bytes ends up holding
 * the path (keep_path) or the title, keeping 32-bit stack frames small. */
static int readable_game(pf_catalog *catalog,uint32_t record,pf_game *game,char *text,
                         int keep_path){
    return pf_catalog_get(catalog,record,game)
        &&pf_catalog_string(catalog,keep_path?game->title:game->path,text,
                            PF_CATALOG_MAX_STRING+1u)
        &&pf_catalog_string(catalog,keep_path?game->path:game->title,text,
                            PF_CATALOG_MAX_STRING+1u);
}
/* Readable record behind a 1-based row of Global Results (global) or of the Games list;
 * Games rows qualify only for records of the current platform. Callers pass a row of the
 * normalized list (1..match_count, or 1..visible_game_count), which bounds every read. */
static int row_game(const pf_launcher *s,int global,uint32_t row,uint32_t *record,
                    pf_game *game,char *text,int keep_path){
    if(saved_screen(s->opened)){
        const char *id=pf_saved_id(s,row);
        if(!id){
            return 0;
        }
        *record=s->saved_list->records[row];
        char key[PF_GS_MAX_GAME_ID+1u];
        return readable_game(s->catalog,*record,game,text,1)
            &&details_key(s,game,text,key,sizeof key)&&!strcmp(key,id)
            &&(keep_path||pf_catalog_string(s->catalog,game->title,text,PF_CATALOG_MAX_STRING+1u));
    }
    if(global){
        *record=s->matches[row-1u];
    }else{
        uint32_t count=s->counts[s->platform];
        *record=s->matches&&s->match_capacity>=count?s->matches[row-1u]
            :s->first[s->platform]+row-1u;
    }
    return readable_game(s->catalog,*record,game,text,keep_path)
        &&(global||game->system==s->platform);
}
static int row_openable(const pf_launcher *s,int global,uint32_t row){
    uint32_t record;
    pf_game game;
    char text[PF_CATALOG_MAX_STRING+1u];
    return row_game(s,global,row,&record,&game,text,0);
}
/* Details acts only on the game it was opened on: details_record must still read, with
 * exactly the Q07 ID (ROM root, system, path) bound on entry. path ends up holding it. */
static int details_game(const pf_launcher *s,pf_game *game,char *path){
    char key[PF_GS_MAX_GAME_ID+1u];
    if(!readable_game(s->catalog,s->details_record,game,path,1)){
        return 0;
    }
    details_key(s,game,path,key,sizeof key);
    return !strcmp(key,s->details_id);
}
/* Keep a focused configured Play row visible if its record changes. B still recovers
 * the parent. Other Details visits retain the Q09b stale-record fallback. */
static int show_stale_play(const pf_launcher *s){
    return s->emulators && s->details_focus == 1 && s->catalog && !s->selected;
}

/* Q31: why the preferred format-compatible emulator cannot start. Short, uppercase, at most
 * 32 cells like the Q24 reasons; the Details reason column and the footer both show it. */
static const char *blocked_reason(pf_emu_state state){
    switch (state) {
    case PF_EMU_STATE_UNPROBED:
        return "EMULATOR NOT CHECKED";
    case PF_EMU_STATE_ABI_UNKNOWN:
        return "EMULATOR ABI UNKNOWN";
    case PF_EMU_STATE_ABI_MISMATCH:
        return "EMULATOR ABI MISMATCH";
    case PF_EMU_STATE_UNVERIFIED_STOCK:
        return "STOCK EMULATOR NOT VERIFIED";
    case PF_EMU_STATE_RESOURCES_UNAVAILABLE:
        return "DEVICE RESOURCE UNAVAILABLE";
    case PF_EMU_STATE_MISSING_EXECUTABLE:
        return "EMULATOR NOT INSTALLED";
    case PF_EMU_STATE_EXECUTABLE_NOT_REGULAR:
        return "EMULATOR FILE INVALID";
    case PF_EMU_STATE_EXECUTABLE_NOT_PERMITTED:
        return "EMULATOR NOT EXECUTABLE";
    case PF_EMU_STATE_MISSING_CORE:
        return "CORE NOT INSTALLED";
    case PF_EMU_STATE_CORE_NOT_REGULAR:
        return "CORE FILE INVALID";
    default:
        return "EMULATOR CHECK FAILED";
    }
}

static int registry_serves(const pf_emu_registry *registry, uint32_t system){
    size_t count = registry->count < PF_EMU_MAX_EMULATORS ? registry->count : PF_EMU_MAX_EMULATORS;
    for (size_t i = 0; i < count; i++) {
        if (registry->records[i].system == system) {
            return 1;
        }
    }
    return 0;
}

/* path is the bound game's relative ROM path; it is read only when bound is nonzero. */
static const char *play_reason(const pf_launcher *s, int bound, uint32_t system,
                               const char *path, char text[48]){
    const pf_emulator_entry *entry;
    if (!bound) {
        return "GAME ENTRY CHANGED";
    }
    if (s->play_requested) {
        return "LAUNCH IN PROGRESS";
    }
    if (!s->emulators) {
        return "NO EMULATOR MAP";
    }
    const pf_emu_registry *registry = s->emulator_registry;
    if (registry) {
        /* Same precedence as Q24: a system nobody serves wins over an unstable ID. */
        if (!registry_serves(registry, system)) {
            snprintf(text, 48, "NO EMULATOR FOR %s", systems[system]);
            return text;
        }
        if (!s->details_id_ok) {
            return "NO STABLE GAME ID";
        }
        pf_emu_selection selection;
        pf_emu_status status = pf_emu_select(registry, system,
                                             (pf_emulator_span){path, strlen(path)}, NULL,
                                             &selection);
        if (status == PF_EMU_OK) {
            return NULL;
        }
        if (status == PF_EMU_UNSUPPORTED_FORMAT) {
            return "FORMAT NOT SUPPORTED";
        }
        if (status == PF_EMU_NONE_AVAILABLE && selection.blocker) {
            return blocked_reason(selection.blocker->state);
        }
        return "EMULATOR CHECK FAILED";
    }
    if (pf_emulator_lookup(s->emulators, system, &entry) != PF_EMULATOR_OK) {
        snprintf(text, 48, "NO EMULATOR FOR %s", systems[system]);
        return text;
    }
    return s->details_id_ok ? NULL : "NO STABLE GAME ID";
}

static void request_play(pf_launcher *s){
    pf_game game = {0};
    char path[PF_CATALOG_MAX_STRING + 1u];
    char text[48];
    int bound = details_game(s, &game, path);
    const char *reason = play_reason(s, bound, game.system, path, text);
    if (reason) {
        strcpy(s->play_reason, reason);
        return;
    }
    s->play_reason[0] = 0;
    s->play_record = s->details_record;
    s->play_system = game.system;
    strcpy(s->play_id, s->details_id);
    s->play_path_offset = strlen(s->play_id) - strlen(path);
    s->play_requested = 1;
}

void pf_launcher_play_finished(pf_launcher *s, pf_runtime_status status,
                               pf_runtime_result result){
    if (!s || !s->play_requested) {
        return;
    }
    s->play_requested = 0;
    s->play_reason[0] = 0;
    strcpy(s->last_play_id, s->play_id);
    s->last_play_outcome = pf_play_outcome(status, result);
    if (s->gaming) {
        uint64_t before = s->gaming->revision;
        pf_gs_status recorded = pf_gs_record_play(s->gaming, s->play_id, s->last_play_outcome);
        if (recorded == PF_GS_OK && s->last_play_outcome == PF_GS_SUCCESS) {
            s->gaming_dirty = 1;
            if (s->details_store == s->gaming && s->details_revision == before) {
                s->details_revision = s->gaming->revision;
            }
            if (saved_screen(s->opened)) {
                pf_launcher_gaming_changed(s);
            }
        }
    }
}

static int details_valid(const pf_launcher *s){
    pf_game game;
    char path[PF_CATALOG_MAX_STRING+1u];
    return details_game(s,&game,path);
}
static pf_screen normalized_screen(const pf_launcher *s){
    if(!s->opened)return PF_SCREEN_HOME;
    if (s->selected == PF_MODE_APPLICATIONS && s->apps_status != PF_APPS_OFF) {
        if (s->apps_status != PF_APPS_READY) {
            return PF_SCREEN_APPS_ERROR;
        }
        return s->opened == PF_SCREEN_APP_DETAILS ? PF_SCREEN_APP_DETAILS : PF_SCREEN_APPS;
    }
    if(s->selected!=0||!s->catalog)return PF_SCREEN_MODE;
    if(saved_screen(s->opened)){
        return (pf_screen)s->opened;
    }
    if(s->opened==5){
        return s->global_scope?PF_SCREEN_SEARCH:PF_SCREEN_HOME;
    }
    if(s->opened==6){
        return PF_SCREEN_DETAILS;
    }
    if(s->opened==4){
        return PF_SCREEN_GLOBAL_RESULTS;
    }
    if(s->opened==3){
        return PF_SCREEN_SEARCH;
    }
    if(s->opened==2){
        return PF_SCREEN_GAMES;
    }
    return PF_SCREEN_PLATFORMS;
}
pf_screen pf_launcher_screen(const pf_launcher *state){
    if (!state || state->selected > 3) {
        return PF_SCREEN_HOME;
    }
    pf_launcher copy = *state;
    pf_launcher_normalize(&copy);
    return normalized_screen(&copy);
}
/* Brings any field combination back into range so input and drawing never index
 * past the platform tables or a platform's game range. */
void pf_launcher_normalize(pf_launcher *s){
    int app_details = s->opened == PF_SCREEN_APP_DETAILS && s->selected == PF_MODE_APPLICATIONS
        && s->apps_status != PF_APPS_OFF;
    if(s->opened<0||(s->opened>8&&!app_details)
       ||(saved_screen(s->opened)&&first_platform(s)==1u)){
        s->opened=0;
    }
    if(s->platform>=PF_CATALOG_SYSTEM_COUNT){
        s->platform=PF_CATALOG_SYSTEM_COUNT-1;
    }
    unsigned last=first_platform(s)+PF_CATALOG_SYSTEM_COUNT-1u;
    if(s->platform_index>last){
        s->platform_index=last;
    }
    s->global_scope=!!s->global_scope;
    s->global_parent=!!s->global_parent;
    s->details_id[sizeof s->details_id-1u]='\0';
    if(s->details_focus>1u){
        s->details_focus=1u;
    }
    /* Details first: a stale Details falls back to its parent list, and the checks below
     * then apply to that list in the same pass (normalize stays idempotent). */
    if(s->opened==6&&!show_stale_play(s)&&!details_valid(s)){
        s->opened=details_parent(s);
        s->global_scope=s->global_parent;
    }
    if(saved_screen(s->opened)){
        if(s->selected||!s->catalog||first_platform(s)==1u){
            focus_platform_row(s,s->platform+first_platform(s));
            s->opened=1;
        }else{
            uint32_t count=pf_saved_count(s);
            if(s->saved_index>=count){
                s->saved_index=count?count-1u:0;
            }
        }
    }
    if(s->global_query_length>PF_LAUNCHER_QUERY_MAX){
        s->global_query_length=PF_LAUNCHER_QUERY_MAX;
    }
    s->global_query[s->global_query_length]='\0';
    for(uint32_t i=0;i<s->global_query_length;i++){
        unsigned char ch=(unsigned char)s->global_query[i];
        if(ch<32||ch>126){
            s->global_query[i]=' ';
        }
    }
    s->global_hide_other_languages=!!s->global_hide_other_languages;
    if((s->opened==4||s->opened==5)
       &&(!s->global_scope||s->selected!=0||!s->catalog)){
        s->opened=0;
        s->global_scope=0;
        s->global_parent=0;
    }
    if(s->opened==3&&s->global_scope){
        s->opened=0;
    }
    if(s->opened!=4&&s->opened!=5){
        s->global_scope=0;
    }
    if(s->opened!=6){
        s->global_parent=0;
    }
    if(s->query_length>PF_LAUNCHER_QUERY_MAX){
        s->query_length=PF_LAUNCHER_QUERY_MAX;
    }
    s->query[s->query_length]='\0';
    for(uint32_t i=0;i<s->query_length;i++){
        unsigned char ch=(unsigned char)s->query[i];
        if(ch<32||ch>126){
            s->query[i]=' ';
        }
    }
    if(s->search_index>44){
        s->search_index=44;
    }
    if(s->remembered_col>9){
        s->remembered_col=9;
    }
    s->hide_other_languages=!!s->hide_other_languages;
    if(s->opened>=2&&s->opened<=3
       &&(s->selected!=0||!s->catalog||!s->counts[s->platform])){
        s->opened=1;
        focus_platform_row(s,s->platform+first_platform(s));
        s->global_parent=0;
        s->global_scope=0;
    }
    if(s->opened==4||s->opened==5||s->global_scope){
        if(s->match_count>s->catalog->count){
            s->match_count=s->catalog->count;
        }
    }else if(s->match_count>s->counts[s->platform]){
        s->match_count=s->counts[s->platform];
    }
    if(s->match_count>s->match_capacity){
        s->match_count=s->match_capacity;
    }
    if(!s->matches){
        s->match_count=0;
    }
    if(s->opened==2){
        uint32_t limit=s->counts[s->platform];
        if(s->matches&&s->match_capacity>=limit){
            limit=s->match_count;
        }
        if(s->game_index>limit){
            s->game_index=limit;
        }
    }
    if(!s->catalog){
        s->global_index=0;
    }else if(s->global_index>s->catalog->count){
        s->global_index=s->catalog->count;
    }
    if((s->global_scope||s->opened==4||s->opened==5)
       &&s->global_index>s->match_count){
        s->global_index=s->match_count;
    }
    if (s->selected == PF_MODE_APPLICATIONS && s->apps_status != PF_APPS_OFF) {
        pf_apps_normalize(s);
    }
}
static void rebuild_matches(pf_launcher *s);
static uint32_t visible_game_count(const pf_launcher *s);
static const char favorites_unavailable[]="FAVORITES UNAVAILABLE";
/* One eligibility rule for focus, drawing and input. Returns the disabled reason or NULL.
 * id_out, when not NULL, holds PF_GS_MAX_GAME_ID + 1 bytes. */
static const char *details_favorite_eval(const pf_launcher *s,char *id_out,
                                         int *favorite,int *enabled){
    *favorite=0;
    *enabled=0;
    if(!s->gaming){
        return "FAVORITES NOT CONFIGURED";
    }
    /* Q07 IDs may contain CR/LF; the Q09a store cannot hold them (GAMING_STATE.md). */
    /* Callers pass a normalized state, so Details is valid here. */
    if(!s->details_id_ok||strpbrk(s->details_id,"\r\n")){
        return "ID NOT SUPPORTED";
    }
    if(id_out){
        memcpy(id_out,s->details_id,sizeof s->details_id);
    }
    *favorite=pf_gs_is_favorite(s->gaming,s->details_id)!=0;
    if(s->gaming!=s->details_store||!s->details_store_ok
       ||s->gaming->revision!=s->details_revision||s->gaming_action_status!=PF_GS_OK){
        return favorites_unavailable;
    }
    /* Above capacity the store is invalid (Q09a), not merely full. */
    if(s->gaming->favorite_count>PF_GS_MAX_FAVORITES){
        return favorites_unavailable;
    }
    /* Changed elsewhere during the visit: never enable more than entry showed. */
    if(s->gaming->favorite_count!=s->details_favorites||*favorite!=s->details_favorite){
        return favorites_unavailable;
    }
    if(!*favorite&&s->gaming->favorite_count==PF_GS_MAX_FAVORITES){
        return "FAVORITES FULL";
    }
    *enabled=1;
    return NULL;
}
static int details_favorite_enabled(const pf_launcher *s){
    int favorite;
    int enabled;
    (void)details_favorite_eval(s,NULL,&favorite,&enabled);
    return enabled;
}
static void index_catalog(pf_launcher *s){
    if(s->indexed)return;
    memset(s->first,0,sizeof s->first);
    memset(s->counts,0,sizeof s->counts);
    for(uint32_t i=0;i<s->catalog->count;i++){
        pf_game g;
        if(!pf_catalog_get(s->catalog,i,&g))continue;
        if(!s->counts[g.system])s->first[g.system]=i;
        s->counts[g.system]++;
    }
    s->indexed=1;
    rebuild_matches(s);
}
#define PF_SEARCH_KEY_COUNT 40u
#define PF_SEARCH_SPACE 40u
#define PF_SEARCH_DELETE 41u
#define PF_SEARCH_CLEAR 42u
#define PF_SEARCH_DONE 43u
#define PF_SEARCH_LANGUAGE 44u

static uint32_t match_buffer_required(const pf_launcher *s){
    if(s->global_scope){
        return s->catalog?s->catalog->count:0;
    }
    return s->counts[s->platform];
}
static int match_buffer_available(const pf_launcher *s){
    uint32_t required=match_buffer_required(s);
    return s->matches&&s->match_capacity>=required;
}
static int global_match_buffer_available(const pf_launcher *s){
    return s->matches&&s->catalog&&s->match_capacity>=s->catalog->count;
}
static void save_global_query(pf_launcher *s){
    memcpy(s->global_query,s->query,sizeof s->global_query);
    s->global_query_length=s->query_length;
    s->global_hide_other_languages=s->hide_other_languages;
}
static void load_global_query(pf_launcher *s){
    memcpy(s->query,s->global_query,sizeof s->query);
    s->query_length=s->global_query_length;
    s->hide_other_languages=s->global_hide_other_languages;
}

static unsigned char ascii_upper(unsigned char ch){
    if(ch>='a'&&ch<='z'){
        return (unsigned char)(ch-'a'+'A');
    }
    return ch;
}

/* Match ASCII case-insensitively without folding UTF-8 bytes. */
static int title_matches(pf_launcher *s,uint32_t record,pf_game *game){
    char title[PF_CATALOG_MAX_STRING+1];
    if(!pf_catalog_get(s->catalog,record,game)){
        return s->query_length==0;
    }
    if(!s->global_scope&&game->system!=s->platform){
        return 0;
    }
    if(!s->query_length){
        if(!pf_catalog_string(s->catalog,game->title,title,sizeof title)){
            return 1;
        }
        return !s->hide_other_languages||game->rank!=PF_RANK_OTHER_LANGUAGE;
    }
    if(s->hide_other_languages&&game->rank==PF_RANK_OTHER_LANGUAGE){
        return 0;
    }
    if(!pf_catalog_string(s->catalog,game->title,title,sizeof title)){
        return 0;
    }

    size_t title_length=strlen(title);
    for(size_t start=0;start+s->query_length<=title_length;start++){
        size_t offset=0;
        for(;offset<s->query_length;offset++){
            unsigned char title_ch=(unsigned char)title[start+offset];
            unsigned char query_ch=(unsigned char)s->query[offset];
            if(title_ch<128&&query_ch<128){
                title_ch=ascii_upper(title_ch);
                query_ch=ascii_upper(query_ch);
            }
            if(title_ch!=query_ch){
                break;
            }
        }
        if(offset==s->query_length){
            return 1;
        }
    }
    return 0;
}

static void rebuild_matches(pf_launcher *s){
    if(!s->catalog||!s->indexed||!match_buffer_available(s)){
        s->match_count=0;
        return;
    }
    uint32_t count=match_buffer_required(s);
    uint32_t found=0;
    uint32_t first=s->global_scope?0:s->first[s->platform];
    for(uint32_t offset=0;offset<count;offset++){
        uint32_t record=first+offset;
        pf_game game;
        if(title_matches(s,record,&game)){
            s->matches[found++]=record;
        }
    }
    s->match_count=found;
}


static uint32_t action_for_column(unsigned column){
    static const uint32_t actions[]={
        PF_SEARCH_SPACE,PF_SEARCH_SPACE,PF_SEARCH_SPACE,
        PF_SEARCH_DELETE,PF_SEARCH_DELETE,
        PF_SEARCH_CLEAR,PF_SEARCH_CLEAR,
        PF_SEARCH_DONE,PF_SEARCH_DONE,PF_SEARCH_DONE
    };
    return actions[column];
}

static void move_search_focus(pf_launcher *s,pf_action action){
    uint32_t focus=s->search_index;
    if(focus==PF_SEARCH_LANGUAGE){
        if(action==PF_UP){
            s->search_index=action_for_column(s->remembered_col);
        }
        return;
    }
    if(focus<PF_SEARCH_KEY_COUNT){
        unsigned row=(unsigned)(focus/10u);
        unsigned column=(unsigned)(focus%10u);
        switch(action){
        case PF_UP:
            if(row>0){
                s->search_index=focus-10u;
            }
            break;
        case PF_DOWN:
            if(row<3){
                s->search_index=focus+10u;
            }else{
                s->remembered_col=column;
                s->search_index=action_for_column(column);
            }
            break;
        case PF_LEFT:
            if(column>0){
                s->search_index=focus-1u;
            }
            break;
        case PF_RIGHT:
            if(column<9){
                s->search_index=focus+1u;
            }
            break;
        default:
            break;
        }
        return;
    }
    switch(action){
    case PF_UP:
        s->search_index=30u+s->remembered_col;
        break;
    case PF_DOWN:
        s->search_index=PF_SEARCH_LANGUAGE;
        break;
    case PF_LEFT:
        if(focus>PF_SEARCH_SPACE){
            s->search_index=focus-1u;
        }
        break;
    case PF_RIGHT:
        if(focus<PF_SEARCH_DONE){
            s->search_index=focus+1u;
        }
        break;
    default:
        break;
    }
}

static int can_insert_space(const pf_launcher *s){
    return s->query_length>0&&s->query_length<PF_LAUNCHER_QUERY_MAX
        &&s->query[s->query_length-1]!=' ';
}

static void edit_search_query(pf_launcher *s){
    static const char keys[PF_SEARCH_KEY_COUNT+1]=
        "ABCDEFGHIJ" "KLMNOPQRST" "UVWXYZ0123" "456789.-'&";
    uint32_t focus=s->search_index;
    if(focus<PF_SEARCH_KEY_COUNT){
        if(s->query_length<PF_LAUNCHER_QUERY_MAX){
            s->query[s->query_length++]=keys[focus];
        }
    }else if(focus==PF_SEARCH_SPACE){
        if(can_insert_space(s)){
            s->query[s->query_length++]=' ';
        }
    }else if(focus==PF_SEARCH_DELETE){
        if(s->query_length>0){
            s->query_length--;
        }
    }else if(focus==PF_SEARCH_CLEAR){
        s->query_length=0;
    }else if(focus==PF_SEARCH_LANGUAGE){
        s->hide_other_languages=!s->hide_other_languages;
    }
    s->query[s->query_length]='\0';
    rebuild_matches(s);
    if(s->global_scope){
        save_global_query(s);
    }
}

static void open_global_search(pf_launcher *s){
    s->global_scope=1;
    s->global_parent=0;
    s->opened=5;
    s->search_index=0;
    s->remembered_col=0;
    rebuild_matches(s);
}
static void open_platform_search(pf_launcher *s){
    s->global_scope=0;
    s->opened=3;
    s->search_index=0;
    s->remembered_col=0;
    rebuild_matches(s);
}
static int details_favorite_enabled(const pf_launcher *s);
/* Opens Details on a readable row of Games or Global Results, bound to the row's game and
 * to the store as it is now. */
static void open_details(pf_launcher *s,int global,uint32_t row){
    uint32_t record;
    pf_game game;
    char path[PF_CATALOG_MAX_STRING+1u];
    if(!row_game(s,global,row,&record,&game,path,1)){
        return;
    }
    s->saved_parent=saved_screen(s->opened)?s->opened:0;
    s->global_parent=global;
    s->play_reason[0]=0;
    s->details_row=row;
    s->details_platform=s->platform;
    memcpy(s->details_query,s->query,sizeof s->details_query);
    s->details_query_length=s->query_length;
    s->details_hide_other_languages=s->hide_other_languages;
    s->platform=game.system;
    s->platform_index=game.system+first_platform(s);
    s->details_record=record;
    s->details_id_ok=details_key(s,&game,path,s->details_id,sizeof s->details_id);
    s->details_store=s->gaming;
    s->details_store_ok=s->gaming&&pf_gs_validate_state(s->gaming)==PF_GS_OK;
    s->details_revision=s->gaming?s->gaming->revision:0u;
    s->details_favorites=s->gaming?s->gaming->favorite_count:0u;
    s->details_favorite=s->gaming&&pf_gs_is_favorite(s->gaming,s->details_id);
    s->gaming_action_status=PF_GS_OK;
    s->opened=6;
    s->details_focus=details_favorite_enabled(s)?0u:1u;
}
/* Whether a parent row still holds the bound game: readable and with the bound key. */
static int row_bound(const pf_launcher *s,int global,uint32_t row,uint32_t *record,
                     pf_game *game,char *text,char *key){
    return row_game(s,global,row,record,game,text,1)
        &&(details_key(s,game,text,key,PF_GS_MAX_GAME_ID+1u),!strcmp(key,s->details_id));
}
/* Back from Details (B, or a stale Details): restore the parent's context on entry, rebuild
 * the list and focus the row Details came from while it holds the bound record and key,
 * else the first row with the bound key, else the first readable row, else the tools row. */
static void restore_parent(pf_launcher *s){
    if(saved_screen(s->opened)){
        if(first_platform(s)==1u){
            focus_platform_row(s,s->platform+1u);
            s->opened=1;
            return;
        }
        focus_platform_row(s,s->opened==PF_SCREEN_RECENT?2u:1u);
        s->saved_index=s->details_row;
        pf_saved_refresh(s,s->details_id);
        return;
    }
    if(s->opened==4){
        s->global_scope=1;
        load_global_query(s);
    }else if(s->opened==2){
        /* global_scope is already global_parent (0) on both routes here. */
        s->platform=s->details_platform;
        s->platform_index=s->details_platform+first_platform(s);
        memcpy(s->query,s->details_query,sizeof s->query);
        s->query[sizeof s->query-1u]='\0';
        s->query_length=s->details_query_length;
        s->hide_other_languages=s->details_hide_other_languages;
    }
    rebuild_matches(s);
    pf_launcher_normalize(s);
    if(s->opened!=2&&s->opened!=4){
        return;
    }
    const int global=s->opened==4;
    const uint32_t rows=global?s->match_count:visible_game_count(s);
    uint32_t pick=0;
    pf_game game;
    char text[PF_CATALOG_MAX_STRING+1u];
    char key[PF_GS_MAX_GAME_ID+1u];
    uint32_t record;
    const uint32_t saved=s->details_row;
    if(saved>=1u&&saved<=rows&&row_bound(s,global,saved,&record,&game,text,key)
       &&record==s->details_record){
        pick=saved;
    }
    for(uint32_t row=1;row<=rows&&!pick;row++){
        if(row_bound(s,global,row,&record,&game,text,key)){
            pick=row;
        }
    }
    for(uint32_t row=1;row<=rows&&!pick;row++){
        if(row_openable(s,global,row)){
            pick=row;
        }
    }
    if(global){
        s->global_index=pick;
    }else{
        s->game_index=pick;
    }
}
void pf_launcher_gaming_changed(pf_launcher *s){
    /* Forgetting the entry store keeps FAVORITE unavailable until re-entry, and drops the
     * only reference to a store the caller may free next. Entering Details sets it again. */
    if(s){
        s->details_store=NULL;
        if(s->opened==1&&!s->selected){
            unsigned first=first_platform(s);
            unsigned row=s->platform_tool_focused&&s->platform_index<first
                ?s->platform_index:first+s->platform;
            focus_platform_row(s,row);
        }else if(saved_screen(s->opened)){
            if(!s->catalog||first_platform(s)==1u){
                s->opened=1;
                focus_platform_row(s,s->platform+first_platform(s));
            }else{
                pf_saved_refresh(s,s->saved_focus_id);
            }
        }
    }
}
static void saved_input(pf_launcher *s,pf_action a){
    uint32_t row=s->saved_index;
    const char *id=pf_saved_id(s,row);
    if(s->confirm_remove){
        if(a==PF_ACCEPT){
            /* Validate the store, catalog and exact ID again before deleting. */
            char confirmed[PF_GS_MAX_GAME_ID+1u];
            memcpy(confirmed,s->saved_focus_id,sizeof confirmed);
            confirmed[sizeof confirmed-1u]='\0';
            pf_saved_refresh(s,confirmed);
            row=s->saved_index;
            id=pf_saved_id(s,row);
            if(s->opened==PF_SCREEN_FAVORITES&&id&&!strcmp(id,confirmed)
               &&s->saved_list->records[row]==UINT32_MAX
               &&pf_gs_set_favorite(s->gaming,confirmed,0)==PF_GS_OK){
                s->gaming_dirty=1;
                pf_saved_refresh(s,NULL);
            }
        }else if(a==PF_BACK){
            s->confirm_remove=0;
        }
        return;
    }
    if(a==PF_BACK){
        focus_platform_row(s,s->opened==PF_SCREEN_RECENT?2u:1u);
        s->opened=1;
    }else if(a==PF_ACCEPT&&id){
        if(s->opened==PF_SCREEN_FAVORITES&&s->saved_list->records[row]==UINT32_MAX){
            pf_saved_focus(s,row);
            s->confirm_remove=1;
        }else{
            open_details(s,0,row);
        }
    }else{
        uint32_t count=pf_saved_count(s);
        if(a==PF_PAGE_NEXT||a==PF_RIGHT||a==PF_PAGE_PREV||a==PF_LEFT){
            pf_saved_focus(s,pf_list_page_move(row,count,a==PF_PAGE_NEXT||a==PF_RIGHT?1:-1));
        }else if(pf_list_move(&row,count,a)){
            pf_saved_focus(s,row);
        }
    }
}
void pf_launcher_input(pf_launcher *s,pf_action a){
    if(!s||s->selected>3){
        return;
    }
    const int was_details=s->opened==6;
    pf_launcher_normalize(s);
    if (was_details && s->opened == 6 && show_stale_play(s) && a != PF_ACCEPT
        && !details_valid(s)) {
        s->opened = details_parent(s);
    }
    if(was_details&&s->opened!=6){
        /* A stale Details only falls back to its parent list and consumes the action, so
         * it never acts on a row, or a screen, the user has not seen. */
        if(s->selected==0&&s->catalog){
            index_catalog(s);
            restore_parent(s);
        }
        return;
    }
    if(!s->opened){
        switch(a){
        case PF_UP: if(s->selected>=2)s->selected-=2;break;
        case PF_DOWN: if(s->selected<2)s->selected+=2;break;
        case PF_LEFT: if(s->selected%2)s->selected--;break;
        case PF_RIGHT: if(!(s->selected%2))s->selected++;break;
        case PF_ACCEPT:
            s->opened=1;
            if(s->selected==0&&s->catalog){
                index_catalog(s);
                focus_platform_row(s,s->platform+first_platform(s));
            }
            break;
        case PF_BACK: case PF_SEARCH: case PF_PAGE_PREV: case PF_PAGE_NEXT: break;
        }
        return;
    }
    if (s->selected == PF_MODE_APPLICATIONS && s->apps_status != PF_APPS_OFF) {
        pf_apps_input(s, a);
        return;
    }
    if (s->selected == PF_MODE_CONNECTED && s->connected_menu) {
        if (a == PF_BACK && !s->connected_menu->page) {
            s->opened = 0;
        } else {
            pf_connected_menu_input(s->connected_menu, a);
        }
        return;
    }
    if(s->selected!=0||!s->catalog){
        if(a==PF_BACK){
            s->opened=0;
        }
        return;
    }
    int refresh_saved=saved_screen(s->opened)&&!s->indexed;
    index_catalog(s);
    if(refresh_saved){
        int was_confirming=s->confirm_remove;
        pf_saved_refresh(s,s->saved_focus_id);
        if(was_confirming){
            return;
        }
    }
    pf_launcher_normalize(s);
    if(saved_screen(s->opened)&&(a!=PF_SEARCH||s->confirm_remove)){
        saved_input(s,a);
        return;
    }
    if(a==PF_SEARCH){
        if((s->opened==1||saved_screen(s->opened))&&global_match_buffer_available(s)){
            s->global_query[0]='\0';
            s->global_query_length=0;
            s->global_hide_other_languages=0;
            s->query[0]='\0';
            s->query_length=0;
            s->hide_other_languages=0;
            open_global_search(s);
        }else if(s->opened==2&&match_buffer_available(s)){
            open_platform_search(s);
        }else if(s->opened==4){
            load_global_query(s);
            open_global_search(s);
        }
        return;
    }
    if(s->opened==1){
        unsigned first=first_platform(s);
        uint32_t count=PF_CATALOG_SYSTEM_COUNT+first;
        uint32_t index=s->platform_index;
        if(!index&&s->platform){
            index=s->platform+first_platform(s);
        }
        if(a==PF_BACK){
            s->opened=0;
            return;
        }
        if(a==PF_UP||a==PF_DOWN){
            if(a==PF_UP&&index){
                index--;
            }else if(a==PF_DOWN&&index+1<count){
                index++;
            }
        }else if(first==1u&&(a==PF_LEFT||a==PF_RIGHT)){
            uint32_t platform_index=index?index-1u:0;
            pf_list_move(&platform_index,PF_CATALOG_SYSTEM_COUNT,a);
            index=platform_index+1u;
        }else if(a==PF_PAGE_PREV||a==PF_PAGE_NEXT||a==PF_LEFT||a==PF_RIGHT){
            int direction=a==PF_PAGE_PREV||a==PF_LEFT?-1:1;
            index=pf_list_page_move(index,count,direction);
        }
        focus_platform_row(s,index);
        if(a==PF_ACCEPT){
            if(!index){
                if(global_match_buffer_available(s)){
                    s->query[0]='\0';
                    s->query_length=0;
                    s->hide_other_languages=0;
                    s->global_query[0]='\0';
                    s->global_query_length=0;
                    s->global_hide_other_languages=0;
                    open_global_search(s);
                }
            }else if(index<first){
                s->opened=index==1?PF_SCREEN_FAVORITES:PF_SCREEN_RECENT;
                s->saved_index=0;
                pf_saved_refresh(s,NULL);
            }else if(s->counts[index-first]){
                s->opened=2;
                s->global_scope=0;
                s->global_parent=0;
                s->game_index=1;
                s->query[0]='\0';
                s->query_length=0;
                s->hide_other_languages=0;
                s->search_index=0;
                rebuild_matches(s);
            }
        }
        return;
    }
    if(s->opened==2){
        uint32_t total=visible_game_count(s);
        if(a==PF_ACCEPT&&s->game_index>0&&s->game_index<=total){
            open_details(s,0,s->game_index);
            return;
        }
        if(a==PF_BACK){
            s->opened=1;
            s->query[0]='\0';
            s->query_length=0;
            s->hide_other_languages=0;
            s->global_scope=0;
            s->search_index=0;
            s->remembered_col=0;
            s->game_index=0;
            focus_platform_row(s,s->platform+first_platform(s));
            rebuild_matches(s);
            return;
        }
        if(a==PF_UP&&s->game_index){
            s->game_index--;
        }else if(a==PF_DOWN&&s->game_index<total){
            s->game_index++;
        }else if(a==PF_LEFT){
            if(s->game_index>1){
                s->game_index=s->game_index>PF_LAUNCHER_PAGE_ROWS
                    ?s->game_index-PF_LAUNCHER_PAGE_ROWS:1;
            }
        }else if(a==PF_RIGHT){
            if(s->game_index<total){
                uint32_t remaining=total-s->game_index;
                s->game_index+=remaining>PF_LAUNCHER_PAGE_ROWS
                    ?PF_LAUNCHER_PAGE_ROWS:remaining;
            }
        }else if(a==PF_PAGE_PREV){
            s->game_index=pf_list_page_move(s->game_index,total+1u,-1);
        }else if(a==PF_PAGE_NEXT){
            s->game_index=pf_list_page_move(s->game_index,total+1u,1);
        }else if(a==PF_ACCEPT&&s->game_index==0){
            if(match_buffer_available(s)){
                open_platform_search(s);
            }
        }
        return;
    }
    if(s->opened==6){
        if(a==PF_BACK){
            s->opened=details_parent(s);
            s->global_parent=0;
            restore_parent(s);
            return;
        }
        if(a==PF_UP){
            s->details_focus=0;
        }else if(a==PF_DOWN){
            s->details_focus=1;
        }else if(a==PF_ACCEPT&&s->details_focus==1){
            request_play(s);
        }else if(a==PF_ACCEPT&&s->details_focus==0){
            char id[PF_GS_MAX_GAME_ID+1u];
            int favorite;
            int enabled;
            const char *reason=details_favorite_eval(s,id,&favorite,&enabled);
            if(enabled){
                pf_gs_status status=pf_gs_set_favorite(s->gaming,id,!favorite);
                s->gaming_action_status=status;
                if(status==PF_GS_OK){
                    s->gaming_dirty=1;
                    s->details_revision=s->gaming->revision;
                    s->details_favorites=s->gaming->favorite_count;
                    s->details_favorite=!favorite;
                }
            }else if(reason==favorites_unavailable){
                /* Shown unavailable when pressed: stays so for the visit. */
                s->gaming_action_status=PF_GS_INVALID;
            }
        }
        return;
    }
    if(s->opened==4){
        if(a==PF_BACK){
            s->opened=1;
            s->global_scope=0;
            s->query[0]='\0';
            s->query_length=0;
            s->hide_other_languages=0;
            s->global_index=0;
            s->global_query[0]='\0';
            s->global_query_length=0;
            s->global_hide_other_languages=0;
            focus_platform_row(s,0);
            s->search_index=0;
            s->remembered_col=0;
            rebuild_matches(s);
            return;
        }
        if(a==PF_UP&&s->global_index){
            s->global_index--;
        }else if(a==PF_DOWN&&s->global_index<s->match_count){
            s->global_index++;
        }else if(a==PF_LEFT||a==PF_PAGE_PREV){
            s->global_index=pf_list_page_move(s->global_index,s->match_count+1u,-1);
        }else if(a==PF_RIGHT||a==PF_PAGE_NEXT){
            s->global_index=pf_list_page_move(s->global_index,s->match_count+1u,1);
        }else if(a==PF_ACCEPT){
            if(!s->global_index){
                if(match_buffer_available(s)){
                    open_global_search(s);
                }
            }else{
                open_details(s,1,s->global_index);
            }
        }
        return;
    }
    if(a==PF_BACK){
        s->opened=s->global_scope?4:2;
        if(!s->global_scope){
            s->game_index=s->match_count?1:0;
        }
        return;
    }
    if(a==PF_UP||a==PF_DOWN||a==PF_LEFT||a==PF_RIGHT){
        move_search_focus(s,a);
        return;
    }
    if(a==PF_ACCEPT){
        if(s->search_index==PF_SEARCH_DONE){
            s->opened=s->global_scope?4:2;
            if(!s->global_scope){
                s->game_index=s->match_count?1:0;
            }
            rebuild_matches(s);
            return;
        }
        edit_search_query(s);
    }
}
static void icon(pf_surface *s,int x,int y,unsigned i,uint32_t c){
    pf_round_rect(s,x,y,60,60,12,PF_COLOR_ICON);
    if(i==0){
        pf_round_rect(s,x+9,y+16,42,29,10,c);
        pf_round_rect(s,x+12,y+19,36,23,7,PF_COLOR_ICON);
        pf_rect(s,x+17,y+29,13,3,c);pf_rect(s,x+22,y+24,3,13,c);
        pf_rect(s,x+36,y+25,4,4,c);pf_rect(s,x+41,y+34,4,4,c);
    }else if(i==1){
        for(int j=0;j<4;j++) pf_round_rect(s,x+12+j%2*20,y+12+j/2*20,16,16,3,c);
    }else if(i==2){
        pf_round_rect(s,x+9,y+13,42,34,5,c);pf_round_rect(s,x+12,y+16,36,28,3,PF_COLOR_ICON);
        for(int j=0;j<8;j++){pf_rect(s,x+18+j,y+22+j,3,3,c);pf_rect(s,x+18+j,y+36-j,3,3,c);}
        pf_rect(s,x+31,y+36,11,3,c);
    }else{
        pf_rect(s,x+28,y+12,4,36,c);pf_rect(s,x+12,y+28,36,4,c);
        pf_round_rect(s,x+23,y+23,14,14,7,c);
        pf_round_rect(s,x+8,y+25,10,10,5,c);pf_round_rect(s,x+42,y+25,10,10,5,c);
        pf_round_rect(s,x+25,y+8,10,10,5,c);pf_round_rect(s,x+25,y+42,10,10,5,c);
    }
}
static void platform_icon(pf_surface *s,unsigned i,int y,uint32_t accent){
    if(i==0){
        pf_rect(s,35,y+7,16,24,accent);
        pf_rect(s,38,y+10,10,9,PF_COLOR_SURFACE);
        pf_rect(s,38,y+23,4,3,PF_COLOR_SURFACE);
    }else if(i==10){
        pf_round_rect(s,34,y+9,20,20,10,accent);
        pf_round_rect(s,41,y+16,6,6,3,PF_COLOR_SURFACE);
    }else if(i==2||i==3||i==4||i==5||i==8||i==13){
        pf_round_rect(s,35,y+7,17,24,3,accent);
        pf_rect(s,38,y+10,11,9,PF_COLOR_SURFACE);
        pf_rect(s,38,y+23,5,2,PF_COLOR_SURFACE);
        pf_rect(s,46,y+23,3,3,PF_COLOR_SURFACE);
    }else{
        pf_round_rect(s,33,y+12,23,15,5,accent);
        pf_rect(s,37,y+18,7,2,PF_COLOR_SURFACE);
        pf_rect(s,39,y+15,2,8,PF_COLOR_SURFACE);
        pf_rect(s,48,y+17,3,3,PF_COLOR_SURFACE);
    }
}
static void rom_count(char *out,size_t size,uint32_t n){
    snprintf(out,size,"%lu %s",(unsigned long)n,n==1?"ROM":"ROMS");
}
/* Launcher footers use the brand accent for an enabled A. */
static void pf_footer_launcher(pf_surface *s,const char *a_label,int a_enabled,const char *reason){
    pf_footer(s,a_label,a_enabled,PF_COLOR_GAMING,reason);
}
static void draw_tools_icon(pf_surface *s,int y,int focused);
/* Tools-row summaries share the count column: right edge 604, at most 21 cells. */
static void draw_tools_summary_text(pf_surface *s,int y,const char *summary){
    unsigned cells=pf_text_cells(summary);
    if(cells>21u){
        cells=21u;
    }
    int x=604-(int)cells*PF_TEXT_ADVANCE*2;
    pf_text_draw_fit(s,x,y+10,summary,2,PF_COLOR_MUTED,21);
}
static void draw_favorite_star(pf_surface *s,int x,int y,int filled);

static const char *saved_name(int recent){
    return recent?"RECENT":"FAVORITES";
}

static void entry_count(char *out,size_t size,size_t count){
    snprintf(out,size,"%lu %s",(unsigned long)count,count==1?"ENTRY":"ENTRIES");
}
static void draw_platforms(pf_surface *s,const pf_launcher *st){
    char info[64];
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"PLATFORMS",3,PF_COLOR_GAMING);
    rom_count(info,sizeof info,st->catalog->count);
    pf_text_draw_right(s,604,88,info,2,PF_COLOR_MUTED);
    unsigned focus=st->platform_index;
    if(!focus&&st->platform){
        focus=st->platform+first_platform(st);
    }
    unsigned start=pf_list_page_start(focus);
    unsigned first=first_platform(st);
    unsigned total=PF_CATALOG_SYSTEM_COUNT+first;
    for(unsigned slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<total;slot++){
        unsigned index=start+slot;
        int y=pf_list_row(s,slot,index==focus);
        if(!index){
            draw_tools_icon(s,y,index==focus);
            pf_text_draw(s,65,y+10,"SEARCH ALL GAMES",2,PF_COLOR_TEXT);
            char summary[64];
            if(!global_match_buffer_available(st)){
                snprintf(summary,sizeof summary,"SEARCH NEEDS BUFFER");
            }else if(st->query_length&&st->hide_other_languages){
                snprintf(summary,sizeof summary,"\"%s\"  NO OTHER LANG",st->query);
            }else if(st->query_length){
                snprintf(summary,sizeof summary,"\"%s\"",st->query);
            }else if(st->hide_other_languages){
                snprintf(summary,sizeof summary,"NO OTHER LANG");
            }else{
                snprintf(summary,sizeof summary,"ALL PLATFORMS");
            }
            draw_tools_summary_text(s,y,summary);
            continue;
        }
        if(index<first){
            int recent=index==2u;
            size_t count=recent?st->gaming->history_count:st->gaming->favorite_count;
            if(count>(recent?PF_GS_MAX_HISTORY:PF_GS_MAX_FAVORITES)){
                strcpy(info,"UNAVAILABLE");
            }else{
                entry_count(info,sizeof info,count);
            }
            if(recent){
                uint32_t color=index==focus?PF_COLOR_GAMING:PF_COLOR_MUTED;
                pf_round_rect(s,37,y+10,18,18,8,color);
                pf_round_rect(s,39,y+12,14,14,6,index==focus?PF_COLOR_FOCUS:PF_COLOR_SURFACE);
                pf_rect(s,45,y+13,2,7,color);
                pf_rect(s,45,y+18,6,2,color);
            }else{
                draw_favorite_star(s,38,y+10,1);
            }
            pf_text_draw(s,65,y+10,saved_name(recent),2,PF_COLOR_TEXT);
            pf_text_draw_right(s,604,y+10,info,2,PF_COLOR_MUTED);
            continue;
        }
        unsigned platform=index-first;
        platform_icon(s,platform,y,index==focus?PF_COLOR_GAMING:PF_COLOR_MUTED);
        pf_text_draw(s,65,y+10,systems[platform],2,PF_COLOR_TEXT);
        rom_count(info,sizeof info,st->counts[platform]);
        pf_text_draw_right(s,604,y+10,info,2,PF_COLOR_MUTED);
    }
    pf_list_hint(s,focus,total,"EMPTY CATALOG");
    pf_list_page_indicator(s,focus,total);
    if(!focus){
        pf_footer_launcher(s,"SEARCH",
                           global_match_buffer_available(st),
                           global_match_buffer_available(st)?NULL:"SEARCH NEEDS A MATCH BUFFER");
    }else if(focus<first||st->counts[focus-first]){
        pf_footer_launcher(s,"SELECT",1,NULL);
    }else{
        pf_footer_launcher(s,"SELECT",0,"NO GAMES ON THIS PLATFORM");
    }
}
static uint32_t visible_game_count(const pf_launcher *st){
    if(st->matches&&st->match_capacity>=st->counts[st->platform]){
        return st->match_count;
    }
    return st->counts[st->platform];
}

static void draw_tools_icon(pf_surface *s,int y,int focused){
    uint32_t color=focused?PF_COLOR_GAMING:PF_COLOR_MUTED;
    pf_round_rect(s,38,y+12,14,12,6,color);
    pf_rect(s,50,y+23,7,3,color);
}

static void draw_tools_summary(pf_surface *s,const pf_launcher *st,int y){
    char summary[64];
    if(!st->query_length&&!st->hide_other_languages){
        snprintf(summary,sizeof summary,"ALL TITLES");
    }else if(st->query_length&&st->hide_other_languages){
        snprintf(summary,sizeof summary,"\"%s\"  NO OTHER LANG",st->query);
    }else if(st->query_length){
        snprintf(summary,sizeof summary,"\"%s\"",st->query);
    }else{
        snprintf(summary,sizeof summary,"NO OTHER LANG");
    }
    draw_tools_summary_text(s,y,summary);
}

static void draw_tools_row(pf_surface *s,const pf_launcher *st,unsigned slot){
    int y=pf_list_row(s,slot,st->game_index==0);
    draw_tools_icon(s,y,st->game_index==0);
    pf_text_draw(s,65,y+10,"SEARCH AND FILTER",2,PF_COLOR_TEXT);
    draw_tools_summary(s,st,y);
}

static void draw_games(pf_surface *s,const pf_launcher *st){
    char title[PF_CATALOG_MAX_STRING+1],info[64];
    uint32_t count=visible_game_count(st);
    uint32_t total=st->counts[st->platform];
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,systems[st->platform],3,PF_COLOR_GAMING);
    if(st->query_length||st->hide_other_languages){
        snprintf(info,sizeof info,"%lu OF %lu ROMS",
                 (unsigned long)count,(unsigned long)total);
    }else{
        rom_count(info,sizeof info,count);
    }
    pf_text_draw_right(s,604,88,info,2,PF_COLOR_MUTED);

    uint32_t start=pf_list_page_start(st->game_index);
    for(uint32_t slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<=count;slot++){
        uint32_t index=start+slot;
        if(index==0){
            draw_tools_row(s,st,slot);
            continue;
        }
        int y=pf_list_row(s,slot,index==st->game_index);
        uint32_t record;
        pf_game game;
        int readable=row_game(st,0,index,&record,&game,title,0);
        pf_text_draw_fit(s,34,y+5,readable?title:"UNREADABLE ENTRY",2,
                         readable?PF_COLOR_TEXT:PF_COLOR_MUTED,TITLE_CELLS);
        pf_text_draw(s,34,y+23,systems[st->platform],1,PF_COLOR_MUTED);
    }
    uint32_t rows=count+1u;
    if(count){
        pf_list_hint(s,st->game_index,rows,NULL);
        pf_list_page_indicator(s,st->game_index,rows);
        if(start>0&&(st->query_length||st->hide_other_languages)){
            pf_rect(s,PF_MARGIN,PF_LIST_HINT_Y,PF_CONTENT_W-160,8,PF_COLOR_BG);
            pf_text_draw_fit(s,PF_MARGIN,PF_LIST_HINT_Y,
                             "FILTERED  UP TO SEARCH/FILTER  L1 R1 PAGE  Y SEARCH  B BACK",
                             1,PF_COLOR_MUTED,64);
        }
    }else{
        pf_list_hint(s,0,0,"NO MATCHING TITLES");
    }
    if(st->game_index==0){
        pf_footer_launcher(s,"SEARCH",match_buffer_available(st),
                           match_buffer_available(st)?NULL:"SEARCH NEEDS A MATCH BUFFER");
    }else if(!count){
        pf_footer_launcher(s,"DETAILS",0,"NO MATCHING TITLES");
    }else if(!row_openable(st,0,st->game_index)){
        pf_footer_launcher(s,"DETAILS",0,"UNREADABLE ENTRY");
    }else{
        pf_footer_launcher(s,"DETAILS",1,NULL);
    }
}
static void draw_search_key(pf_surface *s,int x,int y,int width,const char *label,
                            int focused,unsigned max_cells){
    int border=focused?PF_COLOR_GAMING:PF_COLOR_BORDER;
    int inset=focused?2:1;
    pf_round_rect(s,x,y,width,38,5,border);
    pf_round_rect(s,x+inset,y+inset,width-2*inset,38-2*inset,4,
                  focused?PF_COLOR_FOCUS:PF_COLOR_SURFACE);
    int label_cells=(int)pf_text_cells(label);
    if(label_cells>(int)max_cells){
        label_cells=(int)max_cells;
    }
    int label_x=x+(width-label_cells*12)/2;
    pf_text_draw_fit(s,label_x,y+10,label,2,PF_COLOR_TEXT,max_cells);
}

static void draw_global_tools_row(pf_surface *s,const pf_launcher *st,unsigned slot){
    int y=pf_list_row(s,slot,st->global_index==0);
    draw_tools_icon(s,y,st->global_index==0);
    pf_text_draw(s,65,y+10,"SEARCH AND FILTER",2,PF_COLOR_TEXT);
    char summary[64];
    if(!match_buffer_available(st)){
        snprintf(summary,sizeof summary,"SEARCH NEEDS BUFFER");
    }else if(!st->query_length&&!st->hide_other_languages){
        snprintf(summary,sizeof summary,"ALL PLATFORMS");
    }else if(st->query_length&&st->hide_other_languages){
        snprintf(summary,sizeof summary,"\"%s\"  NO OTHER LANG",st->query);
    }else if(st->query_length){
        snprintf(summary,sizeof summary,"\"%s\"",st->query);
    }else{
        snprintf(summary,sizeof summary,"NO OTHER LANG");
    }
    draw_tools_summary_text(s,y,summary);
}
static void draw_global_results(pf_surface *s,const pf_launcher *st){
    char info[64],title[PF_CATALOG_MAX_STRING+1];
    snprintf(info,sizeof info,"%lu OF %lu ROMS",(unsigned long)st->match_count,
             (unsigned long)st->catalog->count);
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,"ALL GAMES",3,PF_COLOR_GAMING);
    pf_text_draw_right(s,604,88,info,2,PF_COLOR_MUTED);
    uint32_t rows=st->match_count+1u;
    uint32_t start=pf_list_page_start(st->global_index);
    for(uint32_t slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<rows;slot++){
        uint32_t index=start+slot;
        if(!index){
            draw_global_tools_row(s,st,slot);
            continue;
        }
        int y=pf_list_row(s,slot,index==st->global_index);
        uint32_t record;
        pf_game game;
        int readable=row_game(st,1,index,&record,&game,title,0);
        pf_text_draw_fit(s,34,y+5,readable?title:"UNREADABLE ENTRY",2,
                         readable?PF_COLOR_TEXT:PF_COLOR_MUTED,TITLE_CELLS);
        unsigned platform=readable?game.system:0;
        pf_text_draw(s,34,y+23,systems[platform],1,PF_COLOR_MUTED);
    }
    if(st->match_count){
        pf_list_hint(s,st->global_index,rows,NULL);
        pf_list_page_indicator(s,st->global_index,rows);
        if(start>0&&(st->query_length||st->hide_other_languages)){
            pf_rect(s,PF_MARGIN,PF_LIST_HINT_Y,PF_CONTENT_W-160,8,PF_COLOR_BG);
            pf_text_draw_fit(s,PF_MARGIN,PF_LIST_HINT_Y,
                             "FILTERED  UP TO SEARCH/FILTER  L1 R1 PAGE  Y SEARCH  B BACK",
                             1,PF_COLOR_MUTED,64);
        }
    }else{
        pf_list_hint(s,0,0,"NO MATCHING TITLES");
    }
    if(st->global_index==0){
        pf_footer_launcher(s,"SEARCH",match_buffer_available(st),
                           match_buffer_available(st)?NULL:"SEARCH NEEDS A MATCH BUFFER");
    }else if(!row_openable(st,1,st->global_index)){
        pf_footer_launcher(s,"DETAILS",0,"UNREADABLE ENTRY");
    }else{
        pf_footer_launcher(s,"DETAILS",1,NULL);
    }
}
static void draw_saved(pf_surface *s,const pf_launcher *st){
    int recent=st->opened==PF_SCREEN_RECENT;
    const char *name=saved_name(recent);
    uint32_t count=pf_saved_count(st);
    uint32_t focus=st->saved_index;
    char info[64];
    pf_text_draw(s,PF_MARGIN,PF_LIST_TITLE_Y,name,3,PF_COLOR_GAMING);
    if(st->saved_list->valid){
        entry_count(info,sizeof info,count);
        pf_text_draw_right(s,604,88,info,2,PF_COLOR_MUTED);
    }
    if(st->gaming_save_status!=PF_GS_OK){
        snprintf(info,sizeof info,"FAVORITES NOT SAVED (%s)",
                 pf_gs_status_name(st->gaming_save_status));
        pf_text_draw(s,PF_MARGIN,106,info,1,PF_COLOR_MUTED);
    }
    const char *empty=recent?"NO RECENT GAMES":"NO FAVORITES";
    if(!st->saved_list->valid){
        empty="LIST UNAVAILABLE";
    }
    const char *action="DETAILS";
    const char *reason=empty;
    int enabled=0;
    uint32_t start=pf_list_page_start(focus);
    for(uint32_t slot=0;slot<PF_LIST_PAGE_ROWS&&start+slot<count;slot++){
        uint32_t row=start+slot;
        int y=pf_list_row(s,slot,row==focus);
        char title[PF_CATALOG_MAX_STRING+1u];
        uint32_t record;
        pf_game game;
        const char *id=pf_saved_id(st,row);
        int readable=row_game(st,0,row,&record,&game,title,0);
        int missing=id&&st->saved_list->records[row]==UINT32_MAX;
        const char *label=readable?title:"UNREADABLE ENTRY";
        const char *subtitle=readable?systems[game.system]:"";
        if(missing){
            const char *path=strrchr(id,':');
            label=path?path+1:id;
            subtitle="MISSING";
        }
        pf_text_draw_fit(s,34,y+5,label,2,readable?PF_COLOR_TEXT:PF_COLOR_MUTED,TITLE_CELLS);
        pf_text_draw(s,34,y+23,subtitle,1,PF_COLOR_MUTED);
        if(row==focus){
            enabled=readable;
            reason=readable?NULL:missing?"GAME MISSING":"UNREADABLE ENTRY";
            if(missing&&!recent){
                enabled=1;
                action=st->confirm_remove?"CONFIRM":"REMOVE";
                reason=st->confirm_remove?"REMOVE MISSING FAVORITE?":"GAME MISSING";
            }
        }
    }
    if(!count){
        pf_text_draw(s,34,pf_list_row_y(0)+10,empty,2,PF_COLOR_MUTED);
    }
    pf_list_hint(s,focus,count,NULL);
    if(st->confirm_remove||!global_match_buffer_available(st)){
        pf_rect(s,PF_MARGIN,PF_LIST_HINT_Y,340,8,PF_COLOR_BG);
        const char *hint=st->confirm_remove?"A CONFIRM  B CANCEL":"L1 R1 PAGE  Y NEEDS BUFFER";
        pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,hint,1,PF_COLOR_MUTED);
    }
    pf_list_page_indicator(s,focus,count);
    pf_footer_actions(s,action,enabled,PF_COLOR_GAMING,st->confirm_remove?"CANCEL":"BACK",reason);
}
static void draw_favorite_star(pf_surface *s,int x,int y,int filled){
    const uint32_t color=filled?PF_COLOR_GAMING:PF_COLOR_MUTED;
    pf_rect(s,x+6,y,5,4,color);
    pf_rect(s,x+4,y+4,9,4,color);
    pf_rect(s,x,y+7,17,4,color);
    pf_rect(s,x+2,y+11,6,4,color);
    pf_rect(s,x+9,y+11,6,4,color);
    pf_rect(s,x+1,y+15,5,3,color);
    pf_rect(s,x+11,y+15,5,3,color);
    if(!filled){
        pf_rect(s,x+5,y+7,7,4,PF_COLOR_FOCUS);
    }
}
static void draw_detail_value(pf_surface *s,int y,const char *label,const char *value){
    unsigned cells=pf_text_cells(value);
    if(cells>30u){
        cells=30u;
    }
    pf_text_draw(s,34,y,label,2,PF_COLOR_MUTED);
    pf_text_draw_fit(s,604-(int)cells*12,y,value,2,PF_COLOR_TEXT,30);
}
static void draw_details(pf_surface *s,const pf_launcher *st){
    pf_game game={0};
    char path[PF_CATALOG_MAX_STRING+1u];
    char title[PF_CATALOG_MAX_STRING+1u];
    char *base;
    int readable=details_game(st,&game,path)
        &&pf_catalog_string(st->catalog,game.title,title,sizeof title);
    if(!readable){
        snprintf(title,sizeof title,"UNREADABLE ENTRY");
        snprintf(path,sizeof path,"UNKNOWN");
    }
    /* Evaluate Play before the CORE row reuses path for the core name. */
    char text[48];
    const char *disabled = play_reason(st, readable, game.system, path, text);
    base=strrchr(path,'/');
    base=base?base+1:path;
    pf_text_draw_fit(s,PF_MARGIN,PF_LIST_TITLE_Y,title,3,PF_COLOR_GAMING,32);
    draw_detail_value(s,112,"PLATFORM",readable?systems[game.system]:"UNKNOWN");
    draw_detail_value(s,151,"FILE",base);
    draw_detail_value(s,190,"LANGUAGE","UNKNOWN");
    pf_text_draw(s,34,210,"NO DEVICE METADATA",1,PF_COLOR_MUTED);
    draw_detail_value(s,235,"REGION","UNKNOWN");
    pf_text_draw(s,34,255,"NO DEVICE METADATA",1,PF_COLOR_MUTED);
    const pf_emulator_entry *entry = NULL;
    const char *core = "NOT CONFIGURED";
    if (readable && pf_emulator_lookup(st->emulators, game.system, &entry) == PF_EMULATOR_OK) {
        if (entry->core.length) {
            memcpy(path, entry->core.data, entry->core.length);
            path[entry->core.length] = 0;
            core = path;
        } else {
            core = "STANDALONE";
        }
    }
    draw_detail_value(s,280,"CORE",core);
    if(st->gaming_save_status!=PF_GS_OK){
        char status[64];
        snprintf(status,sizeof status,"FAVORITES NOT SAVED (%s)",
                 pf_gs_status_name(st->gaming_save_status));
        pf_text_draw_fit(s,34,306,status,1,PF_COLOR_MUTED,71);
    }
    int favorite=0;
    int favorite_enabled=0;
    const char *favorite_reason = readable ? details_favorite_eval(st,NULL,&favorite,
                                                                   &favorite_enabled)
                                           : "GAME ENTRY CHANGED";
    int favorite_y=336;
    pf_list_row(s,5,st->details_focus==0);
    draw_favorite_star(s,38,favorite_y+10,favorite);
    pf_text_draw(s,65,favorite_y+10,
                 favorite?"REMOVE FROM FAVORITES":"ADD TO FAVORITES",2,
                 favorite_enabled?PF_COLOR_TEXT:PF_COLOR_MUTED);
    if(!favorite_enabled&&favorite_reason){
        pf_text_draw_right(s,604,favorite_y+14,favorite_reason,1,PF_COLOR_MUTED);
    }
    pf_list_row(s,6,st->details_focus==1);
    pf_text_draw(s,65,378,"PLAY",2,disabled ? PF_COLOR_MUTED : PF_COLOR_TEXT);
    if (disabled) {
        pf_text_draw_right(s,604,389,disabled,1,PF_COLOR_MUTED);
    }
    if (readable && st->last_play_id[0] && !strcmp(st->last_play_id,st->details_id)) {
        const char *last = st->last_play_outcome == PF_GS_SUCCESS ? "LAST PLAY SUCCESS"
            : st->last_play_outcome == PF_GS_CANCELLED ? "LAST PLAY CANCELLED" : "LAST PLAY FAILED";
        pf_text_draw_right(s,604,306,last,1,PF_COLOR_MUTED);
    }
    const char *action_label=st->details_focus==0
        ?(favorite?"REMOVE":"ADD"):"PLAY";
    const char *reason=st->details_focus==0?favorite_reason:disabled;
    int enabled=st->details_focus==0?favorite_enabled:!disabled;
    pf_footer_launcher(s,action_label,enabled,reason);
}
static void draw_search(pf_surface *s,const pf_launcher *st){
    static const char keys[PF_SEARCH_KEY_COUNT+1]=
        "ABCDEFGHIJ" "KLMNOPQRST" "UVWXYZ0123" "456789.-'&";
    static const char *const actions[]={"SPACE","DELETE","CLEAR","DONE"};
    static const unsigned action_columns[]={0,3,5,7};
    static const unsigned action_widths[]={3,2,2,3};
    char title[128],count[48];
    if(st->global_scope){
        snprintf(title,sizeof title,"SEARCH ALL GAMES");
    }else{
        snprintf(title,sizeof title,"SEARCH %s",systems[st->platform]);
    }
    pf_text_draw_fit(s,PF_MARGIN,PF_LIST_TITLE_Y,title,3,PF_COLOR_GAMING,43);
    snprintf(count,sizeof count,"%lu MATCH%s",(unsigned long)st->match_count,
             st->match_count==1?"":"ES");
    pf_text_draw_right(s,604,88,count,2,PF_COLOR_MUTED);

    pf_round_rect(s,PF_MARGIN,PF_LIST_Y,PF_CONTENT_W,PF_LIST_ROW_H,5,PF_COLOR_BORDER);
    pf_round_rect(s,PF_MARGIN+1,PF_LIST_Y+1,PF_CONTENT_W-2,PF_LIST_ROW_H-2,
                  4,PF_COLOR_SURFACE);
    if(st->query_length){
        pf_text_draw(s,34,PF_LIST_Y+10,st->query,2,PF_COLOR_TEXT);
    }else{
        pf_text_draw(s,34,PF_LIST_Y+10,"TYPE TO FILTER TITLES",2,PF_COLOR_MUTED);
    }
    int cursor_x=34;
    if(st->query_length){
        cursor_x+=(int)st->query_length*12;
    }else{
        cursor_x+=(int)pf_text_cells("TYPE TO FILTER TITLES")*12;
    }
    pf_rect(s,cursor_x,PF_LIST_Y+9,8,18,PF_COLOR_GAMING);

    for(unsigned key=0;key<PF_SEARCH_KEY_COUNT;key++){
        unsigned row=key/10;
        unsigned column=key%10;
        int x=27+(int)column*59;
        int y=pf_list_row_y(row+1);
        char label[2]={keys[key],0};
        draw_search_key(s,x,y,55,label,st->search_index==key,1);
    }
    for(unsigned action=0;action<4;action++){
        int x=27+(int)action_columns[action]*59;
        int width=(int)action_widths[action]*59-4;
        int y=pf_list_row_y(5);
        draw_search_key(s,x,y,width,actions[action],
                        st->search_index==PF_SEARCH_SPACE+action,
                        (unsigned)(width/12-1));
    }

    int language_y=pf_list_row(s,6,st->search_index==PF_SEARCH_LANGUAGE);
    pf_text_draw(s,34,language_y+10,"LANGUAGE",2,
                 st->search_index==PF_SEARCH_LANGUAGE?PF_COLOR_TEXT:PF_COLOR_MUTED);
    pf_text_draw_right(s,604,language_y+10,
                       st->hide_other_languages?"HIDE OTHER LANGUAGES":"ALL",2,
                       st->search_index==PF_SEARCH_LANGUAGE?PF_COLOR_TEXT:PF_COLOR_MUTED);
    pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,"A TYPE  B KEEP AND RETURN  Y NO-OP",
                 1,PF_COLOR_MUTED);

    const char *label=st->search_index<PF_SEARCH_KEY_COUNT?"TYPE":"SELECT";
    int enabled=1;
    char disabled_reason[48];
    const char *reason=NULL;
    if(st->search_index<PF_SEARCH_KEY_COUNT){
        enabled=st->query_length<PF_LAUNCHER_QUERY_MAX;
        if(!enabled){
            snprintf(disabled_reason,sizeof disabled_reason,
                     "SEARCH IS LIMITED TO %u CHARACTERS",
                     (unsigned)PF_LAUNCHER_QUERY_MAX);
            reason=disabled_reason;
        }
    }else if(st->search_index==PF_SEARCH_SPACE){
        enabled=can_insert_space(st);
        if(!enabled&&st->query_length>=PF_LAUNCHER_QUERY_MAX){
            snprintf(disabled_reason,sizeof disabled_reason,
                     "SEARCH IS LIMITED TO %u CHARACTERS",
                     (unsigned)PF_LAUNCHER_QUERY_MAX);
            reason=disabled_reason;
        }else if(!enabled&&st->query_length==0){
            reason="SPACE CANNOT BE FIRST";
        }else if(!enabled){
            reason="NO REPEATED SPACES";
        }
    }
    pf_footer_launcher(s,label,enabled,reason);
}

void pf_launcher_draw_normalized(pf_surface *s,const pf_launcher *st){
    pf_clear(s,PF_COLOR_BG);
    pf_header(s,"DESKTOP");
    switch(normalized_screen(st)){
    case PF_SCREEN_FAVORITES:
    case PF_SCREEN_RECENT:
        draw_saved(s,st);
        break;
    case PF_SCREEN_PLATFORMS:
        draw_platforms(s,st);
        break;
    case PF_SCREEN_GAMES:
        draw_games(s,st);
        break;
    case PF_SCREEN_SEARCH:
        draw_search(s,st);
        break;
    case PF_SCREEN_GLOBAL_RESULTS:
        draw_global_results(s,st);
        break;
    case PF_SCREEN_DETAILS:
        draw_details(s,st);
        break;
    case PF_SCREEN_APPS:
    case PF_SCREEN_APP_DETAILS:
    case PF_SCREEN_APPS_ERROR:
        pf_apps_draw(s, st);
        break;
    case PF_SCREEN_MODE:
        if (st->selected == PF_MODE_CONNECTED && st->connected_menu) {
            pf_connected_menu_draw(s, st->connected_menu, NULL);
            break;
        }
        pf_text_draw(s,24,120,names[st->selected],4,pf_mode_accent(st->selected));
        const char *backend = st->selected==0 ? "NO CATALOG LOADED" : "BACKEND NOT CONNECTED";
        pf_text_draw(s,24,190,backend,2,PF_COLOR_TEXT);
        pf_text_draw(s,24,230,"PRESS B TO RETURN",2,PF_COLOR_MUTED);
        pf_footer_launcher(s,"SELECT",0,"NOTHING TO SELECT");
        break;
    case PF_SCREEN_HOME:
        for(unsigned i=0;i<4;i++){
            int x=24+(i%2)*306,y=80+(i/2)*173;
            pf_round_rect(s,x,y,286,154,13,i==st->selected?pf_mode_accent(i):PF_COLOR_BORDER);
            pf_round_rect(s,x+2,y+2,282,150,11,i==st->selected?PF_COLOR_FOCUS:PF_COLOR_SURFACE);
            icon(s,x+18,y+15,i,pf_mode_accent(i));
            pf_text_draw(s,x+18,y+90,names[i],3,PF_COLOR_TEXT);
            pf_text_draw(s,x+18,y+120,desc[i],2,PF_COLOR_MUTED);
        }
        pf_footer_launcher(s,"SELECT",1,NULL);
        break;
    }
}
