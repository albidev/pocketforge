#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "pf_graphics.h"
#include "pf_launcher.h"
#include "pf_text.h"
#include "io_worker.h"
#include "serial_transport.h"
#include <string.h>
#ifdef PF_SECURE_CLIENT
static int decode_half(const pf_keyboard *k,unsigned char *out){
    if(k->length!=32)return 0;
    for(unsigned i=0;i<32;i++){
        char c=k->value[i];
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return 0;
    }
    for(unsigned i=0;i<16;i++){
        unsigned a=(unsigned char)k->value[2*i],b=(unsigned char)k->value[2*i+1];
        a=a<='9'?a-'0':(a|32)-'a'+10;b=b<='9'?b-'0':(b|32)-'a'+10;
        out[i]=(unsigned char)(a*16+b);
    }
    return 1;
}
#endif
static void clear_bytes(void *ptr,size_t n){volatile unsigned char *p=ptr;while(n--)*p++=0;}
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
    pf_serial_reconnect link={.serial={.fd=-1,.failed=1},.timeout_ms=1000};
    pf_client client={pf_serial_reconnect_exchange,&link,0,0};
    pf_io_worker worker;
    int worker_ready=0, pending=0;
    unsigned long generation=0, submitted=0;
    Uint32 next_poll=0;
    pf_connected_menu snapshot={0};
#ifdef PF_SECURE_CLIENT
    pf_keyboard owner_editor={0};
    unsigned char owner_key[32]={0};
    int owner_stage=0;
    const char *secure_mode=getenv("PF_GATEWAY_PROTECTED");
    int secure=secure_mode&&!strcmp(secure_mode,"1");
#endif
    const char *device=getenv("PF_GATEWAY_DEVICE");
    pf_catalog catalog={0};
    uint32_t *matches=NULL;
    int rc=1, running=1;
    unsigned long seq=0;
    const char *trace_path=getenv("PF_DESKTOP_TRACE");
    FILE *trace_file=NULL;
    SDL_Window *window=NULL;
    SDL_Renderer *renderer=NULL;
    SDL_Texture *texture=NULL;
    pf_surface surface={pixels,640,480,640};
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)!=0) goto done;
    window=SDL_CreateWindow("PocketForge | Play. Build. Hack.",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,640,480,SDL_WINDOW_RESIZABLE);
    if (!window) goto done;
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if (!renderer) goto done;
    if (SDL_RenderSetLogicalSize(renderer,640,480)!=0) goto done;
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB888,SDL_TEXTUREACCESS_STATIC,640,480);
    if (!texture) goto done;
    pf_launcher state={0};
    /* Explicit lab opt-in; handshake runs on the worker. */
    if(device&&*device){
        link.path=device;
        if(pf_io_worker_init(&worker,&client)==0)worker_ready=1;
    }
    if(argc>1){
        pf_catalog_status status=pf_catalog_open_status(&catalog,argv[1]);
        if(status!=PF_CATALOG_OK){fprintf(stderr,"Invalid catalog (%s): %s\n",pf_catalog_status_name(status),argv[1]);goto done;}
        state.catalog=&catalog;
        if(catalog.count>0){
            matches=malloc((size_t)catalog.count*sizeof *matches);
            if(matches){
                state.matches=matches;
                state.match_capacity=catalog.count;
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
#ifdef PF_SECURE_CLIENT
                if(owner_stage){
                    if(owner_stage<=2){
                        pf_keyboard_input(&owner_editor,(pf_action)action);
                        if(owner_editor.result<0){
                            clear_bytes(owner_key,sizeof owner_key);pf_keyboard_clear(&owner_editor);
                            owner_stage=0;state.connected_menu.wifi_save_requested=0;
                            state.connected_menu.wifi_save_result=-1;pf_keyboard_clear(&state.connected_menu.password);
                        }else if(owner_editor.result>0){
                            if(decode_half(&owner_editor,owner_key+16*(owner_stage-1))){
                                pf_keyboard_clear(&owner_editor);owner_stage++;
                                if(owner_stage==2)pf_keyboard_init(&owner_editor,32,1);
                            }else owner_editor.result=0;
                        }
                    }
                    if(owner_stage<=2&&owner_stage){
                        owner_editor.reveal=0;pf_keyboard_draw(&surface,&owner_editor);
                        pf_text_draw(&surface,24,80,owner_stage==1?"OWNER KEY 1/2":"OWNER KEY 2/2",2,PF_COLOR_CONNECTED);
                    }else pf_launcher_draw(&surface,&state);
                    if(SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0)goto done;
                    continue;
                }
#endif
                if(!(pending&&state.selected==PF_MODE_CONNECTED&&state.opened&&(state.connected_menu.page==1||state.connected_menu.page==5||state.connected_menu.page==6||state.connected_menu.page==2||state.connected_menu.page==3))){
                    generation++;
                    pf_launcher_input(&state,(pf_action)action);
                }
                pf_launcher_draw(&surface,&state);
                trace(trace_file,seq++,pf_launcher_action_name((pf_action)action),&state,&surface);
                if(SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0){if(pad)SDL_GameControllerClose(pad);goto done;}
            }
        }
        if(worker_ready){
            if(pending&&pf_io_worker_take(&worker,&snapshot)==1){
                pending=0;
                if(generation==submitted&&state.selected==PF_MODE_CONNECTED&&state.opened&&(state.connected_menu.page==1||state.connected_menu.page==5||state.connected_menu.page==6||state.connected_menu.page==2||state.connected_menu.page==3)){
                    state.connected_menu=snapshot;
                    pf_launcher_draw(&surface,&state);
                    if(SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0)goto done;
                }
                volatile unsigned char *p=(volatile unsigned char*)&snapshot;
                for(size_t i=0;i<sizeof snapshot;i++)p[i]=0;
            }
            Uint32 now=SDL_GetTicks();
            if(!pending&&(Sint32)(now-next_poll)>=0&&state.selected==PF_MODE_CONNECTED&&state.opened&&(state.connected_menu.page==1||state.connected_menu.page==5||state.connected_menu.page==6||state.connected_menu.page==2||state.connected_menu.page==3)&&state.connected_menu.wifi_editor!=1&&state.connected_menu.wifi_editor!=2){
                int accepted=0;
                if(!state.connected_menu.profile_confirm&&(!state.connected_menu.service_mode||state.connected_menu.service_request)){
#ifdef PF_SECURE_CLIENT
                    if(secure&&state.connected_menu.wifi_save_requested){
                        if(!owner_stage){owner_stage=1;pf_keyboard_init(&owner_editor,32,1);
                            pf_keyboard_draw(&surface,&owner_editor);
                            pf_text_draw(&surface,24,80,"OWNER KEY 1/2",2,PF_COLOR_CONNECTED);
                            if(SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0)goto done;
                        }else if(owner_stage==3){
                            accepted=pf_io_worker_submit_secure(&worker,&state.connected_menu,owner_key);
                            if(accepted==1)owner_stage=0;
                        }
                    }else
#endif
                    accepted=pf_io_worker_submit(&worker,&state.connected_menu);
                }
                if(accepted==1){
                    pf_keyboard_clear(&state.connected_menu.password);
                    pending=1;submitted=generation;next_poll=now+250;
                    /* Requests belong to the submitted mailbox, never to a future snapshot. */
                    state.connected_menu.wifi_save_requested=0;
                    state.connected_menu.wifi_reboot_requested=0;
                    state.connected_menu.profile_request=0;
                    state.connected_menu.service_request=0;
                    state.connected_menu.pairing_request=0;
                    state.connected_menu.wifi_scan_requested=0;
                }
            }
        }
        if (SDL_RenderClear(renderer)!=0 || SDL_RenderCopy(renderer,texture,NULL,NULL)!=0) {if(pad)SDL_GameControllerClose(pad);goto done;}
        SDL_RenderPresent(renderer);
        SDL_Delay(33);
    }
    if(pad)SDL_GameControllerClose(pad);
    rc=0;
done:
#ifdef PF_SECURE_CLIENT
    clear_bytes(owner_key,sizeof owner_key);pf_keyboard_clear(&owner_editor);
#endif
    clear_bytes(&snapshot,sizeof snapshot);
    if(worker_ready)pf_io_worker_destroy(&worker);
    pf_serial_close(&link.serial);
    if (trace_file) fclose(trace_file);
    free(matches);
    pf_catalog_close(&catalog);
    if (rc) fprintf(stderr,"%s\n",SDL_GetError());
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return rc;
}
