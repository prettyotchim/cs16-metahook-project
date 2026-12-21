# Original User Request

## Initial Request — 2026-10-01T14:10:00Z

Разработка и сборка единого графического меню MetaHook (master_menu.dll) для CS 1.6 в стиле современных меню CS2 с премиальной молочно-бежевой темой, переключателем тёмной темы и консолидацией всех настроек из плагинов Crosshair, X-Ray, World Mod, Valorant HUD, Frametime и Map Menu.

Working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu
Integrity mode: development

## Requirements

### R1. Полная изоляция и сохранение бэкапов
Создать отдельный плагин master_menu.dll в cstrike/metahook/source/master_menu со своим build.bat под GCC 32-bit (C:\w64devkit). Никакие исходные коды и бинарники существующих плагинов (crosshair.dll, spec_xray.dll, map_menu.dll, world_mod.dll, valorant_hud.dll, frametime.dll) не должны удаляться или повреждаться. Старые меню должны оставаться на 100% работоспособными.

### R2. Дизайн и визуальная тема (Luxury CS2 Style)
1. Тема по умолчанию: Премиальная молочно-бежевая (Milky Beige Luxury): благородный теплый льняной фон (#F6F3EE), мягкие молочно-белые карточки (#FAF8F5), контрастные кнопки глубокого антрацита (#23272F) и тонкие рамки.
2. Переключатель тёмной темы: Заметный тумблер [☀️ Светлая / 🌙 Тёмная] в верхней панели окна для мгновенного переключения в ночной режим (Modern Onyx / Electric Cyan #0E1117). Проверить контраст и идеальную читаемость во всех элементах в обоих режимах.
3. Типографика: Неигровой шрифт Segoe UI / Segoe UI Semibold с поддержкой кириллицы и масштабированием под DPI экрана.
4. Компоновка: Вертикальный сайдбар слева (фиксированный ~185 px), горизонтальные подвкладки-таблетки вверху, структурированная сетка карточек (2-3 колонки) без полотен текста.
5. Горячая клавиша: По умолчанию клавиша L (как в world_mod), с интерактивной возможностью смены хоткея в настройках.

### R3. Консолидированная структура из 7 вертикальных вкладок
1. [+] CROSSHAIR: Основной прицел (длина, зазор, толщина, точка, обводка, цвет, динамика), прицел отдачи (Follow Recoil: маркер, сглаживание, цвет), счётчик урона (шрифт, размер, анимация, цвет, звук, кнопка dmg_test), Live Hero Preview прицела справа. Пресеты полностью удалены.
2. [X] VISUALS / X-RAY: ESP оверлеи игроков (3D боксы, уголки CS2, обход PVS, толщина, заливка), скелет костей, хитбокс головы, индикаторы HP и дистанции, свечение Glow/Chams, система вида от 3-го лица с лазером и интерактивным 3D-манекеном.
3. [W] WORLD / GPU: Единый селектор атмосферы в 1 клик (CS2 Clean, Ночь, Закат, Нуар, Асфальт, Киберпанк, Synthwave, Custom); ползунки освещения; процедурная 3D-сетка Трон; металлический хром пропсов/оружия; GPU Motion Blur (без дублирования в прицеле); масштабирование FBO (100%, 1080p, 50%, 720p) и диагностика GPU.
4. [H] INTERFACE / HUD: Valorant Ribbon HUD (включение, скрытие дефолтного CS 1.6 HUD, масштаб, смещение блока патронов влево по X, миникарта/радар, цвета); стилизованный киллфид с аватарками Steam и сериями убийств; карточка сводки смерти Combat Report; график фреймтайма (FPS/ms, цвета, подложка).
5. [M] MAPS & MATCH: Сетка карточек карт 16:9 по 5 колонок с естественным вертикальным скроллингом вниз колесиком мыши (без страниц пагинатора); поиск карт; добавление карт из .bsp; быстрое управление ботами (+ Бот, - Бот, Кик всех), Gun Game и ряд иконок экипировки CSDM (основное и вторичное оружие).
6. [K] SKINS / 3D: Выделенная главная вкладка со списком оружия/скинов слева и полноразмерным интерактивным 3D-вьюпортом оружия справа (OpenGL, вращение 360°, зум, каркасный режим).
7. [S] SETTINGS: Назначение биндов кликом мыши, кнопки «Сохранить», «Перезагрузить», «Сброс», системная диагностика.

### R4. Синхронизация данных и управление
Шина управления связывает UI со всеми параметрами через системные CVars (ch_*, spec_*, vh_*, ft_*, wm_*) и консольные команды (changelevel, bot_add, bot_kick, vh_test_*, dmg_test).

## Acceptance Criteria

### Сборка и интеграция
- [ ] Проект в cstrike/metahook/source/master_menu компилируется без ошибок через build.bat в master_menu_local.dll и деплоится в cstrike/metahook/plugins/master_menu.dll.
- [ ] master_menu.dll корректно инициализируется движком MetaHook через HUD_VidInit, перехватывает ввод через HUD_Key_Event / IN_MouseEvent и рисует ImGui-кадры через HUD_Redraw.
- [ ] Существующие меню (ch_menu, xray_menu, world_menu, mapmenu, vh_menu) продолжают открываться и функционировать как бэкап.

### Дизайн и эргономика
- [ ] Меню по умолчанию открывается в молочно-бежевом премиум-стиле с четким неигровым шрифтом Segoe UI.
- [ ] Тумблер [☀️ Светлая / 🌙 Тёмная] в шапке окна переключает тему на тёмную (Modern Onyx / Cyan) и обратно; контраст текста и элементов безупречен в обоих режимах.
- [ ] В меню нет вкладки пресетов прицела.
- [ ] Вкладка карт листается вертикально вниз колесиком мыши (5 колонок) без кнопок страниц << и >>.
- [ ] Вкладка SKINS / 3D является отдельной вертикальной вкладкой сайдбара и отображает полноразмерный 3D-вьюпорт.
- [ ] Меню плавно открывается и закрывается по клавише L, блокируя игровой ввод при открытии и восстанавливая при закрытии.

## Follow-up — 2026-10-02T03:21:05Z

# Teamwork Project Prompt — Final

> Status: Launched
> Goal: Fix all reported UI bugs, contrast issues, 3D viewport rendering errors, scrollbars cleanup, and gameplay/cvar synchronization problems across all tabs of MetaHook CS2 Luxury Master Menu.
> Requested team: Full multi-agent team (parallel GUI, OpenGL viewport, and server/cvar integration)

Fix all reported UI bugs, contrast issues, 3D viewport rendering errors, and gameplay/cvar synchronization problems across all tabs of the MetaHook ImGui "CS2 Luxury Master Menu" for CS 1.6.

Working directory: `C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\master_menu`
Integrity mode: development

## Requirements

### R1. Global Theme Contrast, Scrollbar Noise Elimination & Adaptive Cards
- Fix Dark Theme text visibility across all tabs: all widget labels, slider text values, headers, and checkboxes must have crisp contrast against dark card backgrounds (no dark text on dark background).
- Eliminate visual scrollbar clutter: in individual cards/blocks, set adaptive height (`height = 0.0f` or auto-fit content) so all widgets fit cleanly without vertical scrollbars inside child cards.
- On main workspace tabs, hide the visible vertical scrollbar (`ImGuiWindowFlags_NoScrollbar`) while preserving smooth mouse wheel scrolling (`io.MouseWheel`), eliminating visual noise across all tabs.
- Eliminate unnecessary wordy blurbs and badges (remove "[VIP]", lengthy descriptions, and redundant explanatory text across cards).

### R2. Crosshair Module Refinement
- Rename "Радужная Chroma подсветка" to "RGB" and "Скорость Chroma" to "Скорость RGB".
- In the "Интерактивный Live Preview", animate the crosshair color dynamically with rainbow RGB cycling when RGB mode is active, matching the in-game behavior.

### R3. Visuals Module 3D Player Preview
- Port the full interactive 3D studio player model preview from `spec_xray` (`spec_xray_gui.cpp` / FBO model renderer) into the Visuals tab.
- Render X-ray effects (boxes, skeletons, glow/chams, snaplines) on the previewed 3D player model.
- Support model rotation/turntable, zoom, and persist custom model selection.

### R4. World Module Synchronization & Motion Blur Separation
- Fix world presets (CS2 Clean, Night, Sunset, Noir, etc.) and cvar controls: register and synchronize actual cvars/config with `world_mod` so checkboxes and sliders immediately take effect and do not bounce back.
- Fix screen color grading (contrast, saturation, brightness, temperature, sharpen) so slider adjustments stay in place without resetting.
- Decouple Motion Blur from World Modulation: enabling smooth motion blur must NOT unexpectedly activate world darkening or night mode.

### R5. Interface Module Streamlining
- Remove the separate detached card and presets ("По умолчанию", "Левее фреймтайма", "Широкий отступ") for the right block position.
- Consolidate the right block position into a single clean slider within the primary HUD settings card.

### R6. Maps Module Overhaul
- Render visual map screenshot previews directly inside each map card tile loaded from `cstrike/metahook/maps/*.png`.
- Remove redundant "Сменить" и "Ротация" buttons.
- Implement direct 1-click map changing upon clicking any map card, issuing the authoritative server map change command (`amx_csdm_change_map`).

### R7. Match & CSDM Management Fixes
- Fix "+ Бот" action to issue the correct server bot spawn command (`csdm_bot_add`).
- Fix weapon selection buttons to equip the selected weapon loadout (`csdm_set_primary` / `csdm_set_secondary`).
- Fix GunGame toggle: cleanly toggle GunGame mode (`csdm_set_gungame 1/0`) and keep checkbox state persistent.
- Remove extraneous wordy text ("VIP", long explanatory paragraphs).

### R8. Skins Module, 3D Viewport & In-Game Equip Fix
- Fix upside-down / vertically inverted hands and viewmodels in the 3D OpenGL FBO viewport by correctly mapping UV coordinates (`uv0=(0, 1)`, `uv1=(1, 0)`).
- Fix weapon skin selection: load and preview actual custom models from `cstrike/models/custom_skins/` (Karambit, Butterfly, Katana, AK-47 RGX, M4A1 Reaver, Deagle, etc.).
- Ensure selected skins reliably apply in-game: issue authoritative commands (`amx_set_skin <weapon> "<skin>"`), trigger auto-deploy/kill if enabled, and verify model replacement hooks.
- Trigger weapon inspect/attack animation when clicking directly on the 3D viewport canvas.
- Remove the unwanted "Перчатки" (Gloves) checkbox.

## Acceptance Criteria

### Visuals & Theming
- [ ] In Dark Theme, all text, labels, and widget values are distinctly readable with high contrast ratio against dark cards.
- [ ] No internal scrollbars appear inside setting cards; card heights adapt to content cleanly.
- [ ] Workspace tabs scroll smoothly via mouse wheel without displaying vertical scrollbar bars.
- [ ] Crosshair Live Preview animates RGB cycling when RGB mode is toggled on.
- [ ] Visuals tab displays an interactive 3D player preview with active ESP/chams/glow layers reflecting user settings.

### World & Atmosphere
- [ ] World presets (Day, Sunset, Night) switch cleanly; checkboxes remain checked and settings apply immediately.
- [ ] Screen correction sliders and toggles retain their values without rolling back.
- [ ] Enabling motion blur operates purely on blur without activating world darkness/night mode.

### Navigation & Match Controls
- [ ] Interface tab contains a simplified slider for right-side position without extra preset buttons or fragmented windows.
- [ ] Maps tab renders map thumbnails; clicking any map tile immediately triggers map change; "Ротация" и "Сменить" buttons are eliminated.
- [ ] Match tab buttons ("Добавить бота", "Выбрать оружие", "Гангейм") successfully execute their server actions without bouncing toggles or VIP text.

### Skins & Viewport
- [ ] Viewmodel hands in the 3D viewport appear right-side up with correct orientation and transforms.
- [ ] Selecting different weapons (AK-47, M4A1, AWP, Deagle, Karambit, Butterfly, Katana, etc.) updates the 3D preview and reliably equips the skin in-game.
- [ ] Clicking directly on the 3D viewport triggers the attack/inspect animation.
- [ ] "Перчатки" checkbox is completely removed.

### Verification
- [ ] `build.bat` in `master_menu` compiles cleanly with 0 errors and generates `master_menu.dll`.

## Follow-up — 2026-10-02T13:44:53Z

This is a single self-contained fix; keep it small and focused.

Fix custom skybox rendering (GIF/image) and skybox exclusion from world color modulation in the `world_mod` GoldSrc MetaHook plugin, eliminating depth threshold clipping and false wall-detection artifacts.

Working directory: C:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\source\world_mod
Integrity mode: development

## Requirements

### R1. Deterministic Skybox Segmentation
Implement a robust mechanism to segment skybox pixels from world geometry and props in the rendering pipeline without relying on scalar depth thresholding (depth >= u_skyThreshold). Evaluate candidate architectures (such as FBO Stencil Buffer tagging in Hook_R_DrawSkyBox, direct sky geometry rendering inside Hook_R_DrawSkyBox, or MRT mask textures) and implement the cleanest, most performant solution for GoldSrc MetaHook.

### R2. Seamless Custom Skybox Rendering
When a custom skybox (static image or animated GIF) is enabled, it must cover the entire sky field seamlessly across all camera viewing angles and orientations. The rendering must not clip into triangular/quadrant artifacts at cube seams, nor leave floating rectangles or leak default map sky textures on various maps (including de_dust2 and css_overpass).

### R3. Accurate Skybox Modulation Exclusion
When "Exclude skybox from modulation" is enabled (with either default or custom sky), world post-processing shaders (lighting tints, night, sunset, asphalt, and neon grid) must apply strictly to world geometry and models while leaving skybox pixels completely unaffected at all distances and viewing angles.

### R4. Distant World Geometry Preservation
World walls and structures at medium-to-long distances (depth >= 2000 units) must retain normal world textures, lighting, and modulation without being falsely categorized as skybox.

## Verification Resources

- Build script: build.bat in the working directory compiles world_mod_local.dll with 32-bit MinGW g++ and deploys to metahook\plugins\world_mod.dll.
- Standalone test harness: test_world_mod.cpp in the working directory provides offline verification helpers.

## Acceptance Criteria

### Build & Integrity
- [ ] build.bat completes cleanly with exit code 0 and deploys world_mod.dll without compiler warnings or linker errors.

### Visual & Functional Accuracy
- [ ] Skybox pixels are identified with 100% precision without scalar depth threshold comparison against distant geometry.
- [ ] Geometry at distances >= 2000 units never gets painted or replaced with skybox graphics.
- [ ] Custom skybox covers the 360-degree field of view with zero seam cutoffs or corner triangles on any camera orientation.
- [ ] When skybox modulation exclusion is enabled, rotating the camera does not cause modulation color bleed or creeping onto the sky edges.

