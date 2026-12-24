# Counter-Strike 1.6 — MetaHookSv + ReHLDS Custom Build

Полный **оверлей поверх установленной в Steam Counter-Strike 1.6 (HL25, 25th Anniversary, build ≥ 9884)** с единым ImGui-меню, шейдерами мира, Valorant HUD, X-Ray для спектаторов, кастомным прицелом, скинами (`csldr` `studio_fastpath`), режимами CSDM / Retake / Escalation / DM Upgrades, 30 картами, локальным двухпроцессным сервером ReHLDS и готовым Docker-сервером для Linux.

> **Важно:** репозиторий хранит лёгкий runtime/код/конфиги (`~108 МБ`). Тяжёлые ассеты (30 карт + 3 арены Escalation, скины, текстуры, звуки, skyboxes — **732 файла**, ~255 МБ в zip) упакованы в Release-архив **`cs16-assets-v1.zip`**, чтобы репозиторий оставался быстрым и не упирался в лимиты Git LFS.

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
- **30 карт** из `cstrike/mapcycle.txt` + **3 арены Escalation** (`gauntlet_arena`, `gauntlet_aqueduct`, `gauntlet_foundry`) с превью и навигационными графами `.graph` (примечание: у `de_svo` отсутствуют `.spawns.cfg` и `.png`, CSDM использует стандартные спавны карты).
- **Стартовый авторский конфиг:** `cstrike/metahook/configs/master_menu.ini`, `world_mod.ini`, `map_menu.ini`, `crosshair.cfg`, `spec_xray.cfg`, `userconfig.cfg` уже настроены ровно так, как у автора.
  - *Если на слабом GPU или Steam Deck просядет FPS или не нужен Motion Blur*, откройте меню клавишей **`L`** → вкладка *Мир* и отключите *Master Switch* / *Motion Blur*.

---

## 1. Установка на Windows (поверх чистой Steam CS 1.6)

### Критические требования
1. **НЕ переключайте** Steam CS 1.6 на ветку `steam_legacy`! Нужна актуальная версия HL25 (`hw.dll` от 2024+).
2. **НЕ заменяйте** `steam_api.dll` в корне `Half-Life\` (версия ReHLDS изолирована в `rehlds_server\`).
3. **Не подписывайте** `.dll` самоподписанными сертификатами и не запускайте `cs16_launcher.exe` на Windows 11 с включённым **Smart App Control** — используйте **`run_game.vbs`** или **`start_game.bat`**.

### Шаги установки
1. Скопируйте содержимое репозитория **поверх** вашей папки `...\Steam\steamapps\common\Half-Life\` (не удаляя ванильные файлы Steam!).
2. Скачайте **`cs16-assets-v1.zip`** из раздела [Releases (`v1.0.0`)](https://github.com/prettyotchim/cs16-metahook-project/releases/tag/v1.0.0) и положите в корень `Half-Life\` (или авторизуйтесь в `gh` — установщик скачает его сам):
   ```powershell
   gh release download v1.0.0 -R prettyotchim/cs16-metahook-project -p cs16-assets-v1.zip
   ```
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
3. Скрипт `sync_overlay.sh` автоматически соберёт `overlay/` из общей папки `../cstrike/` (все 30 карт, AMXX, YaPB, конфиги, Linux `liblist.gam` и `metamod/plugins.ini` — без Windows `.dll`).
4. Подключение друзей: **`IP_СЕРВЕРА:27015`** (режим `[2]` в `start_game.bat` или `connect IP:27015` в консоли).

---

## 4. Чеклист для AI-агента (установка)

Если пользователь дал вам ссылку на этот репозиторий для установки:
1. Убедитесь, что у пользователя установлена **Steam CS 1.6 (HL25, не `steam_legacy`)** и есть доступ к этому **private** репозиторию (`gh auth status` / права Collaborator).
2. Не удаляйте ванильные файлы Steam (`hl.exe`, `hw.dll`, `steam_api.dll`, `valve/`, `platform/`, `cstrike_hd/`).
3. Склонируйте или распакуйте репозиторий в целевую папку `Half-Life/` (без перезаписи `steam_api.dll` в корне!).
4. Скачайте Release-архив `v1.0.0` → `cs16-assets-v1.zip` и распакуйте в корень `Half-Life/`.
5. **Windows:** выполните `install_windows.bat --no-pause` (проверьте, что `cstrike/cl_dlls/client_orig.dll` создан, `rehlds_server/{cstrike,valve}` junctions созданы, `Unblock-File` выполнен). Для запуска рекомендуйте `run_game.vbs` или `start_game.bat` (не `cs16_launcher.exe` на Win11 с SAC).
6. **Linux-клиент (Proton):** выполните `./setup_proton.sh`, настройте Launch Options `"<HL>/launch_proton.sh" %command%` и Proton Experimental / 9.x.
7. **Linux-сервер (Docker):** выполните `cd server_docker && chmod +x *.sh && ./start.sh --build` (при обновлении существующего сервера предварительно сохраните `data/vault/` и выполните `./stop.sh`). Напомните сменить `CS_RCON_PASSWORD`.
8. Проверьте целостность карт при необходимости: `python tools/bsp_deps.py full --hl . --mapcycle cstrike/mapcycle.txt`.
9. Сборка из исходников описана в [BUILD.md](BUILD.md).

---

## 5. Структура репозитория

- `metahook.exe`, `SDL2.dll`, `SDL3.dll`, `steam_appid.txt` — клиентский инжектор MetaHookSv (`NotSigned`).
- `install_windows.bat`, `install_windows.ps1`, `run_game.vbs`, `start_game.bat` — Windows-установщик и SAC-безопасные лаунчеры.
- `setup_proton.sh`, `launch_proton.sh`, `cs_menu.sh`, `cs16_launcher.exe` — Linux Steam Proton обвязка (`cs16_launcher.exe` используется только как Proton fallback).
- `extras/csldr/client.dll` — отложенный CSLDR (безопасно активируется установщиками).
- `rehlds_server/` — ядро локального выделенного ReHLDS для Windows (junctions создаются автоматически).
- `server_docker/` — Docker-сервер для Linux x86_64 (`sync_overlay.sh` тянет данные из `../cstrike/`).
- `cstrike/` — плагины и исходники MetaHook, AMX Mod X, Metamod, YaPB, шрифты Segoe UI, авторские конфиги и `mapcycle.txt` (30 карт).
- `tools/bsp_deps.py` — read-only проверка зависимостей BSP-карт.
