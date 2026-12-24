#!/usr/bin/env bash
# ==============================================================================
# Counter-Strike 1.6 ReHLDS Docker Entrypoint Script
# ==============================================================================
set -euo pipefail

echo "========================================================================"
echo "          Starting Counter-Strike 1.6 ReHLDS Dedicated Server           "
echo "========================================================================"

HLDS_DIR="/opt/steam/hlds"
cd "${HLDS_DIR}"

# 1. Динамическое накатывание пользовательского оверлея (если каталог смонтирован и не пуст)
if [ -d "/overlay" ] && [ "$(ls -A /overlay 2>/dev/null)" ]; then
    echo "[entrypoint] Applying configuration and asset overlay from /overlay..."
    cp -rf /overlay/. "${HLDS_DIR}/"
    echo "[entrypoint] Overlay applied successfully."
fi

# 2. Обеспечение обязательных файлов GoldSrc / ReHLDS для предотвращения предупреждений и сбоев
mkdir -p "${HLDS_DIR}/cstrike"
touch "${HLDS_DIR}/cstrike/listip.cfg" "${HLDS_DIR}/cstrike/banned.cfg"

# Обеспечение AppID для работы сетевого стека Steam и мастер-серверов
echo "10" > "${HLDS_DIR}/steam_appid.txt"

# 3. Проверка и создание симлинка 32-битного Steam SDK (исправляет 'Unable to initialize Steam')
mkdir -p "${HOME}/.steam"
if [ ! -L "${HOME}/.steam/sdk32" ] || [ ! -e "${HOME}/.steam/sdk32" ]; then
    echo "[entrypoint] Linking Steam SDK32 runtime..."
    ln -sfn /opt/steam/linux32 "${HOME}/.steam/sdk32"
fi

# 4. Формирование аргументов командной строки HLDS
ARGS=(
    -game cstrike
    -console
    -norestart
    -timeout 3
    -pingboost "${CS_PINGBOOST:-1}"
    -sys_ticrate "${CS_SYS_TICRATE:-1000}"
    -port "${CS_PORT:-27015}"
    +maxplayers "${CS_MAXPLAYERS:-20}"
    +map "${CS_MAP:-de_dust2}"
    +sv_lan "${CS_LAN:-0}"
)

# Поддержка MetaHook клиентов: они запускаются с -insecure, сервер также должен быть -insecure
if [ "${CS_INSECURE:-1}" = "1" ]; then
    ARGS+=(-insecure)
fi

# Динамическая подстановка имени сервера
if [ -n "${CS_SERVER_NAME:-}" ]; then
    ARGS+=(+hostname "${CS_SERVER_NAME}")
fi

# Динамическая подстановка RCON-пароля
if [ -n "${CS_RCON_PASSWORD:-}" ]; then
    ARGS+=(+rcon_password "${CS_RCON_PASSWORD}")
fi

# Динамическая подстановка пароля на вход (приватный сервер)
if [ -n "${CS_PASSWORD:-}" ]; then
    ARGS+=(+sv_password "${CS_PASSWORD}")
fi

echo "[entrypoint] Server Configuration:"
echo "  - Port:        ${CS_PORT:-27015} (UDP)"
echo "  - Map:         ${CS_MAP:-de_dust2}"
echo "  - Max Players: ${CS_MAXPLAYERS:-20}"
echo "  - LAN Mode:    ${CS_LAN:-0} (0 = Internet/Friends, 1 = Local only)"
echo "  - Insecure:    ${CS_INSECURE:-1} (Required for MetaHook)"
echo "  - CPU MHz:     ${CPU_MHZ:-3000}"
echo "  - Ticrate:     ${CS_SYS_TICRATE:-1000} (pingboost: ${CS_PINGBOOST:-1})"
echo "========================================================================"

# Обработка предварительных сигналов на этапе инициализации
trap 'echo "[entrypoint] Interrupted before server launch. Exiting..."; exit 130' INT
trap 'echo "[entrypoint] Terminated before server launch. Exiting..."; exit 143' TERM

# 5. Передача управления процессу hlds_run:
# hlds_run заменяет шелл (становится PID 1), сохраняет TTY для интерактивной консоли
# и благодаря встроенному 'trap "$SIGINT_ACTION" INT TERM' корректно перехватывает
# SIGTERM от Docker при остановке контейнера, завершая hlds_linux без зависаний.
echo "[entrypoint] Executing: ./hlds_run ${ARGS[*]} $*"
exec ./hlds_run "${ARGS[@]}" "$@"
