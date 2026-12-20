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
    bpop_mobile_configure(3,0,0,0,0,true,true,true);bpop_mobile_prepare(renderer);
    auto touch=make_layout(2232,2484,{Mode::Touch,3,{0,156,0,0}});
    float cx=touch.bottom.x+touch.bottom.w*.501f,cy=touch.bottom.y+touch.bottom.h*.501f;
    auto frame=[](){bpop_mobile_touch_before_frame();bpop_mobile_frame_done();};
    event(SDL_FINGERDOWN,7,cx,cy);frame();require(!pen_down,"first contact waits for gesture");
    event(SDL_FINGERUP,7,cx,cy);frame();
    require(pen_down && pen_x==128 && pen_y==96 && !bpop_mobile_keys(),"touch layout tap reaches DS");
    for(int i=0;i<7;i++)frame();
    require(!pen_down,"released tap clears");
    event(SDL_FINGERDOWN,2,cx-180,cy);event(SDL_FINGERDOWN,3,cx+180,cy);
    event(SDL_FINGERMOTION,2,cx-290,cy);event(SDL_FINGERMOTION,3,cx+70,cy);
    frame();require(!pen_down && bpop_mobile_keys()==Up,"map modifier precedes stylus");
    frame();frame();frame();require(pen_down && pen_x>128 && bpop_mobile_keys()==Up,"map pen and modifier");
    SDL_Event lost{};lost.type=SDL_WINDOWEVENT;lost.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    bpop_mobile_event(lost,renderer);frame();
    require(!pen_down && !bpop_mobile_keys(),"lost focus releases map and pen");
    event(SDL_FINGERUP,3,cx+70,cy);event(SDL_FINGERUP,2,cx-290,cy);frame();
    require(!pen_down,"stray releases cannot tap");
    float tx=touch.top.x+50,ty=touch.top.y+50;
    event(SDL_FINGERDOWN,5,tx,ty);event(SDL_FINGERUP,5,tx,ty);bpop_mobile_prepare(renderer);
    auto focus=make_layout(2232,2484,{Mode::Focus,3,{0,156,0,0}});
    auto fx=focus.bottom.x+focus.bottom.w*.501f,fy=focus.bottom.y+focus.bottom.h*.501f;
    event(SDL_FINGERDOWN,6,fx,fy);event(SDL_FINGERUP,6,fx,fy);frame();
    require(pen_down && pen_x==128 && pen_y==96,"focus remaps the smaller board");
    bpop_mobile_configure(3,0,0,0,0,true,false);bpop_mobile_prepare(renderer);frame();
    require(!pen_down && !bpop_mobile_keys(),"mode switch clears queued touches");
    for (int size=0;size<5;++size) {
        bpop_mobile_configure(3,0,0,0,0,true,true,true,size);
        bpop_mobile_prepare(renderer);frame();
        require(!pen_down && !bpop_mobile_keys(),"preset releases previous touch");
        auto split=make_layout(2232,2484,{Mode::Touch,3,{0,156,0,0},ScreenSize(size)});
        auto tap=[&](Rect r,float x,float y) {
            x=r.x+r.w*x; y=r.y+r.h*y;
            event(SDL_FINGERDOWN,9,x,y);event(SDL_FINGERUP,9,x,y);
            bpop_mobile_prepare(renderer);frame();
        };
        tap(split.top,.5f,.5f);
        require(!pen_down,"tapping info must not send a game action");
        auto focused=make_layout(2232,2484,{Mode::Focus,3,{0,156,0,0},ScreenSize(size)});
        tap(focused.bottom,.251f,.751f);
        require(pen_down && pen_x==64 && pen_y==144,"focused panel maps to DS coordinates");
        for(int i=0;i<7;i++)frame();
        SDL_Event fit{};fit.type=SDL_USEREVENT;fit.user.code=0x425000+6;
        require(bpop_mobile_event(fit,renderer),"fit command");
        bpop_mobile_prepare(renderer);
        tap(split.bottom,.991f,.011f);
        require(pen_down && pen_x==253 && pen_y==2,"Fit restores selected split and edge coordinates");
    }
    bpop_mobile_destroy();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);SDL_Quit();
    std::cout<<"SDL mobile input integration checks passed.\n";
}
