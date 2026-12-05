#include "../kernel/storage/device_registry.hpp"

#include <cassert>
#include <iostream>

namespace {

storage::block::Status read_stub(
    void*, uint64_t, uint64_t, void*) {
    return storage::block::Status::Ok;
}
storage::block::Status write_stub(
    void*, uint64_t, uint64_t, const void*) {
    return storage::block::Status::Ok;
}
storage::block::Status flush_stub(void*) {
    return storage::block::Status::Ok;
}

} // namespace

int main() {
    using namespace storage;

    device_registry::reset();
    int context_a = 1;
    int context_b = 2;
    block::Device sata{
        &context_a, 512U, 4096U, read_stub, write_stub, flush_stub};
    block::Device nvme{
        &context_b, 4096U, 2048U, read_stub, write_stub, flush_stub, true};

    assert(device_registry::register_device(
        device_registry::Backend::Ahci, 0U, &sata, "SATA test"));
    assert(device_registry::register_device(
        device_registry::Backend::Nvme, 0U, &nvme, "NVMe test"));
    assert(device_registry::device_count() == 2U);

    device_registry::Entry entry{};
    assert(device_registry::entry_at(0U, &entry));
    assert(entry.device == &sata);
    assert(entry.backend == device_registry::Backend::Ahci);
    assert(device_registry::device_at(1U) == &nvme);
    assert(device_registry::writable_device_count() == 1U);
    assert(device_registry::writable_entry_at(0U, &entry));
    assert(entry.device == &sata);
    assert(!device_registry::writable_entry_at(1U, &entry));

    const device_registry::Entry first = entry;
    assert(first.attachment_id != 0U);
    assert(device_registry::is_current_writable(first));
    device_registry::Entry second{};
    assert(device_registry::entry_at(1U, &second));
    assert(!device_registry::is_current_writable(second));

    // Re-registering the same device updates metadata but never duplicates it.
    assert(device_registry::register_device(
        device_registry::Backend::Other, 7U, &sata, "remapped SATA"));
    assert(device_registry::device_count() == 2U);
    assert(device_registry::entry_at(0U, &entry));
    assert(entry.backend == device_registry::Backend::Other);
    assert(entry.backend_index == 7U);
    assert(entry.attachment_id == first.attachment_id);
    assert(device_registry::is_current_writable(first));

    assert(device_registry::unregister_device(&sata));
    assert(device_registry::device_count() == 1U);
    assert(device_registry::device_at(0U) == &nvme);
    assert(device_registry::writable_device_count() == 0U);
    assert(!device_registry::unregister_device(&sata));

    assert(!device_registry::is_current_writable(first));
    nvme.read_only = false;
    size_t position = 99U;
    assert(device_registry::is_current_writable(second, &position));
    assert(position == 0U); // The registry compacted.
    assert(device_registry::register_device(
        device_registry::Backend::Other, 7U, &sata, "remapped SATA"));
    assert(device_registry::writable_entry_at(1U, &entry));
    assert(entry.attachment_id != first.attachment_id);
    assert(!device_registry::is_current_writable(first));
    assert(device_registry::is_current_writable(entry));

    block::Device invalid{};
    assert(!device_registry::register_device(
        device_registry::Backend::Other, 0U, &invalid, "invalid"));
    assert(!device_registry::register_device(
        device_registry::Backend::Other, 0U, &nvme, ""));

    device_registry::reset();
    assert(device_registry::device_count() == 0U);
    assert(device_registry::writable_device_count() == 0U);
    assert(device_registry::register_device(
        device_registry::Backend::Other, 7U, &sata, "remapped SATA"));
    assert(!device_registry::is_current_writable(entry));
    assert(!device_registry::is_current_writable({}));
    device_registry::reset();
    std::cout << "Generic storage device registry: PASS\n";
    return 0;
}
