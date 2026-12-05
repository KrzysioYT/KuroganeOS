#pragma once

#include "../drivers/framebuffer.hpp"

#include <stddef.h>
#include <stdint.h>

namespace ui {

struct Rect {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
};

struct WindowChromeMetrics;

struct Theme {
    graphics::Color desktop;
    graphics::Color panel;
    graphics::Color panel_alt;
    graphics::Color border;
    graphics::Color text;
    graphics::Color text_muted;
    graphics::Color accent;
    graphics::Color danger;
};

enum class FluxControl : uint8_t {
    Minimize = 0,
    Expand,
    Dismiss,
};

enum class DockIcon : uint8_t {
    Home,
    Terminal,
    Files,
    Monitor,
    Settings,
    About,
    Docs,
    Tools,
};

enum class AppIcon : uint8_t {
    Home = 0,
    Terminal = 1,
    Files = 2,
    Performance = 3,
    Browser = 4,
    Monitor = 5,
    Settings = 6,
    About = 7,
    Folder = 8,
    Document = 9,
    Notification = 10,
};

const Theme& default_theme();
uint32_t desktop_theme_id();
bool set_desktop_theme(uint32_t theme_id);
uint32_t desktop_style_id();
bool set_desktop_style(uint32_t style_id);
uint32_t desktop_background_id();
bool set_desktop_background(uint32_t background_id);
uint32_t desktop_text_scale_percent();
bool set_desktop_text_scale_percent(uint32_t percent);
bool contains(const Rect& rectangle, int32_t x, int32_t y);
void boot_splash(const char* stage, uint32_t progress);
void login_backdrop(const char* status);
void desktop(const char* title);
void desktop_session_status(bool ready);
void panel(const Rect& bounds, bool raised = true);
void window(const Rect& bounds, const char* title);
void flux_window(const Rect& bounds, const char* title, bool focused,
                 const WindowChromeMetrics& chrome);
void flux_control(const Rect& bounds, FluxControl control, bool active = false);
void signal_spine(const Rect& bounds, size_t window_count, size_t focused_position);
void dock_bar(const Rect& bounds, size_t running_count);
void dock_item(const Rect& bounds, DockIcon icon, bool running, bool focused);
void desktop_shortcut(const Rect& bounds, DockIcon icon, const char* label,
                      bool running, bool focused);
void dock_task(const Rect& bounds, const char* title, bool focused, bool minimized);
// Flux Modern wide-screen layout: permanently visible navigation rail.
inline constexpr int32_t kSideDockFooterHeight = 66;
void side_dock(const Rect& bounds);
void side_dock_item(const Rect& bounds, DockIcon icon, const char* label,
                    bool running, bool focused);

// 3.2 keeps these names as ABI/source compatibility wrappers while the visual
// implementation is now the full Red Flux dock.
void pulse_ribbon(const Rect& bounds, size_t window_count);
void pulse_item(const Rect& bounds, const char* title, bool focused, bool minimized);

void label(const Rect& bounds, const char* text,
           graphics::Color color = 0, uint32_t scale = 1);
void button(
    const Rect& bounds, const char* text, bool selected = false,
    bool hovered = false, bool pressed = false, bool destructive = false);
void input_field(
    const Rect& bounds, const char* text, bool focused = false,
    bool hovered = false, bool pressed = false);
void metric_card(
    const Rect& bounds, const char* title, const char* detail,
    uint32_t value, uint32_t maximum);
void notice_card(
    const Rect& bounds, const char* title, const char* detail,
    uint32_t priority);
void toggle_switch(
    const Rect& bounds, const char* title, const char* detail,
    bool checked, bool hovered = false, bool pressed = false);
void app_tile(
    const Rect& bounds, const char* title, const char* subtitle, AppIcon icon,
    bool selected = false, bool pinned = false, bool running = false,
    bool hovered = false, bool pressed = false);
void list_row(
    const Rect& bounds, const char* text, bool selected = false,
    bool disabled = false, bool hovered = false, bool pressed = false);
void progress(const Rect& bounds, uint32_t value, uint32_t maximum);
void separator(int32_t x, int32_t y, int32_t width);

// Legacy helper retained for old diagnostic surfaces.
void taskbar(const char* status);

} // namespace ui
