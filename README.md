# Counter-Strike 1.6 — MetaHookSv + ReHLDS Custom Build

Полный **оверлей поверх установленной в Steam Counter-Strike 1.6 (HL25, 25th Anniversary, build ≥ 9884)** с единым ImGui-меню, шейдерами мира, Valorant HUD, X-Ray для спектаторов, кастомным прицелом, скинами (`csldr` `studio_fastpath`), режимами CSDM / Retake / Escalation / DM Upgrades, 29 картами, локальным двухпроцессным сервером ReHLDS и готовым Docker-сервером для Linux.

> **Важно:** репозиторий хранит лёгкий runtime/код/конфиги (`~108 МБ`). Тяжёлые ассеты (29 карт + 3 арены Escalation + 4 кастомные карты Flying Scoutsman + `de_dust2_2x2_xmas`, скины + CS:GO/CS2 раскраски, текстуры, звуки `csgo_fire` / foley, skyboxes — **1185 файлов**, 302.58 МБ в zip) упакованы в Release-архив **`cs16-assets-v1.zip`**, чтобы репозиторий оставался быстрым и не упирался в лимиты Git LFS.

> **Последнее обновление (2026-12-27) — +4 AWP CS:GO скина + фиксы `crosshair.dll` и `spec_xray.dll` (`cs16-assets-v1.zip`):**
> В Release-архиве **`cs16-assets-v1.zip`** (`v1.0.0`, `1185` файлов, `302.58 МБ`, SHA256 `e2d28d2d81173b24f173f4390c6d126d6cac953530001f6b2ce8da1a27a14467`):
> - Добавлены 4 модели `v_awp.mdl` (`csgo_shore_girl`, `csgo_witchblades` с перенаправленными ванильными звуками `ev5004`, `csgo_grave_house`, `csgo_slaughter_house`), добавлены во вкладку **CS:GO** для AWP в `master_menu.dll`.
> - В `crosshair.dll` исправлено смещение вертикальной линии прицела AWP/Scout на 1 px (`x = w/2`, нахлёст `gap` `+6` → `+2`).
> - В `spec_xray.dll` X-Ray отключается для мёртвого локального игрока до респавна (`SpecXRay_IsLocalPlayerDead()`, для наблюдателей остаётся активен) и добавлен FOV/zoom-зависимый расчёт 2D-боксов (`g_flProjScaleY`).
> - Ранее в `cs16-assets-v1.zip`: удалены 10 заменённых локальных `cstrike/models/v_*.mdl` (сохранены ванильные модели/звуки HL25), добавлены 14 базовых моделей CS:GO/CS2 + 82 BMP-раскраски (без `deagle/csgo_sasek`), 8 звуков `cstrike/sound/weapons/csgo_fire/*.wav` и 227 foley-звуков (`22050 Hz` mono).
> - В `cstrike/metahook/configs/master_menu.ini` и `map_menu.ini` предвыбраны стартовые скины (`Butterfly | Doppler Sapphire`, `AK-47 | Point Disarray`, `M4A4 | Howl`, `AWP | Dragon Lore`, `Deagle | Code Red`, `Bucky` M3, `custom` USP/Glock-18/Scout/FAMAS) и `inspect_key=f`; ванильные `v_*.mdl` не заменяются, а `default` остаётся доступен в меню `L → Скины`.
> - В `cstrike/metahook/configs/master_menu.ini` заданы бинды способностей (`bind_phase=q`, `bind_push=shift`, `bind_teleport=v`, `bind_wall=z`, `bind_recall=c`, `bind_thirdperson=e`, `key=69`); в `master_menu.dll` дефолт стенки исправлен с `ctrl` на `z` + добавлено автовосстановление `ctrl → +duck`, если в старом `config.cfg` остался двойной бинд на `ability_wall`.
> - Клиентам и серверу нужно перекачать `cs16-assets-v1.zip` и обновить `master_menu.dll` / `crosshair.dll` / `spec_xray.dll` / `custom_fog.amxx` (подробности в [разделе 4.1](#41-обновление-уже-установленного-сервера-и-клиента-для-ai-агента)).

---

## Что входит в сборку

- **Единое главное меню `master_menu.dll` (клавиша `L`):** вкладки *Прицел*, *Визуалы*, *Мир*, *Интерфейс*, *Карты* (с превью), *Матч / CSDM*, *Оружие и боты*, *Способности*, *Скины* (3D превью), *Настройки*.
- **Визуальные и HUD-плагины MetaHookSv:**
  - `world_mod.dll` — цветокоррекция, ночь/закат/асфальт, туман, вода/лужи, Tron Neon Grid, Motion Blur.
  - `valorant_hud.dll` — киберспортивный HUD, киллфид, аватарки Steam, CS2-style End-of-Match lineup с Mixamo-эмоциями (`emotes.bin`).
  - `spec_xray.dll` — 3D OBB, скелет, хитбоксы головы, лучи трассировки для наблюдателей.
  - `crosshair.dll` — кастомный прицел, Follow Recoil, RGB Chroma.
  - `map_menu.dll`, `frametime.dll`.
- **CSLDR ([mikkokko/csldr](https://github.com/mikkokko/csldr)):** лежит в `extras/csldr/client.dll` и безопасно устанавливается скриптом с автоматическим бэкапом оригинального `client.dll` → `client_orig.dll` (даёт `studio_fastpath` GPU-ускорение скинов, `viewmodel_fov`, `cl_bob*`).
- **Серверный стек:** ReHLDS + ReGameDLL (`mp.dll` / `cs.so`) + Metamod-R + AMX Mod X 1.10 + YaPB (боты) + режимы **CSDM**, **Retake**, **Escalation**, **DM Upgrades**, способности (**Phase**, **Push**, **Recall**, **Teleport**).
- **29 карт** из `cstrike/mapcycle.txt` + **3 арены Escalation** (`gauntlet_arena`, `gauntlet_aqueduct`, `gauntlet_foundry`) с превью и навигационными графами `.graph` (примечание: у `de_svo` отсутствуют `.spawns.cfg` и `.png`, CSDM использует стандартные спавны карты).
- **Стартовый конфиг:** `cstrike/metahook/configs/master_menu.ini` и `map_menu.ini` предвыбирают набор стартовых скинов (при этом ванильные `v_*.mdl` и пункт `default` в меню сохранены) и `inspect_key=f`; бинд стенки установлен на `z` (в `master_menu.dll` исправлен дефолт и добавлено автовосстановление `ctrl → +duck` от старых двойных биндов). `config.cfg` / `userconfig.cfg` / `csdm_user.cfg` не отслеживаются в Git, чтобы не перезатирать личные бинды и громкость игроков (`volume` настраивается в `L → Настройки → Аудио`). `autoexec.cfg` содержит только `hud_fastswitch "1"` и `exec userconfig.cfg`.
  - *Если на слабом GPU или Steam Deck просядет FPS или не нужен Motion Blur*, откройте меню клавишей **`L`** → вкладка *Мир* и отключите *Master Switch* / *Motion Blur*.

---

## 1. Установка на Windows (поверх чистой Steam CS 1.6)

### Критические требования
1. **НЕ переключайте** Steam CS 1.6 на ветку `steam_legacy`! Нужна актуальная версия HL25 (`hw.dll` от 2024+).
2. **НЕ заменяйте** `steam_api.dll` в корне `Half-Life\` (версия ReHLDS изолирована в `rehlds_server\`).
3. **Не подписывайте** `.dll` самоподписанными сертификатами и не запускайте `cs16_launcher.exe` на Windows 11 с включённым **Smart App Control** — используйте **`run_game.vbs`** или **`start_game.bat`**.

### Шаги установки
1. Скопируйте содержимое репозитория **поверх** вашей папки `...\Steam\steamapps\common\Half-Life\` (не удаляя ванильные файлы Steam!).
2. Запустите **`install_windows.bat`** — он сам скачает **`cs16-assets-v1.zip`** из [Releases (`v1.0.0`)](https://github.com/prettyotchim/cs16-metahook-project/releases/tag/v1.0.0) (репозиторий публичный; при наличии `gh` использует `gh`, иначе `curl.exe` / PowerShell), либо положите архив заранее в корень `Half-Life\`.
3. Запустите **`install_windows.bat`** — он сам:
   - проверит наличие HL25 (`hl.exe`, `hw.dll`, `cstrike\`),
   - **сохранит** ваш родной `cstrike\cl_dlls\client.dll` в `client_orig.dll` и установит CSLDR,
   - распакует (или скачает через `gh`) `cs16-assets-v1.zip`,
   - создаст NTFS-junction ссылки `rehlds_server\{cstrike,valve}`,
   - создаст `server_ip.txt` (`127.0.0.1:27016`),
   - снимет блокировку `Zone.Identifier` (`Unblock-File`) со всех `.dll`/`.exe`.
4. **Запуск:**
   - **`run_game.vbs`** — мгновенный старт одиночной игры в 2 процесса (ReHLDS на порту `27016` + MetaHook клиент, чистый выход при закрытии игры, безопасно для Win11 SAC).
   - **`start_game.bat`** — меню выбора из 3 режимов: `[1]` Одиночная с ботами (`27016`), `[2]` Подключение к серверу друга (`IP:Port`), `[3]` Главное меню.
   - В игре нажмите **`L`** для открытия Master Menu.

---

## 2. Установка на Linux (Steam Proton)

MetaHookSv и клиентские `.dll` собраны под Windows, поэтому клиент на Linux запускается через **Steam Proton (Experimental / 9.x / GE-Proton)**.

1. Скопируйте содержимое репозитория и распакуйте **`cs16-assets-v1.zip`** поверх папки `Half-Life/` (обычно `~/.local/share/Steam/steamapps/common/Half-Life/`).
2. Запустите в корне `Half-Life/` скрипт подготовки:
   ```bash
   chmod +x setup_proton.sh launch_proton.sh cs_menu.sh
   ./setup_proton.sh
   ```
   Он создаст POSIX-симлинки для `rehlds_server/`, скопирует шрифты `Segoe UI` из `cstrike/fonts/` в префикс Proton (чтобы не было квадратов вместо текста), безопасно забэкапит `client.dll` → `client_orig.dll` и установит CSLDR.
3. В Steam → Counter-Strike → *Свойства*:
   - **Совместимость:** принудительно включить **Proton Experimental** / **Proton 9.x**.
   - **Параметры запуска:**
     ```bash
     "/полный/путь/к/Half-Life/launch_proton.sh" %command%
     ```
4. Запускайте через Steam — откроется меню `cs_menu.sh` (`zenity`/`kdialog`/`yad` или fallback на `cs16_launcher.exe -gui`).
   - *Примечание:* на некоторых драйверах OpenGL под Wine/Proton 3D-превью скинов или постобработка `world_mod` могут вести себя иначе, чем на Windows — при артефактах отключите эффекты во вкладке *Мир* меню **`L`**.

---

## 3. Выделенный Docker-сервер на Linux (`server_docker/`)

Подробная инструкция: [server_docker/README_SERVER.md](server_docker/README_SERVER.md).

Коротко:
1. В корне репозитория должны быть распакованы ассеты (`cs16-assets-v1.zip`).
2. Перейдите в `server_docker/`, задайте свой `CS_RCON_PASSWORD` в `docker-compose.yml` и выполните:
   ```bash
   cd server_docker
   chmod +x *.sh
   ./start.sh --build
   ```
3. Скрипт `sync_overlay.sh` автоматически соберёт `overlay/` из общей папки `../cstrike/` (все 29 карт, AMXX, YaPB, конфиги, Linux `liblist.gam` и `metamod/plugins.ini` — без Windows `.dll`).
4. Подключение друзей: **`IP_СЕРВЕРА:27015`** (режим `[2]` в `start_game.bat` или `connect IP:27015` в консоли).

---

## 4. Чеклист для AI-агента (установка)

Если пользователь дал вам ссылку на этот репозиторий для установки:
1. Убедитесь, что у пользователя установлена **Steam CS 1.6 (HL25, не `steam_legacy`)** (репозиторий публичный, авторизация не требуется).
2. Не удаляйте ванильные файлы Steam (`hl.exe`, `hw.dll`, `steam_api.dll`, `valve/`, `platform/`, `cstrike_hd/`).
3. Склонируйте или распакуйте репозиторий в целевую папку `Half-Life/` (без перезаписи `steam_api.dll` в корне!).
4. Скачайте Release-архив `v1.0.0` → `cs16-assets-v1.zip` и распакуйте в корень `Half-Life/`.
5. **Windows:** выполните `install_windows.bat --no-pause` (проверьте, что `cstrike/cl_dlls/client_orig.dll` создан, `rehlds_server/{cstrike,valve}` junctions созданы, `Unblock-File` выполнен). Для запуска рекомендуйте `run_game.vbs` или `start_game.bat` (не `cs16_launcher.exe` на Win11 с SAC).
6. **Linux-клиент (Proton):** выполните `./setup_proton.sh`, настройте Launch Options `"<HL>/launch_proton.sh" %command%` и Proton Experimental / 9.x.
7. **Linux-сервер (Docker):** выполните `cd server_docker && chmod +x *.sh && ./start.sh --build` (при обновлении существующего сервера предварительно сохраните `data/vault/` и выполните `./stop.sh`). Напомните сменить `CS_RCON_PASSWORD`.
8. Проверьте целостность карт при необходимости: `python tools/bsp_deps.py full --hl . --mapcycle cstrike/mapcycle.txt`.
9. Сборка из исходников описана в [BUILD.md](BUILD.md).

### 4.1 Обновление уже установленного сервера и клиента (для AI-агента)

Если у пользователя **уже установлена** сборка и/или запущен Linux Docker-сервер (до обновления от 2026-12-27 со Scoutsman-картами), нужно подтянуть репозиторий **и** распаковать обновлённый `cs16-assets-v1.zip` (если нужны 4 кастомные карты Flying Scoutsman; переустанавливать CSLDR **не нужно**):

1. **Что именно обновилось:**
   - **2026-12-27 — Ванильные дефолтные модели/звуки, дефолтные бинды и CS:GO/CS2 скины:**
     - Из `cs16-assets-v1.zip` (`1181` файл, `300.10 МБ`, SHA256 `e053e216f8c5d17576a0f4de5b2bd3c5fb9702fe3a1dd477324dad66fd983df2`) удалены 10 заменённых `cstrike/models/v_*.mdl` (`ak47`, `awp`, `deagle`, `famas`, `glock18`, `knife`, `m3`, `m4a1`, `scout`, `usp`); добавлены 14 моделей CS:GO/CS2 + 82 BMP-раскраски, 8 звуков `cstrike/sound/weapons/csgo_fire/*.wav` и 227 foley-звуков (`22050 Hz` mono).
     - Обновлены `master_menu.dll` (paint-override для `csldr`, перенаправление звуков выстрелов CS:GO/CS2), `crosshair.dll` (игнор `SK:`), `custom_fog.amxx` (`precache_sound` для `csgo_fire/`, синк `SK:`) и репозиторный `master_menu.ini` (бинды способностей: `q`/`shift`/`v`/`z`/`c`, 3-е лицо `e`, стенка перенесена с `ctrl` на `z`; `inspect_key=` пустой).
     - На сервере: `git pull` → распаковать обновлённый `cs16-assets-v1.zip` поверх корня → `cd server_docker && ./stop.sh && ./start.sh`.
     - Если у клиента ранее распаковывался старый архив с заменёнными `v_*.mdl`, для возврата ванильных моделей выполните проверку целостности файлов в Steam (затем при необходимости повторно запустите `install_windows.bat` для возврата `csldr`).
   - **2026-12-27 — Фикс `asuka_white.mdl` (3×3 pitch + yaw) в `cs16-assets-v1.zip`:**
     - В Release-архиве **`cs16-assets-v1.zip`** (`v1.0.0`, `858` файлов, `287.98 МБ`, SHA256 `8dee808a39717e6be83702ef58ced136a13aa531594d4a5d12fca3ce6a90ba46`) обновлён `cstrike/models/player/asuka_white/asuka_white.mdl` (`3 499 836` Б, SHA256 `24ffbcba47c01ead2ffb1076a7d36d6bfb08c4100284ae47179c37337e4fb623`): 62 `2-blend` блока (119 последовательностей) пересобраны в нативную CS 1.6 сетку `numblends = 9` (pitch `UP / MID / DOWN` × yaw `+90° / 0° / -90°` по `Bip01 Spine..Spine3`).
     - Клиентам достаточно обновить `asuka_white.mdl` из `cs16-assets-v1.zip` (перезапуск CS 1.6); выделенный сервер обновлять/перезапускать не обязательно (остальные 857 файлов архива не менялись).
   - **2026-12-27 — 4 кастомные карты Flying Scoutsman в `cs16-assets-v1.zip`:**
     - В Release-архив **`cs16-assets-v1.zip`** добавлены `109` файлов для `de_lake_csgo`, `de_safehouse_csgo`, `go_dizzy` и `scoutzknivez_oasis` (`.bsp`, `.res`, `.txt`, `_detail.txt`, модели, спрайты, звуки, skyboxes, overviews).
     - В `cstrike/maps/de_lake_csgo.res` исправлен регистр `barstool01.mdl` → `BarStool01.mdl` (совпадает с `de_lake_csgo.bsp` и файлом на диске для Linux `ext4`).
     - В Git добавлены превью `cstrike/metahook/maps/*.png` и графы `cstrike/addons/yapb/data/graph/*.graph` для этих 4 карт.
     - На сервере: скачать обновлённый `cs16-assets-v1.zip`, распаковать поверх корня репозитория (не трогая `server_docker/data/vault/` и `docker-compose.yml`), затем `cd server_docker && ./stop.sh && ./start.sh`.
   - **2026-12-27 — Фикс фантомного ВХ (только клиент, сервер трогать не нужно):**
     - `cstrike/metahook/plugins/spec_xray.dll` (+ исходники `cstrike/metahook/source/spec_xray/{plugins.cpp,spec_xray.cpp}`): фильтрация устаревших PVS-сущностей по актуальному `messagenum`, защита от воскрешения старой позиции при респавне вне PVS, отключение ложной ходьбы ног по `gaitsequence` и очистка пустых слотов.
     - На сервере ничего менять не нужно (`caster_pvs_unblock` остаётся `1` — честный режим; значение `2` нужно только если намеренно хотите полный ВХ по всей карте для живых игроков, см. `server_docker/README_SERVER.md`).
   - **2026-12-26 — Оптимизация под высокий пинг 120–220 мс:**
   - **Клиент (Windows / Proton):**
     - `cstrike/metahook/plugins/master_menu.dll` (+ исходники `cstrike/metahook/source/master_menu/`): синхронное предсказание авто-bhop в `HUD_PlayerMove`, умный выбор оружия (`mm_smart_primary` / `mm_smart_secondary` / `mm_smart_knife`), мгновенный `Optimistic Weapon Switch`, плавная очередь синка при входе, подвкладка **Настройки → Сеть** (`Ping`/`Loss`, пресет `100–220 мс`, переключатели `mm_bhop_predict`, `mm_opt_weapon_switch`, тестовый `gl_lowlatency`).
     - `cstrike/metahook/plugins/crosshair.dll` (+ `crosshair.cpp`): Follow Recoil по мгновенному клиентскому `punchangle`.
     - `cstrike/userconfig.cfg` исключён из Git (личные бинды и настройки игрока не перезатираются). Рекомендуемые сетевые параметры можно выставить через `L → Настройки → Сеть` или добавить в свой `userconfig.cfg` вручную (`rate "100000"`, `cl_updaterate "101"`, `cl_cmdrate "101"`, `cl_cmdbackup "2"`, `ex_interp "0.025"`, `cl_smoothtime "0.03"`, `fps_max "144"`).
   - **Сервер (ReHLDS + AMX Mod X + Docker):**
     - 10 плагинов `cstrike/addons/amxmodx/plugins/*.amxx` (+ `.sma`): `custom_fog`, `dm_upgrades`, `csdm_core`, `mode_escalation`, `mode_retake`, `ability_push`, `ability_phase`, `ability_teleport`, `ability_recall`, `mode_snowball`.
     - `cstrike/game.cfg`: `mp_infinite_ammo "2"`, `sv_enablebunnyhopping "1"`.
     - `cstrike/server.cfg`: `sv_minupdaterate 60`, `sv_unlagsamples 3`, `sv_rehlds_local_gametime 1` (`sv_lan 1` остаётся для локального Windows-запуска).
     - `server_docker/sync_overlay.sh` (автоматически ставит `sv_lan 0` в `overlay/cstrike/server.cfg`), `server_docker/docker-compose.yml` и `server_docker/entrypoint.sh` (`CS_PINGBOOST=3`).
2. **Чего НЕ перезатирать:**
   - Личные конфиги клиента: `cstrike/metahook/configs/{master_menu.ini,world_mod.ini,map_menu.ini}` (если пользователь сам их настраивал).
   - Настройки и сохранения сервера: `CS_RCON_PASSWORD` / `CS_PORT` / `CS_MAP` в `server_docker/docker-compose.yml` и папку `server_docker/data/vault/`.
   - Корневой `steam_api.dll` и ветку Steam CS 1.6 (только HL25, не `steam_legacy`).
3. **Команды обновления:**
   - **Клиент (Windows):** `git pull` (или скопировать обновлённые `.dll`, в т. ч. `spec_xray.dll`, `master_menu.dll`, `crosshair.dll`, а при обновлении со старой версии — `game.cfg`, `server.cfg` и 10 `.amxx`; `userconfig.cfg` и `config.cfg` не перезатираются) → выполнить `Unblock-File` на обновлённых `.dll` (подпись обязана оставаться `NotSigned`).
   - **Сервер (Linux Docker):** см. пошаговые шаги и команды проверки `sv_lan`, `sv_enablebunnyhopping`, `mp_infinite_ammo`, `stats` (`CS_PINGBOOST=3` vs `2`) в [server_docker/README_SERVER.md](server_docker/README_SERVER.md).

---

## 5. Структура репозитория

- `metahook.exe`, `SDL2.dll`, `SDL3.dll`, `steam_appid.txt` — клиентский инжектор MetaHookSv (`NotSigned`).
- `install_windows.bat`, `install_windows.ps1`, `run_game.vbs`, `start_game.bat` — Windows-установщик и SAC-безопасные лаунчеры.
- `setup_proton.sh`, `launch_proton.sh`, `cs_menu.sh`, `cs16_launcher.exe` — Linux Steam Proton обвязка (`cs16_launcher.exe` используется только как Proton fallback).
- `extras/csldr/client.dll` — отложенный CSLDR (безопасно активируется установщиками).
- `rehlds_server/` — ядро локального выделенного ReHLDS для Windows (junctions создаются автоматически).
- `server_docker/` — Docker-сервер для Linux x86_64 (`sync_overlay.sh` тянет данные из `../cstrike/`).
- `cstrike/` — плагины и исходники MetaHook, AMX Mod X, Metamod, YaPB, шрифты Segoe UI, авторские конфиги и `mapcycle.txt` (29 карт).
- `tools/bsp_deps.py` — read-only проверка зависимостей BSP-карт.
