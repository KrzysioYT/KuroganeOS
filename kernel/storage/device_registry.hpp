#pragma once

#include <stddef.h>
#include <stdint.h>

#include "block_device.hpp"

namespace storage::device_registry {

constexpr size_t MAXIMUM_BLOCK_DEVICES = 64U;

enum class Backend : uint8_t {
    Ahci = 0,
    Nvme,
    UsbMassStorage,
    VirtioBlock,
    Other,
};

struct Entry {
    Backend backend;
    size_t backend_index;
    const block::Device* device;
    const char* model;
    uint64_t attachment_id;
};

// Returns a nonzero attachment ID, or zero when registration fails.
uint64_t register_attachment(
    Backend backend,
    size_t backend_index,
    const block::Device* device,
    const char* model);
bool register_device(
    Backend backend,
    size_t backend_index,
    const block::Device* device,
    const char* model);
bool unregister_device(const block::Device* device);
void reset();

size_t device_count();
bool entry_at(size_t index, Entry* output);
size_t writable_device_count();
// An unplugged target stays invalid even if the driver reuses its Device object.
bool is_current_writable(const Entry& selection, size_t* writable_index = nullptr);
bool writable_entry_at(size_t index, Entry* output);
const block::Device* device_at(size_t index);
const char* backend_name(Backend backend);

} // namespace storage::device_registry
