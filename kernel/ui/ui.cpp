#include "ui.hpp"
#include "text_fit.hpp"
#include "window_chrome.hpp"

#include "../../common/version.h"
#include <kurogane/design.h>

namespace ui {

namespace {
Theme kTheme = {
    KU_FLUX_COLOR_VOID_BLACK,       // desktop
    KU_FLUX_COLOR_SURFACE,          // panel
    KU_FLUX_COLOR_BACKGROUND,       // panel_alt
    KU_FLUX_COLOR_BORDER,           // border
    KU_FLUX_COLOR_TEXT_PRIMARY,     // text
    KU_FLUX_COLOR_TEXT_SECONDARY,   // text_muted
    KU_FLUX_COLOR_ACCENT,           // accent
    KU_FLUX_COLOR_DANGER,           // danger
};

uint32_t gThemeId = KU_FLUX_THEME_RED;
uint32_t gStyleId = KU_FLUX_STYLE_MODERN;
uint32_t gBackgroundId = KU_FLUX_BACKGROUND_FORGED;
graphics::Color kRedBright = KU_FLUX_COLOR_BORDER_FOCUS;
graphics::Color kRedHot = KU_FLUX_COLOR_ACCENT;
graphics::Color kRedDeep = KU_FLUX_COLOR_ACCENT_DEEP;
graphics::Color kRedMuted = KU_FLUX_COLOR_ACCENT_MUTED;
constexpr graphics::Color kGraphite = KU_FLUX_COLOR_SURFACE_ELEVATED;
constexpr graphics::Color kGraphiteRaised = KU_FLUX_COLOR_SURFACE_ELEVATED;
constexpr graphics::Color kGraphiteFocused = graphics::rgb(38, 35, 40);
constexpr graphics::Color kSteel = KU_FLUX_COLOR_STEEL;
constexpr graphics::Color kInactiveSignal = KU_FLUX_COLOR_INACTIVE;
constexpr graphics::Color kSurfaceShadow = KU_FLUX_COLOR_SHADOW;
constexpr graphics::Color kHeaderBand = graphics::rgb(12, 13, 16);
constexpr graphics::Color kDockSurface = graphics::rgb(14, 15, 18);
constexpr graphics::Color kDockRaised = graphics::rgb(27, 28, 33);

int32_t scaled_ui_metric(int32_t value, uint32_t scale_percent) {
    const int64_t scaled =
        static_cast<int64_t>(value) * scale_percent + 50;
    return static_cast<int32_t>(scaled / 100);
}

// The web reference uses machined, square steel frames. Keep all Modern
// widgets on the same one-pixel grid; Classic keeps its original decoration.
void modern_surface(const Rect& bounds, graphics::Color surface,
                    graphics::Color border, uint32_t /*radius*/ = 9U,
                    uint32_t scale_percent = 100U) {
    if (bounds.width <= 2 || bounds.height <= 2) return;
    graphics::fill_rect(
        bounds.x + scaled_ui_metric(3, scale_percent),
        bounds.y + scaled_ui_metric(4, scale_percent),
        bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y,
                        bounds.width, bounds.height, surface);
    graphics::draw_rect(bounds.x, bounds.y,
                        bounds.width, bounds.height, border);
}

bool modern_wide_desktop() {
    return gStyleId == KU_FLUX_STYLE_MODERN &&
        graphics::width() >= 1024U && graphics::height() >= 720U;
}

constexpr char kSessionLabel[] = "DESKTOP SESSION:";
constexpr int32_t kHeaderGap = 8;
constexpr int32_t kSessionDotWidth = 5;

int32_t desktop_session_x(int32_t width) {
    const int32_t label = static_cast<int32_t>(graphics::measure_text_width(kSessionLabel));
    const int32_t value = static_cast<int32_t>(graphics::measure_text_width("OFFLINE"));
    return (width - label - value - 2 * kHeaderGap - kSessionDotWidth) / 2;
}

bool text_equals(const char* left, const char* right) {
    if (left == nullptr || right == nullptr) return false;
    size_t index = 0U;
    while (left[index] != '\0' && left[index] == right[index]) ++index;
    return left[index] == right[index];
}

bool text_starts_with(const char* text, const char* prefix) {
    if (text == nullptr || prefix == nullptr) return false;
    size_t index = 0U;
    while (prefix[index] != '\0') {
        if (text[index] != prefix[index]) return false;
        ++index;
    }
    return true;
}

int32_t iabs(int32_t value) {
    return value < 0 ? -value : value;
}

void line(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
          graphics::Color color) {
    const int32_t dx = iabs(x1 - x0);
    const int32_t sx = x0 < x1 ? 1 : -1;
    const int32_t dy = -iabs(y1 - y0);
    const int32_t sy = y0 < y1 ? 1 : -1;
    int32_t error = dx + dy;
    for (;;) {
        graphics::put_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        const int32_t doubled = error * 2;
        if (doubled >= dy) {
            error += dy;
            x0 += sx;
        }
        if (doubled <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

void signal_node(int32_t x, int32_t y, graphics::Color color) {
    graphics::fill_rect(x + 2, y, 4, 2, color);
    graphics::fill_rect(x, y + 2, 8, 4, color);
    graphics::fill_rect(x + 2, y + 6, 4, 2, color);
    graphics::fill_rect(x + 3, y + 3, 2, 2, kTheme.desktop);
}

void corner_marks(const Rect& bounds, graphics::Color color) {
    constexpr int32_t mark = 12;
    graphics::fill_rect(bounds.x, bounds.y, mark, 2, color);
    graphics::fill_rect(bounds.x, bounds.y, 2, mark, color);
    graphics::fill_rect(bounds.x + bounds.width - mark, bounds.y, mark, 2, color);
    graphics::fill_rect(bounds.x + bounds.width - 2, bounds.y, 2, mark, color);
    graphics::fill_rect(bounds.x, bounds.y + bounds.height - 2, mark, 2, color);
    graphics::fill_rect(bounds.x, bounds.y + bounds.height - mark, 2, mark, color);
    graphics::fill_rect(bounds.x + bounds.width - mark,
                        bounds.y + bounds.height - 2, mark, 2, color);
    graphics::fill_rect(bounds.x + bounds.width - 2,
                        bounds.y + bounds.height - mark, 2, mark, color);
}

void control_minimize(const Rect& bounds, graphics::Color color) {
    const int32_t y = bounds.y + bounds.height / 2 + 3;
    graphics::fill_rect(bounds.x + 6, y, bounds.width - 12, 2, color);
}

void control_expand(const Rect& bounds, graphics::Color color) {
    const int32_t left = bounds.x + 6;
    const int32_t top = bounds.y + 5;
    const int32_t right = bounds.x + bounds.width - 7;
    const int32_t bottom = bounds.y + bounds.height - 6;
    graphics::fill_rect(left, top, 7, 2, color);
    graphics::fill_rect(left, top, 2, 7, color);
    graphics::fill_rect(right - 5, bottom, 7, 2, color);
    graphics::fill_rect(right, bottom - 5, 2, 7, color);
}

void control_dismiss(const Rect& bounds, graphics::Color color) {
    line(bounds.x + 7, bounds.y + 5,
         bounds.x + bounds.width - 8, bounds.y + bounds.height - 6, color);
    line(bounds.x + bounds.width - 8, bounds.y + 5,
         bounds.x + 7, bounds.y + bounds.height - 6, color);
    line(bounds.x + 8, bounds.y + 5,
         bounds.x + bounds.width - 7, bounds.y + bounds.height - 6, color);
    line(bounds.x + bounds.width - 7, bounds.y + 5,
         bounds.x + 8, bounds.y + bounds.height - 6, color);
}

void red_chevron(int32_t center_x, int32_t y) {
    graphics::fill_rect(center_x - 18, y, 12, 2, kRedMuted);
    graphics::fill_rect(center_x - 10, y + 2, 10, 2, kTheme.accent);
    graphics::fill_rect(center_x, y + 2, 10, 2, kTheme.accent);
    graphics::fill_rect(center_x + 6, y, 12, 2, kRedMuted);
    graphics::fill_rect(center_x - 2, y + 4, 4, 5, kRedBright);
}

void backdrop_gradient() {
    if (!graphics::available()) return;
    const int32_t width = static_cast<int32_t>(graphics::width());
    const int32_t height = static_cast<int32_t>(graphics::height());
    graphics::clear(kTheme.desktop);
    for (int32_t y = 0; y < height; y += 4) {
        const uint32_t position = height > 0
            ? static_cast<uint32_t>((static_cast<uint64_t>(y) * 9U) /
                                    static_cast<uint32_t>(height))
            : 0U;
        // Preserve the selected palette's neutral desktop tint across
        // the whole display. The original red-era backdrop discarded the
        // theme ID by hardcoding a grayscale gradient.
        const uint8_t red = static_cast<uint8_t>((kTheme.desktop >> 16U) & 0xFFU);
        const uint8_t green = static_cast<uint8_t>((kTheme.desktop >> 8U) & 0xFFU);
        const uint8_t blue = static_cast<uint8_t>(kTheme.desktop & 0xFFU);
        const uint8_t lift = static_cast<uint8_t>(position + 2U);
        graphics::fill_rect(0, y, width, 4, graphics::rgb(
            static_cast<uint8_t>(red + lift),
            static_cast<uint8_t>(green + lift),
            static_cast<uint8_t>(blue + lift)));
    }
    graphics::fill_rect(0, 0, width, 3, kRedDeep);
}

void brand_mark(int32_t center_x, int32_t center_y, int32_t scale,
                graphics::Color primary, graphics::Color secondary) {
    if (scale < 1) scale = 1;
    const int32_t r = 15 * scale;
    // Angular outer crest inspired by the wolf/ring language of the logo.
    line(center_x - r, center_y, center_x, center_y - r, secondary);
    line(center_x, center_y - r, center_x + r, center_y, secondary);
    line(center_x + r, center_y, center_x, center_y + r, secondary);
    line(center_x, center_y + r, center_x - r, center_y, secondary);
    line(center_x - r + scale * 2, center_y,
         center_x, center_y - r + scale * 2, primary);
    line(center_x, center_y - r + scale * 2,
         center_x + r - scale * 2, center_y, primary);

    // Inner asymmetric shard: a compact Kurogane signature rather than a
    // Windows/macOS/Linux-derived icon.
    line(center_x - 5 * scale, center_y - 7 * scale,
         center_x - 5 * scale, center_y + 7 * scale, primary);
    line(center_x - 4 * scale, center_y,
         center_x + 6 * scale, center_y - 7 * scale, primary);
    line(center_x - 4 * scale, center_y,
         center_x + 7 * scale, center_y + 7 * scale, kRedBright);
    graphics::fill_rect(center_x - scale, center_y - scale,
                        scale * 3, scale * 3, kRedBright);
}

void dock_icon(const Rect& bounds, DockIcon icon,
               graphics::Color foreground, graphics::Color accent,
               uint32_t scale_percent = 100U) {
    const int32_t cx = bounds.x + bounds.width / 2;
    const int32_t cy = bounds.y + bounds.height / 2;
    const int32_t extent = bounds.width < bounds.height ? bounds.width : bounds.height;
    if (extent <= 0) return;
    if (extent < 52) {
        const uint32_t fit = static_cast<uint32_t>(extent * 100 / 26);
        if (scale_percent > fit) scale_percent = fit;
    }
    const auto px = [scale_percent](int32_t value) { return scaled_ui_metric(value, scale_percent); };
    const uint32_t stroke = static_cast<uint32_t>(px(2));
    switch (icon) {
        case DockIcon::Home:
            brand_mark(cx, cy, 1, accent, foreground);
            break;
        case DockIcon::Terminal:
            line(cx - px(9), cy - px(7), cx - px(2), cy, foreground);
            line(cx - px(9), cy + px(7), cx - px(2), cy, foreground);
            graphics::fill_rect(cx + px(1), cy + px(6), px(10), px(2), accent);
            break;
        case DockIcon::Files:
            graphics::fill_rect(cx - px(10), cy - px(7), px(8), px(4), accent);
            graphics::draw_rect(cx - px(11), cy - px(4), px(22), px(15), foreground, stroke);
            graphics::fill_rect(cx - px(8), cy, px(16), px(2), kDockRaised);
            break;
        case DockIcon::Monitor:
            graphics::fill_rect(cx - px(10), cy + px(3), px(4), px(7), foreground);
            graphics::fill_rect(cx - px(3), cy - px(2), px(4), px(12), accent);
            graphics::fill_rect(cx + px(4), cy - px(8), px(4), px(18), foreground);
            break;
        case DockIcon::Settings:
            graphics::draw_rect(cx - px(8), cy - px(8), px(16), px(16), foreground, stroke);
            graphics::fill_rect(cx - px(2), cy - px(11), px(4), px(22), accent);
            graphics::fill_rect(cx - px(11), cy - px(2), px(22), px(4), accent);
            graphics::fill_rect(cx - px(2), cy - px(2), px(4), px(4), kDockSurface);
            break;
        case DockIcon::About:
            graphics::fill_rect(cx - px(2), cy - px(7), px(4), px(4), accent);
            graphics::fill_rect(cx - px(2), cy, px(4), px(11), foreground);
            break;
        case DockIcon::Docs:
            graphics::draw_rect(cx - px(12), cy - px(9), px(11), px(19), foreground, stroke);
            graphics::draw_rect(cx + px(1), cy - px(9), px(11), px(19), foreground, stroke);
            graphics::fill_rect(cx - px(1), cy - px(7), px(2), px(17), accent);
            break;
        case DockIcon::Tools:
            line(cx - px(9), cy + px(10), cx + px(5), cy - px(4), foreground);
            line(cx - px(7), cy + px(10), cx + px(7), cy - px(4), foreground);
            line(cx + px(5), cy - px(4), cx + px(10), cy - px(10), accent);
            line(cx + px(7), cy - px(4), cx + px(11), cy - px(8), accent);
            break;
    }
}
void app_icon_glyph(
    const Rect& bounds, AppIcon icon,
    graphics::Color foreground, graphics::Color accent,
    uint32_t scale_percent) {
    const int32_t x = bounds.x + scaled_ui_metric(10, scale_percent);
    const int32_t y = bounds.y + scaled_ui_metric(12, scale_percent);
    const auto metric = [scale_percent](int32_t value) {
        return scaled_ui_metric(value, scale_percent);
    };
    switch (icon) {
        case AppIcon::Terminal:
            graphics::draw_rect(x, y, metric(28), metric(24), foreground);
            graphics::draw_text(
                x + metric(5), y + metric(8), ">_", accent, kTheme.panel_alt, 1U, true);
            break;
        case AppIcon::Files:
            graphics::fill_rect(x, y + metric(5), metric(30), metric(22), foreground);
            graphics::fill_rect(x + metric(3), y, metric(12), metric(7), foreground);
            graphics::fill_rect(
                x + metric(3), y + metric(10), metric(24), metric(14), kGraphite);
            break;
        case AppIcon::Performance:
            graphics::draw_rect(x, y, metric(30), metric(26), foreground);
            graphics::fill_rect(
                x + metric(5), y + metric(15), metric(4), metric(7), accent);
            graphics::fill_rect(
                x + metric(13), y + metric(10), metric(4), metric(12), accent);
            graphics::fill_rect(
                x + metric(21), y + metric(5), metric(4), metric(17), accent);
            break;
        case AppIcon::Browser:
            graphics::draw_rect(x, y, metric(30), metric(26), foreground);
            graphics::fill_rect(x, y + metric(6), metric(30), metric(1), accent);
            graphics::draw_rect(
                x + metric(8), y + metric(10), metric(14), metric(11), accent);
            break;
        case AppIcon::Monitor:
            graphics::draw_rect(x, y, metric(30), metric(22), foreground);
            line(x + metric(4), y + metric(13),
                 x + metric(9), y + metric(13), accent);
            line(x + metric(9), y + metric(13),
                 x + metric(13), y + metric(7), accent);
            line(x + metric(13), y + metric(7),
                 x + metric(18), y + metric(17), accent);
            line(x + metric(18), y + metric(17),
                 x + metric(25), y + metric(10), accent);
            graphics::fill_rect(
                x + metric(12), y + metric(24), metric(7), metric(2), foreground);
            break;
        case AppIcon::Settings:
            graphics::draw_rect(
                x + metric(6), y + metric(4), metric(18), metric(18), foreground);
            graphics::fill_rect(
                x + metric(13), y, metric(4), metric(26), accent);
            graphics::fill_rect(
                x + metric(2), y + metric(11), metric(26), metric(4), accent);
            graphics::fill_rect(
                x + metric(11), y + metric(9), metric(8), metric(8), kGraphite);
            break;
        case AppIcon::About:
            graphics::draw_rect(
                x + metric(6), y, metric(18), metric(26), foreground);
            graphics::fill_rect(
                x + metric(13), y + metric(5), metric(4), metric(4), accent);
            graphics::fill_rect(
                x + metric(13), y + metric(12), metric(4), metric(9), accent);
            break;
        case AppIcon::Folder:
            graphics::fill_rect(x, y + metric(6), metric(30), metric(21), foreground);
            graphics::fill_rect(
                x + metric(3), y + metric(1), metric(13), metric(7), foreground);
            graphics::fill_rect(
                x + metric(4), y + metric(11), metric(22), metric(12), kGraphite);
            graphics::fill_rect(
                x + metric(6), y + metric(14), metric(18), metric(2), accent);
            break;
        case AppIcon::Document:
            graphics::draw_rect(
                x + metric(4), y, metric(22), metric(27), foreground);
            graphics::fill_rect(
                x + metric(9), y + metric(7), metric(12), metric(2), accent);
            graphics::fill_rect(
                x + metric(9), y + metric(13), metric(12), metric(2), foreground);
            graphics::fill_rect(
                x + metric(9), y + metric(19), metric(9), metric(2), foreground);
            break;
        case AppIcon::Notification:
            graphics::draw_rect(
                x + metric(8), y + metric(5), metric(15), metric(17), foreground);
            graphics::fill_rect(
                x + metric(11), y + metric(2), metric(9), metric(4), foreground);
            graphics::fill_rect(
                x + metric(5), y + metric(20), metric(21), metric(3), accent);
            graphics::fill_rect(
                x + metric(13), y + metric(25), metric(5), metric(2), foreground);
            break;
        case AppIcon::Home:
        default:
            graphics::fill_rect(
                x + metric(5), y + metric(10), metric(21), metric(16), foreground);
            line(x + metric(4), y + metric(11),
                 x + metric(15), y, accent);
            line(x + metric(15), y,
                 x + metric(27), y + metric(11), accent);
            break;
    }
}

} // namespace

const Theme& default_theme() { return kTheme; }

uint32_t desktop_theme_id() { return gThemeId; }

uint32_t desktop_style_id() { return gStyleId; }
bool set_desktop_style(uint32_t id) {
    if (id >= KU_FLUX_STYLE_COUNT) return false;
    gStyleId = id;
    return true;
}
uint32_t desktop_background_id() { return gBackgroundId; }
bool set_desktop_background(uint32_t id) {
    if (id >= KU_FLUX_BACKGROUND_COUNT) return false;
    gBackgroundId = id;
    return true;
}
uint32_t desktop_text_scale_percent() {
    return graphics::text_scale_percent();
}
bool set_desktop_text_scale_percent(uint32_t percent) {
    return graphics::set_text_scale_percent(percent);
}
bool set_desktop_theme(uint32_t id) {
    if (id >= KU_FLUX_THEME_COUNT) return false;
    const ku_flux_palette palette = ku_flux_theme_palette(id);
    gThemeId = id;
    kTheme.desktop = palette.desktop;
    kTheme.panel = palette.panel;
    kTheme.panel_alt = palette.background;
    kTheme.border = palette.border;
    kTheme.text = palette.text;
    kTheme.text_muted = palette.text_muted;
    kTheme.accent = palette.accent;
    kTheme.danger = palette.danger;
    kRedBright = palette.accent_focus;
    kRedHot = palette.accent;
    kRedDeep = palette.accent_deep;
    kRedMuted = palette.accent_muted;
    return true;
}

bool contains(const Rect& rectangle, int32_t x, int32_t y) {
    return x >= rectangle.x && y >= rectangle.y &&
           x < rectangle.x + rectangle.width &&
           y < rectangle.y + rectangle.height;
}

void boot_splash(const char* stage, uint32_t progress_value) {
    if (!graphics::available()) return;
    graphics::reset_clip();
    graphics::reset_text_scale_limit();
    backdrop_gradient();
    const int32_t width = static_cast<int32_t>(graphics::width());
    const int32_t height = static_cast<int32_t>(graphics::height());
    const int32_t cx = width / 2;
    const int32_t cy = height / 2;

    brand_mark(cx, cy - 92, 4, kRedBright, kRedDeep);
    graphics::draw_text(cx - 114, cy - 20, "KUROGANEOS",
                        kTheme.text, kTheme.desktop, 3U, true);
    graphics::draw_text(cx - 62, cy + 18, KUROGANE_VERSION_STRING,
                        kTheme.text_muted, kTheme.desktop, 2U, true);
    graphics::draw_text(cx - 108, cy + 54,
                        stage ? stage : "INITIALIZING RED FLUX",
                        kTheme.text_muted, kTheme.desktop, 1U, true);

    const int32_t bar_width = width > 520 ? 360 : width - 120;
    const int32_t bar_x = (width - bar_width) / 2;
    const int32_t bar_y = cy + 82;
    graphics::fill_rect(bar_x, bar_y, bar_width, 4, kInactiveSignal);
    if (progress_value > 100U) progress_value = 100U;
    const int32_t active = static_cast<int32_t>(
        (static_cast<uint64_t>(bar_width) * progress_value) / 100U);
    if (active > 0) graphics::fill_rect(bar_x, bar_y, active, 4, kRedHot);
    red_chevron(cx, bar_y + 22);
}

void login_backdrop(const char* status) {
    if (!graphics::available()) return;
    graphics::reset_clip();
    graphics::reset_text_scale_limit();
    backdrop_gradient();
    const int32_t width = static_cast<int32_t>(graphics::width());
    const int32_t height = static_cast<int32_t>(graphics::height());
    const int32_t cx = width / 2;

    brand_mark(cx, 132, 4, kRedBright, kRedDeep);
    graphics::draw_text(cx - 108, 208, "KUROGANEOS",
                        kTheme.text, kTheme.desktop, 3U, true);
    graphics::draw_text(cx - 114, 250, "RED FLUX / SESSION",
                        kTheme.text_muted, kTheme.desktop, 1U, true);
    if (status != nullptr) {
        graphics::draw_text(cx - 96, height - 48, status,
                            kTheme.text_muted, kTheme.desktop, 1U, true);
    }
    graphics::fill_rect(0, height - 3, width, 3, kRedDeep);
}

void desktop(const char* title) {
    if (!graphics::available()) return;

    const int32_t width = static_cast<int32_t>(graphics::width());
    const int32_t height = static_cast<int32_t>(graphics::height());
    if (gBackgroundId == KU_FLUX_BACKGROUND_MINIMAL) {
        graphics::clear(kTheme.desktop);
    } else {
        backdrop_gradient();
    }

    if (gBackgroundId == KU_FLUX_BACKGROUND_GRID) {
        // Bounded and resolution-independent; no image decoding in Ring 0.
        // Never draw through the actual UI chrome: later layers cover it.
        for (int32_t x = 32; x < width; x += 64) {
            graphics::fill_rect(x, 58, 1, height - 58, kTheme.panel);
        }
        for (int32_t y = 58; y < height; y += 64) {
            graphics::fill_rect(0, y, width, 1, kTheme.panel);
        }
        graphics::fill_rect(width / 4, height / 3, 36, 2, kRedMuted);
        graphics::fill_rect(width * 3 / 4, height * 2 / 3, 36, 2, kRedMuted);
    }

    if (modern_wide_desktop()) {
        if (gBackgroundId == KU_FLUX_BACKGROUND_FORGED) {
            // Brand reference: low-noise steel with subtle angular red slashes.
            const graphics::Color ember = kRedDeep;
            line(width / 4, height - 58, width / 4 + 72, height - 180, ember);
            line(width * 3 / 4, 100, width * 3 / 4 + 74, 0, ember);
            line(width - 90, height - 205, width - 28, height - 299, ember);
        }

        graphics::fill_rect(0, 0, width, 58, kHeaderBand);
        graphics::fill_rect(0, 57, width, 1, kTheme.border);
        graphics::fill_rect(width / 4, 58, width / 2, 1, kRedDeep);
        brand_mark(37, 29, 2, kTheme.accent, kRedMuted);
        constexpr int32_t brand_x = 77;
        const int32_t brand_width = desktop_session_x(width) - brand_x - 16;
        const int32_t version_width = static_cast<int32_t>(
            graphics::measure_text_width(KUROGANE_VERSION_STRING));
        const int32_t title_budget = brand_width - version_width - kHeaderGap;
        const uint32_t title_width = graphics::draw_text_ellipsized(
            brand_x, 8, "KUROGANEOS", title_budget > 0 ? static_cast<uint32_t>(title_budget) : 0U,
            kTheme.text, kHeaderBand, 2U, true, graphics::TextWeight::Normal);
        const int32_t version_offset = static_cast<int32_t>(title_width) + kHeaderGap;
        graphics::draw_text_ellipsized(brand_x + version_offset, 18, KUROGANE_VERSION_STRING,
            static_cast<uint32_t>(brand_width - version_offset), kTheme.text_muted,
            kHeaderBand, 1U, true, graphics::TextWeight::Normal);
        graphics::draw_text_ellipsized(brand_x, 39, "BUILT IN STEEL. REFINED IN FIRE.",
            static_cast<uint32_t>(brand_width), kTheme.text_muted, kHeaderBand, 1U, true,
            graphics::TextWeight::Normal);
        constexpr char mode[] = "FLUX 8 / MODERN";
        graphics::draw_text(width - 18 - static_cast<int32_t>(graphics::measure_text_width(mode)),
                            23, mode, kTheme.text_muted, kHeaderBand, 1U, true);
        return;
    }

    // Quiet geometric wallpaper: a large low-contrast Kurogane mark creates
    // depth without imitating a conventional OS wallpaper/taskbar layout.
    if (gBackgroundId == KU_FLUX_BACKGROUND_FORGED &&
        width > 760 && height > 520) {
        brand_mark(width / 2, height / 2 - 28, 9,
                   kRedDeep, kTheme.panel);
    }

    // Top identity rail.
    const int32_t brand_width = width > 480 ? 360 : width - 36;
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        // Lightweight top rail; Classic retains the angled, red-band layout.
        modern_surface({18, 10, brand_width, 33}, kTheme.panel,
                       kTheme.border, 8U);
        brand_mark(38, 26, 1, kTheme.accent, kRedMuted);
        graphics::draw_text(62, 22,
            title ? title : "KUROGANE / RED FLUX",
            kTheme.text, kTheme.panel, 1U, true);
        if (width > 640) {
            const int32_t status_x = width - 238;
            modern_surface({status_x, 11, 218, 28},
                           kTheme.panel_alt, kTheme.border, 7U);
            graphics::draw_text(status_x + 13, 21,
                "FLUX MODERN / SESSION", kTheme.text_muted,
                kTheme.panel_alt, 1U, true);
        }
    } else {
        graphics::fill_rect(18, 10, brand_width, 31, kHeaderBand);
        graphics::fill_rect(18, 10, 4, 31, kTheme.accent);
        graphics::fill_rect(22, 39,
            brand_width > 156 ? 156 : brand_width - 4, 2, kRedBright);
        brand_mark(40, 25, 1, kRedBright, kRedMuted);
        graphics::draw_text(61, 17,
            title ? title : "KUROGANE / RED FLUX",
            kTheme.text, kHeaderBand, 2U, true);
        if (width > 640) {
            const int32_t status_x = width - 238;
            graphics::fill_rect(status_x + 3, 14, 218, 23, kSurfaceShadow);
            graphics::fill_rect(status_x, 11, 218, 24, kTheme.panel_alt);
            graphics::fill_rect(status_x, 11, 4, 24, kTheme.accent);
            graphics::draw_text(status_x + 14, 19,
                "SESSION / FLUX 8 PREVIEW",
                kTheme.text_muted, kTheme.panel_alt, 1U, true);
        }
    }

    // Signature rail retained from early Flux, now reduced to a background
    // status element rather than a competing navigation surface.
    if (gStyleId == KU_FLUX_STYLE_CLASSIC) {
        graphics::fill_rect(17, 58, 2, height > 142 ? height - 142 : 1,
                            kRedDeep);
        graphics::fill_rect(20, 58, 1, height > 142 ? height - 142 : 1,
                            kTheme.border);
        signal_node(14, 59, kRedBright);
    }

    if (gStyleId == KU_FLUX_STYLE_CLASSIC && width > 620)
        red_chevron(width / 2, 24);
}

void desktop_session_status(bool ready) {
    if (!graphics::available() || !modern_wide_desktop()) return;
    const int32_t x = desktop_session_x(static_cast<int32_t>(graphics::width()));
    const int32_t value_x = x + static_cast<int32_t>(graphics::measure_text_width(kSessionLabel)) + kHeaderGap;
    const int32_t dot_x = value_x + static_cast<int32_t>(graphics::measure_text_width("OFFLINE")) + kHeaderGap;
    graphics::draw_text(x, 25, kSessionLabel, kTheme.text_muted,
                        kHeaderBand, 1U, true);
    graphics::draw_text(value_x, 25, ready ? "ONLINE" : "OFFLINE",
                        ready ? graphics::rgb(102, 199, 89) : kRedMuted,
                        kHeaderBand, 1U, true);
    graphics::fill_rect(dot_x, 27, kSessionDotWidth, kSessionDotWidth,
                        ready ? graphics::rgb(102, 199, 89) : kRedDeep);
}

void panel(const Rect& bounds, bool raised) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        modern_surface(bounds, raised ? kGraphiteRaised : kTheme.panel_alt,
                       kTheme.border);
        return;
    }
    graphics::fill_rect(bounds.x + 5, bounds.y + 6,
                        bounds.width, bounds.height, kSurfaceShadow);
    const auto background = raised ? kGraphiteRaised : kTheme.panel_alt;
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height, kTheme.border);
    if (gStyleId == KU_FLUX_STYLE_CLASSIC) corner_marks(bounds, raised ? kTheme.accent : kRedDeep);
}

void flux_window(const Rect& bounds, const char* title, bool focused,
                 const WindowChromeMetrics& chrome) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    const int32_t header_height = chrome.header_height(bounds.height);
    const int32_t controls = chrome.control_right() + chrome.control_width() +
        2 * chrome.control_spacing();
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        const bool red_theme = gThemeId == KU_FLUX_THEME_RED;
        const graphics::Color surface = red_theme
            ? (focused ? graphics::rgb(12, 13, 16) : graphics::rgb(9, 10, 13))
            : (focused ? kTheme.panel : kTheme.panel_alt);
        const graphics::Color header = red_theme ? kHeaderBand : kTheme.panel;
        modern_surface(bounds, surface,
                       focused ? graphics::rgb(91, 95, 102) : kTheme.border);
        graphics::fill_rect(bounds.x + 1, bounds.y + 1,
                            bounds.width - 2, header_height - 2, header);
        graphics::fill_rect(bounds.x + 1, bounds.y + header_height - 1,
                            bounds.width - 2, 1, kTheme.border);
        graphics::fill_rect(bounds.x, bounds.y, chrome.pixels(3),
                            header_height - chrome.pixels(7),
                            focused ? kRedHot : kRedDeep);
        const int32_t title_inset = chrome.pixels(14);
        const int32_t title_width = bounds.width - controls - title_inset - chrome.pixels(19);
        if (title_width > 0) {
            (void)graphics::draw_text_ellipsized(
                bounds.x + title_inset, bounds.y + header_height / 2 - chrome.pixels(4),
                title ? title : "SURFACE",
                static_cast<uint32_t>(title_width),
                focused ? kTheme.text : kTheme.text_muted,
                header, 1U, true, graphics::TextWeight::Bold);
        }
        graphics::fill_rect(bounds.x + bounds.width - 12,
                            bounds.y + bounds.height - 2, 11, 2, kRedHot);
        graphics::fill_rect(bounds.x + bounds.width - 2,
                            bounds.y + bounds.height - 12, 2, 11, kRedHot);
        return;
    }

    graphics::fill_rect(bounds.x + 7, bounds.y + 8,
                        bounds.width, bounds.height, kSurfaceShadow);
    const graphics::Color background = focused ? kGraphiteFocused : kGraphite;
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        focused ? kRedMuted : kTheme.border);

    const graphics::Color signal = focused ? kRedBright : kSteel;
    graphics::fill_rect(bounds.x, bounds.y, 4, bounds.height, signal);
    graphics::fill_rect(bounds.x + 4, bounds.y,
                        bounds.width > 142 ? 134 : bounds.width - 8, 2, signal);
    graphics::fill_rect(bounds.x + 12, bounds.y + header_height - 2,
                        bounds.width > 162 ? 146 : bounds.width - 24, 1,
                        focused ? kTheme.accent : kTheme.border);
    signal_node(bounds.x + 13, bounds.y + chrome.pixels(13), signal);
    const int32_t title_inset = chrome.pixels(32);
    const int32_t title_width = bounds.width - controls - title_inset - chrome.pixels(38);
    if (title_width > 0) {
        (void)graphics::draw_text_ellipsized(
            bounds.x + title_inset, bounds.y + header_height / 2 - chrome.pixels(7),
            title ? title : "SURFACE",
            static_cast<uint32_t>(title_width),
            focused ? kTheme.text : kTheme.text_muted,
            background, 2U, true, graphics::TextWeight::Bold);
    }

    const graphics::Color grip = focused ? kTheme.accent : kTheme.border;
    line(bounds.x + bounds.width - 16, bounds.y + bounds.height - 3,
         bounds.x + bounds.width - 3, bounds.y + bounds.height - 16, grip);
    line(bounds.x + bounds.width - 10, bounds.y + bounds.height - 3,
         bounds.x + bounds.width - 3, bounds.y + bounds.height - 10, grip);
}

void window(const Rect& bounds, const char* title) {
    flux_window(bounds, title, false, {100U});
}

void flux_control(const Rect& bounds, FluxControl control, bool active) {
    if (bounds.width <= 8 || bounds.height <= 8) return;
    const graphics::Color background = active
        ? (gStyleId == KU_FLUX_STYLE_MODERN ? kHeaderBand : graphics::rgb(45, 27, 31))
        : kGraphite;
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        gStyleId == KU_FLUX_STYLE_MODERN ? kHeaderBand : background);
    if (gStyleId == KU_FLUX_STYLE_CLASSIC)
        graphics::fill_rect(bounds.x, bounds.y + bounds.height - 1,
                            bounds.width, 1,
                            active ? kTheme.accent : kTheme.border);

    switch (control) {
        case FluxControl::Minimize:
            control_minimize(bounds, active ? kTheme.text : kTheme.text_muted);
            break;
        case FluxControl::Expand:
            control_expand(bounds, active ? kRedBright : kSteel);
            break;
        case FluxControl::Dismiss:
            control_dismiss(bounds, active ? kTheme.danger : kRedMuted);
            break;
    }
}

void signal_spine(const Rect& bounds, size_t window_count, size_t focused_position) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    const int32_t center_x = bounds.x + bounds.width / 2;
    graphics::fill_rect(center_x, bounds.y, 1, bounds.height, kTheme.border);
    graphics::fill_rect(center_x + 3, bounds.y, 1, bounds.height, kRedDeep);

    const size_t visible = window_count < 10U ? window_count : 10U;
    if (visible == 0U) {
        signal_node(center_x - 3, bounds.y + 10, kInactiveSignal);
        return;
    }

    const int32_t available = bounds.height > 24 ? bounds.height - 24 : bounds.height;
    const int32_t step = visible > 1U
        ? available / static_cast<int32_t>(visible - 1U) : 0;
    for (size_t index = 0U; index < visible; ++index) {
        const int32_t y = bounds.y + 8 + static_cast<int32_t>(index) * step;
        const graphics::Color signal = index == focused_position
            ? kRedBright
            : (index % 2U == 0U ? kRedDeep : kInactiveSignal);
        signal_node(center_x - 3, y, signal);
    }
}

void dock_bar(const Rect& bounds, size_t running_count) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    if (modern_wide_desktop()) {
        graphics::fill_rect(bounds.x, bounds.y, bounds.width,
                            bounds.height, graphics::rgb(9, 10, 13));
        graphics::fill_rect(bounds.x, bounds.y, bounds.width, 1, kTheme.border);
        graphics::fill_rect(bounds.x + 8, bounds.y + 6, 52,
                            bounds.height - 12, kTheme.panel);
        graphics::draw_rect(bounds.x + 8, bounds.y + 6, 52,
                            bounds.height - 12, kTheme.border);
        brand_mark(bounds.x + 34, bounds.y + bounds.height / 2, 1,
                   kRedHot, kRedMuted);
        return;
    }
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        modern_surface(bounds, kDockSurface, kTheme.border, 12U);
        if (running_count != 0U)
            graphics::fill_rect(bounds.x + 20,
                bounds.y + bounds.height - 4, 28, 2, kTheme.accent);
        return;
    }
    graphics::fill_rect(bounds.x + 6, bounds.y + 7,
                        bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        kDockSurface);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        kTheme.border);
    graphics::fill_rect(bounds.x + 12, bounds.y, 58, 2, kRedBright);
    graphics::fill_rect(bounds.x + bounds.width - 70, bounds.y,
                        58, 2, running_count == 0U ? kRedDeep : kRedMuted);
    red_chevron(bounds.x + bounds.width / 2, bounds.y + 5);
}

static void draw_dock_item(const Rect& bounds, DockIcon icon, bool running, bool focused,
                           uint32_t icon_scale_percent) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        const graphics::Color surface = focused ? kTheme.panel
            : (running ? kDockRaised : kDockSurface);
        modern_surface(bounds, surface,
            focused ? kRedMuted : kTheme.border, 9U);
        dock_icon(bounds, icon, focused ? kTheme.text : kTheme.text_muted,
                  focused || running ? kTheme.accent : kRedMuted, icon_scale_percent);
        if (running) graphics::fill_rect(bounds.x + bounds.width / 2 - 3,
            bounds.y + bounds.height - 4, 6, 2, kTheme.accent);
        return;
    }
    const graphics::Color background = focused
        ? (gStyleId == KU_FLUX_STYLE_MODERN ? kTheme.panel : graphics::rgb(54, 21, 27))
        : (running ? kDockRaised : kDockSurface);
    const graphics::Color border = focused
        ? kRedBright
        : (running ? kSteel : graphics::rgb(38, 40, 45));
    graphics::fill_rect(bounds.x + 2, bounds.y + 3,
                        bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height, border);
    if (focused) graphics::fill_rect(bounds.x + 8, bounds.y, bounds.width - 16, 2, kRedBright);
    dock_icon(bounds, icon,
              focused ? kTheme.text : kTheme.text_muted,
              focused || running ? kRedHot : kRedMuted, icon_scale_percent);
    if (running) {
        graphics::fill_rect(bounds.x + bounds.width / 2 - 3,
                            bounds.y + bounds.height - 5, 7, 2,
                            focused ? kRedBright : kRedMuted);
    }
}

void dock_item(const Rect& bounds, DockIcon icon, bool running, bool focused) {
    draw_dock_item(bounds, icon, running, focused, 100U);
}

void desktop_shortcut(const Rect& bounds, DockIcon icon, const char* label,
                      bool running, bool focused) {
    if (bounds.width < 5 || bounds.height < 5) return;
    const WindowChromeMetrics metrics{desktop_text_scale_percent()};
    const int32_t line_height = metrics.pixels(11);
    const int32_t gap = bounds.height / 8 < metrics.pixels(11)
        ? bounds.height / 8 : metrics.pixels(11);
    const int32_t available = bounds.height - line_height - gap;
    int32_t size = available < metrics.pixels(42) ? available : metrics.pixels(42);
    if (size > bounds.width) size = bounds.width;
    int32_t icon_x = bounds.x + (bounds.width - size) / 2;
    int32_t icon_y = bounds.y;
    int32_t label_x = bounds.x + 2;
    int32_t label_y = bounds.y + size + gap;
    if (size < 24) {
        // A short tile keeps its pictogram beside the label.
        size = bounds.width / 3 < bounds.height - 4 ? bounds.width / 3 : bounds.height - 4;
        icon_x = bounds.x + 2;
        icon_y = bounds.y + (bounds.height - size) / 2;
        label_x = icon_x + size + 3;
        label_y = bounds.y + (bounds.height - line_height) / 2;
    }

    graphics::set_clip(bounds.x, bounds.y, bounds.width, bounds.height);
    draw_dock_item({icon_x, icon_y, size, size}, icon, running, focused, metrics.scale);
    const int32_t label_width = bounds.x + bounds.width - 2 - label_x;
    if (label_width > 0) {
        const int32_t text_width = static_cast<int32_t>(graphics::measure_text_width(label));
        if (text_width < label_width) label_x += (label_width - text_width) / 2;
        graphics::draw_text_ellipsized(label_x, label_y, label, static_cast<uint32_t>(label_width),
                                       kTheme.text, kTheme.desktop, 1U, true, graphics::TextWeight::Normal);
    }
    graphics::reset_clip();
}

void dock_task(const Rect& bounds, const char* title, bool focused, bool minimized) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    if (modern_wide_desktop()) {
        const graphics::Color background = graphics::rgb(13, 14, 17);
        graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
        graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                            focused ? kRedMuted : kTheme.border);
        if (focused)
            graphics::fill_rect(bounds.x, bounds.y + 2, 2,
                                bounds.height - 4, kRedHot);
        const uint32_t line_height =
            (8U * graphics::text_scale_percent() + 99U) / 100U;
        (void)graphics::draw_text_ellipsized(
            bounds.x + 13,
            bounds.y + (bounds.height - static_cast<int32_t>(line_height)) / 2,
            title ? title : "APP",
            bounds.width > 17 ? static_cast<uint32_t>(bounds.width - 17) : 0U,
            minimized ? kTheme.text_muted : (focused ? kTheme.text : kSteel),
            background, 1U, true, graphics::TextWeight::Normal);
        return;
    }
    const graphics::Color background = focused
        ? graphics::rgb(49, 20, 25)
        : (minimized ? graphics::rgb(10, 11, 13) : kGraphite);
    const graphics::Color signal = focused
        ? kRedBright
        : (minimized ? kInactiveSignal : kSteel);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        focused ? kRedMuted : kTheme.border);
    graphics::fill_rect(bounds.x, bounds.y, 3, bounds.height, signal);

    const uint32_t line_height =
        (8U * graphics::text_scale_percent() + 99U) / 100U;
    (void)graphics::draw_text_ellipsized(
        bounds.x + 8,
        bounds.y + (bounds.height - static_cast<int32_t>(line_height)) / 2,
        title ? title : "APP",
        bounds.width > 12 ? static_cast<uint32_t>(bounds.width - 12) : 0U,
        minimized ? kTheme.text_muted : kTheme.text,
        background, 1U, true, graphics::TextWeight::Normal);
}

void side_dock(const Rect& bounds) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        graphics::rgb(10, 11, 14));
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        kTheme.border);
    const int32_t signature_y = bounds.y + bounds.height - kSideDockFooterHeight;
    graphics::fill_rect(bounds.x + 5, signature_y,
                        bounds.width - 10, 1, kTheme.border);
    brand_mark(bounds.x + bounds.width / 2, signature_y + 31,
               2, kRedMuted, kTheme.border);
}

void side_dock_item(const Rect& bounds, DockIcon icon, const char* label,
                    bool running, bool focused) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    const graphics::Color background = focused
        ? graphics::rgb(28, 17, 21) : graphics::rgb(10, 11, 14);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        background);
    if (focused) {
        graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                            kRedDeep);
        graphics::fill_rect(bounds.x, bounds.y, 2, bounds.height, kRedHot);
    } else if (running) {
        graphics::fill_rect(bounds.x, bounds.y + 9, 2,
                            bounds.height - 18, kRedMuted);
    }
    const uint32_t scale = desktop_text_scale_percent();
    const int32_t label_bottom = bounds.height - scaled_ui_metric(8, scale) - 5;
    const int32_t ideal_label_y = scaled_ui_metric(48, scale);
    const int32_t label_y = ideal_label_y < label_bottom ? ideal_label_y : label_bottom;
    const int32_t ideal_size = scaled_ui_metric(26, scale);
    const int32_t max_size = label_y - 8;
    const int32_t icon_size = ideal_size < max_size ? ideal_size : max_size;
    const int32_t available_top = label_y - icon_size - 4;
    const int32_t ideal_top = scaled_ui_metric(14, scale);
    const int32_t icon_top = ideal_top < available_top ? ideal_top : available_top;
    dock_icon({bounds.x + (bounds.width - icon_size) / 2, bounds.y + icon_top,
               icon_size, icon_size},
              icon, focused ? kTheme.text : kTheme.text_muted,
              focused ? kRedHot : kRedMuted, scale);
    (void)graphics::draw_text_ellipsized(
        bounds.x + 4, bounds.y + label_y, label ? label : "APP",
        bounds.width > 8 ? static_cast<uint32_t>(bounds.width - 8) : 0U,
        focused ? kTheme.text : kTheme.text_muted,
        background, 1U, true, graphics::TextWeight::Normal);
}

void pulse_ribbon(const Rect& bounds, size_t window_count) {
    dock_bar(bounds, window_count);
}

void pulse_item(const Rect& bounds, const char* title, bool focused, bool minimized) {
    dock_task(bounds, title, focused, minimized);
}

void label(const Rect& bounds, const char* text,
           graphics::Color color, uint32_t scale) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    (void)graphics::draw_text_wrapped(
        bounds.x, bounds.y, text,
        static_cast<uint32_t>(bounds.width),
        static_cast<uint32_t>(bounds.height),
        color == 0 ? kTheme.text : color, kTheme.panel,
        scale, true, graphics::TextWeight::Normal);
}

void button(
    const Rect& bounds, const char* text, bool selected, bool hovered, bool pressed,
    bool destructive) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    const bool compact_glyph = text_equals(text, "[]") ||
        text_equals(text, "-") || text_equals(text, "X");
    const char* shown = text;
    if (text_equals(text, "[]")) shown = "<>";
    else if (text_equals(text, "-")) shown = "_";
    else if (text_equals(text, "X")) shown = "x";
    uint32_t text_scale = compact_glyph ? 1U : 2U;
    const uint32_t scale_percent = graphics::text_scale_percent();
    if (static_cast<uint64_t>(8U) * text_scale * scale_percent >
        static_cast<uint64_t>(bounds.height > 4 ? bounds.height - 4 : 0) * 100U) {
        text_scale = 1U;
    }
    const uint32_t line_height =
        (8U * text_scale * scale_percent + 99U) / 100U;
    const int32_t text_y = bounds.y +
        (bounds.height - static_cast<int32_t>(line_height)) / 2;
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        const graphics::Color surface = pressed ? kTheme.panel
            : (selected || hovered ? kGraphiteRaised : kTheme.panel_alt);
        const graphics::Color outline = destructive ? kTheme.danger
            : (pressed || selected ? kTheme.accent
                : (hovered ? kRedMuted : kTheme.border));
        modern_surface(bounds, surface, outline, 7U);
        (void)graphics::draw_text_ellipsized(
            bounds.x + 10, text_y, shown ? shown : "",
            bounds.width > 18 ? static_cast<uint32_t>(bounds.width - 18) : 0U,
            kTheme.text, surface, text_scale, true,
            graphics::TextWeight::Normal);
        return;
    }

    const auto background = gStyleId == KU_FLUX_STYLE_MODERN
        ? (pressed ? kTheme.panel : (selected || hovered ? kGraphite : kTheme.panel_alt))
        : (pressed ? KU_FLUX_COLOR_SURFACE_PRESSED
                   : (selected ? graphics::rgb(55, 20, 26)
                               : (hovered ? KU_FLUX_COLOR_SURFACE_HOVER : kTheme.panel_alt)));
    const auto signal = destructive
        ? (pressed ? KU_FLUX_COLOR_DANGER : KU_FLUX_COLOR_ACCENT)
        : (pressed ? kTheme.danger
                   : (selected ? kRedBright
                               : (hovered ? kRedMuted : kTheme.border)));
    graphics::fill_rect(bounds.x + 2, bounds.y + 2,
                        bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::fill_rect(bounds.x, bounds.y, 3, bounds.height, signal);
    graphics::fill_rect(bounds.x + 3, bounds.y, bounds.width - 3, 1, signal);
    if ((pressed || destructive) && bounds.width > 20) {
        graphics::fill_rect(bounds.x + 8, bounds.y + bounds.height - 3,
                            bounds.width - 16, 2, signal);
    }

    (void)graphics::draw_text_ellipsized(
        bounds.x + 8, text_y, shown ? shown : "",
        bounds.width > 16 ? static_cast<uint32_t>(bounds.width - 16) : 0U,
        kTheme.text, background, text_scale, true,
        graphics::TextWeight::Normal);
}

void input_field(
    const Rect& bounds, const char* text, bool focused, bool hovered, bool pressed) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        const graphics::Color surface = kTheme.panel_alt;
        modern_surface(bounds, surface,
            focused || pressed ? kTheme.accent
                : (hovered ? kRedMuted : kTheme.border), 7U);
        const uint32_t line_height =
            (8U * graphics::text_scale_percent() + 99U) / 100U;
        (void)graphics::draw_text_ellipsized(
            bounds.x + 12,
            bounds.y + (bounds.height - static_cast<int32_t>(line_height)) / 2,
            text ? text : "",
            bounds.width > 24 ? static_cast<uint32_t>(bounds.width - 24) : 0U,
            kTheme.text, surface, 1U, true, graphics::TextWeight::Normal);
        return;
    }
    const graphics::Color background = pressed
        ? graphics::rgb(31, 16, 21)
        : (focused ? graphics::rgb(24, 18, 22)
                   : (hovered ? graphics::rgb(24, 24, 28) : kTheme.panel_alt));
    const graphics::Color border = focused || pressed
        ? kRedBright : (hovered ? kRedMuted : kTheme.border);
    graphics::fill_rect(bounds.x + 3, bounds.y + 3,
                        bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height, border);
    graphics::fill_rect(bounds.x, bounds.y, 4, bounds.height,
                        focused || pressed ? kRedBright
                                           : (hovered ? kRedMuted : kRedDeep));
    const uint32_t line_height =
        (8U * graphics::text_scale_percent() + 99U) / 100U;
    (void)graphics::draw_text_ellipsized(
        bounds.x + 12,
        bounds.y + (bounds.height - static_cast<int32_t>(line_height)) / 2,
        text ? text : "",
        bounds.width > 24 ? static_cast<uint32_t>(bounds.width - 24) : 0U,
        kTheme.text, background, 1U, true, graphics::TextWeight::Normal);
}

void metric_card(
    const Rect& bounds, const char* title, const char* detail,
    uint32_t value, uint32_t maximum) {
    if (bounds.width <= 0 || bounds.height <= 0 || maximum == 0U) return;
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        if (value > maximum) value = maximum;
        const uint32_t percent = static_cast<uint32_t>(
            (static_cast<uint64_t>(value) * 100U) / maximum);
        const graphics::Color highlight = value == 0U ? kSteel
            : (percent >= 80U ? kTheme.accent : kRedMuted);
        modern_surface(bounds, kGraphite, kTheme.border, 8U);
        const uint32_t text_width = bounds.width > 24
            ? static_cast<uint32_t>(bounds.width - 24) : 0U;
        (void)graphics::draw_text_ellipsized(
            bounds.x + 12, bounds.y + 9, title ? title : "METRIC",
            text_width, kTheme.text, kGraphite, 1U, true,
            graphics::TextWeight::Normal);
        (void)graphics::draw_text_ellipsized(
            bounds.x + 12, bounds.y + 25, detail ? detail : "",
            text_width, kTheme.text_muted, kGraphite, 1U, true,
            graphics::TextWeight::Normal);
        if (bounds.width > 28 && bounds.height > 18) {
            const int32_t track_width = bounds.width - 24;
            const int32_t filled = static_cast<int32_t>(
                (static_cast<uint64_t>(value) * static_cast<uint64_t>(track_width)) /
                maximum);
            graphics::fill_rounded_rect(bounds.x + 12,
                bounds.y + bounds.height - 10, track_width, 3, 1U, kTheme.border);
            if (filled > 0) graphics::fill_rounded_rect(bounds.x + 12,
                bounds.y + bounds.height - 10, filled, 3, 1U, highlight);
        }
        return;
    }
    if (value > maximum) value = maximum;
    const graphics::Color background = kGraphite;
    const uint32_t percent = static_cast<uint32_t>(
        (static_cast<uint64_t>(value) * 100U) / maximum);
    const graphics::Color signal = value == 0U
        ? kSteel : (percent >= 80U ? kRedBright : kRedMuted);
    graphics::fill_rect(bounds.x + 3, bounds.y + 3,
                        bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height, kTheme.border);
    graphics::fill_rect(bounds.x, bounds.y, 3, bounds.height, signal);
    const uint32_t text_width = bounds.width > 20
        ? static_cast<uint32_t>(bounds.width - 20) : 0U;
    (void)graphics::draw_text_ellipsized(
        bounds.x + 10, bounds.y + 9, title ? title : "METRIC",
        text_width, kTheme.text, background, 1U, true,
        graphics::TextWeight::Normal);
    (void)graphics::draw_text_ellipsized(
        bounds.x + 10, bounds.y + 25, detail ? detail : "",
        text_width, kTheme.text_muted, background, 1U, true,
        graphics::TextWeight::Normal);
    if (bounds.width > 24 && bounds.height > 16) {
        const int32_t bar_x = bounds.x + 10;
        const int32_t bar_y = bounds.y + bounds.height - 10;
        const int32_t bar_width = bounds.width - 20;
        const int32_t active_width = static_cast<int32_t>(
            (static_cast<uint64_t>(value) * static_cast<uint64_t>(bar_width)) / maximum);
        graphics::fill_rect(bar_x, bar_y, bar_width, 3, graphics::rgb(35, 38, 44));
        if (active_width > 0) {
            graphics::fill_rect(bar_x, bar_y, active_width, 3, signal);
        }
    }
}

void notice_card(
    const Rect& bounds, const char* title, const char* detail,
    uint32_t priority) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    const graphics::Color background = graphics::rgb(14, 15, 18);
    graphics::Color signal = kSteel;
    if (priority >= 4U) signal = kRedBright;
    else if (priority == 3U) signal = kRedMuted;
    else if (priority == 2U) signal = graphics::rgb(176, 181, 191);
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        modern_surface(bounds, kTheme.panel_alt, kTheme.border, 10U);
        graphics::fill_rounded_rect(
            bounds.x + 13, bounds.y + 13, 8, 8, 4U, signal);
        char fitted_title[96]{};
        char fitted_detail[96]{};
        const size_t cols = bounds.width > 42
            ? static_cast<size_t>((bounds.width - 42) / 6) : 0U;
        text_fit::fit_utf8(title ? title : "NOTIFICATION",
                            fitted_title, sizeof(fitted_title), cols);
        text_fit::fit_utf8(detail ? detail : "",
                            fitted_detail, sizeof(fitted_detail), cols);
        graphics::draw_text(bounds.x + 29, bounds.y + 10,
            fitted_title, kTheme.text, kTheme.panel_alt, 1U, true);
        graphics::draw_text(bounds.x + 29, bounds.y + 30,
            fitted_detail, kTheme.text_muted, kTheme.panel_alt, 1U, true);
        return;
    }
    graphics::fill_rect(bounds.x + 4, bounds.y + 4, bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height, kTheme.border);
    graphics::fill_rect(bounds.x, bounds.y, 4, bounds.height, signal);
    graphics::fill_rect(bounds.x + 13, bounds.y + 13, 8, 8, signal);
    graphics::draw_text(bounds.x + 29, bounds.y + 10,
                        title ? title : "NOTIFICATION", kTheme.text, background, 1U, true);
    graphics::draw_text(bounds.x + 29, bounds.y + 30,
                        detail ? detail : "", kTheme.text_muted, background, 1U, true);
    graphics::fill_rect(bounds.x + 13, bounds.y + bounds.height - 12,
                        bounds.width > 32 ? bounds.width - 26 : 4, 2,
                        priority >= 3U ? signal : graphics::rgb(44, 47, 53));
}

void toggle_switch(
    const Rect& bounds, const char* title, const char* detail,
    bool checked, bool hovered, bool pressed) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        const graphics::Color surface = pressed ? kTheme.panel : kGraphite;
        modern_surface(bounds, surface,
            hovered || checked ? kRedMuted : kTheme.border, 9U);
        graphics::draw_text(bounds.x + 12, bounds.y + 9,
            title ? title : "SETTING", kTheme.text, surface, 1U, true);
        graphics::draw_text(bounds.x + 12, bounds.y + 27,
            detail ? detail : "", kTheme.text_muted, surface, 1U, true);
        if (bounds.width >= 82 && bounds.height >= 30) {
            const int32_t track_x = bounds.x + bounds.width - 54;
            const int32_t track_y = bounds.y + (bounds.height - 20) / 2;
            graphics::fill_rounded_rect(track_x, track_y, 42, 20, 10U,
                checked ? kRedMuted : kTheme.border);
            graphics::fill_rounded_rect(
                checked ? track_x + 25 : track_x + 3,
                track_y + 3, 14, 14, 7U, kTheme.text);
        }
        return;
    }
    graphics::Color background = checked ? graphics::rgb(34, 18, 23) : kGraphite;
    graphics::Color border = checked ? kRedMuted : kTheme.border;
    if (hovered) border = kSteel;
    if (pressed) background = checked ? graphics::rgb(48, 20, 27) : graphics::rgb(27, 29, 34);
    graphics::fill_rect(bounds.x + 3, bounds.y + 3, bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height, border);
    graphics::draw_text(bounds.x + 12, bounds.y + 9,
                        title ? title : "SETTING", kTheme.text, background, 1U, true);
    graphics::draw_text(bounds.x + 12, bounds.y + 27,
                        detail ? detail : "", kTheme.text_muted, background, 1U, true);
    const int32_t track_width = 42;
    const int32_t track_height = 20;
    const int32_t track_x = bounds.x + bounds.width - track_width - 12;
    const int32_t track_y = bounds.y + (bounds.height - track_height) / 2;
    graphics::fill_rect(track_x, track_y, track_width, track_height,
                        checked ? kRedMuted : graphics::rgb(43, 46, 52));
    graphics::draw_rect(track_x, track_y, track_width, track_height,
                        checked ? kRedBright : kSteel);
    const int32_t knob_x = checked ? track_x + track_width - 17 : track_x + 3;
    graphics::fill_rect(knob_x, track_y + 3, 14, 14,
                        checked ? kTheme.text : graphics::rgb(151, 156, 166));
}

void app_tile(
    const Rect& bounds, const char* title, const char* subtitle, AppIcon icon,
    bool selected, bool pinned, bool running, bool hovered, bool pressed) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    const uint32_t scale_percent = graphics::text_scale_percent();
    int32_t scale_probe = 0;
    if (!graphics::scale_layout_coordinate(0, scale_percent, &scale_probe)) return;
    const auto metric = [scale_percent](int32_t value) {
        return scaled_ui_metric(value, scale_percent);
    };
    const int32_t text_offset_x = metric(50);
    const int32_t text_inset_x = metric(62);
    const int32_t text_column_width = metric(6);
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        const graphics::Color background = pressed || selected ? kTheme.panel
            : (hovered ? kGraphiteRaised : kGraphite);
        modern_surface(bounds, background,
            selected || pressed ? kTheme.accent
                : (hovered ? kRedMuted : kTheme.border), 9U, scale_percent);
        app_icon_glyph(bounds, icon, kTheme.text,
            selected || hovered || pressed ? kTheme.accent : kRedMuted,
            scale_percent);
        char fitted_title[64]{};
        char fitted_subtitle[64]{};
        const size_t available = bounds.width > text_inset_x
            ? static_cast<size_t>((bounds.width - text_inset_x) / text_column_width)
            : 0U;
        text_fit::fit_utf8(title ? title : "APP",
                            fitted_title, sizeof(fitted_title), available);
        text_fit::fit_utf8(subtitle ? subtitle : "",
                            fitted_subtitle, sizeof(fitted_subtitle), available);
        graphics::draw_text(bounds.x + text_offset_x, bounds.y + metric(13),
            fitted_title, kTheme.text, background, 1U, true);
        graphics::draw_text(bounds.x + text_offset_x, bounds.y + metric(31),
            fitted_subtitle, kTheme.text_muted, background, 1U, true);
        if (pinned) graphics::fill_rect(bounds.x + bounds.width - metric(12),
            bounds.y + metric(10), metric(4), metric(4), kTheme.accent);
        if (running) graphics::fill_rect(bounds.x + metric(12),
            bounds.y + bounds.height - metric(6), metric(22), metric(2), kTheme.accent);
        return;
    }
    const graphics::Color background = gStyleId == KU_FLUX_STYLE_MODERN
        ? (pressed || selected ? kTheme.panel : (hovered ? kGraphiteRaised : kGraphite))
        : (pressed ? graphics::rgb(63, 17, 27)
                   : (selected ? graphics::rgb(49, 20, 27)
                               : (hovered ? graphics::rgb(36, 27, 32)
                                          : (running ? graphics::rgb(24, 22, 26) : kGraphite))));
    const graphics::Color border = pressed || selected
        ? kRedBright : (hovered ? kRedMuted : (running ? kSteel : kTheme.border));
    graphics::fill_rect(bounds.x + metric(4), bounds.y + metric(5),
                        bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height, border);
    graphics::fill_rect(bounds.x, bounds.y, metric(4), bounds.height,
                        pressed || selected ? kRedBright
                                            : (hovered || running ? kRedMuted : kRedDeep));
    if (selected || hovered) {
        graphics::fill_rect(
            bounds.x + metric(12), bounds.y, metric(48), metric(2), kRedBright);
    }
    app_icon_glyph(
        bounds, icon, kTheme.text,
        pressed || selected || hovered ? kRedBright : kRedMuted,
        scale_percent);
    graphics::draw_text(bounds.x + text_offset_x, bounds.y + metric(13),
                        title ? title : "APP", kTheme.text, background, 1U, true);
    graphics::draw_text(bounds.x + text_offset_x, bounds.y + metric(31),
                        subtitle ? subtitle : "", kTheme.text_muted, background, 1U, true);
    if (pinned) {
        graphics::fill_rect(
            bounds.x + bounds.width - metric(13), bounds.y + metric(9),
            metric(5), metric(5), kRedBright);
        graphics::fill_rect(
            bounds.x + bounds.width - metric(11), bounds.y + metric(14),
            metric(1), metric(7), kRedMuted);
    }
    if (running) {
        graphics::fill_rect(
            bounds.x + metric(12), bounds.y + bounds.height - metric(7),
            metric(28), metric(2),
            selected || hovered ? kRedBright : kRedMuted);
    }
    if (pressed && bounds.width > metric(28)) {
        graphics::fill_rect(
            bounds.x + metric(52), bounds.y + bounds.height - metric(5),
            bounds.width - metric(64), metric(2), kRedBright);
    }
}

void list_row(
    const Rect& bounds, const char* text, bool selected, bool disabled,
    bool hovered, bool pressed) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        const graphics::Color surface = pressed || selected
            ? kTheme.panel : (hovered ? kGraphiteRaised : kTheme.panel_alt);
        modern_surface(bounds, surface,
            selected || pressed ? kTheme.accent : kTheme.border, 7U);
        const graphics::Color ink = disabled ? kTheme.text_muted : kTheme.text;
        char fitted[128]{};
        text_fit::fit_utf8(text ? text : "", fitted, sizeof(fitted),
            bounds.width > 24 ? static_cast<size_t>((bounds.width - 24) / 6)
                              : 0U);
        graphics::draw_text(bounds.x + 13,
            bounds.y + (bounds.height - 8) / 2,
            fitted, ink, surface, 1U, true);
        return;
    }
    const graphics::Color background = pressed
        ? graphics::rgb(55, 18, 27)
        : (selected ? graphics::rgb(43, 20, 25)
                    : (hovered ? graphics::rgb(31, 29, 33) : kGraphite));
    const graphics::Color signal = pressed || selected
        ? kRedBright : (disabled ? kInactiveSignal : (hovered ? kRedMuted : kSteel));
    const graphics::Color foreground = disabled ? kTheme.text_muted : kTheme.text;
    graphics::fill_rect(bounds.x + 3, bounds.y + 3,
                        bounds.width, bounds.height, kSurfaceShadow);
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height, background);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        pressed || selected ? kRedMuted
                                            : (hovered ? kSteel : kTheme.border));
    graphics::fill_rect(bounds.x, bounds.y, 4, bounds.height, signal);
    if ((selected || hovered) && bounds.width > 48) {
        graphics::fill_rect(bounds.x + 12, bounds.y, 34, 2, kRedBright);
    }
    graphics::draw_text(bounds.x + 14, bounds.y + (bounds.height - 8) / 2,
                        text ? text : "", foreground, background, 1U, true);
}

void progress(const Rect& bounds, uint32_t value, uint32_t maximum) {
    if (bounds.width <= 0 || bounds.height <= 0) return;
    if (gStyleId == KU_FLUX_STYLE_MODERN) {
        const uint32_t track_radius = bounds.height > 10 ? 5U : 2U;
        graphics::fill_rounded_rect(bounds.x, bounds.y,
            bounds.width, bounds.height, track_radius, kTheme.border);
        if (maximum == 0U) return;
        if (value > maximum) value = maximum;
        const int32_t filled = static_cast<int32_t>(
            (static_cast<uint64_t>(value) * static_cast<uint64_t>(bounds.width)) /
            maximum);
        if (filled > 0)
            graphics::fill_rounded_rect(bounds.x, bounds.y,
                filled, bounds.height, track_radius, kTheme.accent);
        return;
    }
    graphics::fill_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        kTheme.panel_alt);
    graphics::draw_rect(bounds.x, bounds.y, bounds.width, bounds.height,
                        kTheme.border);
    if (maximum == 0U || bounds.width < 8 || bounds.height <= 4) return;
    if (value > maximum) value = maximum;

    constexpr uint32_t segments = 12U;
    const int32_t inner_width = bounds.width - 6;
    const int32_t gap = 2;
    int32_t segment_width =
        (inner_width - gap * static_cast<int32_t>(segments - 1U)) /
        static_cast<int32_t>(segments);
    if (segment_width < 1) segment_width = 1;
    const uint32_t active = static_cast<uint32_t>(
        (static_cast<uint64_t>(value) * segments + maximum - 1U) / maximum);
    int32_t x = bounds.x + 3;
    for (uint32_t index = 0U; index < segments; ++index) {
        const graphics::Color signal = index < active
            ? (index + 2U >= segments ? kRedBright : kTheme.accent)
            : graphics::rgb(35, 38, 44);
        graphics::fill_rect(x, bounds.y + 3,
                            segment_width, bounds.height - 6, signal);
        x += segment_width + gap;
        if (x >= bounds.x + bounds.width - 2) break;
    }
}

void separator(int32_t x, int32_t y, int32_t width) {
    if (width <= 0) return;
    graphics::fill_rect(x, y, width, 1, kTheme.border);
    if (gStyleId == KU_FLUX_STYLE_CLASSIC && width > 24)
        graphics::fill_rect(x, y, 22, 2, kTheme.accent);
}

void taskbar(const char* status) {
    if (!graphics::available() || graphics::height() < 32 ||
        graphics::width() < 80) return;

    const int32_t screen_width = static_cast<int32_t>(graphics::width());
    const int32_t screen_height = static_cast<int32_t>(graphics::height());
    const int32_t x = 14;
    const int32_t y = screen_height - 27;
    const int32_t width = screen_width - 28;
    const char* text = status ? status : "RED FLUX READY";
    if (text_starts_with(text, "WINDOWS:")) {
        text = "LEGACY SURFACE / RED FLUX COMPATIBILITY";
    }

    graphics::fill_rect(x + 3, y + 3, width, 20, kSurfaceShadow);
    graphics::fill_rect(x, y, width, 20, kTheme.panel_alt);
    graphics::draw_rect(x, y, width, 20, kTheme.border);
    graphics::fill_rect(x, y, 5, 20, kTheme.accent);
    graphics::fill_rect(x + 5, y, 38, 2, kRedBright);
    signal_node(x + width - 14, y + 6, kRedMuted);
    graphics::draw_text(x + 13, y + 6, text,
                        kTheme.text_muted, kTheme.panel_alt, 1U, true);
}

} // namespace ui
