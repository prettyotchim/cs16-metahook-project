# Docker-сервер Counter-Strike 1.6 ReHLDS (Linux x86_64)

[English](README_SERVER.md) · **Русский**

Выделенный Linux-сервер на базе **ReHLDS**, **ReGameDLL**, **Metamod-R**, **AMX Mod X 1.10** и **YaPB**. Синхронизируется напрямую с родительской папкой `../cstrike/` без дублирования ассетов и без Windows `.dll`.

## Требования
- Linux `x86_64` (ARM не поддерживается).
- Docker Engine + Docker Compose v2.
- Архив ассетов `cs16-assets-v1.zip`, распакованный в **корень репозитория** (чтобы в `../cstrike/` были все 36 карт и ассеты).

## Быстрый старт
```bash
# 1. В корне репозитория скачайте и распакуйте ассеты:
curl -fLO https://github.com/prettyotchim/cs16-metahook-project/releases/download/v1.0.0/cs16-assets-v1.zip
unzip -o cs16-assets-v1.zip -d .

# 2. Задайте свой CS_RCON_PASSWORD в server_docker/docker-compose.yml и запустите:
cd server_docker
chmod +x *.sh
./start.sh --build
```

Подключение игроков: **`IP_СЕРВЕРА:27015`** (режим `[2]` в `start_game.bat` или `connect IP:27015` в консоли).

## Команды управления
- `./start.sh` / `./start.sh --build` — синхронизация `overlay/` и запуск контейнера
- `./status.sh` — статус контейнера
- `./console.sh` — консоль HLDS (выход без остановки: `Ctrl+P`, затем `Ctrl+Q`)
- `./stop.sh` — остановка контейнера

## Обновление существующего сервера
1. Сохраните свой `CS_RCON_PASSWORD`, `CS_PORT`, `CS_MAP` в `docker-compose.yml` и папку `data/vault/`.
2. Подтяните обновления:
   ```bash
   git pull
   chmod +x server_docker/*.sh
   ```
   *(Если обновлялся архив ассетов, перераспакуйте `cs16-assets-v1.zip` в корень репозитория.)*
3. Перезапустите (`--build` нужен только при изменении `Dockerfile`):
   ```bash
   cd server_docker
   ./stop.sh
   ./start.sh
   ```
4. Проверьте в `./console.sh`:
   - `sv_lan` → `0` (проставляется автоматически в `sync_overlay.sh`)
   - `sv_enablebunnyhopping` → `1`, `mp_infinite_ammo` → `2`
   - `sv_unlagsamples` → `3`, `sv_minupdaterate` → `60`, `sv_rehlds_local_gametime` → `1`
   - `meta list`, `amxx modules` (модуль `hamsandwich` запущен), `amxx list` (без ошибок загрузки)
   - `stats` (~1000 FPS; если при `CS_PINGBOOST=3` высокая нагрузка на CPU, переключите на `2`)

## Важные заметки
- **`CS_INSECURE=1`** обязателен для клиентов MetaHook.
- **`caster_pvs_unblock`** по умолчанию равен `1` (честный режим: живые видят только Kill-Pulse / Bounty / Escalation Spawn Box; мёртвые и наблюдатели видят всех). Значение `2` включает полный X-Ray для живых.
- **Безопасность:** обязательно замените `CS_RCON_PASSWORD=change_me_rcon` в `docker-compose.yml`.

## Что внутри
- `Dockerfile` — 32-битный `debian:bookworm-slim` + SteamCMD (HLDS AppID 90).
- `docker-compose.yml` — `network_mode: host`, `sys_ticrate 1000`, постоянные volumes `data/{logs,amxx-logs,vault}`.
- `sync_overlay.sh` — сборка `overlay/` из `../cstrike/` (карты, WAD, ассеты, AMXX + `data/gamedata/`, YaPB графы/конфиги, Linux `liblist.gam` и `metamod/plugins.ini`).
- `bin/` — 32-битные Linux `.so` (`hlds_linux`, `engine_i486.so`, `cs.so`, `metamod_i386.so`, `amxmodx_mm_i386.so`, 13 модулей, `yapb.so`).
