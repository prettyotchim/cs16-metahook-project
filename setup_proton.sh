#!/bin/bash
# ==============================================================================
# setup_proton.sh — Steam Proton Setup for Counter-Strike 1.6 MetaHook HD
# ==============================================================================
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
FONTS_DIR="$SCRIPT_DIR/cstrike/fonts"

echo "=== Counter-Strike 1.6 MetaHook HD: Proton Setup ==="
echo "Game directory: $SCRIPT_DIR"

# 1. Setup POSIX symlinks for rehlds_server
if [ -d "$SCRIPT_DIR/rehlds_server" ]; then
    echo "Configuring POSIX directory symlinks for ReHLDS..."
    [ ! -e "$SCRIPT_DIR/rehlds_server/cstrike" ] && ln -sfn ../cstrike "$SCRIPT_DIR/rehlds_server/cstrike" 2>/dev/null || true
    [ ! -e "$SCRIPT_DIR/rehlds_server/valve" ] && ln -sfn ../valve "$SCRIPT_DIR/rehlds_server/valve" 2>/dev/null || true
    [ ! -f "$SCRIPT_DIR/rehlds_server/steam_appid.txt" ] && echo "10" > "$SCRIPT_DIR/rehlds_server/steam_appid.txt" 2>/dev/null || true
    echo "Symlinks configured."
fi

# 2. Detect Proton Wine prefix
if [ ! -d "$FONTS_DIR" ]; then
    echo "[ERROR] Fonts directory '$FONTS_DIR' not found!"
    exit 1
fi

PREFIX_CANDIDATES=(
    "${STEAM_COMPAT_DATA_PATH:-}/pfx"
    "${WINEPREFIX:-}"
    "$HOME/.local/share/Steam/steamapps/compatdata/10/pfx"
    "$HOME/.steam/steam/steamapps/compatdata/10/pfx"
    "$HOME/.steam/root/steamapps/compatdata/10/pfx"
    "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/compatdata/10/pfx"
)

TARGET_FONTS_DIR=""
for pfx in "${PREFIX_CANDIDATES[@]}"; do
    if [ -n "$pfx" ] && [ -d "$pfx/drive_c/windows/Fonts" ]; then
        TARGET_FONTS_DIR="$pfx/drive_c/windows/Fonts"
        echo "Found Wine prefix at: $pfx"
        break
    fi
done

if [ -z "$TARGET_FONTS_DIR" ]; then
    echo "[WARNING] Steam Proton prefix for AppID 10 not detected automatically."
    echo "If you have not run Counter-Strike 1.6 via Proton yet, please launch it once from Steam"
    echo "so Proton can generate the compatdata prefix (~/.local/share/Steam/steamapps/compatdata/10/)."
    echo ""
    echo "Alternatively, set WINEPREFIX manually and re-run:"
    echo "  WINEPREFIX=/path/to/pfx ./setup_proton.sh"
    exit 1
fi

echo "Copying Segoe UI fonts to: $TARGET_FONTS_DIR"
cp -uv "$FONTS_DIR"/*.ttf "$TARGET_FONTS_DIR/" 2>/dev/null || cp -v "$FONTS_DIR"/*.ttf "$TARGET_FONTS_DIR/"

echo "=== Proton setup completed successfully! ==="
echo "Segoe UI fonts and ReHLDS symlinks are now ready."
