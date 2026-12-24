#!/usr/bin/env bash
# ==============================================================================
# Counter-Strike 1.6 Server: Start / Build Script
# ==============================================================================
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "${SCRIPT_DIR}"

# 1. Проверка наличия Docker и Compose
if ! command -v docker &>/dev/null; then
    echo "ОШИБКА: Docker не установлен или не найден в PATH!"
    echo "Установите Docker: https://docs.docker.com/engine/install/"
    exit 1
fi

COMPOSE_CMD=""
if docker compose version &>/dev/null; then
    COMPOSE_CMD="docker compose"
elif command -v docker-compose &>/dev/null; then
    COMPOSE_CMD="docker-compose"
else
    echo "ОШИБКА: Docker Compose не найден (требуется 'docker compose' или 'docker-compose')!"
    exit 1
fi

# 2. Создание каталогов для постоянных данных и синхронизация overlay из ../cstrike
mkdir -p data/logs data/amxx-logs data/vault overlay
if [ -x "./sync_overlay.sh" ] || [ -f "./sync_overlay.sh" ]; then
    chmod +x ./sync_overlay.sh
    ./sync_overlay.sh
fi

# 3. Обработка аргументов запуска
REBUILD=0
if [[ "${1:-}" == "--build" || "${1:-}" == "-b" ]]; then
    REBUILD=1
fi

echo "========================================================================"
echo "      Counter-Strike 1.6 ReHLDS Dedicated Server Management             "
echo "========================================================================"

if [[ "${REBUILD}" -eq 1 ]] || ! docker image inspect cs16-server:latest &>/dev/null; then
    echo "[start.sh] Сборка Docker-образа cs16-server:latest..."
    ${COMPOSE_CMD} build
fi

echo "[start.sh] Запуск сервера в фоновом режиме..."
${COMPOSE_CMD} up -d

echo "========================================================================"
echo " Сервер успешно запущен!"
echo " - Статус контейнера:       ./status.sh"
echo " - Консоль сервера (HLDS):  ./console.sh"
echo " - Остановка сервера:       ./stop.sh"
echo "========================================================================"
