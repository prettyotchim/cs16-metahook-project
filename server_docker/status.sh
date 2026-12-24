#!/usr/bin/env bash
# ==============================================================================
# Counter-Strike 1.6 Server: Status & Diagnostics Script
# ==============================================================================
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "${SCRIPT_DIR}"

COMPOSE_CMD=""
if docker compose version &>/dev/null; then
    COMPOSE_CMD="docker compose"
elif command -v docker-compose &>/dev/null; then
    COMPOSE_CMD="docker-compose"
else
    echo "ОШИБКА: Docker Compose не найден!"
    exit 1
fi

CONTAINER_NAME="cs16-server"

echo "========================================================================"
echo "                     СТАТУС СЕРВЕРА CS 1.6                              "
echo "========================================================================"

${COMPOSE_CMD} ps

if docker ps --format '{{.Names}}' | grep -Eq "^${CONTAINER_NAME}\$"; then
    echo ""
    echo "--- Потребление ресурсов хоста ---"
    docker stats --no-stream --format "table {{.Name}}\t{{.CPUPerc}}\t{{.MemUsage}}\t{{.NetIO}}" "${CONTAINER_NAME}"

    echo ""
    echo "--- Последние 20 строк консольного журнала ---"
    ${COMPOSE_CMD} logs --tail=20 "${CONTAINER_NAME}"
    echo "========================================================================"
    echo "Полезные команды:"
    echo " - Живой просмотр логов:   ${COMPOSE_CMD} logs -f"
    echo " - Интерактивная консоль:  ./console.sh (выход: Ctrl+P, Ctrl+Q)"
    echo " - Остановка сервера:      ./stop.sh"
else
    echo ""
    echo "[!] Сервер остановлен. Для запуска используйте: ./start.sh"
fi
echo "========================================================================"
