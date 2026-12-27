# Counter-Strike 1.6 ReHLDS Docker-сервер (Linux x86_64)

Универсальный выделенный сервер для этой сборки на базе **ReHLDS**, **ReGameDLL**, **Metamod-R**, **AMX Mod X 1.10** и **YaPB**, синхронизируемый напрямую с общей папкой `../cstrike/` (без дублирования ассетов в репозитории и без Windows-only модулей / ULTRAKILL).

## Что внутри
- `Dockerfile` — чистый 32-битный runtime на `debian:bookworm-slim` + SteamCMD (HLDS AppID 90).
- `docker-compose.yml` — `network_mode: host`, `sys_ticrate 1000`, `CS_INSECURE=1` (обязательно для клиентов MetaHook), постоянные volumes `data/logs`, `data/amxx-logs`, `data/vault`.
- `sync_overlay.sh` — автоматически собирает `overlay/` из `../cstrike/` (29 карт из `mapcycle.txt`, `.wad`, ассеты, AMXX `.amxx` + конфиги, YaPB графы + конфиги, Linux `liblist.gam` и `metamod/plugins.ini`).
- `bin/` — 32-битные Linux `.so` бинарники (`hlds_linux`, `engine_i486.so`, `core.so`, `filesystem_stdio.so`, `cs.so`, `metamod_i386.so`, `amxmodx_mm_i386.so`, 13 модулей `.so`, `yapb.so`).
- `start.sh`, `stop.sh`, `status.sh`, `console.sh` — управление контейнером.

## Требования
- Linux `x86_64` (ARM не поддерживается).
- Docker Engine + Docker Compose v2.
- Перед первым запуском распакованный архив ассетов **`cs16-assets-v1.zip`** в **корень репозитория** (чтобы в `../cstrike/` были все 29 карт и ассеты).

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

> **Обновление 2026-12-27 (+4 AWP CS:GO скина в `cs16-assets-v1.zip`, фиксы `crosshair.dll` и `spec_xray.dll`):**
> **Нужно подтянуть `git pull`, перекачать и распаковать обновлённый `cs16-assets-v1.zip` (`1185` файлов, `302.58 МБ`, SHA256 `e2d28d2d81173b24f173f4390c6d126d6cac953530001f6b2ce8da1a27a14467`) и перезапустить контейнер** (`--build` не нужен).
> - В `cs16-assets-v1.zip` добавлены 4 модели `cstrike/models/custom_skins/awp/{csgo_shore_girl,csgo_witchblades,csgo_grave_house,csgo_slaughter_house}/v_awp.mdl` (`custom_fog.amxx` прекэшит их динамически).
> - Обновлены клиентские плагины `master_menu.dll` (вкладка CS:GO для AWP), `crosshair.dll` (1 px фикс вертикальной линии AWP/Scout) и `spec_xray.dll` (отключение X-Ray при смерти локального игрока + FOV/zoom-зависимый масштаб 2D-боксов).
>
> **Обновление 2026-12-27 (чистые ванильные дефолтные скины/звуки + CS:GO/CS2 скины и звуки `csgo_fire`):**
> **Нужно подтянуть `git pull`, перекачать и распаковать обновлённый `cs16-assets-v1.zip` (`1181` файл, `300.10 МБ`, SHA256 `e053e216f8c5d17576a0f4de5b2bd3c5fb9702fe3a1dd477324dad66fd983df2`) и перезапустить контейнер** (`--build` не нужен).
> - Из `cs16-assets-v1.zip` удалены 10 заменённых `cstrike/models/v_*.mdl` (`ak47`, `awp`, `deagle`, `famas`, `glock18`, `knife`, `m3`, `m4a1`, `scout`, `usp`); добавлены 14 моделей CS:GO/CS2 + 82 BMP-раскраски, 8 звуков `cstrike/sound/weapons/csgo_fire/*.wav` (теперь прекэшатся в `custom_fog.amxx`) и 227 foley-звуков (`22050 Hz` mono).
> - Обновлён `cstrike/addons/amxmodx/plugins/custom_fog.amxx` (плюс клиентские `master_menu.dll`, `crosshair.dll` и дефолтные бинды в `master_menu.ini`).
>
> **Обновление 2026-12-27 (фикс `asuka_white.mdl` в `cs16-assets-v1.zip`):**
> **Сервер обновлять/перезапускать НЕ обязательно** — изменена только клиентская анимация модели `cstrike/models/player/asuka_white/asuka_white.mdl` (`3 499 836` Б, пересобрана в нативную 3×3 `numblends = 9` сетку pitch+yaw ±90°; `cs16-assets-v1.zip`: `858` файлов, `287.98 МБ`, SHA256 `8dee808a39717e6be83702ef58ced136a13aa531594d4a5d12fca3ce6a90ba46`). Остальные 857 файлов архива не менялись.
>
> **Обновление 2026-12-27 (4 кастомные карты Flying Scoutsman в `cs16-assets-v1.zip`):**
> **Нужно перекачать и распаковать обновлённый `cs16-assets-v1.zip` поверх корня репозитория и перезапустить контейнер** (`Dockerfile` не менялся — `--build` не нужен).
> - В `cs16-assets-v1.zip` добавлены `109` файлов для `de_lake_csgo`, `de_safehouse_csgo`, `go_dizzy` и `scoutzknivez_oasis` (ранее при выборе этих карт сервер молча перекидывал на `de_dust2`).
> - В `cstrike/maps/de_lake_csgo.res` исправлен регистр `barstool01.mdl` → `BarStool01.mdl` (совпадает с `de_lake_csgo.bsp` и именем файла на диске на Linux `ext4`).
> - Команды обновления сервера: `git pull` → скачать и распаковать `cs16-assets-v1.zip` (`unzip -o cs16-assets-v1.zip -d .` в корне репозитория, не трогая `data/vault/` и `docker-compose.yml`) → `cd server_docker && ./stop.sh && ./start.sh`.
>
> **Обновление 2026-12-27 (фикс фантомного ВХ / `spec_xray.dll`):**
> **Сервер обновлять, пересобирать или перезапускать НЕ требуется** — ассеты `cs16-assets-v1.zip`, `Dockerfile` и серверные `.amxx` не менялись.
> - Проблема «фантомных» статичных рамок/скелетов в мультиплеере исправлена **полностью на клиенте** (`cstrike/metahook/plugins/spec_xray.dll` — проверка актуальности снапшотов `messagenum`, сохранение `deadAtMessageNum` до нового снапшота при респавне, фикс процедурной анимации ног и очистки пустых слотов). Всем игрокам достаточно подтянуть обновление с GitHub (`git pull` или заменить `spec_xray.dll` + `Unblock-File`).
> - **Параметр `caster_pvs_unblock` менять НЕ обязательно:**
>   - `caster_pvs_unblock 1` *(по умолчанию, рекомендуется)* — живые игроки **не** видят врагов за пределами PVS (без фантомов), кроме временных Kill-Pulse / VIP Bounty / Escalation Spawn Box; мёртвые и наблюдатели видят всех по всей карте.
>   - `caster_pvs_unblock 2` *(только если нужно специально)* — полный ВХ по всей карте **для живых игроков** (пропишите `caster_pvs_unblock 2` в `cstrike/server.cfg` или в консоли сервера и перезапустите / `changelevel`). Если такой режим не нужен — ничего на сервере трогать не надо.
>
> **Обновление 2026-12-26 (AMXX `gamedata` / модуль `hamsandwich` для режимов):**
> Тяжёлые ассеты `cs16-assets-v1.zip` и `Dockerfile` **НЕ менялись** — перекачивать архив и пересобирать образ (`--build`) не требуется.
> **Что обновлено для сервера:**
> - `cstrike/addons/amxmodx/data/gamedata/` (803 `.txt`-файла, ~1.8 МБ) — добавлены в репозиторий. Без этой папки на сервере не запускается модуль **`hamsandwich`**, из-за чего не загружаются режимы (`mode_escalation`, `mode_scoutsman`, `mode_snowball`, `mode_retake`, `mode_coordinator`) и часть других плагинов (`csdm_core`, `custom_fog`, `dm_upgrades`, `ability_push`, `ability_recall`, `anime_hit_effect`, `meta_crosshair`).
> - `server_docker/sync_overlay.sh` — теперь копирует `data/gamedata` в `overlay/cstrike/addons/amxmodx/data/gamedata` (строго `LF`).
> - *(Для Windows-клиентов в `.gitattributes` дополнительно зафиксировано `cstrike/metahook/gamedata/*.json binary`, чтобы `git clone` с `core.autocrlf=true` не ломал SHA-256 каталога MetaHook.)*
>
> **Обновление 2026-12-26 (оптимизация под высокий пинг 120–220 мс):**
> Тяжёлые ассеты `cs16-assets-v1.zip` и `Dockerfile` **НЕ менялись** — перекачивать архив и пересобирать образ (`--build`) не требуется.
> **Что обновлено для сервера:**
> - `cstrike/addons/amxmodx/plugins/*.amxx` (+ `.sma`): `custom_fog`, `dm_upgrades`, `csdm_core`, `mode_escalation`, `mode_retake`, `ability_push`, `ability_phase`, `ability_teleport`, `ability_recall`, `mode_snowball` (`MSG_ONE_UNRELIABLE` для счётчика урона и `DMKP`/`VIPB`, `MSG_PVS` вместо `MSG_BROADCAST`, нативный `pev_oldbuttons &= ~IN_JUMP` для bhop, убраны пустой `FM_AddToFullPack` и дубли `client_cmd`).
> - `cstrike/game.cfg`: `mp_infinite_ammo "2"`, `sv_enablebunnyhopping "1"` (`sv_autobunnyhopping` остаётся `"0"` для личного переключателя).
> - `cstrike/server.cfg`: `sv_minupdaterate 60`, `sv_unlagsamples 3`, `sv_rehlds_local_gametime 1` (`sv_lan 1` сохранён для локального Windows-запуска).
> - `server_docker/sync_overlay.sh`: автоматически выставляет `sv_lan 0` в `overlay/cstrike/server.cfg` (строго `LF`).
> - `server_docker/docker-compose.yml` и `server_docker/entrypoint.sh`: `CS_PINGBOOST=3` (`NET_Sleep_Timeout` — просыпается мгновенно при приходе UDP-пакета).

### Пошаговая инструкция (для человека и AI-агента)
1. **Не перезатирайте** свой `CS_RCON_PASSWORD`, `CS_PORT`, `CS_MAP` и `server_docker/data/vault/`.
   *(Если меняли `server_docker/docker-compose.yml` локально — сначала сохраните свой пароль/параметры или просто поменяйте в нём `CS_PINGBOOST=1` на `CS_PINGBOOST=3`.)*
2. Подтяните изменения:
   ```bash
   git pull
   chmod +x server_docker/*.sh
   ```
   *(Если `server_docker/` обновляется копированием без Git — скопируйте папку `cstrike/addons/amxmodx/data/gamedata/`, обновлённый `server_docker/sync_overlay.sh`, а при обновлении со старой версии также перечисленные выше 10 `.amxx`, `cstrike/game.cfg`, `cstrike/server.cfg`, `server_docker/entrypoint.sh` и смените `CS_PINGBOOST=3` в `docker-compose.yml`.)*
3. Перезапустите контейнер (`start.sh` сам вызовет `./sync_overlay.sh` и `docker compose up -d`):
   ```bash
   cd server_docker
   ./stop.sh
   ./start.sh
   ```
   *(При обновлении со старого релиза с изменением `Dockerfile` используйте `./start.sh --build`.)*
4. Проверьте в консоли (`./console.sh`, выход без остановки: `Ctrl+P`, затем `Ctrl+Q`):
   - `sv_lan` → должно быть **`0`**
   - `sv_enablebunnyhopping` → **`1`**
   - `mp_infinite_ammo` → **`2`**
   - `sv_unlagsamples` → **`3`**
   - `sv_minupdaterate` → **`60`**
   - `sv_rehlds_local_gametime` → **`1`**
   - `stats` → проверьте CPU и FPS сервера (~1000). Если на общем ПК (например, вместе с Minecraft) при `CS_PINGBOOST=3` вырастет нагрузка на CPU — смените `CS_PINGBOOST=2` и перезапустите `./stop.sh && ./start.sh`.
   - `meta list`, `amxx modules` и `amxx list` — модуль `hamsandwich` имеет статус `running`, без ошибок `RegisterHam` / `failed to load` (в том числе для `mode_escalation.amxx`, `mode_scoutsman.amxx`, `mode_snowball.amxx`) и без ULTRAKILL.
5. **Опционально (для друга во Владивостоке):** если на сервере активен VPN, проверьте, не перехватывает ли он трафик Tailscale (`100.64.0.0/10`) — исключение Tailscale/CS из VPN может сильно снизить пинг для удалённых игроков.

## Полезные команды
- Статус: `./status.sh`
- Консоль HLDS: `./console.sh`
- Остановка: `./stop.sh`
- Подключение клиента: порт по умолчанию **`27015/udp`** (введите `IP:27015` в `start_game.bat` -> режим 2 или `connect IP:27015` в консоли игры).
- **Безопасность:** обязательно замените `CS_RCON_PASSWORD=change_me_rcon` в `docker-compose.yml` на свой пароль!
