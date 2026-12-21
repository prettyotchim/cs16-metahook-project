#!/bin/sh
# ==============================================================================
# launch_proton.sh — Unified Steam Proton %command% Wrapper for CS 1.6 HD
# ==============================================================================
# In Steam Game Properties -> Launch Options:
#   "/path/to/Half-Life/launch_proton.sh" %command%
# ==============================================================================

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

# 1. If cs_menu.sh is present, delegate directly to it
if [ -f "$SCRIPT_DIR/cs_menu.sh" ]; then
    exec sh "$SCRIPT_DIR/cs_menu.sh" "$@"
fi

# 2. Standalone fallback: enforce symlinks and font injection
FONTS_DIR="$SCRIPT_DIR/cstrike/fonts"
if [ -d "$SCRIPT_DIR/rehlds_server" ]; then
    [ ! -e "$SCRIPT_DIR/rehlds_server/cstrike" ] && ln -sfn ../cstrike "$SCRIPT_DIR/rehlds_server/cstrike" 2>/dev/null || true
    [ ! -e "$SCRIPT_DIR/rehlds_server/valve" ] && ln -sfn ../valve "$SCRIPT_DIR/rehlds_server/valve" 2>/dev/null || true
    [ ! -f "$SCRIPT_DIR/rehlds_server/steam_appid.txt" ] && echo "10" > "$SCRIPT_DIR/rehlds_server/steam_appid.txt" 2>/dev/null || true
fi

if [ -n "${STEAM_COMPAT_DATA_PATH:-}" ]; then
    for font_dir in \
        "$STEAM_COMPAT_DATA_PATH/pfx/drive_c/windows/Fonts" \
        "$STEAM_COMPAT_DATA_PATH/pfx/drive_c/windows/fonts" \
        "$STEAM_COMPAT_DATA_PATH/pfx/drive_c/Windows/Fonts"; do
        if [ -d "$font_dir" ]; then
            if [ -d "$FONTS_DIR" ]; then
                for font_file in "$FONTS_DIR"/*.ttf; do
                    [ -f "$font_file" ] || continue
                    font_base="${font_file##*/}"
                    if [ ! -f "$font_dir/$font_base" ]; then
                        cp "$font_file" "$font_dir/$font_base" 2>/dev/null || true
                    fi
                done
            fi
            break
        fi
    done
fi

cd "$SCRIPT_DIR" || exit 1

# 3. Replace hl.exe with cs16_launcher.exe safely in POSIX sh
if [ "$#" -gt 0 ]; then
    COUNT=$#
    while [ "$COUNT" -gt 0 ]; do
        arg="$1"
        shift
        COUNT=$((COUNT - 1))
        case "$arg" in
            *hl.exe)
                arg="${arg%hl.exe}cs16_launcher.exe"
                ;;
            *cstrike.exe)
                arg="${arg%cstrike.exe}cs16_launcher.exe"
                ;;
            *hl.exe*)
                arg=$(printf '%s\n' "$arg" | sed 's/hl\.exe/cs16_launcher.exe/g')
                ;;
        esac
        set -- "$@" "$arg"
    done
    exec "${@}" -gui -insecure -gl
else
    if [ -f "$SCRIPT_DIR/cs16_launcher.exe" ]; then
        exec wine "$SCRIPT_DIR/cs16_launcher.exe" -gui -insecure -gl
    else
        exec wine "$SCRIPT_DIR/metahook.exe" -insecure -game cstrike -gl
    fi
fi
