#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

HOST_CC="${HOST_CC:-cc}"
HOST_CXX="${HOST_CXX:-c++}"
HOST_PYTHON="${HOST_PYTHON:-python3}"
OUT_DIR="${HOST_TEST_DIR:-build/tests/host}"
mkdir -p "$OUT_DIR"

HOST_ARCH_FLAGS=()
HOST_LINK_FLAGS=()
HOST_FREESTANDING_FLAGS=()
if [[ "$(uname -s)" == "Darwin" ]]; then
  if [[ "${HOST_CC}" == *x86_64-elf-* || "${HOST_CXX}" == *x86_64-elf-* ]]; then
    HOST_LINK_FLAGS=(-Wl,--gc-sections)
  else
    HOST_ARCH_FLAGS=(-arch x86_64)
    HOST_LINK_FLAGS=(-Wl,-dead_strip)
  fi
else
  HOST_FREESTANDING_FLAGS=(-ffreestanding)
  HOST_LINK_FLAGS=(-Wl,--gc-sections)
fi

bash -n scripts/run-flux8-wsl.sh

echo "[host-tests] C compiler:   $HOST_CC"
echo "[host-tests] C++ compiler: $HOST_CXX"
echo "[host-tests] python:       $HOST_PYTHON"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_uefi_framebuffer.c -o "$OUT_DIR/test_uefi_framebuffer"
"$OUT_DIR/test_uefi_framebuffer"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_keyboard_lifecycle.cpp -o "$OUT_DIR/test_keyboard_lifecycle"
"$OUT_DIR/test_keyboard_lifecycle"
"$HOST_PYTHON" tests/test_qmp_pointer_selection.py
"$HOST_PYTHON" tests/test_flux_lifecycle_qmp.py
"$HOST_PYTHON" tests/test_installer_qemu_safety.py
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_dev_login_profile.c -o "$OUT_DIR/test_dev_login_profile"
"$OUT_DIR/test_dev_login_profile"

# Keep the strict compiler probe alongside the lifecycle evidence tests.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kernel_log_header.cpp -o "$OUT_DIR/test_kernel_log_header"
"$OUT_DIR/test_kernel_log_header"


"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -ffunction-sections -fdata-sections tests/test_clipboard_service.c \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_clipboard_service"
"$OUT_DIR/test_clipboard_service"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -ffunction-sections -fdata-sections tests/test_settings_service.c \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_settings_service"
"$OUT_DIR/test_settings_service"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -ffunction-sections -fdata-sections tests/test_settings_persistence.c \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_settings_persistence"
"$OUT_DIR/test_settings_persistence"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -ffunction-sections -fdata-sections tests/test_gui_window_profile.c \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_gui_window_profile"
"$OUT_DIR/test_gui_window_profile"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -ffunction-sections -fdata-sections tests/test_flux_theme_failure.c \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_flux_theme_failure"
"$OUT_DIR/test_flux_theme_failure"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -DKUROGANE_HOST_TEST tests/test_flux_dock_smoke.cpp -o "$OUT_DIR/test_flux_dock_smoke"
"$OUT_DIR/test_flux_dock_smoke"
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_flux_dock_order_state.c -o "$OUT_DIR/test_flux_dock_order_state"
"$OUT_DIR/test_flux_dock_order_state"
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -ffunction-sections -fdata-sections tests/test_flux_dock_persistence.c \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_flux_dock_persistence"
"$OUT_DIR/test_flux_dock_persistence"
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_flux_launcher_search.c -o "$OUT_DIR/test_flux_launcher_search"
"$OUT_DIR/test_flux_launcher_search"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_flux_app_identity.cpp -o "$OUT_DIR/test_flux_app_identity"
"$OUT_DIR/test_flux_app_identity"
"$HOST_PYTHON" tests/test_flux8_application_smoke.py

"$HOST_PYTHON" tests/test_userspace_build_parity.py
"$HOST_PYTHON" tests/test_userspace_overlay.py
"$HOST_PYTHON" tests/test_install_package_path_collisions.py
"$HOST_PYTHON" tests/test_release_version.py
"$HOST_PYTHON" tests/test_driver_mmio_windows.py
RELEASE_VERSION="$(bash scripts/read-version.sh common/version.h)"
grep -Fq "KuroganeOS $RELEASE_VERSION" dist/release-notes.txt
bash tests/test_network_smoke_state.sh
bash tests/test_qemu_input_actions.sh

"$HOST_PYTHON" tests/test_mouse_first_apps.py
"$HOST_PYTHON" tests/test_virtualbox_input_profile.py

# Driver & Device Expansion: keep Intel E1000/E1000e PCI model
# classification deterministic and independent from the generic network stack.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_intel_gbe_model.cpp \
  -o "$OUT_DIR/test_intel_gbe_model"

# Verify the production 82574L teardown order and resource retention on faults.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_e1000e_retirement.cpp kernel/net/network.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_e1000e_retirement"
"$OUT_DIR/test_e1000e_retirement"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_rtl81xx_detection.cpp -o "$OUT_DIR/test_rtl81xx_detection"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_rtl81xx_ring.cpp -o "$OUT_DIR/test_rtl81xx_ring"
"$OUT_DIR/test_rtl81xx_ring"

# Exercise real RTL81xx RX/TX logic with injected MMIO and DMA rings,
# including surprise link loss, queue backpressure and malformed frames.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_rtl81xx_dma_runtime.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_rtl81xx_dma_runtime"
"$OUT_DIR/test_rtl81xx_dma_runtime"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_rtl81xx_pci_start.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_rtl81xx_pci_start"
"$OUT_DIR/test_rtl81xx_pci_start"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_rtl81xx_cleanup.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_rtl81xx_cleanup"
"$OUT_DIR/test_rtl81xx_cleanup"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_rtl81xx_retirement.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_rtl81xx_retirement"
"$OUT_DIR/test_rtl81xx_retirement"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_iron_shield_nic_fallback.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_iron_shield_nic_fallback"
"$OUT_DIR/test_iron_shield_nic_fallback"

# Exercise the identical production selector with explicit experimental
# opt-in; the normal build above proves no unqualified Realtek DMA probing.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -DKUROGANE_EXPERIMENTAL_RTL81XX=1 -ffunction-sections -fdata-sections \
  tests/test_iron_shield_nic_fallback.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_iron_shield_nic_experimental"
"$OUT_DIR/test_iron_shield_nic_experimental"

"$OUT_DIR/test_rtl81xx_detection"
"$OUT_DIR/test_intel_gbe_model"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_hardware_policy.cpp kernel/hardware/policy.cpp \
  -o "$OUT_DIR/test_hardware_policy"
"$OUT_DIR/test_hardware_policy"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_hardware_compatibility.cpp \
  kernel/hardware/policy.cpp kernel/hardware/compatibility.cpp \
  -o "$OUT_DIR/test_hardware_compatibility"
"$OUT_DIR/test_hardware_compatibility"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_cpu_info.cpp kernel/arch/x86_64/cpu.cpp \
  -o "$OUT_DIR/test_cpu_info"
"$OUT_DIR/test_cpu_info"

# Scheduler 2.0 policy core: per-CPU run queues, affinity, priority,
# deterministic round-robin and idle-CPU work stealing.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_scheduler2.cpp kernel/task/scheduler2.cpp \
  -o "$OUT_DIR/test_scheduler2"

# Core Steel synchronization foundation. Ticket locks serialize short global
# kernel critical sections across processors; cli alone cannot do that.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -pthread \
  tests/test_sync_spinlock.cpp \
  -o "$OUT_DIR/test_sync_spinlock"
"$OUT_DIR/test_sync_spinlock"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_job.cpp kernel/task/job.cpp \
  -o "$OUT_DIR/test_job"
"$OUT_DIR/test_job"
"$OUT_DIR/test_scheduler2"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -DKUROGANE_HOST_TEST tests/test_driver_requirement_policy.cpp \
  kernel/drivers/core/device_manager.cpp kernel/drivers/core/driver_manager.cpp \
  -o "$OUT_DIR/test_driver_requirement_policy"
"$OUT_DIR/test_driver_requirement_policy"

# Run the production input queue and pump, including whole-report rejection,
# retained PS/2 events, exact-once retry and 16-bit sequence wrap. The separate
# legacy test.sh entry also runs this regression, but all qualification gates
# using this suite must cover the input contract directly.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -DKUROGANE_HOST_TEST \
  tests/test_input.cpp kernel/input/input.cpp kernel/drivers/mouse_protocol.cpp \
  -o "$OUT_DIR/test_input"
"$OUT_DIR/test_input"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  -Isdk/include \
  tests/test_sdk_abi.cpp \
  -o "$OUT_DIR/test_sdk_abi"

"$OUT_DIR/test_sdk_abi"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_child_termination_policy.cpp -o "$OUT_DIR/test_child_termination_policy"
"$OUT_DIR/test_child_termination_policy"

# Exercise the production Device Model and Driver Manager lifecycle, including
# stale-handle rejection, partial-attach cleanup, fallback and slot reuse.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -DKUROGANE_HOST_TEST \
  tests/test_driver_core.cpp \
  kernel/drivers/core/device_manager.cpp \
  kernel/drivers/core/driver_manager.cpp \
  kernel/drivers/core/runtime_qualification.cpp \
  -o "$OUT_DIR/test_driver_core"

"$OUT_DIR/test_driver_core"

# Exercise the bounded generation-safe hardware interrupt vector allocator.
# Vector 0x80 must remain reserved for the public Ring-3 syscall gate.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_hardware_vectors.cpp \
  kernel/arch/x86_64/hardware_vectors.cpp \
  -pthread \
  -o "$OUT_DIR/test_hardware_vectors"

"$OUT_DIR/test_hardware_vectors"

# Validate the MSI programming transaction against an emulated PCI config
# space: mask, program, enable, quiesce, release barrier and full restoration.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections \
  tests/test_pci_msi.cpp \
  kernel/drivers/pci_msi.cpp \
  kernel/arch/x86_64/hardware_vectors.cpp \
  "${HOST_LINK_FLAGS[@]}" \
  -o "$OUT_DIR/test_pci_msi"

"$OUT_DIR/test_pci_msi"

# Reject truncated MSI/MSI-X layouts before a config-space offset can wrap
# from the end of the legacy 256-byte header back into offset zero.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections \
  tests/test_pci_capability_layout.cpp \
  kernel/drivers/pci.cpp \
  "${HOST_LINK_FLAGS[@]}" \
  -o "$OUT_DIR/test_pci_capability_layout"

# Iron Shield PCI power-management foundation: validate PM capability parsing,
# D0/D1/D2/D3hot transitions, DMA quiesce enforcement and PME W1C safety.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_pci_power.cpp kernel/drivers/pci_power.cpp \
  -o "$OUT_DIR/test_pci_power"
"$OUT_DIR/test_pci_power"

# Shared modern VirtIO PCI discovery used by both net and upcoming block
# drivers. Reject malformed/cyclic vendor capability lists before MMIO mapping.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_virtio_pci_transport.cpp \
  kernel/drivers/virtio/pci_transport.cpp kernel/drivers/pci.cpp \
  -ffunction-sections -fdata-sections "${HOST_LINK_FLAGS[@]}" \
  -o "$OUT_DIR/test_virtio_pci_transport"
"$OUT_DIR/test_virtio_pci_transport"

# VirtIO-blk keeps its 512-byte wire-sector units separate from the generic
# logical block ABI so 4K devices cannot silently address the wrong sectors.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_virtio_block_protocol.cpp kernel/storage/virtio_block_protocol.cpp \
  -o "$OUT_DIR/test_virtio_block_protocol"

# Production block driver ownership and failure cleanup with host DMA/MMIO.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -pthread \
  -ffunction-sections -fdata-sections \
  tests/test_virtio_block_lifecycle.cpp kernel/storage/virtio_block_protocol.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_virtio_block_lifecycle"
"$OUT_DIR/test_virtio_block_lifecycle"
"$OUT_DIR/test_virtio_block_protocol"

"$OUT_DIR/test_pci_capability_layout"

# Exercise reversible BAR sizing with decode disabled, including 32-bit MMIO,
# 64-bit MMIO, 16-bit I/O masks and rejection of a 64-bit BAR's upper half.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections \
  tests/test_pci_bar.cpp \
  kernel/drivers/pci_bar.cpp \
  "${HOST_LINK_FLAGS[@]}" \
  -o "$OUT_DIR/test_pci_bar"

"$OUT_DIR/test_pci_bar"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_nvme_protocol.cpp kernel/storage/nvme_protocol.cpp \
  -o "$OUT_DIR/test_nvme_protocol"
"$OUT_DIR/test_nvme_protocol"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_nvme_retirement.cpp kernel/storage/nvme_protocol.cpp \
  -o "$OUT_DIR/test_nvme_retirement"
timeout 20 "$OUT_DIR/test_nvme_retirement"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_storage_registry.cpp kernel/storage/device_registry.cpp \
  -o "$OUT_DIR/test_storage_registry"
"$OUT_DIR/test_storage_registry"

# Validate bounded MSI-X table/PBA regions and the mask-program-enable / full
# restore transaction without touching privileged host PCI configuration.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections \
  tests/test_pci_msix.cpp \
  kernel/drivers/pci_msix.cpp \
  kernel/drivers/pci_msi.cpp \
  kernel/arch/x86_64/hardware_vectors.cpp \
  "${HOST_LINK_FLAGS[@]}" \
  -o "$OUT_DIR/test_pci_msix"

"$OUT_DIR/test_pci_msix"

# Exercise a whole MSI-X function with multiple independently owned vectors,
# partial allocation rollback, stale group rejection and retryable teardown.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections \
  tests/test_pci_msix_group.cpp \
  kernel/drivers/pci_msix_group.cpp \
  kernel/drivers/pci_msix.cpp \
  kernel/drivers/pci_msi.cpp \
  kernel/arch/x86_64/hardware_vectors.cpp \
  "${HOST_LINK_FLAGS[@]}" \
  -o "$OUT_DIR/test_pci_msix_group"

"$OUT_DIR/test_pci_msix_group"

# Validate fixed-delivery I/O APIC redirection bit packing and decode
# without touching privileged MMIO. Hardware route programming remains in the
# APIC runtime path and is gated separately by real firmware/QEMU evidence.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_io_apic_route.cpp kernel/arch/x86_64/io_apic_route.cpp \
  -o "$OUT_DIR/test_io_apic_route"
"$OUT_DIR/test_io_apic_route"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_io_apic_irq.cpp kernel/arch/x86_64/io_apic_irq.cpp \
  -o "$OUT_DIR/test_io_apic_irq"
"$OUT_DIR/test_io_apic_irq"

# Validate the common ACPI RSDT/XSDT + MADT parser directly.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_acpi.cpp kernel/arch/x86_64/acpi.cpp \
  -o "$OUT_DIR/test_acpi"
"$OUT_DIR/test_acpi"

# Validate FADT reset/control discovery, strict byte-wide RESET_REG handling,
# HW-reduced rejection, bounded _S5_ AML decoding and PM1 composition.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_acpi_power.cpp kernel/arch/x86_64/acpi.cpp \
  kernel/arch/x86_64/acpi_power.cpp \
  -o "$OUT_DIR/test_acpi_power"
"$OUT_DIR/test_acpi_power"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_hpet_table.cpp kernel/arch/x86_64/hpet_table.cpp \
  -o "$OUT_DIR/test_hpet_table"
"$OUT_DIR/test_hpet_table"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_hda_protocol.cpp kernel/drivers/audio/hda_protocol.cpp \
  -o "$OUT_DIR/test_hda_protocol"
"$OUT_DIR/test_hda_protocol"

# Exercise bounded USB configuration-descriptor parsing and HID boot-report
# decoding without hardware. xHCI runtime qualification remains separate.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_usb_protocol.cpp kernel/drivers/usb/protocol.cpp \
  -o "$OUT_DIR/test_usb_protocol"
"$OUT_DIR/test_usb_protocol"

# Class-specific USB2 hub descriptor validation is protocol-only: it does
# not qualify xHCI downstream ports, hub topology or hotplug runtime.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_usb_hub_protocol.cpp -o "$OUT_DIR/test_usb_hub_protocol"
"$OUT_DIR/test_usb_hub_protocol"

# USB2 class control requests and port status/change safety protocol:
# this does not qualify hub attachment or downstream enumeration.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_usb_hub_port.cpp -o "$OUT_DIR/test_usb_hub_port"
"$OUT_DIR/test_usb_hub_port"

# Exact xHCI slot-context routing, root ports and downstream five-tier routes.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_xhci_route.cpp -o "$OUT_DIR/test_xhci_route"
"$OUT_DIR/test_xhci_route"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_usb_hid_report.cpp kernel/drivers/usb/hid_report.cpp \
  -o "$OUT_DIR/test_usb_hid_report"
"$OUT_DIR/test_usb_hid_report"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_usb_mass_storage_protocol.cpp \
  kernel/drivers/usb/mass_storage_protocol.cpp \
  -o "$OUT_DIR/test_usb_mass_storage_protocol"
"$OUT_DIR/test_usb_mass_storage_protocol"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_xhci_bulk.cpp kernel/drivers/usb/xhci_bulk.cpp \
  -o "$OUT_DIR/test_xhci_bulk"
"$OUT_DIR/test_xhci_bulk"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_usb_keyboard.cpp kernel/drivers/usb/protocol.cpp \
  -o "$OUT_DIR/test_usb_keyboard"
"$OUT_DIR/test_usb_keyboard"

# Validate xHCI capability/runtime/doorbell MMIO windows with overflow-safe
# arithmetic before privileged controller access.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_xhci_layout.cpp kernel/drivers/usb/xhci_layout.cpp \
  -o "$OUT_DIR/test_xhci_layout"
"$OUT_DIR/test_xhci_layout"

# Execute the production port scanner, including MaxPorts=255 and no device,
# without initializing hardware. Catch an accidental unbounded scan explicitly.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_xhci_ports.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_xhci_ports"
timeout 10 "$OUT_DIR/test_xhci_ports"

# Exercise cycle-bit transitions and stale-event rejection in production rings.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_xhci_rings.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_xhci_rings"
timeout 10 "$OUT_DIR/test_xhci_rings"

# Reject unrelated/duplicate transfer completions before touching report DMA.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_xhci_completions.cpp \
  kernel/drivers/usb/protocol.cpp \
  kernel/drivers/usb/hid_report.cpp \
  kernel/drivers/usb/mass_storage_protocol.cpp \
  kernel/drivers/usb/xhci_bulk.cpp \
  kernel/drivers/core/device_manager.cpp \
  kernel/storage/device_registry.cpp \
  kernel/storage/scratch_test.cpp kernel/core/system_metrics.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_xhci_completions"
timeout 10 "$OUT_DIR/test_xhci_completions"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_usb_hub_ganged_power.cpp -o "$OUT_DIR/test_usb_hub_ganged_power"
"$OUT_DIR/test_usb_hub_ganged_power"
python3 tests/test_xhci_retirement_injector.py
python3 tests/test_usb_hub_power_injector.py
python3 tests/test_rtl8168_physical_injector.py
python3 tests/test_usb_hotplug_qmp.py

# Fault-inject the production cleanup path: no DMA release before halt,
# retained ownership on failure, exact-once retry and child-slot rollback.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections tests/test_xhci_cleanup.cpp \
  kernel/input/input.cpp \
  kernel/drivers/core/device_manager.cpp \
  kernel/storage/device_registry.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_xhci_cleanup"
timeout 10 "$OUT_DIR/test_xhci_cleanup"

# Exercise production PCI word writes and VirtIO resource failure paths.
for test in test_pci_word_write test_virtio_net_cleanup; do
  source_files=("tests/$test.cpp")
  if [[ "$test" == test_virtio_net_cleanup ]]; then
    source_files+=(kernel/drivers/virtio/pci_transport.cpp kernel/net/network.cpp)
  fi
  "$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
    -ffunction-sections -fdata-sections "${source_files[@]}" \
    "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/$test"
  "$OUT_DIR/$test"
done

# Native pointer overlay and Modern rounded raster geometry: freestanding
# pure helpers compiled with warnings-as-errors and UBSan in scoped CI.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_flux_cursor_overlay.cpp -o "$OUT_DIR/test_flux_cursor_overlay"
"$OUT_DIR/test_flux_cursor_overlay"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_flux_rounded_geometry.cpp -o "$OUT_DIR/test_flux_rounded_geometry"
"$OUT_DIR/test_flux_rounded_geometry"

python3 tests/test_flux8_application_smoke.py
python3 tests/test_flux_app_catalog_sources.py
python3 tests/test_flux8_virtualbox_runner.py
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_console_fallback_policy.cpp -o "$OUT_DIR/test_console_fallback_policy"
"$OUT_DIR/test_console_fallback_policy"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_flux_session_owner_policy.cpp -o "$OUT_DIR/test_flux_session_owner_policy"
"$OUT_DIR/test_flux_session_owner_policy"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_flux_label_fitting.cpp -o "$OUT_DIR/test_flux_label_fitting"
"$OUT_DIR/test_flux_label_fitting"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_package_vfs.cpp kernel/install/package_vfs.cpp \
  kernel/install/package.cpp kernel/fs/vfs.cpp kernel/libk/crc.cpp \
  -o "$OUT_DIR/test_package_vfs"
"$OUT_DIR/test_package_vfs"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_flux_app_catalog.c -o "$OUT_DIR/test_flux_app_catalog_c"
"$OUT_DIR/test_flux_app_catalog_c"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -x c++ tests/test_flux_app_catalog.c -o "$OUT_DIR/test_flux_app_catalog_cpp"
"$OUT_DIR/test_flux_app_catalog_cpp"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_flux_app_lifecycle.c \
  -o "$OUT_DIR/test_flux_app_lifecycle"
"$OUT_DIR/test_flux_app_lifecycle"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_flux_app_lifecycle.c \
  -o "$OUT_DIR/test_flux_app_lifecycle_cpp"
"$OUT_DIR/test_flux_app_lifecycle_cpp"

# Test the real per-process Ring-3 UI event queue and overload policy.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_ui_event_queue.cpp \
  -o "$OUT_DIR/test_ui_event_queue"

"$OUT_DIR/test_ui_event_queue"

# Verify Files Explorer page bounds and merged signed USB wheel deltas.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" \
  -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_files_wheel_paging.c -o "$OUT_DIR/test_files_wheel_paging"
"$OUT_DIR/test_files_wheel_paging"

# The native Terminal must complete real shell words and keep wheel/PageUp
# scrollback within its bounded history window (including extreme deltas).
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_terminal_command_completion.c \
  -o "$OUT_DIR/test_terminal_command_completion"
"$OUT_DIR/test_terminal_command_completion"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -x c++ tests/test_terminal_command_completion.c \
  -o "$OUT_DIR/test_terminal_command_completion_cpp"
"$OUT_DIR/test_terminal_command_completion_cpp"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_terminal_vfs_commands.c \
  -o "$OUT_DIR/test_terminal_vfs_commands"
"$OUT_DIR/test_terminal_vfs_commands"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_terminal_vfs_commands.c \
  -o "$OUT_DIR/test_terminal_vfs_commands_cpp"
"$OUT_DIR/test_terminal_vfs_commands_cpp"

# Exercise production Flux 8 palette contracts in hosted C and C++.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_flux_theme_palette.c \
  -o "$OUT_DIR/test_flux_theme_palette"
"$OUT_DIR/test_flux_theme_palette"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_flux_theme_palette.c \
  -o "$OUT_DIR/test_flux_theme_palette_cpp"
"$OUT_DIR/test_flux_theme_palette_cpp"

# Native key events must preserve Ctrl modifiers; ASCII control characters
# must never be mistaken for physical C/V/A/X key codes.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_ui_keyboard_shortcuts.c \
  -o "$OUT_DIR/test_ui_keyboard_shortcuts"
"$OUT_DIR/test_ui_keyboard_shortcuts"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_ui_keyboard_shortcuts.c \
  -o "$OUT_DIR/test_ui_keyboard_shortcuts_cpp"
"$OUT_DIR/test_ui_keyboard_shortcuts_cpp"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_flux_files_keyboard.c \
  -o "$OUT_DIR/test_flux_files_keyboard"
"$OUT_DIR/test_flux_files_keyboard"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_flux_files_keyboard.c \
  -o "$OUT_DIR/test_flux_files_keyboard_cpp"
"$OUT_DIR/test_flux_files_keyboard_cpp"

"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_flux_files_filter.c \
  -o "$OUT_DIR/test_flux_files_filter"
"$OUT_DIR/test_flux_files_filter"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_flux_files_filter.c \
  -o "$OUT_DIR/test_flux_files_filter_cpp"
"$OUT_DIR/test_flux_files_filter_cpp"

# Files Back/Forward must retain bounded path/filter history, prune forward
# branches only on a successful visit, and behave identically in C/C++.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_flux_files_history.c \
  -o "$OUT_DIR/test_flux_files_history"
"$OUT_DIR/test_flux_files_history"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -x c++ tests/test_flux_files_history.c \
  -o "$OUT_DIR/test_flux_files_history_cpp"
"$OUT_DIR/test_flux_files_history_cpp"

# Only an explicit New Folder confirmation may request a Ring-3 mkdir;
# reject traversal and unsafe names before building a VFS path.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_flux_files_folder_creation.c \
  -o "$OUT_DIR/test_flux_files_folder_creation"
"$OUT_DIR/test_flux_files_folder_creation"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_flux_files_folder_creation.c \
  -o "$OUT_DIR/test_flux_files_folder_creation_cpp"
"$OUT_DIR/test_flux_files_folder_creation_cpp"

# Explicit file/folder rename must reject mount/device entries and unsafe
# path segments before the VFS syscall. Verify identical C and C++ policies.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_flux_files_rename.c \
  -o "$OUT_DIR/test_flux_files_rename"
"$OUT_DIR/test_flux_files_rename"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_flux_files_rename.c \
  -o "$OUT_DIR/test_flux_files_rename_cpp"
"$OUT_DIR/test_flux_files_rename_cpp"

# Settings can now be traversed without a pointer, including focus reveal
# for controls outside the native scene viewport.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_flux_settings_navigation.c \
  -o "$OUT_DIR/test_flux_settings_navigation"
"$OUT_DIR/test_flux_settings_navigation"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_flux_settings_navigation.c \
  -o "$OUT_DIR/test_flux_settings_navigation_cpp"
"$OUT_DIR/test_flux_settings_navigation_cpp"

# Flux 8 responsive geometry: compile the actual SDK placement contract
# in both freestanding-compatible C and C++ and test overflow and small GOP.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_display_layout.c \
  -o "$OUT_DIR/test_display_layout"
"$OUT_DIR/test_display_layout"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_display_layout.c \
  -o "$OUT_DIR/test_display_layout_cpp"
"$OUT_DIR/test_display_layout_cpp"

# Exercise production libui row geometry and pointer hit-testing.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" \
  -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror "${HOST_FREESTANDING_FLAGS[@]}" \
  -DKUROGANE_HOST_TEST -Isdk/include \
  tests/test_libui_pointer.c sdk/src/libui.c \
  -o "$OUT_DIR/test_libui_pointer"

"$OUT_DIR/test_libui_pointer"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  -Isdk/include \
  tests/test_graphics_runtime.cpp \
  -o "$OUT_DIR/test_graphics_runtime"

"$OUT_DIR/test_graphics_runtime"

# Exercise the real framebuffer backbuffer with a bounded outer damage mask.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_framebuffer_damage.cpp \
  kernel/drivers/framebuffer.cpp \
  -o "$OUT_DIR/test_framebuffer_damage"

"$OUT_DIR/test_framebuffer_damage"

# Exercise the licensed grayscale text atlas, UTF-8 glyph lookup and supported
# text scale/weight paths through the production framebuffer renderer.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wundef \
  -Werror=undef -Werror=return-type \
  tests/test_framebuffer_text.cpp \
  kernel/drivers/framebuffer.cpp \
  -o "$OUT_DIR/test_framebuffer_text"

"$OUT_DIR/test_framebuffer_text"

# Verify native app-tile icon geometry scales with the persisted UI scale.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wundef \
  -Werror=undef -Werror=return-type -Isdk/include \
  tests/test_ui_hidpi.cpp kernel/drivers/framebuffer.cpp kernel/ui/ui.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_ui_hidpi"

"$OUT_DIR/test_ui_hidpi"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  tests/test_vfs_process_paths.cpp \
  kernel/fs/vfs.cpp \
  -o "$OUT_DIR/test_vfs_process_paths"

"$OUT_DIR/test_vfs_process_paths"

# Keep malformed process-local descriptors distinct from generation-safe stale
# file handles before either result reaches the public Ring-3 status ABI.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_file_handle.cpp \
  -o "$OUT_DIR/test_file_handle"

"$OUT_DIR/test_file_handle"

# Exercise KuroFS v1 metadata persistence through the production block-device ABI.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_allocator.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_allocator"

"$OUT_DIR/test_kurofs_allocator"

# Exercise durable KuroFS extent contents and generation-safe inode publication.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_data.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_data"

"$OUT_DIR/test_kurofs_data"

# Exercise CRC-protected KuroFS directory persistence and copy-on-grow.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_directory.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_directory"

"$OUT_DIR/test_kurofs_directory"

# Interrupt every persistent write/flush phase of cross-directory moves and
# require remount recovery to expose exactly the old or the new namespace.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_move_recovery.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_move_recovery"

"$OUT_DIR/test_kurofs_move_recovery"

# Refuse live inode overlap, free-block ownership, stale directory identities
# and unsupported inode/link metadata before a KuroFS mount is exposed.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_consistency.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_consistency"

"$OUT_DIR/test_kurofs_consistency"

# Persist and normalize explicit pending/live/orphan/tombstoned inode states.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_ownership.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_ownership"

"$OUT_DIR/test_kurofs_ownership"

# Tombstone only explicit reclaimable orphans before releasing their extents,
# and remount every interrupted write/flush outcome to prove safe recovery.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_orphan_recovery.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_orphan_recovery"

"$OUT_DIR/test_kurofs_orphan_recovery"

# Interrupt every write and flush in regular-file COW replacement and require
# remount to expose one complete old-or-new payload with valid ownership.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_write_recovery.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_write_recovery"

"$OUT_DIR/test_kurofs_write_recovery"

# Interrupt inode reservation and every namespace-publication phase of create;
# remount must expose either no name plus an orphan or one live child.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_create_recovery.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_create_recovery"

"$OUT_DIR/test_kurofs_create_recovery"

# Bind an explicitly formatted raw KuroFS disk through the production adapter
# without ever formatting unknown media implicitly.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_volume.cpp \
  kernel/fs/kurofs_volume.cpp \
  kernel/fs/kurofs_vfs.cpp \
  kernel/fs/kurofs.cpp \
  -o "$OUT_DIR/test_kurofs_volume"

"$OUT_DIR/test_kurofs_volume"

# Exercise KuroFS through the production VFS routing/open/read/readdir API.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_kurofs_vfs.cpp \
  kernel/fs/kurofs_vfs.cpp \
  kernel/fs/kurofs.cpp \
  kernel/fs/vfs.cpp \
  -o "$OUT_DIR/test_kurofs_vfs"

"$OUT_DIR/test_kurofs_vfs"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  tests/test_ipc.cpp \
  kernel/ipc/channel.cpp \
  -o "$OUT_DIR/test_ipc"

"$OUT_DIR/test_ipc"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  tests/test_shared_memory.cpp \
  kernel/ipc/shared_memory.cpp \
  kernel/memory/physical_memory.cpp \
  -o "$OUT_DIR/test_shared_memory"

"$OUT_DIR/test_shared_memory"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  tests/test_event.cpp \
  kernel/ipc/event.cpp \
  -o "$OUT_DIR/test_event"

"$OUT_DIR/test_event"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  -DKUROGANE_HOST_TEST -ffunction-sections -fdata-sections \
  tests/test_socket.cpp \
  kernel/net/socket.cpp \
  kernel/net/tcp_client.cpp \
  "${HOST_LINK_FLAGS[@]}" \
  -o "$OUT_DIR/test_socket"

"$OUT_DIR/test_socket"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_dns_protocol.cpp \
  kernel/net/protocols.cpp \
  kernel/net/network.cpp \
  -o "$OUT_DIR/test_dns_protocol"

"$OUT_DIR/test_dns_protocol"

"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  -DKUROGANE_HOST_TEST \
  tests/test_diagnostic_event_ring.cpp \
  kernel/diagnostics/event_ring.cpp \
  -o "$OUT_DIR/test_diagnostic_event_ring"

"$OUT_DIR/test_diagnostic_event_ring"

# Link real production Flux palette/style state transitions under the
# linker GC, without bringing up a framebuffer in the host process.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections -Isdk/include \
  tests/test_flux_ui_state.cpp kernel/ui/ui.cpp \
  "${HOST_LINK_FLAGS[@]}" -o "$OUT_DIR/test_flux_ui_state"
"$OUT_DIR/test_flux_ui_state"

# Wallpaper IDs and Ring-3 query/set packet layout must remain compatible
# across C11 and C++17, including a safe fallback for invalid persisted IDs.
"$HOST_CC" "${HOST_ARCH_FLAGS[@]}" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_flux_background.c -o "$OUT_DIR/test_flux_background"
"$OUT_DIR/test_flux_background"
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include -x c++ tests/test_flux_background.c \
  -o "$OUT_DIR/test_flux_background_cpp"
"$OUT_DIR/test_flux_background_cpp"

# Draw all three actual native wallpapers at 1024x720 and distinguish their
# pixels, not merely their persisted IDs. No QEMU/GOP hardware is required.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -Isdk/include tests/test_flux_wallpaper_render.cpp \
  kernel/ui/ui.cpp kernel/drivers/framebuffer.cpp \
  -o "$OUT_DIR/test_flux_wallpaper_render"
"$OUT_DIR/test_flux_wallpaper_render"

# System activity is sampled on a fixed shared interval. Home and Forge
# Control must not consume counters from each other's independent reads.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  tests/test_system_metrics_sampling.cpp kernel/core/system_metrics.cpp \
  -o "$OUT_DIR/test_system_metrics_sampling"
"$OUT_DIR/test_system_metrics_sampling"

# Exercise the production Flux Window Core, including retained surface
# ownership and generation-safe cleanup, without framebuffer hardware.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror \
  -DKUROGANE_HOST_TEST \
  tests/test_window_manager.cpp \
  kernel/ui/window_manager.cpp \
  -o "$OUT_DIR/test_window_manager"

"$OUT_DIR/test_window_manager"

# Exercise the production TCP client with a deterministic fake wire. This
# protects stream reassembly and the SND.UNA/SND.NXT retransmission contract
# without relying on host sockets or libc networking.
"$HOST_CXX" "${HOST_ARCH_FLAGS[@]}" \
  -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  -DKUROGANE_HOST_TEST \
  tests/test_tcp_client.cpp \
  kernel/net/tcp_client.cpp \
  -o "$OUT_DIR/test_tcp_client"

"$OUT_DIR/test_tcp_client"

# Verify that every application manifest has a deterministic, unique physical
# installer path that satisfies the kernel installer's FAT 8.3 contract.
"$HOST_PYTHON" tests/test_install_package_paths.py --root "$ROOT_DIR"
"$HOST_PYTHON" tests/test_install_package_builder.py

# Keep the pinned TLS client source set freestanding and host-libc independent.
# This is compile-only by design; runtime HTTPS qualification happens after the
# Kurogane TCP BIO, entropy and trust-store pieces are wired together.
bash ./scripts/probe-mbedtls-freestanding.sh

# Exercise production HTTPS request construction/read loop with scripted TLS I/O.
HOST_CXX="$HOST_CXX" HOST_TEST_DIR="$OUT_DIR" bash scripts/test-tls-http.sh


# The project-generator integration test consumes the real SDK sysroot rather
# than an ad-hoc header copy. Building it here also validates that public ABI
# header changes still compile into crt0/libc/libkurogane/libui and desktop ELFs.
bash ./scripts/build-sdk.sh

sdk_project_cxx="${KUROGANE_CXX:-}"
if [[ -z "$sdk_project_cxx" ]]; then
  if command -v x86_64-elf-g++ >/dev/null 2>&1; then
    sdk_project_cxx=x86_64-elf-g++
  else
    sdk_project_cxx="${CXX:-g++}"
  fi
fi

"$HOST_PYTHON" tests/test_sdk_project_generator.py \
  --root "$ROOT_DIR" \
  --cxx "$sdk_project_cxx"

echo "[host-tests] PASS"
