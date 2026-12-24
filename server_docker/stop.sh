#!/usr/bin/env bash
# ==============================================================================
# Counter-Strike 1.6 Server: Graceful Stop Script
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

if ! docker ps --format '{{.Names}}' | grep -Eq "^${CONTAINER_NAME}\$"; then
    echo "[stop.sh] Контейнер ${CONTAINER_NAME} не запущен."
    exit 0
fi

echo "[stop.sh] Плавная остановка сервера ReHLDS (ожидание сохранения логов)..."
${COMPOSE_CMD} stop

echo "[stop.sh] Сервер успешно остановлен."
