#include "mobile_frontend.h"
#include "mobile_layout.h"
#include <SDL.h>
#include <cstdlib>
#include <iostream>
#include <cmath>

using namespace por::mobile;
static uint16_t pen_x,pen_y;
static bool pen_down;
void nds_set_touch(uint16_t x,uint16_t y,bool down){pen_x=x;pen_y=y;pen_down=down;}
static void require(bool value,const char* message){if(!value){std::cerr<<message<<'\n';std::exit(1);}}
int main(){
    setenv("NDS_MOBILE","1",1);setenv("SDL_VIDEODRIVER","dummy",1);
    require(SDL_Init(SDL_INIT_VIDEO)==0,"SDL initialization");
    SDL_Surface* surface=SDL_CreateRGBSurfaceWithFormat(0,2232,2484,32,SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* renderer=SDL_CreateSoftwareRenderer(surface);
    bpop_mobile_configure(3,0,0,0,0,true);bpop_mobile_prepare(renderer);
    auto layout=make_layout(2232,2484,{Mode::BigScreen,3,{0,132,0,0}});
    const auto& control=layout.controls[4];require(control.key==A,"A control identity");
    auto event=[&](Uint32 type,int id,float x,float y){SDL_Event e{};e.type=type;e.tfinger.fingerId=id;e.tfinger.x=x/2232;e.tfinger.y=y/2484;require(bpop_mobile_event(e,renderer),"finger event consumed");};
    event(SDL_FINGERDOWN,1,control.bounds.x+control.bounds.w/2,control.bounds.y+control.bounds.h/2);
    require(bpop_mobile_keys()==A,"SDL finger maps to A");
    bpop_mobile_configure(3,0,0,0,0,true);bpop_mobile_prepare(renderer);
    require(bpop_mobile_keys()==A,"unchanged insets preserve held input");
    event(SDL_FINGERDOWN,2,layout.bottom.x+layout.bottom.w/2,layout.bottom.y+layout.bottom.h/2);
    bpop_mobile_touch_before_frame();require(pen_down && pen_x==128 && pen_y==96,"SDL touch maps to DS center");
    event(SDL_FINGERUP,2,0,0);bpop_mobile_touch_before_frame();require(pen_down,"short tap reaches a guest frame");
    bpop_mobile_frame_done();bpop_mobile_frame_done();bpop_mobile_touch_before_frame();require(!pen_down,"latched tap releases");
    bpop_mobile_configure(3,0,48,0,0,true);bpop_mobile_prepare(renderer);
    require(bpop_mobile_keys()==0,"inset change releases held keys");
    bpop_mobile_destroy();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);SDL_Quit();
    std::cout<<"SDL mobile input integration checks passed.\n";
}
