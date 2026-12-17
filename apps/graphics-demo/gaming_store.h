#ifndef PF_DESKTOP_GAMING_STORE_H
#define PF_DESKTOP_GAMING_STORE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pf_launcher.h"

/* Desktop adapter options; the portable launcher never parses argv or writes files. */
typedef struct {
    const char *catalog_path; /* NULL starts without a catalog. */
    const char *gaming_root;  /* NULL disables favorites; never derived from other options. */
    const char *rom_root_id;  /* STORAGE contract default "main". */
    const char *apps_index;
    const char *emulator_file;
    const char *emulator_root;
    const char *rom_root;
    const char *save_root;    /* Q30: per-game save directories; requires the emulator trio. */
    const char *emulator_meta_file;
} pf_desktop_options;

/* Matches "--name VALUE" or "--name=VALUE". A separate VALUE must not start with '-'
 * (an option is never taken as a value); the joined form spells any non-empty value.
 * Returns 1 and sets *value on a match, -1 on a missing or empty value, 0 otherwise. */
static int pf_desktop_option_value(int argc,char **argv,int *i,const char *name,
                                   const char **value){
    size_t length=strlen(name);
    if(strncmp(argv[*i],name,length)){
        return 0;
    }
    if(argv[*i][length]=='='){
        *value=argv[*i]+length+1;
        return **value?1:-1;
    }
    if(argv[*i][length]){
        return 0;
    }
    if(*i+1>=argc||argv[*i+1][0]=='-'||!argv[*i+1][0]){
        return -1;
    }
    *value=argv[++*i];
    return 1;
}

/* Returns 0 on success, 2 on a usage error (reported on err when not NULL). */
static int pf_desktop_parse_args(int argc,char **argv,pf_desktop_options *options,FILE *err){
    *options = (pf_desktop_options){.rom_root_id = "main"};
    const struct {
        const char *name;
        const char **value;
    } flags[] = {
        {"--apps-index", &options->apps_index},
        {"--gaming-root", &options->gaming_root},
        {"--rom-root-id", &options->rom_root_id},
        {"--emulators", &options->emulator_file},
        {"--emulator-root", &options->emulator_root},
        {"--rom-root", &options->rom_root},
        {"--save-root", &options->save_root},
        {"--emulator-meta", &options->emulator_meta_file}
    };
    for(int i=1;i<argc;i++){
        int matched = 0;
        for (size_t j = 0; j < sizeof flags / sizeof *flags && !matched; j++) {
            matched = pf_desktop_option_value(argc,argv,&i,flags[j].name,flags[j].value);
        }
        if (matched < 0) {
            if (err) {
                fprintf(err,"Missing value for %s\n",argv[i]);
            }
            return 2;
        }
        if (matched) {
            continue;
        }
        if(argv[i][0]=='-'){
            if(err){
                fprintf(err,"Unknown option: %s\n",argv[i]);
            }
            return 2;
        }else if(!options->catalog_path){
            options->catalog_path=argv[i];
        }else{
            if(err){
                fprintf(err,"usage: %s [CATALOG] [--gaming-root DIR] [--rom-root-id ID]\n",
                        argv[0]);
            }
            return 2;
        }
    }
    unsigned supplied = !!options->emulator_file + !!options->emulator_root + !!options->rom_root;
    if (supplied && supplied != 3) {
        if (err) {
            fputs("Supply --emulators FILE, --emulator-root DIR and --rom-root DIR together.\n",
                  err);
        }
        return 2;
    }
    if (options->emulator_meta_file && !options->emulator_file) {
        if (err) fputs("--emulator-meta FILE requires --emulators FILE.\n", err);
        return 2;
    }
    if (options->save_root && !supplied) {
        if (err) {
            fputs("--save-root DIR requires --emulators, --emulator-root and --rom-root.\n", err);
        }
        return 2;
    }
    return 0;
}

/* Sets the ROM root ID and, only with an explicit gaming root, loads the store.
 * Returns the caller-owned store (also set as state->gaming) or NULL. */
static pf_gaming_state *pf_desktop_open_gaming(pf_launcher *state,
                                               const pf_desktop_options *options,FILE *err){
    state->rom_root_id=options->rom_root_id;
    state->gaming=NULL;
    state->saved_list=NULL;
    if(!options->gaming_root){
        return NULL;
    }
    /* One allocation per launcher. Existing callers free its initial store member. */
    struct desktop_store {
        pf_gaming_state gaming;
        pf_launcher_saved_list list;
    };
    struct desktop_store *storage=calloc(1,sizeof *storage);
    if(!storage){
        if(err){
            fprintf(err,"Gaming state allocation failed; favorites disabled.\n");
        }
        return NULL;
    }
    pf_gaming_state *gaming=&storage->gaming;
    pf_gs_status status=pf_gs_load(gaming,options->gaming_root);
    if(status!=PF_GS_OK&&status!=PF_GS_EMPTY&&status!=PF_GS_FALLBACK){
        if(err){
            fprintf(err,"Gaming state unavailable (%s); favorites disabled.\n",
                    pf_gs_status_name(status));
        }
        free(gaming);
        return NULL;
    }
    state->gaming=gaming;
    state->saved_list=&storage->list;
    return gaming;
}

/* Desktop adapter owns persistence; the portable launcher never writes files. */
static void pf_desktop_save_gaming_if_dirty(pf_launcher *state,
                                            const char *gaming_root){
    /* Without an explicit gaming root nothing is written and the change stays pending. */
    if(state&&gaming_root&&state->gaming_dirty&&state->gaming){
        state->gaming_save_status=pf_gs_save(state->gaming,gaming_root);
        state->gaming_dirty=0;
    }
}
#endif
