# Counter-Strike 1.6 (MetaHookSv + ReHLDS + CSLDR) — Единый контекст проекта

> **Назначение:** единая актуальная точка правды по архитектуре, файловой системе, плагинам, шейдерам, сборке, запуску и Git/GitHub-процессу. Заменяет устаревшие `README_CLIENT.md`, `amxmodx/CONTEXT.md`, `amxmodx/METAHOOK_CONTEXT.md`, `amxmodx/README.md`, `metahook/PROJECT.md`, `metahook/SHADER_CONTEXT.md` и `spec_xray_skeleton_prompt.md`.
> **Актуально на:** 2026-12-27 (`main`, публичный репозиторий `v1.0.0` + High-Ping Optimization + `spec_xray` phantom fix + Scoutsman maps + `asuka_white` 9-blend + CS:GO/CS2 skins/paints & clean vanilla defaults).

---

## 1. Git и GitHub

- **Репозиторий (`PUBLIC`):** `https://github.com/prettyotchim/cs16-metahook-project` (ветка `main`, корень репозитория = `Half-Life\`).
- **Релиз тяжёлых ассетов:** `https://github.com/prettyotchim/cs16-metahook-project/releases/tag/v1.0.0`
  - Архив **`cs16-assets-v1.zip`** (`1159` файлов, `291.08 МБ`, SHA256 `763f646d8bbf7757493e17436b3f1c6ce1a562296487bff6056ba9bcd28a1ab8`).
  - Внутри: 28 карт из `cstrike/mapcycle.txt` + 3 арены Escalation (`gauntlet_arena`, `gauntlet_aqueduct`, `gauntlet_foundry`) + `de_dust2_2x2_xmas` + 4 кастомные карты Flying Scoutsman (`de_lake_csgo`, `de_safehouse_csgo`, `go_dizzy`, `scoutzknivez_oasis`), замыкание их зависимостей по `tools/bsp_deps.py` (WAD, модели, спрайты, звуки, skyboxes, overviews, `.res`/`.txt`; в `de_lake_csgo.res` исправлен регистр `BarStool01.mdl`), ассеты «Снежков» (`snowwars`), `cstrike/models/custom_skins/` (включая 14 базовых моделей CS:GO/CS2 + 82 BMP-раскраски, без `deagle/csgo_sasek`, + 4 AWP-скина `csgo_shore_girl`, `csgo_witchblades`, `csgo_grave_house`, `csgo_slaughter_house`), звуки `cstrike/sound/weapons/csgo_fire/` (8 файлов) + foley (`csgo/`, `csgoclassy/`, `valorant/`, `usp_silencer_*`), кастомные модели игроков (`asuka`, `asuka_white` — пересобрана в нативную 3×3 `numblends=9` сетку pitch+yaw ±90°, `3 499 836` Б, SHA256 `24ffbcba47c01ead2ffb1076a7d36d6bfb08c4100284ae47179c37337e4fb623`, `sas`, `vatb`). Ванильные `cstrike/models/v_*.mdl` и ванильные звуки оружия Steam CS 1.6 в архив НЕ включены.
- **Allowlist `.gitignore` (`*` по умолчанию):**
  - В Git (~107 МБ, ~800 файлов): скрипты/лаунчеры, `metahook.exe`, `SDL2.dll`, `SDL3.dll`, `extras/csldr/client.dll`, `rehlds_server/` (только 11 файлов ядра без `.mdmp` и junction!), `server_docker/` (без `overlay/` и `data/*`), `tools/bsp_deps.py`, `cstrike/dlls/mp.dll`, `cstrike/fonts/*.ttf`, `cstrike/metahook/` (плагины, исходники, `FreeImage.dll`, `dlls/`, `gamedata/`, `configs/`, `emotes.bin`, PNG для 28 карт + 3 арен Escalation + 4 карт Scoutsman), `cstrike/addons/{metamod,amxmodx,yapb}` (бинарники, модули, конфиги, `.amxx`, `.sma`, `amxxpc.exe`/`amxxpc32.dll`, 28+3+4+1 `.graph`).
  - Вне Git (локальные / игнорируемые): ванильные файлы Steam HL25 (`hl.exe`, `hw.dll`, `steam_api.dll`, `valve/`, `platform/`, `cstrike_hd/`, `cstrike/resource/` включая `TrackerScheme.res` и `background/*.tga`), `cstrike/config.cfg`, `cstrike/addons/amxmodx/data/vault/*`, `cstrike/metahook/valorant/stats_alltime.json`, `cstrike/metahook/emotes_src/*.dae` (исходники анимаций; в игре используется только `emotes.bin`), `server_ip.txt`, логи, дампы, `*_local.dll`, `*.o`, `*.bmp`, `*.ztmp`, `.agent/`, `.agents/`.
  - **ULTRAKILL полностью исключён из GitHub и отключён** в основных конфигах (`plugins.lst`, `metamod/plugins.ini`, `amxmodx/configs/plugins.ini`, `userconfig.cfg`, `csdm_user.cfg`).
- **`.gitattributes`:** `*.sh` строго `LF`, `*.bat` / `*.vbs` строго `CRLF` (защищает Linux-скрипты и Windows UTF-8 `.bat` от поломок).

---

## 2. Критические инварианты (не нарушать!)

1. **Только актуальная Steam CS 1.6 (GoldSrc HL25, 25th Anniversary, build ≥ 9884).** НЕ переключать на `steam_legacy`. Эталон: `hw.dll` (`3 598 176` B, SHA256 `9BA9A2DB5E07598FD59AFA35507A98C86162E4E15B3835177B78C11842CD2295`).
2. **Не подписывать `.dll` самоподписанными сертификатами** — все плагины и клиентские библиотеки должны быть `NotSigned` (иначе Win11 Smart App Control / CodeIntegrity выдаёт `0xc0e90002` / `Win32Error = 4551`).
3. **Не компилировать линкером прямо в `Program Files (x86)\...`** — только в локальный `*_local.dll`, затем удаление старого + атомарное копирование + `Unblock-File -LiteralPath`.
4. **Не компилировать/не рекомендовать сторонние `.exe` лаунчеры на Windows** (Win11 SAC). На Windows используются доверенные `run_game.vbs` (`wscript.exe`) и `start_game.bat` (`cmd.exe`). `cs16_launcher.exe` хранится в репозитории исключительно как fallback для Linux Proton.
5. **Не заменять `steam_api.dll` в корне `Half-Life\`.** ReHLDS-версия `steam_api.dll` изолирована в `rehlds_server\`.
6. **CSLDR (`mikkokko/csldr`) лежит в `extras/csldr/client.dll`, НЕ в `cstrike/cl_dlls/client.dll`!** Он обязательно подгружает оригинальный Valve `client_orig.dll`, поэтому `install_windows.bat`/`.ps1` и `setup_proton.sh` сначала бэкапят ванильный `client.dll` → `client_orig.dll` и только потом копируют CSLDR.
7. **Не коммитить файлы внутри `rehlds_server/cstrike/*` или `rehlds_server/valve/*`!** В корневом `.gitignore` `/steam_appid.txt` заякорен ведущим слэшем. Иначе на свежем клоне создаётся реальная папка и ломается `mklink /J`.
8. **Не вмешиваться в `SDL_SetRelativeMouseMode` / `SDL_ShowCursor`** — при открытом ImGui GUI блокировка камеры/движения идёт через пропуск `gExportfuncs.CL_CreateMove` и обнуление `usercmd_s`.
9. **Единое меню — `master_menu.dll`:** все новые настройки/виджеты добавляются строго туда и связываются через CVars с дочерними бэкенд-плагинами.

---

## 3. Структура директорий (`Half-Life\`)

| Путь | Назначение |
|---|---|
| `metahook.exe`, `SDL2.dll`, `SDL3.dll`, `steam_appid.txt` | Инжектор MetaHookSv и кастомные SDL (`NotSigned`) |
| `install_windows.bat` / `install_windows.ps1` | Безопасная установка на Windows (RU/EN авто-определение): проверка HL25, манифест + бэкап заменяемых файлов в `metahook_uninstall/`, бэкап `client.dll` → `client_orig.dll` + CSLDR, автоскачивание/распаковка `cs16-assets-v1.zip`, NTFS junctions, `server_ip.txt`, `Unblock-File`, ярлык на рабочем столе, папка в меню «Пуск» и регистрация в `HKCU\...\Uninstall\CS16MetaHook` |
| `uninstall_windows.bat` / `uninstall_windows.ps1` | Безопасное удаление мода на Windows (RU/EN): безопасное удаление NTFS junctions (`rmdir`), восстановление `client_orig.dll` и бэкапов из `metahook_uninstall/`, удаление файлов мода, ярлыков и записи в «Приложениях», опциональное сохранение личных настроек мода и предложение `steam://validate/10` при отсутствии бэкапа |
| `run_game.vbs` | Основной SAC-безопасный запуск (2 процесса, динамический путь и `/AFFINITY`, авто-junctions, ReHLDS на порту `27016`, чистый shutdown при закрытии игры) |
| `start_game.bat` | Интерактивное меню из 3 режимов (`[1]` локальный ReHLDS `27016`, `[2]` сервер друга, `[3]` главное меню) |
| `server_ip.example.txt` | Шаблон IP (`127.0.0.1:27016`); живой `server_ip.txt` игнорируется |
| `setup_proton.sh`, `launch_proton.sh`, `cs_menu.sh` | Linux Steam Proton (POSIX-симлинки, шрифты Segoe UI в префикс, безопасная установка CSLDR, GUI `zenity`/`kdialog`/`yad` + fallback на `cs16_launcher.exe -gui`) |
| `extras/csldr/client.dll` | Отложенный CSLDR v2.2 (`studio_fastpath`, `viewmodel_fov`, `cl_bob*`, `fov_*`) |
| `rehlds_server/` | Локальный Windows ReHLDS (11 файлов ядра; `cstrike`/`valve` подключаются NTFS-junction при запуске) |
| `server_docker/` | Linux x86_64 Docker-сервер (`Dockerfile`, `docker-compose.yml`, `bin/*.so`, `start.sh`/`stop.sh`/`status.sh`/`console.sh`, `sync_overlay.sh` тянет актуальный серверный оверлей из `../cstrike/` без дублирования, порт по умолчанию `27015/udp`) |
| `tools/bsp_deps.py` | Read-only анализатор зависимостей BSP v30 (WAD, текстуры, модели, звуки, skyboxes, `.res`, регистр для Linux) |
| `cstrike/metahook/` | Активные клиентские плагины (7 шт. в `plugins.lst`), `FreeImage.dll`, `dlls/`, `gamedata/`, `configs/`, `emotes.bin`, `maps/*.png`, `valorant/`, `abilities/`, `textures/dust/`, `source/` |
| `cstrike/addons/` | `metamod/` (`metamod.dll`), `amxmodx/` (`amxmodx_mm.dll`, 13 модулей `.dll`, `.amxx`, `.sma`, `include/`, `amxxpc.exe` + `amxxpc32.dll`, `configs/`, `data/lang/`, `data/GeoIP.dat`, `assets/`), `yapb/` (`yapb.dll`, `conf/`, 30+3 `.graph`) |
| `cstrike/dlls/mp.dll` | ReGameDLL (вместо ванильного `mp.dll`) |
| `cstrike/fonts/` | 8 шрифтов `segoe*.ttf` (ImGui / кириллица / Proton) |
| `cstrike/resource/` | Вне Git (ванильные `TrackerScheme.res` и `resource/background/*.tga` из Steam) |

---

## 4. Клиентские плагины (`cstrike/metahook/plugins.lst`)

1. **`master_menu.dll`** — Единое главное меню (Dear ImGui v1.91.8, изолированный `ImGuiContext*`, Segoe UI + кириллица, multi-tier DPI, светлая Luxury Beige / тёмная Onyx-Cyan тема).
   - **Клавиша открытия по умолчанию:** **`L`** (`menu_key=76` в `cstrike/metahook/configs/master_menu.ini`).
   - Вкладки (`tab_*.cpp`): Прицел, Визуалы, Мир, Интерфейс, Карты (5-колоночная сетка с PNG-превью), Матч / CSDM, Оружие и боты, Способности, Скины (3D превью + ротация), Настройки (включая подвкладки **Сеть** с живым `Ping`/`Loss`, пресетом `100–220 мс`, `mm_bhop_predict`, `mm_opt_weapon_switch` и тестовым `gl_lowlatency`, и **Демки**).
   - **Система POV-демок (`master_demos.{h,cpp}`, `tab_settings_demos.cpp`, секция `[Demos]` в `master_menu.ini`):**
     - Две подвкладки внутри `Настройки → Демки`: **`Настройки`** (запись, горячие клавиши, хранилище, просмотр) и **`Записи (N)`** (библиотека с превью карт, поиском, избранным и сортировкой).
     - Автозапись каждого матча (`mm_demo_autorecord`, дефолт `1`) + большая кнопка ручного старта/остановки (ручная остановка держит паузу только до следующего матча). Индикатор записи во время игры намеренно не рисуется.
     - Временная запись ведётся в `cstrike\mm_rec_*.dem` с очередью финализации (`CreateFileW(..., dwShareMode=0)` до освобождения хендла `hw.dll`), атомарным переносом (`MoveFileExW`) в `mm_demo_dir` (по умолчанию `cstrike\demos`, защита от устаревшего `dir=0`, поддержка `Z:\...` под Proton) и автовосстановлением сиротских файлов при старте.
     - Автоочистка (`mm_demo_retention_days=14`, `mm_demo_max_gb=5.0`, `mm_demo_min_duration_sec=15`): удаляет только управляемые записи (`auto_*.dem` / с `.mmmeta`), защищает избранное (`★`) и чужие `.dem`.
     - Wide-char/UTF-8 диалоги Windows + Wine/Proton (`wine_get_version`): `IFileOpenDialog` (`FOS_PICKFOLDERS`, fallback `SHBrowseForFolderW`) для выбора папки демок, `GetOpenFileNameW` для PNG партиклов и скайбоксов, `ShellExecuteW` для открытия папки (без `/select,` под Wine).
     - Sidecar `.mmmeta` (снимок визуальных cvars, таймлайн, статистика `DeathMsg`, закладки `mm_demo_mark` / `mm_demo_mark_key=""`). Независимые хоткеи просмотра: `mm_demo_ctrl_key="f3"` (панель + курсор + кликабельная перемотка таймлайна через `host_framerate` без открытия меню `L`), `mm_demo_hide_hud_key="j"` (полное скрытие интерфейса демки + кнопка «Скрыть UI»), `mm_demo_return_server=1` (возврат на сервер после окончания/остановки).
     - Фикс отзеркаливания рук в демках (Valve #1115 + залипающий `g_bWeaponIsKnife` в `client_orig.dll` во время `playdemo`) и компактный переключатель руки `Л | П` (`cl_righthand`, дефолт `righthand=1` в `[Skins]`) под 3D-превью во вкладке **Скины**.
   - При подключении к серверу `MasterMenu_SyncServerSettings()` ставит команды (в т. ч. `amx_bhop_enable`, `snow_gravity`, скины и пулы) в очередь и отправляет по 2 команды за кадр (без всплеска `stringcmd`).
   - В `HUD_PlayerMove` реализовано синхронное предсказание авто-bhop (`mm_bhop_predict`, обход безусловного `1.2 * maxspeed / 0.65` и сброс `fuser2` **после** `client_orig.dll`).
   - Команды `mm_smart_primary` / `mm_smart_secondary` / `mm_smart_knife` выбирают оружие по битовой маске `from->client.weapons` (1 команда вместо 19/7) и поддерживают мгновенный `Optimistic Weapon Switch` (`mm_opt_weapon_switch`).
   - Конфиги с дефолтами в Git: `master_menu.ini` (стартовые скины предвыбраны, ванильный `default` сохранён, бинды способностей `q`/`shift`/`v`/`z`/`c` и 3-е лицо `e`, `inspect_key=f`; в `master_menu.dll` дефолт `wall` = `z` + автоочистка старого `ctrl → ability_wall` с возвратом `+duck`), `world_mod.ini`, `map_menu.ini` (синхронные стартовые `skin_*`), `crosshair.cfg`, `spec_xray.cfg` (`config.cfg`, `userconfig.cfg`, `csdm_user.cfg` игнорируются в `.gitignore`; `autoexec.cfg` содержит `hud_fastswitch "1"` и `exec userconfig.cfg`).
2. **`world_mod.dll`** — Шейдерный пайплайн (`cstrike/metahook/source/world_mod/`):
   - `world_studio.{h,cpp}`: GPU VBO smooth normals через `csldr` (`studio_fastpath = 1`, `Hook_glShaderSource` + `glLinkProgram` + `glUseProgram`, защита `GL_COMBINE` / `spec_xray`), fallback через `R_GLStudioDrawPoints` (RVA `0x1F4B60`).
   - `world_shader.{h,cpp}`: Scene FBO (`GL_RGBA8` без bloom, `GL_RGBA16F` с bloom), нулевой overhead-байпас при выключенных FBO-эффектах, multi-channel stencil mask (`0x01->R` sky, `0x04->G` brush entities через `R_DrawBrushModel` RVA `0x249960`, `0x08->B` viewmodel, `0x02->A` water), `wm_3k_autoscale` (default `2`, native 3K HUD/menu через `Hook_glViewport`), sky-guarded Motion Blur & Sharpen (`ch_mb_*`), indoor-safe puddles SSR (`u_hasSky`), Neon Tron Grid (`isSky = depth >= 0.9985 || camDist >= 1950`, `grazingFade`, `nearFade`, `edgeFade`).
   - `world_postfx.{h,cpp}`: GTAO (`SnapTexelUV`, защита viewmodel depth `<= 0.35`), God Rays, Bloom, 3K scaling.
   - `world_water.{h,cpp}`: `Hook_EmitWaterPolys` (RVA `0x2505F0`), фильтрация боковых/обратных граней `func_water` (фикс Z-fighting `de_aztec`), indoor-safe water SSR (`ssrSawSky`), 0..16 кругов на воде + Voronoi.
   - `world_weather.{h,cpp}` & `world_weather_audio.{h,cpp}`: 4-слойные post-sky цилиндрические оболочки дождя/снега с тестом по `g_uiSceneDepthTex`, top-down `96x96 GL_RG32F` карта крыш (`PM_STUDIO_IGNORE`), грозовое небо/молнии/снежный покров (`wm_weather_atmosphere`), капли на линзе, WinMM ambient audio.
   - `world_dust.{h,cpp}`: зимний ретекстур Dust2 (`winter_dust`, `cstrike/metahook/textures/dust/`).
3. **`valorant_hud.dll`** — Valorant Ribbon HUD, киллфид с аватарками Steam, Combat Report, CS2-style End-of-Match Top-5 lineup с Mixamo-эмоциями (`valorant_endscreen.cpp` читает только `cstrike/metahook/emotes.bin`, при анимации ставит `studio_fastpath` на паузу). В `valorant_render.cpp` пути разрешаются относительно `GetModuleFileNameA(NULL, ...)` (без хардкода `C:\Program Files (x86)\...`).
4. **`spec_xray.dll`** — Spectator/Caster X-Ray (3D OBB, кости скелета, хитбоксы головы, трассировочные лучи, 3D studio preview для `master_menu`; фильтрация устаревших PVS-сущностей по свежести `messagenum`, защита от фантомов при респавне вне PVS и от ложной процедурной ходьбы ног).
5. **`crosshair.dll`** — Кастомный прицел, Follow Recoil (приоритет мгновенного клиентского `punchangle`, `TR:` fallback), RGB Chroma, floating damage counter.
6. **`map_menu.dll`** — Быстрое меню карт (клавиша `P` по умолчанию в `map_menu.ini`).
7. **`frametime.dll`** — Сглаженный график FPS/ms + 1ms таймер Windows.

---

## 5. Серверный стек и режимы (`cstrike/addons/`)

- **Metamod (`addons/metamod/plugins.ini`):** `amxmodx_mm.dll` (`amxmodx_mm_i386.so` на Linux), `yapb.dll` (`yapb.so` на Linux).
- **Кастомные плагины AMX Mod X (`configs/plugins.ini`):**
  - `custom_fog.amxx` — скины оружия (`amx_set_skin`, ротация пулов, `custom_settings.vault`), туман, FOV, погода.
  - `csdm_core.amxx`, `csdm_spawn_editor.amxx` — CSDM Deathmatch, GunGame, меню оружия, End-of-Match lineup (`FL_KILLME` вместо синхронного удаления weaponbox).
  - `dm_upgrades.amxx` — Killpulse, Bounty, HS Refill и улучшения DM.
  - `mode_coordinator.amxx`, `mode_retake.amxx`, `mode_escalation.amxx` — координация режимов CSDM / Retake / Escalation.
  - `ability_phase.amxx`, `ability_push.amxx`, `ability_recall.amxx`, `ability_teleport.amxx` — способности игроков.
  - `valorant_kills.amxx`, `caster_xray_unblocker.amxx` (обход PVS для `spec_xray`), `precache_unblocker.amxx` (анпрекэш 20 неиспользуемых моделей тактического щита для обхода лимита GoldSrc 512 моделей на тяжёлых картах вроде `css_cbble`, запрет покупки/спавна щита и `yb_restricted_weapons "shield"`, команда `amx_precache_list`), `yapb_dummy.amxx`.
  - `bot_ai_controller.amxx` — кастомный контроллер сложности и поведения ботов **1–100** (`addons/amxmodx/configs/bot_ai.cfg`, команды `amx_set_bot_ai <skill> <anticamp> <personality>`, `amx_bot_ai_status`). Отвязывает активное движение YaPB (`yb_difficulty` всегда ≥ 2, `yb_think_fps 50`, анти-кемп и анти-присед с защитой вентиляций и плентов Retake, характер `rusher`/`normal`/`none`) от плавной боевой настройки (реакция, HS%, физический `punchangle`-разброс на 24 видах оружия с учётом `csdm_core` Deagle/M3, паузы стрельбы, щадящий множитель урона только по людям ≤ 1.0×). В Flying Scoutsman поддерживает режим `sm_bot_fairness = 4` (`Global 1-100`).
- **Зафиксированный бейслайн сложности ботов (до внедрения 1–100):**
  - DM (`addons/amxmodx/configs/csdm/settings.cfg`): `csdm_bot_difficulty = 2` (`Normal` в `difficulty.cfg`: реакция `0.40–0.60 с`, HS `50%`, прострел `30/40%`, recoil `26`, aimError `5,5,10`, урон `100%`). Воспроизводится без модификаторов при **`bot_skill = 50` (дефолт)**.
  - `addons/yapb/conf/yapb.cfg`: `yb_difficulty = 3` (`Hard`: реакция `0.20–0.40 с`, HS `75%`, прострел `60/70%`, recoil `23`, aimError `0,0,0` — соответствует `bot_skill = 75`); `yb_camping_allowed = 1` (`15–45 с`), `yb_walking_allowed = 1`, `yb_preferred_personality = "none"`, `yb_think_fps = 26.0`.
  - `addons/yapb/conf/difficulty.cfg`: `Noob=0` (`0.8–1.0s`, HS 5%), `Easy=1` (`0.6–0.8s`, HS 10%), `Normal=2` (`0.4–0.6s`, HS 50%), `Hard=3` (`0.2–0.4s`, HS 75%), `Expert=4` (`0.1–0.2s`, HS 100%).
  - Локальный `master_menu.ini`: `sm_bot_fairness = 2` (Tough/Fair Aim; в репозитории дефолт `1`).
- **Авторизация и nVault на LAN (`sv_lan 1`):** в `custom_fog.sma`, `csdm_core.sma` и `mode_escalation.sma` при `STEAM_ID_LAN` / `VALVE_ID_LAN` используется нейтральный ключ **`"LOCAL_PLAYER"`** (никакого хардкода личного SteamID). В онлайне используется реальный SteamID каждого игрока.
- **Карты (`mapcycle.txt` + Escalation):** 28 карт ротации + 3 арены Escalation (`gauntlet_arena`, `gauntlet_aqueduct`, `gauntlet_foundry`). Голосование за следующую карту в `csdm_core.sma` (`PickRandomVoteMaps`) выбирает 3 карты с гарантией максимум 1 карты из каждого типа (`CLASSIC`, `CSS`, `SMALL`, `VALORANT`, `SNOW`, включая гибридные `css_*_winter` и `cs_mansion`) и слегка сниженным весом карт Valorant (`45` против `100`, `P(Valorant) ≈ 42.8%`, `P(2+ Valorant) = 0%`).
- **Защита от флуда ReHLDS:** `sv_rehlds_stringcmdrate_max_burst 5000`, `max_avg 2000`, `*_punish -1` (и аналогично для `movecmdrate`) прописаны в `run_game.vbs`, `start_game.bat`, `run_server.bat`, `server.cfg`, `game.cfg`.

---

## 6. Сборка и проверки

- **Плагины MetaHook (GCC 32-bit `w64devkit` + `C:\MetaHookSDK`, переопределяются через `%GCC%` и `%SDK%`):**
  ```bat
  cd cstrike\metahook\source\<plugin>
  build.bat
  ```
  Каждый `build.bat` собирает `<plugin>_local.dll`, атомарно копирует в `..\..\plugins\<plugin>.dll` и вызывает `Unblock-File`. После сборки проверять `Get-AuthenticodeSignature` → `NotSigned`.
- **Плагины AMX Mod X:**
  ```bat
  cd cstrike\addons\amxmodx\scripting
  amxxpc.exe <name>.sma -o..\plugins\<name>.amxx
  ```
- **Проверка зависимостей карт:**
  ```powershell
  python tools\bsp_deps.py full --hl "." --mapcycle cstrike\mapcycle.txt
  ```
- **Linux Docker-сервер (`server_docker/`):**
  ```bash
  cd server_docker && chmod +x *.sh && ./start.sh --build
  ```
  `sync_overlay.sh` автоматически собирает `overlay/` из `../cstrike/` и генерирует Linux `liblist.gam` и `metamod/plugins.ini`. Обязательно менять `CS_RCON_PASSWORD` в `docker-compose.yml`.

---

## 7. Чеклист при внесении изменений в будущих чатах

1. Перед правкой `master_menu` или `spec_xray` прочитать соответствующий `SKILL.md` в `cstrike/.agent/skills/`.
2. При правке C++ исходников — пересобрать `.dll` через `build.bat`, проверить `NotSigned`, не коммитить `*_local.dll` / `*.o`.
3. При правке `.sma` — перекомпилировать `.amxx` в `cstrike/addons/amxmodx/plugins/` через `amxxpc.exe` (не в `scripting/`!).
4. При добавлении/изменении тяжёлых ассетов (`.bsp`, `.mdl`, `.wad`, `.wav`, `.mp3`, `.tga`) — обновить `cs16-assets-v1.zip` на GitHub Releases (или создать новый тег и обновить ссылки в `install_windows.ps1`, `README.md`, `server_docker/README_SERVER.md`).
5. При `git commit` / `git push` проверять `git status` и **не коммитить** случайные пользовательские клики в `master_menu.ini` / `map_menu.ini`, если пользователь прямо об этом не просил.
6. Поддерживать актуальность этого файла (`cstrike/PROJECT_CONTEXT.md`), а не плодить разрозненные `.md` контексты.
