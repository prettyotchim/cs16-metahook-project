#if defined _metadrawer_included
    #endinput
#endif
#define _metadrawer_included

#pragma reqlib metadrawer
#if !defined AMXMODX_NOAUTOLOAD
    #pragma loadlib metadrawer
#endif

enum eFontStyle {
    FS_NORMAL = 0,
    FS_BOLD = 1,
    FS_ITALIC = 2,
    FS_UNDERLINE = 4
};

enum eFontWeight {
    FW_NORMAL = 400,
    FW_BOLD = 700
};

// Screen resolution
native md_getscreenwidth(id);
native md_getscreenheight(id);
native md_getvideorenderer(id);

// Fonts and text
native md_loadfontfile(const font_path[]);
native md_initfont(font_id, const font_name[], font_size, font_style = 0, font_weight = 400);
native md_drawtext(id, channel, Float:x, Float:y, const text[], r, g, b, alpha, align = 0, font_id = 0, Float:fade_in = 0.0, Float:fade_out = 0.0, Float:hold_time = 0.0);

enum eDrawingType {
    DRAW_IMAGE = 1,
    DRAW_SPRITE = 2,
    DRAW_BINK = 3,
    DRAW_SHAPE = 4,
    DRAW_ICON_RADAR = 5,
    DRAW_FOLLOW_ICON = 6
};

// Images and rectangles
native md_loadimage(const image_path[]);
native md_drawimage(id, channel, Float:x, Float:y, const image_name[], r, g, b, alpha, center_x = 0, center_y = 0, Float:fade_in = 0.0, Float:fade_out = 0.0, Float:hold_time = 0.0);
native md_drawrectangle(id, channel, width, height, Float:x, Float:y, center_x = 0, center_y = 0, r = 255, g = 255, b = 255, alpha = 255, Float:fade_in = 0.0, Float:fade_out = 0.0, Float:hold_time = 0.0, flags = 0);

// Sprites and animations
native md_loadsprite(const sprite_path[]);
native md_drawsprite(id, channel, Float:x, Float:y, const sprite_name[], r, g, b, alpha, center_x = 0, center_y = 0, Float:fade_in = 0.0, Float:fade_out = 0.0, Float:hold_time = 0.0);
native md_playsprite(id, channel, Float:x, Float:y, const sprite_name[], r, g, b, alpha, center_x = 0, center_y = 0, Float:fade_in = 0.0, Float:fade_out = 0.0, Float:hold_time = 0.0, frame = 0, Float:rate = 1.0);

// Bink video
native md_loadbink(const bink_path[]);
native md_playbink(id, channel, Float:x, Float:y, const bink_name[], r, g, b, alpha, center_x = 0, center_y = 0, Float:fade_in = 0.0, Float:fade_out = 0.0, Float:hold_time = 0.0, loop = 0);

// Radar and entities
native md_drawradar(id, Float:x, Float:y, radius, alpha);
native md_drawspriteonradar(id, sprite_id, Float:x, Float:y);
native md_drawentitysprite(id, entity, sprite_id, Float:x, Float:y);

// Utility / Display
native md_showteammatename(id, show);
native md_showextraammo(id, show);
native md_setviewentitybody(id, body);
native md_removedrawing(id, type, channel);
