#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# The host starts this in its bundle directory. AppImage mounts are temporary.
set -euo pipefail
data=${XDG_DATA_HOME:-"$HOME/.local/share"}
apps="$data/applications"
entry="$apps/quickplayer-portable.desktop"
icon="$data/icons/hicolor/scalable/apps/quickplayer-portable.svg"
player=${APPIMAGE:-"$PWD/quickplayer"}
[[ "$player" = /* && -x "$player" && "$player" != *$'\n'* && "$player" != *$'\r'* ]]
# Quote the executable as a single desktop Exec argument, without a shell.
escaped=$(printf '%s' "$player" | sed 's/["$`\\]/\\&/g; s/\\/\\\\/g; s/%/%%/g')
command="Exec=\"$escaped\" %f"
case ${1:-} in
    --register)
        mkdir -p "$apps"
        install -Dm644 assets/icons/quickplayer.svg "$icon"
        while IFS= read -r line; do
            case $line in
                Exec=*) printf '%s\n' "$command" ;;
                Icon=*) echo 'Icon=quickplayer-portable' ;;
                *) printf '%s\n' "$line" ;;
            esac
        done < quickplayer.desktop > "$entry"
        ;;
    --unregister)
        if [[ -f "$entry" ]] && grep -Fxq "$command" "$entry"; then
            rm -f -- "$entry" "$icon"
        fi
        ;;
    *) exit 2 ;;
esac
if command -v update-desktop-database >/dev/null; then
    update-desktop-database "$apps"
fi
