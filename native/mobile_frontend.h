#pragma once
#include <SDL.h>
#include <cstdint>

bool bpop_mobile_active();
void bpop_mobile_configure(float,int,int,int,int,bool,bool touch=false,bool hold=true,int size=2);
void bpop_mobile_prepare(SDL_Renderer*);
bool bpop_mobile_event(const SDL_Event&, SDL_Renderer*);
uint16_t bpop_mobile_keys();
void bpop_mobile_touch_before_frame();
void bpop_mobile_frame_done();
void bpop_mobile_cancel();
bool bpop_mobile_paused();
unsigned bpop_mobile_actions();
void bpop_mobile_render(SDL_Renderer*,SDL_Texture*,SDL_Texture*);
void bpop_mobile_status(const char*);
void bpop_mobile_destroy();
