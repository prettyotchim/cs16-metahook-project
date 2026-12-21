#pragma once

#include <stdint.h>
#include <stdbool.h>

// Color Grading Preset Enum
enum ColorGradingPreset
{
    PRESET_CUSTOM = 0,
    PRESET_CS2_CLEAN,
    PRESET_CYBERPUNK,
    PRESET_NOIR,
    PRESET_SUNSET,
    PRESET_DEEP_NIGHT,
    PRESET_ASPHALT_DARK,
    PRESET_SYNTHWAVE80S,
    PRESET_COUNT
};

// Chrome Material Styles
enum ChromeStyle
{
    CHROME_POLISHED_SILVER = 0,
    CHROME_GOLD,
    CHROME_CYBER_BRONZE,
    CHROME_TITANIUM_BLUE,
    CHROME_LIQUID_MERCURY,
    CHROME_TOXIC_EMERALD,
    CHROME_CUSTOM,
    CHROME_STYLE_COUNT
};

// Backend Engine Enum
enum BackendMode
{
    BACKEND_GPU_SHADER = 0,   // GPU Shader Pipeline (Rich Visuals, Tonemapping & Glow) - Default
    BACKEND_AUTO,             // Auto Selection (Smart HW/Shader)
    BACKEND_HARDWARE_RAMP,    // Hardware Fast Ramp only (0 ms / flat monitor curve)
    BACKEND_COUNT
};

enum RenderScale
{
    SCALE_NATIVE = 0,         // 100% Native Resolution (Full 3K)
    SCALE_BALANCED_1080P,     // Balanced (1080p target - Recommended for 3K/4K, 100 FPS)
    SCALE_PERFORMANCE_HALF,   // Performance (50% Half-Res - 4x fillrate boost)
    SCALE_ULTRA_720P,         // Ultra Performance (720p target - Maximum FPS)
    SCALE_COUNT
};

// Skybox Projection Mode
enum SkyProjectionMode
{
    SKY_PROJ_PANORAMIC_360 = 0, // Panoramic 360 Spherical
    SKY_PROJ_CELESTIAL_DOME,    // Celestial Dome (Overhead zenith stretched to horizon)
    SKY_PROJ_CYLINDRICAL,       // Cylindrical Horizon
    SKY_PROJ_COUNT
};

// Atmospheric Fog Falloff Curve
enum FogCurve
{
    FOG_CURVE_SMOOTH_EXP2 = 0,  // Atmospheric Smooth (Exp2 organic falloff - ultra aesthetic)
    FOG_CURVE_LINEAR,           // Linear Ramp (Classic linear distance)
    FOG_CURVE_EXPONENTIAL,      // Exponential Mist (Deep mist)
    FOG_CURVE_COUNT
};

// Atmospheric Fog Presets
enum FogPreset
{
    FOG_PRESET_CUSTOM = 0,
    FOG_PRESET_CLEAN_MIST,
    FOG_PRESET_SILENT_HILL,
    FOG_PRESET_CYBERPUNK_HAZE,
    FOG_PRESET_SUNSET_DUSK,
    FOG_PRESET_DEEP_MIDNIGHT,
    FOG_PRESET_DUST2_SAND,
    FOG_PRESET_COUNT
};

// Atmospheric Particles Presets
enum ParticlePreset
{
    PARTICLE_PRESET_OFF = 0,
    PARTICLE_PRESET_SUN_DUST,       // Golden Sun Dust / Ambient Pollen
    PARTICLE_PRESET_CYBER_EMBERS,   // Cyberpunk Glowing Neon Sparks / Embers
    PARTICLE_PRESET_SAKURA,         // Falling Sakura Cherry Blossom Petals
    PARTICLE_PRESET_FIREFLIES,      // Deep Night Glowing Fireflies
    PARTICLE_PRESET_SNOW,           // Cinematic Soft Snowfall
    PARTICLE_PRESET_CUSTOM,         // Custom User Configuration
    PARTICLE_PRESET_COUNT
};

// Particle Shape / Style
enum ParticleShape
{
    PARTICLE_SHAPE_AUTO = 0,        // Automatic based on preset
    PARTICLE_SHAPE_GLOW_SPHERE,     // Soft Gaussian Radial Glow (Dust, Fireflies)
    PARTICLE_SHAPE_SPARK_STAR,      // Glowing Star / Cyber Ember
    PARTICLE_SHAPE_SAKURA_PETAL,    // Sakura Blossom Petal
    PARTICLE_SHAPE_SNOWFLAKE,       // Soft Snowflake
    PARTICLE_SHAPE_CUSTOM_PNG,      // Loaded PNG Texture
    PARTICLE_SHAPE_COUNT
};

// World Modulation Settings
struct WorldModSettings
{
    // Master Switch
    bool master_enable;

    // 1. Lighting & Ambience
    bool night_enable;
    float night_darkness;     // 0.0 .. 1.0 (default 0.65)
    float night_tint[3];      // Moonlight ambient color (default 0.22, 0.32, 0.58)
    float night_glow_boost;   // Boost for bright light sources/lamps (0.5 .. 2.5, default 1.4)

    bool sunset_enable;
    float sunset_warmth;      // 0.0 .. 1.0 (default 0.75)
    float sunset_golden[3];   // Highlight tint (default 1.15, 0.75, 0.35)
    float sunset_dusk[3];     // Dusk shadow tint (default 0.38, 0.20, 0.45)

    bool asphalt_enable;
    float asphalt_darkness;   // 0.0 .. 1.0 (default 0.50)
    float asphalt_desat;      // 0.0 .. 1.0 (default 0.85)

    // 2. World Materials
    bool neon_grid_enable;
    float neon_grid_color[4]; // RGBA (default 0.0, 0.95, 1.0, 1.0)
    float neon_grid_spacing;  // Step in map units (16.0 .. 256.0, default 64.0)
    float neon_grid_width;    // Line thickness (0.5 .. 4.0, default 1.2)
    float neon_intensity;     // Glow brightness (0.1 .. 3.0, default 1.2)
    bool neon_exclude_sky;    // Skip drawing over skybox depth (default true)

    bool props_chrome_enable;
    bool chrome_apply_props;      // Boxes, barrels, doors, map props (default true)
    bool chrome_apply_viewmodel;  // Weapon in hand / first-person viewmodel (default false)
    bool chrome_apply_weapons;    // Dropped & carried weapons (default false)
    bool chrome_apply_players;    // Player character models (default false)
    int chrome_style;         // ChromeStyle enum
    float chrome_reflectivity;// 0.0 .. 1.0 (default 0.75)
    float chrome_fresnel;     // 1.0 .. 5.0 (default 2.5)
    float chrome_tint[3];     // Metallic color tint

    // 3. Screen Color Grading
    bool grading_enable;
    int grading_preset;       // ColorGradingPreset enum
    float saturation;         // 0.0 .. 3.0 (default 1.0)
    float contrast;           // 0.5 .. 2.0 (default 1.0)
    float brightness;         // 0.5 .. 2.0 (default 1.0)
    float temperature;        // -1.0 (cool) .. +1.0 (warm) (default 0.0)
    float tint;               // -1.0 (green) .. +1.0 (magenta) (default 0.0)
    float sharpen;            // 0.0 .. 1.0 (default 0.0)

    // 4. Engine & 3K/4K Performance Optimizations
    int backend_mode;         // BackendMode enum (default BACKEND_GPU_SHADER)
    int render_scale;         // RenderScale enum (default SCALE_BALANCED_1080P)
    bool fast_sharpen;        // Fast 2-tap diagonal sharpening for high DPI

    // 5. Camera Motion Blur (Zero-Copy Pipelined)
    bool motion_blur_enable;       // Master toggle for motion blur (default true)
    float motion_blur_strength;    // 10.0 .. 200.0, default 65.0
    float motion_blur_center_focus;// 0.0 .. 100.0, default 50.0
    float motion_blur_deadzone;    // 0.0 .. 60.0, default 18.0
    int motion_blur_samples;       // 6 .. 16, default 8

    // 6. Custom Skybox & Sky Grading Exclusion
    bool sky_exclude_grading;        // Skip lighting & color grading on skybox (preserve pure colors)
    bool custom_sky_enable;          // Master toggle for custom skybox
    char custom_sky_path[512];       // Path to image (.png/.jpg/.bmp/.tga) or animated GIF (.gif)
    int custom_sky_mode;             // SkyProjectionMode enum
    float custom_sky_brightness;     // Brightness multiplier (0.1 .. 3.0, default 1.0)
    float custom_sky_rotation_speed; // Slow celestial spin speed (-5.0 .. +5.0 deg/s, default 0.0)
    float custom_sky_horizon;        // Horizon vertical offset adjustment (-0.5 .. +0.5, default 0.0)
    float custom_sky_anim_speed;     // GIF playback speed multiplier (0.1 .. 3.0, default 1.0)

    // 7. Atmospheric World Fog
    bool fog_enable;                 // Master toggle for atmospheric fog
    int fog_preset;                  // FogPreset enum
    float fog_density;               // 0.0 .. 1.0 (default 0.60)
    float fog_start;                 // Start distance in map units (0.0 .. 4000.0, default 256.0)
    float fog_end;                   // End distance in map units (256.0 .. 8000.0, default 2500.0)
    float fog_color[3];              // Fog color RGB (default 0.65, 0.72, 0.82)
    int fog_curve;                   // FogCurve enum (default FOG_CURVE_SMOOTH_EXP2)
    bool fog_exclude_world;          // Exclude fog from world modulation (prevent night/sunset/asphalt/grading on fog)
    bool fog_exclude_sky;            // Exclude skybox from fog (default false - sky enveloped by fog)
    bool fog_height_enable;          // Height / ground low-lying mist falloff toggle
    float fog_height_start;          // Height start Z in map units (default -200.0)
    float fog_height_end;            // Height end Z in map units (default 400.0)

    // 8. Atmospheric Particles (GPU-Native Zero-CPU)
    bool particle_enable;            // Master toggle for particles
    int particle_preset;             // ParticlePreset enum
    int particle_shape;              // ParticleShape enum
    int particle_count;              // 100 .. 4000 (default 1200)
    float particle_size;             // 2.0 .. 60.0 (default 14.0)
    float particle_speed;            // 0.05 .. 4.0 (default 1.0)
    float particle_wind[3];          // X, Y, Z wind velocity vector
    float particle_turbulence;       // 0.0 .. 3.0 (default 1.0)
    float particle_color[4];         // RGBA color / tint
    float particle_glow;             // Glow intensity boost (0.2 .. 3.0, default 1.2)
    char particle_custom_path[512];  // Custom PNG file path

    // Hotkey & UI Settings
    int menu_key;             // e.g. 'l' (108 in GoldSrc, 0x4C in Win32), 147 (K_INS), 145 (K_F11)
};

extern WorldModSettings g_Settings;

// Settings API
void WorldMod_InitDefaults(void);
void WorldMod_ApplyPreset(int presetIndex);
void WorldMod_ApplyChromePreset(int styleIndex);
void WorldMod_ApplyFogPreset(int presetIndex);
void WorldMod_ApplyParticlePreset(int presetIndex);
void WorldMod_LoadConfig(const char* szFilename);
void WorldMod_SaveConfig(const char* szFilename);

// Utility functions
const char* WorldMod_GetPresetName(int presetIndex);
const char* WorldMod_GetChromeStyleName(int styleIndex);
const char* WorldMod_GetFogCurveName(int curveIndex);
const char* WorldMod_GetFogPresetName(int presetIndex);
const char* WorldMod_GetParticlePresetName(int presetIndex);
const char* WorldMod_GetParticleShapeName(int shapeIndex);
const char* WorldMod_GetBackendModeName(int modeIndex);
const char* WorldMod_GetRenderScaleName(int scaleIndex);
const char* WorldMod_GetSkyProjectionModeName(int modeIndex);


