#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/../scripts/qualification/qemu-input-actions.sh"
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
serial="$tmp/serial.log"
echo 'boot' > "$serial"
send_key_after_marker=""
send_key_sent=false
send_key_count_markers=(login boot login login)
send_key_count_targets=(1 1 1 1)
send_key_count_names=(a ret b c)
send_key_count_sent=(false false false false)
click_markers=()
click_count_markers=()
wheel_markers=()
delivered=()
send_qemu_key() {
    delivered+=("$1")
    if [[ "$1" == ret ]]; then echo 'login' >> "$serial"; fi
}
dispatch_input_actions
[[ "${delivered[*]}" == ret ]]
dispatch_input_actions
[[ "${delivered[*]}" == 'ret a b c' ]]
dispatch_input_actions
[[ "${delivered[*]}" == 'ret a b c' ]]
echo 'QEMU input actions observe one serial snapshot and preserve order: PASS'
