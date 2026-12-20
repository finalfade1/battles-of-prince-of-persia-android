#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <vector>

namespace por::mobile {

enum class Mode { Standard, BigScreen, Touch, Focus };
enum Key : uint16_t {
    A = 1u << 0, B = 1u << 1, Select = 1u << 2, Start = 1u << 3,
    Right = 1u << 4, Left = 1u << 5, Up = 1u << 6, Down = 1u << 7,
    R = 1u << 8, L = 1u << 9, X = 1u << 10, Y = 1u << 11
};

struct Rect {
    float x{}, y{}, w{}, h{};
    bool contains(float px, float py) const;
};
struct Insets { float left{}, top{}, right{}, bottom{}; };
// Persisted indices match GameActivity.SIZES.
enum class ScreenSize { Maximum, Larger, Standard, Balanced, Equal };
struct Options {
    Mode mode{Mode::BigScreen};
    float density{1};
    Insets insets{};
    ScreenSize size{ScreenSize::Standard};
};
struct Control {
    Rect bounds;
    const char* label;
    uint16_t key;  // Zero means the directional pad.
    bool circle{};
};
struct Layout {
    Rect top, bottom, left_controls, right_controls, watermark, hint;
    std::vector<Control> controls;
    Mode mode{Mode::BigScreen};
    const char* watermark_text{"finalfade1"};
    float watermark_opacity{0.16f};
};
struct DsPoint { uint16_t x, y; };

Layout make_layout(float width, float height, const Options& options = {});
std::optional<DsPoint> to_ds_touch(const Layout&, float x, float y);

struct InputState {
    uint16_t pressed{};
    uint16_t touch_x{}, touch_y{};
    bool touch_down{};
    // nds_set_key_mask uses twelve active-low bits, including X and Y.
    uint16_t active_low_keys(uint16_t physical_pressed = 0) const {
        return static_cast<uint16_t>(~(pressed | physical_pressed) & 0x0fffu);
    }
};

// Call on one event thread. A pointer keeps its initial pen/control role;
// dragging a button into the lower display never creates a stylus press.
class InputRouter {
public:
    explicit InputRouter(Layout layout);
    void pointer_down(int id, float x, float y);
    void pointer_move(int id, float x, float y);
    void pointer_up(int id);
    void cancel_all();
    void set_layout(Layout layout);  // Resize/fold/rotation releases all inputs.
    InputState state() const;
private:
    struct Pointer { bool pen; uint16_t keys{}; };
    uint16_t keys_at(float x, float y) const;
    void update_pen(float x, float y);
    Layout layout_;
    std::map<int, Pointer> pointers_;
    std::optional<int> pen_id_;
    InputState pen_{};
};

// Optional mailbox for consumers on a separate thread.
class InputMailbox {
public:
    void publish(InputState state);
    InputState latest() const;
private:
    mutable std::mutex mutex_;
    InputState state_{};
};

}  // namespace por::mobile
