// Original generic adapter only for the headless SDL test. No title UI,
// controls, gestures, game state, assets or Android launcher are included.
// The legacy hook names are the generic mobile frontend ABI used by 040.
#include "mobile_frontend.h"
bool bpop_mobile_active(){return true;}
void bpop_mobile_configure(float,int,int,int,int,bool,bool,bool,int){}
void bpop_mobile_prepare(SDL_Renderer*){}
bool bpop_mobile_event(const SDL_Event&, SDL_Renderer*){return false;}
uint16_t bpop_mobile_keys(){return 0;}
void bpop_mobile_touch_before_frame(){}
void bpop_mobile_frame_done(){}
void bpop_mobile_cancel(){}
bool bpop_mobile_paused(){return false;}
unsigned bpop_mobile_actions(){return 0;}
void bpop_mobile_status(const char*){}
void bpop_mobile_destroy(){}
void bpop_mobile_render(SDL_Renderer* r,SDL_Texture* a,SDL_Texture* b){
    SDL_SetRenderDrawColor(r,0,0,0,255);SDL_RenderClear(r);
    int w=0,h=0;if(SDL_GetRendererOutputSize(r,&w,&h)!=0||w<=0||h<=0)return;
    const SDL_Rect top={0,0,w,h/2},bottom={0,h/2,w,h-h/2};
    SDL_RenderCopy(r,a,nullptr,&top);SDL_RenderCopy(r,b,nullptr,&bottom);
}
