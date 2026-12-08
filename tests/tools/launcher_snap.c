#define _FILE_OFFSET_BITS 64
/* Renders the launcher after an action script to a binary PPM (P6) and prints
 * the resulting state and frame hash. Host review and e2e oracle tool; it uses
 * only the portable core (no SDL).
 * Usage: launcher-snap CATALOG|- ACTIONS|- OUT.ppm
 *   ACTIONS: U D L R A B Y Q W (up/down/left/right/accept/back/search/
 *   page-prev/page-next), G (enable synthetic favorites), T (save error), V
 *   (short match buffer). P/Z attach full/empty apps, F/X/N select index errors. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pf_launcher.h"
#include "saved_seed.h"
#include "apps_seed.h"
#include "pf_gaming_state.h"

static uint32_t pixels[640*480];

int main(int argc,char **argv){
    pf_catalog catalog={0};
    static pf_launcher_saved_list list;
    pf_gaming_state *gaming=NULL;
    pf_launcher state={0};
    pf_surface surface={pixels,640,480,640};
    if(argc!=4){fprintf(stderr,"usage: %s CATALOG|- ACTIONS|- OUT.ppm\n",argv[0]);return 2;}
    if(strcmp(argv[1],"-")){
        pf_catalog_status st=pf_catalog_open_status(&catalog,argv[1]);
        if(st!=PF_CATALOG_OK){fprintf(stderr,"Invalid catalog (%s): %s\n",pf_catalog_status_name(st),argv[1]);return 2;}
        state.catalog=&catalog;
        if(catalog.count>0){
            state.matches=malloc((size_t)catalog.count*sizeof *state.matches);
            if(state.matches)state.match_capacity=catalog.count;
        }
    }
    if(strcmp(argv[2],"-"))
        for(const char *p=argv[2];*p;p++){
            const char *map="UDLRABYQW", *hit=strchr(map,*p);
            if (apps_snap(&state, *p)) {
                continue;
            }
            if(strchr("IMES",*p)){
                if(!gaming||!saved_seed(&state,*p)){
                    exit(2);
                }
                pf_launcher_gaming_changed(&state);
                continue;
            }
            if(*p=='G'){
                if(!gaming){
                    gaming=malloc(sizeof *gaming);
                    if(!gaming){
                        pf_catalog_close(&catalog);
                        return 2;
                    }
                    pf_gs_init(gaming);
                    state.gaming=gaming;
                    state.saved_list=&list;
                    pf_launcher_gaming_changed(&state);
                }
                continue;
            }
            if(*p=='T'){
                state.gaming_save_status=PF_GS_READ_ONLY;
                continue;
            }
            if(*p=='V'){
                state.match_capacity=15;
                continue;
            }
            if(!hit){
                fprintf(stderr,"bad action '%c'\n",*p);
                pf_catalog_close(&catalog);
                free(gaming);
                return 2;
            }
            pf_launcher_input(&state,(pf_action)(hit-map));
        }
    pf_launcher_draw(&surface,&state);
    FILE *out=fopen(argv[3],"wb");
    int ok=out&&fprintf(out,"P6\n640 480\n255\n")>0;
    for(int i=0;ok&&i<640*480;i++){
        unsigned char rgb[3]={(unsigned char)(pixels[i]>>16),(unsigned char)(pixels[i]>>8),(unsigned char)pixels[i]};
        ok=fwrite(rgb,1,3,out)==3;
    }
    if(out&&fclose(out))ok=0;
    if(!ok){fprintf(stderr,"cannot write %s\n",argv[3]);pf_catalog_close(&catalog);return 2;}
    printf("screen=%s selected=%u platform=%u game=%lu hash=%08lx\n",
           pf_launcher_screen_name(pf_launcher_screen(&state)),state.selected,state.platform,
           (unsigned long)state.game_index,(unsigned long)pf_surface_hash(&surface));
    free(state.matches);
    free(gaming);
    pf_catalog_close(&catalog);
    return 0;
}
