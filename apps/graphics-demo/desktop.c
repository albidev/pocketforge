#define _FILE_OFFSET_BITS 64
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pf_graphics.h"
#include "pf_launcher.h"
#include "gaming_store.h"
#include "desktop_play.h"
#include "desktop_apps.h"
#include "desktop_gateway.h"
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
struct desktop_loop {
    int running;
    Uint32 window_id;
};

static int quit_event(const SDL_Event *event, Uint32 window_id)
{
    return event->type == SDL_QUIT || (event->type == SDL_KEYDOWN
        && event->key.keysym.sym == SDLK_ESCAPE)
        || (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_CLOSE
            && event->window.windowID == window_id);
}

static void release_event_payload(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_DROPFILE:
#if SDL_VERSION_ATLEAST(2, 0, 5)
    case SDL_DROPTEXT:
#endif
        SDL_free(event->drop.file);
        break;
#if SDL_VERSION_ATLEAST(2, 0, 22)
    case SDL_TEXTEDITING_EXT:
        SDL_free(event->editExt.text);
        break;
#endif
    }
}

static int drain_events(Uint32 window_id)
{
    int quit = 0;
    SDL_Event event;
    while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_FIRSTEVENT, SDL_LASTEVENT) > 0) {
        release_event_payload(&event);
        if (quit_event(&event, window_id)) {
            quit = 1;
        }
    }
    return quit;
}

static int play_quit_requested(void *context)
{
    struct desktop_loop *desktop = context;
    SDL_PumpEvents();
    if (drain_events(desktop->window_id)) {
        desktop->running = 0;
    }
    return !desktop->running;
}

int pf_desktop_run(int argc, char **argv, pf_runtime_clock clock, void (*delay)(void))
{
    pf_catalog catalog={0};
    uint32_t *matches=NULL;
    int rc=1;
    struct desktop_loop desktop = {.running = 1};
    pf_desktop_play_loop loop = {clock, delay, play_quit_requested, &desktop};
    unsigned long seq=0;
    const char *trace_path=getenv("PF_DESKTOP_TRACE");
    pf_desktop_options options;
    pf_gaming_state *gaming=NULL;
    FILE *trace_file=NULL;
    pf_desktop_gateway *gateway=NULL;
    SDL_GameController *pad=NULL;
    SDL_Window *window=NULL;
    SDL_Renderer *renderer=NULL;
    SDL_Texture *texture=NULL;
    pf_surface surface={pixels,640,480,640};
    if(pf_desktop_parse_args(argc,argv,&options,stderr)){
        return 2;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)!=0) goto done;
    window=SDL_CreateWindow("PocketForge | Play. Build. Hack.",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,640,480,SDL_WINDOW_RESIZABLE);
    if (!window) goto done;
    desktop.window_id = SDL_GetWindowID(window);
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if (!renderer) goto done;
    if (SDL_RenderSetLogicalSize(renderer,640,480)!=0) goto done;
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB888,SDL_TEXTUREACCESS_STATIC,640,480);
    if (!texture) goto done;
    static pf_launcher state;
    memset(&state, 0, sizeof state);
    if(options.catalog_path){
        pf_catalog_status status=pf_catalog_open_status(&catalog,options.catalog_path);
        if(status!=PF_CATALOG_OK){
            fprintf(stderr,"Invalid catalog (%s): %s\n",
                    pf_catalog_status_name(status),options.catalog_path);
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
    static unsigned char apps_bytes[PF_REGISTRY_MAX_BYTES + 1];
    pf_desktop_attach_apps(&state, options.apps_index, apps_bytes);
    static pf_desktop_emulators emulators;
    state.emulators = pf_desktop_load_emulators(&emulators,options.emulator_file,stderr);
    if (state.emulators && options.emulator_meta_file)
        state.emulators = pf_desktop_load_metadata(&emulators, state.emulators,
                                                    options.emulator_meta_file, stderr);
    gaming=pf_desktop_open_gaming(&state,&options,stderr);
    gateway=pf_desktop_gateway_open(&state,getenv("PF_GATEWAY_DEVICE"),
                                    getenv("PF_GATEWAY_PROTECTED"));
    for(int i=0;i<SDL_NumJoysticks();i++) if(SDL_IsGameController(i)){pad=SDL_GameControllerOpen(i);if(pad)break;}
    if(trace_path&&*trace_path&&!(trace_file=fopen(trace_path,"w"))){fprintf(stderr,"Cannot open trace file: %s\n",trace_path);goto done;}
    pf_launcher_draw(&surface,&state);
    trace(trace_file,seq++,"start",&state,&surface);
    if (SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0) {goto done;}
    while (desktop.running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            release_event_payload(&event);
            if (quit_event(&event, desktop.window_id)) {
                desktop.running = 0;
                break;
            }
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
                int private_view=pf_desktop_gateway_active(gateway,&state);
                pf_desktop_gateway_input(gateway,&state,(pf_action)action);
                pf_desktop_play(&state, options.emulator_root, options.rom_root,
                                options.save_root, trace_file, &loop);
                pf_desktop_refresh_emulators(&state, options.emulator_root);
                pf_desktop_save_gaming_if_dirty(&state,options.gaming_root);
                if (!desktop.running) {
                    break;
                }
                pf_desktop_gateway_draw(gateway,&state,&surface);
                /* Pairing QR/credential snapshots must not be fingerprinted in traces. */
                if(!private_view&&!pf_desktop_gateway_active(gateway,&state)) {
                    trace(trace_file,seq++,pf_launcher_action_name((pf_action)action),&state,&surface);
                }
                if(SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0){goto done;}
            }
        }
        if (!desktop.running) {
            break;
        }
        if(pf_desktop_gateway_tick(gateway,&state,SDL_GetTicks())) {
            pf_desktop_gateway_draw(gateway,&state,&surface);
            if(SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0)goto done;
        }
        if (SDL_RenderClear(renderer)!=0 || SDL_RenderCopy(renderer,texture,NULL,NULL)!=0) {goto done;}
        SDL_RenderPresent(renderer);
        SDL_Delay(33);
    }
    rc=0;
done:
    if(pad)SDL_GameControllerClose(pad);
    if (trace_file) fclose(trace_file);
    free(matches);
    if(gaming){
        pf_gs_free(gaming);
    }
    free(gaming);
    pf_catalog_close(&catalog);
    if (rc) fprintf(stderr,"%s\n",SDL_GetError());
    if (SDL_WasInit(SDL_INIT_EVENTS)) {
        drain_events(desktop.window_id);
    }
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    pf_desktop_gateway_close(gateway,&state);
    return rc;
}

int main(int argc, char **argv)
{
    return pf_desktop_run(argc, argv, pf_desktop_clock, pf_desktop_delay);
}
