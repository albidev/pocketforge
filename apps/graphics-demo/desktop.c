#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pf_graphics.h"
#include "pf_launcher.h"
#include "gaming_store.h"
static uint32_t pixels[640*480];
/* Optional e2e trace (PF_DESKTOP_TRACE=path): one line per handled action with
 * the resulting launcher state and frame hash. Desktop adapter only; off by default. */
static void trace(FILE *f,unsigned long seq,const char *action,const pf_launcher *s,const pf_surface *surface){
    if(!f)return;
    fprintf(f,"seq=%lu action=%s screen=%s selected=%u platform=%u game=%lu hash=%08lx\n",seq,action,
            pf_launcher_screen_name(pf_launcher_screen(s)),s->selected,s->platform,
            (unsigned long)s->game_index,(unsigned long)pf_surface_hash(surface));
    fflush(f);
}
int main(int argc,char **argv) {
    pf_catalog catalog={0};
    uint32_t *matches=NULL;
    int rc=1, running=1;
    unsigned long seq=0;
    const char *trace_path=getenv("PF_DESKTOP_TRACE");
    const char *gaming_root=NULL;
    const char *rom_root_id="main";
    const char *catalog_path=NULL;
    pf_gaming_state *gaming=NULL;
    int gaming_loaded=0;
    FILE *trace_file=NULL;
    SDL_Window *window=NULL;
    SDL_Renderer *renderer=NULL;
    SDL_Texture *texture=NULL;
    pf_surface surface={pixels,640,480,640};
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--gaming-root")&&i+1<argc){
            gaming_root=argv[++i];
        }else if(!strcmp(argv[i],"--rom-root-id")&&i+1<argc){
            rom_root_id=argv[++i];
        }else if(argv[i][0]=='-'){
            fprintf(stderr,"Unknown option: %s\n",argv[i]);
            return 2;
        }else if(!catalog_path){
            catalog_path=argv[i];
        }else{
            fprintf(stderr,"usage: %s [CATALOG] [--gaming-root DIR] "
                           "[--rom-root-id ID]\n",argv[0]);
            return 2;
        }
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)!=0) goto done;
    window=SDL_CreateWindow("PocketForge | Play. Build. Hack.",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,640,480,SDL_WINDOW_RESIZABLE);
    if (!window) goto done;
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if (!renderer) goto done;
    if (SDL_RenderSetLogicalSize(renderer,640,480)!=0) goto done;
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB888,SDL_TEXTUREACCESS_STATIC,640,480);
    if (!texture) goto done;
    pf_launcher state={0};
    if(catalog_path){
        pf_catalog_status status=pf_catalog_open_status(&catalog,catalog_path);
        if(status!=PF_CATALOG_OK){
            fprintf(stderr,"Invalid catalog (%s): %s\n",
                    pf_catalog_status_name(status),catalog_path);
            goto done;
        }
        state.catalog=&catalog;
        if(catalog.count>0){
            matches=malloc((size_t)catalog.count*sizeof *matches);
            if(matches){
                state.matches=matches;
                state.match_capacity=catalog.count;
            }
        }
    }
    state.rom_root_id=rom_root_id;
    if(gaming_root){
        gaming=malloc(sizeof *gaming);
        if(!gaming){
            fprintf(stderr,"Gaming state allocation failed; favorites disabled.\n");
        }else{
            pf_gs_status status=pf_gs_load(gaming,gaming_root);
            if(status==PF_GS_OK||status==PF_GS_EMPTY||status==PF_GS_FALLBACK){
                state.gaming=gaming;
                gaming_loaded=1;
            }else{
                fprintf(stderr,"Gaming state unavailable (%s); favorites disabled.\n",
                        pf_gs_status_name(status));
                free(gaming);
                gaming=NULL;
            }
        }
    }
    SDL_GameController *pad=NULL;
    for(int i=0;i<SDL_NumJoysticks();i++) if(SDL_IsGameController(i)){pad=SDL_GameControllerOpen(i);if(pad)break;}
    if(trace_path&&*trace_path&&!(trace_file=fopen(trace_path,"w"))){fprintf(stderr,"Cannot open trace file: %s\n",trace_path);if(pad)SDL_GameControllerClose(pad);goto done;}
    pf_launcher_draw(&surface,&state);
    trace(trace_file,seq++,"start",&state,&surface);
    if (SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0) {if(pad)SDL_GameControllerClose(pad);goto done;}
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if(event.type==SDL_QUIT) running=0;
            int action=-1;
            if(event.type==SDL_KEYDOWN && !event.key.repeat){
                switch(event.key.keysym.sym){
                case SDLK_UP:action=PF_UP;break;
                case SDLK_DOWN:action=PF_DOWN;break;
                case SDLK_LEFT:action=PF_LEFT;break;
                case SDLK_RIGHT:action=PF_RIGHT;break;
                case SDLK_RETURN:case SDLK_z:action=PF_ACCEPT;break;
                case SDLK_BACKSPACE:case SDLK_x:action=PF_BACK;break;
                case SDLK_y:action=PF_SEARCH;break;
                case SDLK_q:case SDLK_PAGEUP:action=PF_PAGE_PREV;break;
                case SDLK_w:case SDLK_PAGEDOWN:action=PF_PAGE_NEXT;break;
                case SDLK_ESCAPE:running=0;break;
                }
            }
            if(event.type==SDL_CONTROLLERBUTTONDOWN){
                switch(event.cbutton.button){
                case SDL_CONTROLLER_BUTTON_DPAD_UP:action=PF_UP;break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN:action=PF_DOWN;break;
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT:action=PF_LEFT;break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:action=PF_RIGHT;break;
                case SDL_CONTROLLER_BUTTON_A:action=PF_ACCEPT;break;
                case SDL_CONTROLLER_BUTTON_B:action=PF_BACK;break;
                case SDL_CONTROLLER_BUTTON_Y:action=PF_SEARCH;break;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:action=PF_PAGE_PREV;break;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:action=PF_PAGE_NEXT;break;
                }
            }
            if(action>=0){
                pf_launcher_input(&state,(pf_action)action);
                pf_desktop_save_gaming_if_dirty(&state,gaming_root);
                pf_launcher_draw(&surface,&state);
                trace(trace_file,seq++,pf_launcher_action_name((pf_action)action),&state,&surface);
                if(SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0){if(pad)SDL_GameControllerClose(pad);goto done;}
            }
        }
        if (SDL_RenderClear(renderer)!=0 || SDL_RenderCopy(renderer,texture,NULL,NULL)!=0) {if(pad)SDL_GameControllerClose(pad);goto done;}
        SDL_RenderPresent(renderer);
        SDL_Delay(33);
    }
    if(pad)SDL_GameControllerClose(pad);
    rc=0;
done:
    if (trace_file) fclose(trace_file);
    free(matches);
    if(gaming_loaded){
        pf_gs_free(gaming);
    }
    free(gaming);
    pf_catalog_close(&catalog);
    if (rc) fprintf(stderr,"%s\n",SDL_GetError());
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return rc;
}
