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
} pf_desktop_options;

/* Returns 0 on success, 2 on a usage error (reported on err when not NULL). */
static int pf_desktop_parse_args(int argc,char **argv,pf_desktop_options *options,FILE *err){
    options->catalog_path=NULL;
    options->gaming_root=NULL;
    options->rom_root_id="main";
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--gaming-root")&&i+1<argc){
            options->gaming_root=argv[++i];
        }else if(!strcmp(argv[i],"--rom-root-id")&&i+1<argc){
            options->rom_root_id=argv[++i];
        }else if(argv[i][0]=='-'){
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
    return 0;
}

/* Sets the ROM root ID and, only with an explicit gaming root, loads the store.
 * Returns the caller-owned store (also set as state->gaming) or NULL. */
static pf_gaming_state *pf_desktop_open_gaming(pf_launcher *state,
                                               const pf_desktop_options *options,FILE *err){
    state->rom_root_id=options->rom_root_id;
    state->gaming=NULL;
    if(!options->gaming_root){
        return NULL;
    }
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    if(!gaming){
        if(err){
            fprintf(err,"Gaming state allocation failed; favorites disabled.\n");
        }
        return NULL;
    }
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
    return gaming;
}

/* Desktop adapter owns persistence; the portable launcher never writes files. */
static void pf_desktop_save_gaming_if_dirty(pf_launcher *state,
                                            const char *gaming_root){
    if(state&&state->gaming_dirty&&state->gaming){
        state->gaming_save_status=pf_gs_save(state->gaming,gaming_root);
        state->gaming_dirty=0;
    }
}
#endif
