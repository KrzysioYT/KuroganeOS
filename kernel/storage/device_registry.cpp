#include "device_registry.hpp"
#include "../sync/spinlock.hpp"

namespace storage::device_registry {
namespace {

sync::TicketSpinLock g_registry_lock;
Entry g_entries[MAXIMUM_BLOCK_DEVICES]{};
size_t g_count = 0U;
uint64_t g_next_attachment_id = 1U;

bool valid_model(const char* model) {
    return model != nullptr && model[0] != '\0';
}

} // namespace

uint64_t register_attachment(
    Backend backend,
    size_t backend_index,
    const block::Device* device,
    const char* model) {
    if (device == nullptr || block::validate(device) != block::Status::Ok ||
        !valid_model(model)) {
        return 0U;
    }
    const sync::LockGuard guard(g_registry_lock);
    for (size_t index = 0U; index < g_count; ++index) {
        Entry& entry = g_entries[index];
        if (entry.device != device) continue;
        entry = {backend, backend_index, device, model, entry.attachment_id};
        return entry.attachment_id;
    }
    if (g_count >= MAXIMUM_BLOCK_DEVICES || g_next_attachment_id == 0U) return 0U;
    const uint64_t id = g_next_attachment_id++;
    g_entries[g_count++] = {backend, backend_index, device, model, id};
    return id;
}

bool register_device(
    Backend backend,
    size_t backend_index,
    const block::Device* device,
    const char* model) {
    return register_attachment(backend, backend_index, device, model) != 0U;
}

bool unregister_device(const block::Device* device) {
    if (device == nullptr) return false;
    const sync::LockGuard guard(g_registry_lock);
    for (size_t index = 0U; index < g_count; ++index) {
        if (g_entries[index].device != device) continue;
        for (size_t move = index + 1U; move < g_count; ++move) {
            g_entries[move - 1U] = g_entries[move];
        }
        --g_count;
        if (g_count < MAXIMUM_BLOCK_DEVICES) g_entries[g_count] = {};
        return true;
    }
    return false;
}

void reset() {
    const sync::LockGuard guard(g_registry_lock);
    for (size_t index = 0U; index < g_count; ++index) g_entries[index] = {};
    g_count = 0U;
}

size_t device_count() {
    const sync::LockGuard guard(g_registry_lock);
    return g_count;
}

bool entry_at(size_t index, Entry* output) {
    const sync::LockGuard guard(g_registry_lock);
    if (output == nullptr || index >= g_count) return false;
    *output = g_entries[index];
    return output->device != nullptr;
}

size_t writable_device_count() {
    const sync::LockGuard guard(g_registry_lock);
    size_t writable_count = 0U;
    for (size_t index = 0U; index < g_count; ++index) {
        const block::Device* const device = g_entries[index].device;
        if (device != nullptr && !device->read_only) ++writable_count;
    }
    return writable_count;
}

bool is_current_writable(const Entry& selection, size_t* writable_index) {
    const sync::LockGuard guard(g_registry_lock);
    size_t position = 0U;
    for (size_t index = 0U; index < g_count; ++index) {
        const Entry& current = g_entries[index];
        if (current.device->read_only) continue;
        if (current.attachment_id == selection.attachment_id &&
            current.device == selection.device) {
            if (writable_index != nullptr) *writable_index = position;
            return true;
        }
        ++position;
    }
    return false;
}

bool writable_entry_at(size_t index, Entry* output) {
    const sync::LockGuard guard(g_registry_lock);
    if (output == nullptr) return false;
    size_t writable_index = 0U;
    for (size_t entry_index = 0U; entry_index < g_count; ++entry_index) {
        const Entry& entry = g_entries[entry_index];
        if (entry.device == nullptr || entry.device->read_only) continue;
        if (writable_index == index) {
            *output = entry;
            return true;
        }
        ++writable_index;
    }
    return false;
}

const block::Device* device_at(size_t index) {
    const sync::LockGuard guard(g_registry_lock);
    return index < g_count ? g_entries[index].device : nullptr;
}

const char* backend_name(Backend backend) {
    switch (backend) {
        case Backend::Ahci: return "AHCI";
        case Backend::Nvme: return "NVMe";
        case Backend::UsbMassStorage: return "USB";
        case Backend::VirtioBlock: return "VirtIO";
        case Backend::Other: return "OTHER";
    }
    return "UNKNOWN";
}

} // namespace storage::device_registry
