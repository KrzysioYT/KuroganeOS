#pragma once

#include <stddef.h>
#include <stdint.h>

#include "hub_protocol.hpp"

namespace drivers::usb::hub {

// USB 2.0 hub-class requests for one downstream port. A full hub driver
// still needs configuration, xHCI endpoint ownership, timers, transaction
// translators and correct handling of disconnect/reset before issuing these.
struct ControlRequest {
    uint8_t request_type;
    uint8_t request;
    uint16_t value;
    uint16_t index;
    uint16_t length;
};

enum class PortRequest : uint8_t {
    GetStatus,
    PowerOn,
    Reset,
    ClearConnectionChange,
    ClearEnableChange,
    ClearSuspendChange,
    ClearOverCurrentChange,
    ClearResetChange,
    Disable,
};

inline bool make_port_request(
    uint8_t port_count, uint8_t port, PortRequest request,
    ControlRequest* output) {
    if (output == nullptr || port_count == 0U ||
        port_count > MAX_ROUTE_PORTS || port == 0U ||
        port > port_count) return false;

    ControlRequest result{};
    result.index = port; // High byte must be zero for these USB2 requests.
    switch (request) {
        case PortRequest::GetStatus:
            result.request_type = 0xA3U; // IN, class, other/port.
            result.request = 0U;         // GET_STATUS
            result.length = 4U;          // wPortStatus + wPortChange
            break;
        case PortRequest::PowerOn:
            result.request_type = 0x23U; // OUT, class, other/port.
            result.request = 3U;         // SET_FEATURE
            result.value = 8U;           // PORT_POWER
            break;
        case PortRequest::Reset:
            result.request_type = 0x23U;
            result.request = 3U;
            result.value = 4U;           // PORT_RESET
            break;
        case PortRequest::Disable:
            result.request_type = 0x23U;
            result.request = 1U;         // CLEAR_FEATURE
            result.value = 1U;           // PORT_ENABLE
            break;
        case PortRequest::ClearConnectionChange:
        case PortRequest::ClearEnableChange:
        case PortRequest::ClearSuspendChange:
        case PortRequest::ClearOverCurrentChange:
        case PortRequest::ClearResetChange:
            result.request_type = 0x23U;
            result.request = 1U;         // CLEAR_FEATURE, acknowledge W1C.
            result.value = static_cast<uint16_t>(16U +
                static_cast<uint8_t>(request) -
                static_cast<uint8_t>(PortRequest::ClearConnectionChange));
            break;
        default:
            return false;
    }
    *output = result;
    return true;
}

constexpr uint16_t PORT_CONNECTED = UINT16_C(1) << 0U;
constexpr uint16_t PORT_ENABLED = UINT16_C(1) << 1U;
constexpr uint16_t PORT_SUSPENDED = UINT16_C(1) << 2U;
constexpr uint16_t PORT_OVER_CURRENT = UINT16_C(1) << 3U;
constexpr uint16_t PORT_RESET = UINT16_C(1) << 4U;
constexpr uint16_t PORT_POWERED = UINT16_C(1) << 8U;
constexpr uint16_t PORT_LOW_SPEED = UINT16_C(1) << 9U;
constexpr uint16_t PORT_HIGH_SPEED = UINT16_C(1) << 10U;
constexpr uint16_t CHANGE_CONNECTION = UINT16_C(1) << 0U;
constexpr uint16_t CHANGE_ENABLE = UINT16_C(1) << 1U;
constexpr uint16_t CHANGE_SUSPEND = UINT16_C(1) << 2U;
constexpr uint16_t CHANGE_OVER_CURRENT = UINT16_C(1) << 3U;
constexpr uint16_t CHANGE_RESET = UINT16_C(1) << 4U;

struct PortStatus {
    uint16_t status;
    uint16_t changed;
};

enum class PortParse : uint8_t {
    Ok,
    InvalidArgument,
    Truncated,
    InvalidStatus,
};

inline PortParse parse_port_status(
    const uint8_t* data, size_t length, PortStatus* output) {
    if (data == nullptr || output == nullptr) return PortParse::InvalidArgument;
    if (length < 4U) return PortParse::Truncated;
    const uint16_t status = static_cast<uint16_t>(data[0U]) |
        static_cast<uint16_t>(data[1U]) << 8U;
    const uint16_t changed = static_cast<uint16_t>(data[2U]) |
        static_cast<uint16_t>(data[3U]) << 8U;

    // A USB2 port cannot report both speeds at once. Reject reserved change
    // bits as well, so an unread all-one DMA tail cannot look like status.
    if ((status & (PORT_LOW_SPEED | PORT_HIGH_SPEED)) ==
            (PORT_LOW_SPEED | PORT_HIGH_SPEED) ||
        (changed & UINT16_C(0xFFC0)) != 0U)
        return PortParse::InvalidStatus;

    *output = {status, changed};
    return PortParse::Ok;
}

enum class PortAction : uint8_t {
    OverCurrent,
    ClearOverCurrentChange,
    ClearConnectionChange,
    ClearResetChange,
    ClearEnableChange,
    ClearSuspendChange,
    PowerOn,
    Disconnected,
    WaitReset,
    Reset,
    Suspended,
    Ready,
};

inline PortAction next_port_action(const PortStatus& port) {
    if ((port.status & PORT_OVER_CURRENT) != 0U)
        return PortAction::OverCurrent;
    if ((port.changed & CHANGE_OVER_CURRENT) != 0U)
        return PortAction::ClearOverCurrentChange;
    if ((port.changed & CHANGE_CONNECTION) != 0U)
        return PortAction::ClearConnectionChange;
    if ((port.changed & CHANGE_RESET) != 0U)
        return PortAction::ClearResetChange;
    if ((port.changed & CHANGE_ENABLE) != 0U)
        return PortAction::ClearEnableChange;
    if ((port.changed & CHANGE_SUSPEND) != 0U)
        return PortAction::ClearSuspendChange;
    if ((port.status & PORT_POWERED) == 0U)
        return PortAction::PowerOn;
    if ((port.status & PORT_CONNECTED) == 0U)
        return PortAction::Disconnected;
    if ((port.status & PORT_RESET) != 0U)
        return PortAction::WaitReset;
    if ((port.status & PORT_ENABLED) == 0U)
        return PortAction::Reset;
    if ((port.status & PORT_SUSPENDED) != 0U)
        return PortAction::Suspended;
    return PortAction::Ready;
}

inline bool inactive_reset_candidate(const PortStatus& port) {
    constexpr uint16_t required = PORT_CONNECTED | PORT_POWERED;
    constexpr uint16_t blocked = PORT_ENABLED | PORT_SUSPENDED |
        PORT_OVER_CURRENT | PORT_RESET;
    constexpr uint16_t clearable = CHANGE_CONNECTION | CHANGE_RESET;
    return (port.status & required) == required && (port.status & blocked) == 0U &&
        (port.changed & ~clearable) == 0U;
}

enum class PowerResult : uint8_t {
    Ready,
    Unavailable,
    UnsafePort,
};

// Shared power is changed only when every port is unpowered and inactive.
// SET_FEATURE(PORT_POWER) is sent for each logical port, then power-good is
// waited once and the entire group is read back before any child reset.
template<typename Exchange, typename Wait>
PowerResult power_ganged_hub_for_probe(const Descriptor& hub, Exchange exchange, Wait wait_us) {
    if (hub.power_mode != PowerMode::Ganged || hub.port_count == 0U ||
        hub.port_count > MAX_ROUTE_PORTS) return PowerResult::Unavailable;
    PortStatus ports[MAX_ROUTE_PORTS]{};
    bool needs_power = false;
    for (uint8_t port = 1U; port <= hub.port_count; ++port) {
        if (!exchange(port, PortRequest::GetStatus, &ports[port - 1U]))
            return PowerResult::UnsafePort;
        if ((ports[port - 1U].status & PORT_POWERED) == 0U) needs_power = true;
    }
    if (!needs_power) return PowerResult::Ready; // Read-only, no shared change.
    constexpr uint16_t unsafe = PORT_POWERED | PORT_ENABLED | PORT_SUSPENDED |
        PORT_OVER_CURRENT | PORT_RESET;
    for (uint8_t port = 0U; port < hub.port_count; ++port) {
        if ((ports[port].status & unsafe) != 0U ||
            (ports[port].changed & CHANGE_OVER_CURRENT) != 0U)
            return PowerResult::Unavailable;
    }
    for (uint8_t port = 1U; port <= hub.port_count; ++port) {
        if (!exchange(port, PortRequest::PowerOn, nullptr)) return PowerResult::UnsafePort;
    }
    const uint32_t power_good = static_cast<uint32_t>(hub.power_on_delay_2ms) * 2000U;
    if (!wait_us(power_good < 100000U ? 100000U : power_good)) return PowerResult::UnsafePort;
    for (uint8_t port = 1U; port <= hub.port_count; ++port) {
        PortStatus status{};
        if (!exchange(port, PortRequest::GetStatus, &status) ||
            (status.status & unsafe) != PORT_POWERED ||
            (status.changed & CHANGE_OVER_CURRENT) != 0U) return PowerResult::UnsafePort;
    }
    return PowerResult::Ready;
}

// Cold-boot only: power an unused, individually switched port before probing.
// Ganged switching uses the group preflight above, never this per-port path.
template<typename Exchange, typename Wait>
PowerResult power_port_for_probe(
    const Descriptor& hub, PortStatus& port, Exchange exchange, Wait wait_us) {
    constexpr uint16_t unsafe = PORT_ENABLED | PORT_SUSPENDED |
        PORT_OVER_CURRENT | PORT_RESET;
    if ((port.status & PORT_OVER_CURRENT) != 0U ||
        (port.changed & CHANGE_OVER_CURRENT) != 0U) return PowerResult::Unavailable;
    if ((port.status & PORT_POWERED) != 0U) return PowerResult::Ready;
    if (hub.power_mode != PowerMode::Individual ||
        (port.status & unsafe) != 0U) return PowerResult::Unavailable;
    if (!exchange(PortRequest::PowerOn, nullptr)) return PowerResult::UnsafePort;
    // Allow connection detection to settle as well as descriptor power-good.
    const uint32_t power_good = static_cast<uint32_t>(hub.power_on_delay_2ms) * 2000U;
    const uint32_t delay = power_good < 100000U ? 100000U : power_good;
    // After SET_FEATURE, an unfinished transfer or unknown port state must
    // not be followed by another port's control traffic or slot reuse.
    if (!wait_us(delay) || !exchange(PortRequest::GetStatus, &port))
        return PowerResult::UnsafePort;
    return (port.status & PORT_POWERED) != 0U &&
        (port.status & unsafe) == 0U &&
        (port.changed & CHANGE_OVER_CURRENT) == 0U
        ? PowerResult::Ready : PowerResult::UnsafePort;
}

template<typename Exchange, typename ProbeChild>
bool probe_ready_child(Exchange exchange, ProbeChild probe_child) {
    PortStatus ready{};
    if (!exchange(PortRequest::GetStatus, &ready)) return false;

    constexpr uint16_t required = PORT_POWERED | PORT_CONNECTED | PORT_ENABLED;
    constexpr uint16_t blocked = PORT_OVER_CURRENT | PORT_SUSPENDED | PORT_RESET;
    if ((ready.status & required) != required || (ready.status & blocked) != 0U ||
        (ready.changed & ~CHANGE_ENABLE) != 0U) return true;
    if ((ready.status & PORT_HIGH_SPEED) != 0U) return probe_child(Speed::High);
    if ((ready.status & PORT_LOW_SPEED) != 0U) return probe_child(Speed::Low);
    return probe_child(Speed::Full);
}

// Probe one powered, inactive port during controller initialization. The
// caller may use EP0 after a verified reset. Retire any child slot in that
// callback before this function disables the port again. A false callback
// result retains the port for controller-level DMA quiescence and cleanup.
enum class ResetResult : uint8_t {
    Verified,
    ProbeFailed,
    UnsafePort,
};

template<typename Exchange, typename Wait, typename AfterReset>
ResetResult probe_port_reset(PortStatus port, Exchange exchange, Wait wait_us, AfterReset after_reset) {
    if (!inactive_reset_candidate(port)) return ResetResult::ProbeFailed;
    if ((port.changed & CHANGE_CONNECTION) != 0U &&
        !exchange(PortRequest::ClearConnectionChange, nullptr)) return ResetResult::UnsafePort;
    if ((port.changed & CHANGE_RESET) != 0U &&
        !exchange(PortRequest::ClearResetChange, nullptr)) return ResetResult::UnsafePort;
    if (!wait_us(100000U)) return ResetResult::ProbeFailed;
    if (!exchange(PortRequest::GetStatus, &port)) return ResetResult::UnsafePort;
    if (!inactive_reset_candidate(port) || port.changed != 0U) return ResetResult::ProbeFailed;

    // An unverified EP0 transfer may still be outstanding. Leave cleanup
    // to controller containment without submitting another request.
    if (!exchange(PortRequest::Reset, nullptr)) return ResetResult::UnsafePort;
    constexpr uint16_t required = PORT_CONNECTED | PORT_POWERED;
    bool completed = false;
    for (unsigned attempt = 0U; attempt < 10U; ++attempt) {
        if (!wait_us(10000U)) break;
        if (!exchange(PortRequest::GetStatus, &port)) return ResetResult::UnsafePort;
        if ((port.status & required) != required ||
            (port.status & (PORT_OVER_CURRENT | PORT_SUSPENDED)) != 0U ||
            (port.changed & (CHANGE_CONNECTION | CHANGE_OVER_CURRENT)) != 0U) break;
        if ((port.status & (PORT_RESET | PORT_ENABLED)) == PORT_ENABLED &&
            (port.changed & CHANGE_RESET) != 0U) {
            if (!exchange(PortRequest::ClearResetChange, nullptr) || !after_reset())
                return ResetResult::UnsafePort;
            completed = true;
            break;
        }
    }
    // Disable after an acknowledged reset, including a timer or status abort.
    // Only verified cleanup earns PASS.
    const bool disabled = exchange(PortRequest::Disable, nullptr);
    if (!disabled || !exchange(PortRequest::GetStatus, &port))
        return ResetResult::UnsafePort;
    constexpr uint16_t active = PORT_ENABLED | PORT_RESET;
    if ((port.status & active) != 0U) return ResetResult::UnsafePort;
    if (port.changed == CHANGE_ENABLE &&
        (!exchange(PortRequest::ClearEnableChange, nullptr) ||
         !exchange(PortRequest::GetStatus, &port))) return ResetResult::UnsafePort;
    if ((port.status & active) != 0U) return ResetResult::UnsafePort;
    return completed && inactive_reset_candidate(port) && port.changed == 0U
        ? ResetResult::Verified : ResetResult::ProbeFailed;
}
} // namespace drivers::usb::hub
