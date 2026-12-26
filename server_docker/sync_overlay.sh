#!/usr/bin/env bash
# ==============================================================================
# sync_overlay.sh — Сборка server_docker/overlay/ из общей папки ../cstrike/
# Без дублирования файлов в Git и без перезаписи Linux .so Windows-библиотеками.
# ==============================================================================
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
SRC_CS="${ROOT_DIR}/cstrike"
OUT_CS="${SCRIPT_DIR}/overlay/cstrike"

if [ ! -d "${SRC_CS}" ]; then
    echo "[ERROR] Не найдена папка ${SRC_CS}!"
    echo "Если вы скачали репозиторий без Release-архива ассетов, сначала распакуйте cs16-assets-v1.zip в корень ${ROOT_DIR}."
    exit 1
fi

echo "[sync_overlay] Очистка и подготовка ${SCRIPT_DIR}/overlay ..."
rm -rf "${SCRIPT_DIR}/overlay"
mkdir -p "${OUT_CS}/addons/metamod" "${OUT_CS}/addons/amxmodx/data" "${OUT_CS}/addons/yapb/data"

echo "10" > "${SCRIPT_DIR}/overlay/steam_appid.txt"

# 1. Базовые серверные конфиги и ротация карт
for f in server.cfg game.cfg listenserver.cfg mapcycle.txt delta.lst; do
    if [ -f "${SRC_CS}/${f}" ]; then
        cp -f "${SRC_CS}/${f}" "${OUT_CS}/${f}"
    fi
done
# Для интернет/Tailscale Docker-сервера гарантируем sv_lan 0 (в локальном server.cfg остаётся 1)
if [ -f "${OUT_CS}/server.cfg" ]; then
    sed -i 's/^sv_lan .*/sv_lan 0/' "${OUT_CS}/server.cfg"
fi

# 2. Linux-совместимые liblist.gam и metamod/plugins.ini (без Windows-only .dll / ULTRAKILL)
if [ -f "${SRC_CS}/liblist.gam" ]; then
    cp -f "${SRC_CS}/liblist.gam" "${OUT_CS}/liblist.gam"
fi
if [ -f "${OUT_CS}/liblist.gam" ]; then
    if ! grep -q '^gamedll_linux ' "${OUT_CS}/liblist.gam"; then
        printf '\ngamedll_linux "addons/metamod/metamod_i386.so"\n' >> "${OUT_CS}/liblist.gam"
    fi
    sed -i 's|^gamedll_linux .*|gamedll_linux "addons/metamod/metamod_i386.so"|' "${OUT_CS}/liblist.gam"
fi

if [ -f "${SRC_CS}/addons/metamod/config.ini" ]; then
    cp -f "${SRC_CS}/addons/metamod/config.ini" "${OUT_CS}/addons/metamod/config.ini"
fi
cat > "${OUT_CS}/addons/metamod/plugins.ini" <<'EOF'
linux addons/amxmodx/dlls/amxmodx_mm_i386.so
linux addons/yapb/bin/yapb.so
EOF

# 3. AMX Mod X (конфиги, скомпилированные .amxx без ULTRAKILL, языки, gamedata, GeoIP, assets)
for sub in configs plugins assets; do
    if [ -d "${SRC_CS}/addons/amxmodx/${sub}" ]; then
        cp -rf "${SRC_CS}/addons/amxmodx/${sub}" "${OUT_CS}/addons/amxmodx/${sub}"
    fi
done
rm -f "${OUT_CS}/addons/amxmodx/plugins/ultrakill_"*.amxx \
      "${OUT_CS}/addons/amxmodx/configs/ultrakill.cfg" \
      "${OUT_CS}/addons/amxmodx/configs/plugins_ultrakill.ini"
for sub in data/lang data/gamedata data/GeoIP.dat; do
    if [ -e "${SRC_CS}/addons/amxmodx/${sub}" ]; then
        mkdir -p "$(dirname "${OUT_CS}/addons/amxmodx/${sub}")"
        cp -rf "${SRC_CS}/addons/amxmodx/${sub}" "${OUT_CS}/addons/amxmodx/${sub}"
    fi
done

# 4. YaPB (конфиги и графы навигации без ULTRAKILL)
if [ -d "${SRC_CS}/addons/yapb/conf" ]; then
    cp -rf "${SRC_CS}/addons/yapb/conf" "${OUT_CS}/addons/yapb/conf"
fi
if [ -d "${SRC_CS}/addons/yapb/data/graph" ]; then
    cp -rf "${SRC_CS}/addons/yapb/data/graph" "${OUT_CS}/addons/yapb/data/graph"
    rm -f "${OUT_CS}/addons/yapb/data/graph/uk_arena.graph"
fi

# 5. Карты из mapcycle.txt, WAD и общие игровые ресурсы (исключая клиентские models/custom_skins? Копируем, чтобы совпадал precache)
for sub in maps models sprites sound gfx overviews; do
    if [ -d "${SRC_CS}/${sub}" ]; then
        cp -rf "${SRC_CS}/${sub}" "${OUT_CS}/${sub}"
    fi
done
find "${OUT_CS}/maps" -maxdepth 1 \( -name 'uk_arena.*' -o -name '*.ztmp' -o -name '*.bak' -o -name '*.log' \) -delete 2>/dev/null || true
find "${OUT_CS}" -name '*.ztmp' -delete 2>/dev/null || true

for wad in "${SRC_CS}"/*.wad; do
    [ -f "${wad}" ] || continue
    base="$(basename "${wad}")"
    case "${base,,}" in
        tempdecal.wad|fulmaptex.wad) continue ;;
    esac
    cp -f "${wad}" "${OUT_CS}/${base}"
done

echo "[sync_overlay] Готово! Размер overlay:"
du -sh "${SCRIPT_DIR}/overlay" 2>/dev/null || true
