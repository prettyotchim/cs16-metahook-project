#include <metahook.h>
#include <event_api.h>
#include <pm_defs.h>
#include <pmtrace.h>
#include "plugins.h"
#include "gl_framework.h"
#include "world_mod.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

WorldModSettings g_Settings;

void WorldMod_InitDefaults(void)
{
    g_Settings.master_enable = true;

    // 1. Lighting & Ambience defaults
    g_Settings.night_enable = false;
    g_Settings.night_darkness = 0.65f;
    g_Settings.night_tint[0] = 0.22f;
    g_Settings.night_tint[1] = 0.32f;
    g_Settings.night_tint[2] = 0.58f;
    g_Settings.night_glow_boost = 1.40f;

    g_Settings.sunset_enable = false;
    g_Settings.sunset_warmth = 0.75f;
    g_Settings.sunset_golden[0] = 1.15f;
    g_Settings.sunset_golden[1] = 0.75f;
    g_Settings.sunset_golden[2] = 0.35f;
    g_Settings.sunset_dusk[0] = 0.38f;
    g_Settings.sunset_dusk[1] = 0.20f;
    g_Settings.sunset_dusk[2] = 0.45f;

    g_Settings.asphalt_enable = false;
    g_Settings.asphalt_darkness = 0.50f;
    g_Settings.asphalt_desat = 0.85f;

    // 2. World Materials defaults
    g_Settings.neon_grid_enable = false;
    g_Settings.neon_grid_color[0] = 0.0f;  // Cyan neon
    g_Settings.neon_grid_color[1] = 0.95f;
    g_Settings.neon_grid_color[2] = 1.0f;
    g_Settings.neon_grid_color[3] = 1.0f;
    g_Settings.neon_grid_spacing = 64.0f;
    g_Settings.neon_grid_width = 1.20f;
    g_Settings.neon_intensity = 1.20f;
    g_Settings.neon_exclude_sky = true;

    g_Settings.props_chrome_enable = false;
    g_Settings.chrome_apply_props = true;
    g_Settings.chrome_apply_viewmodel = false;
    g_Settings.chrome_apply_weapons = true;
    g_Settings.chrome_apply_players = false;
    g_Settings.chrome_apply_brushes = true;
    g_Settings.chrome_apply_world = true;
    g_Settings.chrome_style = CHROME_POLISHED_SILVER;
    g_Settings.chrome_reflectivity = 0.75f;
    g_Settings.chrome_fresnel = 2.5f;
    g_Settings.chrome_tint[0] = 0.85f;
    g_Settings.chrome_tint[1] = 0.92f;
    g_Settings.chrome_tint[2] = 1.00f;

    // 3. Screen Color Grading defaults
    g_Settings.grading_enable = true;
    g_Settings.grading_preset = PRESET_CUSTOM;
    g_Settings.saturation = 1.25f;
    g_Settings.contrast = 1.15f;
    g_Settings.brightness = 1.05f;
    g_Settings.temperature = 0.0f;
    g_Settings.tint = 0.0f;
    g_Settings.sharpen = 0.2f;

    // 4. Performance & Backend defaults (3K/4K Resolution Optimized)
    g_Settings.backend_mode = BACKEND_GPU_SHADER;
    g_Settings.render_scale = SCALE_NATIVE;
    g_Settings.auto_3k_scale = 2;
    g_Settings.fast_sharpen = true;

    // 5. Camera Motion Blur defaults (Synced from ch_mb_enable; never force ON when CVar is 0)
    g_Settings.motion_blur_enable = false;
    g_Settings.motion_blur_strength = 100.0f;
    g_Settings.motion_blur_center_focus = 30.0f;
    g_Settings.motion_blur_deadzone = 6.0f;
    g_Settings.motion_blur_samples = 8;
    g_Settings.motion_blur_half_res = true;
    g_Settings.motion_blur_keep_weapon = true;
    g_Settings.motion_blur_movement = false;

    // 6. Custom Skybox & Sky Grading Exclusion defaults
    g_Settings.sky_exclude_grading = true;
    g_Settings.custom_sky_enable = false;
    memset(g_Settings.custom_sky_path, 0, sizeof(g_Settings.custom_sky_path));
    g_Settings.custom_sky_mode = SKY_PROJ_PANORAMIC_360;
    g_Settings.custom_sky_brightness = 1.0f;
    g_Settings.custom_sky_rotation_speed = 0.0f;
    g_Settings.custom_sky_horizon = 0.0f;
    g_Settings.custom_sky_anim_speed = 1.0f;

    // 7. Atmospheric World Fog defaults
    g_Settings.fog_enable = false;
    g_Settings.fog_preset = FOG_PRESET_CUSTOM;
    g_Settings.fog_density = 0.60f;
    g_Settings.fog_start = 256.0f;
    g_Settings.fog_end = 2500.0f;
    g_Settings.fog_color[0] = 0.65f;
    g_Settings.fog_color[1] = 0.72f;
    g_Settings.fog_color[2] = 0.82f;
    g_Settings.fog_curve = FOG_CURVE_SMOOTH_EXP2;
    g_Settings.fog_exclude_world = true;
    g_Settings.fog_exclude_sky = false;
    g_Settings.fog_height_enable = false;
    g_Settings.fog_height_start = -200.0f;
    g_Settings.fog_height_end = 400.0f;

    // 8. Atmospheric Particles defaults
    g_Settings.particle_enable = false;
    g_Settings.particle_preset = PARTICLE_PRESET_SUN_DUST;
    g_Settings.particle_shape = PARTICLE_SHAPE_AUTO;
    g_Settings.particle_count = 1200;
    g_Settings.particle_size = 14.0f;
    g_Settings.particle_speed = 1.0f;
    g_Settings.particle_wind[0] = 15.0f;
    g_Settings.particle_wind[1] = 8.0f;
    g_Settings.particle_wind[2] = -5.0f;
    g_Settings.particle_turbulence = 0.8f;
    g_Settings.particle_color[0] = 1.0f;
    g_Settings.particle_color[1] = 0.85f;
    g_Settings.particle_color[2] = 0.45f;
    g_Settings.particle_color[3] = 0.80f;
    g_Settings.particle_glow = 1.30f;
    memset(g_Settings.particle_custom_path, 0, sizeof(g_Settings.particle_custom_path));

    // 9. Viewmodel Exclusion defaults
    g_Settings.viewmodel_exclude = true;

    // 10. Realistic Water defaults
    g_Settings.water = true;
    g_Settings.water_wave_scale = 1.0f;
    g_Settings.water_clarity = 1.0f;
    g_Settings.water_refract = 1.0f;
    g_Settings.water_foam = 1.0f;

    // 11. GTAO Contact Shadows defaults
    g_Settings.gtao = true;
    g_Settings.gtao_intensity = 0.75f;
    g_Settings.gtao_radius = 28.0f;

    // 12. Dual Kawase HDR Bloom defaults
    g_Settings.bloom = true;
    g_Settings.bloom_intensity = 0.55f;
    g_Settings.bloom_threshold = 0.78f;
    g_Settings.bloom_spread = 1.0f;

    // 13. Volumetric God Rays defaults
    g_Settings.godrays = true;
    g_Settings.godrays_intensity = 0.45f;
    g_Settings.godrays_decay = 0.95f;

    // 14. Wet Floor & Puddles defaults
    g_Settings.puddles = false;
    g_Settings.puddle_coverage = 0.45f;
    g_Settings.puddle_reflect = 0.75f;
    g_Settings.puddle_rain = 0.60f;

    // 15. Procedural Live Sky defaults
    g_Settings.proc_sky = true;
    g_Settings.sky_cloud_cov = 0.48f;
    g_Settings.sky_cloud_speed = 1.0f;
    g_Settings.sky_sun_elev = 32.0f;
    g_Settings.sky_sun_azim = 42.0f;

    // 16. Skin Rim-Light + Specular defaults
    g_Settings.skin_light = true;
    g_Settings.skin_light_players = false;
    g_Settings.skin_rim_intensity = 0.65f;
    g_Settings.skin_spec_intensity = 0.70f;

    // 17. GPU Atmospheric Weather defaults
    g_Settings.weather_mode = WEATHER_OFF;
    g_Settings.weather_intensity = 1.0f;
    g_Settings.weather_wind = 0.65f;
    g_Settings.weather_wind_dir = 35.0f;
    g_Settings.weather_size = 1.0f;
    g_Settings.weather_roof_clip = true;
    g_Settings.weather_lens_drops = true;
    g_Settings.weather_lens_strength = 0.75f;
    g_Settings.weather_lightning = true;
    g_Settings.weather_lightning_freq = 1.0f;
    g_Settings.weather_snow_cover = true;
    g_Settings.weather_snow_amount = 0.75f;
    g_Settings.weather_atmosphere = 1.0f;
    g_Settings.weather_sound = true;
    g_Settings.weather_sound_vol = 0.35f;
    g_Settings.weather_sound_muffle = true;
    g_Settings.weather_dynamic = false;
    g_Settings.weather_dyn_speed = 1.0f;
    g_Settings.weather_dyn_b[0] = 0.28f;
    g_Settings.weather_dyn_b[1] = 0.41f;
    g_Settings.weather_dyn_b[2] = 0.51f;
    g_Settings.weather_dyn_b[3] = 0.63f;
    g_Settings.weather_dyn_b[4] = 0.85f;

    // Hotkey default: English 'l' (108 in GoldSrc, 0x4C in Win32)
    g_Settings.menu_key = 'l';
}

const char* WorldMod_GetFogCurveName(int curveIndex)
{
    switch (curveIndex)
    {
    case FOG_CURVE_SMOOTH_EXP2: return "Atmospheric Smooth Exp2 (Органический плавный спад) [Рекомендуется]";
    case FOG_CURVE_LINEAR:      return "Linear Ramp (Классический линейный)";
    case FOG_CURVE_EXPONENTIAL: return "Exponential Mist (Экспоненциальная дымка)";
    default:                    return "Atmospheric Smooth Exp2";
    }
}

const char* WorldMod_GetFogPresetName(int presetIndex)
{
    switch (presetIndex)
    {
    case FOG_PRESET_CLEAN_MIST:     return "Clean Morning Mist (Легкая утренняя дымка)";
    case FOG_PRESET_SILENT_HILL:    return "Silent Hill / Dense Fog (Густой атмосферный туман)";
    case FOG_PRESET_CYBERPUNK_HAZE: return "Cyberpunk Neon / Toxic Haze (Неоновый киберпанк смог)";
    case FOG_PRESET_SUNSET_DUSK:    return "Sunset Peach / Dusk Haze (Закатный вечерний туман)";
    case FOG_PRESET_DEEP_MIDNIGHT:  return "Deep Midnight / Navy Mist (Глубокий ночной туман)";
    case FOG_PRESET_DUST2_SAND:     return "Dust2 / Desert Sand Haze (Песчаная теплая дымка)";
    case FOG_PRESET_CUSTOM:
    default:                        return "Custom (Пользовательский)";
    }
}

void WorldMod_ApplyFogPreset(int presetIndex)
{
    g_Settings.fog_preset = presetIndex;
    switch (presetIndex)
    {
    case FOG_PRESET_CLEAN_MIST:
        g_Settings.fog_enable = true;
        g_Settings.fog_density = 0.45f;
        g_Settings.fog_start = 384.0f;
        g_Settings.fog_end = 3200.0f;
        g_Settings.fog_color[0] = 0.75f;
        g_Settings.fog_color[1] = 0.82f;
        g_Settings.fog_color[2] = 0.90f;
        g_Settings.fog_curve = FOG_CURVE_SMOOTH_EXP2;
        g_Settings.fog_exclude_world = true;
        g_Settings.fog_exclude_sky = false;
        break;

    case FOG_PRESET_SILENT_HILL:
        g_Settings.fog_enable = true;
        g_Settings.fog_density = 0.88f;
        g_Settings.fog_start = 64.0f;
        g_Settings.fog_end = 1500.0f;
        g_Settings.fog_color[0] = 0.70f;
        g_Settings.fog_color[1] = 0.72f;
        g_Settings.fog_color[2] = 0.75f;
        g_Settings.fog_curve = FOG_CURVE_SMOOTH_EXP2;
        g_Settings.fog_exclude_world = true;
        g_Settings.fog_exclude_sky = false;
        break;

    case FOG_PRESET_CYBERPUNK_HAZE:
        g_Settings.fog_enable = true;
        g_Settings.fog_density = 0.60f;
        g_Settings.fog_start = 128.0f;
        g_Settings.fog_end = 2200.0f;
        g_Settings.fog_color[0] = 0.15f;
        g_Settings.fog_color[1] = 0.85f;
        g_Settings.fog_color[2] = 0.80f;
        g_Settings.fog_curve = FOG_CURVE_EXPONENTIAL;
        g_Settings.fog_exclude_world = true;
        g_Settings.fog_exclude_sky = false;
        break;

    case FOG_PRESET_SUNSET_DUSK:
        g_Settings.fog_enable = true;
        g_Settings.fog_density = 0.55f;
        g_Settings.fog_start = 200.0f;
        g_Settings.fog_end = 2600.0f;
        g_Settings.fog_color[0] = 0.92f;
        g_Settings.fog_color[1] = 0.58f;
        g_Settings.fog_color[2] = 0.40f;
        g_Settings.fog_curve = FOG_CURVE_SMOOTH_EXP2;
        g_Settings.fog_exclude_world = true;
        g_Settings.fog_exclude_sky = false;
        break;

    case FOG_PRESET_DEEP_MIDNIGHT:
        g_Settings.fog_enable = true;
        g_Settings.fog_density = 0.70f;
        g_Settings.fog_start = 150.0f;
        g_Settings.fog_end = 2400.0f;
        g_Settings.fog_color[0] = 0.10f;
        g_Settings.fog_color[1] = 0.16f;
        g_Settings.fog_color[2] = 0.32f;
        g_Settings.fog_curve = FOG_CURVE_SMOOTH_EXP2;
        g_Settings.fog_exclude_world = true;
        g_Settings.fog_exclude_sky = false;
        break;

    case FOG_PRESET_DUST2_SAND:
        g_Settings.fog_enable = true;
        g_Settings.fog_density = 0.50f;
        g_Settings.fog_start = 256.0f;
        g_Settings.fog_end = 2800.0f;
        g_Settings.fog_color[0] = 0.85f;
        g_Settings.fog_color[1] = 0.75f;
        g_Settings.fog_color[2] = 0.60f;
        g_Settings.fog_curve = FOG_CURVE_SMOOTH_EXP2;
        g_Settings.fog_exclude_world = true;
        g_Settings.fog_exclude_sky = false;
        break;

    case FOG_PRESET_CUSTOM:
    default:
        break;
    }
}

const char* WorldMod_GetParticlePresetName(int presetIndex)
{
    switch (presetIndex)
    {
    case PARTICLE_PRESET_OFF:          return "Off (Выключено)";
    case PARTICLE_PRESET_SUN_DUST:     return "Golden Sun Dust (Золотая пыльца на солнце)";
    case PARTICLE_PRESET_CYBER_EMBERS: return "Cyberpunk Neon Embers (Неоновые искры)";
    case PARTICLE_PRESET_SAKURA:       return "Falling Sakura Petals (Лепестки сакуры)";
    case PARTICLE_PRESET_FIREFLIES:    return "Deep Night Fireflies (Ночные светлячки)";
    case PARTICLE_PRESET_SNOW:         return "Cinematic Snowfall (Кинематографичный снег)";
    case PARTICLE_PRESET_CUSTOM:
    default:                           return "Custom (Пользовательский)";
    }
}

const char* WorldMod_GetParticleShapeName(int shapeIndex)
{
    switch (shapeIndex)
    {
    case PARTICLE_SHAPE_AUTO:         return "Auto (По пресету)";
    case PARTICLE_SHAPE_GLOW_SPHERE:  return "Soft Radial Glow (Пыль / Светлячки)";
    case PARTICLE_SHAPE_SPARK_STAR:   return "Spark / Ember (Искры / Звезды)";
    case PARTICLE_SHAPE_SAKURA_PETAL: return "Sakura Petal (Лепесток сакуры)";
    case PARTICLE_SHAPE_SNOWFLAKE:    return "Snowflake (Снежинка)";
    case PARTICLE_SHAPE_CUSTOM_PNG:   return "Custom PNG Texture (Свой PNG)";
    default:                          return "Auto";
    }
}

void WorldMod_ApplyParticlePreset(int presetIndex)
{
    g_Settings.particle_preset = presetIndex;
    if (presetIndex == PARTICLE_PRESET_OFF)
    {
        g_Settings.particle_enable = false;
        return;
    }

    g_Settings.particle_enable = true;

    switch (presetIndex)
    {
    case PARTICLE_PRESET_SUN_DUST:
        g_Settings.particle_shape = PARTICLE_SHAPE_AUTO;
        g_Settings.particle_count = 1200;
        g_Settings.particle_size = 14.0f;
        g_Settings.particle_speed = 0.70f;
        g_Settings.particle_wind[0] = 15.0f;
        g_Settings.particle_wind[1] = 8.0f;
        g_Settings.particle_wind[2] = -4.0f;
        g_Settings.particle_turbulence = 0.80f;
        g_Settings.particle_color[0] = 1.00f;
        g_Settings.particle_color[1] = 0.85f;
        g_Settings.particle_color[2] = 0.45f;
        g_Settings.particle_color[3] = 0.80f;
        g_Settings.particle_glow = 1.40f;
        break;

    case PARTICLE_PRESET_CYBER_EMBERS:
        g_Settings.particle_shape = PARTICLE_SHAPE_AUTO;
        g_Settings.particle_count = 1600;
        g_Settings.particle_size = 12.0f;
        g_Settings.particle_speed = 1.50f;
        g_Settings.particle_wind[0] = 20.0f;
        g_Settings.particle_wind[1] = 10.0f;
        g_Settings.particle_wind[2] = 55.0f; // Updraft
        g_Settings.particle_turbulence = 1.60f;
        g_Settings.particle_color[0] = 0.00f;
        g_Settings.particle_color[1] = 0.95f;
        g_Settings.particle_color[2] = 1.00f;
        g_Settings.particle_color[3] = 0.95f;
        g_Settings.particle_glow = 1.80f;
        break;

    case PARTICLE_PRESET_SAKURA:
        g_Settings.particle_shape = PARTICLE_SHAPE_AUTO;
        g_Settings.particle_count = 900;
        g_Settings.particle_size = 22.0f;
        g_Settings.particle_speed = 0.85f;
        g_Settings.particle_wind[0] = 35.0f;
        g_Settings.particle_wind[1] = 15.0f;
        g_Settings.particle_wind[2] = -25.0f;
        g_Settings.particle_turbulence = 1.30f;
        g_Settings.particle_color[0] = 1.00f;
        g_Settings.particle_color[1] = 0.75f;
        g_Settings.particle_color[2] = 0.85f;
        g_Settings.particle_color[3] = 0.95f;
        g_Settings.particle_glow = 1.00f;
        break;

    case PARTICLE_PRESET_FIREFLIES:
        g_Settings.particle_shape = PARTICLE_SHAPE_AUTO;
        g_Settings.particle_count = 600;
        g_Settings.particle_size = 16.0f;
        g_Settings.particle_speed = 0.45f;
        g_Settings.particle_wind[0] = 4.0f;
        g_Settings.particle_wind[1] = 4.0f;
        g_Settings.particle_wind[2] = 2.0f;
        g_Settings.particle_turbulence = 2.20f;
        g_Settings.particle_color[0] = 0.65f;
        g_Settings.particle_color[1] = 1.00f;
        g_Settings.particle_color[2] = 0.30f;
        g_Settings.particle_color[3] = 0.95f;
        g_Settings.particle_glow = 2.00f;
        break;

    case PARTICLE_PRESET_SNOW:
        g_Settings.particle_shape = PARTICLE_SHAPE_AUTO;
        g_Settings.particle_count = 2200;
        g_Settings.particle_size = 11.0f;
        g_Settings.particle_speed = 1.10f;
        g_Settings.particle_wind[0] = 12.0f;
        g_Settings.particle_wind[1] = -8.0f;
        g_Settings.particle_wind[2] = -65.0f; // Snow falling down
        g_Settings.particle_turbulence = 0.70f;
        g_Settings.particle_color[0] = 0.92f;
        g_Settings.particle_color[1] = 0.96f;
        g_Settings.particle_color[2] = 1.00f;
        g_Settings.particle_color[3] = 0.85f;
        g_Settings.particle_glow = 1.10f;
        break;

    case PARTICLE_PRESET_CUSTOM:
    default:
        break;
    }
}

const char* WorldMod_GetSkyProjectionModeName(int modeIndex)
{
    switch (modeIndex)
    {
    case SKY_PROJ_PANORAMIC_360: return "Panoramic 360 Spherical (Сферическая панорама)";
    case SKY_PROJ_CELESTIAL_DOME: return "Celestial Dome (Небесный купол над головой)";
    case SKY_PROJ_CYLINDRICAL:   return "Cylindrical Horizon (Цилиндрический горизонт)";
    default:                     return "Panoramic 360 Spherical";
    }
}

const char* WorldMod_GetBackendModeName(int modeIndex)
{
    switch (modeIndex)
    {
    case BACKEND_GPU_SHADER:    return "GPU Scene FBO Pipeline (Zero-Copy 100 FPS on 3K) [Active]";
    case BACKEND_AUTO:          return "Auto (Smart Shader / Hardware)";
    case BACKEND_HARDWARE_RAMP: return "Hardware Fast Ramp (Flat Monitor Curve)";
    default:                    return "Unknown";
    }
}

const char* WorldMod_GetRenderScaleName(int scaleIndex)
{
    switch (scaleIndex)
    {
    case SCALE_NATIVE:           return "Native (Full 3K / 100% - Zero-Copy Scene FBO 100 FPS) [Recommended]";
    case SCALE_BALANCED_1080P:   return "Balanced 1080p (Fast Blit Scaling)";
    case SCALE_PERFORMANCE_HALF: return "Performance 50% Half-Res (4x Fillrate Boost)";
    case SCALE_ULTRA_720P:       return "Ultra Performance 720p (Max FPS)";
    default:                     return "Unknown";
    }

}

const char* WorldMod_GetPresetName(int presetIndex)
{
    switch (presetIndex)
    {
    case PRESET_CS2_CLEAN:     return "CS2 Clean (Vibrant & Sharp)";
    case PRESET_CYBERPUNK:     return "Cyberpunk 2077 (Neon Split)";
    case PRESET_NOIR:          return "Cinematic Noir (B&W High Contrast)";
    case PRESET_SUNSET:        return "Sunset / Golden Hour";
    case PRESET_DEEP_NIGHT:    return "Deep Night / Moonlight";
    case PRESET_ASPHALT_DARK:  return "Asphalt / Dark Minimalist";
    case PRESET_SYNTHWAVE80S:  return "Synthwave 80s (Retro Wave)";
    case PRESET_CUSTOM:
    default:                   return "Custom";
    }
}

const char* WorldMod_GetChromeStyleName(int styleIndex)
{
    switch (styleIndex)
    {
    case CHROME_POLISHED_SILVER: return "Polished Silver";
    case CHROME_GOLD:            return "Imperial Gold";
    case CHROME_CYBER_BRONZE:    return "Cyber Bronze";
    case CHROME_TITANIUM_BLUE:   return "Titanium Blue";
    case CHROME_LIQUID_MERCURY:  return "Liquid Mercury";
    case CHROME_TOXIC_EMERALD:   return "Toxic Emerald";
    case CHROME_CUSTOM:
    default:                     return "Custom Metallic Tint";
    }
}

void WorldMod_ApplyChromePreset(int styleIndex)
{
    g_Settings.chrome_style = styleIndex;
    switch (styleIndex)
    {
    case CHROME_POLISHED_SILVER:
        g_Settings.chrome_tint[0] = 0.88f;
        g_Settings.chrome_tint[1] = 0.94f;
        g_Settings.chrome_tint[2] = 1.00f;
        g_Settings.chrome_reflectivity = 0.80f;
        g_Settings.chrome_fresnel = 2.5f;
        break;

    case CHROME_GOLD:
        g_Settings.chrome_tint[0] = 1.00f;
        g_Settings.chrome_tint[1] = 0.82f;
        g_Settings.chrome_tint[2] = 0.25f;
        g_Settings.chrome_reflectivity = 0.85f;
        g_Settings.chrome_fresnel = 2.2f;
        break;

    case CHROME_CYBER_BRONZE:
        g_Settings.chrome_tint[0] = 0.85f;
        g_Settings.chrome_tint[1] = 0.50f;
        g_Settings.chrome_tint[2] = 0.28f;
        g_Settings.chrome_reflectivity = 0.75f;
        g_Settings.chrome_fresnel = 2.8f;
        break;

    case CHROME_TITANIUM_BLUE:
        g_Settings.chrome_tint[0] = 0.35f;
        g_Settings.chrome_tint[1] = 0.70f;
        g_Settings.chrome_tint[2] = 1.15f;
        g_Settings.chrome_reflectivity = 0.82f;
        g_Settings.chrome_fresnel = 2.4f;
        break;

    case CHROME_LIQUID_MERCURY:
        g_Settings.chrome_tint[0] = 1.10f;
        g_Settings.chrome_tint[1] = 1.10f;
        g_Settings.chrome_tint[2] = 1.15f;
        g_Settings.chrome_reflectivity = 0.95f;
        g_Settings.chrome_fresnel = 1.8f;
        break;

    case CHROME_TOXIC_EMERALD:
        g_Settings.chrome_tint[0] = 0.20f;
        g_Settings.chrome_tint[1] = 1.10f;
        g_Settings.chrome_tint[2] = 0.45f;
        g_Settings.chrome_reflectivity = 0.78f;
        g_Settings.chrome_fresnel = 2.6f;
        break;

    default:
        break;
    }
}

void WorldMod_ApplyPreset(int presetIndex)
{
    g_Settings.grading_preset = presetIndex;

    if (presetIndex != PRESET_CUSTOM)
    {
        // Mutually exclusive effect modes: clear previously active modes so they don't linger
        g_Settings.night_enable = false;
        g_Settings.sunset_enable = false;
        g_Settings.asphalt_enable = false;
        g_Settings.neon_grid_enable = false;
    }

    switch (presetIndex)
    {
    case PRESET_CS2_CLEAN:
        g_Settings.grading_enable = true;
        g_Settings.contrast = 1.12f;
        g_Settings.saturation = 1.28f;
        g_Settings.brightness = 1.05f;
        g_Settings.temperature = 0.05f;
        g_Settings.tint = 0.0f;
        g_Settings.sharpen = 0.25f;
        break;

    case PRESET_CYBERPUNK:
        g_Settings.grading_enable = true;
        g_Settings.contrast = 1.25f;
        g_Settings.saturation = 1.45f;
        g_Settings.brightness = 1.06f;
        g_Settings.temperature = -0.15f;
        g_Settings.tint = 0.20f;
        g_Settings.sharpen = 0.15f;
        break;

    case PRESET_NOIR:
        g_Settings.grading_enable = true;
        g_Settings.contrast = 1.40f;
        g_Settings.saturation = 0.00f; // Pure B&W
        g_Settings.brightness = 0.96f;
        g_Settings.temperature = 0.0f;
        g_Settings.tint = 0.0f;
        g_Settings.sharpen = 0.20f;
        break;

    case PRESET_SUNSET:
        g_Settings.grading_enable = true;
        g_Settings.sunset_enable = true;
        g_Settings.sunset_warmth = 0.75f;
        g_Settings.contrast = 1.18f;
        g_Settings.saturation = 1.30f;
        g_Settings.brightness = 1.02f;
        g_Settings.temperature = 0.40f; // Rich warm golden cast
        g_Settings.tint = 0.10f;
        g_Settings.sharpen = 0.0f;
        break;

    case PRESET_DEEP_NIGHT:
        g_Settings.grading_enable = true;
        g_Settings.night_enable = true;
        g_Settings.night_darkness = 0.65f;
        g_Settings.contrast = 1.20f;
        g_Settings.saturation = 0.65f;
        g_Settings.brightness = 0.72f;
        g_Settings.temperature = -0.45f; // Deep cool blue moonlight
        g_Settings.tint = -0.05f;
        g_Settings.sharpen = 0.10f;
        break;

    case PRESET_ASPHALT_DARK:
        g_Settings.grading_enable = true;
        g_Settings.asphalt_enable = true;
        g_Settings.asphalt_darkness = 0.50f;
        g_Settings.asphalt_desat = 0.85f;
        g_Settings.contrast = 1.18f;
        g_Settings.saturation = 0.35f;
        g_Settings.brightness = 0.80f;
        g_Settings.temperature = -0.10f;
        g_Settings.tint = 0.0f;
        g_Settings.sharpen = 0.15f;
        break;

    case PRESET_SYNTHWAVE80S:
        g_Settings.grading_enable = true;
        g_Settings.neon_grid_enable = true;
        g_Settings.neon_intensity = 1.20f;
        g_Settings.neon_grid_spacing = 64.0f;
        g_Settings.neon_grid_width = 1.20f;
        g_Settings.contrast = 1.30f;
        g_Settings.saturation = 1.50f;
        g_Settings.brightness = 1.05f;
        g_Settings.temperature = -0.20f;
        g_Settings.tint = 0.35f;
        g_Settings.sharpen = 0.15f;
        break;

    case PRESET_CUSTOM:
    default:
        break;
    }
}

void WorldMod_ApplyWeatherPreset(int modeIndex)
{
    if (modeIndex < WEATHER_OFF || modeIndex >= WEATHER_MODE_COUNT)
        modeIndex = WEATHER_OFF;

    g_Settings.weather_mode = modeIndex;
    switch (modeIndex)
    {
    case WEATHER_LIGHT_RAIN:
        g_Settings.weather_intensity = 0.70f;
        g_Settings.weather_wind = 0.35f;
        g_Settings.weather_size = 0.90f;
        g_Settings.weather_lens_drops = true;
        g_Settings.weather_lens_strength = 0.55f;
        g_Settings.weather_lightning = false;
        g_Settings.weather_lightning_freq = 0.60f;
        break;

    case WEATHER_HEAVY_STORM:
        g_Settings.weather_intensity = 1.45f;
        g_Settings.weather_wind = 1.25f;
        g_Settings.weather_size = 1.15f;
        g_Settings.weather_lens_drops = true;
        g_Settings.weather_lens_strength = 0.95f;
        g_Settings.weather_lightning = true;
        g_Settings.weather_lightning_freq = 1.25f;
        break;

    case WEATHER_SNOWFALL:
        g_Settings.weather_intensity = 0.95f;
        g_Settings.weather_wind = 0.45f;
        g_Settings.weather_size = 1.05f;
        g_Settings.weather_snow_cover = true;
        g_Settings.weather_snow_amount = 0.70f;
        g_Settings.weather_lightning = false;
        break;

    case WEATHER_BLIZZARD:
        g_Settings.weather_intensity = 1.65f;
        g_Settings.weather_wind = 1.65f;
        g_Settings.weather_size = 1.15f;
        g_Settings.weather_snow_cover = true;
        g_Settings.weather_snow_amount = 0.92f;
        g_Settings.weather_lightning = false;
        break;

    case WEATHER_OFF:
    default:
        break;
    }
}

void WorldMod_SaveConfig(const char* szFilename)
{
    FILE* fp = fopen(szFilename, "wt");
    if (!fp)
        return;

    fprintf(fp, "[General]\n");
    fprintf(fp, "master_enable=%d\n", g_Settings.master_enable ? 1 : 0);
    fprintf(fp, "menu_key=%d\n\n", g_Settings.menu_key);

    fprintf(fp, "[Lighting]\n");
    fprintf(fp, "night_enable=%d\n", g_Settings.night_enable ? 1 : 0);
    fprintf(fp, "night_darkness=%.3f\n", g_Settings.night_darkness);
    fprintf(fp, "night_tint=%.3f,%.3f,%.3f\n", g_Settings.night_tint[0], g_Settings.night_tint[1], g_Settings.night_tint[2]);
    fprintf(fp, "night_glow_boost=%.3f\n", g_Settings.night_glow_boost);
    fprintf(fp, "sunset_enable=%d\n", g_Settings.sunset_enable ? 1 : 0);
    fprintf(fp, "sunset_warmth=%.3f\n", g_Settings.sunset_warmth);
    fprintf(fp, "sunset_golden=%.3f,%.3f,%.3f\n", g_Settings.sunset_golden[0], g_Settings.sunset_golden[1], g_Settings.sunset_golden[2]);
    fprintf(fp, "sunset_dusk=%.3f,%.3f,%.3f\n", g_Settings.sunset_dusk[0], g_Settings.sunset_dusk[1], g_Settings.sunset_dusk[2]);
    fprintf(fp, "asphalt_enable=%d\n", g_Settings.asphalt_enable ? 1 : 0);
    fprintf(fp, "asphalt_darkness=%.3f\n", g_Settings.asphalt_darkness);
    fprintf(fp, "asphalt_desat=%.3f\n\n", g_Settings.asphalt_desat);

    fprintf(fp, "[Materials]\n");
    fprintf(fp, "neon_grid_enable=%d\n", g_Settings.neon_grid_enable ? 1 : 0);
    fprintf(fp, "neon_grid_color=%.3f,%.3f,%.3f,%.3f\n", g_Settings.neon_grid_color[0], g_Settings.neon_grid_color[1], g_Settings.neon_grid_color[2], g_Settings.neon_grid_color[3]);
    fprintf(fp, "neon_grid_spacing=%.2f\n", g_Settings.neon_grid_spacing);
    fprintf(fp, "neon_grid_width=%.2f\n", g_Settings.neon_grid_width);
    fprintf(fp, "neon_intensity=%.2f\n", g_Settings.neon_intensity);
    fprintf(fp, "neon_exclude_sky=%d\n", g_Settings.neon_exclude_sky ? 1 : 0);
    fprintf(fp, "props_chrome_enable=%d\n", g_Settings.props_chrome_enable ? 1 : 0);
    fprintf(fp, "chrome_apply_props=%d\n", g_Settings.chrome_apply_props ? 1 : 0);
    fprintf(fp, "chrome_apply_viewmodel=%d\n", g_Settings.chrome_apply_viewmodel ? 1 : 0);
    fprintf(fp, "chrome_apply_weapons=%d\n", g_Settings.chrome_apply_weapons ? 1 : 0);
    fprintf(fp, "chrome_apply_players=%d\n", g_Settings.chrome_apply_players ? 1 : 0);
    fprintf(fp, "chrome_apply_brushes=%d\n", g_Settings.chrome_apply_brushes ? 1 : 0);
    fprintf(fp, "chrome_apply_world=%d\n", g_Settings.chrome_apply_world ? 1 : 0);
    fprintf(fp, "chrome_style=%d\n", g_Settings.chrome_style);
    fprintf(fp, "chrome_reflectivity=%.3f\n", g_Settings.chrome_reflectivity);
    fprintf(fp, "chrome_fresnel=%.3f\n", g_Settings.chrome_fresnel);
    fprintf(fp, "chrome_tint=%.3f,%.3f,%.3f\n\n", g_Settings.chrome_tint[0], g_Settings.chrome_tint[1], g_Settings.chrome_tint[2]);

    fprintf(fp, "[ColorGrading]\n");
    fprintf(fp, "grading_enable=%d\n", g_Settings.grading_enable ? 1 : 0);
    fprintf(fp, "grading_preset=%d\n", g_Settings.grading_preset);
    fprintf(fp, "saturation=%.3f\n", g_Settings.saturation);
    fprintf(fp, "contrast=%.3f\n", g_Settings.contrast);
    fprintf(fp, "brightness=%.3f\n", g_Settings.brightness);
    fprintf(fp, "temperature=%.3f\n", g_Settings.temperature);
    fprintf(fp, "tint=%.3f\n", g_Settings.tint);
    fprintf(fp, "sharpen=%.3f\n\n", g_Settings.sharpen);

    fprintf(fp, "[Performance]\n");
    fprintf(fp, "backend_mode=%d\n", g_Settings.backend_mode);
    fprintf(fp, "render_scale=%d\n", g_Settings.render_scale);
    fprintf(fp, "auto_3k_scale=%d\n", g_Settings.auto_3k_scale);
    fprintf(fp, "fast_sharpen=%d\n\n", g_Settings.fast_sharpen ? 1 : 0);

    fprintf(fp, "[MotionBlur]\n");
    fprintf(fp, "motion_blur_enable=%d\n", g_Settings.motion_blur_enable ? 1 : 0);
    fprintf(fp, "motion_blur_strength=%.2f\n", g_Settings.motion_blur_strength);
    fprintf(fp, "motion_blur_center_focus=%.2f\n", g_Settings.motion_blur_center_focus);
    fprintf(fp, "motion_blur_deadzone=%.2f\n", g_Settings.motion_blur_deadzone);
    fprintf(fp, "motion_blur_samples=%d\n", g_Settings.motion_blur_samples);
    fprintf(fp, "motion_blur_half_res=%d\n", g_Settings.motion_blur_half_res ? 1 : 0);
    fprintf(fp, "motion_blur_keep_weapon=%d\n", g_Settings.motion_blur_keep_weapon ? 1 : 0);
    fprintf(fp, "motion_blur_movement=%d\n\n", g_Settings.motion_blur_movement ? 1 : 0);

    fprintf(fp, "[Skybox]\n");
    fprintf(fp, "sky_exclude_grading=%d\n", g_Settings.sky_exclude_grading ? 1 : 0);
    fprintf(fp, "custom_sky_enable=%d\n", g_Settings.custom_sky_enable ? 1 : 0);
    fprintf(fp, "custom_sky_path=%s\n", g_Settings.custom_sky_path);
    fprintf(fp, "custom_sky_mode=%d\n", g_Settings.custom_sky_mode);
    fprintf(fp, "custom_sky_brightness=%.2f\n", g_Settings.custom_sky_brightness);
    fprintf(fp, "custom_sky_rotation_speed=%.2f\n", g_Settings.custom_sky_rotation_speed);
    fprintf(fp, "custom_sky_horizon=%.2f\n", g_Settings.custom_sky_horizon);
    fprintf(fp, "custom_sky_anim_speed=%.2f\n\n", g_Settings.custom_sky_anim_speed);

    fprintf(fp, "[Fog]\n");
    fprintf(fp, "fog_enable=%d\n", g_Settings.fog_enable ? 1 : 0);
    fprintf(fp, "fog_preset=%d\n", g_Settings.fog_preset);
    fprintf(fp, "fog_density=%.3f\n", g_Settings.fog_density);
    fprintf(fp, "fog_start=%.1f\n", g_Settings.fog_start);
    fprintf(fp, "fog_end=%.1f\n", g_Settings.fog_end);
    fprintf(fp, "fog_color=%.3f,%.3f,%.3f\n", g_Settings.fog_color[0], g_Settings.fog_color[1], g_Settings.fog_color[2]);
    fprintf(fp, "fog_curve=%d\n", g_Settings.fog_curve);
    fprintf(fp, "fog_exclude_world=%d\n", g_Settings.fog_exclude_world ? 1 : 0);
    fprintf(fp, "fog_exclude_sky=%d\n", g_Settings.fog_exclude_sky ? 1 : 0);
    fprintf(fp, "fog_height_enable=%d\n", g_Settings.fog_height_enable ? 1 : 0);
    fprintf(fp, "fog_height_start=%.1f\n", g_Settings.fog_height_start);
    fprintf(fp, "fog_height_end=%.1f\n\n", g_Settings.fog_height_end);

    fprintf(fp, "[Particles]\n");
    fprintf(fp, "particle_enable=%d\n", g_Settings.particle_enable ? 1 : 0);
    fprintf(fp, "particle_preset=%d\n", g_Settings.particle_preset);
    fprintf(fp, "particle_shape=%d\n", g_Settings.particle_shape);
    fprintf(fp, "particle_count=%d\n", g_Settings.particle_count);
    fprintf(fp, "particle_size=%.1f\n", g_Settings.particle_size);
    fprintf(fp, "particle_speed=%.2f\n", g_Settings.particle_speed);
    fprintf(fp, "particle_wind=%.1f,%.1f,%.1f\n", g_Settings.particle_wind[0], g_Settings.particle_wind[1], g_Settings.particle_wind[2]);
    fprintf(fp, "particle_turbulence=%.2f\n", g_Settings.particle_turbulence);
    fprintf(fp, "particle_color=%.3f,%.3f,%.3f,%.3f\n", g_Settings.particle_color[0], g_Settings.particle_color[1], g_Settings.particle_color[2], g_Settings.particle_color[3]);
    fprintf(fp, "particle_glow=%.2f\n", g_Settings.particle_glow);
    fprintf(fp, "particle_custom_path=%s\n\n", g_Settings.particle_custom_path);

    fprintf(fp, "[Viewmodel]\n");
    fprintf(fp, "viewmodel_exclude=%d\n\n", g_Settings.viewmodel_exclude ? 1 : 0);

    fprintf(fp, "[Water]\n");
    fprintf(fp, "water=%d\n", g_Settings.water ? 1 : 0);
    fprintf(fp, "water_wave_scale=%.3f\n", g_Settings.water_wave_scale);
    fprintf(fp, "water_clarity=%.3f\n", g_Settings.water_clarity);
    fprintf(fp, "water_refract=%.3f\n", g_Settings.water_refract);
    fprintf(fp, "water_foam=%.3f\n\n", g_Settings.water_foam);

    fprintf(fp, "[PostFX]\n");
    fprintf(fp, "gtao=%d\n", g_Settings.gtao ? 1 : 0);
    fprintf(fp, "gtao_intensity=%.3f\n", g_Settings.gtao_intensity);
    fprintf(fp, "gtao_radius=%.3f\n", g_Settings.gtao_radius);
    fprintf(fp, "bloom=%d\n", g_Settings.bloom ? 1 : 0);
    fprintf(fp, "bloom_intensity=%.3f\n", g_Settings.bloom_intensity);
    fprintf(fp, "bloom_threshold=%.3f\n", g_Settings.bloom_threshold);
    fprintf(fp, "bloom_spread=%.3f\n", g_Settings.bloom_spread);
    fprintf(fp, "godrays=%d\n", g_Settings.godrays ? 1 : 0);
    fprintf(fp, "godrays_intensity=%.3f\n", g_Settings.godrays_intensity);
    fprintf(fp, "godrays_decay=%.3f\n\n", g_Settings.godrays_decay);

    fprintf(fp, "[Puddles]\n");
    fprintf(fp, "puddles=%d\n", g_Settings.puddles ? 1 : 0);
    fprintf(fp, "puddle_coverage=%.3f\n", g_Settings.puddle_coverage);
    fprintf(fp, "puddle_reflect=%.3f\n", g_Settings.puddle_reflect);
    fprintf(fp, "puddle_rain=%.3f\n\n", g_Settings.puddle_rain);

    fprintf(fp, "[ProcSky]\n");
    fprintf(fp, "proc_sky=%d\n", g_Settings.proc_sky ? 1 : 0);
    fprintf(fp, "sky_cloud_cov=%.3f\n", g_Settings.sky_cloud_cov);
    fprintf(fp, "sky_cloud_speed=%.3f\n", g_Settings.sky_cloud_speed);
    fprintf(fp, "sky_sun_elev=%.3f\n", g_Settings.sky_sun_elev);
    fprintf(fp, "sky_sun_azim=%.3f\n\n", g_Settings.sky_sun_azim);

    fprintf(fp, "[SkinLight]\n");
    fprintf(fp, "skin_light=%d\n", g_Settings.skin_light ? 1 : 0);
    fprintf(fp, "skin_light_players=%d\n", g_Settings.skin_light_players ? 1 : 0);
    fprintf(fp, "skin_rim_intensity=%.3f\n", g_Settings.skin_rim_intensity);
    fprintf(fp, "skin_spec_intensity=%.3f\n\n", g_Settings.skin_spec_intensity);

    fprintf(fp, "[Weather]\n");
    fprintf(fp, "weather_mode=%d\n", g_Settings.weather_mode);
    fprintf(fp, "weather_intensity=%.3f\n", g_Settings.weather_intensity);
    fprintf(fp, "weather_wind=%.3f\n", g_Settings.weather_wind);
    fprintf(fp, "weather_wind_dir=%.1f\n", g_Settings.weather_wind_dir);
    fprintf(fp, "weather_size=%.3f\n", g_Settings.weather_size);
    fprintf(fp, "weather_roof_clip=%d\n", g_Settings.weather_roof_clip ? 1 : 0);
    fprintf(fp, "weather_lens_drops=%d\n", g_Settings.weather_lens_drops ? 1 : 0);
    fprintf(fp, "weather_lens_strength=%.3f\n", g_Settings.weather_lens_strength);
    fprintf(fp, "weather_lightning=%d\n", g_Settings.weather_lightning ? 1 : 0);
    fprintf(fp, "weather_lightning_freq=%.3f\n", g_Settings.weather_lightning_freq);
    fprintf(fp, "weather_snow_cover=%d\n", g_Settings.weather_snow_cover ? 1 : 0);
    fprintf(fp, "weather_snow_amount=%.3f\n", g_Settings.weather_snow_amount);
    fprintf(fp, "weather_atmosphere=%.3f\n", g_Settings.weather_atmosphere);
    fprintf(fp, "weather_sound=%d\n", g_Settings.weather_sound ? 1 : 0);
    fprintf(fp, "weather_sound_vol=%.3f\n", g_Settings.weather_sound_vol);
    fprintf(fp, "weather_sound_muffle=%d\n", g_Settings.weather_sound_muffle ? 1 : 0);
    fprintf(fp, "weather_dynamic=%d\n", g_Settings.weather_dynamic ? 1 : 0);
    fprintf(fp, "weather_dyn_speed=%.3f\n", g_Settings.weather_dyn_speed);
    fprintf(fp, "weather_dyn_b0=%.3f\n", g_Settings.weather_dyn_b[0]);
    fprintf(fp, "weather_dyn_b1=%.3f\n", g_Settings.weather_dyn_b[1]);
    fprintf(fp, "weather_dyn_b2=%.3f\n", g_Settings.weather_dyn_b[2]);
    fprintf(fp, "weather_dyn_b3=%.3f\n", g_Settings.weather_dyn_b[3]);
    fprintf(fp, "weather_dyn_b4=%.3f\n", g_Settings.weather_dyn_b[4]);

    fclose(fp);
}

void WorldMod_LoadConfig(const char* szFilename)
{
    FILE* fp = fopen(szFilename, "rt");
    if (!fp)
        return;

    char line[512];
    while (fgets(line, sizeof(line), fp))
    {
        char key[64], val[448];
        if (sscanf(line, "%63[^=]=%447[^\r\n]", key, val) == 2)
        {
            if (!strcmp(key, "master_enable")) g_Settings.master_enable = (atoi(val) != 0);
            else if (!strcmp(key, "menu_key")) g_Settings.menu_key = atoi(val);

            // Lighting
            else if (!strcmp(key, "night_enable")) g_Settings.night_enable = (atoi(val) != 0);
            else if (!strcmp(key, "night_darkness")) g_Settings.night_darkness = (float)atof(val);
            else if (!strcmp(key, "night_tint")) sscanf(val, "%f,%f,%f", &g_Settings.night_tint[0], &g_Settings.night_tint[1], &g_Settings.night_tint[2]);
            else if (!strcmp(key, "night_glow_boost")) g_Settings.night_glow_boost = (float)atof(val);
            else if (!strcmp(key, "sunset_enable")) g_Settings.sunset_enable = (atoi(val) != 0);
            else if (!strcmp(key, "sunset_warmth")) g_Settings.sunset_warmth = (float)atof(val);
            else if (!strcmp(key, "sunset_golden")) sscanf(val, "%f,%f,%f", &g_Settings.sunset_golden[0], &g_Settings.sunset_golden[1], &g_Settings.sunset_golden[2]);
            else if (!strcmp(key, "sunset_dusk")) sscanf(val, "%f,%f,%f", &g_Settings.sunset_dusk[0], &g_Settings.sunset_dusk[1], &g_Settings.sunset_dusk[2]);
            else if (!strcmp(key, "asphalt_enable")) g_Settings.asphalt_enable = (atoi(val) != 0);
            else if (!strcmp(key, "asphalt_darkness")) g_Settings.asphalt_darkness = (float)atof(val);
            else if (!strcmp(key, "asphalt_desat")) g_Settings.asphalt_desat = (float)atof(val);

            // Materials
            else if (!strcmp(key, "neon_grid_enable")) g_Settings.neon_grid_enable = (atoi(val) != 0);
            else if (!strcmp(key, "neon_grid_color")) sscanf(val, "%f,%f,%f,%f", &g_Settings.neon_grid_color[0], &g_Settings.neon_grid_color[1], &g_Settings.neon_grid_color[2], &g_Settings.neon_grid_color[3]);
            else if (!strcmp(key, "neon_grid_spacing")) g_Settings.neon_grid_spacing = (float)atof(val);
            else if (!strcmp(key, "neon_grid_width")) g_Settings.neon_grid_width = (float)atof(val);
            else if (!strcmp(key, "neon_intensity")) g_Settings.neon_intensity = (float)atof(val);
            else if (!strcmp(key, "neon_exclude_sky")) g_Settings.neon_exclude_sky = (atoi(val) != 0);
            else if (!strcmp(key, "props_chrome_enable")) g_Settings.props_chrome_enable = (atoi(val) != 0);
            else if (!strcmp(key, "chrome_apply_props")) g_Settings.chrome_apply_props = (atoi(val) != 0);
            else if (!strcmp(key, "chrome_apply_viewmodel")) g_Settings.chrome_apply_viewmodel = (atoi(val) != 0);
            else if (!strcmp(key, "chrome_apply_weapons")) g_Settings.chrome_apply_weapons = (atoi(val) != 0);
            else if (!strcmp(key, "chrome_apply_players")) g_Settings.chrome_apply_players = (atoi(val) != 0);
            else if (!strcmp(key, "chrome_apply_brushes")) g_Settings.chrome_apply_brushes = (atoi(val) != 0);
            else if (!strcmp(key, "chrome_apply_world")) g_Settings.chrome_apply_world = (atoi(val) != 0);
            else if (!strcmp(key, "chrome_style")) g_Settings.chrome_style = atoi(val);
            else if (!strcmp(key, "chrome_reflectivity")) g_Settings.chrome_reflectivity = (float)atof(val);
            else if (!strcmp(key, "chrome_fresnel")) g_Settings.chrome_fresnel = (float)atof(val);
            else if (!strcmp(key, "chrome_tint")) sscanf(val, "%f,%f,%f", &g_Settings.chrome_tint[0], &g_Settings.chrome_tint[1], &g_Settings.chrome_tint[2]);

            // Grading
            else if (!strcmp(key, "grading_enable")) g_Settings.grading_enable = (atoi(val) != 0);
            else if (!strcmp(key, "grading_preset")) g_Settings.grading_preset = atoi(val);
            else if (!strcmp(key, "saturation")) g_Settings.saturation = (float)atof(val);
            else if (!strcmp(key, "contrast")) g_Settings.contrast = (float)atof(val);
            else if (!strcmp(key, "brightness")) g_Settings.brightness = (float)atof(val);
            else if (!strcmp(key, "temperature")) g_Settings.temperature = (float)atof(val);
            else if (!strcmp(key, "tint")) g_Settings.tint = (float)atof(val);
            else if (!strcmp(key, "sharpen")) g_Settings.sharpen = (float)atof(val);

            // Performance
            else if (!strcmp(key, "backend_mode")) g_Settings.backend_mode = atoi(val);
            else if (!strcmp(key, "render_scale")) g_Settings.render_scale = atoi(val);
            else if (!strcmp(key, "auto_3k_scale")) g_Settings.auto_3k_scale = atoi(val);
            else if (!strcmp(key, "fast_sharpen")) g_Settings.fast_sharpen = (atoi(val) != 0);

            // Motion Blur
            else if (!strcmp(key, "motion_blur_enable")) g_Settings.motion_blur_enable = (atoi(val) != 0);
            else if (!strcmp(key, "motion_blur_strength")) g_Settings.motion_blur_strength = (float)atof(val);
            else if (!strcmp(key, "motion_blur_center_focus")) g_Settings.motion_blur_center_focus = (float)atof(val);
            else if (!strcmp(key, "motion_blur_deadzone")) g_Settings.motion_blur_deadzone = (float)atof(val);
            else if (!strcmp(key, "motion_blur_samples")) g_Settings.motion_blur_samples = atoi(val);
            else if (!strcmp(key, "motion_blur_half_res")) g_Settings.motion_blur_half_res = (atoi(val) != 0);
            else if (!strcmp(key, "motion_blur_keep_weapon")) g_Settings.motion_blur_keep_weapon = (atoi(val) != 0);
            else if (!strcmp(key, "motion_blur_movement")) g_Settings.motion_blur_movement = (atoi(val) != 0);

            // Skybox
            else if (!strcmp(key, "sky_exclude_grading")) g_Settings.sky_exclude_grading = (atoi(val) != 0);
            else if (!strcmp(key, "custom_sky_enable")) g_Settings.custom_sky_enable = (atoi(val) != 0);
            else if (!strcmp(key, "custom_sky_path")) strncpy(g_Settings.custom_sky_path, val, sizeof(g_Settings.custom_sky_path) - 1);
            else if (!strcmp(key, "custom_sky_mode")) g_Settings.custom_sky_mode = atoi(val);
            else if (!strcmp(key, "custom_sky_brightness")) g_Settings.custom_sky_brightness = (float)atof(val);
            else if (!strcmp(key, "custom_sky_rotation_speed")) g_Settings.custom_sky_rotation_speed = (float)atof(val);
            else if (!strcmp(key, "custom_sky_horizon")) g_Settings.custom_sky_horizon = (float)atof(val);
            else if (!strcmp(key, "custom_sky_anim_speed")) g_Settings.custom_sky_anim_speed = (float)atof(val);

            // Atmospheric Fog
            else if (!strcmp(key, "fog_enable")) g_Settings.fog_enable = (atoi(val) != 0);
            else if (!strcmp(key, "fog_preset")) g_Settings.fog_preset = atoi(val);
            else if (!strcmp(key, "fog_density")) g_Settings.fog_density = (float)atof(val);
            else if (!strcmp(key, "fog_start")) g_Settings.fog_start = (float)atof(val);
            else if (!strcmp(key, "fog_end")) g_Settings.fog_end = (float)atof(val);
            else if (!strcmp(key, "fog_color")) sscanf(val, "%f,%f,%f", &g_Settings.fog_color[0], &g_Settings.fog_color[1], &g_Settings.fog_color[2]);
            else if (!strcmp(key, "fog_curve")) g_Settings.fog_curve = atoi(val);
            else if (!strcmp(key, "fog_exclude_world")) g_Settings.fog_exclude_world = (atoi(val) != 0);
            else if (!strcmp(key, "fog_exclude_sky")) g_Settings.fog_exclude_sky = (atoi(val) != 0);
            else if (!strcmp(key, "fog_height_enable")) g_Settings.fog_height_enable = (atoi(val) != 0);
            else if (!strcmp(key, "fog_height_start")) g_Settings.fog_height_start = (float)atof(val);
            else if (!strcmp(key, "fog_height_end")) g_Settings.fog_height_end = (float)atof(val);

            // Atmospheric Particles
            else if (!strcmp(key, "particle_enable")) g_Settings.particle_enable = (atoi(val) != 0);
            else if (!strcmp(key, "particle_preset")) g_Settings.particle_preset = atoi(val);
            else if (!strcmp(key, "particle_shape")) g_Settings.particle_shape = atoi(val);
            else if (!strcmp(key, "particle_count")) g_Settings.particle_count = atoi(val);
            else if (!strcmp(key, "particle_size")) g_Settings.particle_size = (float)atof(val);
            else if (!strcmp(key, "particle_speed")) g_Settings.particle_speed = (float)atof(val);
            else if (!strcmp(key, "particle_wind")) sscanf(val, "%f,%f,%f", &g_Settings.particle_wind[0], &g_Settings.particle_wind[1], &g_Settings.particle_wind[2]);
            else if (!strcmp(key, "particle_turbulence")) g_Settings.particle_turbulence = (float)atof(val);
            else if (!strcmp(key, "particle_color")) sscanf(val, "%f,%f,%f,%f", &g_Settings.particle_color[0], &g_Settings.particle_color[1], &g_Settings.particle_color[2], &g_Settings.particle_color[3]);
            else if (!strcmp(key, "particle_glow")) g_Settings.particle_glow = (float)atof(val);
            else if (!strcmp(key, "particle_custom_path")) strncpy(g_Settings.particle_custom_path, val, sizeof(g_Settings.particle_custom_path) - 1);

            // Viewmodel Exclusion
            else if (!strcmp(key, "viewmodel_exclude")) g_Settings.viewmodel_exclude = (atoi(val) != 0);

            // Realistic Water
            else if (!strcmp(key, "water") || !strcmp(key, "water_enable")) g_Settings.water = (atoi(val) != 0);
            else if (!strcmp(key, "water_wave_scale")) g_Settings.water_wave_scale = (float)atof(val);
            else if (!strcmp(key, "water_clarity")) g_Settings.water_clarity = (float)atof(val);
            else if (!strcmp(key, "water_refract")) g_Settings.water_refract = (float)atof(val);
            else if (!strcmp(key, "water_foam")) g_Settings.water_foam = (float)atof(val);

            // GTAO
            else if (!strcmp(key, "gtao") || !strcmp(key, "gtao_enable")) g_Settings.gtao = (atoi(val) != 0);
            else if (!strcmp(key, "gtao_intensity")) g_Settings.gtao_intensity = (float)atof(val);
            else if (!strcmp(key, "gtao_radius")) g_Settings.gtao_radius = (float)atof(val);

            // Dual Kawase HDR Bloom
            else if (!strcmp(key, "bloom") || !strcmp(key, "bloom_enable")) g_Settings.bloom = (atoi(val) != 0);
            else if (!strcmp(key, "bloom_intensity")) g_Settings.bloom_intensity = (float)atof(val);
            else if (!strcmp(key, "bloom_threshold")) g_Settings.bloom_threshold = (float)atof(val);
            else if (!strcmp(key, "bloom_spread")) g_Settings.bloom_spread = (float)atof(val);

            // Volumetric God Rays
            else if (!strcmp(key, "godrays") || !strcmp(key, "godrays_enable")) g_Settings.godrays = (atoi(val) != 0);
            else if (!strcmp(key, "godrays_intensity")) g_Settings.godrays_intensity = (float)atof(val);
            else if (!strcmp(key, "godrays_decay")) g_Settings.godrays_decay = (float)atof(val);

            // Wet Floor & Puddles SSR
            else if (!strcmp(key, "puddles") || !strcmp(key, "puddles_enable")) g_Settings.puddles = (atoi(val) != 0);
            else if (!strcmp(key, "puddle_coverage")) g_Settings.puddle_coverage = (float)atof(val);
            else if (!strcmp(key, "puddle_reflect")) g_Settings.puddle_reflect = (float)atof(val);
            else if (!strcmp(key, "puddle_rain")) g_Settings.puddle_rain = (float)atof(val);

            // Procedural Live Sky
            else if (!strcmp(key, "proc_sky") || !strcmp(key, "proc_sky_enable")) g_Settings.proc_sky = (atoi(val) != 0);
            else if (!strcmp(key, "sky_cloud_cov")) g_Settings.sky_cloud_cov = (float)atof(val);
            else if (!strcmp(key, "sky_cloud_speed")) g_Settings.sky_cloud_speed = (float)atof(val);
            else if (!strcmp(key, "sky_sun_elev")) g_Settings.sky_sun_elev = (float)atof(val);
            else if (!strcmp(key, "sky_sun_azim")) g_Settings.sky_sun_azim = (float)atof(val);

            // Skin Rim-Light + Specular
            else if (!strcmp(key, "skin_light") || !strcmp(key, "skin_light_enable")) g_Settings.skin_light = (atoi(val) != 0);
            else if (!strcmp(key, "skin_light_players")) g_Settings.skin_light_players = (atoi(val) != 0);
            else if (!strcmp(key, "skin_rim_intensity")) g_Settings.skin_rim_intensity = (float)atof(val);
            else if (!strcmp(key, "skin_spec_intensity")) g_Settings.skin_spec_intensity = (float)atof(val);

            // GPU Atmospheric Weather
            else if (!strcmp(key, "weather_mode")) g_Settings.weather_mode = atoi(val);
            else if (!strcmp(key, "weather_intensity")) g_Settings.weather_intensity = (float)atof(val);
            else if (!strcmp(key, "weather_wind")) g_Settings.weather_wind = (float)atof(val);
            else if (!strcmp(key, "weather_wind_dir")) g_Settings.weather_wind_dir = (float)atof(val);
            else if (!strcmp(key, "weather_size")) g_Settings.weather_size = (float)atof(val);
            else if (!strcmp(key, "weather_roof_clip")) g_Settings.weather_roof_clip = (atoi(val) != 0);
            else if (!strcmp(key, "weather_lens_drops")) g_Settings.weather_lens_drops = (atoi(val) != 0);
            else if (!strcmp(key, "weather_lens_strength")) g_Settings.weather_lens_strength = (float)atof(val);
            else if (!strcmp(key, "weather_lightning")) g_Settings.weather_lightning = (atoi(val) != 0);
            else if (!strcmp(key, "weather_lightning_freq")) g_Settings.weather_lightning_freq = (float)atof(val);
            else if (!strcmp(key, "weather_snow_cover")) g_Settings.weather_snow_cover = (atoi(val) != 0);
            else if (!strcmp(key, "weather_snow_amount")) g_Settings.weather_snow_amount = (float)atof(val);
            else if (!strcmp(key, "weather_atmosphere")) g_Settings.weather_atmosphere = (float)atof(val);
            else if (!strcmp(key, "weather_sound")) g_Settings.weather_sound = (atoi(val) != 0);
            else if (!strcmp(key, "weather_sound_vol")) g_Settings.weather_sound_vol = (float)atof(val);
            else if (!strcmp(key, "weather_sound_muffle")) g_Settings.weather_sound_muffle = (atoi(val) != 0);
            else if (!strcmp(key, "weather_dynamic")) g_Settings.weather_dynamic = (atoi(val) != 0);
            else if (!strcmp(key, "weather_dyn_speed")) g_Settings.weather_dyn_speed = (float)atof(val);
            else if (!strcmp(key, "weather_dyn_b0")) g_Settings.weather_dyn_b[0] = (float)atof(val);
            else if (!strcmp(key, "weather_dyn_b1")) g_Settings.weather_dyn_b[1] = (float)atof(val);
            else if (!strcmp(key, "weather_dyn_b2")) g_Settings.weather_dyn_b[2] = (float)atof(val);
            else if (!strcmp(key, "weather_dyn_b3")) g_Settings.weather_dyn_b[3] = (float)atof(val);
            else if (!strcmp(key, "weather_dyn_b4")) g_Settings.weather_dyn_b[4] = (float)atof(val);
        }
    }

    fclose(fp);
}
