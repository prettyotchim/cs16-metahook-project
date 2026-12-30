#include "tab_skins.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "model_renderer.h"

#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <float.h>
#include <string>

enum SkinCollectionType
{
    SKIN_COL_VALORANT = 0,
    SKIN_COL_CS2      = 1,
    SKIN_COL_CS16     = 2,
    SKIN_COL_DEFAULT  = 3  // Shown at bottom of every collection tab
};

static bool IsValidSkinCollection(int col)
{
    return (col == SKIN_COL_VALORANT || col == SKIN_COL_CS2 || col == SKIN_COL_CS16);
}

struct CustomSkinItem
{
    const char* name;
    const char* name_en;
    const char* skinId;
    const char* mdlPath;
    const char* paintPath;
    unsigned int paintSlotMask;
    SkinCollectionType collection;
};

enum WeaponGroupType
{
    WEAPON_GROUP_RIFLES  = 0,
    WEAPON_GROUP_PISTOLS = 1,
    WEAPON_GROUP_KNIVES  = 2
};

struct WeaponSkinCategory
{
    const char* categoryName;
    const char* categoryName_en;
    const char* weaponId;
    int skinCount;
    CustomSkinItem skins[160];
    WeaponGroupType group;
};

static const WeaponSkinCategory s_WeaponCategories[] = {
    // Knives
    {
        "Нож", "Knife", "knife", 49,
        {
            // Valorant
            { "Karambit Champions", "Karambit Champions", "champions", "models/custom_skins/knife/champions/v_knife.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Butterfly Knife", "Butterfly Knife", "butterfly2", "models/custom_skins/knife/butterfly2/v_knife.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Katana", "Katana", "katana", "models/custom_skins/knife/katana/v_knife.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Oni Katana", "Oni Katana", "onikatana", "models/custom_skins/knife/onikatana/v_knife.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Anarchia", "Anarchia", "anarchia", "models/custom_skins/knife/anarchia/v_knife.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Xenohunter", "Xenohunter", "xenohunter", "models/custom_skins/knife/xenohunter/v_knife.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            // CS 2
            { "Karambit | Gamma Doppler", "Karambit | Gamma Doppler", "csgo_kara_gamma", "models/custom_skins/knife/csgo_kara_gamma/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "Karambit | Doppler Black Purple", "Karambit | Doppler Black Purple", "csgo_kara_purple", "models/custom_skins/knife/csgo_kara_purple/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "Butterfly | Lore Next Gen", "Butterfly | Lore Next Gen", "csgo_bfly_lore", "models/custom_skins/knife/csgo_bfly_lore/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "M9 Bayonet | Doppler Sapphire", "M9 Bayonet | Doppler Sapphire", "csgo_m9_sapphire", "models/custom_skins/knife/csgo_m9_sapphire/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "M9 Bayonet | King Snake", "M9 Bayonet | King Snake", "csgo_m9_ksnake", "models/custom_skins/knife/csgo_m9_ksnake/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "M9 Bayonet | Classic (CT)", "M9 Bayonet | Classic (CT)", "csgo_m9_ct", "models/custom_skins/knife/csgo_m9_ct/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "M9 Bayonet | Classic (T)", "M9 Bayonet | Classic (T)", "csgo_m9_t", "models/custom_skins/knife/csgo_m9_t/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "M9 Bayonet | Trollface", "M9 Bayonet | Trollface", "csgo_m9_troll", "models/custom_skins/knife/csgo_m9_troll/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "Bayonet | Black Waves", "Bayonet | Black Waves", "csgo_bayonet_bwaves", "models/custom_skins/knife/csgo_bayonet_bwaves/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "Nomad | Fade", "Nomad | Fade", "csgo_nomad_fade", "models/custom_skins/knife/csgo_nomad_fade/v_knife.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "Bayonet | Gamma Doppler Emerald", "Bayonet | Gamma Doppler Emerald", "csgo_bayonet/paints/doppler_emerald", "models/custom_skins/knife/csgo_bayonet/v_knife.mdl", "models/custom_skins/knife/csgo_bayonet/paints/doppler_emerald.bmp", 0x8u, SKIN_COL_CS2 },
            { "Bayonet | Lore", "Bayonet | Lore", "csgo_bayonet/paints/lore", "models/custom_skins/knife/csgo_bayonet/v_knife.mdl", "models/custom_skins/knife/csgo_bayonet/paints/lore.bmp", 0x8u, SKIN_COL_CS2 },
            { "Bayonet | Doppler Sapphire", "Bayonet | Doppler Sapphire", "csgo_bayonet/paints/doppler_sapphire", "models/custom_skins/knife/csgo_bayonet/v_knife.mdl", "models/custom_skins/knife/csgo_bayonet/paints/doppler_sapphire.bmp", 0x8u, SKIN_COL_CS2 },
            { "Butterfly | Crimson Web", "Butterfly | Crimson Web", "csgo_butterfly/paints/crimson_web", "models/custom_skins/knife/csgo_butterfly/v_knife.mdl", "models/custom_skins/knife/csgo_butterfly/paints/crimson_web.bmp", 0x8u, SKIN_COL_CS2 },
            { "Butterfly | Lore", "Butterfly | Lore", "csgo_butterfly/paints/lore", "models/custom_skins/knife/csgo_butterfly/v_knife.mdl", "models/custom_skins/knife/csgo_butterfly/paints/lore.bmp", 0x8u, SKIN_COL_CS2 },
            { "Butterfly | Marble Fade", "Butterfly | Marble Fade", "csgo_butterfly/paints/marble_fade", "models/custom_skins/knife/csgo_butterfly/v_knife.mdl", "models/custom_skins/knife/csgo_butterfly/paints/marble_fade.bmp", 0x8u, SKIN_COL_CS2 },
            { "Butterfly | Doppler Ruby", "Butterfly | Doppler Ruby", "csgo_butterfly/paints/doppler_ruby", "models/custom_skins/knife/csgo_butterfly/v_knife.mdl", "models/custom_skins/knife/csgo_butterfly/paints/doppler_ruby.bmp", 0x8u, SKIN_COL_CS2 },
            { "Butterfly | Doppler Sapphire", "Butterfly | Doppler Sapphire", "csgo_butterfly/paints/doppler_sapphire", "models/custom_skins/knife/csgo_butterfly/v_knife.mdl", "models/custom_skins/knife/csgo_butterfly/paints/doppler_sapphire.bmp", 0x8u, SKIN_COL_CS2 },
            { "Butterfly | Fade", "Butterfly | Fade", "csgo_butterfly/paints/fade", "models/custom_skins/knife/csgo_butterfly/v_knife.mdl", "models/custom_skins/knife/csgo_butterfly/paints/fade.bmp", 0x8u, SKIN_COL_CS2 },
            { "Butterfly | Gamma Doppler", "Butterfly | Gamma Doppler", "csgo_butterfly/paints/gamma_doppler", "models/custom_skins/knife/csgo_butterfly/v_knife.mdl", "models/custom_skins/knife/csgo_butterfly/paints/gamma_doppler.bmp", 0x8u, SKIN_COL_CS2 },
            { "Flip | Doppler Phase 4", "Flip | Doppler Phase 4", "csgo_flip/paints/doppler_p4", "models/custom_skins/knife/csgo_flip/v_knife.mdl", "models/custom_skins/knife/csgo_flip/paints/doppler_p4.bmp", 0x8u, SKIN_COL_CS2 },
            { "Flip | Doppler Ruby", "Flip | Doppler Ruby", "csgo_flip/paints/ruby", "models/custom_skins/knife/csgo_flip/v_knife.mdl", "models/custom_skins/knife/csgo_flip/paints/ruby.bmp", 0x8u, SKIN_COL_CS2 },
            { "Karambit | Autotronic", "Karambit | Autotronic", "csgo_karambit/paints/autotronic", "models/custom_skins/knife/csgo_karambit/v_knife.mdl", "models/custom_skins/knife/csgo_karambit/paints/autotronic.bmp", 0x8u, SKIN_COL_CS2 },
            { "Karambit | Crimson Web", "Karambit | Crimson Web", "csgo_karambit/paints/crimson_web", "models/custom_skins/knife/csgo_karambit/v_knife.mdl", "models/custom_skins/knife/csgo_karambit/paints/crimson_web.bmp", 0x8u, SKIN_COL_CS2 },
            { "Karambit | Gamma Doppler (v21)", "Karambit | Gamma Doppler (v21)", "csgo_karambit/paints/gamma_doppler", "models/custom_skins/knife/csgo_karambit/v_knife.mdl", "models/custom_skins/knife/csgo_karambit/paints/gamma_doppler.bmp", 0x8u, SKIN_COL_CS2 },
            { "Karambit | Lore", "Karambit | Lore", "csgo_karambit/paints/lore", "models/custom_skins/knife/csgo_karambit/v_knife.mdl", "models/custom_skins/knife/csgo_karambit/paints/lore.bmp", 0x8u, SKIN_COL_CS2 },
            { "Karambit | Marble Fade", "Karambit | Marble Fade", "csgo_karambit/paints/marble_fade", "models/custom_skins/knife/csgo_karambit/v_knife.mdl", "models/custom_skins/knife/csgo_karambit/paints/marble_fade.bmp", 0x8u, SKIN_COL_CS2 },
            { "Karambit | Doppler Ruby", "Karambit | Doppler Ruby", "csgo_karambit/paints/ruby", "models/custom_skins/knife/csgo_karambit/v_knife.mdl", "models/custom_skins/knife/csgo_karambit/paints/ruby.bmp", 0x8u, SKIN_COL_CS2 },
            { "Karambit | Doppler Sapphire", "Karambit | Doppler Sapphire", "csgo_karambit/paints/sapphire", "models/custom_skins/knife/csgo_karambit/v_knife.mdl", "models/custom_skins/knife/csgo_karambit/paints/sapphire.bmp", 0x8u, SKIN_COL_CS2 },
            { "M9 Bayonet | Doppler Sapphire (v21)", "M9 Bayonet | Doppler Sapphire (v21)", "csgo_m9/paints/doppler_sapphire", "models/custom_skins/knife/csgo_m9/v_knife.mdl", "models/custom_skins/knife/csgo_m9/paints/doppler_sapphire.bmp", 0x8u, SKIN_COL_CS2 },
            { "M9 Bayonet | Gamma Emerald", "M9 Bayonet | Gamma Emerald", "csgo_m9/paints/gamma_emerald", "models/custom_skins/knife/csgo_m9/v_knife.mdl", "models/custom_skins/knife/csgo_m9/paints/gamma_emerald.bmp", 0x8u, SKIN_COL_CS2 },
            { "M9 Bayonet | Gamma Ruby (v21)", "M9 Bayonet | Gamma Ruby (v21)", "csgo_m9/paints/gamma_ruby", "models/custom_skins/knife/csgo_m9/v_knife.mdl", "models/custom_skins/knife/csgo_m9/paints/gamma_ruby.bmp", 0x8u, SKIN_COL_CS2 },
            { "M9 Bayonet | Lore", "M9 Bayonet | Lore", "csgo_m9/paints/lore", "models/custom_skins/knife/csgo_m9/v_knife.mdl", "models/custom_skins/knife/csgo_m9/paints/lore.bmp", 0x8u, SKIN_COL_CS2 },
            { "Skeleton | Crimson Web", "Skeleton | Crimson Web", "csgo_skeleton/paints/crimson_web", "models/custom_skins/knife/csgo_skeleton/v_knife.mdl", "models/custom_skins/knife/csgo_skeleton/paints/crimson_web.bmp", 0x4u, SKIN_COL_CS2 },
            { "Skeleton | Fade", "Skeleton | Fade", "csgo_skeleton/paints/fade", "models/custom_skins/knife/csgo_skeleton/v_knife.mdl", "models/custom_skins/knife/csgo_skeleton/paints/fade.bmp", 0x4u, SKIN_COL_CS2 },
            { "Stiletto | Doppler Ruby", "Stiletto | Doppler Ruby", "csgo_stiletto/paints/doppler_ruby", "models/custom_skins/knife/csgo_stiletto/v_knife.mdl", "models/custom_skins/knife/csgo_stiletto/paints/doppler_ruby.bmp", 0x8u, SKIN_COL_CS2 },
            { "Stiletto | Doppler Sapphire", "Stiletto | Doppler Sapphire", "csgo_stiletto/paints/doppler_sapphire", "models/custom_skins/knife/csgo_stiletto/v_knife.mdl", "models/custom_skins/knife/csgo_stiletto/paints/doppler_sapphire.bmp", 0x8u, SKIN_COL_CS2 },
            { "Stiletto | Ultraviolet", "Stiletto | Ultraviolet", "csgo_stiletto/paints/ultraviolet", "models/custom_skins/knife/csgo_stiletto/v_knife.mdl", "models/custom_skins/knife/csgo_stiletto/paints/ultraviolet.bmp", 0x8u, SKIN_COL_CS2 },
            // CS 1.6
            { "M9 Bayonet | Ruby", "M9 Bayonet | Ruby", "csgo_m9_ruby", "models/custom_skins/knife/csgo_m9_ruby/v_knife.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "M9 Bayonet | Deathwish", "M9 Bayonet | Deathwish", "cs16_deathwish", "models/custom_skins/knife/cs16_deathwish/v_knife.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "Butterfly | Purple Pack", "Butterfly | Purple Pack", "cs16_bfly_purple", "models/custom_skins/knife/cs16_bfly_purple/v_knife.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "Kuronami | Faded Thoughts", "Kuronami | Faded Thoughts", "cs16_faded_thoughts", "models/custom_skins/knife/cs16_faded_thoughts/v_knife.mdl", nullptr, 0u, SKIN_COL_CS16 },
            // Default
            { "Default Knife", "Default Knife", "default", "models/v_knife.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_KNIVES
    },
            // Rifles / Snipers / Shotguns
    {
        "AK-47", "AK-47", "ak47", 28,
        {
            // Valorant
            { "Gaia Vandal («Древо жизни»)", "Gaia Vandal (Tree of Life)", "gaia", "models/custom_skins/ak47/gaia/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "RGX 11z Pro Blue (Синий)", "RGX 11z Pro Blue", "rgx/variant/blue", "models/custom_skins/ak47/rgx/variant/blue/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "RGX 11z Pro Green (Зеленый)", "RGX 11z Pro Green", "rgx/variant/green", "models/custom_skins/ak47/rgx/variant/green/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "RGX 11z Pro Red (Красный)", "RGX 11z Pro Red", "rgx/variant/red", "models/custom_skins/ak47/rgx/variant/red/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "RGX 11z Pro Yellow (Желтый)", "RGX 11z Pro Yellow", "rgx/variant/yellow", "models/custom_skins/ak47/rgx/variant/yellow/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Primordium Vandal (Стандарт)", "Primordium Vandal (Default)", "primordium", "models/custom_skins/ak47/primordium/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Primordium Cobalt (Синий)", "Primordium Cobalt (Blue)", "primordium/variant/cobalt", "models/custom_skins/ak47/primordium/variant/cobalt/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Primordium Gold (Золотой)", "Primordium Gold", "primordium/variant/gold", "models/custom_skins/ak47/primordium/variant/gold/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Primordium Venom (Ядовитый)", "Primordium Venom", "primordium/variant/venom", "models/custom_skins/ak47/primordium/variant/venom/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Dragon", "Dragon", "dragon", "models/custom_skins/ak47/dragon/v_ak47.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            // CS 2
            { "AK-47 | Gold Arabesque", "AK-47 | Gold Arabesque", "csgo_v21/paints/gold_arabesque", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/gold_arabesque.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Asiimov", "AK-47 | Asiimov", "csgo_v21/paints/asiimov", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/asiimov.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Bloodsport", "AK-47 | Bloodsport", "csgo_v21/paints/bloodsport", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/bloodsport.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | The Empress", "AK-47 | The Empress", "csgo_v21/paints/empress", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/empress.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Fire Serpent", "AK-47 | Fire Serpent", "csgo_v21/paints/fire_serpent", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/fire_serpent.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Frontside Misty", "AK-47 | Frontside Misty", "csgo_v21/paints/frontside_misty", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/frontside_misty.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Ice Coaled", "AK-47 | Ice Coaled", "csgo_v21/paints/ice_coaled", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/ice_coaled.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Legion of Anubis", "AK-47 | Legion of Anubis", "csgo_v21/paints/legion_anubis", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/legion_anubis.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Nightwish", "AK-47 | Nightwish", "csgo_v21/paints/nightwish", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/nightwish.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Redline", "AK-47 | Redline", "csgo_v21/paints/redline", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/redline.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Neon Rider", "AK-47 | Neon Rider", "csgo_v21/paints/neon_rider", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/neon_rider.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Vulcan", "AK-47 | Vulcan", "csgo_v21/paints/vulcan", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/vulcan.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Wild Lotus", "AK-47 | Wild Lotus", "csgo_v21/paints/wild_lotus", "models/custom_skins/ak47/csgo_v21/v_ak47.mdl", "models/custom_skins/ak47/csgo_v21/paints/wild_lotus.bmp", 0x4u, SKIN_COL_CS2 },
            { "AK-47 | Inheritance", "AK-47 | Inheritance", "csgo_inheritance", "models/custom_skins/ak47/csgo_inheritance/v_ak47.mdl", nullptr, 0u, SKIN_COL_CS2 },
            // CS 1.6
            { "AK-47 | Point Disarray", "AK-47 | Point Disarray", "csgo_point_disarray", "models/custom_skins/ak47/csgo_point_disarray/v_ak47.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "AK-47 | Silver Dragon (CF)", "AK-47 | Silver Dragon (CF)", "csgo_silver_dragon", "models/custom_skins/ak47/csgo_silver_dragon/v_ak47.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "AK-47 | Deathwish", "AK-47 | Deathwish", "cs16_deathwish", "models/custom_skins/ak47/cs16_deathwish/v_ak47.mdl", nullptr, 0u, SKIN_COL_CS16 },
            // Default
            { "Дефолтный AK-47", "Default AK-47", "default", "models/v_ak47.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_RIFLES
    },
            {
        "M4A1", "M4A1", "m4a1", 24,
        {
            // Valorant
            { "Reaver Default (Жнец Стандарт)", "Reaver Default", "reaver/variant/default", "models/custom_skins/m4a1/reaver/variant/default/v_m4a1.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Reaver Black (Жнец Тёмный)", "Reaver Black", "reaver/variant/black", "models/custom_skins/m4a1/reaver/variant/black/v_m4a1.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Reaver Red (Жнец Красный)", "Reaver Red", "reaver/variant/red", "models/custom_skins/m4a1/reaver/variant/red/v_m4a1.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Reaver White (Жнец Белый)", "Reaver White", "reaver/variant/white", "models/custom_skins/m4a1/reaver/variant/white/v_m4a1.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            // CS 2
            { "M4A4 | Dragon King", "M4A4 | Dragon King", "csgo_dragon_king", "models/custom_skins/m4a1/csgo_dragon_king/v_m4a1.mdl", nullptr, 0u, SKIN_COL_CS2 },
            { "M4A1-S | Blue Phosphor (v21)", "M4A1-S | Blue Phosphor (v21)", "csgo_m4a1s/paints/blue_phosphor", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/blue_phosphor.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Cyrex", "M4A1-S | Cyrex", "csgo_m4a1s/paints/cyrex", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/cyrex.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Decimator", "M4A1-S | Decimator", "csgo_m4a1s/paints/decimator", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/decimator.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Emphorosaur-S", "M4A1-S | Emphorosaur-S", "csgo_m4a1s/paints/emphorosaur_s", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/emphorosaur_s.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Hot Rod", "M4A1-S | Hot Rod", "csgo_m4a1s/paints/hot_rod", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/hot_rod.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Hyper Beast (v21)", "M4A1-S | Hyper Beast (v21)", "csgo_m4a1s/paints/hyper_beast", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/hyper_beast.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Night Terror", "M4A1-S | Night Terror", "csgo_m4a1s/paints/night_terror", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/night_terror.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Nightmare", "M4A1-S | Nightmare", "csgo_m4a1s/paints/nightmare", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/nightmare.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Printstream", "M4A1-S | Printstream", "csgo_m4a1s/paints/printstream", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/printstream.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Welcome to the Jungle", "M4A1-S | Welcome to the Jungle", "csgo_m4a1s/paints/welcome_jungle", "models/custom_skins/m4a1/csgo_m4a1s/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a1s/paints/welcome_jungle.bmp", 0x1u, SKIN_COL_CS2 },
            { "M4A1-S | Fade", "M4A1-S | Fade", "csgo_m4a4/paints/fade", "models/custom_skins/m4a1/csgo_m4a4/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a4/paints/fade.bmp", 0x4u, SKIN_COL_CS2 },
            { "M4A1-S | Lotus", "M4A1-S | Lotus", "csgo_m4a4/paints/lotus", "models/custom_skins/m4a1/csgo_m4a4/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a4/paints/lotus.bmp", 0x4u, SKIN_COL_CS2 },
            { "M4A1-S | Vaporwave", "M4A1-S | Vaporwave", "csgo_m4a4/paints/vaporwave", "models/custom_skins/m4a1/csgo_m4a4/v_m4a1.mdl", "models/custom_skins/m4a1/csgo_m4a4/paints/vaporwave.bmp", 0x4u, SKIN_COL_CS2 },
            { "M4A4 | Howl", "M4A4 | Howl", "csgo_howl", "models/custom_skins/m4a1/csgo_howl/v_m4a1.mdl", nullptr, 0u, SKIN_COL_CS2 },
            // CS 1.6
            { "M4A1-S | Blue Phosphor", "M4A1-S | Blue Phosphor", "csgo_blue_phosphor", "models/custom_skins/m4a1/csgo_blue_phosphor/v_m4a1.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "M4A1-S | Hyper Beast", "M4A1-S | Hyper Beast", "csgo_hyper_beast", "models/custom_skins/m4a1/csgo_hyper_beast/v_m4a1.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "M4A1 | Deathwish", "M4A1 | Deathwish", "cs16_deathwish", "models/custom_skins/m4a1/cs16_deathwish/v_m4a1.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "M4A1 | Faded Thoughts", "M4A1 | Faded Thoughts", "cs16_faded_thoughts", "models/custom_skins/m4a1/cs16_faded_thoughts/v_m4a1.mdl", nullptr, 0u, SKIN_COL_CS16 },
            // Default
            { "Дефолтный M4A1", "Default M4A1", "default", "models/v_m4a1.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_RIFLES
    },
            {
        "FAMAS", "FAMAS", "famas", 2,
        {
            { "Custom FAMAS", "Custom FAMAS", "custom", "models/custom_skins/famas/custom/v_famas.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Дефолтный FAMAS", "Default FAMAS", "default", "models/v_famas.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_RIFLES
    },
            {
        "Scout", "Scout", "scout", 2,
        {
            { "Custom Scout", "Custom Scout", "custom", "models/custom_skins/scout/custom/v_scout.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Дефолтный Scout", "Default Scout", "default", "models/v_scout.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_RIFLES
    },
            {
        "AWP", "AWP", "awp", 14,
        {
            // CS 2
            { "AWP | Asiimov", "AWP | Asiimov", "csgo_v21/paints/asiimov", "models/custom_skins/awp/csgo_v21/v_awp.mdl", "models/custom_skins/awp/csgo_v21/paints/asiimov.bmp", 0x4u, SKIN_COL_CS2 },
            { "AWP | Containment Breach", "AWP | Containment Breach", "csgo_v21/paints/containment_breach", "models/custom_skins/awp/csgo_v21/v_awp.mdl", "models/custom_skins/awp/csgo_v21/paints/containment_breach.bmp", 0x4u, SKIN_COL_CS2 },
            { "AWP | Dragon Lore", "AWP | Dragon Lore", "csgo_v21/paints/dragon_lore", "models/custom_skins/awp/csgo_v21/v_awp.mdl", "models/custom_skins/awp/csgo_v21/paints/dragon_lore.bmp", 0x4u, SKIN_COL_CS2 },
            { "AWP | Fade", "AWP | Fade", "csgo_v21/paints/fade", "models/custom_skins/awp/csgo_v21/v_awp.mdl", "models/custom_skins/awp/csgo_v21/paints/fade.bmp", 0x4u, SKIN_COL_CS2 },
            { "AWP | Hyper Beast", "AWP | Hyper Beast", "csgo_v21/paints/hyper_beast", "models/custom_skins/awp/csgo_v21/v_awp.mdl", "models/custom_skins/awp/csgo_v21/paints/hyper_beast.bmp", 0x4u, SKIN_COL_CS2 },
            { "AWP | The Prince", "AWP | The Prince", "csgo_v21/paints/the_prince", "models/custom_skins/awp/csgo_v21/v_awp.mdl", "models/custom_skins/awp/csgo_v21/paints/the_prince.bmp", 0x4u, SKIN_COL_CS2 },
            { "AWP | Wildfire", "AWP | Wildfire", "csgo_v21/paints/wildfire", "models/custom_skins/awp/csgo_v21/v_awp.mdl", "models/custom_skins/awp/csgo_v21/paints/wildfire.bmp", 0x4u, SKIN_COL_CS2 },
            // CS 1.6
            { "AWP | Shore Girl", "AWP | Shore Girl", "csgo_shore_girl", "models/custom_skins/awp/csgo_shore_girl/v_awp.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "AWP | Witchblades", "AWP | Witchblades", "csgo_witchblades", "models/custom_skins/awp/csgo_witchblades/v_awp.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "AWP | Grave House", "AWP | Grave House", "csgo_grave_house", "models/custom_skins/awp/csgo_grave_house/v_awp.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "AWP | Slaughter House", "AWP | Slaughter House", "csgo_slaughter_house", "models/custom_skins/awp/csgo_slaughter_house/v_awp.mdl", nullptr, 0u, SKIN_COL_CS16 },
            { "AWP | Deathwish", "AWP | Deathwish", "cs16_deathwish", "models/custom_skins/awp/cs16_deathwish/v_awp.mdl", nullptr, 0u, SKIN_COL_CS16 },
            // Valorant
            { "Custom AWP", "Custom AWP", "custom", "models/custom_skins/awp/custom/v_awp.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            // Default
            { "Дефолтный AWP", "Default AWP", "default", "models/v_awp.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_RIFLES
    },
            {
        "M3 Super90", "M3 Super90", "m3", 2,
        {
            { "Bucky", "Bucky", "bucky", "models/custom_skins/m3/bucky/v_m3.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Дефолтный M3 Super90", "Default M3 Super90", "default", "models/v_m3.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_RIFLES
    },
            // Pistols
    {
        "Desert Eagle", "Desert Eagle", "deagle", 10,
        {
            // CS 2
            { "Deagle | Blaze", "Deagle | Blaze", "csgo_v21/paints/blaze", "models/custom_skins/deagle/csgo_v21/v_deagle.mdl", "models/custom_skins/deagle/csgo_v21/paints/blaze.bmp", 0x8u, SKIN_COL_CS2 },
            { "Deagle | Code Red", "Deagle | Code Red", "csgo_v21/paints/code_red", "models/custom_skins/deagle/csgo_v21/v_deagle.mdl", "models/custom_skins/deagle/csgo_v21/paints/code_red.bmp", 0x8u, SKIN_COL_CS2 },
            { "Deagle | Conspiracy", "Deagle | Conspiracy", "csgo_v21/paints/conspiracy", "models/custom_skins/deagle/csgo_v21/v_deagle.mdl", "models/custom_skins/deagle/csgo_v21/paints/conspiracy.bmp", 0x8u, SKIN_COL_CS2 },
            { "Deagle | Emerald Jormungandr", "Deagle | Emerald Jormungandr", "csgo_v21/paints/emerald", "models/custom_skins/deagle/csgo_v21/v_deagle.mdl", "models/custom_skins/deagle/csgo_v21/paints/emerald.bmp", 0x8u, SKIN_COL_CS2 },
            { "Deagle | Fennec Fox", "Deagle | Fennec Fox", "csgo_v21/paints/fennec_fox", "models/custom_skins/deagle/csgo_v21/v_deagle.mdl", "models/custom_skins/deagle/csgo_v21/paints/fennec_fox.bmp", 0x8u, SKIN_COL_CS2 },
            { "Deagle | Ocean Drive", "Deagle | Ocean Drive", "csgo_v21/paints/ocean_drive", "models/custom_skins/deagle/csgo_v21/v_deagle.mdl", "models/custom_skins/deagle/csgo_v21/paints/ocean_drive.bmp", 0x8u, SKIN_COL_CS2 },
            { "Deagle | Printstream", "Deagle | Printstream", "csgo_v21/paints/printstream", "models/custom_skins/deagle/csgo_v21/v_deagle.mdl", "models/custom_skins/deagle/csgo_v21/paints/printstream.bmp", 0x8u, SKIN_COL_CS2 },
            // CS 1.6
            { "Deagle | Deathwish", "Deagle | Deathwish", "cs16_deathwish", "models/custom_skins/deagle/cs16_deathwish/v_deagle.mdl", nullptr, 0u, SKIN_COL_CS16 },
            // Valorant
            { "Custom Desert Eagle", "Custom Desert Eagle", "custom", "models/custom_skins/deagle/custom/v_deagle.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            // Default
            { "Дефолтный Desert Eagle", "Default Desert Eagle", "default", "models/v_deagle.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_PISTOLS
    },
            {
        "USP", "USP", "usp", 11,
        {
            // CS 2
            { "USP-S | Black Lotus", "USP-S | Black Lotus", "csgo_v21/paints/black_lotus", "models/custom_skins/usp/csgo_v21/v_usp.mdl", "models/custom_skins/usp/csgo_v21/paints/black_lotus.bmp", 0x8u, SKIN_COL_CS2 },
            { "USP-S | Cortex", "USP-S | Cortex", "csgo_v21/paints/cortex", "models/custom_skins/usp/csgo_v21/v_usp.mdl", "models/custom_skins/usp/csgo_v21/paints/cortex.bmp", 0x8u, SKIN_COL_CS2 },
            { "USP-S | Kill Confirmed", "USP-S | Kill Confirmed", "csgo_v21/paints/kill_confirmed", "models/custom_skins/usp/csgo_v21/v_usp.mdl", "models/custom_skins/usp/csgo_v21/paints/kill_confirmed.bmp", 0x8u, SKIN_COL_CS2 },
            { "USP-S | Monster Mashup", "USP-S | Monster Mashup", "csgo_v21/paints/monster_mashup", "models/custom_skins/usp/csgo_v21/v_usp.mdl", "models/custom_skins/usp/csgo_v21/paints/monster_mashup.bmp", 0x8u, SKIN_COL_CS2 },
            { "USP-S | Printstream", "USP-S | Printstream", "csgo_v21/paints/printstream", "models/custom_skins/usp/csgo_v21/v_usp.mdl", "models/custom_skins/usp/csgo_v21/paints/printstream.bmp", 0x8u, SKIN_COL_CS2 },
            { "USP-S | The Traitor", "USP-S | The Traitor", "csgo_v21/paints/the_traitor", "models/custom_skins/usp/csgo_v21/v_usp.mdl", "models/custom_skins/usp/csgo_v21/paints/the_traitor.bmp", 0x8u, SKIN_COL_CS2 },
            { "USP-S | Torque", "USP-S | Torque", "csgo_v21/paints/torque", "models/custom_skins/usp/csgo_v21/v_usp.mdl", "models/custom_skins/usp/csgo_v21/paints/torque.bmp", 0x8u, SKIN_COL_CS2 },
            // CS 1.6
            { "USP | Deathwish", "USP | Deathwish", "cs16_deathwish", "models/custom_skins/usp/cs16_deathwish/v_usp.mdl", nullptr, 0u, SKIN_COL_CS16 },
            // Valorant
            { "Reaver Ghost (Жнец)", "Reaver Ghost", "reaver", "models/custom_skins/usp/reaver/v_usp.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            { "Custom USP", "Custom USP", "custom", "models/custom_skins/usp/custom/v_usp.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            // Default
            { "Дефолтный USP", "Default USP", "default", "models/v_usp.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_PISTOLS
    },
            {
        "Glock-18", "Glock-18", "glock18", 9,
        {
            // CS 2
            { "Glock-18 | Fade", "Glock-18 | Fade", "csgo_v21/paints/fade", "models/custom_skins/glock18/csgo_v21/v_glock18.mdl", "models/custom_skins/glock18/csgo_v21/paints/fade.bmp", 0x8u, SKIN_COL_CS2 },
            { "Glock-18 | Gamma Doppler", "Glock-18 | Gamma Doppler", "csgo_v21/paints/gamma_doppler", "models/custom_skins/glock18/csgo_v21/v_glock18.mdl", "models/custom_skins/glock18/csgo_v21/paints/gamma_doppler.bmp", 0x8u, SKIN_COL_CS2 },
            { "Glock-18 | Neo-Noir", "Glock-18 | Neo-Noir", "csgo_v21/paints/neo_noir", "models/custom_skins/glock18/csgo_v21/v_glock18.mdl", "models/custom_skins/glock18/csgo_v21/paints/neo_noir.bmp", 0x8u, SKIN_COL_CS2 },
            { "Glock-18 | Nuclear Garden", "Glock-18 | Nuclear Garden", "csgo_v21/paints/nuclear_garden", "models/custom_skins/glock18/csgo_v21/v_glock18.mdl", "models/custom_skins/glock18/csgo_v21/paints/nuclear_garden.bmp", 0x8u, SKIN_COL_CS2 },
            { "Glock-18 | Synth Leaf", "Glock-18 | Synth Leaf", "csgo_v21/paints/synth_leaf", "models/custom_skins/glock18/csgo_v21/v_glock18.mdl", "models/custom_skins/glock18/csgo_v21/paints/synth_leaf.bmp", 0x8u, SKIN_COL_CS2 },
            { "Glock-18 | Vogue", "Glock-18 | Vogue", "csgo_v21/paints/vogue", "models/custom_skins/glock18/csgo_v21/v_glock18.mdl", "models/custom_skins/glock18/csgo_v21/paints/vogue.bmp", 0x8u, SKIN_COL_CS2 },
            { "Glock-18 | Wasteland Rebel", "Glock-18 | Wasteland Rebel", "csgo_v21/paints/wasteland_rebel", "models/custom_skins/glock18/csgo_v21/v_glock18.mdl", "models/custom_skins/glock18/csgo_v21/paints/wasteland_rebel.bmp", 0x8u, SKIN_COL_CS2 },
            // Valorant
            { "Custom Glock-18", "Custom Glock-18", "custom", "models/custom_skins/glock18/custom/v_glock18.mdl", nullptr, 0u, SKIN_COL_VALORANT },
            // Default
            { "Дефолтный Glock-18", "Default Glock-18", "default", "models/v_glock18.mdl", nullptr, 0u, SKIN_COL_DEFAULT }
        },
        WEAPON_GROUP_PISTOLS
    }
};
static const int s_NumWeaponCategories = (int)(sizeof(s_WeaponCategories) / sizeof(s_WeaponCategories[0]));

static float s_flModelYaw = 0.0f;
static float s_flModelPitch = 0.0f;
static float s_flModelZoom = 1.0f;
static bool  s_bViewportHovered = false;
static char  s_szSkinSearch[64] = "";

enum KnifeTypeId
{
    KNIFE_TYPE_ALL        = 0,
    KNIFE_TYPE_KARAMBIT   = 1,
    KNIFE_TYPE_BUTTERFLY  = 2,
    KNIFE_TYPE_M9_BAYONET = 3,
    KNIFE_TYPE_BAYONET    = 4,
    KNIFE_TYPE_FLIP       = 5,
    KNIFE_TYPE_STILETTO   = 6,
    KNIFE_TYPE_SKELETON   = 7,
    KNIFE_TYPE_NOMAD      = 8,
    KNIFE_TYPE_KATANA     = 9,
    KNIFE_TYPE_XENOHUNTER = 10,
    KNIFE_TYPE_COUNT      = 11
};

struct KnifeTypeDef
{
    KnifeTypeId id;
    const char* nameRu;
    const char* nameEn;
    const char* iconKey;
};

static const KnifeTypeDef s_KnifeTypes[KNIFE_TYPE_COUNT] = {
    { KNIFE_TYPE_ALL,        "Все ножи",   "All Knives", nullptr      },
    { KNIFE_TYPE_KARAMBIT,   "Karambit",   "Karambit",   "karambit"   },
    { KNIFE_TYPE_BUTTERFLY,  "Butterfly",  "Butterfly",  "butterfly"  },
    { KNIFE_TYPE_M9_BAYONET, "M9 Bayonet", "M9 Bayonet", "m9_bayonet" },
    { KNIFE_TYPE_BAYONET,    "Bayonet",    "Bayonet",    "bayonet"    },
    { KNIFE_TYPE_FLIP,       "Flip",       "Flip",       "flip"       },
    { KNIFE_TYPE_STILETTO,   "Stiletto",   "Stiletto",   "stiletto"   },
    { KNIFE_TYPE_SKELETON,   "Skeleton",   "Skeleton",   "skeleton"   },
    { KNIFE_TYPE_NOMAD,      "Nomad",      "Nomad",      "nomad"      },
    { KNIFE_TYPE_KATANA,     "Katana",     "Katana",     "katana"     },
    { KNIFE_TYPE_XENOHUNTER, "Xenohunter", "Xenohunter", "xenohunter" }
};

static int s_SelectedKnifeType = KNIFE_TYPE_ALL;

static KnifeTypeId GetKnifeTypeForSkin(const CustomSkinItem& item)
{
    if (item.collection == SKIN_COL_DEFAULT || !item.skinId || !item.skinId[0])
        return KNIFE_TYPE_ALL;
    const char* id = item.skinId;
    if (strncmp(id, "csgo_kara", 9) == 0 || strcmp(id, "champions") == 0)
        return KNIFE_TYPE_KARAMBIT;
    if (strncmp(id, "csgo_bfly", 9) == 0 || strncmp(id, "csgo_butterfly", 14) == 0 || strncmp(id, "butterfly", 9) == 0 || strncmp(id, "cs16_bfly", 9) == 0)
        return KNIFE_TYPE_BUTTERFLY;
    if (strncmp(id, "csgo_m9", 7) == 0 || strcmp(id, "cs16_deathwish") == 0)
        return KNIFE_TYPE_M9_BAYONET;
    if (strncmp(id, "csgo_bayonet", 12) == 0)
        return KNIFE_TYPE_BAYONET;
    if (strncmp(id, "csgo_flip", 9) == 0)
        return KNIFE_TYPE_FLIP;
    if (strncmp(id, "csgo_stiletto", 13) == 0)
        return KNIFE_TYPE_STILETTO;
    if (strncmp(id, "csgo_skeleton", 13) == 0)
        return KNIFE_TYPE_SKELETON;
    if (strncmp(id, "csgo_nomad", 10) == 0)
        return KNIFE_TYPE_NOMAD;
    if (strcmp(id, "katana") == 0 || strcmp(id, "onikatana") == 0 || strcmp(id, "anarchia") == 0)
        return KNIFE_TYPE_KATANA;
    if (strcmp(id, "xenohunter") == 0)
        return KNIFE_TYPE_XENOHUNTER;
    return KNIFE_TYPE_ALL;
}

static bool MatchesKnifeType(const CustomSkinItem& item, int knifeType)
{
    if (knifeType == KNIFE_TYPE_ALL)
        return true;
    if (item.collection == SKIN_COL_DEFAULT)
        return false;
    return (int)GetKnifeTypeForSkin(item) == knifeType;
}

static int FindEquippedKnifeType(const WeaponSkinCategory& cat, const char* equippedId)
{
    if (!equippedId || !equippedId[0] || strcmp(equippedId, "default") == 0)
        return KNIFE_TYPE_ALL;
    for (int i = 0; i < cat.skinCount; ++i)
    {
        if (strcmp(cat.skins[i].skinId, equippedId) == 0)
            return (int)GetKnifeTypeForSkin(cat.skins[i]);
    }
    return KNIFE_TYPE_ALL;
}

static int CountKnifeSkinsByType(const WeaponSkinCategory& cat, int knifeType, int colFilter, bool poolOnly)
{
    int count = 0;
    for (int i = 0; i < cat.skinCount; ++i)
    {
        const CustomSkinItem& item = cat.skins[i];
        if (item.collection == SKIN_COL_DEFAULT)
            continue;
        if (colFilter >= 0 && (int)item.collection != colFilter)
            continue;
        if (!MatchesKnifeType(item, knifeType))
            continue;
        if (poolOnly && !MasterMenu_IsSkinInPool(cat.weaponId, item.skinId))
            continue;
        ++count;
    }
    return count;
}

static void DrawFitTexture(ImDrawList* dl, const TextureInfo& tex, const ImVec2& boxMin, const ImVec2& boxMax, ImU32 tintCol)
{
    if (tex.texId == 0 || tex.width <= 0 || tex.height <= 0)
        return;
    float bw = ImMax(1.0f, boxMax.x - boxMin.x);
    float bh = ImMax(1.0f, boxMax.y - boxMin.y);
    float sx = bw / (float)tex.width;
    float sy = bh / (float)tex.height;
    float s = ImMin(sx, sy);
    float dw = (float)tex.width * s;
    float dh = (float)tex.height * s;
    ImVec2 iMin(boxMin.x + (bw - dw) * 0.5f, boxMin.y + (bh - dh) * 0.5f);
    ImVec2 iMax(iMin.x + dw, iMin.y + dh);
    dl->AddImage((ImTextureID)(intptr_t)tex.texId, iMin, iMax, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), tintCol);
}

static bool MatchesSkinFilter(const CustomSkinItem& item, const char* filter)
{
    if (!filter || !filter[0])
        return true;
    const char* nameRu = item.name ? item.name : "";
    const char* nameEn = item.name_en ? item.name_en : "";
    const char* idStr  = item.skinId ? item.skinId : "";
    auto containsCI = [](const char* hay, const char* needle) -> bool {
        if (!needle[0]) return true;
        size_t nlen = strlen(needle);
        for (const char* p = hay; *p; ++p)
        {
            size_t k = 0;
            while (k < nlen && p[k] && tolower((unsigned char)p[k]) == tolower((unsigned char)needle[k]))
                ++k;
            if (k == nlen) return true;
        }
        return false;
    };
    return containsCI(nameEn, filter) || containsCI(nameRu, filter) || containsCI(idStr, filter);
}

static int CountSkinsInCollection(const WeaponSkinCategory& cat, int col, int knifeTypeFilter = KNIFE_TYPE_ALL)
{
    int count = 0;
    bool applyKnifeFilter = (cat.group == WEAPON_GROUP_KNIVES && knifeTypeFilter != KNIFE_TYPE_ALL);
    for (int i = 0; i < cat.skinCount; ++i)
    {
        if ((int)cat.skins[i].collection != col)
            continue;
        if (applyKnifeFilter && !MatchesKnifeType(cat.skins[i], knifeTypeFilter))
            continue;
        ++count;
    }
    return count;
}

static int FindFirstSkinInCollection(const WeaponSkinCategory& cat, int col, int knifeTypeFilter = KNIFE_TYPE_ALL)
{
    bool applyKnifeFilter = (cat.group == WEAPON_GROUP_KNIVES && knifeTypeFilter != KNIFE_TYPE_ALL);
    for (int i = 0; i < cat.skinCount; ++i)
    {
        if ((int)cat.skins[i].collection != col)
            continue;
        if (applyKnifeFilter && !MatchesKnifeType(cat.skins[i], knifeTypeFilter))
            continue;
        return i;
    }
    for (int i = 0; i < cat.skinCount; ++i)
    {
        if ((int)cat.skins[i].collection == col)
            return i;
    }
    for (int i = 0; i < cat.skinCount; ++i)
    {
        if (cat.skins[i].collection == SKIN_COL_DEFAULT)
            return i;
    }
    return 0;
}

static int FindEquippedCollection(const WeaponSkinCategory& cat, const char* equippedId)
{
    if (!equippedId || !equippedId[0] || strcmp(equippedId, "default") == 0)
        return -1;
    for (int i = 0; i < cat.skinCount; ++i)
    {
        if (strcmp(cat.skins[i].skinId, equippedId) == 0)
        {
            if (IsValidSkinCollection((int)cat.skins[i].collection))
                return (int)cat.skins[i].collection;
            return -1;
        }
    }
    return -1;
}

static int GroupToSlotBit(int group)
{
    if (group == WEAPON_GROUP_RIFLES)  return 1;
    if (group == WEAPON_GROUP_PISTOLS) return 2;
    return 4; // WEAPON_GROUP_KNIVES
}

static bool IsGroupRotating(int group)
{
    int bit = GroupToSlotBit(group);
    bool bDep = g_MasterSettings.auto_deploy_skins && ((g_MasterSettings.skin_rot_deploy_slots & bit) != 0);
    bool bKill = g_MasterSettings.auto_kill_skins && ((g_MasterSettings.skin_rot_kill_slots & bit) != 0);
    return (bDep || bKill);
}

static void EnsureAllPoolsInitialized(void)
{
    for (int w = 0; w < s_NumWeaponCategories; ++w)
    {
        const WeaponSkinCategory& cat = s_WeaponCategories[w];
        if (!MasterMenu_IsSkinPoolConfigured(cat.weaponId))
        {
            const char* customIds[160];
            int customCount = 0;
            for (int i = 0; i < cat.skinCount && customCount < 160; ++i)
            {
                if (cat.skins[i].collection != SKIN_COL_DEFAULT)
                    customIds[customCount++] = cat.skins[i].skinId;
            }
            MasterMenu_InitSkinPool(cat.weaponId, customIds, customCount);
        }
    }
}

static int CountPoolSkinsInCollection(const WeaponSkinCategory& cat, int col, int knifeTypeFilter = KNIFE_TYPE_ALL)
{
    int count = 0;
    bool applyKnifeFilter = (cat.group == WEAPON_GROUP_KNIVES && knifeTypeFilter != KNIFE_TYPE_ALL);
    for (int i = 0; i < cat.skinCount; ++i)
    {
        if ((int)cat.skins[i].collection != col)
            continue;
        if (applyKnifeFilter && !MatchesKnifeType(cat.skins[i], knifeTypeFilter))
            continue;
        if (MasterMenu_IsSkinInPool(cat.weaponId, cat.skins[i].skinId))
            ++count;
    }
    return count;
}

static int CountPoolSkinsForCategory(const WeaponSkinCategory& cat)
{
    int count = 0;
    for (int i = 0; i < cat.skinCount; ++i)
    {
        if (MasterMenu_IsSkinInPool(cat.weaponId, cat.skins[i].skinId))
            ++count;
    }
    return count;
}

static void DrawPoolCheckbox(ImDrawList* dl, const ImVec2& minPos, float boxSize, int state, const ImVec4& accentCol, const TacPalette& p, float scale)
{
    // state: 0 = off, 1 = on (check), 2 = mixed (dash)
    ImVec2 maxPos(minPos.x + boxSize, minPos.y + boxSize);
    float rounding = 3.0f * scale;
    if (state == 1)
    {
        dl->AddRectFilled(minPos, maxPos, ImGui::GetColorU32(accentCol), rounding);
        dl->AddRect(minPos, maxPos, ImGui::GetColorU32(accentCol), rounding, 0, 1.0f);
        ImU32 fgCol = MasterTheme_IsDark() ? IM_COL32(16, 18, 22, 255) : IM_COL32(255, 255, 255, 255);
        ImVec2 a(minPos.x + boxSize * 0.22f, minPos.y + boxSize * 0.52f);
        ImVec2 b(minPos.x + boxSize * 0.43f, minPos.y + boxSize * 0.74f);
        ImVec2 c(minPos.x + boxSize * 0.78f, minPos.y + boxSize * 0.28f);
        dl->AddLine(a, b, fgCol, ImMax(1.5f, 1.8f * scale));
        dl->AddLine(b, c, fgCol, ImMax(1.5f, 1.8f * scale));
    }
    else if (state == 2)
    {
        ImVec4 bg = ImVec4(accentCol.x, accentCol.y, accentCol.z, 0.22f);
        dl->AddRectFilled(minPos, maxPos, ImGui::GetColorU32(bg), rounding);
        dl->AddRect(minPos, maxPos, ImGui::GetColorU32(accentCol), rounding, 0, 1.25f);
        float yMid = (minPos.y + maxPos.y) * 0.5f;
        dl->AddLine(ImVec2(minPos.x + boxSize * 0.24f, yMid),
                    ImVec2(maxPos.x - boxSize * 0.24f, yMid),
                    ImGui::GetColorU32(accentCol), ImMax(1.5f, 1.8f * scale));
    }
    else
    {
        dl->AddRectFilled(minPos, maxPos, ImGui::GetColorU32(p.Well), rounding);
        dl->AddRect(minPos, maxPos, ImGui::GetColorU32(p.BorderInk), rounding, 0, 1.15f);
    }
}

static bool DrawSlotPillsRow(const char* idPrefix, const char* rowLabel, int* pMask, float rowW, float rowH,
                             const TacPalette& p, ImFont* regFont, ImFont* boldFont, float scale)
{
    bool changed = false;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 rowStart = ImGui::GetCursorScreenPos();

    float lblW = 58.0f * scale;
    float gap = 5.0f * scale;
    float pillsAvailW = ImMax(30.0f, rowW - lblW - gap);
    float pillGap = 5.0f * scale;
    float pillW = floorf((pillsAvailW - pillGap * 2.0f) / 3.0f);

    float lblFontSize = ImMin(regFont->FontSize, 12.0f * scale);
    Tac_DrawTruncatedText(dl, regFont, lblFontSize,
                          ImVec2(rowStart.x, rowStart.y + (rowH - lblFontSize) * 0.5f),
                          lblW - 2.0f * scale, ImGui::GetColorU32(p.InkSoft), rowLabel, nullptr);

    const char* slotNames[3] = {
        Loc("Винтовки", "Rifles"),
        Loc("Пистолеты", "Pistols"),
        Loc("Нож", "Knife")
    };
    const int slotBits[3] = { 1, 2, 4 };

    ImGui::PushID(idPrefix);
    for (int i = 0; i < 3; ++i)
    {
        float px = rowStart.x + lblW + gap + (float)i * (pillW + pillGap);
        float pw = (i == 2) ? ImMax(10.0f, (rowStart.x + rowW) - px) : pillW;
        ImVec2 pMin(px, rowStart.y);
        ImVec2 pMax(px + pw, rowStart.y + rowH);

        ImGui::SetCursorScreenPos(pMin);
        ImGui::PushID(i);
        bool clicked = ImGui::InvisibleButton("##slot_pill", ImVec2(pw, rowH));
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();

        bool isOn = ((*pMask) & slotBits[i]) != 0;
        ImVec4 bgCol = isOn ? p.Accent : (hovered ? p.PanelHi : p.Well);
        ImVec4 bdCol = isOn ? p.Accent : (hovered ? p.Accent : p.LineSoft);
        ImVec4 fgCol = isOn ? p.AccentText : (hovered ? p.Ink : p.Muted);

        dl->AddRectFilled(pMin, pMax, ImGui::GetColorU32(bgCol), 3.0f * scale);
        dl->AddRect(pMin, pMax, ImGui::GetColorU32(bdCol), 3.0f * scale, 0, 1.0f);

        ImFont* fnt = isOn ? boldFont : regFont;
        float fSize = ImMin(fnt->FontSize, 11.5f * scale);
        ImVec2 tSz = fnt->CalcTextSizeA(fSize, FLT_MAX, 0.0f, slotNames[i]);
        float tx = pMin.x + ImMax(4.0f * scale, (pw - tSz.x) * 0.5f);
        float ty = pMin.y + (rowH - fSize) * 0.5f;
        Tac_DrawTruncatedText(dl, fnt, fSize, ImVec2(tx, ty), pw - 6.0f * scale, ImGui::GetColorU32(fgCol), slotNames[i], nullptr);

        if (clicked)
        {
            MasterMenu_PlayClickSFX();
            *pMask ^= slotBits[i];
            changed = true;
        }
    }
    ImGui::PopID();

    ImGui::SetCursorScreenPos(ImVec2(rowStart.x, rowStart.y + rowH));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
    return changed;
}

static void EquipWeaponSkin(const char* wpnId, const char* sId)
{
    if (!wpnId || !wpnId[0])
        return;

    const char* safeId = (sId && sId[0]) ? sId : "default";
    char cmd[256];
    if (strcmp(safeId, "default") == 0)
        snprintf(cmd, sizeof(cmd), "amx_set_skin %s default", wpnId);
    else
        snprintf(cmd, sizeof(cmd), "amx_set_skin %s \"%s\"", wpnId, safeId);
    ExecCmd(cmd);

    MasterMenu_SetEquippedSkin(wpnId, safeId);
    MasterMenu_SaveConfig();
}

static void SelectWeaponCategory(int nextCat, int& catIdx, int& skinIdx, int& colIdx)
{
    catIdx = nextCat;
    const WeaponSkinCategory& cat = s_WeaponCategories[catIdx];

    if (cat.group == WEAPON_GROUP_KNIVES)
        s_SelectedKnifeType = KNIFE_TYPE_ALL;

    // If current collection has no skins for this weapon, fall back to the first non-empty collection
    if (CountSkinsInCollection(cat, colIdx) == 0)
    {
        int fallbackCol = SKIN_COL_VALORANT;
        for (int c = 0; c < 3; ++c)
        {
            if (CountSkinsInCollection(cat, c) > 0)
            {
                fallbackCol = c;
                break;
            }
        }
        colIdx = fallbackCol;
    }

    skinIdx = FindFirstSkinInCollection(cat, colIdx);
    g_MasterSettings.selected_skin_cat = catIdx;
    g_MasterSettings.selected_skin_idx = skinIdx;
    g_MasterSettings.selected_skin_collection = colIdx;
    s_szSkinSearch[0] = '\0';
    MasterMenu_MarkDirty(true);
}

void TabSkins_SetGroup(int groupIdx)
{
    if (groupIdx < WEAPON_GROUP_RIFLES || groupIdx > WEAPON_GROUP_KNIVES)
        return;

    int curCat = g_MasterSettings.selected_skin_cat;
    if (curCat >= 0 && curCat < s_NumWeaponCategories && (int)s_WeaponCategories[curCat].group == groupIdx)
        return;

    int colIdx = g_MasterSettings.selected_skin_collection;
    if (!IsValidSkinCollection(colIdx))
        colIdx = SKIN_COL_VALORANT;

    for (int w = 0; w < s_NumWeaponCategories; ++w)
    {
        if ((int)s_WeaponCategories[w].group == groupIdx)
        {
            int nextCat = w;
            int nextSkin = 0;
            SelectWeaponCategory(w, nextCat, nextSkin, colIdx);
            break;
        }
    }
}

void DrawTab_Skins(float scale, bool* pbWaitingInspectBind)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    float wsW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float availH = ImMax(220.0f * scale, ImGui::GetContentRegionAvail().y);
    float colGap = 14.0f * scale;
    float leftW = floorf(wsW * 0.48f);
    float rightW = ImMax(1.0f, wsW - leftW - colGap);

    bool& bAutoDeploy = g_MasterSettings.auto_deploy_skins;
    bool& bAutoKill = g_MasterSettings.auto_kill_skins;
    bool bAnyRotationOn = (bAutoDeploy || bAutoKill);

    if (bAnyRotationOn)
        EnsureAllPoolsInitialized();

    int catIdx = g_MasterSettings.selected_skin_cat;
    if (catIdx < 0 || catIdx >= s_NumWeaponCategories)
        catIdx = 0;
    g_MasterSettings.selected_skin_cat = catIdx;

    int colIdx = g_MasterSettings.selected_skin_collection;
    if (!IsValidSkinCollection(colIdx))
        colIdx = SKIN_COL_VALORANT;
    g_MasterSettings.selected_skin_collection = colIdx;

    int skinIdx = g_MasterSettings.selected_skin_idx;
    if (skinIdx < 0 || skinIdx >= s_WeaponCategories[catIdx].skinCount)
        skinIdx = 0;
    g_MasterSettings.selected_skin_idx = skinIdx;

    // -------------------------------------------------------------------------
    // Left Column: Zero-Scroll-to-Apply Skin Catalog
    // -------------------------------------------------------------------------
    if (Tac_BeginModuleCard("skins_cat", Loc("КАТАЛОГ СКИНОВ", "SKIN CATALOG"), leftW, availH, ImGuiWindowFlags_NoScrollbar))
    {
        // 1. Level 1 Group Bar (Rifles | Pistols | Knives)
        int activeGroup = (int)s_WeaponCategories[catIdx].group;
        const char* groupNames[3] = {
            Loc("Винтовки", "Rifles"),
            Loc("Пистолеты", "Pistols"),
            Loc("Ножи", "Knives")
        };

        if (Tac_Segmented("##skin_groups", &activeGroup, groupNames, 3, 26.0f))
        {
            for (int w = 0; w < s_NumWeaponCategories; ++w)
            {
                if (s_WeaponCategories[w].group == (WeaponGroupType)activeGroup)
                {
                    SelectWeaponCategory(w, catIdx, skinIdx, colIdx);
                    break;
                }
            }
        }

        // 2. Level 2 Horizontal Weapon Chips (or Knife Type Preview Grid for Knives)
        if (activeGroup == WEAPON_GROUP_KNIVES)
        {
            if (s_SelectedKnifeType < 0 || s_SelectedKnifeType >= KNIFE_TYPE_COUNT)
                s_SelectedKnifeType = KNIFE_TYPE_ALL;

            const WeaponSkinCategory& knifeCat = s_WeaponCategories[catIdx];
            const char* equippedKnifeId = MasterMenu_GetEquippedSkin(knifeCat.weaponId);
            int equippedKnifeType = FindEquippedKnifeType(knifeCat, equippedKnifeId);
            bool bKnifeRot = IsGroupRotating(WEAPON_GROUP_KNIVES);

            const int cols = 4;
            const float gridGap = 5.0f * scale;
            const float tileH = 48.0f * scale;
            float gridAvailW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            float tileW = floorf((gridAvailW - gridGap * (float)(cols - 1)) / (float)cols);
            if (tileW < 24.0f * scale) tileW = 24.0f * scale;

            ImVec2 gridStart = ImGui::GetCursorScreenPos();
            ImDrawList* kdl = ImGui::GetWindowDrawList();

            // 4x3 balanced layout: "All Knives" spans 2 cols in Row 0 so all 12 slots are filled cleanly
            ImGui::PushID("knife_type_grid");
            for (int i = 0; i < KNIFE_TYPE_COUNT; ++i)
            {
                const KnifeTypeDef& def = s_KnifeTypes[i];
                int slotIdx = (i == 0) ? 0 : (i + 1); // i=0 occupies slots 0..1
                int row = slotIdx / cols;
                int col = slotIdx % cols;
                float x0 = gridStart.x + (float)col * (tileW + gridGap);
                float y0 = gridStart.y + (float)row * (tileH + gridGap);
                float w = (i == 0) ? (tileW * 2.0f + gridGap)
                                   : ((col == cols - 1) ? ImMax(tileW, (gridStart.x + gridAvailW) - x0) : tileW);
                ImVec2 tMin(x0, y0);
                ImVec2 tMax(x0 + w, y0 + tileH);

                ImGui::SetCursorScreenPos(tMin);
                ImGui::PushID(i);
                bool clicked = ImGui::InvisibleButton("##ktype", ImVec2(w, tileH));
                bool hovered = ImGui::IsItemHovered();
                ImGui::PopID();

                bool isActive = (s_SelectedKnifeType == (int)def.id);
                int cntInActiveCol = CountKnifeSkinsByType(knifeCat, (int)def.id, colIdx, false);
                int cntTotal = CountKnifeSkinsByType(knifeCat, (int)def.id, -1, false);
                int poolTotal = bKnifeRot ? CountKnifeSkinsByType(knifeCat, (int)def.id, -1, true) : 0;
                bool hasInActiveCol = (cntInActiveCol > 0);
                bool hasEquippedHere = (def.id != KNIFE_TYPE_ALL && equippedKnifeType == (int)def.id);

                if (!isActive)
                {
                    float sh = 1.0f * scale;
                    kdl->AddRectFilled(ImVec2(tMin.x + sh, tMin.y + sh),
                                       ImVec2(tMax.x + sh, tMax.y + sh),
                                       ImGui::GetColorU32(p.ShadowHard));
                }

                ImVec4 bgCol = isActive ? p.HeaderBg : (hovered ? p.PanelHi : p.Panel);
                ImVec4 bdCol = isActive ? p.Accent : (hovered ? p.Accent : p.LineSoft);
                kdl->AddRectFilled(tMin, tMax, ImGui::GetColorU32(bgCol));
                kdl->AddRect(tMin, tMax, ImGui::GetColorU32(bdCol), 0.0f, 0, isActive ? 1.5f : 1.0f);
                if (isActive)
                {
                    float barH = ImMax(2.0f, 2.5f * scale);
                    kdl->AddRectFilled(ImVec2(tMin.x, tMax.y - barH), tMax, ImGui::GetColorU32(p.Accent));
                }

                // Semi-transparent knife preview silhouette band
                float labelBandH = 15.0f * scale;
                float imgPadX = 5.0f * scale;
                float imgPadTop = 3.0f * scale;
                ImVec2 imgBoxMin(tMin.x + imgPadX, tMin.y + imgPadTop);
                ImVec2 imgBoxMax(tMax.x - imgPadX, tMax.y - labelBandH - 1.0f * scale);

                int alphaByte = isActive ? 255 : (hovered ? 245 : (hasInActiveCol ? 198 : 112));
                ImU32 tintCol = IM_COL32(255, 255, 255, alphaByte);

                if (def.id == KNIFE_TYPE_ALL)
                {
                    // Three crisp silhouettes side by side representing the full catalog
                    static const char* s_AllKeys[3] = { "karambit", "m9_bayonet", "katana" };
                    float subGap = 6.0f * scale;
                    float availPreviewW = ImMax(12.0f, (imgBoxMax.x - imgBoxMin.x) - 18.0f * scale);
                    float subW = floorf((availPreviewW - subGap * 2.0f) / 3.0f);
                    float totalSubW = subW * 3.0f + subGap * 2.0f;
                    float startSubX = imgBoxMin.x + ((imgBoxMax.x - imgBoxMin.x) - totalSubW) * 0.5f;
                    int allAlpha = isActive ? 242 : (hovered ? 225 : 165);
                    ImU32 allTint = IM_COL32(255, 255, 255, allAlpha);
                    for (int k = 0; k < 3; ++k)
                    {
                        TextureInfo tex = GetKnifeIconTexture(s_AllKeys[k]);
                        ImVec2 sMin(startSubX + (float)k * (subW + subGap), imgBoxMin.y);
                        ImVec2 sMax(sMin.x + subW, imgBoxMax.y);
                        DrawFitTexture(kdl, tex, sMin, sMax, allTint);
                    }
                }
                else
                {
                    TextureInfo tex = GetKnifeIconTexture(def.iconKey);
                    DrawFitTexture(kdl, tex, imgBoxMin, imgBoxMax, tintCol);
                }

                // Equipped indicator dot (top-left)
                if (hasEquippedHere)
                {
                    kdl->AddCircleFilled(ImVec2(tMin.x + 6.0f * scale, tMin.y + 6.0f * scale),
                                         2.8f * scale, ImGui::GetColorU32(p.Success));
                }

                // Tiny count or pool badge (top-right)
                char cntBuf[16];
                if (bKnifeRot)
                    snprintf(cntBuf, sizeof(cntBuf), "%d", poolTotal);
                else
                    snprintf(cntBuf, sizeof(cntBuf), "%d", cntTotal);
                float cFontSz = ImMin(monoBold->FontSize, 9.5f * scale);
                ImVec2 cSz = monoBold->CalcTextSizeA(cFontSz, FLT_MAX, 0.0f, cntBuf);
                ImVec4 cCol = isActive
                    ? p.Accent
                    : (bKnifeRot ? (poolTotal >= 2 ? p.Accent : p.Muted) : (hasInActiveCol ? p.Muted : ImVec4(p.Muted.x, p.Muted.y, p.Muted.z, 0.65f)));
                kdl->AddText(monoBold, cFontSz,
                             ImVec2(tMax.x - cSz.x - 4.0f * scale, tMin.y + 2.5f * scale),
                             ImGui::GetColorU32(cCol), cntBuf);

                // Knife family name centered at bottom
                const char* typeName = Loc(def.nameRu, def.nameEn);
                ImFont* lblFont = isActive ? boldFont : regFont;
                float lblSz = ImMin(lblFont->FontSize, 10.5f * scale);
                float lblMaxW = ImMax(10.0f, w - 6.0f * scale);
                ImVec2 tSz = lblFont->CalcTextSizeA(lblSz, FLT_MAX, 0.0f, typeName);
                float tx = (tSz.x <= lblMaxW) ? (tMin.x + (w - tSz.x) * 0.5f) : (tMin.x + 3.0f * scale);
                float ty = tMax.y - labelBandH + (labelBandH - lblSz) * 0.5f - (isActive ? 1.5f * scale : 0.5f * scale);
                ImVec4 lblCol = isActive ? p.HeaderText : (hovered ? p.Ink : (hasInActiveCol ? p.InkSoft : p.Muted));

                bool truncated = false;
                Tac_DrawTruncatedText(kdl, lblFont, lblSz, ImVec2(tx, ty), lblMaxW, ImGui::GetColorU32(lblCol), typeName, &truncated);
                if (hovered && (truncated || def.id != KNIFE_TYPE_ALL))
                {
                    int cVal  = CountKnifeSkinsByType(knifeCat, (int)def.id, SKIN_COL_VALORANT, false);
                    int cCs2  = CountKnifeSkinsByType(knifeCat, (int)def.id, SKIN_COL_CS2, false);
                    int cCs16 = CountKnifeSkinsByType(knifeCat, (int)def.id, SKIN_COL_CS16, false);
                    char tipBuf[128];
                    int tipLen = 0;
                    tipBuf[0] = '\0';
                    if (cVal > 0)  tipLen += snprintf(tipBuf + tipLen, sizeof(tipBuf) - tipLen, "%sVALORANT: %d", tipLen ? "  |  " : "", cVal);
                    if (cCs2 > 0)  tipLen += snprintf(tipBuf + tipLen, sizeof(tipBuf) - tipLen, "%sCS 2: %d", tipLen ? "  |  " : "", cCs2);
                    if (cCs16 > 0) tipLen += snprintf(tipBuf + tipLen, sizeof(tipBuf) - tipLen, "%sCS 1.6: %d", tipLen ? "  |  " : "", cCs16);
                    ImGui::BeginTooltip();
                    ImGui::Text("%s", typeName);
                    if (tipLen > 0)
                        ImGui::TextDisabled("%s", tipBuf);
                    ImGui::EndTooltip();
                }

                if (clicked)
                {
                    MasterMenu_PlayClickSFX();
                    s_SelectedKnifeType = (int)def.id;
                    s_szSkinSearch[0] = '\0';

                    if (def.id != KNIFE_TYPE_ALL && CountSkinsInCollection(knifeCat, colIdx, s_SelectedKnifeType) == 0)
                    {
                        for (int c = 0; c < 3; ++c)
                        {
                            if (CountSkinsInCollection(knifeCat, c, s_SelectedKnifeType) > 0)
                            {
                                colIdx = c;
                                g_MasterSettings.selected_skin_collection = c;
                                break;
                            }
                        }
                    }

                    skinIdx = FindFirstSkinInCollection(knifeCat, colIdx, s_SelectedKnifeType);
                    g_MasterSettings.selected_skin_idx = skinIdx;
                    MasterMenu_MarkDirty(true);
                }
            }
            ImGui::PopID();

            float totalGridH = 3.0f * tileH + 2.0f * gridGap;
            ImGui::SetCursorScreenPos(ImVec2(gridStart.x, gridStart.y + totalGridH));
            ImGui::Dummy(ImVec2(gridAvailW, 0.0f));
        }
        else
        {
            const char* chipNames[8] = { nullptr };
            int chipCatIndices[8] = { 0 };
            int chipCount = 0;
            int activeChipIdx = 0;

            for (int w = 0; w < s_NumWeaponCategories && chipCount < 8; ++w)
            {
                if ((int)s_WeaponCategories[w].group == activeGroup)
                {
                    chipNames[chipCount] = Loc(s_WeaponCategories[w].categoryName, s_WeaponCategories[w].categoryName_en);
                    chipCatIndices[chipCount] = w;
                    if (w == catIdx)
                        activeChipIdx = chipCount;
                    ++chipCount;
                }
            }

            if (chipCount > 0)
            {
                const int cols = 3;
                const float chipRowH = 26.0f;
                ImVec2 gridStart = ImGui::GetCursorScreenPos();
                float gridAvailW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                float chipGap = 6.0f * scale;
                float chipW = floorf((gridAvailW - chipGap * (float)(cols - 1)) / (float)cols);
                if (chipW < 12.0f * scale) chipW = 12.0f * scale;
                float chipH = chipRowH * scale;
                float itemSpY = ImGui::GetStyle().ItemSpacing.y;

                if (Tac_PresetGrid("##skin_weapons", &activeChipIdx, chipNames, chipCount, cols, chipRowH))
                {
                    int nextCat = chipCatIndices[activeChipIdx];
                    if (nextCat != catIdx)
                    {
                        SelectWeaponCategory(nextCat, catIdx, skinIdx, colIdx);
                    }
                }

                // Draw pool count badge (when rotation is active for this slot) or equipped Accent dot
                ImDrawList* dl = ImGui::GetWindowDrawList();
                bool bGroupRot = IsGroupRotating(activeGroup);
                for (int c = 0; c < chipCount; ++c)
                {
                    const WeaponSkinCategory& chipCat = s_WeaponCategories[chipCatIndices[c]];
                    int col = c % cols;
                    int row = c / cols;
                    float x1 = gridStart.x + (float)col * (chipW + chipGap) + chipW;
                    float y0 = gridStart.y + (float)row * (chipH + itemSpY);

                    if (bGroupRot)
                    {
                        int poolCnt = CountPoolSkinsForCategory(chipCat);
                        char pBuf[16];
                        snprintf(pBuf, sizeof(pBuf), "%d", poolCnt);
                        float pSize = ImMin(monoBold->FontSize, 10.0f * scale);
                        ImVec2 pSz = monoBold->CalcTextSizeA(pSize, FLT_MAX, 0.0f, pBuf);
                        ImVec4 numCol = (c == activeChipIdx) ? p.AccentText : ((poolCnt >= 2) ? p.Accent : p.Muted);
                        dl->AddText(monoBold, pSize,
                                    ImVec2(x1 - pSz.x - 5.0f * scale, y0 + 3.0f * scale),
                                    ImGui::GetColorU32(numCol), pBuf);
                    }
                    else
                    {
                        const char* eq = MasterMenu_GetEquippedSkin(chipCat.weaponId);
                        if (eq && eq[0] && strcmp(eq, "default") != 0)
                        {
                            ImVec2 dotCenter(x1 - 6.0f * scale, y0 + 6.0f * scale);
                            ImVec4 dotCol = (c == activeChipIdx) ? p.AccentText : p.Accent;
                            dl->AddCircleFilled(dotCenter, 2.8f * scale, ImGui::GetColorU32(dotCol));
                        }
                    }
                }
            }
        }

        // Refresh active category reference after potential switch
        const WeaponSkinCategory& activeCat = s_WeaponCategories[catIdx];
        if (skinIdx < 0 || skinIdx >= activeCat.skinCount)
        {
            skinIdx = FindFirstSkinInCollection(activeCat, colIdx);
            g_MasterSettings.selected_skin_idx = skinIdx;
        }
        int activeKnifeFilter = (activeGroup == WEAPON_GROUP_KNIVES) ? s_SelectedKnifeType : KNIFE_TYPE_ALL;
        const char* equippedForCat = MasterMenu_GetEquippedSkin(activeCat.weaponId);
        int equippedCol = FindEquippedCollection(activeCat, equippedForCat);
        int colCounts[3] = {
            CountSkinsInCollection(activeCat, SKIN_COL_VALORANT, activeKnifeFilter),
            CountSkinsInCollection(activeCat, SKIN_COL_CS2, activeKnifeFilter),
            CountSkinsInCollection(activeCat, SKIN_COL_CS16, activeKnifeFilter)
        };
        bool bActiveCatRotating = IsGroupRotating((int)activeCat.group);
        int colPoolCounts[3] = {
            bActiveCatRotating ? CountPoolSkinsInCollection(activeCat, SKIN_COL_VALORANT, activeKnifeFilter) : 0,
            bActiveCatRotating ? CountPoolSkinsInCollection(activeCat, SKIN_COL_CS2, activeKnifeFilter) : 0,
            bActiveCatRotating ? CountPoolSkinsInCollection(activeCat, SKIN_COL_CS16, activeKnifeFilter) : 0
        };
        int poolTotalCat = bActiveCatRotating ? CountPoolSkinsForCategory(activeCat) : 0;

        // 3. Dynamic Pinned Footer Height Calculation (never clips!)
        float insideW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float insideH = ImMax(1.0f, ImGui::GetContentRegionAvail().y);
        float itemSpY = ImGui::GetStyle().ItemSpacing.y;

        bool twoColToggles = (insideW >= 360.0f * scale);
        float toggleH = 26.0f * scale;
        float togglesH = twoColToggles ? toggleH : (toggleH * 2.0f + 4.0f * scale);

        int slotRowCount = (bAutoDeploy ? 1 : 0) + (bAutoKill ? 1 : 0);
        float rotGap = 6.0f * scale;
        float slotRowH = 24.0f * scale;
        float slotRowSp = 4.0f * scale;
        float killTriggerGap = 3.0f * scale;
        float killTriggerRowH = 22.0f * scale;
        float orderRowH = 24.0f * scale;
        float rotExtraH = 0.0f;
        if (slotRowCount > 0)
        {
            rotExtraH = rotGap + (float)slotRowCount * slotRowH + (float)(slotRowCount - 1) * slotRowSp + rotGap + orderRowH;
            if (bAutoKill)
                rotExtraH += killTriggerGap + killTriggerRowH;
        }

        float divGap = 8.0f * scale;
        float ctaGap = 8.0f * scale;
        float ctaH = 34.0f * scale;
        float footerBottomPad = 4.0f * scale;
        float footerH = divGap + togglesH + rotExtraH + ctaGap + ctaH + footerBottomPad;

        float listBoxH = ImMax(110.0f * scale, insideH - footerH - itemSpY);

        // 4. Recessed Skin Container with Level 3 Collection Sub-Tabs pinned at top
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, p.Well);
        ImGui::PushStyleColor(ImGuiCol_Border, p.BorderInk);

        if (ImGui::BeginChild("SkinPanelWell", ImVec2(-1.0f, listBoxH), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
        {
            ImDrawList* wdl = ImGui::GetWindowDrawList();
            ImVec2 wellPos = ImGui::GetWindowPos();
            float wellW = ImGui::GetWindowWidth();
            float subTabH = 30.0f * scale;

            // Collection sub-tab accents (Valorant = Accent, CS 2 = Gold/Amber, CS 1.6 = Classic Steel Blue)
            ImVec4 colAccent[3] = {
                p.Accent,
                MasterTheme_IsDark() ? ImVec4(1.00f, 0.69f, 0.13f, 1.0f) : ImVec4(0.78f, 0.45f, 0.00f, 1.0f),
                MasterTheme_IsDark() ? ImVec4(0.32f, 0.72f, 0.96f, 1.0f) : ImVec4(0.08f, 0.42f, 0.72f, 1.0f)
            };
            const char* colLabels[3] = { "VALORANT", "CS 2", "CS 1.6" };

            // Header bar background
            ImVec4 stripBg = MasterTheme_IsDark()
                ? ImVec4(p.Well.x * 0.72f, p.Well.y * 0.72f, p.Well.z * 0.72f, 1.0f)
                : ImVec4(p.Well.x * 0.90f, p.Well.y * 0.90f, p.Well.z * 0.90f, 1.0f);
            wdl->AddRectFilled(wellPos, ImVec2(wellPos.x + wellW, wellPos.y + subTabH), ImGui::GetColorU32(stripBg));

            float tabW = floorf(wellW / 3.0f);
            for (int t = 0; t < 3; ++t)
            {
                float tx0 = wellPos.x + (float)t * tabW;
                float tw = (t < 2) ? tabW : (wellW - tabW * 2.0f);
                bool isActive = (colIdx == t);
                bool hasEquippedHere = (equippedCol == t);
                bool isEmpty = (colCounts[t] == 0);

                ImGui::SetCursorScreenPos(ImVec2(tx0, wellPos.y));
                ImGui::PushID(1000 + t);
                bool clicked = ImGui::InvisibleButton("##col_subtab", ImVec2(tw, subTabH));
                bool hovered = ImGui::IsItemHovered();
                ImGui::PopID();

                if (isActive)
                {
                    wdl->AddRectFilled(ImVec2(tx0, wellPos.y), ImVec2(tx0 + tw, wellPos.y + subTabH), ImGui::GetColorU32(p.Panel));
                    // Crisp colored bottom indicator bar
                    wdl->AddRectFilled(ImVec2(tx0, wellPos.y + subTabH - 2.5f * scale),
                                       ImVec2(tx0 + tw, wellPos.y + subTabH),
                                       ImGui::GetColorU32(colAccent[t]));
                }
                else if (hovered)
                {
                    wdl->AddRectFilled(ImVec2(tx0, wellPos.y), ImVec2(tx0 + tw, wellPos.y + subTabH),
                                       ImGui::GetColorU32(ImVec4(p.PanelHi.x, p.PanelHi.y, p.PanelHi.z, 0.55f)));
                }

                // Vertical divider between collection tabs
                if (t > 0)
                {
                    wdl->AddLine(ImVec2(tx0, wellPos.y + 5.0f * scale),
                                 ImVec2(tx0, wellPos.y + subTabH - 5.0f * scale),
                                 ImGui::GetColorU32(p.BorderInk), 1.0f);
                }

                // Label + count badge centered horizontally
                char countTxt[24];
                if (bActiveCatRotating)
                    snprintf(countTxt, sizeof(countTxt), "%d/%d", colPoolCounts[t], colCounts[t]);
                else
                    snprintf(countTxt, sizeof(countTxt), "%d", colCounts[t]);
                float lblSize = ImMin(monoBold->FontSize, 11.5f * scale);
                float cntSize = ImMin(monoBold->FontSize, 10.0f * scale);
                ImVec2 lblSz = monoBold->CalcTextSizeA(lblSize, FLT_MAX, 0.0f, colLabels[t]);
                ImVec2 cntSz = monoBold->CalcTextSizeA(cntSize, FLT_MAX, 0.0f, countTxt);

                float dotReserve = hasEquippedHere ? (8.5f * scale) : 0.0f;
                float badgePadX = 4.0f * scale;
                float badgeW = cntSz.x + badgePadX * 2.0f;
                float badgeH = 15.0f * scale;
                float innerGap = 5.0f * scale;
                float totalW = dotReserve + lblSz.x + innerGap + badgeW;
                if (totalW > tw - 6.0f * scale)
                {
                    innerGap = 3.5f * scale;
                    lblSize = ImMax(8.5f * scale, lblSize * 0.88f);
                    lblSz = monoBold->CalcTextSizeA(lblSize, FLT_MAX, 0.0f, colLabels[t]);
                    totalW = dotReserve + lblSz.x + innerGap + badgeW;
                }
                float startX = tx0 + ImMax(3.0f * scale, (tw - totalW) * 0.5f);

                if (hasEquippedHere)
                {
                    ImVec2 dC(startX + 2.8f * scale, wellPos.y + subTabH * 0.5f);
                    wdl->AddCircleFilled(dC, 2.8f * scale, ImGui::GetColorU32(p.Success));
                    startX += dotReserve;
                }

                ImVec4 txtCol = isActive ? p.Ink : (isEmpty ? p.Muted : (hovered ? p.Ink : p.InkSoft));
                wdl->AddText(monoBold, lblSize,
                             ImVec2(startX, wellPos.y + (subTabH - lblSize) * 0.5f - (isActive ? 1.0f * scale : 0.0f)),
                             ImGui::GetColorU32(txtCol), colLabels[t]);

                float bx = startX + lblSz.x + innerGap;
                float by = wellPos.y + (subTabH - badgeH) * 0.5f - (isActive ? 1.0f * scale : 0.0f);
                ImVec4 badgeBg = isActive ? colAccent[t] : p.LineSoft;
                ImVec4 badgeFg = isActive
                    ? (((t == 1 || t == 2) && MasterTheme_IsDark()) ? ImVec4(0.05f, 0.06f, 0.08f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f))
                    : (isEmpty ? p.Muted : p.InkSoft);
                wdl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + badgeW, by + badgeH), ImGui::GetColorU32(badgeBg), 2.0f * scale);
                wdl->AddText(monoBold, cntSize,
                             ImVec2(bx + badgePadX, by + (badgeH - cntSize) * 0.5f),
                             ImGui::GetColorU32(badgeFg), countTxt);

                if (clicked && colIdx != t)
                {
                    MasterMenu_PlayClickSFX();
                    colIdx = t;
                    g_MasterSettings.selected_skin_collection = t;
                    s_szSkinSearch[0] = '\0';
                    if (activeGroup == WEAPON_GROUP_KNIVES && s_SelectedKnifeType != KNIFE_TYPE_ALL &&
                        CountSkinsInCollection(activeCat, t, s_SelectedKnifeType) == 0)
                    {
                        s_SelectedKnifeType = KNIFE_TYPE_ALL;
                        activeKnifeFilter = KNIFE_TYPE_ALL;
                    }
                    // Select first skin belonging to the new collection (and knife filter if active)
                    int nextIdx = FindFirstSkinInCollection(activeCat, t, activeKnifeFilter);
                    skinIdx = nextIdx;
                    g_MasterSettings.selected_skin_idx = nextIdx;
                    MasterMenu_MarkDirty(true);
                }
            }

            // Bottom border of sub-tab strip
            wdl->AddLine(ImVec2(wellPos.x, wellPos.y + subTabH),
                         ImVec2(wellPos.x + wellW, wellPos.y + subTabH),
                         ImGui::GetColorU32(p.BorderInk), 1.0f);

            // Contextual "Select all" pool toolbar (visible only when rotation is active for this slot)
            float poolBarH = bActiveCatRotating ? (28.0f * scale) : 0.0f;
            if (bActiveCatRotating)
            {
                float barY = wellPos.y + subTabH;
                ImVec4 barBg = MasterTheme_IsDark()
                    ? ImVec4(p.Panel.x * 0.92f, p.Panel.y * 0.92f, p.Panel.z * 0.92f, 1.0f)
                    : ImVec4(p.Panel.x * 0.98f, p.Panel.y * 0.98f, p.Panel.z * 0.98f, 1.0f);
                wdl->AddRectFilled(ImVec2(wellPos.x, barY), ImVec2(wellPos.x + wellW, barY + poolBarH), ImGui::GetColorU32(barBg));

                int visTotal = colCounts[colIdx];
                int visChecked = colPoolCounts[colIdx];
                int triState = 0; // 0=none, 1=all, 2=some
                if (visTotal > 0 && visChecked == visTotal) triState = 1;
                else if (visChecked > 0) triState = 2;

                char poolTotalTxt[32];
                snprintf(poolTotalTxt, sizeof(poolTotalTxt), Loc("Пул: %d", "Pool: %d"), poolTotalCat);
                float cntFontSize = ImMin(monoBold->FontSize, 11.0f * scale);
                ImVec2 ptSz = monoBold->CalcTextSizeA(cntFontSize, FLT_MAX, 0.0f, poolTotalTxt);
                float rightPad = 10.0f * scale;
                float ptX = wellPos.x + wellW - rightPad - ptSz.x;

                const char* selAllLbl = (activeKnifeFilter != KNIFE_TYPE_ALL)
                    ? Loc("Выбрать видимые", "Select visible")
                    : ((colIdx == SKIN_COL_CS2)
                        ? Loc("Выбрать все (CS 2)", "Select all (CS 2)")
                        : ((colIdx == SKIN_COL_CS16)
                            ? Loc("Выбрать все (CS 1.6)", "Select all (CS 1.6)")
                            : Loc("Выбрать все (Valorant)", "Select all (Valorant)")));
                float btnW = ImMax(40.0f * scale, ptX - wellPos.x - 10.0f * scale);

                ImGui::SetCursorScreenPos(ImVec2(wellPos.x, barY));
                ImGui::PushID(2050);
                bool selAllClicked = (visTotal > 0) && ImGui::InvisibleButton("##select_all_pool", ImVec2(btnW, poolBarH));
                bool selAllHovered = (visTotal > 0) && ImGui::IsItemHovered();
                ImGui::PopID();

                if (selAllHovered)
                {
                    wdl->AddRectFilled(ImVec2(wellPos.x + 2.0f * scale, barY + 2.0f * scale),
                                       ImVec2(wellPos.x + btnW, barY + poolBarH - 2.0f * scale),
                                       ImGui::GetColorU32(ImVec4(p.PanelHi.x, p.PanelHi.y, p.PanelHi.z, 0.65f)), 2.0f * scale);
                }

                float cbSize = 14.0f * scale;
                ImVec2 cbMin(wellPos.x + 10.0f * scale, barY + (poolBarH - cbSize) * 0.5f);
                DrawPoolCheckbox(wdl, cbMin, cbSize, triState, colAccent[colIdx], p, scale);

                float lblFontSize = ImMin(regFont->FontSize, 11.5f * scale);
                ImVec4 lblCol = (visTotal == 0) ? p.Muted : (selAllHovered ? p.Ink : p.InkSoft);
                Tac_DrawTruncatedText(wdl, regFont, lblFontSize,
                                      ImVec2(cbMin.x + cbSize + 7.0f * scale, barY + (poolBarH - lblFontSize) * 0.5f),
                                      ImMax(10.0f, btnW - (cbSize + 20.0f * scale)),
                                      ImGui::GetColorU32(lblCol), selAllLbl, nullptr);

                wdl->AddText(monoBold, cntFontSize,
                             ImVec2(ptX, barY + (poolBarH - cntFontSize) * 0.5f),
                             ImGui::GetColorU32(poolTotalCat >= 2 ? p.Accent : p.Muted), poolTotalTxt);

                wdl->AddLine(ImVec2(wellPos.x, barY + poolBarH),
                             ImVec2(wellPos.x + wellW, barY + poolBarH),
                             ImGui::GetColorU32(p.BorderInk), 1.0f);

                if (selAllClicked)
                {
                    MasterMenu_PlayClickSFX();
                    const char* colIds[160];
                    int colIdCount = 0;
                    for (int v = 0; v < activeCat.skinCount && colIdCount < 160; ++v)
                    {
                        if ((int)activeCat.skins[v].collection != colIdx)
                            continue;
                        if (activeKnifeFilter != KNIFE_TYPE_ALL && !MatchesKnifeType(activeCat.skins[v], activeKnifeFilter))
                            continue;
                        colIds[colIdCount++] = activeCat.skins[v].skinId;
                    }
                    bool targetInPool = (triState != 1);
                    MasterMenu_SetSkinPoolBulk(activeCat.weaponId, colIds, colIdCount, targetInPool);
                    MasterMenu_SendSkinPool(activeCat.weaponId);
                    MasterMenu_MarkDirty(false);
                }
            }

            // Compact search filter bar when the active collection has many skins (>16)
            bool bShowSearch = (colCounts[colIdx] > 16);
            if (!bShowSearch && s_szSkinSearch[0])
                s_szSkinSearch[0] = '\0';
            float searchBarH = bShowSearch ? (30.0f * scale) : 0.0f;
            if (bShowSearch)
            {
                float sBarY = wellPos.y + subTabH + poolBarH;
                wdl->AddRectFilled(ImVec2(wellPos.x, sBarY), ImVec2(wellPos.x + wellW, sBarY + searchBarH), ImGui::GetColorU32(p.Panel));
                float padX = 6.0f * scale;
                float padY = 4.0f * scale;
                float clearW = s_szSkinSearch[0] ? (22.0f * scale) : 0.0f;
                float inputW = ImMax(40.0f * scale, wellW - padX * 2.0f - (clearW > 0.0f ? clearW + 4.0f * scale : 0.0f));
                ImGui::SetCursorScreenPos(ImVec2(wellPos.x + padX, sBarY + padY));
                ImGui::PushItemWidth(inputW);
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f * scale, 3.0f * scale));
                ImGui::PushStyleColor(ImGuiCol_FrameBg, p.Well);
                ImGui::PushStyleColor(ImGuiCol_Text, p.Ink);
                ImGui::InputTextWithHint("##skin_search", Loc("Поиск скина...", "Search skin..."), s_szSkinSearch, sizeof(s_szSkinSearch));
                ImGui::PopStyleColor(2);
                ImGui::PopStyleVar();
                ImGui::PopItemWidth();
                if (clearW > 0.0f)
                {
                    ImGui::SetCursorScreenPos(ImVec2(wellPos.x + padX + inputW + 4.0f * scale, sBarY + padY));
                    if (Tac_Button("X##clr_skin_srch", ImVec2(clearW, searchBarH - padY * 2.0f), TAC_BTN_SECONDARY))
                        s_szSkinSearch[0] = '\0';
                }
                wdl->AddLine(ImVec2(wellPos.x, sBarY + searchBarH),
                             ImVec2(wellPos.x + wellW, sBarY + searchBarH),
                             ImGui::GetColorU32(p.BorderInk), 1.0f);
            }

            // Scrollable skin items below the pinned sub-tab strip (and optional pool/search toolbars)
            float scrollH = ImMax(40.0f * scale, listBoxH - subTabH - poolBarH - searchBarH);
            ImGui::SetCursorScreenPos(ImVec2(wellPos.x, wellPos.y + subTabH + poolBarH + searchBarH));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f * scale, 6.0f * scale));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f * scale, 5.0f * scale));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));

            if (ImGui::BeginChild("SkinItemsScroll", ImVec2(wellW, scrollH), ImGuiChildFlags_None, 0))
            {
                ImDrawList* ldl = ImGui::GetWindowDrawList();
                float rowH = 30.0f * scale;
                int shownCustomCount = 0;

                // Show custom skins matching the active collection first, then Default at bottom
                for (int pass = 0; pass < 2; ++pass)
                {
                    // After pass 0, if zero custom skins exist for this collection, show a crisp empty note
                    if (pass == 1 && shownCustomCount == 0)
                    {
                        const char* emptyTxt = (bShowSearch && s_szSkinSearch[0])
                            ? Loc("По запросу ничего не найдено", "No skins match your search")
                            : ((colIdx == SKIN_COL_CS2)
                                ? Loc("CS 2 скинов для этого оружия пока нет", "No CS 2 skins for this weapon yet")
                                : ((colIdx == SKIN_COL_CS16)
                                    ? Loc("CS 1.6 скинов для этого оружия пока нет", "No CS 1.6 skins for this weapon yet")
                                    : Loc("Valorant скинов для этого оружия пока нет", "No Valorant skins for this weapon yet")));
                        float eW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                        float eH = 38.0f * scale;
                        ImVec2 ePos = ImGui::GetCursorScreenPos();
                        ldl->AddRect(ePos, ImVec2(ePos.x + eW, ePos.y + eH), ImGui::GetColorU32(p.LineSoft), 0.0f, 0, 1.0f);
                        ImVec2 eSz = regFont->CalcTextSizeA(regFont->FontSize, FLT_MAX, 0.0f, emptyTxt);
                        Tac_DrawTruncatedText(ldl, regFont, regFont->FontSize,
                                              ImVec2(ePos.x + ImMax(8.0f * scale, (eW - eSz.x) * 0.5f), ePos.y + (eH - regFont->FontSize) * 0.5f),
                                              eW - 16.0f * scale, ImGui::GetColorU32(p.Muted), emptyTxt, nullptr);
                        ImGui::Dummy(ImVec2(eW, eH));
                    }

                    for (int v = 0; v < activeCat.skinCount; ++v)
                    {
                        const CustomSkinItem& item = activeCat.skins[v];
                        bool isDefaultItem = (item.collection == SKIN_COL_DEFAULT);
                        if (pass == 0 && (isDefaultItem || (int)item.collection != colIdx))
                            continue;
                        if (pass == 0 && activeKnifeFilter != KNIFE_TYPE_ALL && !MatchesKnifeType(item, activeKnifeFilter))
                            continue;
                        if (pass == 0 && bShowSearch && !MatchesSkinFilter(item, s_szSkinSearch))
                            continue;
                        if (pass == 1 && (!isDefaultItem || activeKnifeFilter != KNIFE_TYPE_ALL))
                            continue;
                        if (pass == 0)
                            ++shownCustomCount;

                        float rowW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                        ImVec2 rPos = ImGui::GetCursorScreenPos();

                        ImGui::PushID(v);
                        bool clicked = ImGui::InvisibleButton("##skin_row", ImVec2(rowW, rowH));
                        bool hovered = ImGui::IsItemHovered();
                        bool dblClicked = hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

                        bool isSelected = (skinIdx == v);
                        bool isEquipped = (equippedForCat && equippedForCat[0])
                                              ? (strcmp(equippedForCat, item.skinId) == 0)
                                              : (strcmp(item.skinId, "default") == 0);
                        bool isInPool = bActiveCatRotating && MasterMenu_IsSkinInPool(activeCat.weaponId, item.skinId);

                        ImVec4 barAccent = isDefaultItem ? p.Muted : colAccent[colIdx];
                        ImVec4 rowBg = isSelected ? p.HeaderBg : (hovered ? p.PanelHi : p.Panel);
                        ImVec4 rowBorder = isSelected ? barAccent : (hovered ? barAccent : p.LineSoft);
                        ImVec4 rowText = isSelected
                            ? p.HeaderText
                            : (bActiveCatRotating && !isInPool ? p.Muted : (hovered ? p.Ink : p.InkSoft));

                        ldl->AddRectFilled(rPos, ImVec2(rPos.x + rowW, rPos.y + rowH), ImGui::GetColorU32(rowBg));
                        if (isSelected)
                        {
                            ldl->AddRectFilled(rPos, ImVec2(rPos.x + 3.5f * scale, rPos.y + rowH), ImGui::GetColorU32(barAccent));
                        }
                        ldl->AddRect(rPos, ImVec2(rPos.x + rowW, rPos.y + rowH), ImGui::GetColorU32(rowBorder), 0.0f, 0, isSelected ? 1.5f : 1.0f);

                        float textX = rPos.x + 10.0f * scale;
                        if (bActiveCatRotating)
                        {
                            float cbSize = 14.0f * scale;
                            ImVec2 cbMin(rPos.x + 9.0f * scale, rPos.y + (rowH - cbSize) * 0.5f);
                            DrawPoolCheckbox(ldl, cbMin, cbSize, isInPool ? 1 : 0, barAccent, p, scale);
                            textX = cbMin.x + cbSize + 8.0f * scale;
                        }

                        float rightReserve = 10.0f * scale;
                        if (isEquipped)
                        {
                            const char* badgeTxt = Loc("НАДЕТ", "EQUIPPED");
                            float badgeFontSize = ImMin(monoBold->FontSize, 11.5f * scale);
                            ImVec2 bSz = monoBold->CalcTextSizeA(badgeFontSize, FLT_MAX, 0.0f, badgeTxt);
                            float bPadX = 6.0f * scale;
                            float bW = bSz.x + bPadX * 2.0f;
                            float bH = 18.0f * scale;
                            float bX = rPos.x + rowW - 8.0f * scale - bW;
                            float bY = rPos.y + (rowH - bH) * 0.5f;

                            ImVec4 badgeBg = p.Success;
                            ImVec4 badgeFg = MasterTheme_IsDark() ? ImVec4(0.031f, 0.071f, 0.039f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
                            ldl->AddRectFilled(ImVec2(bX, bY), ImVec2(bX + bW, bY + bH), ImGui::GetColorU32(badgeBg));
                            ldl->AddText(monoBold, badgeFontSize,
                                         ImVec2(bX + bPadX, bY + (bH - badgeFontSize) * 0.5f),
                                         ImGui::GetColorU32(badgeFg), badgeTxt);
                            rightReserve = (rPos.x + rowW) - bX + 8.0f * scale;
                        }

                        const char* skinName = Loc(item.name, item.name_en);
                        ImFont* nameFont = isSelected ? boldFont : regFont;
                        float textY = rPos.y + (rowH - nameFont->FontSize) * 0.5f;
                        float maxTextW = ImMax(0.0f, (rPos.x + rowW - rightReserve) - textX);

                        bool truncated = false;
                        Tac_DrawTruncatedText(ldl, nameFont, nameFont->FontSize,
                                              ImVec2(textX, textY), maxTextW,
                                              ImGui::GetColorU32(rowText), skinName, &truncated);
                        if (truncated && hovered)
                        {
                            ImGui::BeginTooltip();
                            ImGui::TextUnformatted(skinName);
                            ImGui::EndTooltip();
                        }

                        if (bActiveCatRotating)
                        {
                            // In rotation mode: click anywhere on the card to toggle pool membership + preview in 3D
                            if (clicked)
                            {
                                MasterMenu_PlayClickSFX();
                                skinIdx = v;
                                g_MasterSettings.selected_skin_idx = v;
                                MasterMenu_SetSkinInPool(activeCat.weaponId, item.skinId, !isInPool);
                                MasterMenu_SendSkinPool(activeCat.weaponId);
                                MasterMenu_MarkDirty(false);
                            }
                        }
                        else
                        {
                            if (dblClicked)
                            {
                                MasterMenu_PlayClickSFX();
                                skinIdx = v;
                                g_MasterSettings.selected_skin_idx = v;
                                EquipWeaponSkin(activeCat.weaponId, item.skinId);
                            }
                            else if (clicked)
                            {
                                MasterMenu_PlayClickSFX();
                                skinIdx = v;
                                g_MasterSettings.selected_skin_idx = v;
                                MasterMenu_MarkDirty(true);
                            }
                        }

                        ImGui::PopID();
                    }
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleColor(1);
            ImGui::PopStyleVar(2);
        }
        ImGui::EndChild();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(2);

        // Refresh selected skin ref for footer CTA button
        const CustomSkinItem& curSkin = activeCat.skins[skinIdx];

        // 5. Pinned Always-Visible Footer (exact original location, clear names + expandable slots/order)
        ImDrawList* fdl = ImGui::GetWindowDrawList();
        ImVec2 divPos = ImGui::GetCursorScreenPos();
        float divY = divPos.y + 3.0f * scale;
        fdl->AddRectFilled(ImVec2(divPos.x, divY), ImVec2(divPos.x + insideW, divY + 1.5f), ImGui::GetColorU32(p.LineSoft));

        float curY = divPos.y + divGap;
        ImGui::SetCursorScreenPos(ImVec2(divPos.x, curY));

        bool bRotConfigChanged = false;
        if (twoColToggles)
        {
            ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(5.0f * scale, 0.0f));
            if (ImGui::BeginTable("##SkinsFooterToggles", 2, ImGuiTableFlags_NoPadOuterX | ImGuiTableFlags_SizingStretchSame))
            {
                ImGui::TableNextColumn();
                if (Tac_Toggle(Loc("При смене оружия", "Swap on switch"), &bAutoDeploy))
                {
                    if (bAutoDeploy)
                    {
                        if (g_MasterSettings.skin_rot_deploy_slots == 0)
                            g_MasterSettings.skin_rot_deploy_slots = 7;
                        EnsureAllPoolsInitialized();
                        MasterMenu_SendAllSkinPools();
                    }
                    bRotConfigChanged = true;
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", Loc("Динамически менять скин при переключении/доставании оружия",
                                                "Dynamically rotate skin when switching/drawing a weapon"));
                }

                ImGui::TableNextColumn();
                if (Tac_Toggle(Loc("После килла", "Swap on kill"), &bAutoKill))
                {
                    if (bAutoKill)
                    {
                        if (g_MasterSettings.skin_rot_kill_slots == 0)
                            g_MasterSettings.skin_rot_kill_slots = 7;
                        EnsureAllPoolsInitialized();
                        MasterMenu_SendAllSkinPools();
                    }
                    bRotConfigChanged = true;
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", Loc("Менять скин при доставании оружия после убийства",
                                                "Rotate skin on next weapon draw after getting a kill"));
                }
                ImGui::EndTable();
            }
            ImGui::PopStyleVar();
        }
        else
        {
            if (Tac_Toggle(Loc("При смене оружия", "Swap on switch"), &bAutoDeploy))
            {
                if (bAutoDeploy)
                {
                    if (g_MasterSettings.skin_rot_deploy_slots == 0)
                        g_MasterSettings.skin_rot_deploy_slots = 7;
                    EnsureAllPoolsInitialized();
                    MasterMenu_SendAllSkinPools();
                }
                bRotConfigChanged = true;
            }
            curY += toggleH + 4.0f * scale;
            ImGui::SetCursorScreenPos(ImVec2(divPos.x, curY));
            if (Tac_Toggle(Loc("После килла", "Swap on kill"), &bAutoKill))
            {
                if (bAutoKill)
                {
                    if (g_MasterSettings.skin_rot_kill_slots == 0)
                        g_MasterSettings.skin_rot_kill_slots = 7;
                    EnsureAllPoolsInitialized();
                    MasterMenu_SendAllSkinPools();
                }
                bRotConfigChanged = true;
            }
        }
        curY += toggleH;

        // Expandable slot selector & rotation order (appears right below the toggles when either is ON)
        if (bAutoDeploy || bAutoKill)
        {
            curY += rotGap;
            bool bothOn = (bAutoDeploy && bAutoKill);

            if (bAutoDeploy)
            {
                ImGui::SetCursorScreenPos(ImVec2(divPos.x, curY));
                const char* lbl = bothOn ? Loc("Смена:", "Switch:") : Loc("Слоты:", "Slots:");
                if (DrawSlotPillsRow("rot_dep_slots", lbl, &g_MasterSettings.skin_rot_deploy_slots,
                                     insideW, slotRowH, p, regFont, boldFont, scale))
                {
                    bRotConfigChanged = true;
                }
                curY += slotRowH;
                if (bothOn)
                    curY += slotRowSp;
            }

            if (bAutoKill)
            {
                ImGui::SetCursorScreenPos(ImVec2(divPos.x, curY));
                const char* lbl = bothOn ? Loc("Килл:", "Kill:") : Loc("Слоты:", "Slots:");
                if (DrawSlotPillsRow("rot_kill_slots", lbl, &g_MasterSettings.skin_rot_kill_slots,
                                     insideW, slotRowH, p, regFont, boldFont, scale))
                {
                    bRotConfigChanged = true;
                }
                float killRowBottomY = curY + slotRowH;
                curY += slotRowH + killTriggerGap;

                // Sub-row visually anchored to the Kill row via an L-connector bracket
                float subLblW = 58.0f * scale;
                float subGap = 5.0f * scale;
                float subSegW = ImMax(80.0f * scale, insideW - subLblW - subGap);
                bool bKillAny = (g_MasterSettings.skin_rot_kill_any != 0);

                float branchX = divPos.x + 12.0f * scale;
                float branchTopY = killRowBottomY - 3.0f * scale;
                float branchMidY = curY + killTriggerRowH * 0.5f;
                float branchEndX = divPos.x + subLblW - 2.0f * scale;
                ImVec4 connCol = bKillAny ? p.Accent : p.LineSoft;
                ImU32 connU32 = ImGui::GetColorU32(connCol);
                fdl->AddLine(ImVec2(branchX, branchTopY), ImVec2(branchX, branchMidY), connU32, ImMax(1.0f, 1.3f * scale));
                fdl->AddLine(ImVec2(branchX, branchMidY), ImVec2(branchEndX, branchMidY), connU32, ImMax(1.0f, 1.3f * scale));
                fdl->AddCircleFilled(ImVec2(branchEndX, branchMidY), 2.0f * scale, connU32);

                ImGui::SetCursorScreenPos(ImVec2(divPos.x + subLblW + subGap, curY));
                const char* killTrigItems[2] = {
                    Loc("Тем же оружием", "Kill weapon"),
                    Loc("Любой килл", "Any kill")
                };
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
                if (ImGui::BeginChild("##rot_kill_trig_box", ImVec2(subSegW, killTriggerRowH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
                {
                    if (Tac_Segmented("##skin_rot_kill_any", &g_MasterSettings.skin_rot_kill_any, killTrigItems, 2, killTriggerRowH / scale))
                    {
                        bRotConfigChanged = true;
                    }
                    if (ImGui::IsWindowHovered())
                    {
                        ImGui::SetTooltip("%s", Loc(
                            "Тем же оружием — скин сменится только у оружия, которым сделан килл.\n"
                            "Любой килл — любое убийство запускает смену для всех выбранных слотов (при доставании).",
                            "Kill weapon — only the weapon used for the kill rotates.\n"
                            "Any kill — any kill queues a rotation for all selected slots (on next draw)."));
                    }
                }
                ImGui::EndChild();
                ImGui::PopStyleColor();
                ImGui::PopStyleVar();
                curY += killTriggerRowH;
            }

            curY += rotGap;
            ImGui::SetCursorScreenPos(ImVec2(divPos.x, curY));
            float ordLblW = 58.0f * scale;
            float ordGap = 5.0f * scale;
            float ordFontSz = ImMin(regFont->FontSize, 12.0f * scale);
            Tac_DrawTruncatedText(fdl, regFont, ordFontSz,
                                  ImVec2(divPos.x, curY + (orderRowH - ordFontSz) * 0.5f),
                                  ordLblW - 2.0f * scale, ImGui::GetColorU32(p.InkSoft),
                                  Loc("Порядок:", "Order:"), nullptr);
            ImGui::SetCursorScreenPos(ImVec2(divPos.x + ordLblW + ordGap, curY));
            ImGui::PushItemWidth(ImMax(80.0f * scale, insideW - ordLblW - ordGap));
            const char* orderItems[2] = {
                Loc("По кругу", "In order"),
                Loc("Рандом", "Random")
            };
            // Constrain Tac_Segmented width via temporary child frame so it fits inline cleanly
            float segW = ImMax(80.0f * scale, insideW - ordLblW - ordGap);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            if (ImGui::BeginChild("##rot_order_box", ImVec2(segW, orderRowH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
            {
                if (Tac_Segmented("##skin_rot_order", &g_MasterSettings.skin_rot_order, orderItems, 2, orderRowH / scale))
                {
                    bRotConfigChanged = true;
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();
            ImGui::PopItemWidth();
            curY += orderRowH;
        }

        if (bRotConfigChanged)
        {
            MasterMenu_SendSkinRotationConfig();
            MasterMenu_MarkDirty(true);
        }

        curY += ctaGap;
        ImGui::SetCursorScreenPos(ImVec2(divPos.x, curY));
        if (Tac_Button(Loc("Экипировать скин", "Equip Skin"), ImVec2(-1.0f, ctaH), TAC_BTN_PRIMARY))
        {
            EquipWeaponSkin(activeCat.weaponId, curSkin.skinId);
        }
    }
    Tac_EndModuleCard();

    ImGui::SameLine(0.0f, colGap);

    // -------------------------------------------------------------------------
    // Right Column: 3D Weapon Viewport (OpenGL FBO)
    // -------------------------------------------------------------------------
    const WeaponSkinCategory& renderCat = s_WeaponCategories[catIdx];
    int renderSkinIdx = g_MasterSettings.selected_skin_idx;
    if (renderSkinIdx < 0 || renderSkinIdx >= renderCat.skinCount)
        renderSkinIdx = 0;
    std::string mdlPath = renderCat.skins[renderSkinIdx].mdlPath;

    if (Tac_BeginModuleCard("skins_vp", Loc("3D ОСМОТР ОРУЖИЯ", "3D WEAPON VIEWPORT"), rightW, availH,
                            s_bViewportHovered ? ImGuiWindowFlags_NoScrollWithMouse : 0))
    {
        float vpAvailW = ImMax(100.0f, ImGui::GetContentRegionAvail().x);
        float vpAvailH = ImMax(100.0f, ImGui::GetContentRegionAvail().y);
        float canvasH = ImMax(180.0f * scale, vpAvailH - 70.0f * scale);
        ImVec2 viewportSize(vpAvailW, canvasH);

        const CustomSkinItem& renderSkinItem = renderCat.skins[renderSkinIdx];
        bool bRightHand = GetCVarBool("cl_righthand", g_MasterSettings.righthand != 0);
        GLuint tex = ModelRenderer_RenderModel(mdlPath, s_flModelYaw, s_flModelPitch, s_flModelZoom, false,
                                               (int)viewportSize.x, (int)viewportSize.y,
                                               renderSkinItem.paintPath, renderSkinItem.paintSlotMask, nullptr, !bRightHand);

        ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImVec2 p1 = ImVec2(p0.x + viewportSize.x, p0.y + viewportSize.y);
        ImDrawList* vdl = ImGui::GetWindowDrawList();

        vdl->AddRectFilled(p0, p1, IM_COL32(10, 12, 15, 255));

        if (tex != 0)
        {
            ImGui::Image((ImTextureID)(intptr_t)tex, viewportSize, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        }
        else
        {
            const char* readyTxt = Loc("3D вьюпорт готов к осмотру", "3D Weapon Viewport Ready");
            ImVec2 rSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, readyTxt);
            vdl->AddText(monoBold, monoBold->FontSize,
                         ImVec2(p0.x + (viewportSize.x - rSz.x) * 0.5f, p0.y + (viewportSize.y - monoBold->FontSize) * 0.5f),
                         ImGui::GetColorU32(p.Accent), readyTxt);
            ImGui::Dummy(viewportSize);
        }

        // Crisp tactical border + corner L-brackets in Accent
        vdl->AddRect(p0, p1, ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.5f);
        float br = 12.0f * scale;
        ImU32 accentU32 = ImGui::GetColorU32(p.Accent);
        float bt = 2.0f;
        // Top-left
        vdl->AddLine(p0, ImVec2(p0.x + br, p0.y), accentU32, bt);
        vdl->AddLine(p0, ImVec2(p0.x, p0.y + br), accentU32, bt);
        // Top-right
        vdl->AddLine(ImVec2(p1.x - br, p0.y), ImVec2(p1.x, p0.y), accentU32, bt);
        vdl->AddLine(ImVec2(p1.x - 1.0f, p0.y), ImVec2(p1.x - 1.0f, p0.y + br), accentU32, bt);
        // Bottom-left
        vdl->AddLine(ImVec2(p0.x, p1.y - 1.0f), ImVec2(p0.x + br, p1.y - 1.0f), accentU32, bt);
        vdl->AddLine(ImVec2(p0.x, p1.y - br), ImVec2(p0.x, p1.y), accentU32, bt);
        // Bottom-right
        vdl->AddLine(ImVec2(p1.x - br, p1.y - 1.0f), ImVec2(p1.x, p1.y - 1.0f), accentU32, bt);
        vdl->AddLine(ImVec2(p1.x - 1.0f, p1.y - br), ImVec2(p1.x - 1.0f, p1.y), accentU32, bt);

        // Canvas interaction: click-to-inspect, drag-to-rotate, wheel-to-zoom
        s_bViewportHovered = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
        {
            ModelRenderer_TriggerInspect(mdlPath);
            MasterMenu_TriggerInspect();
        }
        if (s_bViewportHovered)
        {
            ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            {
                s_flModelYaw += io.MouseDelta.x * 0.5f;
                s_flModelPitch += io.MouseDelta.y * 0.5f;
            }
            if (io.MouseWheel != 0.0f)
            {
                s_flModelZoom += io.MouseWheel * 0.05f;
                if (s_flModelZoom < 0.4f) s_flModelZoom = 0.4f;
                if (s_flModelZoom > 2.5f) s_flModelZoom = 2.5f;
            }
        }

        // Single-Row Bottom Toolbar (30% | 32% | 38% strictly summing to availW)
        float tbAvailW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float btnGap = 6.0f * scale;
        float usableW = ImMax(30.0f, tbAvailW - btnGap * 2.0f);
        float wReset = floorf(usableW * 0.30f);
        float wInspect = floorf(usableW * 0.32f);
        float wBind = ImMax(10.0f, usableW - wReset - wInspect);
        float btnH = 28.0f * scale;

        if (Tac_Button(Loc("Сброс", "Reset View"), ImVec2(wReset, btnH), TAC_BTN_SECONDARY))
        {
            s_flModelYaw = 0.0f;
            s_flModelPitch = 0.0f;
            s_flModelZoom = 1.0f;
        }

        ImGui::SameLine(0.0f, btnGap);
        if (Tac_Button(Loc("Осмотр", "Inspect"), ImVec2(wInspect, btnH), TAC_BTN_PRIMARY))
        {
            ModelRenderer_TriggerInspect(mdlPath);
            MasterMenu_TriggerInspect();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", Loc("Запустить анимацию осмотра оружия (lookat)",
                                        "Trigger weapon inspect animation (lookat)"));
        }

        ImGui::SameLine(0.0f, btnGap);
        bool bWaitingInspect = (pbWaitingInspectBind && *pbWaitingInspectBind);
        if (bWaitingInspect)
        {
            if (Tac_Button(Loc("Нажмите...##wait_insp", "Press key...##wait_insp"), ImVec2(wBind, btnH), TAC_BTN_DANGER))
            {
                *pbWaitingInspectBind = false;
            }
        }
        else
        {
            char keyDisp[32] = { 0 };
            char bindLabel[64] = { 0 };
            FormatKeyDisplay(g_MasterSettings.inspect_key, keyDisp, sizeof(keyDisp));
            snprintf(bindLabel, sizeof(bindLabel), Loc("Кл: %s##insp_bind", "Key: %s##insp_bind"), keyDisp);
            if (Tac_Button(bindLabel, ImVec2(wBind, btnH), TAC_BTN_DARK))
            {
                if (pbWaitingInspectBind)
                    *pbWaitingInspectBind = true;
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Loc("Кликните для привязки клавиши или кнопки мыши (Mouse 3/4/5) к команде 'lookat'",
                                            "Click to bind a keyboard or mouse button (Mouse 3/4/5) to 'lookat'"));
            }
        }

        // Single-line mouse hint + subtle unobtrusive Left/Right hand switch below toolbar
        const char* hintText = Loc("ЛКМ — вращение / осмотр, колёсико — зум. Клавиша привязывается к 'lookat'.",
                                   "Drag LMB to rotate, click to inspect, wheel to zoom. Key binds to 'lookat'.");
        ImVec2 hintPos = ImGui::GetCursorScreenPos();
        float rowAvailW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
        float handBtnW = 22.0f * scale;
        float handGap = 2.0f * scale;
        float handPadLeft = 8.0f * scale;
        float handGroupW = handBtnW * 2.0f + handGap;
        float hintW = ImMax(20.0f, rowAvailW - handGroupW - handPadLeft);
        float hintH = ImMax(regFont->FontSize + 2.0f * scale, 16.0f * scale);

        ImGui::Dummy(ImVec2(hintW, hintH));
        bool hintHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip);
        bool hintTrunc = false;
        Tac_DrawTruncatedText(vdl, regFont, regFont->FontSize,
                              ImVec2(hintPos.x, hintPos.y + (hintH - regFont->FontSize) * 0.5f),
                              hintW, ImGui::GetColorU32(p.Muted), hintText, &hintTrunc);
        if (hintTrunc && hintHovered)
        {
            ImGui::BeginTooltip();
            ImGui::TextUnformatted(hintText);
            ImGui::EndTooltip();
        }

        // Subtle right-aligned L/R hand toggle (cl_righthand: default right = 1)
        const char* handLbl[2] = { Loc("Л", "L"), Loc("П", "R") };
        float hx0 = hintPos.x + rowAvailW - handGroupW;
        ImGui::PushID("vm_hand_toggle");
        for (int h = 0; h < 2; ++h)
        {
            bool targetRight = (h == 1);
            bool isActive = (bRightHand == targetRight);
            ImVec2 bMin(hx0 + (float)h * (handBtnW + handGap), hintPos.y);
            ImVec2 bMax(bMin.x + handBtnW, bMin.y + hintH);
            ImGui::SetCursorScreenPos(bMin);
            ImGui::PushID(h);
            bool clicked = ImGui::InvisibleButton("##hbtn", ImVec2(handBtnW, hintH));
            bool hovered = ImGui::IsItemHovered();
            ImGui::PopID();

            ImVec4 bgCol = isActive ? ImVec4(p.LineSoft.x, p.LineSoft.y, p.LineSoft.z, 0.85f)
                                    : (hovered ? ImVec4(p.Well.x, p.Well.y, p.Well.z, 0.90f)
                                               : ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImVec4 bdCol = isActive ? p.BorderInk : (hovered ? p.LineSoft : ImVec4(p.LineSoft.x, p.LineSoft.y, p.LineSoft.z, 0.45f));
            ImVec4 fgCol = isActive ? p.Ink : (hovered ? p.InkSoft : p.Muted);
            if (bgCol.w > 0.01f)
                vdl->AddRectFilled(bMin, bMax, ImGui::GetColorU32(bgCol), 2.0f * scale);
            vdl->AddRect(bMin, bMax, ImGui::GetColorU32(bdCol), 2.0f * scale, 0, 1.0f);

            ImFont* hf = isActive ? boldFont : regFont;
            float hfSz = ImMin(hf->FontSize, 10.5f * scale);
            ImVec2 tSz = hf->CalcTextSizeA(hfSz, FLT_MAX, 0.0f, handLbl[h]);
            vdl->AddText(hf, hfSz,
                         ImVec2(bMin.x + (handBtnW - tSz.x) * 0.5f, bMin.y + (hintH - hfSz) * 0.5f),
                         ImGui::GetColorU32(fgCol), handLbl[h]);

            if (hovered)
            {
                ImGui::SetTooltip("%s", targetRight
                                  ? Loc("Правая рука (cl_righthand 1)", "Right hand (cl_righthand 1)")
                                  : Loc("Левая рука (cl_righthand 0)", "Left hand (cl_righthand 0)"));
            }
            if (clicked && !isActive)
            {
                MasterMenu_PlayClickSFX();
                MasterMenu_SetRightHand(targetRight, true);
            }
        }
        ImGui::PopID();
    }
    Tac_EndModuleCard();
}

const char* MasterMenu_GetSkinViewModelPath(const char* weaponId, const char* skinId)
{
    if (!weaponId || !weaponId[0])
        return NULL;

    const char* targetSkin = (skinId && skinId[0]) ? skinId : "default";
    for (int w = 0; w < s_NumWeaponCategories; ++w)
    {
        const WeaponSkinCategory& cat = s_WeaponCategories[w];
        if (strcmp(cat.weaponId, weaponId) != 0)
            continue;

        for (int i = 0; i < cat.skinCount; ++i)
        {
            if (strcmp(cat.skins[i].skinId, targetSkin) == 0)
                return cat.skins[i].mdlPath;
        }
        for (int i = 0; i < cat.skinCount; ++i)
        {
            if (cat.skins[i].collection == SKIN_COL_DEFAULT)
                return cat.skins[i].mdlPath;
        }
        break;
    }
    return NULL;
}

bool MasterMenu_GetSkinPaintInfo(const char* weaponId, const char* skinId, const char** outMdlPath, const char** outPaintPath, unsigned int* outSlotMask)
{
    if (outMdlPath) *outMdlPath = NULL;
    if (outPaintPath) *outPaintPath = NULL;
    if (outSlotMask) *outSlotMask = 0u;
    if (!weaponId || !weaponId[0] || !skinId || !skinId[0] || strcmp(skinId, "default") == 0)
        return false;

    for (int w = 0; w < s_NumWeaponCategories; ++w)
    {
        const WeaponSkinCategory& cat = s_WeaponCategories[w];
        if (strcmp(cat.weaponId, weaponId) != 0)
            continue;

        for (int i = 0; i < cat.skinCount; ++i)
        {
            if (strcmp(cat.skins[i].skinId, skinId) == 0)
            {
                if (!cat.skins[i].paintPath || cat.skins[i].paintSlotMask == 0u)
                    return false;
                if (outMdlPath) *outMdlPath = cat.skins[i].mdlPath;
                if (outPaintPath) *outPaintPath = cat.skins[i].paintPath;
                if (outSlotMask) *outSlotMask = cat.skins[i].paintSlotMask;
                return true;
            }
        }
        break;
    }
    return false;
}
