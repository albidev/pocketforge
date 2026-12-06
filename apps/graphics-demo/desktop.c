#include <SDL.h>
#include <stdio.h>
#include "pf_graphics.h"
static uint32_t pixels[640*480];
int main(void) {
    int rc=1, running=1;
    SDL_Window *window=NULL;
    SDL_Renderer *renderer=NULL;
    SDL_Texture *texture=NULL;
    pf_surface surface={pixels,640,480,640};
    if (SDL_Init(SDL_INIT_VIDEO)!=0) goto done;
    window=SDL_CreateWindow("PocketForge | Play. Build. Hack.",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,640,480,SDL_WINDOW_RESIZABLE);
    if (!window) goto done;
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if (!renderer) goto done;
    if (SDL_RenderSetLogicalSize(renderer,640,480)!=0) goto done;
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB888,SDL_TEXTUREACCESS_STATIC,640,480);
    if (!texture) goto done;
    pf_hello_scene(&surface);
    if (SDL_UpdateTexture(texture,NULL,pixels,640*sizeof(uint32_t))!=0) goto done;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type==SDL_QUIT || (event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_ESCAPE)) running=0;
        }
        if (SDL_RenderClear(renderer)!=0 || SDL_RenderCopy(renderer,texture,NULL,NULL)!=0) goto done;
        SDL_RenderPresent(renderer);
        SDL_Delay(33);
    }
    rc=0;
done:
    if (rc) fprintf(stderr,"%s\n",SDL_GetError());
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return rc;
}
