#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/qualification/network-smoke-state.sh"

usage() {
    echo "usage: ./scripts/smoke-uefi-iso-qemu.sh MEDIA [--disk] [--persistent-disk] [--flux-lifecycle] [--flux-settings-write] [--flux-dock-order] [--flux-geometry-verify X,Y,W,H] [--accel tcg|kvm] [--cpu-model MODEL] [--smp CPUS] [--timeout SECONDS] [--nic none|e1000|e1000e|pcnet|virtio] [--virtio-vectors 0..2048] [--log-dir DIR] [--audio none|ac97|hda|ac97-fallback] [--dual-display] [--nvme|--nvme-legacy-tag|--nvme-4k] [--virtio-block] [--no-ps2] [--usb-controller] [--usb-keyboard] [--usb-keyboard-failover MARKER first|second] [--usb-keyboard-split-chords] [--usb-mouse] [--usb-tablet] [--usb-storage|--usb-storage-legacy-tag|--usb-storage-large] [--usb-root-hub] [--usb-hub-storage] [--usb-hub-two-storage] [--usb-hub-power] [--usb-hub-unsupported] [--usb-hotplug] [--usb-late-attach] [--require-network] [--require-tls] [--send-key-after-marker TEXT KEY] [--send-key-after-marker-count TEXT COUNT KEY ...] [--click-after-marker TEXT X Y ...] [--click-after-marker-count TEXT COUNT X Y ...] [--wheel-after-marker TEXT X Y up|down ...] [--screendump-after-marker TEXT OUTPUT.ppm] [--screendump-display-after-marker TEXT DEVICE OUTPUT.ppm] [--require-marker TEXT ...] [--require-marker-count TEXT COUNT ...]" >&2
    exit 2
}

media=""
media_kind="iso"
persistent_disk=false
accel_model="tcg"
cpu_model_override=""
smp_cpus=1
timeout_seconds=60
nic_model="none"
virtio_vectors=""
log_dir=""
audio_model="none"
dual_display=false
nvme_fixture=""
virtio_block=false
no_ps2=false
usb_keyboard=false
split_keyboards=false
remove_keyboard_marker=""
remove_keyboard_port=""
usb_mouse=false
usb_tablet=false
usb_storage=false
usb_storage_legacy=false
usb_storage_large=false
usb_controller=false
usb_hotplug=false
usb_root_hub=false
usb_hub_storage=false
usb_hub_two_storage=false
usb_hub_power=false
usb_hub_unsupported=false
usb_hotplug_phase=0
usb_hotplug_cycles=0
require_network=false
require_tls=false
flux_settings_write=false
flux_dock_order=false
flux_geometry_verify=""
flux_settings_session=false
flux_lifecycle=false
flux_lifecycle_done=false
send_key_after_marker=""
send_key_name=""
send_key_sent=false
send_key_count_markers=()
send_key_count_targets=()
send_key_count_names=()
send_key_count_sent=()
click_markers=()
click_x=()
click_y=()
click_sent=()
click_count_markers=()
click_count_targets=()
click_count_x=()
click_count_y=()
click_count_sent=()
wheel_markers=()
wheel_x=()
wheel_y=()
wheel_direction=()
wheel_sent=()
screendump_markers=()
screendump_paths=()
screendump_devices=()
screendump_sent=()
require_markers=()
require_marker_count_markers=()
require_marker_count_targets=()
while (($#)); do
    case "$1" in
        --disk) media_kind="disk"; shift ;;
        --persistent-disk) persistent_disk=true; shift ;;
        --accel) [[ $# -ge 2 ]] || usage; accel_model="$2"; shift 2 ;;
        --cpu-model) [[ $# -ge 2 && -n "$2" ]] || usage; cpu_model_override="$2"; shift 2 ;;
        --smp) [[ $# -ge 2 ]] || usage; smp_cpus="$2"; shift 2 ;;
        --timeout) [[ $# -ge 2 ]] || usage; timeout_seconds="$2"; shift 2 ;;
        --nic) [[ $# -ge 2 ]] || usage; nic_model="$2"; shift 2 ;;
        --virtio-vectors) [[ $# -ge 2 && -n "$2" ]] || usage; virtio_vectors="$2"; shift 2 ;;
        --log-dir) [[ $# -ge 2 && -n "$2" ]] || usage; log_dir="$2"; shift 2 ;;
        --audio) [[ $# -ge 2 ]] || usage; audio_model="$2"; shift 2 ;;
        --dual-display) dual_display=true; shift ;;
        --nvme) nvme_fixture=scratch; shift ;;
        --nvme-legacy-tag) nvme_fixture=legacy-tag; shift ;;
        --nvme-4k) nvme_fixture=4k; shift ;;
        --virtio-block) virtio_block=true; shift ;;
        --no-ps2) no_ps2=true; shift ;;
        --usb-controller) usb_controller=true; shift ;;
        --usb-keyboard) usb_controller=true; usb_keyboard=true; shift ;;
        --usb-keyboard-split-chords)
            usb_controller=true; usb_keyboard=true; no_ps2=true; split_keyboards=true; dual_display=true; shift ;;
        --usb-keyboard-failover)
            [[ $# -ge 3 && -n "$2" && "$3" =~ ^(first|second)$ ]] || usage
            usb_controller=true; usb_keyboard=true; no_ps2=true
            remove_keyboard_marker="$2"; remove_keyboard_port="$3"; shift 3 ;;
        --usb-mouse) usb_controller=true; usb_mouse=true; shift ;;
        --usb-tablet) usb_controller=true; usb_tablet=true; shift ;;
        --usb-storage) usb_controller=true; usb_storage=true; shift ;;
        --usb-storage-large) usb_controller=true; usb_storage=true; usb_storage_large=true; shift ;;
        --usb-storage-legacy-tag) usb_controller=true; usb_storage=true; usb_storage_legacy=true; shift ;;
        --usb-hotplug) usb_controller=true; usb_keyboard=true; usb_hotplug=true; shift ;;
        --usb-root-hub) usb_controller=true; usb_root_hub=true; shift ;;
        --usb-hub-storage) usb_controller=true; usb_root_hub=true; usb_storage=true; usb_hub_storage=true; shift ;;
        --usb-hub-two-storage) usb_controller=true; usb_root_hub=true; usb_storage=true; usb_hub_storage=true; usb_hub_two_storage=true; shift ;;
        --usb-hub-power) usb_controller=true; usb_root_hub=true; usb_storage=true; usb_hub_storage=true; usb_hub_power=true; shift ;;
        --usb-hub-unsupported) usb_controller=true; usb_root_hub=true; usb_storage=true; usb_hub_storage=true; usb_hub_unsupported=true; shift ;;
        --usb-late-attach) usb_controller=true; usb_keyboard=false; usb_hotplug=true; usb_hotplug_phase=-2; shift ;;
        --require-network) require_network=true; shift ;;
        --require-tls) require_tls=true; require_network=true; shift ;;
        --flux-lifecycle) flux_lifecycle=true; shift ;;
        --flux-settings-write) flux_settings_write=true; shift ;;
        --flux-dock-order) flux_dock_order=true; shift ;;
        --flux-geometry-verify)
            [[ $# -ge 2 && "$2" =~ ^[0-9]+,[0-9]+,[0-9]+,[0-9]+$ ]] || usage
            flux_geometry_verify="$2"; shift 2 ;;
        --flux-settings-session) flux_settings_session=true; shift ;;
        --send-key-after-marker)
            [[ $# -ge 3 && -n "$2" && -n "$3" ]] || usage
            [[ -z "$send_key_after_marker" ]] || { echo "only one --send-key-after-marker is supported" >&2; exit 2; }
            send_key_after_marker="$2"
            send_key_name="$3"
            shift 3
            ;;
        --send-key-after-marker-count)
            [[ $# -ge 4 && -n "$2" && "$3" =~ ^[1-9][0-9]*$ && -n "$4" ]] || usage
            send_key_count_markers+=("$2")
            send_key_count_targets+=("$3")
            send_key_count_names+=("$4")
            send_key_count_sent+=(false)
            shift 4
            ;;
        --click-after-marker)
            [[ $# -ge 4 && -n "$2" && "$3" =~ ^[0-9]+$ && "$4" =~ ^[0-9]+$ ]] || usage
            click_markers+=("$2")
            click_x+=("$3")
            click_y+=("$4")
            click_sent+=(false)
            shift 4
            ;;
        --click-after-marker-count)
            [[ $# -ge 5 && -n "$2" && "$3" =~ ^[1-9][0-9]*$ && "$4" =~ ^[0-9]+$ && "$5" =~ ^[0-9]+$ ]] || usage
            click_count_markers+=("$2")
            click_count_targets+=("$3")
            click_count_x+=("$4")
            click_count_y+=("$5")
            click_count_sent+=(false)
            shift 5
            ;;
        --wheel-after-marker)
            [[ $# -ge 5 && -n "$2" && "$3" =~ ^[0-9]+$ &&
               "$4" =~ ^[0-9]+$ && "$5" =~ ^(up|down)$ ]] || usage
            wheel_markers+=("$2")
            wheel_x+=("$3")
            wheel_y+=("$4")
            wheel_direction+=("$5")
            wheel_sent+=(false)
            shift 5
            ;;
        --screendump-after-marker|--screendump-display-after-marker)
            [[ $# -ge 3 && -n "$2" ]] || usage
            screendump_markers+=("$2")
            if [[ "$1" == --screendump-display-after-marker ]]; then
                [[ $# -ge 4 && -n "$3" ]] || usage
                screendump_devices+=("$3")
                shift
            else
                screendump_devices+=("")
            fi
            [[ "$3" == *.ppm ]] || usage
            screendump_paths+=("$3")
            screendump_sent+=(false)
            shift 3
            ;;
        --require-marker) [[ $# -ge 2 && -n "$2" ]] || usage; require_markers+=("$2"); shift 2 ;;
        --require-marker-count)
            [[ $# -ge 3 && -n "$2" && "$3" =~ ^[1-9][0-9]*$ ]] || usage
            require_marker_count_markers+=("$2")
            require_marker_count_targets+=("$3")
            shift 3
            ;;
        -h|--help) usage ;;
        -*) usage ;;
        *) [[ -z "$media" ]] || usage; media="$1"; shift ;;
    esac
done
[[ -n "$media" ]] || usage
if $flux_settings_write && { ! $flux_lifecycle || [[ "$media_kind" != disk ]]; }; then
    echo "--flux-settings-write requires --flux-lifecycle --disk and a writable root" >&2
    exit 2
fi
if $flux_dock_order && { ! $flux_lifecycle || ! $flux_settings_write || [[ "$media_kind" != disk ]]; }; then
    echo "--flux-dock-order requires --flux-lifecycle --flux-settings-write --disk" >&2
    exit 2
fi
if [[ -n "$flux_geometry_verify" ]] && {
    ! $flux_lifecycle || [[ "$media_kind" != disk ]] ||
    $flux_settings_write || $flux_dock_order || $flux_settings_session; }; then
    echo "--flux-geometry-verify requires installed --disk --flux-lifecycle without other settings modes" >&2
    exit 2
fi
if $flux_settings_session && { ! $flux_lifecycle || [[ "$media_kind" != iso ]]; }; then
    echo "--flux-settings-session requires --flux-lifecycle and a Live ISO" >&2
    exit 2
fi
if $flux_lifecycle; then
    if ! $usb_keyboard || ! $usb_tablet || [[ -z "$log_dir" ]]; then
        echo "--flux-lifecycle requires --usb-keyboard --usb-tablet --log-dir" >&2
        exit 2
    fi
    require_markers+=('[SESSION] flux_home_first_frame: PASS')
fi
if $usb_storage_large; then
    if $usb_storage_legacy || $usb_hub_storage; then
        echo "--usb-storage-large needs a dedicated direct USB disk" >&2; exit 2
    fi
    command -v qemu-img >/dev/null || { echo "qemu-img is required for the large USB disk" >&2; exit 1; }
fi
if $usb_storage_legacy && $usb_hub_storage; then
    echo "--usb-storage-legacy-tag requires a directly attached USB disk" >&2
    exit 2
fi
if $persistent_disk && [[ "$media_kind" != "disk" ]]; then
    echo "--persistent-disk requires --disk" >&2
    exit 2
fi
[[ "$smp_cpus" =~ ^[1-9][0-9]*$ ]] && ((smp_cpus <= 64)) || {
    echo "invalid SMP CPU count (expected 1..64)" >&2; exit 2; }
[[ "$timeout_seconds" =~ ^[0-9]+$ ]] && ((timeout_seconds >= 10 && timeout_seconds <= 240)) || {
    echo "invalid timeout" >&2; exit 2; }
case "$nic_model" in
    none|e1000|e1000e|pcnet|virtio) ;;
    *) echo "invalid NIC model: $nic_model" >&2; usage ;;
esac
case "$accel_model" in
    tcg) cpu_model="max" ;;
    kvm)
        [[ -c /dev/kvm && -r /dev/kvm && -w /dev/kvm ]] || {
            echo "--accel kvm requires read/write access to /dev/kvm" >&2
            exit 1
        }
        cpu_model="host"
        ;;
    *) echo "invalid accelerator: $accel_model" >&2; usage ;;
esac
if [[ -n "$cpu_model_override" ]]; then
    [[ "$cpu_model_override" =~ ^[A-Za-z0-9_.=,+:-]+$ ]] || {
        echo "invalid CPU model string: $cpu_model_override" >&2
        exit 2
    }
    cpu_model="$cpu_model_override"
fi
case "$audio_model" in
    none|ac97|hda|ac97-fallback) ;;
    *) echo "invalid audio model: $audio_model" >&2; usage ;;
esac
send_key_pattern='^[A-Za-z0-9_-]+(\+[A-Za-z0-9_-]+)*$'
if [[ -n "$send_key_name" && ! "$send_key_name" =~ $send_key_pattern ]]; then
    echo "invalid QEMU sendkey name: $send_key_name" >&2
    exit 2
fi
for key in "${send_key_count_names[@]}"; do
    if [[ ! "$key" =~ $send_key_pattern ]]; then
        echo "invalid QEMU sendkey name: $key" >&2
        exit 2
    fi
done
for index in "${!click_markers[@]}"; do
    if (( click_x[index] > 4095 || click_y[index] > 4095 )); then
        echo "invalid QEMU click coordinate: ${click_x[$index]},${click_y[$index]}" >&2
        exit 2
    fi
done
for index in "${!click_count_markers[@]}"; do
    if (( click_count_x[index] > 4095 || click_count_y[index] > 4095 )); then
        echo "invalid QEMU click coordinate: ${click_count_x[$index]},${click_count_y[$index]}" >&2
        exit 2
    fi
done
for index in "${!wheel_markers[@]}"; do
    if (( wheel_x[index] > 4095 || wheel_y[index] > 4095 )); then
        echo "invalid QEMU wheel coordinate: ${wheel_x[$index]},${wheel_y[$index]}" >&2
        exit 2
    fi
done
for screenshot in "${screendump_paths[@]}"; do
    if [[ -e "$screenshot" ]]; then
        echo "refusing to overwrite screenshot: $screenshot" >&2
        exit 1
    fi
done
if $require_network && [[ "$nic_model" == "none" ]]; then
    echo "--require-network/--require-tls needs --nic e1000, e1000e, pcnet or virtio" >&2
    exit 2
fi
if [[ -n "$virtio_vectors" ]]; then
    if [[ "$nic_model" != virtio || ! "$virtio_vectors" =~ ^(0|[1-9][0-9]{0,3})$ ]] ||
       ((virtio_vectors > 2048)); then
        echo "--virtio-vectors requires --nic virtio and a count from 0 to 2048" >&2
        exit 2
    fi
fi
command -v qemu-system-x86_64 >/dev/null 2>&1 || {
    echo "qemu-system-x86_64 is required" >&2; exit 1; }
media="$(cd "$(dirname "$media")" && pwd)/$(basename "$media")"
[[ -f "$media" && -s "$media" ]] || { echo "media missing or empty: $media" >&2; exit 1; }
if [[ -n "$log_dir" ]]; then
    mkdir -p -- "$log_dir"
    log_dir="$(cd "$log_dir" && pwd)"
fi

tmp="$(mktemp -d "${TMPDIR:-/tmp}/kurogane-uefi-smoke.XXXXXX")"
serial="$tmp/serial.log"
qemu_log="$tmp/qemu.log"
monitor="$tmp/qemu-monitor.sock"
qmp="$tmp/qemu-qmp.sock"
pid=""
scratch_images=()
scratch_sums=()
scratch_evidence=()
record_scratch_image() {
    local digest
    digest="$(sha256sum "$1")"
    scratch_images+=("$1")
    scratch_sums+=("${digest%% *}")
    scratch_evidence+=("$2")
}
cleanup() {
    local result=$?
    trap - EXIT INT TERM
    if [[ -n "$pid" ]] && kill -0 "$pid" >/dev/null 2>&1; then
        kill "$pid" >/dev/null 2>&1 || true
        wait "$pid" >/dev/null 2>&1 || true
    fi
    if $usb_storage_large && [[ -f "$tmp/usb-overlay.qcow2" ]]; then
        if ! qemu-img compare -q -f qcow2 -F raw "$tmp/usb-overlay.qcow2" "$tmp/usb-storage.img"; then
            echo "[uefi-qemu] large USB disk differs from its original contents" >&2
            result=1
        fi
        if [[ -n "$log_dir" && -f "$tmp/usb-scsi.log" ]]; then
            cp -- "$tmp/usb-scsi.log" "$log_dir/" || result=1
        fi
    fi
    for index in "${!scratch_images[@]}"; do
        local final_sha="" evidence="${scratch_evidence[$index]}"
        if final_sha="$(sha256sum "${scratch_images[$index]}")"; then
            final_sha="${final_sha%% *}"
        fi
        if [[ -n "$log_dir" ]]; then
            printf 'before %s\nafter  %s\n' "${scratch_sums[$index]}" "$final_sha" \
                > "$log_dir/$evidence" || result=1
        fi
        if [[ "$final_sha" != "${scratch_sums[$index]}" ]]; then
            echo "[uefi-qemu] ${scratch_images[$index]##*/} changed after the guest stopped" >&2
            result=1
        fi
    done
    if [[ -n "$log_dir" ]]; then
        for log in "$serial" "$qemu_log"; do
            if [[ -f "$log" ]]; then
                cp -- "$log" "$log_dir/" || result=1
            fi
        done
    fi
    rm -rf -- "$tmp"
    exit "$result"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

marker_occurrences() {
    local marker="$1"
    local count
    count="$(grep -F -c -- "$marker" "$serial" 2>/dev/null || true)"
    printf '%s\n' "${count:-0}"
}

capture_pending_screenshots() {
    local index marker
    local -a device_arg
    for index in "${!screendump_markers[@]}"; do
        if [[ "${screendump_sent[$index]}" == true ]]; then
            continue
        fi
        marker="${screendump_markers[$index]}"
        if grep -Fq "$marker" "$serial"; then
            device_arg=()
            if [[ -n "${screendump_devices[$index]}" ]]; then
                device_arg=("${screendump_devices[$index]}")
            fi
            python3 "$(dirname "${BASH_SOURCE[0]}")/qualification/qmp-screendump.py" \
                "$qmp" "${screendump_paths[$index]}" "${device_arg[@]}"
            screendump_sent[$index]=true
            echo "[uefi-qemu] captured frame after marker: $marker"
        fi
    done
}

screenshots_complete() {
    local index
    for index in "${!screendump_markers[@]}"; do
        if [[ "${screendump_sent[$index]}" != true ]]; then
            return 1
        fi
    done
    return 0
}

send_qemu_key() {
    local key="$1"
    python3 - "$qmp" "$key" <<'PY'
import json
import socket
import sys
import time

path, key = sys.argv[1], sys.argv[2]
last_error = None
keys = [{"type": "qcode", "data": code} for code in key.split("+")]


def receive_object(stream, operation):
    while True:
        line = stream.readline()
        if not line:
            raise RuntimeError(f"QMP disconnected during {operation}")
        message = json.loads(line.decode("utf-8"))
        if "event" in message:
            continue
        if "error" in message:
            error = message["error"]
            raise RuntimeError(
                f"QMP {operation} failed: {error.get('class', 'Error')}: "
                f"{error.get('desc', error)}")
        if "return" in message:
            return message["return"]


for _ in range(40):
    client = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    try:
        client.settimeout(2.0)
        client.connect(path)
        stream = client.makefile("rwb", buffering=0)
        greeting_line = stream.readline()
        if not greeting_line:
            raise RuntimeError("QMP greeting missing")
        greeting = json.loads(greeting_line.decode("utf-8"))
        if "QMP" not in greeting:
            raise RuntimeError(f"invalid QMP greeting: {greeting}")

        stream.write(json.dumps({"execute": "qmp_capabilities"}).encode("utf-8") + b"\r\n")
        receive_object(stream, "qmp_capabilities")
        stream.write(json.dumps({
            "execute": "send-key",
            "arguments": {
                "keys": keys,
                "hold-time": 80,
            },
        }).encode("utf-8") + b"\r\n")
        receive_object(stream, f"send-key {key}")
        stream.close()
        client.close()
        # Wait for QEMU's 80 ms release before another queued keystroke.
        time.sleep(0.18)
        print(f"[qmp] acknowledged send-key {key}")
        raise SystemExit(0)
    except (OSError, RuntimeError, ValueError, json.JSONDecodeError) as error:
        last_error = error
        try:
            client.close()
        except OSError:
            pass
        time.sleep(0.05)
raise SystemExit(f"cannot send QEMU key through QMP: {last_error}")
PY
}

send_qemu_click() {
    local target_x="$1"
    local target_y="$2"
    local pointer_kind="default"
    if $usb_tablet; then
        pointer_kind="usb-tablet"
    elif $usb_mouse; then
        pointer_kind="usb-mouse"
    fi
    python3 - "$qmp" "$target_x" "$target_y" "$pointer_kind" <<'PY'
import json
import re
import socket
import sys
import time

path = sys.argv[1]
target_x = int(sys.argv[2])
target_y = int(sys.argv[3])
pointer_kind = sys.argv[4]
last_error = None


def receive_object(stream, operation):
    while True:
        line = stream.readline()
        if not line:
            raise RuntimeError(f"QMP disconnected during {operation}")
        message = json.loads(line.decode("utf-8"))
        if "event" in message:
            continue
        if "error" in message:
            error = message["error"]
            raise RuntimeError(
                f"QMP {operation} failed: {error.get('class', 'Error')}: "
                f"{error.get('desc', error)}")
        if "return" in message:
            return message["return"]


def execute(stream, name, arguments=None):
    payload = {"execute": name}
    if arguments is not None:
        payload["arguments"] = arguments
    stream.write(json.dumps(payload).encode("utf-8") + b"\r\n")
    return receive_object(stream, name)


def relative(stream, dx, dy):
    events = []
    if dx:
        events.append({"type": "rel", "data": {"axis": "x", "value": dx}})
    if dy:
        events.append({"type": "rel", "data": {"axis": "y", "value": dy}})
    if events:
        execute(stream, "input-send-event", {"events": events})


def move_axis(stream, axis, amount):
    remaining = amount
    while remaining:
        step = max(-100, min(100, remaining))
        relative(stream, step if axis == "x" else 0, step if axis == "y" else 0)
        remaining -= step


for _ in range(40):
    client = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    try:
        client.settimeout(2.0)
        client.connect(path)
        stream = client.makefile("rwb", buffering=0)
        greeting = json.loads(stream.readline().decode("utf-8"))
        if "QMP" not in greeting:
            raise RuntimeError(f"invalid QMP greeting: {greeting}")
        execute(stream, "qmp_capabilities")

        if pointer_kind in ("usb-mouse", "usb-tablet"):
            mice = execute(stream, "human-monitor-command", {
                "command-line": "info mice"
            })
            pattern = (
                r"Mouse #(\d+):[^\n]*QEMU (?:USB|HID) Mouse"
                if pointer_kind == "usb-mouse"
                else r"Mouse #(\d+):[^\n]*QEMU (?:USB|HID) Tablet"
            )
            match = re.search(pattern, mice, re.IGNORECASE)
            if match is None:
                raise RuntimeError(
                    f"QEMU {pointer_kind} not present in info mice: {mice!r}")
            execute(stream, "human-monitor-command", {
                "command-line": f"mouse_set {match.group(1)}"
            })

        if pointer_kind == "usb-tablet":
            absolute_x = max(0, min(32767, target_x * 32767 // 1023))
            absolute_y = max(0, min(32767, target_y * 32767 // 767))
            execute(stream, "input-send-event", {"events": [
                {"type": "abs", "data": {"axis": "x", "value": absolute_x}},
                {"type": "abs", "data": {"axis": "y", "value": absolute_y}},
            ]})
            time.sleep(0.05)
        else:
            # Kurogane's relative pointer state is clamped. Drive far negative
            # first so the resulting guest coordinate is deterministic.
            for _ in range(50):
                relative(stream, -100, -100)
            move_axis(stream, "x", target_x)
            move_axis(stream, "y", target_y)

        # The button event is shared by relative and absolute pointer devices.
        execute(stream, "input-send-event", {"events": [
            {"type": "btn", "data": {"down": True, "button": "left"}}
        ]})
        time.sleep(0.08)
        execute(stream, "input-send-event", {"events": [
            {"type": "btn", "data": {"down": False, "button": "left"}}
        ]})
        time.sleep(0.35)
        stream.close()
        client.close()
        print(f"[qmp] clicked guest pointer at {target_x},{target_y}")
        raise SystemExit(0)
    except (OSError, RuntimeError, ValueError, json.JSONDecodeError) as error:
        last_error = error
        try:
            client.close()
        except OSError:
            pass
        time.sleep(0.05)
raise SystemExit(f"cannot click through QMP: {last_error}")
PY
}

send_qemu_wheel() {
    local target_x="$1"
    local target_y="$2"
    local wheel_direction="$3"
    local pointer_kind="default"
    if $usb_tablet; then
        pointer_kind="usb-tablet"
    elif $usb_mouse; then
        pointer_kind="usb-mouse"
    fi
    python3 - "$qmp" "$target_x" "$target_y" "$pointer_kind" "$wheel_direction" <<'PY'
import json
import re
import socket
import sys
import time

path = sys.argv[1]
target_x = int(sys.argv[2])
target_y = int(sys.argv[3])
pointer_kind = sys.argv[4]
wheel_direction = sys.argv[5]
last_error = None


def receive_object(stream, operation):
    while True:
        line = stream.readline()
        if not line:
            raise RuntimeError(f"QMP disconnected during {operation}")
        message = json.loads(line.decode("utf-8"))
        if "event" in message:
            continue
        if "error" in message:
            error = message["error"]
            raise RuntimeError(
                f"QMP {operation} failed: {error.get('class', 'Error')}: "
                f"{error.get('desc', error)}")
        if "return" in message:
            return message["return"]


def execute(stream, name, arguments=None):
    payload = {"execute": name}
    if arguments is not None:
        payload["arguments"] = arguments
    stream.write(json.dumps(payload).encode("utf-8") + b"\r\n")
    return receive_object(stream, name)


def relative(stream, dx, dy):
    events = []
    if dx:
        events.append({"type": "rel", "data": {"axis": "x", "value": dx}})
    if dy:
        events.append({"type": "rel", "data": {"axis": "y", "value": dy}})
    if events:
        execute(stream, "input-send-event", {"events": events})


def move_axis(stream, axis, amount):
    remaining = amount
    while remaining:
        step = max(-100, min(100, remaining))
        relative(stream, step if axis == "x" else 0, step if axis == "y" else 0)
        remaining -= step


for _ in range(40):
    client = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    try:
        client.settimeout(2.0)
        client.connect(path)
        stream = client.makefile("rwb", buffering=0)
        greeting = json.loads(stream.readline().decode("utf-8"))
        if "QMP" not in greeting:
            raise RuntimeError(f"invalid QMP greeting: {greeting}")
        execute(stream, "qmp_capabilities")

        if pointer_kind in ("usb-mouse", "usb-tablet"):
            mice = execute(stream, "human-monitor-command", {
                "command-line": "info mice"
            })
            pattern = (
                r"Mouse #(\d+):[^\n]*QEMU (?:USB|HID) Mouse"
                if pointer_kind == "usb-mouse"
                else r"Mouse #(\d+):[^\n]*QEMU (?:USB|HID) Tablet"
            )
            match = re.search(pattern, mice, re.IGNORECASE)
            if match is None:
                raise RuntimeError(
                    f"QEMU {pointer_kind} not present in info mice: {mice!r}")
            execute(stream, "human-monitor-command", {
                "command-line": f"mouse_set {match.group(1)}"
            })

        if pointer_kind == "usb-tablet":
            absolute_x = max(0, min(32767, target_x * 32767 // 1023))
            absolute_y = max(0, min(32767, target_y * 32767 // 767))
            execute(stream, "input-send-event", {"events": [
                {"type": "abs", "data": {"axis": "x", "value": absolute_x}},
                {"type": "abs", "data": {"axis": "y", "value": absolute_y}},
            ]})
            time.sleep(0.05)
        else:
            # Kurogane's relative pointer state is clamped. Drive far negative
            # first so the resulting guest coordinate is deterministic.
            for _ in range(50):
                relative(stream, -100, -100)
            move_axis(stream, "x", target_x)
            move_axis(stream, "y", target_y)

        button = "wheel-down" if wheel_direction == "down" else "wheel-up"
        execute(stream, "input-send-event", {"events": [
            {"type": "btn", "data": {"down": True, "button": button}}
        ]})
        time.sleep(0.08)
        execute(stream, "input-send-event", {"events": [
            {"type": "btn", "data": {"down": False, "button": button}}
        ]})
        time.sleep(0.35)
        stream.close()
        client.close()
        print(f"[qmp] USB wheel {wheel_direction} at {target_x},{target_y}")
        raise SystemExit(0)
    except (OSError, RuntimeError, ValueError, json.JSONDecodeError) as error:
        last_error = error
        try:
            client.close()
        except OSError:
            pass
        time.sleep(0.05)
raise SystemExit(f"cannot scroll USB mouse through QMP: {last_error}")
PY
}

firmware_code="${OVMF_CODE:-}"
firmware_vars_template="${OVMF_VARS:-}"

if [[ -z "$firmware_code" ]]; then
    code_candidates=(
        /usr/share/OVMF/OVMF_CODE_4M.fd
        /usr/share/OVMF/OVMF_CODE.fd
        /usr/share/edk2/x64/OVMF_CODE.fd
        /usr/share/edk2/ovmf/OVMF_CODE.fd
    )
    if command -v brew >/dev/null 2>&1; then
        brew_qemu="$(brew --prefix qemu 2>/dev/null || true)"
        if [[ -n "$brew_qemu" ]]; then
            code_candidates+=("$brew_qemu/share/qemu/edk2-x86_64-code.fd")
        fi
    fi
    for candidate in "${code_candidates[@]}"; do
        if [[ -f "$candidate" ]]; then
            firmware_code="$candidate"
            break
        fi
    done
fi

if [[ -z "$firmware_vars_template" && -n "$firmware_code" ]]; then
    case "$firmware_code" in
        */OVMF_CODE_4M.fd)
            candidate="${firmware_code%/OVMF_CODE_4M.fd}/OVMF_VARS_4M.fd"
            [[ -f "$candidate" ]] && firmware_vars_template="$candidate"
            ;;
        */OVMF_CODE.fd)
            candidate="${firmware_code%/OVMF_CODE.fd}/OVMF_VARS.fd"
            [[ -f "$candidate" ]] && firmware_vars_template="$candidate"
            ;;
        */edk2-x86_64-code.fd)
            directory="$(dirname "$firmware_code")"
            for candidate in \
                "$directory/edk2-i386-vars.fd" \
                "$directory/edk2-x86_64-vars.fd"; do
                if [[ -f "$candidate" ]]; then
                    firmware_vars_template="$candidate"
                    break
                fi
            done
            ;;
    esac
fi

[[ -n "$firmware_code" && -f "$firmware_code" ]] || {
    echo "OVMF/edk2 x86-64 CODE firmware not found; set OVMF_CODE=/path/to/CODE.fd" >&2
    exit 1
}
[[ -n "$firmware_vars_template" && -f "$firmware_vars_template" ]] || {
    echo "matching writable OVMF VARS template not found; set OVMF_VARS=/path/to/VARS.fd" >&2
    exit 1
}

firmware_vars="$tmp/OVMF_VARS.fd"
cp "$firmware_vars_template" "$firmware_vars"

network_args=(-net none)
if [[ "$nic_model" != "none" ]]; then
    qemu_nic_model="$nic_model"
    if [[ "$nic_model" == "virtio" ]]; then
        qemu_nic_model="virtio-net-pci"
        if [[ -n "$virtio_vectors" ]]; then
            qemu_nic_model+=",vectors=$virtio_vectors"
        fi
    fi
    network_args=(
        -netdev user,id=kurogane_net
        -device "$qemu_nic_model,netdev=kurogane_net,mac=52:54:00:4b:55:01"
    )
fi

audio_args=()
if [[ "$audio_model" == "ac97" || "$audio_model" == "ac97-fallback" ]]; then
    # The null backend keeps CI headless while still exposing a real PCI
    # Intel AC97 device to KuroganeOS. Guest DMA/mixer programming remains real.
    audio_args=(
        -audiodev none,id=kurogane_audio
        -device AC97,audiodev=kurogane_audio
    )
fi
if [[ "$audio_model" == "ac97-fallback" ]]; then
    # Present an HDA controller with an empty codec bus alongside AC'97.
    audio_args+=(-device intel-hda,id=kurogane_hda)
fi
if [[ "$audio_model" == "hda" ]]; then
    # Headless backend: controller/codec/DMA traffic remains real while CI
    # does not depend on a host sound device.
    audio_args=(
        -audiodev none,id=kurogane_hda_audio
        -device intel-hda,id=kurogane_hda
        -device hda-output,bus=kurogane_hda.0,audiodev=kurogane_hda_audio
    )
fi

virtio_block_args=()
if $virtio_block; then
    virtio_block_image="$tmp/virtio-block-storage.img"
    python3 - "$virtio_block_image" <<'PY'
import struct
import sys

path = sys.argv[1]
size = 8 * 1024 * 1024
sector_count = size // 512
header = bytearray(512)
magic = b"KUROGANE_BLOCK_SCRATCH_V1"
header[:len(magic)] = magic
struct.pack_into("<I", header, 32, 1)
struct.pack_into("<I", header, 36, 64)
struct.pack_into("<Q", header, 40, sector_count)
struct.pack_into("<Q", header, 48, 8)
struct.pack_into("<I", header, 56, 8)
struct.pack_into("<I", header, 60, 0x4B535431)
with open(path, "wb") as image:
    image.truncate(size)
    image.seek(0)
    image.write(header)
    image.seek(8 * 512)
    image.write(bytes((index * 19 + 7) & 0xFF for index in range(8 * 512)))
PY
    # Modern-only transport makes the runtime exercise the shared PCI vendor
    # capability path rather than silently falling back to legacy I/O ports.
    virtio_block_args=(
        -drive "if=none,id=kurogane_virtio_block,format=raw,file=$virtio_block_image"
        -device "virtio-blk-pci,drive=kurogane_virtio_block,disable-legacy=on,id=kurogane_virtio_block"
    )
fi

nvme_args=()
if [[ -n "$nvme_fixture" ]]; then
    nvme_image="$tmp/nvme-storage.img"
    python3 - "$nvme_image" "$nvme_fixture" <<'PY'
import struct
import sys

size = 8 * 1024 * 1024
header = bytearray(512)
fixture = sys.argv[2]
first_lba, sector_count = 1, 1
if fixture == "legacy-tag":
    # A former 8 MiB NVMe fixture must now remain untouched.
    magic = b"KUROGANE_NVME_RW_V1"
    header[:len(magic)] = magic
    header[len(magic):] = bytes((i * 31 + 5) & 0xFF for i in range(512 - len(magic)))
elif fixture == "scratch":
    first_lba, sector_count = 8, 8
    magic = b"KUROGANE_BLOCK_SCRATCH_V1"
    header[:len(magic)] = magic
    struct.pack_into("<IIQQII", header, 32, 1, 64, size // 512, first_lba, sector_count, 0x4B535431)
with open(sys.argv[1], "wb") as image:
    image.truncate(size)
    image.write(header)
    image.seek(first_lba * 512)
    image.write(bytes((i * 29 + 7) & 0xFF for i in range(sector_count * 512)))
PY
    record_scratch_image "$nvme_image" nvme-scratch-sha256.txt
    nvme_geometry=""
    if [[ "$nvme_fixture" == 4k ]]; then
        nvme_geometry=",logical_block_size=4096,physical_block_size=4096"
    fi
    # A separate signed scratch namespace proves PCI/MMIO/Admin + NVM I/O
    # without changing the IDE system disk or auto-writing arbitrary media.
    nvme_args=(
        -drive "if=none,id=kurogane_nvme_storage,format=raw,file=$nvme_image"
        -device "nvme,drive=kurogane_nvme_storage,serial=KUROGANE-NVME$nvme_geometry"
    )
fi

display_args=()
if $dual_display; then
    display_args=(-vga none -device VGA,id=screen1 -device secondary-vga,id=screen2)
fi
usb_args=()
usb_keyboard_port=""
second_keyboard_port=",port=2"
usb_mouse_port=""
if [[ -n "$remove_keyboard_port" ]] || $split_keyboards; then
    if $usb_root_hub || $usb_hotplug; then
        echo "The keyboard pair needs both root ports and its own input sequence." >&2
        exit 2
    fi
    usb_keyboard_port=",port=1"
fi
if $split_keyboards; then
    [[ -z "$remove_keyboard_port" ]] || usage
    usb_keyboard_port+=",display=screen1"
    second_keyboard_port+=",display=screen2"
fi
if $usb_controller; then
    usb_args=(-device qemu-xhci,id=kurogane_xhci)
fi
if $usb_root_hub; then
    # Keep HID on separate root ports so it can prove isolation of the hub.
    usb_hub_ports=""
    if $usb_hub_storage; then
        # QEMU's default eight-port model emits a one-byte power mask,
        # while its removable bitmap and the USB2 layout require two.
        usb_hub_ports=",ports=4"
    fi
    if $usb_hub_power; then
        usb_hub_ports+=",port-power=on"
    fi
    usb_args+=(-device "usb-hub,bus=kurogane_xhci.0,port=1,id=kurogane_usb_hub$usb_hub_ports")
    usb_keyboard_port=",port=2"
    usb_mouse_port=",port=3"
fi
if $usb_keyboard; then
    # A real emulated xHCI + HID device: guest reset, enumeration, transfer
    # rings and input decoding run unchanged. This is not a PS/2-only proof.
    usb_args+=(
        -device "usb-kbd,bus=kurogane_xhci.0,id=kurogane_usb_keyboard$usb_keyboard_port"
    )
fi
if [[ -n "$remove_keyboard_port" ]] || $split_keyboards; then
    usb_args+=(-device "usb-kbd,bus=kurogane_xhci.0,id=kurogane_usb_keyboard_second$second_keyboard_port")
fi
if $usb_mouse; then
    # The smoke helper selects this exact QEMU USB mouse before generating
    # pointer input, so the guest marker cannot be satisfied by the PS/2 path.
    usb_args+=(
        -device "usb-mouse,bus=kurogane_xhci.0,id=kurogane_usb_mouse$usb_mouse_port"
    )
fi
if $usb_tablet; then
    # Absolute HID report-protocol device. This deliberately does not satisfy
    # the boot-mouse interface matcher.
    usb_args+=(
        -device usb-tablet,bus=kurogane_xhci.0,id=kurogane_usb_tablet
    )
fi
if $usb_hub_unsupported; then
    usb_args+=(
        -device "usb-tablet,bus=kurogane_xhci.0,id=kurogane_unsupported_tablet,port=1.1"
    )
fi
if $usb_storage; then
    usb_storage_image="$tmp/usb-storage.img"
    usb_storage_port=""
    if $usb_hub_storage; then
        usb_storage_port=",port=1.1"
    fi
    if $usb_hub_unsupported; then
        usb_storage_port=",port=1.2"
    fi
    python3 - "$usb_storage_image" "$usb_hub_storage" "$usb_storage_legacy" "$usb_storage_large" <<'PYUSB'
import struct
import sys

large = sys.argv[4] == "true"
size = ((1 << 32) + 32) * 512 if large else 8 * 1024 * 1024
hub = sys.argv[2] == "true"
legacy = sys.argv[3] == "true"
with open(sys.argv[1], "wb") as image:
    image.truncate(size)
    if hub or legacy:
        # An old read fixture has no permission to write any sector.
        marker = b"KUROGANE_USB_READ_V1"
        image.write(marker)
        image.write(bytes((i * 37 + 11) & 0xff for i in range(512 - len(marker))))
    if legacy:
        image.write(bytes((i * 17 + 3) & 0xff for i in range(512)))
    else:
        # The hub boot probe uses a view starting at physical LBA 1.
        offset = 1 if hub else 0
        first, count = (1, 1) if hub else (8, 8)
        if large:
            # Give the low 32-bit alias different data from the target sectors.
            image.seek(first * 512)
            image.write(b"L" * (count * 512))
            first += 1 << 32
        header = bytearray(512)
        magic = b"KUROGANE_BLOCK_SCRATCH_V1"
        header[:len(magic)] = magic
        struct.pack_into("<IIQQII", header, 32, 1, 64, size // 512 - offset,
                         first, count, 0x4B535431)
        image.seek(offset * 512)
        image.write(header)
        image.seek((offset + first) * 512)
        image.write(bytes((i * 19 + 7) & 0xff for i in range(count * 512)))
PYUSB
    usb_format=raw
    if $usb_storage_large; then
        qemu-img create -q -f qcow2 -F raw -b "$usb_storage_image" "$tmp/usb-overlay.qcow2"
        usb_storage_image="$tmp/usb-overlay.qcow2"
        usb_format=qcow2
        usb_args+=(-trace "enable=scsi_disk_dma_command_*,file=$tmp/usb-scsi.log")
    elif $usb_hub_storage; then
        record_scratch_image "$usb_storage_image" hub-scratch-sha256.txt
    else
        record_scratch_image "$usb_storage_image" usb-storage-sha256.txt
    fi
    # Use scratch media to keep storage probes away from the boot disk.
    usb_args+=(
        -drive "if=none,id=kurogane_usb_storage,format=$usb_format,file=$usb_storage_image"
        -device "usb-storage,drive=kurogane_usb_storage,bus=kurogane_xhci.0,id=kurogane_usb_storage$usb_storage_port"
    )
    if $usb_hub_two_storage; then
        second_image="$tmp/usb-storage-second.img"
        cp -- "$usb_storage_image" "$second_image"
        # A different capacity proves that enumeration reached the second disk.
        python3 - "$second_image" <<'PY2'
import sys
with open(sys.argv[1], "r+b") as image:
    image.truncate(16 * 1024 * 1024)
PY2
        record_scratch_image "$second_image" hub-scratch-2-sha256.txt
        usb_args+=(
            -drive "if=none,id=kurogane_usb_storage_second,format=raw,file=$second_image"
            -device "usb-storage,drive=kurogane_usb_storage_second,bus=kurogane_xhci.0,id=kurogane_usb_storage_second,port=1.2"
        )
    fi
fi

media_args=()
if [[ "$media_kind" == "disk" ]]; then
    if $persistent_disk; then
        media_args=(
            -drive "if=none,id=kurogane_system,format=raw,file=$media,cache=directsync"
            -device ide-hd,drive=kurogane_system,bus=ide.0,bootindex=1
        )
    else
        media_args=(
            -drive "if=none,id=kurogane_system,format=raw,file=$media,snapshot=on,cache=writeback"
            -device ide-hd,drive=kurogane_system,bus=ide.0,bootindex=1
        )
    fi
else
    media_args=(
        -boot order=d,menu=off
        -cdrom "$media"
    )
fi

machine_model="q35,accel=$accel_model"
if $no_ps2; then
    machine_model+=",i8042=off"
fi

qemu-system-x86_64 \
    -machine "$machine_model" \
    -cpu "$cpu_model" \
    -smp "$smp_cpus" \
    -m 1024 \
    -drive if=pflash,format=raw,unit=0,readonly=on,file="$firmware_code" \
    -drive if=pflash,format=raw,unit=1,file="$firmware_vars" \
    "${media_args[@]}" \
    -serial "file:$serial" \
    -monitor "unix:$monitor,server,nowait" \
    -qmp "unix:$qmp,server=on,wait=off" \
    -display none \
    "${network_args[@]}" \
    "${display_args[@]}" \
    "${audio_args[@]}" \
    "${nvme_args[@]}" \
    "${virtio_block_args[@]}" \
    "${usb_args[@]}" \
    -no-reboot \
    -no-shutdown \
    >"$qemu_log" 2>&1 &
pid=$!

failure_markers=()
for require_marker in "${require_markers[@]}"; do
    failure_marker=""
    if [[ "$require_marker" == *": PASS" ]]; then
        failure_marker="${require_marker%: PASS}: FAIL"
    fi
    failure_markers+=("$failure_marker")
done

deadline=$((SECONDS + timeout_seconds))
while ((SECONDS < deadline)); do
    if [[ -f "$serial" ]]; then
        capture_pending_screenshots
        if $split_keyboards && grep -Fq 'installer: select setup mode:' "$serial"; then
            python3 "$(dirname "${BASH_SOURCE[0]}")/qualification/flux-lifecycle-qmp.py" \
                --qmp "$qmp" --serial "$serial" --output "${log_dir:-$tmp}" \
                --timeout "$((deadline - SECONDS))" --split-keyboards
            split_keyboards=false
        fi
        if [[ -n "$remove_keyboard_marker" ]] && grep -Fq "$remove_keyboard_marker" "$serial"; then
            usb_id=kurogane_usb_keyboard
            if [[ "$remove_keyboard_port" == second ]]; then usb_id=kurogane_usb_keyboard_second; fi
            python3 "$(dirname "${BASH_SOURCE[0]}")/qualification/usb-hotplug-qmp.py" \
                "$qmp" remove --device-id "$usb_id"
            remove_keyboard_marker=""
        fi
        if $usb_hotplug; then
            usb_action=""
            case "$usb_hotplug_phase" in
                -2) if grep -Fq '[TEST] red_flux_login_surface: PASS' "$serial" &&
                       grep -Fq '[TEST] xhci_empty_waiting: PASS' "$serial"; then
                        usb_action=add; usb_hotplug_phase=-1
                    fi ;;
                -1) if grep -Fq '[TEST] xhci_keyboard_enumeration: PASS' "$serial"; then
                        usb_action=hold-shift; usb_hotplug_phase=1
                    fi ;;
                0) if grep -Fq '[TEST] red_flux_login_surface: PASS' "$serial"; then
                       usb_action=hold-shift; usb_hotplug_phase=1
                   fi ;;
                1) if (( $(marker_occurrences '[TEST] usb_hid_shift_press: PASS') > usb_hotplug_cycles )); then
                       usb_action=remove; usb_hotplug_phase=2
                   fi ;;
                2) if (( $(marker_occurrences '[TEST] usb_hid_disconnect: PASS') > usb_hotplug_cycles )); then
                       usb_action=add; usb_hotplug_phase=3
                   fi ;;
                3) if (( $(marker_occurrences '[TEST] xhci_keyboard_enumeration: PASS') >= usb_hotplug_cycles + 2 )); then
                       send_qemu_key f12; usb_hotplug_phase=4
                   fi ;;
                4) if (( $(marker_occurrences '[TEST] usb_hid_f12_release: PASS') > usb_hotplug_cycles )); then
                       usb_hotplug_cycles=$((usb_hotplug_cycles + 1))
                       if (( usb_hotplug_cycles < 3 )); then
                           usb_action=hold-shift; usb_hotplug_phase=1
                       else
                           usb_hotplug_phase=5
                       fi
                   fi ;;
            esac
            if [[ -n "$usb_action" ]]; then
                python3 "$(dirname "${BASH_SOURCE[0]}")/qualification/usb-hotplug-qmp.py" "$qmp" "$usb_action"
            fi
        fi
        if [[ -n "$send_key_after_marker" && "$send_key_sent" == false ]] &&
           grep -Fq "$send_key_after_marker" "$serial"; then
            send_qemu_key "$send_key_name"
            send_key_sent=true
            echo "[uefi-qemu] sent key '$send_key_name' after marker: $send_key_after_marker"
        fi
        for index in "${!send_key_count_markers[@]}"; do
            if [[ "${send_key_count_sent[$index]}" == true ]]; then
                continue
            fi
            marker="${send_key_count_markers[$index]}"
            target="${send_key_count_targets[$index]}"
            if (( $(marker_occurrences "$marker") >= target )); then
                key="${send_key_count_names[$index]}"
                send_qemu_key "$key"
                send_key_count_sent[$index]=true
                echo "[uefi-qemu] sent key '$key' after marker occurrence $target: $marker"
            fi
        done
        for index in "${!click_markers[@]}"; do
            if [[ "${click_sent[$index]}" == true ]]; then
                continue
            fi
            marker="${click_markers[$index]}"
            if grep -Fq "$marker" "$serial"; then
                send_qemu_click "${click_x[$index]}" "${click_y[$index]}"
                click_sent[$index]=true
                echo "[uefi-qemu] clicked ${click_x[$index]},${click_y[$index]} after marker: $marker"
            fi
        done
        for index in "${!click_count_markers[@]}"; do
            if [[ "${click_count_sent[$index]}" == true ]]; then
                continue
            fi
            marker="${click_count_markers[$index]}"
            target="${click_count_targets[$index]}"
            if (( $(marker_occurrences "$marker") >= target )); then
                send_qemu_click "${click_count_x[$index]}" "${click_count_y[$index]}"
                click_count_sent[$index]=true
                echo "[uefi-qemu] clicked ${click_count_x[$index]},${click_count_y[$index]} after marker occurrence $target: $marker"
            fi
        done
        for index in "${!wheel_markers[@]}"; do
            if [[ "${wheel_sent[$index]}" == true ]]; then
                continue
            fi
            marker="${wheel_markers[$index]}"
            if grep -Fq "$marker" "$serial"; then
                send_qemu_wheel "${wheel_x[$index]}" "${wheel_y[$index]}" "${wheel_direction[$index]}"
                wheel_sent[$index]=true
                echo "[uefi-qemu] wheel ${wheel_direction[$index]} at ${wheel_x[$index]},${wheel_y[$index]} after marker: $marker"
            fi
        done
        capture_pending_screenshots
        all_markers_ready=true
        if $flux_lifecycle && ! $flux_lifecycle_done && grep -Fq '[SESSION] flux_home_first_frame: PASS' "$serial"; then
            lifecycle_options=(--timeout "$((deadline - SECONDS))")
            if $flux_settings_write; then lifecycle_options+=(--settings-write); fi
            if $flux_dock_order; then lifecycle_options+=(--dock-order); fi
            if [[ -n "$flux_geometry_verify" ]]; then
                lifecycle_options+=(--geometry-verify "$flux_geometry_verify")
            fi
            if $flux_settings_session; then lifecycle_options+=(--settings-session); fi
            python3 "$(dirname "${BASH_SOURCE[0]}")/qualification/flux-lifecycle-qmp.py" \
                --qmp "$qmp" --serial "$serial" --output "$log_dir" \
                "${lifecycle_options[@]}"
            echo "[uefi-qemu] Flux window lifecycle: PASS"
            flux_lifecycle_done=true
        fi
        # The serial log can grow between the readiness check above and the
        # required-marker loop. Home alone must never complete this scenario.
        if $flux_lifecycle && ! $flux_lifecycle_done; then
            all_markers_ready=false
        fi
        if ((${#require_markers[@]} != 0 || ${#require_marker_count_markers[@]} != 0)); then
            for index in "${!require_markers[@]}"; do
                require_marker="${require_markers[$index]}"
                failure_marker="${failure_markers[$index]}"
                if [[ -n "$failure_marker" ]] && grep -Fq "$failure_marker" "$serial"; then
                    echo "KuroganeOS reported failure for required runtime marker: $require_marker" >&2
                    tail -n 220 "$serial" >&2 || true
                    exit 1
                fi
                if ! grep -Fq "$require_marker" "$serial"; then
                    all_markers_ready=false
                fi
            done
            for index in "${!require_marker_count_markers[@]}"; do
                marker="${require_marker_count_markers[$index]}"
                target="${require_marker_count_targets[$index]}"
                if (( $(marker_occurrences "$marker") < target )); then
                    all_markers_ready=false
                fi
            done
            if $all_markers_ready && screenshots_complete && ! $require_network; then
                echo "[uefi-qemu] required runtime markers: PASS"
                for require_marker in "${require_markers[@]}"; do
                    echo "[uefi-qemu] marker: $require_marker"
                done
                for index in "${!require_marker_count_markers[@]}"; do
                    echo "[uefi-qemu] marker count: ${require_marker_count_markers[$index]} >= ${require_marker_count_targets[$index]}"
                done
                echo "[uefi-qemu] firmware CODE: $firmware_code"
                echo "[uefi-qemu] firmware VARS: $firmware_vars_template"
                exit 0
            fi
        fi
        if $require_network; then
            if grep -Fq '[TEST] installer_package_preflight: PASS' "$serial"; then
                echo "QEMU network qualification received installer/setup media instead of a Foundation/live image." >&2
                echo "The guest entered INSTALLER MODE before the normal network runtime could start." >&2
                echo "Use a disk image without install.pkg (Windows: build/images/KuroganeOS-base.img; Linux: build/images/KuroganeOS-linux.img)." >&2
                tail -n 80 "$serial" >&2 || true
                exit 2
            fi

            network_state=0
            kurogane_network_smoke_state "$serial" "$require_tls" || network_state=$?
            if [[ "$network_state" == 2 ]]; then
                echo "KuroganeOS reported a network/TLS/runtime qualification failure for $nic_model" >&2
                tail -n 180 "$serial" >&2 || true
                exit 1
            fi

            if [[ "$network_state" == 0 ]] &&
               $all_markers_ready && screenshots_complete; then
                if ((${#require_markers[@]} != 0 || ${#require_marker_count_markers[@]} != 0)); then
                    echo "[uefi-qemu] required runtime markers: PASS"
                    for require_marker in "${require_markers[@]}"; do
                        echo "[uefi-qemu] marker: $require_marker"
                    done
                    for index in "${!require_marker_count_markers[@]}"; do
                        echo "[uefi-qemu] marker count: ${require_marker_count_markers[$index]} >= ${require_marker_count_targets[$index]}"
                    done
                fi
                echo "[uefi-qemu] $media_kind/$nic_model DHCP/gateway network: PASS"
                if $require_tls; then
                    echo "[uefi-qemu] $media_kind/$nic_model real TLS/HTTPS handshake: PASS"
                fi
                echo "[uefi-qemu] firmware CODE: $firmware_code"
                echo "[uefi-qemu] firmware VARS: $firmware_vars_template"
                exit 0
            fi
        elif ((${#require_markers[@]} == 0 && ${#require_marker_count_markers[@]} == 0)) &&
             screenshots_complete &&
             grep -Eq 'KuroganeOS kernel entry|\[TEST\] paging: PASS|KUROGANE OS' "$serial"; then
            echo "[uefi-qemu] $media_kind UEFI boot: PASS"
            echo "[uefi-qemu] firmware CODE: $firmware_code"
            echo "[uefi-qemu] firmware VARS: $firmware_vars_template"
            exit 0
        fi
    fi
    if ! kill -0 "$pid" >/dev/null 2>&1; then
        echo "QEMU exited before the required KuroganeOS marker" >&2
        [[ -f "$qemu_log" ]] && cat "$qemu_log" >&2 || true
        [[ -f "$serial" ]] && cat "$serial" >&2 || true
        exit 1
    fi
    sleep 1
done

if ((${#require_markers[@]} != 0)); then
    echo "OVMF/QEMU did not satisfy all requested runtime requirements within $timeout_seconds seconds." >&2
    echo "Required markers:" >&2
    for require_marker in "${require_markers[@]}"; do
        echo "  $require_marker" >&2
    done
    if $require_network; then
        echo "Required network: DHCP lease, gateway ICMP and complete runtime" >&2
    fi
    if $require_tls; then
        echo "Required TLS: real TLS/HTTPS handshake" >&2
    fi
elif $require_tls; then
    echo "OVMF/QEMU did not qualify $nic_model TLS/HTTPS within $timeout_seconds seconds" >&2
elif $require_network; then
    echo "OVMF/QEMU did not qualify $nic_model networking within $timeout_seconds seconds" >&2
else
    echo "OVMF/QEMU did not boot KuroganeOS $media_kind media within $timeout_seconds seconds" >&2
fi
for index in "${!screendump_markers[@]}"; do
    if [[ "${screendump_sent[$index]}" != true ]]; then
        echo "screenshot marker was not reached: ${screendump_markers[$index]}" >&2
    fi
done
[[ -f "$qemu_log" ]] && tail -n 100 "$qemu_log" >&2 || true
[[ -f "$serial" ]] && tail -n 220 "$serial" >&2 || true
exit 1
