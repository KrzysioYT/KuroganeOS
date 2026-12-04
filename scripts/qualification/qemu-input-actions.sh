#!/usr/bin/env bash
# Sourced by the QEMU runner after configuring its input actions.

marker_occurrences() {
    local marker="$1"
    local count
    count="$(grep -F -c -- "$marker" "${2:-$serial}" 2>/dev/null || true)"
    printf '%s\n' "${count:-0}"
}

dispatch_input_actions() {
    local index marker target key
    if [[ -z "$send_key_after_marker" || "$send_key_sent" == true ]] &&
       (( ${#send_key_count_markers[@]} + ${#click_markers[@]} +
          ${#click_count_markers[@]} + ${#wheel_markers[@]} == 0 )); then
        return 0
    fi
    # A guest marker can arrive midway through this loop. Each pass must
    # use a single observation or the tail of a key sequence can run first.
    local snapshot="$tmp/input-actions.log"
    cp "$serial" "$snapshot"
    if [[ -n "$send_key_after_marker" && "$send_key_sent" == false ]] &&
       grep -Fq "$send_key_after_marker" "$snapshot"; then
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
        if (( $(marker_occurrences "$marker" "$snapshot") >= target )); then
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
        if grep -Fq "$marker" "$snapshot"; then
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
        if (( $(marker_occurrences "$marker" "$snapshot") >= target )); then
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
        if grep -Fq "$marker" "$snapshot"; then
            send_qemu_wheel "${wheel_x[$index]}" "${wheel_y[$index]}" "${wheel_direction[$index]}"
            wheel_sent[$index]=true
            echo "[uefi-qemu] wheel ${wheel_direction[$index]} at ${wheel_x[$index]},${wheel_y[$index]} after marker: $marker"
        fi
    done
}
