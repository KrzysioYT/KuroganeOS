#include "root_volume.hpp"

#include "fat32.hpp"
#include "fat32_vfs.hpp"
#include "vfs.hpp"
#include "../install/package.hpp"
#include "../install/package_vfs.hpp"
#include "../storage/partition_device.hpp"
#include "../task/process.hpp"

namespace fs::root_volume {

namespace {

constexpr char kPartitionName[] = "Kurogane Root";
constexpr char kConfigurationPath[] = "/etc/system.cfg";
constexpr char kRequiredConfigurationKey[] = "HOSTNAME=";
constexpr size_t kConfigurationCapacity = 512U;
constexpr size_t kReadBounceCapacity = 4096U;

bool g_attempted = false;
Status g_status = Status::InvalidArgument;
bool g_mounted = false;
bool g_live_media = false;
storage::block::Device g_root_disk{};
storage::partition::Device g_partition{};
fat32::FileSystem g_fat32{};
fat32_vfs::Adapter g_adapter{};
install::package_vfs::Adapter g_package_adapter{};
install::package::View g_package_view{};
install::package::Status g_package_detail_status = install::package::Status::Ok;
vfs::FileSystem g_backend{};
vfs::State g_vfs{};
vfs::PathContext g_path_context{};
char g_configuration[kConfigurationCapacity]{};
size_t g_configuration_size = 0U;
vfs::Status g_detail_status = vfs::Status::Ok;
fat32::Status g_fat32_detail_status = fat32::Status::Ok;
alignas(16) uint8_t g_read_bounce[kReadBounceCapacity]{};
alignas(1) uint8_t g_vfs_lock = 0U;

void lock_vfs() {
    while (__atomic_test_and_set(&g_vfs_lock, __ATOMIC_ACQUIRE)) {
#if defined(__x86_64__) || defined(_M_X64)
        __asm__ volatile("pause");
#elif defined(__aarch64__)
        __asm__ volatile("yield");
#else
        __asm__ volatile("" ::: "memory");
#endif
    }
}

void unlock_vfs() {
    __atomic_clear(&g_vfs_lock, __ATOMIC_RELEASE);
}

struct VfsGuard {
    VfsGuard() { lock_vfs(); }
    ~VfsGuard() { unlock_vfs(); }
};

bool partition_name_equals(const storage::gpt::Partition& partition) {
    constexpr size_t expected_length = sizeof(kPartitionName) - 1U;
    if (partition.name_length != expected_length) return false;
    for (size_t index = 0U; index < expected_length; ++index) {
        if (partition.name[index] != static_cast<uint16_t>(
                static_cast<unsigned char>(kPartitionName[index]))) {
            return false;
        }
    }
    return true;
}

bool contains_required_key(const char* buffer, size_t size) {
    constexpr size_t key_size = sizeof(kRequiredConfigurationKey) - 1U;
    if (buffer == nullptr || size < key_size) return false;
    for (size_t start = 0U; start <= size - key_size; ++start) {
        bool equal = true;
        for (size_t index = 0U; index < key_size; ++index) {
            if (buffer[start + index] != kRequiredConfigurationKey[index]) {
                equal = false;
                break;
            }
        }
        if (equal) return true;
    }
    return false;
}

Status fail(Status status) {
    g_status = status;
    return status;
}

vfs::Status select_path_context(
    vfs::PathContext* local,
    const vfs::PathContext** selected) {
    if (local == nullptr || selected == nullptr) return vfs::Status::InvalidArgument;
    *selected = nullptr;
    const process::ProcessId pid = process::current();
    if (pid == process::INVALID_PROCESS_ID) {
        *selected = &g_path_context;
        return vfs::Status::Ok;
    }
    process::Stat process_info{};
    if (process::stat(pid, &process_info) != process::Status::Ok ||
        process_info.working_directory[0] != '/') {
        return vfs::Status::BackendFailure;
    }
    vfs::Status status = vfs::initialize_path_context(&g_vfs, local);
    if (status != vfs::Status::Ok) return status;
    for (size_t index = 0U; index <= vfs::MAX_PATH_LENGTH; ++index) {
        local->cwd[index] = process_info.working_directory[index];
        if (process_info.working_directory[index] == '\0') {
            *selected = local;
            return vfs::Status::Ok;
        }
    }
    return vfs::Status::InvalidPath;
}

Status initialize_vfs_backend(const vfs::FileSystem& backend) {
    g_backend = backend;
    g_vfs = {};
    g_path_context = {};
    g_configuration_size = 0U;
    for (char& value : g_configuration) value = '\0';

    if (vfs::initialize(&g_vfs, &g_backend) != vfs::Status::Ok ||
        vfs::initialize_path_context(&g_vfs, &g_path_context) != vfs::Status::Ok) {
        return fail(Status::VfsInitializationFailed);
    }

    vfs::OpenFileHandle handle{};
    const vfs::Status open_status = vfs::open(
        &g_vfs, &g_path_context, kConfigurationPath,
        vfs::OpenFlags::Read, &handle);
    g_detail_status = open_status;
    if (open_status == vfs::Status::NotFound) {
        return fail(Status::RootConfigurationMissing);
    }
    if (open_status != vfs::Status::Ok) {
        return fail(Status::RootConfigurationReadFailed);
    }

    size_t bytes_read = 0U;
    const vfs::Status read_status = vfs::read(
        &g_vfs, handle, g_configuration,
        sizeof(g_configuration) - 1U, &bytes_read);
    const vfs::Status close_status = vfs::close(&g_vfs, handle);
    g_detail_status = read_status != vfs::Status::Ok ? read_status : close_status;
    if (read_status != vfs::Status::Ok || close_status != vfs::Status::Ok) {
        return fail(Status::RootConfigurationReadFailed);
    }
    g_configuration[bytes_read] = '\0';
    g_configuration_size = bytes_read;
    if (!contains_required_key(g_configuration, bytes_read)) {
        return fail(Status::RootConfigurationInvalid);
    }

    g_mounted = true;
    g_status = Status::Ok;
    return Status::Ok;
}

} // namespace

Status initialize(
    const storage::block::Device* disk,
    const storage::gpt::Table* table) {
    if (g_attempted) return Status::AlreadyAttempted;
    if (disk == nullptr || table == nullptr) return fail(Status::InvalidArgument);

    const storage::gpt::Partition* root = nullptr;
    for (size_t index = 0U; index < table->partition_count; ++index) {
        if (partition_name_equals(table->partitions[index])) {
            root = &table->partitions[index];
            break;
        }
    }
    if (root == nullptr) return fail(Status::RootPartitionNotFound);
    g_attempted = true;
    g_live_media = false;
    if (root->last_lba < root->first_lba || root->last_lba == UINT64_MAX) {
        return fail(Status::InvalidPartitionRange);
    }
    const uint64_t sectors = root->last_lba - root->first_lba + 1U;
    // Keep the attachment selected at mount, even if its registry slot is reused.
    g_root_disk = *disk;
    if (storage::partition::initialize(
            &g_partition, &g_root_disk, root->first_lba, sectors) !=
        storage::block::Status::Ok) {
        return fail(Status::PartitionInitializationFailed);
    }
    g_fat32_detail_status = fat32::mount(
        &g_fat32, storage::partition::as_block_device(&g_partition));
    if (g_fat32_detail_status != fat32::Status::Ok) {
        return fail(Status::Fat32MountFailed);
    }
    if (fat32_vfs::initialize(&g_adapter, &g_fat32, &g_backend) != vfs::Status::Ok) {
        return fail(Status::VfsAdapterFailed);
    }
    return initialize_vfs_backend(g_backend);
}

Status initialize_live_package(const void* package_bytes, size_t package_size) {
    if (g_attempted) return Status::AlreadyAttempted;
    if (package_bytes == nullptr || package_size == 0U) {
        return fail(Status::InvalidArgument);
    }
    g_attempted = true;
    g_live_media = true;
    g_package_view = {};
    g_package_detail_status = install::package::parse(
        package_bytes, package_size, &g_package_view);
    if (g_package_detail_status != install::package::Status::Ok) {
        return fail(Status::LivePackageInvalid);
    }
    if (install::package_vfs::initialize(
            &g_package_adapter, g_package_view, &g_backend) != vfs::Status::Ok) {
        return fail(Status::VfsAdapterFailed);
    }
    return initialize_vfs_backend(g_backend);
}

bool initialization_attempted() { return g_attempted; }
bool mounted() { return g_mounted; }
bool read_only() { return g_mounted && g_backend.read_only; }
bool live_media() { return g_mounted && g_live_media; }
uint64_t first_lba() { return g_mounted && !g_live_media ? g_partition.first_lba : 0U; }
uint64_t sector_count() {
    return g_mounted && !g_live_media ? g_partition.block_device.sector_count : 0U;
}
const char* volume_label() {
    if (!g_mounted) return nullptr;
    return g_live_media ? "KURO_LIVE" : fat32::volume_label(&g_fat32);
}
const char* configuration() { return g_mounted ? g_configuration : nullptr; }
size_t configuration_size() { return g_mounted ? g_configuration_size : 0U; }

vfs::Status chdir(const char* path) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    if (path == nullptr) return vfs::Status::InvalidArgument;
    VfsGuard guard{};
    const process::ProcessId pid = process::current();
    if (pid == process::INVALID_PROCESS_ID) {
        return vfs::chdir(&g_vfs, &g_path_context, path);
    }
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok || selected != &local) return status;
    status = vfs::chdir(&g_vfs, &local, path);
    if (status != vfs::Status::Ok) return status;
    const process::Status process_status =
        process::set_working_directory(pid, local.cwd);
    if (process_status == process::Status::Ok) return vfs::Status::Ok;
    if (process_status == process::Status::PathTooLong ||
        process_status == process::Status::InvalidArgument) {
        return vfs::Status::InvalidPath;
    }
    return vfs::Status::BackendFailure;
}

vfs::Status getcwd(char* buffer, size_t capacity, size_t* required_size) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    const vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok) return status;
    return vfs::getcwd(selected, buffer, capacity, required_size);
}

vfs::Status stat(const char* path, vfs::FileStat* info) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    const vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok) return status;
    return vfs::stat(&g_vfs, selected, path, info);
}

vfs::Status read_file(
    const char* path,
    void* buffer,
    size_t capacity,
    size_t* bytes_read,
    uint64_t* file_size) {
    if (bytes_read != nullptr) *bytes_read = 0U;
    if (file_size != nullptr) *file_size = 0U;
    if (!g_mounted) return vfs::Status::NotInitialized;
    if (path == nullptr || bytes_read == nullptr ||
        (capacity != 0U && buffer == nullptr)) {
        return vfs::Status::InvalidArgument;
    }

    VfsGuard guard{};
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok) return status;

    vfs::FileStat info{};
    status = vfs::stat(&g_vfs, selected, path, &info);
    if (status != vfs::Status::Ok) return status;
    if (info.type != vfs::NodeType::Regular) return vfs::Status::IsDirectory;
    if (file_size != nullptr) *file_size = info.size;
    if (info.size > capacity) return vfs::Status::BufferTooSmall;

    vfs::OpenFileHandle handle{};
    status = vfs::open(&g_vfs, selected, path, vfs::OpenFlags::Read, &handle);
    if (status != vfs::Status::Ok) return status;
    status = vfs::read(&g_vfs, handle, buffer, capacity, bytes_read);
    const vfs::Status close_status = vfs::close(&g_vfs, handle);
    if (status != vfs::Status::Ok) return status;
    if (close_status != vfs::Status::Ok) return close_status;
    return *bytes_read == info.size ? vfs::Status::Ok : vfs::Status::IoError;
}

vfs::Status open(
    const char* path,
    vfs::OpenFlags flags,
    vfs::OpenFileHandle* handle) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    const vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok) return status;
    return vfs::open(&g_vfs, selected, path, flags, handle);
}

vfs::Status read(
    vfs::OpenFileHandle handle,
    void* buffer,
    size_t size,
    size_t* bytes_read) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    if (size != 0U && buffer == nullptr) return vfs::Status::InvalidArgument;
    if (bytes_read != nullptr) *bytes_read = 0U;
    VfsGuard guard{};
    if (size == 0U) return vfs::read(&g_vfs, handle, nullptr, 0U, bytes_read);
    auto* output = static_cast<uint8_t*>(buffer);
    size_t total = 0U;
    while (total < size) {
        const size_t remaining = size - total;
        const size_t chunk = remaining < kReadBounceCapacity
            ? remaining : kReadBounceCapacity;
        size_t completed = 0U;
        const vfs::Status status = vfs::read(
            &g_vfs, handle, g_read_bounce, chunk, &completed);
        if (status != vfs::Status::Ok) {
            if (bytes_read != nullptr) *bytes_read = total;
            return status;
        }
        if (completed > chunk) {
            if (bytes_read != nullptr) *bytes_read = total;
            return vfs::Status::BackendFailure;
        }
        for (size_t index = 0U; index < completed; ++index) {
            output[total + index] = g_read_bounce[index];
        }
        total += completed;
        if (completed < chunk) break;
    }
    if (bytes_read != nullptr) *bytes_read = total;
    return vfs::Status::Ok;
}

vfs::Status write(
    vfs::OpenFileHandle handle,
    const void* buffer,
    size_t size,
    size_t* bytes_written) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    return vfs::write(&g_vfs, handle, buffer, size, bytes_written);
}

vfs::Status seek(
    vfs::OpenFileHandle handle,
    int64_t offset,
    vfs::SeekOrigin origin,
    uint64_t* new_offset) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    return vfs::seek(&g_vfs, handle, offset, origin, new_offset);
}

vfs::Status readdir(vfs::OpenFileHandle handle, vfs::DirectoryEntry* entry) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    if (entry == nullptr) return vfs::Status::InvalidArgument;
    VfsGuard guard{};
    return vfs::readdir(&g_vfs, handle, entry);
}

vfs::Status close(vfs::OpenFileHandle handle) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    return vfs::close(&g_vfs, handle);
}

vfs::Status create(const char* path) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    const vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok) return status;
    return vfs::create(&g_vfs, selected, path);
}

vfs::Status unlink(const char* path) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    const vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok) return status;
    return vfs::unlink(&g_vfs, selected, path);
}

vfs::Status rename(const char* source_path, const char* destination_path) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    const vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok) return status;
    return vfs::rename(&g_vfs, selected, source_path, destination_path);
}

vfs::Status mkdir(const char* path) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    const vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok) return status;
    return vfs::mkdir(&g_vfs, selected, path);
}

vfs::Status rmdir(const char* path) {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    vfs::PathContext local{};
    const vfs::PathContext* selected = nullptr;
    const vfs::Status status = select_path_context(&local, &selected);
    if (status != vfs::Status::Ok) return status;
    return vfs::rmdir(&g_vfs, selected, path);
}

vfs::Status sync() {
    if (!g_mounted) return vfs::Status::NotInitialized;
    VfsGuard guard{};
    return vfs::sync_all(&g_vfs);
}

vfs::Status mount_backend(
    const char* target,
    const vfs::FileSystem* filesystem,
    vfs::MountHandle* handle) {
    if (handle != nullptr) *handle = {};
    if (!g_mounted) return vfs::Status::NotInitialized;
    if (target == nullptr || filesystem == nullptr) {
        return vfs::Status::InvalidArgument;
    }
    VfsGuard guard{};
    vfs::FileStat target_info{};
    vfs::Status status = vfs::stat(
        &g_vfs, &g_path_context, target, &target_info);
    if (status == vfs::Status::NotFound) {
        status = vfs::mkdir(&g_vfs, &g_path_context, target);
        if (status != vfs::Status::Ok) return status;
        status = vfs::sync_all(&g_vfs);
        if (status != vfs::Status::Ok) return status;
    } else if (status != vfs::Status::Ok) {
        return status;
    } else if (target_info.type != vfs::NodeType::Directory) {
        return vfs::Status::NotDirectory;
    }
    return vfs::mount(
        &g_vfs, &g_path_context, target, filesystem, handle);
}

Status initialization_status() { return g_status; }

const char* status_message(Status status) {
    switch (status) {
        case Status::Ok: return "ok";
        case Status::AlreadyAttempted: return "root mount already attempted";
        case Status::InvalidArgument: return "invalid root-volume argument";
        case Status::RootPartitionNotFound:
            return "GPT partition named Kurogane Root was not found";
        case Status::InvalidPartitionRange:
            return "root partition range is invalid";
        case Status::PartitionInitializationFailed:
            return "partition block device initialization failed";
        case Status::Fat32MountFailed: return "FAT32 root mount failed";
        case Status::VfsAdapterFailed: return "root VFS adapter failed";
        case Status::VfsInitializationFailed: return "VFS initialization failed";
        case Status::RootConfigurationMissing:
            return "/etc/system.cfg is missing on root";
        case Status::RootConfigurationReadFailed:
            return "cannot read /etc/system.cfg through VFS";
        case Status::RootConfigurationInvalid:
            return "/etc/system.cfg lacks required HOSTNAME key";
        case Status::LivePackageInvalid:
            return "live install package is invalid";
    }
    return "unknown root-volume status";
}

const char* detail_message() {
    if (g_status == Status::Fat32MountFailed) {
        return fat32::status_message(g_fat32_detail_status);
    }
    if (g_status == Status::LivePackageInvalid) {
        return install::package::status_message(g_package_detail_status);
    }
    return vfs::status_message(g_detail_status);
}

} // namespace fs::root_volume
