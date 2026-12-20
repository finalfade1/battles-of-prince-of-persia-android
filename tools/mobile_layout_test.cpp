#include "mobile_layout.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>

using namespace por::mobile;
static int checks = 0;
static void require(bool value, const char* message) {
    ++checks;
    if (!value) { std::cerr << message << '\n'; std::exit(1); }
}
static bool near(float a, float b) { return std::abs(a-b) < 0.001f; }
static bool overlaps(Rect a, Rect b) {
    return a.x < b.x+b.w && b.x < a.x+a.w && a.y < b.y+b.h && b.y < a.y+a.h;
}
static const Control& control(const Layout& layout, const char* label) {
    for (const auto& c : layout.controls) if (std::string(c.label) == label) return c;
    std::cerr << "missing control " << label << '\n'; std::exit(1);
}
static void press(InputRouter& input, int id, const Control& c) {
    input.pointer_down(id,c.bounds.x+c.bounds.w/2,c.bounds.y+c.bounds.h/2);
}

int main() {
    // One foldable layout with asymmetric cutout/system insets. These are
    // geometry/input cases, not gameplay runs or a performance matrix.
    const auto layout = make_layout(1000,1100,{Mode::BigScreen,1,{24,36,12,20}});
    require(near(layout.top.w/layout.top.h,4.0f/3),"top aspect ratio");
    require(near(layout.bottom.w/layout.bottom.h,4.0f/3),"bottom aspect ratio");
    require(near(layout.top.w,layout.bottom.w),"equal display size");
    require(layout.top.y+layout.top.h < layout.bottom.y,"separate stacked displays");
    require(layout.top.x >= 24 && layout.top.y >= 36,"safe insets");
    require(layout.bottom.x+layout.bottom.w <= 988 && layout.bottom.y+layout.bottom.h <= 1080,"safe lower bounds");
    for (const auto& c : layout.controls) {
        require(!overlaps(c.bounds,layout.top) && !overlaps(c.bounds,layout.bottom),"controls cover a DS display");
        require(c.bounds.x >= 24 && c.bounds.x+c.bounds.w <= 988,"control horizontal safe bounds");
        require(c.bounds.y >= layout.bottom.y && c.bounds.y+c.bounds.h <= layout.bottom.y+layout.bottom.h,"controls beside the lower screen");
    }
    require(!overlaps(layout.watermark,layout.bottom),"watermark covers game");
    for (const auto& c : layout.controls) require(!overlaps(layout.watermark,c.bounds),"watermark covers control");
    require(std::string(layout.watermark_text)=="finalfade1" && layout.watermark_opacity < 0.2f,"small translucent watermark");
    const auto r = layout.bottom;
    auto point = to_ds_touch(layout,r.x,r.y);
    require(point && point->x==0 && point->y==0,"top-left DS coordinate");
    point = to_ds_touch(layout,r.x+r.w/2,r.y+r.h/2);
    require(point && point->x==128 && point->y==96,"center DS coordinate");
    point = to_ds_touch(layout,r.x+r.w-0.01f,r.y+r.h-0.01f);
    require(point && point->x==255 && point->y==191,"last DS pixel");
    require(!to_ds_touch(layout,r.x+r.w,r.y+r.h/2),"exclusive display edge");
    require(!to_ds_touch(layout,layout.top.x+20,layout.top.y+20),"top display is not touch-sensitive");
    require(!to_ds_touch(layout,r.x-1,r.y),"black margin is not touch-sensitive");
    require(!to_ds_touch(layout,std::numeric_limits<float>::quiet_NaN(),r.y),"nonfinite pointer rejected");

    InputRouter input(layout);
    input.pointer_down(1,r.x+r.w/2,r.y+r.h/2);
    press(input,2,control(layout,"A"));
    require(input.state().touch_down && input.state().pressed==A,"stylus and button simultaneously");
    input.pointer_down(3,r.x+10,r.y+10);
    require(input.state().touch_x==128 && input.state().touch_y==96,"second finger does not steal stylus");
    input.pointer_move(1,r.x+r.w-0.01f,r.y+r.h-0.01f);
    require(input.state().touch_x==255 && input.state().touch_y==191,"stylus drag maps correctly");
    input.pointer_move(1,r.x-5,r.y);
    require(!input.state().touch_down && input.state().pressed==A,"leaving screen lifts pen without releasing button");
    input.pointer_move(1,r.x+1,r.y+1);
    require(input.state().touch_down,"captured pen can reenter screen");
    input.pointer_up(1);
    require(!input.state().touch_down && input.state().pressed==A,"lifting pen preserves controller");
    input.pointer_move(2,r.x+10,r.y+10);
    require(!input.state().touch_down && !input.state().pressed,"button drag cannot become stylus");
    input.cancel_all();
    press(input,4,control(layout,"A")); press(input,5,control(layout,"A"));
    input.pointer_up(4);
    require(input.state().pressed==A,"one finger release preserves another held button");
    input.pointer_up(5);
    require(input.state().pressed==0,"last button finger releases key");
    const auto pad = control(layout,"D-pad").bounds;
    input.pointer_down(6,pad.x+pad.w/2,pad.y+pad.h/2);
    input.pointer_move(6,pad.x+pad.w*0.2f,pad.y+pad.h*0.2f);
    require(input.state().pressed==(Left|Up),"diagonal D-pad slide from neutral center");
    input.pointer_up(6);
    for (const auto& c : layout.controls) if (c.key) {
        press(input,7,c);
        require(input.state().pressed==c.key,"DS button identity");
        input.pointer_up(7);
    }
    press(input,8,control(layout,"L"));
    input.pointer_down(9,r.x+1,r.y+1);
    input.set_layout(make_layout(420,900,{Mode::Standard}));
    require(!input.state().pressed && !input.state().touch_down,"resize releases pen and buttons");
    input.pointer_move(8,1,1);
    require(!input.state().pressed,"old pointer cannot stick after resize");
    InputState state{static_cast<uint16_t>(A|X),128,96,true};
    require(state.active_low_keys(Y)==static_cast<uint16_t>(0x0fff & ~(A|X|Y)),"active-low X/Y and physical controller merge");
    InputMailbox mailbox;
    mailbox.publish(state);
    require(mailbox.latest().touch_down && mailbox.latest().touch_x==128,"cross-thread snapshot");
    mailbox.publish({});
    require(!mailbox.latest().touch_down && mailbox.latest().active_low_keys()==0x0fff,"cancel snapshot releases all input");
    const auto standard = make_layout(420,900,{Mode::Standard});
    require(standard.left_controls.y >= standard.bottom.y+standard.bottom.h,"standard mode controls below displays");
    const auto cover = make_layout(1080,2520,{Mode::BigScreen,3,{0,132,0,0}});
    require(cover.left_controls.y >= cover.bottom.y+cover.bottom.h,"cover display moves controls below DS screens");
    for (const auto& c : cover.controls)
        require(!overlaps(c.bounds,cover.top) && !overlaps(c.bounds,cover.bottom),"cover controls do not cover the game");
    require(make_layout(0,0).controls.empty(),"transient zero viewport");
    require(make_layout(100,100,{Mode::BigScreen,1,{100,0,0,0}}).controls.empty(),"fully inset viewport");
    std::cout << checks << " mobile layout/input checks passed\n";
}
