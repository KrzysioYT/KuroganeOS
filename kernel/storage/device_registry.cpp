#include "device_registry.hpp"

namespace storage::device_registry {
namespace {

Entry g_entries[MAXIMUM_BLOCK_DEVICES]{};
size_t g_count = 0U;
uint64_t g_next_attachment_id = 1U;

bool valid_model(const char* model) {
    return model != nullptr && model[0] != '\0';
}

} // namespace

bool register_device(
    Backend backend,
    size_t backend_index,
    const block::Device* device,
    const char* model) {
    if (device == nullptr || block::validate(device) != block::Status::Ok ||
        !valid_model(model)) {
        return false;
    }
    for (size_t index = 0U; index < g_count; ++index) {
        if (g_entries[index].device != device) continue;
        g_entries[index] = {backend, backend_index, device, model, g_entries[index].attachment_id};
        return true;
    }
    if (g_count >= MAXIMUM_BLOCK_DEVICES || g_next_attachment_id == 0U) return false;
    g_entries[g_count++] = {backend, backend_index, device, model, g_next_attachment_id++};
    return true;
}

bool unregister_device(const block::Device* device) {
    if (device == nullptr) return false;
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
    for (size_t index = 0U; index < g_count; ++index) g_entries[index] = {};
    g_count = 0U;
}

size_t device_count() { return g_count; }

bool entry_at(size_t index, Entry* output) {
    if (output == nullptr || index >= g_count) return false;
    *output = g_entries[index];
    return output->device != nullptr;
}

size_t writable_device_count() {
    size_t writable_count = 0U;
    for (size_t index = 0U; index < g_count; ++index) {
        const block::Device* const device = g_entries[index].device;
        if (device != nullptr && !device->read_only) ++writable_count;
    }
    return writable_count;
}

bool is_current_writable(const Entry& selection, size_t* writable_index) {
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
