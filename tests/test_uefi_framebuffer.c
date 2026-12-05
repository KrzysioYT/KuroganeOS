#include "../boot/efi/framebuffer.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static EFI_HANDLE devices[4];
static EFI_HANDLE* outstanding;
static EFI_GRAPHICS_OUTPUT_PROTOCOL* first_protocol;
static unsigned enumerations, releases, lookups;
static int missing_device;

static EFI_STATUS EFIAPI handle_protocol(
    EFI_HANDLE handle, const EFI_GUID* guid, VOID** result) {
    assert(guid == &EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID);
    if (handle == &missing_device) {
        return EFI_NOT_FOUND;
    }
    *result = handle;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI enumerate(
    EFI_LOCATE_SEARCH_TYPE type, const EFI_GUID* guid, VOID* key,
    UINTN* count, EFI_HANDLE** buffer) {
    assert(type == ByProtocol && guid == &EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID);
    assert(!key && !outstanding);
    ++enumerations;
    outstanding = malloc(sizeof(devices));
    assert(outstanding);
    memcpy(outstanding, devices, sizeof(devices));
    *count = sizeof(devices) / sizeof(devices[0]);
    *buffer = outstanding;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI free_handles(VOID* ptr) {
    assert(outstanding && outstanding == ptr);
    ++releases;
    free(outstanding);
    outstanding = NULL;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI locate_protocol(
    const EFI_GUID* guid, VOID* key, VOID** result) {
    assert(guid == &EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID && !key);
    ++lookups;
    *result = first_protocol;
    return first_protocol ? EFI_SUCCESS : EFI_NOT_FOUND;
}

int main(void) {
    EFI_BOOT_SERVICES services = {.FreePool = free_handles,
        .HandleProtocol = handle_protocol, .LocateHandleBuffer = enumerate,
        .LocateProtocol = locate_protocol};
    EFI_SYSTEM_TABLE table = {.BootServices = &services};
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION console_info = {
        .HorizontalResolution = 640, .VerticalResolution = 480,
        .PixelFormat = PixelBltOnly, .PixelsPerScanLine = 648};
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION physical_info = console_info;
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE mode = {
        .Info = &physical_info, .SizeOfInfo = sizeof(physical_info),
        .FrameBufferBase = 0x300000, .FrameBufferSize = 648 * 4 * 480};
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE console_mode = mode;
    console_mode.Info = &console_info;
    console_mode.FrameBufferBase = 0x100000;
    EFI_GRAPHICS_OUTPUT_PROTOCOL console = {.Mode = &console_mode};
    EFI_GRAPHICS_OUTPUT_PROTOCOL physical = {.Mode = &mode};
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE short_mode = mode;
    short_mode.FrameBufferSize--;
    EFI_GRAPHICS_OUTPUT_PROTOCOL truncated = {.Mode = &short_mode};
    KuroganeFramebuffer fb = {0};
    devices[0] = &console;
    devices[1] = &missing_device;
    devices[2] = &truncated;
    devices[3] = &physical;
    first_protocol = &console;
    physical_info.PixelFormat = PixelBlueGreenRedReserved8BitPerColor;
    table.ConsoleOutHandle = &console;

    assert(select_active_framebuffer(&table, &fb) == EFI_SUCCESS);
    assert((UINTN)fb.base == mode.FrameBufferBase && fb.pitch == 648 * 4);
    assert(fb.width == 640 && fb.height == 480 && fb.bpp == 32);
    assert(fb.pixel_format == KUROGANE_PIXEL_BGRX8);
    assert(enumerations == 1 && releases == 1 && lookups == 0);

    console_info.PixelFormat = PixelRedGreenBlueReserved8BitPerColor;
    assert(select_active_framebuffer(&table, &fb) == EFI_SUCCESS);
    assert((UINTN)fb.base == console_mode.FrameBufferBase);
    assert(fb.pixel_format == KUROGANE_PIXEL_RGBX8);
    assert(enumerations == 1 && releases == 1 && lookups == 0);

    console_info.PixelFormat = PixelBltOnly;
    mode.SizeOfInfo--;
    assert(select_active_framebuffer(&table, &fb) == EFI_UNSUPPORTED);
    assert(enumerations == 2 && releases == 2 && lookups == 1 && !outstanding);

    services.LocateHandleBuffer = NULL;
    table.ConsoleOutHandle = NULL;
    first_protocol = &physical;
    mode.SizeOfInfo++;
    assert(select_active_framebuffer(&table, &fb) == EFI_SUCCESS);
    assert((UINTN)fb.base == mode.FrameBufferBase && lookups == 2);
    first_protocol = NULL;
    assert(select_active_framebuffer(&table, &fb) == EFI_NOT_FOUND);
    puts("UEFI active framebuffer selection: PASS");
    return 0;
}
