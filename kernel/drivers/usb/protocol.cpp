#include "protocol.hpp"

namespace drivers::usb {
namespace {

bool contains(const uint8_t* keys, uint8_t usage, size_t count = 6U) {
    for (size_t index = 0U; index < count; ++index) {
        if (keys[index] == usage) return true;
    }
    return false;
}

keyboard::KeyCode usage_key(uint8_t usage) {
    using keyboard::KeyCode;
    static constexpr KeyCode letters[] = {
        KeyCode::A, KeyCode::B, KeyCode::C, KeyCode::D, KeyCode::E,
        KeyCode::F, KeyCode::G, KeyCode::H, KeyCode::I, KeyCode::J,
        KeyCode::K, KeyCode::L, KeyCode::M, KeyCode::N, KeyCode::O,
        KeyCode::P, KeyCode::Q, KeyCode::R, KeyCode::S, KeyCode::T,
        KeyCode::U, KeyCode::V, KeyCode::W, KeyCode::X, KeyCode::Y,
        KeyCode::Z,
    };
    static constexpr KeyCode digits[] = {
        KeyCode::Digit1, KeyCode::Digit2, KeyCode::Digit3,
        KeyCode::Digit4, KeyCode::Digit5, KeyCode::Digit6,
        KeyCode::Digit7, KeyCode::Digit8, KeyCode::Digit9,
        KeyCode::Digit0,
    };
    if (usage >= 0x04U && usage <= 0x1DU) return letters[usage - 0x04U];
    if (usage >= 0x1EU && usage <= 0x27U) return digits[usage - 0x1EU];
    switch (usage) {
        case 0x28U: return KeyCode::Enter;
        case 0x29U: return KeyCode::Escape;
        case 0x2AU: return KeyCode::Backspace;
        case 0x2BU: return KeyCode::Tab;
        case 0x2CU: return KeyCode::Space;
        case 0x2DU: return KeyCode::Minus;
        case 0x2EU: return KeyCode::Equals;
        case 0x2FU: return KeyCode::LeftBracket;
        case 0x30U: return KeyCode::RightBracket;
        case 0x31U: return KeyCode::Backslash;
        case 0x33U: return KeyCode::Semicolon;
        case 0x34U: return KeyCode::Apostrophe;
        case 0x35U: return KeyCode::Grave;
        case 0x36U: return KeyCode::Comma;
        case 0x37U: return KeyCode::Period;
        case 0x38U: return KeyCode::Slash;
        case 0x39U: return KeyCode::CapsLock;
        case 0x3AU: return KeyCode::F1;
        case 0x3BU: return KeyCode::F2;
        case 0x3CU: return KeyCode::F3;
        case 0x3DU: return KeyCode::F4;
        case 0x3EU: return KeyCode::F5;
        case 0x3FU: return KeyCode::F6;
        case 0x40U: return KeyCode::F7;
        case 0x41U: return KeyCode::F8;
        case 0x42U: return KeyCode::F9;
        case 0x43U: return KeyCode::F10;
        case 0x44U: return KeyCode::F11;
        case 0x45U: return KeyCode::F12;
        case 0x47U: return KeyCode::ScrollLock;
        case 0x49U: return KeyCode::Insert;
        case 0x4AU: return KeyCode::Home;
        case 0x4BU: return KeyCode::PageUp;
        case 0x4CU: return KeyCode::Delete;
        case 0x4DU: return KeyCode::End;
        case 0x4EU: return KeyCode::PageDown;
        case 0x4FU: return KeyCode::ArrowRight;
        case 0x50U: return KeyCode::ArrowLeft;
        case 0x51U: return KeyCode::ArrowDown;
        case 0x52U: return KeyCode::ArrowUp;
        case 0x53U: return KeyCode::NumLock;
        case 0x54U: return KeyCode::KeypadDivide;
        case 0x55U: return KeyCode::KeypadMultiply;
        case 0x58U: return KeyCode::KeypadEnter;
        case 0xE0U: return KeyCode::LeftControl;
        case 0xE1U: return KeyCode::LeftShift;
        case 0xE2U: return KeyCode::LeftAlt;
        case 0xE3U: return KeyCode::LeftGui;
        case 0xE4U: return KeyCode::RightControl;
        case 0xE5U: return KeyCode::RightShift;
        case 0xE6U: return KeyCode::RightAlt;
        case 0xE7U: return KeyCode::RightGui;
        default: return KeyCode::Unknown;
    }
}

char usage_character(uint8_t usage, bool shift, bool caps_lock) {
    if (usage >= 0x04U && usage <= 0x1DU) {
        const char lower = static_cast<char>('a' + usage - 0x04U);
        return shift != caps_lock
            ? static_cast<char>(lower - 'a' + 'A')
            : lower;
    }
    static constexpr char plain_digits[] = "1234567890";
    static constexpr char shift_digits[] = "!@#$%^&*()";
    if (usage >= 0x1EU && usage <= 0x27U) {
        return shift ? shift_digits[usage - 0x1EU]
                     : plain_digits[usage - 0x1EU];
    }
    switch (usage) {
        case 0x28U: return '\n';
        case 0x2AU: return '\b';
        case 0x2BU: return '\t';
        case 0x2CU: return ' ';
        case 0x2DU: return shift ? '_' : '-';
        case 0x2EU: return shift ? '+' : '=';
        case 0x2FU: return shift ? '{' : '[';
        case 0x30U: return shift ? '}' : ']';
        case 0x31U: return shift ? '|' : '\\';
        case 0x33U: return shift ? ':' : ';';
        case 0x34U: return shift ? '"' : '\'';
        case 0x35U: return shift ? '~' : '`';
        case 0x36U: return shift ? '<' : ',';
        case 0x37U: return shift ? '>' : '.';
        case 0x38U: return shift ? '?' : '/';
        default: return 0;
    }
}

bool append_event(
    keyboard::KeyEvent* events,
    size_t capacity,
    size_t* count,
    uint8_t usage,
    bool pressed,
    uint8_t modifiers,
    bool caps_lock) {
    const keyboard::KeyCode key = usage_key(usage);
    if (key == keyboard::KeyCode::Unknown) return true;
    if (*count >= capacity) return false;
    const bool shift = (modifiers & 0x22U) != 0U;
    events[(*count)++] = {
        key,
        pressed ? usage_character(usage, shift, caps_lock) : static_cast<char>(0),
        usage,
        pressed,
        usage >= 0xE4U,
        shift,
        caps_lock,
        (modifiers & 0x11U) != 0U,
        (modifiers & 0x44U) != 0U,
    };
    return true;
}

} // namespace

namespace {

struct HidBootInterfaceData {
    uint8_t configuration_value;
    uint8_t interface_number;
    uint8_t endpoint_address;
    uint16_t maximum_packet_size;
    uint8_t interval;
};

bool find_boot_interface(
    const uint8_t* descriptors,
    size_t length,
    uint8_t protocol,
    uint16_t minimum_packet_size,
    HidBootInterfaceData* output) {
    if (descriptors == nullptr || output == nullptr || length < 9U ||
        descriptors[1U] != 2U || descriptors[0U] < 9U ||
        minimum_packet_size == 0U || minimum_packet_size > 1024U) {
        return false;
    }
    const uint16_t total = static_cast<uint16_t>(descriptors[2U]) |
        static_cast<uint16_t>(descriptors[3U]) << 8U;
    if (total < 9U || total > length || descriptors[5U] == 0U) return false;
    const uint8_t configuration = descriptors[5U];
    bool matching_interface = false;
    uint8_t interface_number = 0U;
    for (size_t offset = 0U; offset < total;) {
        if (total - offset < 2U) return false;
        const uint8_t descriptor_length = descriptors[offset];
        const uint8_t descriptor_type = descriptors[offset + 1U];
        if (descriptor_length < 2U || descriptor_length > total - offset) {
            return false;
        }
        if (descriptor_type == 4U) {
            if (descriptor_length < 9U) return false;
            matching_interface = descriptors[offset + 3U] == 0U &&
                descriptors[offset + 5U] == 3U &&
                descriptors[offset + 6U] == 1U &&
                descriptors[offset + 7U] == protocol;
            interface_number = descriptors[offset + 2U];
        } else if (descriptor_type == 5U && matching_interface) {
            if (descriptor_length < 7U) return false;
            const uint8_t endpoint = descriptors[offset + 2U];
            const uint8_t attributes = descriptors[offset + 3U];
            const uint16_t packet =
                static_cast<uint16_t>(descriptors[offset + 4U]) |
                static_cast<uint16_t>(descriptors[offset + 5U]) << 8U;
            const uint16_t packet_size = static_cast<uint16_t>(packet & 0x7FFU);
            const uint8_t endpoint_number =
                static_cast<uint8_t>(endpoint & 0x0FU);
            const uint8_t interval = descriptors[offset + 6U];
            if ((endpoint & 0x80U) != 0U && endpoint_number != 0U &&
                (attributes & 3U) == 3U && interval != 0U &&
                packet_size >= minimum_packet_size && packet_size <= 1024U) {
                *output = {
                    configuration,
                    interface_number,
                    endpoint,
                    packet_size,
                    interval,
                };
                return true;
            }
        }
        offset += descriptor_length;
    }
    return false;
}

} // namespace

bool find_boot_keyboard_interface(
    const uint8_t* descriptors,
    size_t length,
    HidBootKeyboardInterface* output) {
    if (output == nullptr) return false;
    HidBootInterfaceData found{};
    if (!find_boot_interface(descriptors, length, 1U, 8U, &found)) {
        return false;
    }
    *output = {
        found.configuration_value,
        found.interface_number,
        found.endpoint_address,
        found.maximum_packet_size,
        found.interval,
    };
    return true;
}

void reset_keyboard_decoder(KeyboardDecoder* decoder) {
    if (decoder != nullptr) *decoder = {};
}

bool publish_boot_keyboard_event(
    SharedKeyboardState& state, KeyboardSource source, const keyboard::KeyEvent& event,
    bool (*submit)(const keyboard::KeyEvent&)) {
    const uint8_t usage = event.scancode;
    constexpr uint16_t caps_key = 1U << 8U;
    uint16_t key_mask = 0U;
    if (usage >= 0xE0U && usage <= 0xE7U) {
        key_mask = static_cast<uint16_t>(1U << (usage - 0xE0U));
    } else if (usage == 0x39U) {
        key_mask = caps_key;
    }

    uint16_t& held = source == KeyboardSource::Primary
        ? state.primary_held : state.companion_held;
    const uint16_t peer = source == KeyboardSource::Primary
        ? state.companion_held : state.primary_held;
    const uint16_t next = event.pressed ? held | key_mask : held & ~key_mask;
    const bool toggle_caps = key_mask == caps_key && event.pressed &&
        ((held | peer) & caps_key) == 0U;
    const bool caps = state.caps_lock != toggle_caps;

    // The logical modifier is pressed by the first owner and released by the last.
    if ((peer & key_mask) == 0U) {
        keyboard::KeyEvent logical = event;
        logical.shift = event.shift || (peer & 0x22U) != 0U;
        logical.control = event.control || (peer & 0x11U) != 0U;
        logical.alt = event.alt || (peer & 0x44U) != 0U;
        logical.caps_lock = caps;
        if (event.pressed) {
            logical.character = usage_character(usage, logical.shift, caps);
        }
        if (!submit(logical)) return false;
    }
    held = next;
    state.caps_lock = caps;
    return true;
}

namespace {

bool decode_valid_keyboard_report(
    KeyboardDecoder* decoder,
    const uint8_t* report,
    size_t report_length,
    keyboard::KeyEvent* events,
    size_t event_capacity,
    size_t* event_count) {
    if (decoder == nullptr || report == nullptr || report_length < 8U ||
        events == nullptr || event_count == nullptr) {
        return false;
    }
    *event_count = 0U;
    for (uint8_t bit = 0U; bit < 8U; ++bit) {
        const uint8_t mask = static_cast<uint8_t>(1U << bit);
        if ((decoder->previous_modifiers & mask) != 0U &&
            (report[0U] & mask) == 0U &&
            !append_event(events, event_capacity, event_count,
                          static_cast<uint8_t>(0xE0U + bit), false,
                          report[0U], decoder->caps_lock)) {
            return false;
        }
    }
    for (size_t index = 0U; index < 6U; ++index) {
        const uint8_t usage = decoder->previous_keys[index];
        if (usage > 3U && !contains(decoder->previous_keys, usage, index) &&
            !contains(report + 2U, usage) &&
            !append_event(events, event_capacity, event_count, usage, false,
                          report[0U], decoder->caps_lock)) {
            return false;
        }
    }
    for (uint8_t bit = 0U; bit < 8U; ++bit) {
        const uint8_t mask = static_cast<uint8_t>(1U << bit);
        if ((decoder->previous_modifiers & mask) == 0U &&
            (report[0U] & mask) != 0U &&
            !append_event(events, event_capacity, event_count,
                          static_cast<uint8_t>(0xE0U + bit), true,
                          report[0U], decoder->caps_lock)) {
            return false;
        }
    }
    for (size_t index = 0U; index < 6U; ++index) {
        const uint8_t usage = report[index + 2U];
        if (usage <= 3U || contains(decoder->previous_keys, usage) ||
            contains(report + 2U, usage, index)) continue;
        if (usage == 0x39U) decoder->caps_lock = !decoder->caps_lock;
        if (!append_event(events, event_capacity, event_count, usage, true,
                          report[0U], decoder->caps_lock)) {
            return false;
        }
    }
    decoder->previous_modifiers = report[0U];
    for (size_t index = 0U; index < 6U; ++index) {
        decoder->previous_keys[index] = report[index + 2U];
    }
    return true;
}

} // namespace

bool decode_boot_keyboard_report(
    KeyboardDecoder* decoder,
    const uint8_t* report,
    size_t report_length,
    keyboard::KeyEvent* events,
    size_t event_capacity,
    size_t* event_count) {
    if (event_count == nullptr) return false;
    *event_count = 0U;
    if (decoder == nullptr || report == nullptr || report_length < 8U ||
        events == nullptr) return false;

    uint8_t effective[8]{};
    bool rollover = false;
    for (size_t index = 2U; index < 8U; ++index) {
        if (report[index] == 2U || report[index] == 3U) return false;
        if (report[index] == 1U) rollover = true;
    }
    effective[0U] = report[0U];
    // HID 1.11 Appendix C: phantom arrays do not describe released keys.
    // Modifiers remain meaningful; retain the last known non-modifier set.
    for (size_t index = 0U; index < 6U; ++index) {
        effective[index + 2U] = rollover
            ? decoder->previous_keys[index] : report[index + 2U];
    }

    KeyboardDecoder next = *decoder;
    keyboard::KeyEvent staged[MAXIMUM_KEYBOARD_EVENTS_PER_REPORT]{};
    size_t staged_count = 0U;
    if (!decode_valid_keyboard_report(
            &next, effective, sizeof(effective), staged,
            MAXIMUM_KEYBOARD_EVENTS_PER_REPORT, &staged_count) ||
        staged_count > event_capacity) return false;

    // Publish the complete transition together. A failed capacity check must
    // not emit partial events or toggle Caps Lock before a caller retries.
    for (size_t index = 0U; index < staged_count; ++index) {
        events[index] = staged[index];
    }
    *decoder = next;
    *event_count = staged_count;
    return true;
}

bool find_boot_mouse_interface(
    const uint8_t* descriptors,
    size_t length,
    HidBootMouseInterface* output) {
    if (output == nullptr) return false;
    HidBootInterfaceData found{};
    if (!find_boot_interface(descriptors, length, 2U, 3U, &found)) {
        return false;
    }
    *output = {
        found.configuration_value,
        found.interface_number,
        found.endpoint_address,
        found.maximum_packet_size,
        found.interval,
    };
    return true;
}

namespace {

bool find_hid_report_interface_impl(
    const uint8_t* descriptors,
    size_t length,
    bool filter_interface,
    uint8_t required_interface,
    HidReportInterface* output) {
    if (descriptors == nullptr || output == nullptr || length < 9U ||
        descriptors[1U] != 2U || descriptors[0U] < 9U) {
        return false;
    }
    const uint16_t total = static_cast<uint16_t>(descriptors[2U]) |
        static_cast<uint16_t>(descriptors[3U]) << 8U;
    if (total < 9U || total > length || descriptors[5U] == 0U) return false;

    const uint8_t configuration = descriptors[5U];
    bool hid_interface = false;
    uint8_t interface_number = 0U;
    uint16_t report_length = 0U;
    uint8_t endpoint = 0U;
    uint16_t packet_size = 0U;
    uint8_t interval = 0U;

    auto publish_current = [&]() -> bool {
        if (!hid_interface || report_length == 0U ||
            report_length > 4096U || endpoint == 0U) {
            return false;
        }
        *output = {
            configuration,
            interface_number,
            endpoint,
            packet_size,
            interval,
            report_length,
        };
        return true;
    };

    for (size_t offset = 0U; offset < total;) {
        if (total - offset < 2U) return false;
        const uint8_t descriptor_length = descriptors[offset];
        const uint8_t descriptor_type = descriptors[offset + 1U];
        if (descriptor_length < 2U || descriptor_length > total - offset) {
            return false;
        }

        if (descriptor_type == 4U) {
            if (descriptor_length < 9U) return false;
            if (publish_current()) return true;
            interface_number = descriptors[offset + 2U];
            hid_interface = descriptors[offset + 3U] == 0U &&
                descriptors[offset + 5U] == 3U &&
                (!filter_interface || interface_number == required_interface);
            report_length = 0U;
            endpoint = 0U;
            packet_size = 0U;
            interval = 0U;
        } else if (descriptor_type == 0x21U && hid_interface) {
            if (descriptor_length < 9U) return false;
            const uint8_t descriptor_count = descriptors[offset + 5U];
            size_t child_offset = offset + 6U;
            for (uint8_t index = 0U; index < descriptor_count; ++index) {
                if (child_offset + 3U > offset + descriptor_length) {
                    return false;
                }
                const uint8_t child_type = descriptors[child_offset];
                const uint16_t child_length =
                    static_cast<uint16_t>(descriptors[child_offset + 1U]) |
                    static_cast<uint16_t>(
                        descriptors[child_offset + 2U]) << 8U;
                if (child_type == 0x22U) report_length = child_length;
                child_offset += 3U;
            }
        } else if (descriptor_type == 5U && hid_interface) {
            if (descriptor_length < 7U) return false;
            const uint8_t candidate = descriptors[offset + 2U];
            const uint8_t attributes = descriptors[offset + 3U];
            const uint16_t packet =
                static_cast<uint16_t>(descriptors[offset + 4U]) |
                static_cast<uint16_t>(descriptors[offset + 5U]) << 8U;
            const uint16_t candidate_packet =
                static_cast<uint16_t>(packet & 0x7FFU);
            const uint8_t endpoint_number =
                static_cast<uint8_t>(candidate & 0x0FU);
            const uint8_t candidate_interval = descriptors[offset + 6U];
            if ((candidate & 0x80U) != 0U && endpoint_number != 0U &&
                (attributes & 3U) == 3U && candidate_interval != 0U &&
                candidate_packet != 0U && candidate_packet <= 1024U) {
                endpoint = candidate;
                packet_size = candidate_packet;
                interval = candidate_interval;
            }
        }
        offset += descriptor_length;
    }

    return publish_current();
}

} // namespace

bool find_hid_report_interface(
    const uint8_t* descriptors,
    size_t length,
    HidReportInterface* output) {
    return find_hid_report_interface_impl(
        descriptors, length, false, 0U, output);
}

bool find_hid_report_interface_for_interface(
    const uint8_t* descriptors,
    size_t length,
    uint8_t interface_number,
    HidReportInterface* output) {
    return find_hid_report_interface_impl(
        descriptors, length, true, interface_number, output);
}

void reset_mouse_decoder(MouseDecoder* decoder) {
    if (decoder != nullptr) *decoder = {};
}

bool decode_boot_mouse_report(
    MouseDecoder* decoder,
    const uint8_t* report,
    size_t report_length,
    mouse::Sample* sample) {
    if (decoder == nullptr || report == nullptr || report_length < 3U ||
        sample == nullptr) {
        return false;
    }
    const uint8_t buttons = static_cast<uint8_t>(report[0U] & 0x07U);
    const mouse::Sample next = {
        static_cast<int16_t>(static_cast<int8_t>(report[1U])),
        static_cast<int16_t>(static_cast<int8_t>(report[2U])),
        0,
        buttons,
        static_cast<uint8_t>(buttons ^ decoder->previous_buttons),
    };
    decoder->previous_buttons = buttons;
    *sample = next;
    return true;
}


} // namespace drivers::usb
