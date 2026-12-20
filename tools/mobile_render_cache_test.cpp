#include "mobile_frontend.h"
#include "mobile_layout.h"
#include <SDL.h>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>
void nds_set_touch(uint16_t,uint16_t,bool){}
static void require(bool ok,const char* message){if(!ok){std::cerr<<message<<": "<<SDL_GetError()<<'\n';std::exit(1);}}
int main(){
    setenv("NDS_MOBILE","1",1);setenv("SDL_VIDEODRIVER","dummy",1);
    require(SDL_Init(SDL_INIT_VIDEO)==0,"SDL init");
    constexpr int w=2232,h=2484;
    SDL_Surface* target=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* renderer=SDL_CreateSoftwareRenderer(target);
    require(renderer!=nullptr,"software renderer");
    SDL_Surface* image=SDL_CreateRGBSurfaceWithFormat(0,256,192,32,SDL_PIXELFORMAT_ARGB8888);
    SDL_FillRect(image,nullptr,SDL_MapRGB(image->format,17,51,85));
    SDL_Texture* game=SDL_CreateTextureFromSurface(renderer,image);
    require(game!=nullptr,"game texture");
    bpop_mobile_configure(3,0,0,0,0,true);
    auto layout=por::mobile::make_layout(w,h,{por::mobile::Mode::BigScreen,3,{0,132,0,0}});
    auto render=[&](){
        bpop_mobile_render(renderer,game,game);SDL_RenderPresent(renderer);
        std::vector<uint32_t> pixels(w*h);
        require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),w*4)==0,"read rendered pixels");
        return pixels;
    };
    const auto first=render();
    require(first==render(),"cached frame matches first drawing");
    const int game_x=layout.bottom.x+layout.bottom.w/2,game_y=layout.bottom.y+layout.bottom.h/2;
    require((first[game_y*w+game_x]&0xFFFFFF)==0x113355,"overlay preserves game pixels");
    const auto& a=layout.controls[4];
    SDL_Event event{};event.type=SDL_FINGERDOWN;event.tfinger.fingerId=1;
    event.tfinger.x=(a.bounds.x+a.bounds.w/2)/w;event.tfinger.y=(a.bounds.y+a.bounds.h/2)/h;
    bpop_mobile_event(event,renderer);
    const auto held=render();
    require(held!=first,"held button redraws control artwork");
    require(held==render(),"held control cache remains stable");
    require(held[game_y*w+game_x]==first[game_y*w+game_x],"held buttons preserve game pixels");
    event.type=SDL_FINGERUP;bpop_mobile_event(event,renderer);
    require(first==render(),"released control returns to original artwork");
    event={};event.type=SDL_RENDER_TARGETS_RESET;bpop_mobile_event(event,renderer);
    require(first==render(),"render target reset rebuilds the overlay");
    event.type=SDL_RENDER_DEVICE_RESET;bpop_mobile_event(event,renderer);
    require(first==render(),"device reset recreates the overlay");
    bpop_mobile_configure(3,0,48,0,0,true);
    require(first!=render(),"inset changes rebuild the control positions");
    // Switch between extremes without recreating the renderer. Every game
    // pixel must move with the panel, leaving no old frame in the margins.
    for(int size:{0,4,1,3,2}){
        bpop_mobile_configure(3,0,0,0,0,true,true,true,size);
        auto split=por::mobile::make_layout(w,h,{por::mobile::Mode::Touch,3,
            {0,156,0,0},por::mobile::ScreenSize(size)});
        auto pixels=render();
        int count=0;
        for(uint32_t pixel:pixels)if((pixel&0xffffff)==0x113355)++count;
        int expected=0;
        for(auto r:{split.top,split.bottom}){
            int x=std::lround(r.x),y=std::lround(r.y);
            int width=std::lround(r.w),height=std::lround(r.h);
            expected+=width*height;
            for(int row:{y,y+height-1})for(int col:{x,x+width-1})
                require((pixels[row*w+col]&0xffffff)==0x113355,"panel corners visible");
        }
        require(count==expected,"preset redraw covers exactly the two game panels");
    }
    bpop_mobile_destroy();SDL_DestroyTexture(game);SDL_FreeSurface(image);
    SDL_DestroyRenderer(renderer);SDL_FreeSurface(target);SDL_Quit();
    std::cout<<"Control-cache rendering, press/release, game-pixel, reset, inset and preset redraw checks passed.\n";
}
