# Counter-Strike 1.6 ReHLDS Docker-сервер (Linux x86_64)

Универсальный выделенный сервер для этой сборки на базе **ReHLDS**, **ReGameDLL**, **Metamod-R**, **AMX Mod X 1.10** и **YaPB**, синхронизируемый напрямую с общей папкой `../cstrike/` (без дублирования ассетов в репозитории и без Windows-only модулей / ULTRAKILL).

## Что внутри
- `Dockerfile` — чистый 32-битный runtime на `debian:bookworm-slim` + SteamCMD (HLDS AppID 90).
- `docker-compose.yml` — `network_mode: host`, `sys_ticrate 1000`, `CS_INSECURE=1` (обязательно для клиентов MetaHook), постоянные volumes `data/logs`, `data/amxx-logs`, `data/vault`.
- `sync_overlay.sh` — автоматически собирает `overlay/` из `../cstrike/` (30 карт из `mapcycle.txt`, `.wad`, ассеты, AMXX `.amxx` + конфиги, YaPB графы + конфиги, Linux `liblist.gam` и `metamod/plugins.ini`).
- `bin/` — 32-битные Linux `.so` бинарники (`hlds_linux`, `engine_i486.so`, `core.so`, `filesystem_stdio.so`, `cs.so`, `metamod_i386.so`, `amxmodx_mm_i386.so`, 13 модулей `.so`, `yapb.so`).
- `start.sh`, `stop.sh`, `status.sh`, `console.sh` — управление контейнером.

## Требования
- Linux `x86_64` (ARM не поддерживается).
- Docker Engine + Docker Compose v2.
- Перед первым запуском распакованный архив ассетов **`cs16-assets-v1.zip`** в **корень репозитория** (чтобы в `../cstrike/` были все 30 карт и ассеты).

## Быстрый старт (с нуля)
```bash
# 1. В корне репозитория скачайте и распакуйте ассеты (репозиторий публичный):
curl -fLO https://github.com/prettyotchim/cs16-metahook-project/releases/download/v1.0.0/cs16-assets-v1.zip
unzip -o cs16-assets-v1.zip -d .

# 2. Перейдите в server_docker/, при желании измените CS_RCON_PASSWORD в docker-compose.yml:
cd server_docker
chmod +x *.sh
./start.sh --build
```

## Обновление уже работающего сервера друга
Если старый Docker-сервер уже крутится на Linux:
1. Подтяните свежий репозиторий (`git pull`) и свежий `cs16-assets-v1.zip` в корень репозитория.
2. Скопируйте свои существующие `data/vault/` (если хотите сохранить старые сохранения/рекорды).
3. Выполните:
   ```bash
   cd server_docker
   ./stop.sh
   ./start.sh --build
   ```
4. Проверьте консоль: `./console.sh` (выход из attach без остановки контейнера: `Ctrl+P`, затем `Ctrl+Q`). В консоли проверьте `meta list` и `amxx list` — должны быть загружены `AMX Mod X` и `YaPB` (без ошибок и без ULTRAKILL).

## Полезные команды
- Статус: `./status.sh`
- Консоль HLDS: `./console.sh`
- Остановка: `./stop.sh`
- Подключение клиента: порт по умолчанию **`27015/udp`** (введите `IP:27015` в `start_game.bat` -> режим 2 или `connect IP:27015` в консоли игры).
- **Безопасность:** обязательно замените `CS_RCON_PASSWORD=change_me_rcon` в `docker-compose.yml` на свой пароль!
