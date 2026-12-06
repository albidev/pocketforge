#include <SDL.h>
#include <stdio.h>
#include "pf_graphics.h"
#include "pf_launcher.h"
static uint32_t pixels[640*480];
int main(int argc,char **argv) {
    pf_catalog catalog={0};
    int rc=1, running=1;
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
    if(argc>1){
        pf_catalog_status status=pf_catalog_open_status(&catalog,argv[1]);
        if(status!=PF_CATALOG_OK){fprintf(stderr,"Invalid catalog (%s): %s\n",pf_catalog_status_name(status),argv[1]);goto done;}
        state.catalog=&catalog;
    }
    SDL_GameController *pad=NULL;
    for(int i=0;i<SDL_NumJoysticks();i++) if(SDL_IsGameController(i)){pad=SDL_GameControllerOpen(i);if(pad)break;}
    pf_launcher_draw(&surface,&state);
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
                }
            }
            if(action>=0){
                pf_launcher_input(&state,(pf_action)action);
                pf_launcher_draw(&surface,&state);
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
    pf_catalog_close(&catalog);
    if (rc) fprintf(stderr,"%s\n",SDL_GetError());
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return rc;
}
