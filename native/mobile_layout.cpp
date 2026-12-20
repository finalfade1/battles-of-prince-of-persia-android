#include "mobile_layout.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace por::mobile {

bool Rect::contains(float px, float py) const {
    return w > 0 && h > 0 && px >= x && px < x + w && py >= y && py < y + h;
}

Layout make_layout(float width, float height, const Options& options) {
    Layout out;
    out.mode = options.mode;
    const auto i = options.insets;
    const float dp = options.density;
    if (!std::isfinite(width) || !std::isfinite(height) || !std::isfinite(dp) ||
        width <= 0 || height <= 0 || dp <= 0 ||
        !std::isfinite(i.left + i.top + i.right + i.bottom) ||
        i.left < 0 || i.top < 0 || i.right < 0 || i.bottom < 0)
        return out;
    const float safe_w = width - i.left - i.right;
    const float safe_h = height - i.top - i.bottom;
    if (safe_w <= 0 || safe_h <= 0) return out;
    const float pad = std::min({12 * dp, safe_w * 0.025f, safe_h * 0.025f});
    const Rect area{i.left + pad, i.top + pad, safe_w - 2*pad, safe_h - 2*pad};
    const float gap = std::min(12 * dp, area.h * 0.025f);
    if (options.mode == Mode::Touch || options.mode == Mode::Focus) {
        // Compute both panels in width units and keep their 4:3 shape.
        // The same pair swaps places for temporary upper-screen focus.
        const bool wide = area.w > 1.24f * area.h;
        const float credit = std::min(14 * dp, area.h * .04f);
        const float h = area.h - credit;
        auto place = [&](float extra, ScreenSize size, float compactLimit=0) {
            const float height = h - extra;
            const float space = wide ? area.w-gap : (height-gap)*4/3;
            const float limit = wide ? height*4/3 : area.w;
            float large = std::min(limit, space*2/3);
            float small = std::min(limit, space-large);
            // Keep Standard identical to 0.2.1. Interpolate between sizes
            // that actually fit, so a width cap doesn't collapse every step.
            if (size==ScreenSize::Maximum || size==ScreenSize::Larger) {
                const float minimum = std::min((wide ? 191 : 115)*dp, small);
                const float biggest = std::min(limit, space-minimum);
                const float compact = std::min({small,space-biggest,std::max(minimum,biggest*.5f)});
                const bool maxed = size==ScreenSize::Maximum;
                large = maxed ? biggest : (large+biggest)*.5f;
                small = maxed ? compact : (small+compact)*.5f;
                if (compactLimit>0) small=std::min(small,compactLimit);
            } else if (size==ScreenSize::Equal || size==ScreenSize::Balanced) {
                const float equal = std::min(limit, space*.5f);
                const bool same = size==ScreenSize::Equal;
                large = same ? equal : (large+equal)*.5f;
                small = same ? equal : (small+equal)*.5f;
            }
            const float a = options.mode == Mode::Touch ? small : large;
            const float b = options.mode == Mode::Touch ? large : small;
            if (wide) {
                const float x = area.x + (area.w - a - b - gap) / 2;
                out.top = {x, area.y + (height - a*.75f)/2, a, a*.75f};
                out.bottom = {x+a+gap, area.y + (height - b*.75f)/2, b, b*.75f};
            } else {
                const float y = area.y + (height - (a+b)*.75f - gap)/2;
                out.top = {area.x+(area.w-a)/2, y, a, a*.75f};
                out.bottom = {area.x+(area.w-b)/2, y+a*.75f+gap, b, b*.75f};
            }
        };
        // Base the hint strip on the standard split. Otherwise a preset
        // can unexpectedly shrink the battlefield as a hint changes sides.
        auto marginHint = [&]() {
            const Rect side = options.mode==Mode::Touch ? out.top : out.bottom;
            const float above = side.y-area.y-gap;
            const float right = area.x+area.w-side.x-side.w-gap;
            if (!wide && right>=144*dp && side.h>=86*dp) {
                const float height = std::min(112*dp,side.h);
                out.hint = {side.x+side.w+gap,side.y+(side.h-height)/2,right,height};
            } else if (wide && above>=56*dp && side.w>=190*dp) {
                out.hint = {side.x,area.y,side.w,above};
            } else if (!wide && out.top.y-area.y-gap>=52*dp) {
                out.hint = {area.x,area.y,area.w,out.top.y-area.y-gap};
            } else return false;
            return true;
        };
        place(0,ScreenSize::Standard);
        bool fits=marginHint();
        if (fits && options.size!=ScreenSize::Standard) {
            place(0,options.size);
            fits=marginHint();
        }
        if (!fits) {
            const float reserve=std::min(58*dp,h*.25f);
            place(reserve,options.size);
            // Reclaim the strip when the smallest panel frees enough margin.
            if (options.size==ScreenSize::Maximum) {
                place(0,options.size,std::min(out.top.w,out.bottom.w));
                fits=marginHint();
                if (!fits) place(reserve,options.size);
            }
            if (!fits) out.hint={area.x,area.y+h-reserve+gap*.5f,area.w,reserve-gap*.5f};
        }
        const float mark = std::min(area.w, 82*dp);
        out.watermark = {area.x+area.w-mark, area.y+h, mark, credit};
        return out;
    }
    // Tall cover displays put controls below the screens. The open display
    // puts them in the unused margins beside the bottom touchscreen.
    const bool side_controls = options.mode == Mode::BigScreen && safe_w/safe_h >= 0.65f;
    float screen_w, screen_y;
    if (side_controls) {
        const float rail = std::min(136 * dp, area.w * 0.25f);
        screen_w = std::min(area.w - 2*rail, (area.h-gap) / 1.5f);
        screen_y = area.y + (area.h - 1.5f*screen_w-gap) / 2;
    } else {
        const float tray = std::min(200*dp, area.h * 0.32f);
        screen_w = std::min(area.w, (area.h-tray-gap) / 1.5f);
        screen_y = area.y;
    }
    const float screen_x = area.x + (area.w-screen_w)/2;
    const float screen_h = screen_w*0.75f;
    out.top = {screen_x, screen_y, screen_w, screen_h};
    out.bottom = {screen_x, screen_y + screen_h + gap, screen_w, screen_h};
    if (side_controls) {
        out.left_controls = {area.x, out.bottom.y, screen_x-area.x, screen_h};
        out.right_controls = {screen_x+screen_w, out.bottom.y,
                              area.x+area.w-screen_x-screen_w, screen_h};
    } else {
        const float y = out.bottom.y+screen_h+gap;
        const float h = std::max(0.0f, area.y+area.h-y);
        out.left_controls = {area.x, y, area.w*0.40f, h};
        out.right_controls = {area.x+area.w*0.60f, y, area.w*0.40f, h};
    }
    const Rect left = out.left_controls, right = out.right_controls;
    const float s = std::min({dp, left.w/136, right.w/136, left.h/260, right.h/260});
    if (s <= 0) return out;
    const float lx = left.x+left.w/2, rx = right.x+right.w/2;
    const float cy = left.y+left.h*0.49f;
    const auto rect = [](float cx, float cy, float w, float h) {
        return Rect{cx-w/2, cy-h/2, w, h};
    };
    out.controls.push_back({rect(lx, left.y+24*s, 104*s, 28*s), "L", L});
    out.controls.push_back({rect(rx, right.y+24*s, 104*s, 28*s), "R", R});
    out.controls.push_back({rect(lx, cy, 112*s, 112*s), "D-pad", 0});
    const float step = 33*s, size = 42*s;
    out.controls.push_back({rect(rx, cy-step, size, size), "X", X, true});
    out.controls.push_back({rect(rx+step, cy, size, size), "A", A, true});
    out.controls.push_back({rect(rx, cy+step, size, size), "B", B, true});
    out.controls.push_back({rect(rx-step, cy, size, size), "Y", Y, true});
    out.controls.push_back({rect(lx, left.y+left.h-44*s, 96*s, 24*s), "SELECT", Select});
    out.controls.push_back({rect(rx, right.y+right.h-44*s, 96*s, 24*s), "START", Start});
    out.watermark = rect(rx, right.y+right.h-10*s, 80*s, 12*s);
    return out;
}

std::optional<DsPoint> to_ds_touch(const Layout& layout, float x, float y) {
    const Rect r = layout.bottom;
    if (!r.contains(x,y)) return std::nullopt;
    return DsPoint{
        static_cast<uint16_t>(std::clamp(static_cast<int>((x-r.x)*256/r.w),0,255)),
        static_cast<uint16_t>(std::clamp(static_cast<int>((y-r.y)*192/r.h),0,191))};
}

InputRouter::InputRouter(Layout layout) : layout_(std::move(layout)) {}

uint16_t InputRouter::keys_at(float x, float y) const {
    uint16_t keys = 0;
    for (const auto& c : layout_.controls) {
        if (!c.bounds.contains(x,y)) continue;
        const float dx = (x-c.bounds.x)/c.bounds.w*2-1;
        const float dy = (y-c.bounds.y)/c.bounds.h*2-1;
        if (c.circle && dx*dx+dy*dy > 1) continue;
        if (c.key) keys |= c.key;
        else {
            if (dx < -0.24f) keys |= Left;
            if (dx > 0.24f) keys |= Right;
            if (dy < -0.24f) keys |= Up;
            if (dy > 0.24f) keys |= Down;
        }
    }
    return keys;
}

void InputRouter::update_pen(float x, float y) {
    const auto p = to_ds_touch(layout_,x,y);
    pen_.touch_down = p.has_value();
    if (p) { pen_.touch_x = p->x; pen_.touch_y = p->y; }
}

void InputRouter::pointer_down(int id, float x, float y) {
    if (pointers_.count(id)) return;
    if (layout_.bottom.contains(x,y)) {
        if (pen_id_) return;  // DS has one stylus contact, not multiple pens.
        pen_id_ = id;
        pointers_[id] = {true,0};
        update_pen(x,y);
    } else {
        const auto keys = keys_at(x,y);
        const bool pad = std::any_of(layout_.controls.begin(),layout_.controls.end(),
            [x,y](const Control& c) { return c.key == 0 && c.bounds.contains(x,y); });
        if (keys || pad) pointers_[id] = {false,keys};
    }
}

void InputRouter::pointer_move(int id, float x, float y) {
    const auto p = pointers_.find(id);
    if (p == pointers_.end()) return;
    if (p->second.pen) update_pen(x,y);
    else p->second.keys = keys_at(x,y);
}

void InputRouter::pointer_up(int id) {
    pointers_.erase(id);
    if (pen_id_ == id) { pen_id_.reset(); pen_.touch_down = false; }
}

void InputRouter::cancel_all() {
    pointers_.clear();
    pen_id_.reset();
    pen_ = {};
}

void InputRouter::set_layout(Layout layout) {
    cancel_all();
    layout_ = std::move(layout);
}

InputState InputRouter::state() const {
    InputState out = pen_;
    for (const auto& [id,pointer] : pointers_) out.pressed |= pointer.keys;
    return out;
}

void InputMailbox::publish(InputState state) {
    std::lock_guard<std::mutex> lock(mutex_);
    state_ = state;
}

InputState InputMailbox::latest() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

}  // namespace por::mobile
