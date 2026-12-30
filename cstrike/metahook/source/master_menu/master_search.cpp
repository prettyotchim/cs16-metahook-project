#include "master_search.h"

#include <algorithm>
#include <stdint.h>
#include <string.h>
#include <vector>

namespace
{

struct TabMeta
{
    const char* num;
    const char* ru;
    const char* en;
};

static const TabMeta s_TabMeta[10] = {
    { "01", "ПРИЦЕЛ",        "CROSSHAIR"      },
    { "02", "ЧИТЫ",          "CHEATS"         },
    { "03", "МИР И ПОГОДА",  "WORLD"          },
    { "04", "ИНТЕРФЕЙС",     "INTERFACE"      },
    { "05", "МАТЧ",          "MATCH & MODES"  },
    { "06", "ОРУЖИЕ И БОТЫ", "WEAPONS & BOTS" },
    { "07", "СПОСОБНОСТИ",   "ABILITIES"      },
    { "08", "КАРТЫ",         "MAPS"           },
    { "09", "СКИНЫ",         "SKINS"          },
    { "10", "НАСТРОЙКИ",     "SETTINGS"       }
};

// -----------------------------------------------------------------------------
// Complete Settings Catalog (10 tabs, exact cardId & subTabIdx references)
// -----------------------------------------------------------------------------
static const MasterSearchEntry s_Catalog[] = {
    // =========================================================================
    // 01: CROSSHAIR (Tab 0) — subtabs: 0=Primary, 1=Follow Recoil, 2=Damage
    // =========================================================================
    { 0, 0, "ch_geom", "Включить кастомный прицел", "Enable Custom Crosshair",
      "Геометрия", "Geometry", "Основной", "Primary",
      "прицел кросхейр кроссхейр crosshair custom reticle перекрестие включить", "ch_enable", true },
    { 0, 0, "ch_geom", "Скрыть дефолтный прицел CS", "Hide Default CS Crosshair",
      "Геометрия", "Geometry", "Основной", "Primary",
      "скрыть убрать стандартный дефолтный дефолт прицел default crosshair cs", "ch_hide_default", true },
    { 0, 0, "ch_geom", "Длина линий прицела", "Line Length",
      "Геометрия", "Geometry", "Основной", "Primary",
      "длина размер линий прицела size length crosshair", "ch_size", false },
    { 0, 0, "ch_geom", "Зазор прицела (Gap)", "Crosshair Gap",
      "Геометрия", "Geometry", "Основной", "Primary",
      "зазор гэп гап промежуток расстояние gap crosshair", "ch_gap", false },
    { 0, 0, "ch_geom", "Толщина линий прицела", "Line Thickness",
      "Геометрия", "Geometry", "Основной", "Primary",
      "толщина ширина линий прицела thick thickness crosshair", "ch_thickness", false },
    { 0, 0, "ch_geom", "Точка в центре прицела", "Center Dot",
      "Геометрия", "Geometry", "Основной", "Primary",
      "точка центр дот размер точки dot center crosshair", "ch_dot", true },
    { 0, 0, "ch_geom", "T-образный прицел", "T-Style Crosshair",
      "Геометрия", "Geometry", "Основной", "Primary",
      "т образный т-образный t style без верхней линии crosshair", "ch_t", true },
    { 0, 0, "ch_style", "Цвет прицела", "Crosshair Color",
      "Цвет и обводка", "Style & Color", "Основной", "Primary",
      "цвет покраска прицела color palette rgb", "ch_color", false },
    { 0, 0, "ch_style", "Прозрачность прицела (Alpha)", "Opacity (Alpha)",
      "Цвет и обводка", "Style & Color", "Основной", "Primary",
      "прозрачность альфа невидимость alpha opacity crosshair", "ch_alpha", false },
    { 0, 0, "ch_style", "Внешняя обводка прицела", "Outer Outline",
      "Цвет и обводка", "Style & Color", "Основной", "Primary",
      "обводка контур толщина обводки outline border crosshair", "ch_outline", true },
    { 0, 0, "ch_style", "Перелив RGB (Chroma) и скорость", "RGB Chroma Cycle",
      "Цвет и обводка", "Style & Color", "Основной", "Primary",
      "rgb ргб радуга радужный перелив хрома chroma rainbow скорость", "ch_rainbow", true },
    { 0, 0, "ch_behav", "Режим анимации прицела", "Animation Mode",
      "Поведение", "Behavior", "Основной", "Primary",
      "статический динамический разброс плавная динамика classic dynamic smooth mode", "ch_render_mode", false },
    { 0, 0, "ch_behav", "Прицел AWP / Scout (без зума)", "AWP / Scout Crosshair (No Zoom)",
      "Поведение", "Behavior", "Основной", "Primary",
      "авп авм awp scout скаут снайпер без зума ноускоуп noscope прицел", "ch_sniper_crosshair", true },
    { 0, 0, "ch_behav", "Кастомная сетка снайпера", "Custom Sniper Scope",
      "Поведение", "Behavior", "Основной", "Primary",
      "сетка снайпера зум скоуп scope sniper awp scout", "ch_sniper", true },
    { 0, 0, "ch_behav", "Прицел в режиме спектатора / HLTV", "Spectator / HLTV Mode",
      "Поведение", "Behavior", "Основной", "Primary",
      "спектатор наблюдатель хлтв spectator hltv прицел", "ch_spectator", true },

    { 0, 1, "ch_rec_marker", "Прицел отдачи (Follow Recoil)", "Enable Follow Recoil",
      "Маркер отдачи", "Recoil Marker", "Отдача", "Follow Recoil",
      "отдача маркер отдачи рекойл фолоу follow recoil спрей spray зажим", "ch_recoil", true },
    { 0, 1, "ch_rec_marker", "Форма, размер и зазор маркера отдачи", "Recoil Marker Shape & Size",
      "Маркер отдачи", "Recoil Marker", "Отдача", "Follow Recoil",
      "форма точка крестик окружность клон размер зазор толщина обводка т-образный маркер отдачи recoil style size gap dot", "ch_recoil_style", false },
    { 0, 1, "ch_rec_dyn", "Скрывать маркер отдачи в покое", "Hide Marker When Idle",
      "Сглаживание и цвет", "Dynamics & Color", "Отдача", "Follow Recoil",
      "скрывать покой простой idle hide marker recoil", "ch_recoil_hide_idle", true },
    { 0, 1, "ch_rec_dyn", "Плавное сглаживание отдачи", "Smooth Interpolation",
      "Сглаживание и цвет", "Dynamics & Color", "Отдача", "Follow Recoil",
      "плавность сглаживание скорость интерполяция smooth speed recoil", "ch_recoil_smooth", true },
    { 0, 1, "ch_rec_dyn", "Цвет и прозрачность маркера отдачи", "Recoil Marker Color & Opacity",
      "Сглаживание и цвет", "Dynamics & Color", "Отдача", "Follow Recoil",
      "цвет прозрачность альфа маркера отдачи recoil color alpha", "ch_recoil_color", false },

    { 0, 2, "ch_dmg_disp", "Счётчик урона (Damage Counter)", "Enable Damage Counter",
      "Индикатор урона", "Damage Display", "Урон", "Damage",
      "урон дамаг дмг dmg damage счетчик счётчик цифры попаданий индикатор", "ch_dmg_enable", true },
    { 0, 2, "ch_dmg_disp", "Кастомный спрайт попадания", "Custom Hit Sprite",
      "Индикатор урона", "Damage Display", "Урон", "Damage",
      "спрайт попадания аниме хитмаркер hitmarker anime hit sprite", "ch_anime_hit", true },
    { 0, 2, "ch_dmg_disp", "Шрифт, размер и длительность урона", "Damage Font, Size & Duration",
      "Индикатор урона", "Damage Display", "Урон", "Damage",
      "шрифт размер длительность время анимация позиция дистанция урона font size duration anim", "ch_dmg_font", false },
    { 0, 2, "ch_dmg_style", "Цветовой режим и обводка цифр урона", "Damage Color Mode & Outline",
      "Стиль и звук", "Style & Audio", "Урон", "Damage",
      "цвет обводка градиент хрома apex valorant sunset цифры урона color mode outline", "ch_dmg_color_mode", false },
    { 0, 2, "ch_dmg_style", "Маркер хэдшотов (HS)", "Headshot Marker (HS)",
      "Стиль и звук", "Style & Audio", "Урон", "Damage",
      "хэдшот хедшот хс hs крит голова headshot crit marker", "ch_dmg_show_hs", true },
    { 0, 2, "ch_dmg_style", "Звук попадания и тест выстрела", "Hit Sound & Test Shot",
      "Стиль и звук", "Style & Audio", "Урон", "Damage",
      "звук попадания колокольчик динг ding хит csgo тест выстрела hit sound", "ch_dmg_sound", false },

    // =========================================================================
    // 02: CHEATS / VISUALS (Tab 1) — subtabs: 0=Player ESP, 1=Chams/Glow, 2=3rd Person & FOV
    // =========================================================================
    { 1, 0, "vis_boxes", "ВХ только на реальных игроков (без ботов)", "WH: Real Players Only (No Bots)",
      "Фильтр целей", "Target Filter", "Player ESP", "Player ESP",
      "вх wh есп esp только люди реальные игроки без ботов скрыть ботов humans only bots filter", "spec_xray_humans_only", true },
    { 1, 0, "vis_boxes", "Включить X-Ray (ESP / WH)", "Enable X-Ray (ESP)",
      "X-Ray и Боксы", "Master & Boxes", "Player ESP", "Player ESP",
      "вх wh вхшка волхак wallhack иксрей хрей xray x-ray esp есп читы визуалы", "spec_xray", true },
    { 1, 0, "vis_boxes", "Обход PVS (сквозь стены)", "Bypass PVS (Through Walls)",
      "X-Ray и Боксы", "Master & Boxes", "Player ESP", "Player ESP",
      "обход pvs пвс сквозь стены за стенами анблокер unblock walls", "spec_xray_unblock_pvs", true },
    { 1, 0, "vis_boxes", "Боксы игроков (3D / Уголки / 2D / Неон)", "Player Boxes & Style",
      "X-Ray и Боксы", "Master & Boxes", "Player ESP", "Player ESP",
      "боксы рамки квадраты куб уголки толщина заливка длина box style corners 3d 2d neon", "spec_xray_box", true },
    { 1, 0, "vis_skel", "Скелет игроков (кости)", "Player Skeleton",
      "Скелет и Голова", "Skeleton & Head", "Player ESP", "Player ESP",
      "скелет кости толщина костей прозрачность скелета skeleton bone bones", "spec_xray_skeleton", true },
    { 1, 0, "vis_skel", "Хитбокс головы и цвет", "Head Hitbox & Color",
      "Скелет и Голова", "Skeleton & Head", "Player ESP", "Player ESP",
      "голова хитбокс свечение головы точка в голову цвет головы head hitbox", "spec_xray_head", false },
    { 1, 0, "vis_ind", "Имя игрока, аватарка Steam и стиль плашки", "Player Name, Avatar & Badge Style",
      "Индикаторы и Лучи", "Indicators & Tracers", "Player ESP", "Player ESP",
      "имя ник над головой аватарка стим плашка бейдж name steam avatar badge", "spec_xray_name", true },
    { 1, 0, "vis_ind", "Индикатор здоровья (HP) и заливка бокса", "Health (HP) Indicator & Numeric HP",
      "Индикаторы и Лучи", "Indicators & Tracers", "Player ESP", "Player ESP",
      "хп hp здоровье полоска здоровья заливка числовое значение health", "spec_xray_health", false },
    { 1, 0, "vis_ind", "Дистанция до цели", "Target Distance",
      "Индикаторы и Лучи", "Indicators & Tracers", "Player ESP", "Player ESP",
      "дистанция расстояние метры до врага distance", "spec_xray_distance", true },
    { 1, 0, "vis_ind", "3D-луч взгляда (Sight Line)", "3D Sight Line",
      "Индикаторы и Лучи", "Indicators & Tracers", "Player ESP", "Player ESP",
      "луч взгляда направление взгляда sight line", "spec_xray_sight_line", true },
    { 1, 0, "vis_ind", "Линии к игрокам (Snaplines)", "Screen Snaplines",
      "Индикаторы и Лучи", "Indicators & Tracers", "Player ESP", "Player ESP",
      "снаплайн снаплайны линии к игрокам snaplines трейсер", "spec_xray_snaplines", true },
    { 1, 0, "vis_ind", "Динамические лучи к врагам и союзникам", "Enemy & Teammate Tracer Rays",
      "Индикаторы и Лучи", "Indicators & Tracers", "Player ESP", "Player ESP",
      "лучи трассеры трейсеры враги союзники розовые лучи rays tracers pink human", "spec_xray_rays", true },
    { 1, 0, "vis_colors", "Цвета команд (T / CT), непрозрачность и затухание", "ESP Colors (T / CT), Opacity & Fade",
      "Цвета и Дистанция", "Colors & Fade", "Player ESP", "Player ESP",
      "цвета esp террористы спецназ единый цвет непрозрачность дистанция затухания fade alpha t ct", "spec_xray_common_color", false },

    { 1, 1, "vis_glow", "Включить свечение моделей (Chams / Glow)", "Enable Player Glow (Chams / Glow)",
      "Свечение моделей", "Player Chams & Glow", "Chams / Glow", "Chams / Glow",
      "чамс чамсы глоу свечение обводка моделей контур оболочка chams glow outline shell", "spec_xray_glow", true },
    { 1, 1, "vis_glow", "Режим видимости свечения (Vis Only / Сквозь стены)", "Glow Visibility Mode (Vis Only)",
      "Свечение моделей", "Player Chams & Glow", "Chams / Glow", "Chams / Glow",
      "прямая видимость за стенами двухцветный vis only visible occluded glow", "spec_xray_glow_wall", false },
    { 1, 1, "vis_glow", "Стиль, интенсивность и цвет свечения", "Glow Style, Intensity & Color",
      "Свечение моделей", "Player Chams & Glow", "Chams / Glow", "Chams / Glow",
      "стиль сила интенсивность цвет свечения glow style power color team", "spec_xray_glow_power", false },

    { 1, 2, "vis_fov", "Кастомный угол обзора (FOV)", "Custom Field of View (FOV)",
      "Угол обзора (FOV)", "Field of View", "3-е лицо и FOV", "3rd Person & FOV",
      "fov фов фоф угол обзора обзор поле зрения зум отдаление камеры field of view", "spec_custom_fov", true },
    { 1, 2, "vis_fov", "Не отдалять руки при высоком FOV (90°)", "Lock Viewmodel Distance (90°)",
      "Угол обзора (FOV)", "Field of View", "3-е лицо и FOV", "3rd Person & FOV",
      "руки вьюмодель отдаление оружия дистанция рук fov 90 viewmodel lock", "spec_custom_fov_lock_vm", true },
    { 1, 2, "vis_tp_cam", "Вид от 3-го лица (Third-Person)", "Enable Third-Person View",
      "Камера 3-го лица", "Third-Person Camera", "3-е лицо и FOV", "3rd Person & FOV",
      "третье 3е 3-е лицо камера со спины third person tp thirdperson", "spec_tp", true },
    { 1, 2, "vis_tp_cam", "Клавиша 3-го лица и смена плеча", "Third-Person & Shoulder Swap Keys",
      "Камера 3-го лица", "Third-Person Camera", "3-е лицо и FOV", "3rd Person & FOV",
      "клавиша бинд третьего лица смена плеча tp key swap shoulder", "spec_tp_key", false },
    { 1, 2, "vis_tp_cam", "Дистанция, высота, плечо и коллизия камеры", "Camera Distance, Height & Collision",
      "Камера 3-го лица", "Third-Person Camera", "3-е лицо и FOV", "3rd Person & FOV",
      "дистанция смещение сторона плеча высота коллизия плавная скорость камеры camera dist up right smooth", "spec_tp_dist", false },
    { 1, 2, "vis_tp_shoot", "Сведение параллакса и авто-зум снайперки", "Aim Convergence & Auto-1st Person Scope",
      "Стрельба и Лазер", "Shooting & Laser", "3-е лицо и FOV", "3rd Person & FOV",
      "параллакс сведение авто зум снайперка 1е лицо прозрачность модели наклон корпуса converge scope alpha pitch", "spec_tp_aim_converge", true },
    { 1, 2, "vis_tp_shoot", "Лазерный прицел ствола и цвет", "Barrel Laser Sight & Color",
      "Стрельба и Лазер", "Shooting & Laser", "3-е лицо и FOV", "3rd Person & FOV",
      "лазер лазерный прицел точка на стене цвет лазера laser sight dot beam", "spec_tp_laser", false },

    // =========================================================================
    // 03: WORLD & WEATHER (Tab 2) — subtabs: 0=Atmosphere, 1=Sky&Light, 2=Weather&Fog, 3=Water&Mat, 4=Blur&Particles
    // =========================================================================
    { 2, 0, "WorldMasterCard", "Шейдерная модуляция мира (Master)", "World Shader Modulation (Master)",
      "Управление миром", "World Master Control", "Атмосфера", "Atmosphere",
      "мир шейдеры модуляция атмосферы постобработка главный переключатель world enable", "wm_enable", true },
    { 2, 0, "WorldMasterCard", "Исключить руки и оружие из шейдеров мира", "Exclude Hands & Weapon",
      "Управление миром", "World Master Control", "Атмосфера", "Atmosphere",
      "исключить руки оружие вьюмодель viewmodel exclude", "wm_viewmodel_exclude", true },
    { 2, 0, "WorldMasterCard", "Зимний даст (снег на Dust / Dust2)", "Winter Dust (Dust / Dust2)",
      "Управление миром", "World Master Control", "Атмосфера", "Atmosphere",
      "зимний даст снег снежные текстуры dust dust2 winter snow", "wm_winter_dust", true },
    { 2, 0, "WorldMasterCard", "Сбросить настройки мира", "Reset World Defaults",
      "Управление миром", "World Master Control", "Атмосфера", "Atmosphere",
      "сброс сбросить мир по умолчанию wm reset", "", false },
    { 2, 0, "WorldPresetsCard", "Пресеты атмосферы (Ночь / Закат / Нуар / Cyberpunk / Synthwave)", "Visual Atmosphere Presets (1-Click)",
      "Пресеты атмосферы", "Atmosphere Presets", "Атмосфера", "Atmosphere",
      "пресеты атмосфера cs2 clean глубокая ночь закат golden нуар асфальт киберпанк синтвейв synthwave cyberpunk noir", "", false },
    { 2, 0, "WorldColorGrading", "Цветокоррекция экрана", "Enable Color Grading",
      "Цветокоррекция экрана", "Color Grading", "Атмосфера", "Atmosphere",
      "цветокоррекция цветокор фильтры колор грейдинг color grading sky exclude", "wm_grading", true },
    { 2, 0, "WorldColorGrading", "Насыщенность (Vibrance)", "Saturation (Vibrance)",
      "Цветокоррекция экрана", "Color Grading", "Атмосфера", "Atmosphere",
      "насыщенность вибрация сочность цвета saturation vibrance", "wm_saturation", false },
    { 2, 0, "WorldColorGrading", "Контраст и яркость / экспозиция", "Contrast & Brightness / Exposure",
      "Цветокоррекция экрана", "Color Grading", "Атмосфера", "Atmosphere",
      "контраст яркость экспозиция светло темно contrast brightness exposure", "wm_contrast", false },
    { 2, 0, "WorldColorGrading", "Температура цвета (Холод / Тепло)", "Temperature (Cool / Warm)",
      "Цветокоррекция экрана", "Color Grading", "Атмосфера", "Atmosphere",
      "температура холод тепло синий теплый оттенок temperature cool warm", "wm_temperature", false },
    { 2, 0, "WorldColorGrading", "Чёткость / Резкость (Clarity / Sharpen)", "Clarity / Sharpen",
      "Цветокоррекция экрана", "Color Grading", "Атмосфера", "Atmosphere",
      "четкость чёткость резкость шарпен clarity sharpen fast sharpen", "wm_sharpen", false },
    { 2, 0, "WorldLightingCard", "Режим ночи и затемнение", "Night Mode & Darkness",
      "Освещение мира", "World Lighting", "Атмосфера", "Atmosphere",
      "ночь ночной режим темнота затемнение night darkness", "wm_night", true },
    { 2, 0, "WorldLightingCard", "Режим заката и теплота лучей", "Sunset Mode & Golden Rays",
      "Освещение мира", "World Lighting", "Атмосфера", "Atmosphere",
      "закат золотой час теплый свет sunset warmth golden", "wm_sunset", true },
    { 2, 0, "WorldLightingCard", "Стиль Асфальт (Dark)", "Asphalt Style",
      "Освещение мира", "World Lighting", "Атмосфера", "Atmosphere",
      "асфальт темный стиль серый asphalt darkness", "wm_asphalt", true },
    { 2, 0, "WorldScalingCard", "Оптимизация 3K+ и масштаб рендера", "3K+ Optimization & Render Scale",
      "Оптимизация 3K+ / Масштаб", "3K+ Optimization & Scaling", "Атмосфера", "Atmosphere",
      "оптимизация фпс fps 3k 4k масштаб рендера разрешение autoscale render scale", "wm_3k_autoscale", false },

    { 2, 1, "WorldCustomSky", "Кастомный скайбокс (небо из файла)", "Custom Skybox",
      "Кастомный скайбокс", "Custom Skybox", "Небо и Свет", "Sky & Light",
      "скайбокс скаибокс небо текстура неба панорама проводник пресеты skybox custom sky", "wm_custom_sky_enable", true },
    { 2, 1, "WorldSkyProj", "Проекция, яркость, вращение и горизонт скайбокса", "Skybox Projection & Animation",
      "Проекция скайбокса", "Skybox Projection", "Небо и Свет", "Sky & Light",
      "проекция купол панорама цилиндр вращение неба горизонт гиф gif анимация скайбокса rotation horizon", "wm_custom_sky_mode", false },
    { 2, 1, "WorldProcSky", "Процедурное живое небо и облака", "Procedural Live Sky + Clouds",
      "Процедурное небо и лучи", "Procedural Sky & God Rays", "Небо и Свет", "Sky & Light",
      "процедурное живое небо облака тучи плотность ветер высота азимут солнца clouds sun elevation azimuth", "wm_proc_sky", true },
    { 2, 1, "WorldProcSky", "Объёмные солнечные лучи (God Rays)", "Volumetric God Rays",
      "Процедурное небо и лучи", "Procedural Sky & God Rays", "Небо и Свет", "Sky & Light",
      "лучи солнца солнечные лучи объемные годрейс год рейс шлейф god rays godrays", "wm_godrays", true },
    { 2, 1, "WorldPostFX", "GTAO / Контактные тени", "GTAO / Contact Shadows",
      "Тени и HDR Bloom", "GTAO Shadows & HDR Bloom", "Небо и Свет", "Sky & Light",
      "гтао gtao тени контактные тени радиус сила теней ambient occlusion shadows", "wm_gtao", true },
    { 2, 1, "WorldPostFX", "HDR Bloom (свечение ярких участков)", "HDR Bloom (Dual Kawase)",
      "Тени и HDR Bloom", "GTAO Shadows & HDR Bloom", "Небо и Свет", "Sky & Light",
      "блум блом блм bloom хдр hdr свечение засвет порог яркости рассеивание kawase", "wm_bloom", true },

    { 2, 2, "WeatherModeCard", "Режим погоды (Дождь / Гроза)", "Weather Mode & Presets",
      "Режим погоды", "Weather Mode", "Погода и Туман", "Weather & Fog",
      "погода дождь ливень гроза осадки weather rain storm", "wm_weather_mode", false },
    { 2, 2, "WeatherDynamicCard", "Динамическая смена погоды и таймлайн", "Dynamic Weather Cycle & Timeline",
      "Динамическая погода", "Dynamic Weather", "Погода и Туман", "Weather & Fog",
      "динамическая смена погоды цикл скорость таймлайн фаза погоды утро день закат гроза dynamic weather", "wm_weather_dynamic", true },
    { 2, 2, "WeatherPrecipCard", "Интенсивность осадков, ветер и проверка крыш", "Precipitation, Wind & Roof Check",
      "Осадки и эффекты", "Precipitation & Effects", "Погода и Туман", "Weather & Fog",
      "осадки интенсивность ветер направление размер капель крыши сухо в помещении roof clip wind", "wm_weather_intensity", false },
    { 2, 2, "WeatherPrecipCard", "Капли дождя по краям экрана (Lens Drops)", "Screen-Edge Lens Drops",
      "Осадки и эффекты", "Precipitation & Effects", "Погода и Туман", "Weather & Fog",
      "капли на экране линза стекло lens drops", "wm_weather_lens_drops", true },
    { 2, 2, "WeatherPrecipCard", "Молнии и раскаты грома", "Lightning & Thunder",
      "Осадки и эффекты", "Precipitation & Effects", "Погода и Туман", "Weather & Fog",
      "молния молнии гром гроза частота молний lightning thunder", "wm_weather_lightning", true },
    { 2, 2, "WeatherAudioCard", "Атмосферный звук погоды и громкость", "Ambient Weather Audio & Volume",
      "Атмосферный звук", "Ambient Audio", "Погода и Туман", "Weather & Fog",
      "звук погоды эмбиент громкость дождя приглушение под крышей audio volume muffle", "wm_weather_sound", true },
    { 2, 2, "WorldFogCard", "Атмосферный 3D-туман (World Fog)", "Atmospheric 3D World Fog",
      "Атмосферный 3D-туман", "World Fog", "Погода и Туман", "Weather & Fog",
      "туман дымка фог fog silent hill киберпанк песчаная буря густота плотность цвет тумана", "wm_fog", true },
    { 2, 2, "WorldFogCard", "Начало, горизонт, кривая и приземный туман (Z)", "Fog Start, End, Curve & Ground Height",
      "Атмосферный 3D-туман", "World Fog", "Погода и Туман", "Weather & Fog",
      "начало горизонт тумана кривая затухания приземный высотный z исключить небо fog start end height", "wm_fog_height_enable", true },

    { 2, 3, "WaterPuddlesCard", "Реалистичная вода (3D волны / SSR)", "Realistic Water (3D Waves / SSR)",
      "Вода и лужи", "Water & Puddles", "Вода и Материалы", "Water & Mat.",
      "вода волны прозрачность преломление пена ssr water waves clarity refract foam", "wm_water", true },
    { 2, 3, "WaterPuddlesCard", "Мокрый пол и лужи (SSR)", "Wet Floor & Puddles (SSR)",
      "Вода и лужи", "Water & Puddles", "Вода и Материалы", "Water & Mat.",
      "лужи мокрый пол отражения рябь капель ssr puddles wet reflect raindrop", "wm_puddles", true },
    { 2, 3, "NeonGridCard", "Процедурная 3D-сетка Трон (Neon Grid)", "Procedural Tron 3D Grid (Neon)",
      "Неоновая сетка Трон", "Tron 3D Grid", "Вода и Материалы", "Water & Mat.",
      "неон неоновая сетка трон tron grid шаг толщина интенсивность исключать небо", "wm_neon_grid", true },
    { 2, 3, "ChromeCard", "Металлический хром (зеркальные материалы)", "Metallic Chrome",
      "Металлический хром", "Metallic Chrome", "Вода и Материалы", "Water & Mat.",
      "хром металл зеркальный серебро золото бронза ртуть изумруд френель chrome fresnel reflectivity", "wm_chrome", true },
    { 2, 3, "SkinLightCard", "Освещение скинов (Rim-Light & Specular)", "Skin Lighting (Rim & Specular)",
      "Освещение скинов", "Skin Lighting", "Вода и Материалы", "Water & Mat.",
      "освещение скинов римлайт контровой свет блики металлический блеск rim specular skin light", "wm_skin_light", true },

    { 2, 4, "MotionBlurCard", "Motion Blur (размытие в движении)", "Cinematic GPU Motion Blur",
      "GPU Motion Blur", "GPU Motion Blur", "Блюр и Партиклы", "Blur & Particles",
      "блюр блур моушн моушен размытие в движении мыло шлейф смазывание blur motion blur", "ch_mb_enable", true },
    { 2, 4, "MotionBlurCard", "Сила размытия (Blur Strength)", "Blur Strength",
      "GPU Motion Blur", "GPU Motion Blur", "Блюр и Партиклы", "Blur & Particles",
      "сила блюра размытия процент интенсивность blur strength motion", "ch_mb_strength", false },
    { 2, 4, "MotionBlurCard", "Фокус в центре, порог доводки и сэмплы GPU", "Center Focus, Deadzone & GPU Samples",
      "GPU Motion Blur", "GPU Motion Blur", "Блюр и Партиклы", "Blur & Particles",
      "фокус центр порог микро доводка сэмплы половинный буфер исключить оружие блюр motion focus deadzone samples", "ch_mb_center_focus", false },
    { 2, 4, "MotionBlurCard", "Размытие при движении (Strafe / Run) и тест", "Movement Blur (Strafe/Run) & Test",
      "GPU Motion Blur", "GPU Motion Blur", "Блюр и Партиклы", "Blur & Particles",
      "блюр бег стрейф движение тест размытия movement strafe run blur test", "ch_mb_movement", true },
    { 2, 4, "ParticlesCard", "Атмосферные партиклы (Пыль / Искры / Сакура / Снег)", "Atmospheric Particles",
      "Атмосферные партиклы", "Atmospheric Particles", "Блюр и Партиклы", "Blur & Particles",
      "партиклы частицы пыль искры лепестки сакуры светлячки зимний снег particles sakura dust embers fireflies", "wm_part_enable", true },
    { 2, 4, "ParticlesCard", "Форма, количество, размер, скорость и ветер партиклов", "Particle Shape, Count, Size & Wind",
      "Атмосферные партиклы", "Atmospheric Particles", "Блюр и Партиклы", "Blur & Particles",
      "форма размер количество плотность скорость турбулентность вихри ветер цвет png спрайт партиклов", "wm_part_count", false },

    // =========================================================================
    // 04: INTERFACE (Tab 3) — subtabs: 0=HUD & Hologram, 1=Radar, 2=Killfeed & Report, 3=Frametime
    // =========================================================================
    { 3, 0, "HudStyleCard", "Режим HUD (3D Голограмма / Классический)", "HUD Style (3D Hologram / Classic)",
      "Стиль HUD", "HUD Style", "HUD и Голограмма", "HUD & Hologram",
      "худ hud интерфейс валорант valorant голограмма hologram стиль классический режим 3d", "vh_enable", true },
    { 3, 0, "HudStyleCard", "Скрыть стандартный HUD CS 1.6 и скорборд TAB", "Hide Default CS 1.6 HUD & TAB Scoreboard",
      "Стиль HUD", "HUD Style", "HUD и Голограмма", "HUD & Hologram",
      "скрыть стандартный дефолтный худ hud cs 1.6 таблица счета таб tab скорборд scoreboard dm topbar", "vh_hide_default", true },
    { 3, 1, "HudRadarCard", "Радар (PVS / CS2 / вращение / стиль / прозрачность)", "Tactical Radar (PVS / CS2 / Rotate / Style / Opacity)",
      "Радар", "Radar", "Радар", "Radar",
      "радар миникарта radar pvs cs2 враги вращение прозрачность размер зум текстурный схема карта ffa", "vh_radar_enable", true },
    { 3, 0, "HudHoloCard", "3D Голограмма на оружии (элементы и позиция)", "3D Weapon Hologram (Stats & Position)",
      "Настройка голограммы", "Hologram Settings", "HUD и Голограмма", "HUD & Hologram",
      "голограмма 3d патроны хп броня wasd скорость spd наклон поворот масштаб позиция перекрытие", "vh_holo_enable", true },
    { 3, 0, "HudHoloCard", "Режим голограммы для ножа (статично / рука / нож)", "Knife Hologram Mode",
      "Настройка голограммы", "Hologram Settings", "HUD и Голограмма", "HUD & Hologram",
      "нож голограмма рука правая левая статично осмотр knife mode", "vh_holo_knife_mode", false },
    { 3, 0, "HudClassicCard", "Классический Ribbon HUD (масштаб, смещение, палитра)", "Classic Ribbon HUD (Scale, Offset & Palette)",
      "Классический HUD", "Classic HUD", "HUD и Голограмма", "HUD & Hologram",
      "масштаб размер скейл hud позиция правого блока патроны смещение цвет лента акцент палитра candy pink", "vh_scale", false },

    { 3, 2, "HudKillfeedCard", "Стилизованный киллфид Valorant", "Stylized Killfeed",
      "Киллфид", "Killfeed", "Киллфид и Отчёт", "Killfeed & Report",
      "киллфид килфид убийства фраги оповещения killfeed", "vh_killfeed", true },
    { 3, 2, "HudKillfeedCard", "Аватары Steam, серии убийств и подсветка PvP", "Killfeed Avatars, Streaks & PvP",
      "Киллфид", "Killfeed", "Киллфид и Отчёт", "Killfeed & Report",
      "аватарки стим серии стрик подсветка пвп pvp свои фраги длительность строки киллфид", "vh_killfeed_pvp_highlight", true },
    { 3, 2, "HudCombatReportCard", "Сводка после смерти (Combat Report)", "Combat Report (Post-Mortem)",
      "Combat Report", "Combat Report", "Киллфид и Отчёт", "Killfeed & Report",
      "сводка после смерти репорт урон убийца броня хп врага combat report", "vh_combatreport", true },

    { 3, 3, "FtGeneralCard", "Монитор фреймтайма (график FPS / ms)", "Frametime Graph Monitor",
      "Монитор производительности", "Frametime Monitor", "Фреймтайм", "Frametime",
      "фреймтайм график фпс fps лаги задержка кадра frametime ms latency", "ft_enable", true },
    { 3, 3, "FtLayoutCard", "Позиция, толщина линии и шкала Max/Min FPS", "Graph Position, Scale & FPS Limits",
      "Позиция и шкала", "Position & Scale", "Фреймтайм", "Frametime",
      "отступ позиция шкала целевые линии макс мин фпс графика frametime margin fps", "ft_max_fps", false },

    // =========================================================================
    // 05: MATCH & MODES (Tab 4)
    // =========================================================================
    { 4, 0, "MatchGameModeCard", "Режим игры (DM / Retake / Escalation / Scoutsman)", "Game Mode Selection",
      "Режим игры", "Game Mode", "", "",
      "режим игры матч дм dm ретейк ретеик retake эскалация escalation снайперы перелетные scoutsman", "amx_gamemode", false },
    { 4, 0, "MatchGameModeCard", "Длительность матча (таймлимит)", "Match Duration",
      "Режим игры", "Game Mode", "", "",
      "длительность время матча таймлимит минуты timelimit duration", "", false },
    { 4, 0, "MatchGameModeCard", "Настройки Retake (способности, боты, таймер C4)", "Retake Settings (Bots, C4 Timer)",
      "Режим игры", "Game Mode", "", "",
      "ретейк retake способности боты защиты таймер c4 бомба", "retake_abilities", true },
    { 4, 0, "MatchGameModeCard", "Настройки Escalation (подсветка ботов при спавне)", "Escalation Spawn Bot Highlight",
      "Режим игры", "Game Mode", "", "",
      "эскалация escalation подсветка ботов спавн вх arena", "esca_spawn_box", true },
    { 4, 0, "MatchGameModeCard", "Настройки Scoutsman (гравитация, airaccel, точность)", "Scoutsman (Gravity, Air Accel, FFA)",
      "Режим игры", "Game Mode", "", "",
      "скаут перелетные снайперы гравитация контроль в воздухе точность боты scoutsman gravity ffa", "sm_gravity", false },
    { 4, 0, "QuickModeLaunchCard", "Быстрый запуск режимов и карт", "Quick Mode Launch",
      "Быстрый запуск", "Quick Mode Launch", "", "",
      "быстрый запуск retake dust2 mirage inferno arena dizzy lake", "", false },
    { 4, 0, "DmUpgradesCard", "Kill-Pulse WH (скан при фраге)", "Kill-Pulse WH (Scan on Kill)",
      "Улучшения DM", "DM Upgrades", "", "",
      "килл пульс килпульс скан при фраге вх killpulse kill pulse", "dm_killpulse", true },
    { 4, 0, "DmUpgradesCard", "Last Stand (виньетка при низком HP)", "Last Stand (Low HP Vignette)",
      "Улучшения DM", "DM Upgrades", "", "",
      "ласт стенд виньетка низкое хп порог интенсивность last stand low hp vignette", "wm_last_stand", true },
    { 4, 0, "DmUpgradesCard", "Охота за целью (Bounty)", "Bounty Target Hunt",
      "Улучшения DM", "DM Upgrades", "", "",
      "баунти охота за целью оружие bounty target", "dm_bounty", true },
    { 4, 0, "DmUpgradesCard", "Умный спавн ботов (500–1400u)", "Smart Bot Spawn (500–1400u)",
      "Улучшения DM", "DM Upgrades", "", "",
      "умный спавн дистанция ботов респавн smart spawn", "csdm_smart_spawn", true },
    { 4, 0, "DmUpgradesCard", "Хэдшот: полная обойма + 25 HP", "Headshot: Full Clip + 25 HP",
      "Улучшения DM", "DM Upgrades", "", "",
      "хэдшот пополнение обойма патроны хп рефилл headshot refill", "dm_hs_refill", true },
    { 4, 0, "DmUpgradesCard", "Авто-распрыжка (Bunnyhop)", "Auto Bunnyhop (Bhop)",
      "Улучшения DM", "DM Upgrades", "", "",
      "бхоп банихоп баннихоп распрыжка прыжки bhop bunnyhop", "spec_bhop", true },
    { 4, 0, "DmUpgradesCard", "Авто-даблдак / SGS (ускорение на приседаниях)", "Auto Double-Duck / SGS (Crouch Speed)",
      "Улучшения DM", "DM Upgrades", "", "",
      "даблдак ддран сгс гс граунд стрейф присед приседания русский бег ddrun double duck ground strafe gs sgs russian walk auto strafe автострейф пкм rmb mouse2 mouse5 гибрид hybrid awp авп", "spec_ddrun", true },

    // =========================================================================
    // 06: WEAPONS & BOTS (Tab 5)
    // =========================================================================
    { 5, 0, "WeaponsLoadoutCard", "Гонка вооружений (Gun Game / Arms Race)", "Gun Game / Arms Race",
      "Экипировка оружия", "Equipment Loadout", "", "",
      "гонка вооружений гангейм гангей gun game gungame arms race пул оружия киллы", "csdm_gungame", true },
    { 5, 0, "WeaponsLoadoutCard", "Экипировка оружия и глушитель M4A1", "Primary / Secondary Loadout & M4A1 Silencer",
      "Экипировка оружия", "Equipment Loadout", "", "",
      "оружие экипировка лоудаут калаш ак м4 m4a1 авп awp scout famas mp5 дигл usp glock глушитель", "csdm_m4a1_silencer", true },
    { 5, 0, "BotsControlCard", "Добавить / кикнуть ботов", "Add / Kick Bots",
      "Боты и спавны", "Bots & Spawns", "", "",
      "бот боты добавить кикнуть убрать всех ботов bot add kick", "", false },
    { 5, 0, "BotsControlCard", "Ботов в DM (по дефолту, 0–20)", "Default Bots in DM (0–20)",
      "Боты и спавны", "Bots & Spawns", "", "",
      "боты количество по дефолту умолчанию квота лимит dm default bots quota count 0 20", "dm_default_bots", false },
    { 5, 0, "BotsControlCard", "Зелёные лучи спавнов (Visual Spawns)", "Show Green Spawn Beams (Visual Spawns)",
      "Боты и спавны", "Bots & Spawns", "", "",
      "зеленые зелёные лучи спавны точки спавна visual spawns", "csdm_visual_spawns", true },
    { 5, 0, "BotsControlCard", "Убить себя (респавн / kill)", "Suicide (Respawn)",
      "Боты и спавны", "Bots & Spawns", "", "",
      "убить себя суицид респавн kill suicide respawn", "", false },
    { 5, 0, "BotAiCard", "Сложность ботов (1–100)", "Bot Difficulty (1–100)",
      "Сложность ботов", "Bot Difficulty", "", "",
      "сложность скилл реакция хэдшоты урон ботов bot skill difficulty yapb", "bot_skill", false },
    { 5, 0, "BotAiCard", "Без кемпа (активные боты)", "Anti-Camp (Active Bots)",
      "Сложность ботов", "Bot Difficulty", "", "",
      "антикемп без кемпа активные боты не сидят в углах anticamp camp", "bot_anticamp", true },
    { 5, 0, "BotAiCard", "Характер ботов (Обычный / Смешанный / Агрессия)", "Bot Personality (Normal / Mixed / Rusher)",
      "Сложность ботов", "Bot Difficulty", "", "",
      "характер поведение агрессия рашер bot personality rusher", "bot_personality", false },

    // =========================================================================
    // 07: ABILITIES (Tab 6)
    // =========================================================================
    { 6, 0, "AbilitiesTopStrip", "Сброс способностей каждый раунд и сброс биндов", "Reset Abilities Each Round & Default Binds",
      "Способности", "Abilities", "", "",
      "способности абилки сброс каждый раунд бинды abilities reset", "amx_abilities_round_reset", true },
    { 6, 0, "AbilityCard_0", "Способность: Рывок (Dash)", "Ability: Dash",
      "Способности", "Abilities", "", "",
      "рывок дэш деш dash phase способность бинд", "", false },
    { 6, 0, "AbilityCard_1", "Способность: Высокий прыжок (High Jump)", "Ability: High Jump",
      "Способности", "Abilities", "", "",
      "высокий прыжок пуш джамп high jump push способность бинд", "", false },
    { 6, 0, "AbilityCard_2", "Способность: Телепорт (Teleport)", "Ability: Teleport",
      "Способности", "Abilities", "", "",
      "телепорт тп tp teleport способность бинд", "", false },
    { 6, 0, "AbilityCard_3", "Способность: Стенка (Wall)", "Ability: Wall",
      "Способности", "Abilities", "", "",
      "стенка стена барьер wall способность бинд", "", false },
    { 6, 0, "AbilityCard_4", "Способность: Назад во времени (Recall)", "Ability: Recall",
      "Способности", "Abilities", "", "",
      "назад во времени откат реколл recall способность бинд", "", false },
    { 6, 0, "AbilityCard_5", "Способность: 3-е лицо (бинд)", "Ability: 3rd Person Bind",
      "Способности", "Abilities", "", "",
      "третье 3е лицо бинд камеры third person ability", "", false },

    // =========================================================================
    // 08: MAPS (Tab 7) — subTabIdx: 0=DM, 1=Retake, 2=Escalation, 3=Scouts,
    //                    4=DM Winter, 5=Others Snowballs, 6=Others BHOP,
    //                    10=All, 11=Classic, 12=CS:S, 13=Small, 14=Valorant, 15=Winter
    // =========================================================================
    { 7, 10, "MapGridScrollArea", "Браузер карт, поиск и ротация (DM — Все)", "Map Browser, Search & Rotation (DM — All)",
      "Карты DM", "DM Maps", "DM > Все", "DM > All",
      "карты мапы ротация поиск смена карты browser rotation maps all все", "", false },
    { 7, 11, "MapGridScrollArea", "Классические карты (Classic)", "Classic Maps",
      "Карты DM", "DM Maps", "DM > Классика", "DM > Classic",
      "классика классические dust2 mirage inferno tuscan aztec mansion classic maps", "", false },
    { 7, 12, "MapGridScrollArea", "Карты Counter-Strike: Source (CS:S)", "Counter-Strike: Source Maps (CS:S)",
      "Карты DM", "DM Maps", "DM > CS:S", "DM > CS:S",
      "ксс сорс css cs:s source overpass cbble ancient bank dust2night mirage go maps", "", false },
    { 7, 13, "MapGridScrollArea", "Малые карты (Small)", "Small Maps",
      "Карты DM", "DM Maps", "DM > Малые", "DM > Small",
      "малые маленькие мини compact mini small mansion japansion training outside death arena", "", false },
    { 7, 14, "MapGridScrollArea", "Карты Valorant", "Valorant Maps",
      "Карты DM", "DM Maps", "DM > Valorant", "DM > Valorant",
      "валорант valorant pearl breeze sunset lotus fracture maps", "", false },
    { 7, 4, "MapGridScrollArea", "Зимние карты (коллекция Winter)", "Winter Maps Collection",
      "Зимние карты", "Winter Maps", "DM > Зимние", "DM > Winter",
      "зимние карты зима снег рождество xmas winter snow maps", "", false },
    { 7, 1, "MapGridScrollArea", "Карты для Retake", "Retake Maps",
      "Карты Retake", "Retake Maps", "Retake", "Retake",
      "карты ретейк retake dust2 mirage inferno", "", false },
    { 7, 2, "MapGridScrollArea", "Арены Escalation", "Escalation Arenas",
      "Арены Escalation", "Escalation Arenas", "Escalation", "Escalation",
      "арены эскалация gauntlet escalation maps", "", false },
    { 7, 3, "MapGridScrollArea", "Карты Перелётные снайперы (Scoutsman)", "Scoutsman Maps",
      "Карты Scouts", "Scouts Maps", "Scouts", "Scouts",
      "карты снайперы скаут dizzy oasis lake scoutsman", "", false },
    { 7, 5, "SnowLaunchCard", "Режим Снежки (Snowball Fight)", "Snowball Fight Mode",
      "Снежки — Запуск", "Snowball Launch", "Другое > Снежки", "Others > Snowballs",
      "снежки снежок xmas dust2 гирлянды новый год snowball fight holiday others другое", "", false },
    { 7, 5, "SnowActionsCard", "Праздничные действия (салют, подарки, джингл)", "Holiday Actions (Fireworks, Gifts, Jingle)",
      "Праздничные действия", "Holiday Actions", "Другое > Снежки", "Others > Snowballs",
      "салют фейерверк подарки джингл мини событие fireworks gifts jingle event", "", false },
    { 7, 5, "SnowRulesCard", "Правила снежков (ваншот, урон, бомба, Царь Ёлки, заморозка)", "Snowball Rules (Damage, Frost, Gifts, Hill)",
      "Настройки режима", "Snowball Rules", "Другое > Снежки", "Others > Snowballs",
      "снежки правила ваншот урон бомба залп заморозка обморожение рикошет костры снеговики турели царь елки ёлки", "snow_oneshot", true },
    { 7, 6, "BhopFeaturedCard", "Режим BHOP и трасса Winter Odyssey (6 биомов)", "BHOP Mode & Winter Odyssey Trail",
      "BHOP — Главная трасса", "BHOP — Featured Trail", "Другое > BHOP", "Others > BHOP",
      "бхоп банихоп паркур трасса зима одиссея winter odyssey bhop trail zeus tag others другое", "", false },
    { 7, 6, "BhopMapsCard", "Все BHOP карты на ПК", "All BHOP Maps on PC",
      "BHOP — Карты", "BHOP — Maps", "Другое > BHOP", "Others > BHOP",
      "бхоп карты bhop maps datinglove styleer odyssey паркур", "", false },
    { 7, 6, "BhopSettingsCard", "Настройки BHOP (авто-распрыжка и предсказание)", "BHOP Settings (Auto-Bhop & Prediction)",
      "BHOP — Настройки", "BHOP — Settings", "Другое > BHOP", "Others > BHOP",
      "авто бхоп распрыжка предсказание приклеивание bhop settings prediction", "spec_bhop", true },
    { 7, 6, "BhopSettingsCard", "Авто-даблдак / SGS (GS, DDRun, авто-стрейф)", "Auto Double-Duck / SGS (GS, DDRun, Auto-Strafe)",
      "BHOP — Настройки", "BHOP — Settings", "Другое > BHOP", "Others > BHOP",
      "даблдак ддран сгс гс граунд стрейф присед приседания русский бег ddrun double duck ground strafe gs sgs russian walk автострейф пкм rmb mouse2 mouse5 гибрид hybrid awp авп", "spec_ddrun", true },

    // =========================================================================
    // 09: SKINS (Tab 8) — subTabIdx: -1=keep, 0=Rifles, 1=Pistols, 2=Knives
    // =========================================================================
    { 8, 0, "skins_cat", "Каталог скинов — Винтовки (AK-47, M4A1, AWP, FAMAS, Scout, M3)", "Skin Catalog — Rifles",
      "Каталог скинов", "Skin Catalog", "Винтовки", "Rifles",
      "скины каталог винтовки ак47 м4а1 авп фамас скаут азимов дракон лор printstream reaver gaia rgx deathwish cs2 cs 2 cs 1.6 cs1.6 rifles skins", "", false },
    { 8, 1, "skins_cat", "Каталог скинов — Пистолеты (Deagle, USP, Glock-18)", "Skin Catalog — Pistols",
      "Каталог скинов", "Skin Catalog", "Пистолеты", "Pistols",
      "скины пистолеты дигл юсп глок deagle usp glock fade blaze printstream deathwish cs2 cs 2 cs 1.6 cs1.6 pistols skins", "", false },
    { 8, 2, "skins_cat", "Каталог скинов — Ножи (Karambit, Butterfly, M9, Katana)", "Skin Catalog — Knives",
      "Каталог скинов", "Skin Catalog", "Ножи", "Knives",
      "скины ножи нож керамбит бабочка катана штык м9 stiletto skeleton flip bayonet nomad xenohunter deathwish cs2 cs 2 cs 1.6 cs1.6 knives", "", false },
    { 8, -1, "skins_cat", "Авто-смена скинов при смене оружия", "Rotate Skin on Weapon Switch",
      "Каталог скинов", "Skin Catalog", "", "",
      "авто смена ротация скинов при смене оружия рандом по кругу swap switch rotate skins", "", false },
    { 8, -1, "skins_cat", "Авто-смена скинов после килла", "Rotate Skin After Kill",
      "Каталог скинов", "Skin Catalog", "", "",
      "ротация смена скинов после убийства килла любой килл тем же оружием kill rotate skins", "", false },
    { 8, -1, "skins_vp", "3D осмотр оружия и клавиша lookat", "3D Weapon Viewport & Inspect Key",
      "3D осмотр оружия", "3D Weapon Viewport", "", "",
      "3d осмотр оружия вьюпорт крутить вертеть зум клавиша lookat inspect", "", false },

    // =========================================================================
    // 10: SETTINGS (Tab 9) — subtabs: 0=Hotkeys, 1=Config, 2=VAC Shield, 3=Network, 4=System
    // =========================================================================
    { 9, 0, "settings_hotkeys", "Клавиша открытия Master Menu", "Master Menu Toggle Key",
      "Горячие клавиши", "Hotkey Bindings", "Клавиши", "Hotkeys",
      "клавиша бинд кнопка открыть меню хоткей hotkey menu key", "", false },
    { 9, 0, "settings_hotkeys", "Клавиша быстрого переключения X-Ray (ESP)", "Quick X-Ray (ESP) Toggle Key",
      "Горячие клавиши", "Hotkey Bindings", "Клавиши", "Hotkeys",
      "клавиша бинд вх иксрей xray esp key", "spec_xray_key", false },
    { 9, 0, "settings_hotkeys", "Клавиша камеры 3-го лица и смены плеча", "Third-Person & Shoulder Swap Keys",
      "Горячие клавиши", "Hotkey Bindings", "Клавиши", "Hotkeys",
      "клавиша бинд третьего лица смена плеча tp swap key", "spec_tp_key", false },
    { 9, 0, "settings_hotkeys", "Клавиша осмотра оружия (lookat)", "Weapon Inspect Key (lookat)",
      "Горячие клавиши", "Hotkey Bindings", "Клавиши", "Hotkeys",
      "клавиша бинд осмотра оружия lookat inspect key", "", false },
    { 9, 1, "settings_config", "Сохранить / перезагрузить / сбросить конфиг", "Save / Reload / Reset Config",
      "Конфигурация", "Configuration", "Конфиг", "Config",
      "конфиг настройки сохранить загрузить сбросить по умолчанию master_menu ini save reload reset", "", false },
    { 9, 2, "settings_vac", "Защита VAC Shield (блокировка VAC-серверов)", "VAC Protection Shield (Master Switch)",
      "Щит от VAC", "VAC Shield", "Защита VAC", "VAC Shield",
      "вак vac защита щит блокировка серверов звуковое предупреждение автоотключение emergency", "mm_block_vac", true },
    { 9, 2, "settings_vac_scan", "Ручная проверка сервера (A2S_INFO сканер)", "Manual Server Check (A2S_INFO)",
      "Сканер сервера", "Server Scanner", "Защита VAC", "VAC Shield",
      "проверить сервер ip порт сканер a2s vac check", "", false },
    { 9, 3, "settings_net_live", "Пресет для высокого пинга (100–220 мс) и статус сети", "High-Ping Preset (100–220 ms) & Status",
      "Состояние сети", "Connection Status", "Сеть", "Network",
      "пинг лаги потери пакетов loss сеть интернет пресет high ping network rate", "", false },
    { 9, 3, "settings_net_tuning", "Предсказание авто-bhop (без приклеивания)", "Client Auto-Bhop Prediction",
      "Отзывчивость", "Responsiveness", "Сеть", "Network",
      "предсказание бхоп bhop приклеивание полу ping prediction", "mm_bhop_predict", true },
    { 9, 3, "settings_net_tuning", "Мгновенное визуальное переключение оружия", "Instant Optimistic Weapon Switch",
      "Отзывчивость", "Responsiveness", "Сеть", "Network",
      "мгновенное быстрое переключение оружия weapon switch optimistic", "mm_opt_weapon_switch", true },
    { 9, 3, "settings_net_tuning", "Низкая задержка кадра (gl_lowlatency)", "Low-Latency Frame Pacing (gl_lowlatency)",
      "Отзывчивость", "Responsiveness", "Сеть", "Network",
      "низкая задержка инпут лаг low latency gl_lowlatency", "gl_lowlatency", true },
    { 9, 3, "settings_net_tuning", "Интерполяция моделей (ex_interp)", "Model Interpolation (ex_interp)",
      "Отзывчивость", "Responsiveness", "Сеть", "Network",
      "интерполяция интерп задержка моделей сглаживание откатов ex_interp cl_smoothtime", "ex_interp", false },
    { 9, 3, "settings_net_tuning", "Трафик (rate), cl_cmdbackup и лимит FPS (fps_max)", "Bandwidth (rate), cmdbackup & fps_max",
      "Отзывчивость", "Responsiveness", "Сеть", "Network",
      "трафик рейт rate повтор команд cmdbackup лимит фпс fps max fps_max", "fps_max", false },
    { 9, 4, "settings_system", "Системная диагностика (разрешение, DPI, FPS, модули)", "System Diagnostics (Res, DPI, FPS)",
      "Системная диагностика", "System Diagnostics", "Система", "System",
      "система диагностика разрешение dpi масштаб версия imgui плагины модули fps system", "", false },
    { 9, 4, "settings_system", "Тема оформления (Светлая / Тёмная) — в шапке меню", "UI Theme (Light / Dark) — Topbar",
      "Системная диагностика", "System Diagnostics", "Система", "System",
      "тема темная тёмная светлая dark light оформление", "", false },
    { 9, 4, "settings_system", "Язык интерфейса (RU / EN) — в шапке меню", "UI Language (RU / EN) — Topbar",
      "Системная диагностика", "System Diagnostics", "Система", "System",
      "язык русский английский ru en language", "", false },
    { 9, 5, "settings_audio", "Громкость игры (volume) и Mute", "Game Volume (volume) & Mute",
      "Звук игры", "Game Audio", "Звук", "Audio",
      "громкость звук аудио тише громче мут выключить звук volume audio sound mute", "volume", false },
    { 9, 5, "settings_headshot", "Эффект хэдшота CS2 (звуки Valorant / динь, искры, кровь)", "CS2 Headshot Impact (Valorant / Dink Sounds, Sparks, Blood)",
      "Эффект хэдшота CS2", "CS2 Headshot Impact", "Звук", "Audio",
      "хэдшот хедшот голова cs2 кс2 динь dink valorant валорант колокольчик kill_doof wav искры кровь декаль headshot sound sparks blood", "wm_hs_enable", true },
    { 9, 6, "settings_demos_rec", "Автозапись демок, старт/стоп и горячие клавиши (метка, управление, скрытие UI)", "Auto-Record Demos, Start/Stop & Hotkeys (Bookmark, Controls, Hide UI)",
      "Запись и статус", "Recording & Status", "Демки", "Demos",
      "демки демо запись автозапись record stop demo матч pov повтор метка закладка bookmark курсор управление скрыть интерфейс ctrl hide", "mm_demo_autorecord", true },
    { 9, 6, "settings_demos_storage", "Папка сохранения демок, выбор через Проводник и свободное место", "Demo Storage Folder, Explorer Picker & Disk Space",
      "Хранилище и автоочистка", "Storage & Auto-Cleanup", "Демки", "Demos",
      "папка путь проводник explorer открыть место диск гб мб хранилище demo folder dir", "mm_demo_dir", false },
    { 9, 6, "settings_demos_storage", "Автоудаление старых демок (дни хранения и лимит ГБ)", "Auto-Delete Old Demos (Retention Days & Size Cap)",
      "Хранилище и автоочистка", "Storage & Auto-Cleanup", "Демки", "Demos",
      "автоудаление очистка срок хранение дней лимит гб обрывки retention cleanup delete", "mm_demo_retention_days", false },
    { 9, 6, "settings_demos_playback", "Снимок визуальных настроек (.mmmeta), возврат на сервер и плеер playdemo/viewdemo", "Visual Snapshot (.mmmeta), Return to Server & playdemo/viewdemo Player",
      "Снимок настроек и просмотр", "Snapshot & Playback", "Демки", "Demos",
      "снимок настройки просмотр плеер playdemo viewdemo перемотка таймлайн скорость пауза вернуться сервер snapshot return", "mm_demo_restore_snapshot", true },
    { 9, 6, "settings_demos_list", "Библиотека записей (поиск, избранное, запуск, удаление)", "Recordings Library (Search, Favorites, Play, Delete)",
      "Библиотека записей", "Recordings Library", "Демки", "Demos",
      "библиотека список демки избранное переименовать удалить смотреть play demo library", "", false }
};

static const int s_CatalogCount = (int)(sizeof(s_Catalog) / sizeof(s_Catalog[0]));

// -----------------------------------------------------------------------------
// UTF-8 <-> UTF-32 & Text Normalization
// -----------------------------------------------------------------------------
static uint32_t NextUtf8Codepoint(const char*& s)
{
    unsigned char c0 = (unsigned char)*s++;
    if (c0 < 0x80)
        return c0;
    if ((c0 & 0xE0) == 0xC0 && (*s & 0xC0) == 0x80)
    {
        unsigned char c1 = (unsigned char)*s++;
        return ((uint32_t)(c0 & 0x1F) << 6) | (uint32_t)(c1 & 0x3F);
    }
    if ((c0 & 0xF0) == 0xE0 && (s[0] & 0xC0) == 0x80 && (s[1] & 0xC0) == 0x80)
    {
        unsigned char c1 = (unsigned char)*s++;
        unsigned char c2 = (unsigned char)*s++;
        return ((uint32_t)(c0 & 0x0F) << 12) | ((uint32_t)(c1 & 0x3F) << 6) | (uint32_t)(c2 & 0x3F);
    }
    if ((c0 & 0xF8) == 0xF0 && (s[0] & 0xC0) == 0x80 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80)
    {
        unsigned char c1 = (unsigned char)*s++;
        unsigned char c2 = (unsigned char)*s++;
        unsigned char c3 = (unsigned char)*s++;
        return ((uint32_t)(c0 & 0x07) << 18) | ((uint32_t)(c1 & 0x3F) << 12) |
               ((uint32_t)(c2 & 0x3F) << 6) | (uint32_t)(c3 & 0x3F);
    }
    return '?';
}

static uint32_t FoldLower(uint32_t cp)
{
    if (cp >= 'A' && cp <= 'Z')
        return cp + 32;
    if (cp >= 0x0410 && cp <= 0x042F) // А..Я -> а..я
        return cp + 32;
    if (cp == 0x0401 || cp == 0x0451) // Ё / ё -> е
        return 0x0435;
    return cp;
}

static bool IsWordChar(uint32_t cp)
{
    if ((cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9'))
        return true;
    if (cp >= 0x0430 && cp <= 0x044F) // а..я
        return true;
    return false;
}

static void NormalizeToTokens(const char* utf8, std::vector<std::vector<uint32_t>>& outTokens, std::vector<uint32_t>& outJoined)
{
    outTokens.clear();
    outJoined.clear();
    if (!utf8 || !utf8[0])
        return;

    std::vector<uint32_t> cur;
    const char* s = utf8;
    while (*s)
    {
        uint32_t cp = FoldLower(NextUtf8Codepoint(s));
        if (IsWordChar(cp))
        {
            cur.push_back(cp);
        }
        else if (!cur.empty())
        {
            if (!outJoined.empty())
                outJoined.push_back(' ');
            outJoined.insert(outJoined.end(), cur.begin(), cur.end());
            outTokens.push_back(cur);
            cur.clear();
        }
    }
    if (!cur.empty())
    {
        if (!outJoined.empty())
            outJoined.push_back(' ');
        outJoined.insert(outJoined.end(), cur.begin(), cur.end());
        outTokens.push_back(cur);
    }
}

static bool HasCyrillic(const std::vector<uint32_t>& v)
{
    for (uint32_t cp : v)
    {
        if (cp >= 0x0430 && cp <= 0x044F)
            return true;
    }
    return false;
}

// Convert US QWERTY <-> Russian ЙЦУКЕН codepoints so forgotten layout still finds settings
static uint32_t MapEnToRu(uint32_t cp)
{
    switch (cp)
    {
    case 'q': return 0x0439; // й
    case 'w': return 0x0446; // ц
    case 'e': return 0x0443; // у
    case 'r': return 0x043A; // к
    case 't': return 0x0435; // е
    case 'y': return 0x043D; // н
    case 'u': return 0x0433; // г
    case 'i': return 0x0448; // ш
    case 'o': return 0x0449; // щ
    case 'p': return 0x0437; // з
    case '[': return 0x0445; // х
    case ']': return 0x044A; // ъ
    case 'a': return 0x0444; // ф
    case 's': return 0x044B; // ы
    case 'd': return 0x0432; // в
    case 'f': return 0x0430; // а
    case 'g': return 0x043F; // п
    case 'h': return 0x0440; // р
    case 'j': return 0x043E; // о
    case 'k': return 0x043B; // л
    case 'l': return 0x0434; // д
    case ';': return 0x0436; // ж
    case '\'': return 0x044D; // э
    case 'z': return 0x044F; // я
    case 'x': return 0x0447; // ч
    case 'c': return 0x0441; // с
    case 'v': return 0x043C; // м
    case 'b': return 0x0438; // и
    case 'n': return 0x0442; // т
    case 'm': return 0x044C; // ь
    case ',': return 0x0431; // б
    case '.': return 0x044E; // ю
    case '`': return 0x0435; // ё -> е
    default:  return cp;
    }
}

static uint32_t MapRuToEn(uint32_t cp)
{
    switch (cp)
    {
    case 0x0439: return 'q'; // й
    case 0x0446: return 'w'; // ц
    case 0x0443: return 'e'; // у
    case 0x043A: return 'r'; // к
    case 0x0435: return 't'; // е
    case 0x043D: return 'y'; // н
    case 0x0433: return 'u'; // г
    case 0x0448: return 'i'; // ш
    case 0x0449: return 'o'; // щ
    case 0x0437: return 'p'; // з
    case 0x0445: return '['; // х
    case 0x044A: return ']'; // ъ
    case 0x0444: return 'a'; // ф
    case 0x044B: return 's'; // ы
    case 0x0432: return 'd'; // в
    case 0x0430: return 'f'; // а
    case 0x043F: return 'g'; // п
    case 0x0440: return 'h'; // р
    case 0x043E: return 'j'; // о
    case 0x043B: return 'k'; // л
    case 0x0434: return 'l'; // д
    case 0x0436: return ';'; // ж
    case 0x044D: return '\''; // э
    case 0x044F: return 'z'; // я
    case 0x0447: return 'x'; // ч
    case 0x0441: return 'c'; // с
    case 0x043C: return 'v'; // м
    case 0x0438: return 'b'; // и
    case 0x0442: return 'n'; // т
    case 0x044C: return 'm'; // ь
    case 0x0431: return ','; // б
    case 0x044E: return '.'; // ю
    default:     return cp;
    }
}

static void SwapLayoutRaw(const char* utf8, bool toRu, std::vector<std::vector<uint32_t>>& outTokens, std::vector<uint32_t>& outJoined)
{
    outTokens.clear();
    outJoined.clear();
    if (!utf8 || !utf8[0])
        return;

    std::vector<uint32_t> cur;
    const char* s = utf8;
    while (*s)
    {
        uint32_t cp = FoldLower(NextUtf8Codepoint(s));
        uint32_t mapped = toRu ? MapEnToRu(cp) : MapRuToEn(cp);
        if (IsWordChar(mapped))
        {
            cur.push_back(mapped);
        }
        else if (!cur.empty())
        {
            if (!outJoined.empty())
                outJoined.push_back(' ');
            outJoined.insert(outJoined.end(), cur.begin(), cur.end());
            outTokens.push_back(cur);
            cur.clear();
        }
    }
    if (!cur.empty())
    {
        if (!outJoined.empty())
            outJoined.push_back(' ');
        outJoined.insert(outJoined.end(), cur.begin(), cur.end());
        outTokens.push_back(cur);
    }
}

// Phonetic folding for forgiving Russian & English typo tolerance (secondary channel)
static std::vector<uint32_t> FoldPhonetic(const std::vector<uint32_t>& tok)
{
    std::vector<uint32_t> out;
    out.reserve(tok.size());
    bool foldVoicing = (tok.size() >= 5);

    for (uint32_t cp : tok)
    {
        // Drop silent Russian signs
        if (cp == 0x044A || cp == 0x044C) // ъ, ь
            continue;

        // Normalize common Cyrillic vowel/consonant confusions
        switch (cp)
        {
        case 0x044E: cp = 0x0443; break; // ю -> у
        case 0x044F: cp = 0x0430; break; // я -> а
        case 0x044D: cp = 0x0435; break; // э -> е
        case 0x044B: cp = 0x0438; break; // ы -> и
        case 0x0439: cp = 0x0438; break; // й -> и
        case 0x043E: cp = foldVoicing ? 0x0430 : cp; break; // о -> а (only longer words)
        default: break;
        }
        if (foldVoicing)
        {
            switch (cp)
            {
            case 0x0431: cp = 0x043F; break; // б -> п
            case 0x0433: cp = 0x043A; break; // г -> к
            case 0x0434: cp = 0x0442; break; // д -> т
            case 0x0436: cp = 0x0448; break; // ж -> ш
            case 0x0437: cp = 0x0441; break; // з -> с
            case 0x0432: cp = 0x0444; break; // в -> ф
            default: break;
            }
        }

        // Collapse consecutive duplicates (e.g. "сс" -> "с", "ll" -> "l")
        if (out.empty() || out.back() != cp)
            out.push_back(cp);
    }
    return out;
}

static std::vector<uint32_t> TranslitRuToLat(const std::vector<uint32_t>& tok)
{
    std::vector<uint32_t> out;
    out.reserve(tok.size() + 4);
    for (uint32_t cp : tok)
    {
        switch (cp)
        {
        case 0x0430: out.push_back('a'); break; // а
        case 0x0431: out.push_back('b'); break; // б
        case 0x0432: out.push_back('v'); break; // в
        case 0x0433: out.push_back('g'); break; // г
        case 0x0434: out.push_back('d'); break; // д
        case 0x0435: out.push_back('e'); break; // е
        case 0x0436: out.push_back('z'); out.push_back('h'); break; // ж
        case 0x0437: out.push_back('z'); break; // з
        case 0x0438: out.push_back('i'); break; // и
        case 0x0439: out.push_back('y'); break; // й
        case 0x043A: out.push_back('k'); break; // к
        case 0x043B: out.push_back('l'); break; // л
        case 0x043C: out.push_back('m'); break; // м
        case 0x043D: out.push_back('n'); break; // н
        case 0x043E: out.push_back('o'); break; // о
        case 0x043F: out.push_back('p'); break; // п
        case 0x0440: out.push_back('r'); break; // р
        case 0x0441: out.push_back('s'); break; // с
        case 0x0442: out.push_back('t'); break; // т
        case 0x0443: out.push_back('u'); break; // у
        case 0x0444: out.push_back('f'); break; // ф
        case 0x0445: out.push_back('h'); break; // х
        case 0x0446: out.push_back('t'); out.push_back('s'); break; // ц
        case 0x0447: out.push_back('c'); out.push_back('h'); break; // ч
        case 0x0448: out.push_back('s'); out.push_back('h'); break; // ш
        case 0x0449: out.push_back('s'); out.push_back('h'); break; // щ
        case 0x044A: break; // ъ
        case 0x044B: out.push_back('i'); break; // ы
        case 0x044C: break; // ь
        case 0x044D: out.push_back('e'); break; // э
        case 0x044E: out.push_back('u'); break; // ю
        case 0x044F: out.push_back('a'); break; // я
        default:     out.push_back(cp); break;
        }
    }
    return out;
}

static bool ContainsSubvec(const std::vector<uint32_t>& hay, const std::vector<uint32_t>& needle)
{
    if (needle.empty() || needle.size() > hay.size())
        return false;
    size_t limit = hay.size() - needle.size();
    for (size_t i = 0; i <= limit; ++i)
    {
        bool ok = true;
        for (size_t j = 0; j < needle.size(); ++j)
        {
            if (hay[i + j] != needle[j])
            {
                ok = false;
                break;
            }
        }
        if (ok)
            return true;
    }
    return false;
}

static bool StartsWithSubvec(const std::vector<uint32_t>& full, const std::vector<uint32_t>& prefix)
{
    if (prefix.empty() || prefix.size() > full.size())
        return false;
    for (size_t i = 0; i < prefix.size(); ++i)
    {
        if (full[i] != prefix[i])
            return false;
    }
    return true;
}

// Optimal String Alignment (Damerau-Levenshtein with adjacent swaps)
static int DamerauDistance(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b)
{
    int m = (int)a.size();
    int n = (int)b.size();
    if (m == 0) return n;
    if (n == 0) return m;
    if (m > 32) m = 32;
    if (n > 32) n = 32;

    int prev2[33];
    int prev1[33];
    int curr[33];

    for (int j = 0; j <= n; ++j)
    {
        prev2[j] = j;
        prev1[j] = j;
    }

    for (int i = 1; i <= m; ++i)
    {
        curr[0] = i;
        for (int j = 1; j <= n; ++j)
        {
            int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            int del = prev1[j] + 1;
            int ins = curr[j - 1] + 1;
            int sub = prev1[j - 1] + cost;
            int best = (del < ins) ? del : ins;
            if (sub < best) best = sub;

            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1])
            {
                int trans = prev2[j - 2] + 1;
                if (trans < best) best = trans;
            }
            curr[j] = best;
        }
        for (int j = 0; j <= n; ++j)
        {
            prev2[j] = prev1[j];
            prev1[j] = curr[j];
        }
    }
    return prev1[n];
}

static float BigramDice(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b)
{
    if (a.size() < 4 || b.size() < 4)
        return 0.0f;
    size_t na = a.size() - 1;
    size_t nb = b.size() - 1;
    size_t matches = 0;
    bool usedB[64] = { false };
    if (nb > 64) nb = 64;

    for (size_t i = 0; i < na; ++i)
    {
        for (size_t j = 0; j < nb; ++j)
        {
            if (!usedB[j] && a[i] == b[j] && a[i + 1] == b[j + 1])
            {
                usedB[j] = true;
                matches++;
                break;
            }
        }
    }
    return (2.0f * (float)matches) / (float)(na + nb);
}

static bool IsRussianStopword(const std::vector<uint32_t>& tok)
{
    if (tok.size() != 3)
        return false;
    // при, для, без, или, как, под, над, про
    const uint32_t w0 = tok[0], w1 = tok[1], w2 = tok[2];
    if (w0 == 0x043F && w1 == 0x0440 && w2 == 0x0438) return true; // при
    if (w0 == 0x0434 && w1 == 0x043B && w2 == 0x044F) return true; // для
    if (w0 == 0x0431 && w1 == 0x0435 && w2 == 0x0437) return true; // без
    if (w0 == 0x0438 && w1 == 0x043B && w2 == 0x0438) return true; // или
    if (w0 == 0x043A && w1 == 0x0430 && w2 == 0x043A) return true; // как
    if (w0 == 0x043F && w1 == 0x043E && w2 == 0x0434) return true; // под
    if (w0 == 0x043D && w1 == 0x0430 && w2 == 0x0434) return true; // над
    if (w0 == 0x043F && w1 == 0x0440 && w2 == 0x043E) return true; // про
    return false;
}

static float CoreTokenSim(const std::vector<uint32_t>& q, const std::vector<uint32_t>& t, bool isPhonetic = false)
{
    if (q.empty() || t.empty())
        return 0.0f;

    if (q == t)
        return 1.0f;

    size_t ql = q.size();
    size_t tl = t.size();
    size_t maxL = (ql > tl) ? ql : tl;

    float best = 0.0f;

    // Target starts with query (e.g. "приц" -> "прицел", "бл" -> "блюр")
    if (ql >= 2 && StartsWithSubvec(t, q))
    {
        float s = 0.86f + 0.12f * ((float)ql / (float)tl);
        if (s > best) best = s;
    }
    else if (ql == 1 && tl >= 1 && t[0] == q[0])
    {
        best = 0.62f;
    }

    // Query starts with target (handles Russian inflections: "блюра" -> "блюр", "прицела" -> "прицел", "боты" -> "бот")
    // Guard against 3-letter prepositions/short words hijacking longer misspelled queries ("при" vs "прицл", "пул" vs "булр").
    bool canPrefixInflect = !IsRussianStopword(t) && (tl >= 4 || (!isPhonetic && tl == 3 && ql == 4));
    if (canPrefixInflect && StartsWithSubvec(q, t))
    {
        float s = 0.80f + 0.16f * ((float)tl / (float)ql);
        if (s > best) best = s;
    }

    // Substring match (e.g. "рей" -> "иксрей", "blur" -> "motionblur")
    if (ql >= 3 && ContainsSubvec(t, q))
    {
        float s = 0.76f + 0.12f * ((float)ql / (float)tl);
        if (s > best) best = s;
    }

    // Damerau-Levenshtein (handles typos, missing/extra letters, adjacent swaps like "блрю" <-> "блюр")
    if (ql >= 3 && tl >= 3)
    {
        int diff = (ql > tl) ? (int)(ql - tl) : (int)(tl - ql);
        int maxAllowed = (maxL <= 3) ? 1 : ((maxL <= 5) ? 2 : (int)(maxL / 3));
        if (maxAllowed < 2 && maxL >= 4) maxAllowed = 2;
        if (diff <= maxAllowed)
        {
            int d = DamerauDistance(q, t);
            if (d <= maxAllowed)
            {
                float sim = 1.0f - ((float)d / (float)maxL);
                float score = 0.90f * sim;
                if (q[0] == t[0]) score += 0.04f;
                if (score >= 0.48f && score > best)
                    best = score;
            }
        }
    }

    // Bigram Dice safety net for heavily scrambled longer words
    if (ql >= 4 && tl >= 4 && best < 0.72f)
    {
        float dice = BigramDice(q, t);
        if (dice >= 0.45f)
        {
            float score = 0.74f * dice;
            if (score > best) best = score;
        }
    }

    return best;
}

static float TokenSimilarity(const std::vector<uint32_t>& q,
                             const std::vector<uint32_t>& qPhon,
                             const std::vector<uint32_t>& qLat,
                             const std::vector<uint32_t>& t,
                             const std::vector<uint32_t>& tPhon,
                             const std::vector<uint32_t>& tLat)
{
    float best = CoreTokenSim(q, t);
    if (best >= 0.96f)
        return best;

    // Phonetic / collapsed-doubles similarity (catches "блура"->"блюр", "фоф"->"фов", "четк"->"чётк")
    if (qPhon.size() >= 3 && tPhon.size() >= 3)
    {
        float ps = CoreTokenSim(qPhon, tPhon, true) * 0.87f;
        if (ps > best) best = ps;
    }

    // Cross-script transliteration (catches "блур"->"blur", "бхоп"->"bhop", "блюр"->"blur")
    if (qLat.size() >= 3 && tLat.size() >= 3 && (HasCyrillic(q) != HasCyrillic(t)))
    {
        float ls = CoreTokenSim(qLat, tLat, true) * 0.88f;
        if (ls > best) best = ls;
    }

    return best;
}

// -----------------------------------------------------------------------------
// Pre-tokenized Cache (built lazily once)
// -----------------------------------------------------------------------------
struct TokenBundle
{
    std::vector<uint32_t> raw;
    std::vector<uint32_t> phon;
    std::vector<uint32_t> lat;
};

struct FieldCache
{
    std::vector<uint32_t>    joined;
    std::vector<TokenBundle> tokens;
};

struct EntryCache
{
    FieldCache titleRu;
    FieldCache titleEn;
    FieldCache cardRu;
    FieldCache cardEn;
    FieldCache subTabRu;
    FieldCache subTabEn;
    FieldCache tabRu;
    FieldCache tabEn;
    FieldCache keywords;
    FieldCache cvar;
};

static std::vector<EntryCache> s_Cache;
static bool s_CacheReady = false;

static void BuildField(const char* text, FieldCache& out)
{
    std::vector<std::vector<uint32_t>> rawTokens;
    NormalizeToTokens(text, rawTokens, out.joined);
    out.tokens.resize(rawTokens.size());
    for (size_t i = 0; i < rawTokens.size(); ++i)
    {
        out.tokens[i].raw = std::move(rawTokens[i]);
        out.tokens[i].phon = FoldPhonetic(out.tokens[i].raw);
        out.tokens[i].lat = TranslitRuToLat(out.tokens[i].raw);
    }
}

static void EnsureCache(void)
{
    if (s_CacheReady)
        return;

    s_Cache.resize(s_CatalogCount);
    for (int i = 0; i < s_CatalogCount; ++i)
    {
        const MasterSearchEntry& e = s_Catalog[i];
        EntryCache& c = s_Cache[i];
        BuildField(e.titleRu, c.titleRu);
        BuildField(e.titleEn, c.titleEn);
        BuildField(e.cardRu, c.cardRu);
        BuildField(e.cardEn, c.cardEn);
        BuildField(e.subTabRu, c.subTabRu);
        BuildField(e.subTabEn, c.subTabEn);
        BuildField(s_TabMeta[e.tabIdx].ru, c.tabRu);
        BuildField(s_TabMeta[e.tabIdx].en, c.tabEn);
        BuildField(e.keywords, c.keywords);
        BuildField(e.cvar, c.cvar);
    }
    s_CacheReady = true;
}

static float BestTokenInField(const TokenBundle& q, const FieldCache& field, float weight)
{
    float best = 0.0f;
    for (const TokenBundle& t : field.tokens)
    {
        float s = TokenSimilarity(q.raw, q.phon, q.lat, t.raw, t.phon, t.lat) * weight;
        if (s > best)
        {
            best = s;
            if (best >= weight * 0.99f)
                break;
        }
    }
    return best;
}

static float ScoreQueryTokens(const std::vector<TokenBundle>& qTokens,
                              const std::vector<uint32_t>& qJoined,
                              const EntryCache& c,
                              int lang)
{
    if (qTokens.empty())
        return 0.0f;

    const FieldCache& primaryTitle   = (lang == 1) ? c.titleEn : c.titleRu;
    const FieldCache& secondaryTitle = (lang == 1) ? c.titleRu : c.titleEn;
    const FieldCache& primaryCard    = (lang == 1) ? c.cardEn : c.cardRu;
    const FieldCache& secondaryCard  = (lang == 1) ? c.cardRu : c.cardEn;
    const FieldCache& primarySub     = (lang == 1) ? c.subTabEn : c.subTabRu;
    const FieldCache& secondarySub   = (lang == 1) ? c.subTabRu : c.subTabEn;
    const FieldCache& primaryTab     = (lang == 1) ? c.tabEn : c.tabRu;
    const FieldCache& secondaryTab   = (lang == 1) ? c.tabRu : c.tabEn;

    float sum = 0.0f;
    float minTok = 1.0f;
    int strongHits = 0;

    for (const TokenBundle& qt : qTokens)
    {
        float best = 0.0f;
        float s;
        s = BestTokenInField(qt, primaryTitle,   1.00f); if (s > best) best = s;
        s = BestTokenInField(qt, secondaryTitle, 0.96f); if (s > best) best = s;
        s = BestTokenInField(qt, c.keywords,     0.94f); if (s > best) best = s;
        s = BestTokenInField(qt, c.cvar,         0.90f); if (s > best) best = s;
        s = BestTokenInField(qt, primaryCard,    0.78f); if (s > best) best = s;
        s = BestTokenInField(qt, secondaryCard,  0.75f); if (s > best) best = s;
        s = BestTokenInField(qt, primarySub,     0.72f); if (s > best) best = s;
        s = BestTokenInField(qt, secondarySub,   0.70f); if (s > best) best = s;
        s = BestTokenInField(qt, primaryTab,     0.66f); if (s > best) best = s;
        s = BestTokenInField(qt, secondaryTab,   0.64f); if (s > best) best = s;

        sum += best;
        if (best < minTok) minTok = best;
        if (best >= 0.48f) strongHits++;
    }

    // Require every token to have at least a weak match or reject noisy multi-word partial matches
    if (qTokens.size() == 1)
    {
        if (sum < 0.46f)
            return 0.0f;
    }
    else
    {
        if (strongHits == 0)
            return 0.0f;
        if (strongHits < (int)qTokens.size() && (sum / (float)qTokens.size()) < 0.52f)
            return 0.0f;
    }

    float avg = sum / (float)qTokens.size();
    float score = (qTokens.size() > 1) ? (avg * 0.78f + minTok * 0.22f) : avg;

    // Bonus for full contiguous phrase appearing in title/keywords
    if (qJoined.size() >= 3)
    {
        if (ContainsSubvec(primaryTitle.joined, qJoined))
            score += 0.14f;
        else if (ContainsSubvec(secondaryTitle.joined, qJoined))
            score += 0.11f;
        else if (ContainsSubvec(c.keywords.joined, qJoined))
            score += 0.09f;
    }

    return score;
}

static void BuildQueryBundles(const std::vector<std::vector<uint32_t>>& rawTokens, std::vector<TokenBundle>& out)
{
    out.resize(rawTokens.size());
    for (size_t i = 0; i < rawTokens.size(); ++i)
    {
        out[i].raw = rawTokens[i];
        out[i].phon = FoldPhonetic(out[i].raw);
        out[i].lat = TranslitRuToLat(out[i].raw);
    }
}

} // namespace

void MasterSearch_Query(const char* queryUtf8, int lang, std::vector<MasterSearchResult>& outResults, int maxResults)
{
    outResults.clear();
    if (!queryUtf8 || !queryUtf8[0])
        return;

    EnsureCache();

    std::vector<std::vector<uint32_t>> rawQ;
    std::vector<uint32_t> joinedQ;
    NormalizeToTokens(queryUtf8, rawQ, joinedQ);
    if (rawQ.empty())
        return;

    std::vector<TokenBundle> qTokens;
    BuildQueryBundles(rawQ, qTokens);

    // Also prepare layout-swapped query (e.g. ",k.h" -> "блюр", "ащм" -> "fov")
    bool hasCyr = HasCyrillic(joinedQ);
    std::vector<std::vector<uint32_t>> rawSwap;
    std::vector<uint32_t> joinedSwap;
    SwapLayoutRaw(queryUtf8, !hasCyr, rawSwap, joinedSwap);
    std::vector<TokenBundle> qSwapTokens;
    if (!rawSwap.empty() && joinedSwap != joinedQ)
        BuildQueryBundles(rawSwap, qSwapTokens);

    std::vector<MasterSearchResult> candidates;
    candidates.reserve(32);

    float bestScore = 0.0f;
    for (int i = 0; i < s_CatalogCount; ++i)
    {
        float s = ScoreQueryTokens(qTokens, joinedQ, s_Cache[i], lang);
        if (!qSwapTokens.empty())
        {
            float sAlt = ScoreQueryTokens(qSwapTokens, joinedSwap, s_Cache[i], lang) * 0.94f;
            if (sAlt > s) s = sAlt;
        }

        if (s >= 0.46f)
        {
            candidates.push_back({ &s_Catalog[i], s });
            if (s > bestScore) bestScore = s;
        }
    }

    if (candidates.empty())
        return;

    std::sort(candidates.begin(), candidates.end(), [](const MasterSearchResult& a, const MasterSearchResult& b) {
        if (a.score != b.score)
            return a.score > b.score;
        if (a.entry->tabIdx != b.entry->tabIdx)
            return a.entry->tabIdx < b.entry->tabIdx;
        return a.entry->subTabIdx < b.entry->subTabIdx;
    });

    // Dynamic relevance cutoff so strong exact matches stay crisp and uncluttered
    float cutoff = bestScore * 0.56f;
    if (cutoff < 0.46f) cutoff = 0.46f;

    int limit = (maxResults > 0) ? maxResults : 24;
    for (const MasterSearchResult& r : candidates)
    {
        if (r.score < cutoff)
            break;
        outResults.push_back(r);
        if ((int)outResults.size() >= limit)
            break;
    }
}

const char* MasterSearch_GetTabNum(int tabIdx)
{
    if (tabIdx < 0 || tabIdx >= 10)
        return "01";
    return s_TabMeta[tabIdx].num;
}

const char* MasterSearch_GetTabTitle(int tabIdx, int lang)
{
    if (tabIdx < 0 || tabIdx >= 10)
        return "";
    return (lang == 1) ? s_TabMeta[tabIdx].en : s_TabMeta[tabIdx].ru;
}

int MasterSearch_GetEntryCount(void)
{
    return s_CatalogCount;
}
