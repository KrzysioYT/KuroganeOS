#pragma once

#include "uefi.h"
#include "../../common/boot_protocol.h"

static inline BOOLEAN prepare_framebuffer(
    EFI_GRAPHICS_OUTPUT_PROTOCOL* graphics,
    KuroganeFramebuffer* output) {
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION* information;
    UINT64 pitch;
    UINT64 required;

    if (!graphics || !graphics->Mode || !graphics->Mode->Info || !output ||
        graphics->Mode->SizeOfInfo <
            sizeof(EFI_GRAPHICS_OUTPUT_MODE_INFORMATION)) {
        return FALSE;
    }
    information = graphics->Mode->Info;
    if (information->HorizontalResolution == 0 ||
        information->VerticalResolution == 0 ||
        information->PixelsPerScanLine <
            information->HorizontalResolution ||
        information->PixelsPerScanLine > UINT32_MAX / 4) {
        return FALSE;
    }
    pitch = (UINT64)information->PixelsPerScanLine * 4;
    if (information->VerticalResolution > UINT64_MAX / pitch) {
        return FALSE;
    }
    required = pitch * information->VerticalResolution;
    if (graphics->Mode->FrameBufferBase == 0 ||
        graphics->Mode->FrameBufferBase > UINT64_MAX - required ||
        required > graphics->Mode->FrameBufferSize) {
        return FALSE;
    }

    if (information->PixelFormat ==
        PixelBlueGreenRedReserved8BitPerColor) {
        output->pixel_format = KUROGANE_PIXEL_BGRX8;
    } else if (information->PixelFormat ==
               PixelRedGreenBlueReserved8BitPerColor) {
        output->pixel_format = KUROGANE_PIXEL_RGBX8;
    } else {
        return FALSE;
    }
    output->base = (UINT32*)(UINTN)graphics->Mode->FrameBufferBase;
    output->width = information->HorizontalResolution;
    output->height = information->VerticalResolution;
    output->pitch = (UINT32)pitch;
    output->bpp = 32;
    return TRUE;
}

static inline BOOLEAN framebuffer_on_handle(
    EFI_BOOT_SERVICES* services, EFI_HANDLE handle, KuroganeFramebuffer* output) {
    EFI_GRAPHICS_OUTPUT_PROTOCOL* graphics = NULL;
    EFI_STATUS status = services->HandleProtocol(
        handle, &EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID, (VOID**)&graphics);
    return !EFI_ERROR(status) && prepare_framebuffer(graphics, output);
}

static inline EFI_STATUS select_active_framebuffer(
    EFI_SYSTEM_TABLE* system_table, KuroganeFramebuffer* output) {
    EFI_BOOT_SERVICES* services = system_table->BootServices;
    EFI_HANDLE console = system_table->ConsoleOutHandle;
    EFI_HANDLE* handles = NULL;
    UINTN count = 0;
    EFI_GRAPHICS_OUTPUT_PROTOCOL* graphics = NULL;
    EFI_STATUS status;

    if (console && framebuffer_on_handle(services, console, output)) {
        return EFI_SUCCESS;
    }
    // A console spanning multiple displays can expose a BLT-only GOP.
    // Keep the firmware mode and use an active, directly writable output.
    if (services->LocateHandleBuffer &&
        !EFI_ERROR(services->LocateHandleBuffer(
            ByProtocol, &EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID, NULL, &count, &handles)) &&
        handles != NULL) {
        BOOLEAN found = FALSE;
        for (UINTN i = 0; i < count; ++i) {
            if (handles[i] != console &&
                framebuffer_on_handle(services, handles[i], output)) {
                found = TRUE;
                break;
            }
        }
        services->FreePool(handles);
        if (found) {
            return EFI_SUCCESS;
        }
    }

    status = services->LocateProtocol(
        &EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID, NULL, (VOID**)&graphics);
    if (EFI_ERROR(status)) {
        return status;
    }
    return prepare_framebuffer(graphics, output) ? EFI_SUCCESS : EFI_UNSUPPORTED;
}
