#include "mobile_frontend.h"
#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <string>

// A presentation-only harness: no DS execution or gameplay replay.
void nds_set_touch(uint16_t,uint16_t,bool) {}
int main(int argc,char** argv) {
    if(argc!=6)return 2;
    int width=std::atoi(argv[1]),height=std::atoi(argv[2]);
    setenv("NDS_MOBILE","1",1);
    bpop_mobile_configure(3,0,0,0,0,true);
    setenv("SDL_VIDEODRIVER","dummy",1);
    if(SDL_Init(SDL_INIT_VIDEO))return 3;
    SDL_Surface* target=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* renderer=SDL_CreateSoftwareRenderer(target);
    SDL_Surface* top=SDL_LoadBMP(argv[3]);
    SDL_Surface* bottom=SDL_LoadBMP(argv[4]);
    if(!renderer||!top||!bottom)return 4;
    SDL_Texture* a=SDL_CreateTextureFromSurface(renderer,top);
    SDL_Texture* b=SDL_CreateTextureFromSurface(renderer,bottom);
    bpop_mobile_render(renderer,a,b);
    SDL_RenderPresent(renderer);
    int result=SDL_SaveBMP(target,argv[5]);
    SDL_DestroyTexture(a);SDL_DestroyTexture(b);
    SDL_FreeSurface(top);SDL_FreeSurface(bottom);
    bpop_mobile_destroy();SDL_DestroyRenderer(renderer);SDL_FreeSurface(target);SDL_Quit();
    return result!=0;
}
