#include "../kernel/drivers/usb/xhci_route.hpp"
#include <cassert>
#include <cstdint>
#include <initializer_list>

namespace route = drivers::usb::xhci::route;
namespace hub = drivers::usb::hub;

static void check_single_tt_contexts() {
    const route::Address child{2U, 1U, 7U};
    uint32_t dw2 = UINT32_MAX;
    for (auto speed : {hub::Speed::Low, hub::Speed::Full}) {
        assert(route::usb2_child_tt(child, hub::Speed::High, 12U, speed, dw2));
        assert(dw2 == 0x070CU); // Downstream port seven, parent slot twelve.
        assert(route::usb2_child_tt(child, hub::Speed::Full, 12U, speed, dw2));
        assert(dw2 == 0U);
    }
    assert(route::usb2_child_tt(child, hub::Speed::High, 12U, hub::Speed::High, dw2));
    assert(dw2 == 0U);
    dw2 = 0xDEADU;
    assert(!route::usb2_child_tt(child, hub::Speed::Full, 12U, hub::Speed::High, dw2));
    assert(!route::usb2_child_tt(child, hub::Speed::High, 0U, hub::Speed::Low, dw2));
    assert(!route::usb2_child_tt({2U, 2U, 0x37U}, hub::Speed::High, 12U, hub::Speed::Low, dw2));
    assert(dw2 == 0xDEADU);

    hub::Descriptor hub_descriptor{};
    hub_descriptor.port_count = 9U;
    for (uint8_t think = 0U; think < 4U; ++think) {
        hub_descriptor.tt_think_time = think;
        uint32_t slot[] = {0x0A300000U, 0x00110000U, 0xAB030000U, UINT32_MAX};
        route::configure_usb2_hub_context(slot, hub::Speed::High, hub_descriptor);
        assert(slot[0] == 0x0C300000U && slot[1] == 0x09110000U);
        assert(slot[2] == (0xAB000000U | static_cast<uint32_t>(think) << 16U));
        assert(slot[3] == 0U);
        route::configure_usb2_hub_context(slot, hub::Speed::Full, hub_descriptor);
        assert(slot[2] == 0xAB000000U);
    }
}

int main() {
    check_single_tt_contexts();
    route::Address root{7U, 0U, 0U};
    assert(route::valid(root));
    uint32_t dw0 = 0U, dw1 = 0U;
    assert(route::slot_context_words(root, 4U, 1U, &dw0, &dw1));
    assert(dw0 == ((UINT32_C(4) << 20U) | (UINT32_C(1) << 27U)));
    assert(dw1 == (UINT32_C(7) << 16U));

    route::Address next{};
    assert(route::extend(root, 3U, &next));
    assert(next.root_port == 7U && next.tiers == 1U &&
           next.route_string == 0x3U);
    assert(route::slot_context_words(next, 3U, 2U, &dw0, &dw1));
    assert(dw0 == (UINT32_C(3) | (UINT32_C(3) << 20U) |
                   (UINT32_C(2) << 27U)));
    assert(dw1 == (UINT32_C(7) << 16U));
    const uint8_t ports[] = { 15U, 1U, 8U, 2U };
    for (const auto port : ports) {
        const auto before = next;
        assert(route::extend(next, port, &next));
        assert(next.tiers == before.tiers + 1U);
        assert((next.route_string >> (4U * before.tiers) & 0xFU) == port);
        assert(route::valid(next));
    }
    assert(next.tiers == 5U && next.route_string == 0x281F3U);

    const auto preserved = next;
    assert(!route::extend(next, 1U, &next));
    assert(next.route_string == preserved.route_string);
    assert(!route::extend(root, 0U, &next));
    assert(!route::extend(root, 16U, &next));
    assert(!route::extend(root, 1U, nullptr));
    assert(next.tiers == preserved.tiers);
    assert(!route::valid({0U, 0U, 0U}));
    assert(!route::valid({1U, 1U, 0U}));     // Missing first tier.
    assert(!route::valid({1U, 0U, 1U}));     // Unexpected non-zero route.
    assert(!route::valid({1U, 2U, 0x10U}));  // Tier gap.
    assert(!route::valid({1U, 6U, 0x11111U}));
    assert(!route::valid({1U, 5U, 0x100000U}));

    dw0 = UINT32_C(0xABCD);
    dw1 = UINT32_C(0xDCBA);
    assert(!route::slot_context_words({0U, 0U, 0U}, 4U, 1U, &dw0, &dw1));
    assert(!route::slot_context_words(root, 0U, 1U, &dw0, &dw1));
    assert(!route::slot_context_words(root, 16U, 1U, &dw0, &dw1));
    assert(!route::slot_context_words(root, 4U, 0U, &dw0, &dw1));
    assert(!route::slot_context_words(root, 4U, 32U, &dw0, &dw1));
    assert(!route::slot_context_words(root, 4U, 1U, nullptr, &dw1));
    assert(!route::slot_context_words(root, 4U, 1U, &dw0, &dw0));
    assert(dw0 == UINT32_C(0xABCD) && dw1 == UINT32_C(0xDCBA));
    return 0;
}
