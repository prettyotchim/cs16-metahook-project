#include "tab_weapons_bots.h"
#include "gui_common.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "master_menu.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <GL/gl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unordered_map>
#include <vector>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

// -----------------------------------------------------------------------------
// GoldSrc IDSP v2 Sprite Loader (170x45 weapon_*.txt bucket HUD icons)
// -----------------------------------------------------------------------------
#pragma pack(push, 1)
struct dsprite_header_t
{
    char  ident[4]; // "IDSP"
    int   version;  // 2
    int   type;
    int   texFormat; // 0=normal, 1=additive, 2=indexalpha, 3=alphtest
    float boundingradius;
    int   width;
    int   height;
    int   numframes;
    float beamlength;
    int   synchtype;
};

struct dspriteframe_t
{
    int origin[2];
    int width;
    int height;
};
#pragma pack(pop)

struct WeaponSpriteSheet
{
    GLuint texId;
    int width;
    int height;
    bool attempted;
};

static std::unordered_map<std::string, WeaponSpriteSheet> s_WeaponSpriteCache;

static const WeaponSpriteSheet& GetWeaponSpriteSheet(const char* sprName)
{
    static const WeaponSpriteSheet s_Empty = { 0, 0, 0, true };
    if (!sprName || !sprName[0])
        return s_Empty;

    auto it = s_WeaponSpriteCache.find(sprName);
    if (it != s_WeaponSpriteCache.end())
        return it->second;

    WeaponSpriteSheet sheet = { 0, 0, 0, true };

    char path[260];
    snprintf(path, sizeof(path), "cstrike/sprites/%s.spr", sprName);
    FILE* f = fopen(path, "rb");
    if (!f)
    {
        snprintf(path, sizeof(path), "sprites/%s.spr", sprName);
        f = fopen(path, "rb");
    }

    if (!f)
    {
        s_WeaponSpriteCache[sprName] = sheet;
        return s_WeaponSpriteCache[sprName];
    }

    fseek(f, 0, SEEK_END);
    long fileSize = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (fileSize < (long)sizeof(dsprite_header_t) + 8 || fileSize > 8 * 1024 * 1024)
    {
        fclose(f);
        s_WeaponSpriteCache[sprName] = sheet;
        return s_WeaponSpriteCache[sprName];
    }

    std::vector<unsigned char> data((size_t)fileSize);
    if (fread(data.data(), 1, (size_t)fileSize, f) != (size_t)fileSize)
    {
        fclose(f);
        s_WeaponSpriteCache[sprName] = sheet;
        return s_WeaponSpriteCache[sprName];
    }
    fclose(f);

    const dsprite_header_t* hdr = (const dsprite_header_t*)data.data();
    if (memcmp(hdr->ident, "IDSP", 4) != 0 || hdr->version != 2 || hdr->numframes < 1)
    {
        s_WeaponSpriteCache[sprName] = sheet;
        return s_WeaponSpriteCache[sprName];
    }

    size_t offset = sizeof(dsprite_header_t);
    if (offset + 2 > data.size())
    {
        s_WeaponSpriteCache[sprName] = sheet;
        return s_WeaponSpriteCache[sprName];
    }

    unsigned short palCount = *(const unsigned short*)(data.data() + offset);
    offset += 2;
    if (palCount == 0 || palCount > 256 || offset + (size_t)palCount * 3 > data.size())
    {
        s_WeaponSpriteCache[sprName] = sheet;
        return s_WeaponSpriteCache[sprName];
    }

    const unsigned char* pal = data.data() + offset;
    offset += (size_t)palCount * 3;

    if (offset + 4 > data.size())
    {
        s_WeaponSpriteCache[sprName] = sheet;
        return s_WeaponSpriteCache[sprName];
    }

    int group = *(const int*)(data.data() + offset);
    offset += 4;
    if (group != 0)
    {
        if (offset + 4 > data.size())
        {
            s_WeaponSpriteCache[sprName] = sheet;
            return s_WeaponSpriteCache[sprName];
        }
        int numGroupFrames = *(const int*)(data.data() + offset);
        offset += 4;
        if (numGroupFrames <= 0 || offset + (size_t)numGroupFrames * 4 > data.size())
        {
            s_WeaponSpriteCache[sprName] = sheet;
            return s_WeaponSpriteCache[sprName];
        }
        offset += (size_t)numGroupFrames * 4;
    }

    if (offset + sizeof(dspriteframe_t) > data.size())
    {
        s_WeaponSpriteCache[sprName] = sheet;
        return s_WeaponSpriteCache[sprName];
    }

    const dspriteframe_t* frame = (const dspriteframe_t*)(data.data() + offset);
    offset += sizeof(dspriteframe_t);

    int w = frame->width;
    int h = frame->height;
    if (w <= 0 || h <= 0 || w > 2048 || h > 2048 || offset + (size_t)w * (size_t)h > data.size())
    {
        s_WeaponSpriteCache[sprName] = sheet;
        return s_WeaponSpriteCache[sprName];
    }

    const unsigned char* pixels = data.data() + offset;
    std::vector<unsigned char> rgba((size_t)w * (size_t)h * 4);

    for (int i = 0; i < w * h; ++i)
    {
        unsigned char idx = pixels[i];
        if (idx >= palCount)
        {
            rgba[i * 4 + 0] = 0;
            rgba[i * 4 + 1] = 0;
            rgba[i * 4 + 2] = 0;
            rgba[i * 4 + 3] = 0;
            continue;
        }

        unsigned char r = pal[idx * 3 + 0];
        unsigned char g = pal[idx * 3 + 1];
        unsigned char b = pal[idx * 3 + 2];

        if (hdr->texFormat == 1) // SPR_ADDITIVE (640hud*.spr)
        {
            int lum = ImMax((int)r, ImMax((int)g, (int)b));
            unsigned char alpha = 0;
            if (idx != 0 && lum > 42)
                alpha = (unsigned char)((lum - 42) * 255 / (255 - 42));
            rgba[i * 4 + 0] = 255;
            rgba[i * 4 + 1] = 255;
            rgba[i * 4 + 2] = 255;
            rgba[i * 4 + 3] = alpha;
        }
        else if (hdr->texFormat == 3) // SPR_ALPHTEST
        {
            if (idx == 255)
            {
                rgba[i * 4 + 0] = 0;
                rgba[i * 4 + 1] = 0;
                rgba[i * 4 + 2] = 0;
                rgba[i * 4 + 3] = 0;
            }
            else
            {
                rgba[i * 4 + 0] = r;
                rgba[i * 4 + 1] = g;
                rgba[i * 4 + 2] = b;
                rgba[i * 4 + 3] = 255;
            }
        }
        else
        {
            rgba[i * 4 + 0] = r;
            rgba[i * 4 + 1] = g;
            rgba[i * 4 + 2] = b;
            rgba[i * 4 + 3] = 255;
        }
    }

    GLint lastTex = 0;
    GLint lastUnpack = 4;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &lastTex);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &lastUnpack);

    GLuint texId = 0;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

    glBindTexture(GL_TEXTURE_2D, (GLuint)lastTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, lastUnpack);

    sheet.texId = texId;
    sheet.width = w;
    sheet.height = h;
    s_WeaponSpriteCache[sprName] = sheet;
    return s_WeaponSpriteCache[sprName];
}

void ClearWeaponSpriteCache(void)
{
    for (auto& pair : s_WeaponSpriteCache)
    {
        if (pair.second.texId != 0)
            glDeleteTextures(1, &pair.second.texId);
    }
    s_WeaponSpriteCache.clear();
}

// -----------------------------------------------------------------------------
// Weapon Catalog (Exact 7 Primaries & 3 Pistols matching csdm_core / modes)
// -----------------------------------------------------------------------------
struct WeaponIconDef
{
    const char* name;
    const char* sprName;
    int x;
    int y;
    int w;
    int h;
};

static const WeaponIconDef s_PrimaryWeapons[7] = {
    { "M4A1",       "640hud2",  0,  45, 170, 45 },
    { "AK-47",      "640hud10", 0,   0, 170, 45 },
    { "AWP",        "640hud2",  0, 135, 170, 45 },
    { "Scout",      "640hud12", 0,  45, 170, 45 },
    { "FAMAS",      "640hud17", 0,  90, 170, 45 },
    { "MP5",        "640hud1",  0, 180, 170, 45 },
    { "M3 Super90", "640hud1",  0, 135, 170, 45 }
};

static const WeaponIconDef s_SecondaryWeapons[3] = {
    { "Desert Eagle", "640hud10", 0, 90, 170, 45 },
    { "USP",          "640hud1",  0, 90, 170, 45 },
    { "Glock 18",     "640hud1",  0, 45, 170, 45 }
};

// GunGame weapon pool bitmasks (aligned 1:1 with csdm_core.sma g_ArmsRaceWeapons)
// Bits 0..6 = primaries, bits 7..9 = pistols (Deagle, USP, Glock 18), bit 10 = Knife
static const int GG_MASK_PRIMARIES = 0x07F;
static const int GG_MASK_PISTOLS   = 0x380;
static const int GG_MASK_KNIFE     = 0x400;
static const int GG_MASK_ALL       = 0x7FF;

static int CountPoolBits(int mask)
{
    mask &= GG_MASK_ALL;
    int c = 0;
    while (mask)
    {
        c += (mask & 1);
        mask >>= 1;
    }
    return c;
}

static void SendGunGameConfig(bool bEnabled, int mask, int rifleKills, int sniperKills)
{
    mask &= GG_MASK_ALL;
    if (mask == 0) mask = GG_MASK_ALL;
    rifleKills = ImClamp(rifleKills, 1, 10);
    sniperKills = ImClamp(sniperKills, 1, 10);

    char cmd[112];
    snprintf(cmd, sizeof(cmd), "csdm_set_gungame_cfg %d %d %d %d", bEnabled ? 1 : 0, mask, rifleKills, sniperKills);
    ExecCmd(cmd);
}

static const char* FormatKillBadge(int kills, char* buf, size_t bufSz)
{
    if (g_MasterSettings.language == 1)
    {
        snprintf(buf, bufSz, (kills == 1) ? "1 KILL" : "%d KILLS", kills);
    }
    else
    {
        const char* word = "КИЛЛОВ";
        if (kills == 1)
            word = "КИЛЛ";
        else if (kills >= 2 && kills <= 4)
            word = "КИЛЛА";
        snprintf(buf, bufSz, "%d %s", kills, word);
    }
    return buf;
}

static bool DrawGunGameHeroButton(bool isOn, float w, float h, float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton("##GunGameHeroToggle", ImVec2(w, h));
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();

    if (pressed)
        MasterMenu_PlayClickSFX();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 rMax(pos.x + w, pos.y + h);

    // Crisp hard offset shadow
    if (!held)
    {
        float sh = 2.0f * scale;
        dl->AddRectFilled(ImVec2(pos.x + sh, pos.y + sh),
                          ImVec2(rMax.x + sh, rMax.y + sh),
                          ImGui::GetColorU32(p.ShadowHard));
    }

    bool bDark = MasterTheme_IsDark();
    ImVec4 fillCol, borderCol, titleCol, subCol, stripeCol, badgeBg, badgeFg, badgeBorder;
    if (isOn)
    {
        fillCol = held ? p.AccentDark : (hovered ? p.AccentHover : p.Accent);
        borderCol = p.BorderInk;
        titleCol = p.AccentText;
        subCol = ImVec4(p.AccentText.x, p.AccentText.y, p.AccentText.z, bDark ? 0.80f : 0.90f);
        stripeCol = p.AccentText;
        badgeBg = p.HeaderBg;
        badgeFg = bDark ? p.Accent : p.HeaderText;
        badgeBorder = p.HeaderBg;
    }
    else
    {
        ImVec4 offBase = bDark ? ImVec4(0.135f, 0.165f, 0.215f, 1.0f) : p.HeaderBg;
        ImVec4 offHov  = bDark ? ImVec4(0.175f, 0.212f, 0.275f, 1.0f) : ImVec4(0.115f, 0.128f, 0.148f, 1.0f);
        fillCol = held ? p.Well : (hovered ? offHov : offBase);
        borderCol = hovered ? p.Accent : p.BorderInk;
        titleCol = p.HeaderText;
        subCol = ImVec4(0.76f, 0.80f, 0.84f, 1.0f);
        stripeCol = p.Accent;
        badgeBg = bDark ? p.Well : ImVec4(0.15f, 0.17f, 0.20f, 1.0f);
        badgeFg = hovered ? p.HeaderText : ImVec4(0.78f, 0.82f, 0.86f, 1.0f);
        badgeBorder = hovered ? p.Accent : ImVec4(0.32f, 0.36f, 0.42f, 1.0f);
    }

    dl->AddRectFilled(pos, rMax, ImGui::GetColorU32(fillCol));
    // Left vertical indicator stripe
    float stripeW = 4.5f * scale;
    dl->AddRectFilled(pos, ImVec2(pos.x + stripeW, rMax.y), ImGui::GetColorU32(stripeCol));

    if (!held && !isOn)
    {
        dl->AddLine(ImVec2(pos.x + stripeW, pos.y + 1.0f),
                    ImVec2(rMax.x - 1.0f, pos.y + 1.0f),
                    ImGui::GetColorU32(p.Bevel), 1.0f);
    }
    dl->AddRect(pos, rMax, ImGui::GetColorU32(borderCol), 0.0f, 0, (isOn || hovered) ? 1.8f : 1.5f);

    // Compact geometric ascending-tier icon (representing GunGame progression)
    float iconBoxW = 24.0f * scale;
    float ix = pos.x + stripeW + 10.0f * scale;
    float icy = pos.y + h * 0.5f;
    float barW = 4.5f * scale;
    float barGap = 3.0f * scale;
    float bBase = icy + 8.0f * scale;
    ImU32 iconCol = ImGui::GetColorU32(isOn ? p.AccentText : p.Accent);
    dl->AddRectFilled(ImVec2(ix, bBase - 6.0f * scale), ImVec2(ix + barW, bBase), iconCol);
    dl->AddRectFilled(ImVec2(ix + barW + barGap, bBase - 11.0f * scale), ImVec2(ix + barW * 2.0f + barGap, bBase), iconCol);
    dl->AddRectFilled(ImVec2(ix + (barW + barGap) * 2.0f, bBase - 16.0f * scale), ImVec2(ix + barW * 3.0f + barGap * 2.0f, bBase), iconCol);

    // Right status pill badge [ ВКЛ ] / [ ВЫКЛ ]
    const char* badgeTxt = isOn ? Loc("ВКЛ", "ON") : Loc("ВЫКЛ", "OFF");
    float badgeFontSize = ImMin(monoBold->FontSize, 12.0f * scale);
    ImVec2 bTxtSz = monoBold->CalcTextSizeA(badgeFontSize, FLT_MAX, 0.0f, badgeTxt);
    float dotR = isOn ? 3.5f * scale : 0.0f;
    float dotGap = isOn ? 6.0f * scale : 0.0f;
    float badgePadX = 10.0f * scale;
    float badgeW = ImMax(56.0f * scale, bTxtSz.x + badgePadX * 2.0f + (isOn ? (dotR * 2.0f + dotGap) : 0.0f));
    float badgeH = 24.0f * scale;
    float bx0 = rMax.x - 12.0f * scale - badgeW;
    float by0 = pos.y + (h - badgeH) * 0.5f;

    dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + badgeW, by0 + badgeH), ImGui::GetColorU32(badgeBg));
    dl->AddRect(ImVec2(bx0, by0), ImVec2(bx0 + badgeW, by0 + badgeH), ImGui::GetColorU32(badgeBorder), 0.0f, 0, 1.2f);

    float innerContentW = bTxtSz.x + (isOn ? (dotR * 2.0f + dotGap) : 0.0f);
    float cx = bx0 + (badgeW - innerContentW) * 0.5f;
    if (isOn)
    {
        float pulse = 0.65f + 0.35f * sinf((float)ImGui::GetTime() * 5.0f);
        ImVec4 dotCol(badgeFg.x, badgeFg.y, badgeFg.z, pulse);
        dl->AddCircleFilled(ImVec2(cx + dotR, by0 + badgeH * 0.5f), dotR, ImGui::GetColorU32(dotCol));
        cx += dotR * 2.0f + dotGap;
    }
    dl->AddText(monoBold, badgeFontSize,
                ImVec2(floorf(cx), floorf(by0 + (badgeH - badgeFontSize) * 0.5f)),
                ImGui::GetColorU32(badgeFg), badgeTxt);

    // Title & concise subtitle
    float tx = ix + iconBoxW + 6.0f * scale;
    float maxTxtW = ImMax(20.0f, bx0 - tx - 10.0f * scale);
    float titleSize = ImMin(boldFont->FontSize + 1.0f * scale, 15.0f * scale);
    float subSize = ImMin(regFont->FontSize, 11.2f * scale);
    float blockH = titleSize + subSize + 2.0f * scale;
    float ty = floorf(pos.y + (h - blockH) * 0.5f);

    const char* title = Loc("ГОНКА ВООРУЖЕНИЙ", "GUN GAME / ARMS RACE");
    const char* sub = isOn
        ? Loc("Только для вас  •  Кликайте по карточкам ниже", "Personal only  •  Click cards below to toggle")
        : Loc("Только для вас  •  Нажмите, чтобы выбрать пул оружия", "Personal only  •  Click to customize weapon pool");

    Tac_DrawTruncatedText(dl, boldFont, titleSize, ImVec2(tx, ty), maxTxtW, ImGui::GetColorU32(titleCol), title);
    Tac_DrawTruncatedText(dl, regFont, subSize, ImVec2(tx, ty + titleSize + 2.0f * scale), maxTxtW, ImGui::GetColorU32(subCol), sub);

    return pressed;
}

static bool DrawPoolPresetPill(const char* id, const char* label, bool isActive, float w, float h, float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = ImGui::GetFont();

    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(id, ImVec2(w, h));
    bool hovered = ImGui::IsItemHovered();
    if (pressed)
        MasterMenu_PlayClickSFX();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec4 fillCol = isActive ? p.Accent : (hovered ? p.PanelHi : p.Well);
    ImVec4 borderCol = (isActive || hovered) ? p.Accent : p.BorderInk;
    ImVec4 textCol = isActive ? p.AccentText : (hovered ? p.Ink : p.InkSoft);

    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), ImGui::GetColorU32(fillCol));
    dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), ImGui::GetColorU32(borderCol), 0.0f, 0, isActive ? 1.4f : 1.0f);

    float fontSize = ImMin(boldFont->FontSize, 11.5f * scale);
    ImVec2 sz = boldFont->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, label);
    dl->AddText(boldFont, fontSize,
                ImVec2(floorf(pos.x + (w - sz.x) * 0.5f), floorf(pos.y + (h - fontSize) * 0.5f)),
                ImGui::GetColorU32(textCol), label);

    return pressed;
}

static bool DrawWeaponCardGrid(const char* gridId, const WeaponIconDef* items, int count, int cols,
                               int* currentIdx, float cardH, float scale,
                               bool* pM4Silencer = nullptr, bool* pM4SilencerChanged = nullptr,
                               bool multiSelectMode = false, int* pPoolMask = nullptr, int bitOffset = 0)
{
    if (!items || count <= 0 || cols <= 0)
        return false;
    if (multiSelectMode ? (pPoolMask == nullptr) : (currentIdx == nullptr))
        return false;

    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;

    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float gap = 7.0f * scale;
    float cardW = floorf((availW - gap * (float)(cols - 1)) / (float)cols);
    if (cardW < 40.0f * scale) cardW = 40.0f * scale;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool changed = false;

    ImGui::PushID(gridId);
    for (int i = 0; i < count; ++i)
    {
        int col = i % cols;
        if (col > 0)
            ImGui::SameLine(0.0f, gap);

        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 endPos(pos.x + cardW, pos.y + cardH);
        bool hasM4SilToggle = (pM4Silencer != nullptr && strcmp(items[i].name, "M4A1") == 0);
        float labelStripH = 17.0f * scale;
        int bitMask = 1 << (bitOffset + i);

        ImGui::PushID(i);
        // Reserve independent checkbox hit-zone in bottom-right of M4A1 card before the main card button
        bool silHovered = false;
        ImVec2 silBoxMin(0, 0), silBoxMax(0, 0);
        ImVec2 silHitMin(0, 0), silHitMax(0, 0);
        const char* silLbl = Loc("Глушитель", "Silencer");
        ImFont* silFont = regFont;
        float silFontSize = ImMin(silFont->FontSize, 10.8f * scale);
        if (hasM4SilToggle)
        {
            ImVec2 silSz = silFont->CalcTextSizeA(silFontSize, FLT_MAX, 0.0f, silLbl);
            float cbSz = 11.0f * scale;
            float cbGap = 4.0f * scale;
            float padR = 7.0f * scale;
            float totalSilW = cbSz + cbGap + silSz.x;
            float hitH = labelStripH + 2.0f * scale;
            silHitMin = ImVec2(endPos.x - totalSilW - padR - 4.0f * scale, endPos.y - hitH);
            silHitMax = ImVec2(endPos.x - 1.0f, endPos.y - 1.0f);
            float cbX = endPos.x - totalSilW - padR;
            float cbY = endPos.y - labelStripH + (labelStripH - cbSz) * 0.5f - 1.0f * scale;
            silBoxMin = ImVec2(cbX, cbY);
            silBoxMax = ImVec2(cbX + cbSz, cbY + cbSz);

            ImGui::SetCursorScreenPos(silHitMin);
            bool silClicked = ImGui::InvisibleButton("##m4_sil_cb", ImVec2(silHitMax.x - silHitMin.x, silHitMax.y - silHitMin.y));
            silHovered = ImGui::IsItemHovered();
            if (silClicked)
            {
                MasterMenu_PlayClickSFX();
                *pM4Silencer = !(*pM4Silencer);
                if (pM4SilencerChanged) *pM4SilencerChanged = true;
            }
            if (silHovered)
            {
                ImGui::SetTooltip("%s", Loc("Выдавать M4A1 с глушителем после каждого респавна",
                                            "Equip M4A1 with silencer on every respawn"));
            }
            ImGui::SetCursorScreenPos(pos);
        }

        bool clicked = ImGui::InvisibleButton("##wpn_card", ImVec2(cardW, cardH));
        bool hovered = ImGui::IsItemHovered() && !silHovered;
        bool held = ImGui::IsItemActive() && !silHovered;
        bool isActive = multiSelectMode ? ((*pPoolMask & bitMask) != 0) : (*currentIdx == i);
        bool blockedLastWeapon = false;

        if (clicked)
        {
            if (multiSelectMode)
            {
                if (isActive && CountPoolBits(*pPoolMask) <= 1)
                {
                    blockedLastWeapon = true;
                }
                else
                {
                    MasterMenu_PlayClickSFX();
                    *pPoolMask ^= bitMask;
                    isActive = ((*pPoolMask & bitMask) != 0);
                    changed = true;
                }
            }
            else
            {
                MasterMenu_PlayClickSFX();
                if (*currentIdx != i)
                {
                    *currentIdx = i;
                    changed = true;
                }
            }
        }

        // Shadow
        if (!held)
        {
            float sh = 2.0f * scale;
            dl->AddRectFilled(ImVec2(pos.x + sh, pos.y + sh),
                              ImVec2(endPos.x + sh, endPos.y + sh),
                              ImGui::GetColorU32(p.ShadowHard));
        }

        ImVec4 fillCol, borderCol, iconTint, labelCol;
        if (multiSelectMode)
        {
            if (isActive)
            {
                float tintT = held ? 0.28f : (hovered ? 0.22f : 0.14f);
                fillCol = ImVec4(
                    p.PanelHi.x + (p.Accent.x - p.PanelHi.x) * tintT,
                    p.PanelHi.y + (p.Accent.y - p.PanelHi.y) * tintT,
                    p.PanelHi.z + (p.Accent.z - p.PanelHi.z) * tintT,
                    1.0f
                );
                borderCol = hovered ? p.AccentHover : p.Accent;
                iconTint = p.Ink;
                labelCol = p.Ink;
            }
            else
            {
                fillCol = hovered ? p.Panel : p.Well;
                borderCol = hovered ? p.Accent : p.BorderInk;
                float a = hovered ? 0.65f : 0.34f;
                iconTint = ImVec4(p.InkSoft.x, p.InkSoft.y, p.InkSoft.z, a);
                labelCol = ImVec4(p.Muted.x, p.Muted.y, p.Muted.z, hovered ? 0.90f : 0.60f);
            }
        }
        else
        {
            if (isActive)
            {
                fillCol = held ? p.AccentDark : (hovered ? p.AccentHover : p.Accent);
                borderCol = p.BorderInk;
                iconTint = p.AccentText;
                labelCol = p.AccentText;
            }
            else
            {
                fillCol = held ? p.Well : (hovered ? p.PanelHi : p.Well);
                borderCol = hovered ? p.Accent : p.BorderInk;
                iconTint = hovered ? p.Ink : p.InkSoft;
                labelCol = hovered ? p.Ink : p.InkSoft;
            }
        }

        dl->AddRectFilled(pos, endPos, ImGui::GetColorU32(fillCol));
        if (isActive)
        {
            ImVec4 stripeCol = multiSelectMode ? p.Accent : p.AccentText;
            dl->AddRectFilled(pos, ImVec2(pos.x + 3.5f * scale, endPos.y), ImGui::GetColorU32(stripeCol));
        }
        dl->AddRect(pos, endPos, ImGui::GetColorU32(borderCol), 0.0f, 0, isActive ? (multiSelectMode ? 1.8f : 1.5f) : 1.0f);

        // Render CS 1.6 HUD sprite icon in upper area, label in bottom strip
        float iconAreaH = ImMax(16.0f * scale, cardH - labelStripH - 3.0f * scale);

        const WeaponSpriteSheet& sheet = GetWeaponSpriteSheet(items[i].sprName);
        if (sheet.texId != 0 && sheet.width > 0 && sheet.height > 0)
        {
            float padX = (cols >= 4) ? (6.0f * scale) : (8.0f * scale);
            float padY = 4.0f * scale;
            float maxIconW = ImMax(12.0f, cardW - padX * 2.0f);
            float maxIconH = ImMax(10.0f, iconAreaH - padY);

            float aspect = (float)items[i].w / (float)items[i].h; // 170 / 45
            float drawW = maxIconW;
            float drawH = drawW / aspect;
            if (drawH > maxIconH)
            {
                drawH = maxIconH;
                drawW = drawH * aspect;
            }

            float ix0 = floorf(pos.x + (cardW - drawW) * 0.5f);
            float iy0 = floorf(pos.y + padY + (maxIconH - drawH) * 0.5f);
            ImVec2 uv0((float)items[i].x / (float)sheet.width, (float)items[i].y / (float)sheet.height);
            ImVec2 uv1((float)(items[i].x + items[i].w) / (float)sheet.width, (float)(items[i].y + items[i].h) / (float)sheet.height);

            dl->AddImage((ImTextureID)(intptr_t)sheet.texId,
                         ImVec2(ix0, iy0), ImVec2(ix0 + drawW, iy0 + drawH),
                         uv0, uv1, ImGui::GetColorU32(iconTint));

            // Bottom weapon name
            ImFont* lblFont = isActive ? boldFont : regFont;
            float lblSize = ImMin(lblFont->FontSize, (cols >= 4 ? 11.4f : 12.2f) * scale);
            ImVec2 txtSz = lblFont->CalcTextSizeA(lblSize, FLT_MAX, 0.0f, items[i].name);
            float ty = floorf(endPos.y - labelStripH + (labelStripH - lblSize) * 0.5f - 1.0f * scale);
            if (hasM4SilToggle)
            {
                // Left-align M4A1 label cleanly so silencer checkbox sits neatly on the right
                float tx = pos.x + 8.0f * scale;
                float maxTxtW = ImMax(8.0f, (silBoxMin.x - tx) - 6.0f * scale);
                Tac_DrawTruncatedText(dl, lblFont, lblSize, ImVec2(tx, ty), maxTxtW, ImGui::GetColorU32(labelCol), items[i].name);

                bool solidAccentBg = (isActive && !multiSelectMode);
                ImVec4 sepCol = solidAccentBg
                    ? ImVec4(p.AccentText.x, p.AccentText.y, p.AccentText.z, 0.28f)
                    : ImVec4(p.LineSoft.x, p.LineSoft.y, p.LineSoft.z, 0.7f);
                dl->AddLine(ImVec2(pos.x + (isActive ? 4.0f * scale : 1.0f), endPos.y - labelStripH - 1.0f),
                            ImVec2(endPos.x - 1.0f, endPos.y - labelStripH - 1.0f),
                            ImGui::GetColorU32(sepCol), 1.0f);

                bool silOn = *pM4Silencer;
                ImVec4 cbBg = silOn
                    ? (solidAccentBg ? p.AccentText : p.Accent)
                    : (solidAccentBg ? ImVec4(0.0f, 0.0f, 0.0f, 0.22f) : p.Panel);
                ImVec4 cbBorder = (silHovered || silOn)
                    ? (solidAccentBg ? p.AccentText : p.Accent)
                    : (solidAccentBg ? ImVec4(p.AccentText.x, p.AccentText.y, p.AccentText.z, 0.75f) : p.BorderInk);
                ImVec4 cbTick = solidAccentBg ? p.Accent : p.AccentText;

                dl->AddRectFilled(silBoxMin, silBoxMax, ImGui::GetColorU32(cbBg), 2.0f * scale);
                dl->AddRect(silBoxMin, silBoxMax, ImGui::GetColorU32(cbBorder), 2.0f * scale, 0, silHovered ? 1.6f : 1.2f);
                if (silOn)
                {
                    float cx0 = silBoxMin.x + 2.2f * scale;
                    float cy0 = silBoxMin.y + (silBoxMax.y - silBoxMin.y) * 0.52f;
                    float cx1 = silBoxMin.x + (silBoxMax.x - silBoxMin.x) * 0.42f;
                    float cy1 = silBoxMax.y - 2.4f * scale;
                    float cx2 = silBoxMax.x - 2.0f * scale;
                    float cy2 = silBoxMin.y + 2.4f * scale;
                    dl->AddLine(ImVec2(cx0, cy0), ImVec2(cx1, cy1), ImGui::GetColorU32(cbTick), 1.6f * scale);
                    dl->AddLine(ImVec2(cx1, cy1), ImVec2(cx2, cy2), ImGui::GetColorU32(cbTick), 1.6f * scale);
                }

                ImVec4 silTxtCol = solidAccentBg
                    ? p.AccentText
                    : ((silOn || silHovered) ? p.Ink : p.InkSoft);
                float sty = floorf(endPos.y - labelStripH + (labelStripH - silFontSize) * 0.5f - 1.0f * scale);
                dl->AddText(silFont, silFontSize, ImVec2(silBoxMax.x + 4.0f * scale, sty), ImGui::GetColorU32(silTxtCol), silLbl);
            }
            else
            {
                float maxTxtW = ImMax(8.0f, cardW - 10.0f * scale);
                float tx = (txtSz.x <= maxTxtW) ? floorf(pos.x + (cardW - txtSz.x) * 0.5f) : (pos.x + 5.0f * scale);
                Tac_DrawTruncatedText(dl, lblFont, lblSize, ImVec2(tx, ty), maxTxtW, ImGui::GetColorU32(labelCol), items[i].name);
            }
        }
        else
        {
            ImFont* lblFont = isActive ? boldFont : regFont;
            ImVec2 txtSz = lblFont->CalcTextSizeA(lblFont->FontSize, FLT_MAX, 0.0f, items[i].name);
            float maxTxtW = ImMax(8.0f, cardW - 12.0f * scale);
            float tx = (txtSz.x <= maxTxtW) ? floorf(pos.x + (cardW - txtSz.x) * 0.5f) : (pos.x + 6.0f * scale);
            float ty = floorf(pos.y + (cardH - txtSz.y) * 0.5f);
            Tac_DrawTruncatedText(dl, lblFont, lblFont->FontSize, ImVec2(tx, ty), maxTxtW, ImGui::GetColorU32(labelCol), items[i].name);
        }

        // Top-right crisp checkmark square in GunGame multi-select pool mode
        if (multiSelectMode)
        {
            float chkSz = 12.5f * scale;
            float cx0 = endPos.x - chkSz - 5.0f * scale;
            float cy0 = pos.y + 4.5f * scale;
            ImVec2 cMin(cx0, cy0);
            ImVec2 cMax(cx0 + chkSz, cy0 + chkSz);

            ImVec4 cBg = isActive ? p.Accent : p.HeaderBg;
            ImVec4 cBorder = isActive ? p.Accent : (hovered ? p.Accent : p.BorderInk);
            dl->AddRectFilled(cMin, cMax, ImGui::GetColorU32(cBg), 1.5f * scale);
            dl->AddRect(cMin, cMax, ImGui::GetColorU32(cBorder), 1.5f * scale, 0, 1.1f);

            if (isActive)
            {
                ImU32 tickU32 = ImGui::GetColorU32(p.AccentText);
                dl->AddLine(ImVec2(cMin.x + 2.5f * scale, cMin.y + chkSz * 0.52f),
                            ImVec2(cMin.x + chkSz * 0.42f, cMax.y - 2.6f * scale),
                            tickU32, 1.7f * scale);
                dl->AddLine(ImVec2(cMin.x + chkSz * 0.42f, cMax.y - 2.6f * scale),
                            ImVec2(cMax.x - 2.3f * scale, cMin.y + 2.7f * scale),
                            tickU32, 1.7f * scale);
            }
        }

        if (hovered)
        {
            if (multiSelectMode)
            {
                if (blockedLastWeapon || (isActive && CountPoolBits(*pPoolMask) <= 1))
                {
                    ImGui::SetTooltip("%s", Loc("В пуле должно остаться хотя бы 1 оружие",
                                                "At least 1 weapon must stay in the pool"));
                }
                else
                {
                    ImGui::SetTooltip("%s — %s", items[i].name,
                                      isActive ? Loc("В пуле (клик — убрать)", "In pool (click to remove)")
                                               : Loc("Отключено (клик — добавить)", "Excluded (click to include)"));
                }
            }
            else
            {
                ImGui::SetTooltip("%s", items[i].name);
            }
        }

        ImGui::PopID();
    }
    ImGui::PopID();

    return changed;
}

// -----------------------------------------------------------------------------
// Bot-Add Click Feedback Ring Buffer
// -----------------------------------------------------------------------------
struct BotAddBurst
{
    double startTime;
    float  offsetX;
};
static const int BOT_BURST_CAP = 12;
static BotAddBurst s_BotBursts[BOT_BURST_CAP] = { 0 };
static int   s_iBotBurstNext = 0;
static double s_flBotAddLastClick = -10.0;
static int   s_iBotAddClickSerial = 0;

static bool DrawAnimatedAddBotButton(const char* label, float w, float h, float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = ImGui::GetFont();
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton("##AddBotAnimBtn", ImVec2(w, h));
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();

    double now = ImGui::GetTime();
    if (pressed)
    {
        MasterMenu_PlayClickSFX();
        s_flBotAddLastClick = now;
        s_iBotAddClickSerial++;
        BotAddBurst& b = s_BotBursts[s_iBotBurstNext % BOT_BURST_CAP];
        b.startTime = now;
        // Slight horizontal stagger for rapid consecutive "+1" badges
        b.offsetX = (float)((s_iBotAddClickSerial % 5) - 2) * 7.0f * scale;
        s_iBotBurstNext++;
    }

    float pulseAge = (float)(now - s_flBotAddLastClick);
    const float pulseDur = 0.35f;
    float pulseT = (pulseAge >= 0.0f && pulseAge < pulseDur) ? (1.0f - pulseAge / pulseDur) : 0.0f;

    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Expand slightly on click flash for tactile bounce
    float expand = pulseT * 2.0f * scale;
    ImVec2 rMin(pos.x - expand, pos.y - expand * 0.5f);
    ImVec2 rMax(pos.x + w + expand, pos.y + h + expand * 0.5f);

    if (!held)
    {
        dl->AddRectFilled(ImVec2(rMin.x + 2.0f, rMin.y + 2.0f),
                          ImVec2(rMax.x + 2.0f, rMax.y + 2.0f),
                          ImGui::GetColorU32(p.ShadowHard));
    }

    // Blend base button fill toward Accent during click pulse
    ImVec4 baseFill = held ? p.Well : (hovered ? p.Panel : p.PanelHi);
    ImVec4 fillCol(
        baseFill.x + (p.Accent.x - baseFill.x) * (pulseT * 0.65f),
        baseFill.y + (p.Accent.y - baseFill.y) * (pulseT * 0.65f),
        baseFill.z + (p.Accent.z - baseFill.z) * (pulseT * 0.65f),
        1.0f
    );
    ImVec4 borderCol = (pulseT > 0.05f || hovered) ? p.Accent : p.BorderInk;
    ImVec4 textCol = (pulseT > 0.45f) ? p.AccentText : p.Ink;

    dl->AddRectFilled(rMin, rMax, ImGui::GetColorU32(fillCol));

    // Expanding horizontal energy ripple across button on click
    if (pulseT > 0.0f)
    {
        float prog = 1.0f - pulseT; // 0 -> 1
        float rippleW = w * (0.25f + 0.75f * prog);
        float rx0 = pos.x + (w - rippleW) * 0.5f;
        ImVec4 ripCol(p.Accent.x, p.Accent.y, p.Accent.z, pulseT * 0.45f);
        dl->AddRectFilled(ImVec2(rx0, pos.y), ImVec2(rx0 + rippleW, pos.y + h), ImGui::GetColorU32(ripCol));
    }

    if (!held)
    {
        dl->AddLine(ImVec2(rMin.x + 1.0f, rMin.y + 1.0f),
                    ImVec2(rMax.x - 1.0f, rMin.y + 1.0f),
                    ImGui::GetColorU32(p.Bevel), 1.0f);
    }
    dl->AddRect(rMin, rMax, ImGui::GetColorU32(borderCol), 0.0f, 0, (pulseT > 0.05f) ? 2.2f : 1.5f);

    const char* textEnd = ImGui::FindRenderedTextEnd(label);
    ImVec2 textSz = (textEnd > label)
                        ? boldFont->CalcTextSizeA(boldFont->FontSize, FLT_MAX, 0.0f, label, textEnd)
                        : ImVec2(0.0f, boldFont->FontSize);
    float padX = 8.0f * scale;
    float maxTextW = ImMax(0.0f, w - padX * 2.0f);
    float drawW = ImMin(textSz.x, maxTextW);
    float tx = floorf(pos.x + (w - drawW) * 0.5f);
    float ty = floorf(pos.y + (h - textSz.y) * 0.5f);
    Tac_DrawTruncatedText(dl, boldFont, boldFont->FontSize, ImVec2(tx, ty), maxTextW, ImGui::GetColorU32(textCol), label);

    // Floating "+1" indicators decaying upward over ~0.38s
    const float burstDur = 0.38f;
    for (int i = 0; i < BOT_BURST_CAP; ++i)
    {
        if (s_BotBursts[i].startTime <= 0.0)
            continue;
        float age = (float)(now - s_BotBursts[i].startTime);
        if (age < 0.0f || age >= burstDur)
            continue;

        float t = age / burstDur; // 0..1
        float alpha = 1.0f - t;
        float riseY = t * 14.0f * scale;
        float bx = pos.x + w - 26.0f * scale + s_BotBursts[i].offsetX;
        float by = pos.y + 4.0f * scale - riseY;

        ImVec4 badgeFg(p.Accent.x, p.Accent.y, p.Accent.z, alpha);
        ImVec4 badgeBg(p.HeaderBg.x, p.HeaderBg.y, p.HeaderBg.z, alpha * 0.90f);
        const char* plusTxt = "+1";
        ImVec2 pSz = monoBold->CalcTextSizeA(monoBold->FontSize, FLT_MAX, 0.0f, plusTxt);
        float bw = pSz.x + 8.0f * scale;
        float bh = pSz.y + 4.0f * scale;
        dl->AddRectFilled(ImVec2(bx - 4.0f * scale, by - 2.0f * scale),
                          ImVec2(bx - 4.0f * scale + bw, by - 2.0f * scale + bh),
                          ImGui::GetColorU32(badgeBg));
        dl->AddRect(ImVec2(bx - 4.0f * scale, by - 2.0f * scale),
                    ImVec2(bx - 4.0f * scale + bw, by - 2.0f * scale + bh),
                    ImGui::GetColorU32(badgeFg), 0.0f, 0, 1.2f);
        dl->AddText(monoBold, monoBold->FontSize, ImVec2(bx, by), ImGui::GetColorU32(badgeFg), plusTxt);
    }

    return pressed;
}

static void DrawSectionHeader(const char* title, float scale, const char* badgeText = nullptr)
{
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = ImGui::GetFont();
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = boldFont;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float barH = 20.0f * scale;

    ImGui::Dummy(ImVec2(availW, barH));
    dl->AddRectFilled(pos, ImVec2(pos.x + 3.0f * scale, pos.y + barH - 4.0f * scale), ImGui::GetColorU32(p.Accent));
    dl->AddText(boldFont, boldFont->FontSize,
                ImVec2(pos.x + 8.0f * scale, pos.y + (barH - 4.0f * scale - boldFont->FontSize) * 0.5f),
                ImGui::GetColorU32(p.Ink), title);

    if (badgeText && badgeText[0])
    {
        float bSize = ImMin(monoBold->FontSize, 11.0f * scale);
        ImVec2 bSz = monoBold->CalcTextSizeA(bSize, FLT_MAX, 0.0f, badgeText);
        float leftStripe = 3.0f * scale;
        float padX = 7.0f * scale;
        float badgeW = bSz.x + leftStripe + padX * 2.0f;
        float badgeH = 18.0f * scale;
        float bx0 = pos.x + availW - badgeW;
        float by0 = pos.y - 1.0f * scale;

        dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + badgeW, by0 + badgeH), ImGui::GetColorU32(p.HeaderBg));
        dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + leftStripe, by0 + badgeH), ImGui::GetColorU32(p.Accent));
        ImVec4 fg = MasterTheme_IsDark() ? p.Accent : p.HeaderText;
        dl->AddText(monoBold, bSize,
                    ImVec2(bx0 + leftStripe + padX, by0 + (badgeH - bSize) * 0.5f),
                    ImGui::GetColorU32(fg), badgeText);
    }
}

void DrawTab_WeaponsBots(float scale)
{
    const TacPalette& p = MasterTheme_GetPalette();

    float availW = ImGui::GetContentRegionAvail().x;
    float availH = ImGui::GetContentRegionAvail().y;
    float colGap = 14.0f * scale;
    float col1W = floorf((availW - colGap) * 0.58f);
    float col2W = ImMax(1.0f, availW - col1W - colGap);

    // -------------------------------------------------------------------------
    // LEFT COLUMN: Gun Game Toggle + Weapons Loadout / Pool with CS 1.6 HUD Icons
    // -------------------------------------------------------------------------
    ImGui::BeginChild("WeaponsBotsCol1", ImVec2(col1W, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        bool bGg = GetCVarBool("csdm_gungame", false);
        int ggMask = GetCVarInt("csdm_gg_mask", GG_MASK_ALL) & GG_MASK_ALL;
        if (ggMask == 0) ggMask = GG_MASK_ALL;
        int ggRifleKills = ImClamp(GetCVarInt("csdm_gg_rifle_kills", 2), 1, 10);
        int ggSniperKills = ImClamp(GetCVarInt("csdm_gg_sniper_kills", 2), 1, 10);

        const char* cardTitle = bGg
            ? Loc("ГОНКА ВООРУЖЕНИЙ — ПУЛ ОРУЖИЯ", "ARMS RACE — WEAPON POOL")
            : Loc("ЭКИПИРОВКА ОРУЖИЯ (LOADOUT)", "EQUIPMENT LOADOUT");

        if (Tac_BeginModuleCard("WeaponsLoadoutCard", cardTitle))
        {
            float innerW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            int curPrimary = ImClamp(GetCVarInt("csdm_primary_idx", 0), 0, 6);
            int curSecondary = ImClamp(GetCVarInt("csdm_secondary_idx", 0), 0, 2);
            bool bM4Silencer = GetCVarBool("csdm_m4a1_silencer", false);
            bool bM4SilChanged = false;

            // Prominent personal Gun Game mode banner right at the top of the weapons card
            if (DrawGunGameHeroButton(bGg, innerW, 46.0f * scale, scale))
            {
                bGg = !bGg;
                SetCVarBool("csdm_gungame", bGg);
                SendGunGameConfig(bGg, ggMask, ggRifleKills, ggSniperKills);
            }

            ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));

            if (bGg)
            {
                // Side-by-side kill threshold sliders: standard primaries & sniper rifles (AWP, Scout)
                // Pistols and knife are ALWAYS 1 kill.
                float slGap = 12.0f * scale;
                float slW1 = floorf((innerW - slGap) * 0.5f);
                float slW2 = ImMax(1.0f, innerW - slW1 - slGap);
                float slH = 44.0f * scale;

                ImGui::BeginChild("GgRifleKillsCol", ImVec2(slW1, slH), false,
                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
                if (Tac_SliderInt(Loc("Киллы: обычное", "Kills: rifles"),
                                  &ggRifleKills, 1, 10, "%d", 1))
                {
                    SetCVarInt("csdm_gg_rifle_kills", ggRifleKills);
                    SendGunGameConfig(bGg, ggMask, ggRifleKills, ggSniperKills);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("M4A1, AK-47, FAMAS, MP5, M3 Super90");
                ImGui::EndChild();

                ImGui::SameLine(0.0f, slGap);

                ImGui::BeginChild("GgSniperKillsCol", ImVec2(slW2, slH), false,
                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
                if (Tac_SliderInt(Loc("Киллы: снайперки", "Kills: snipers"),
                                  &ggSniperKills, 1, 10, "%d", 1))
                {
                    SetCVarInt("csdm_gg_sniper_kills", ggSniperKills);
                    SendGunGameConfig(bGg, ggMask, ggRifleKills, ggSniperKills);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("AWP, Scout");
                ImGui::EndChild();

                ImGui::Dummy(ImVec2(1.0f, 3.0f * scale));

                // Compact pool counter + quick preset pills
                {
                    int selectedCount = CountPoolBits(ggMask);
                    char poolBuf[48];
                    snprintf(poolBuf, sizeof(poolBuf), Loc("В пуле: %d/11", "Pool: %d/11"), selectedCount);

                    ImFont* monoBold = MasterTheme_GetFontMonoBold();
                    if (!monoBold) monoBold = ImGui::GetFont();
                    float rowH = 22.0f * scale;
                    ImVec2 rPos = ImGui::GetCursorScreenPos();
                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    float badgeFontSz = ImMin(monoBold->FontSize, 11.5f * scale);
                    ImVec2 pTxtSz = monoBold->CalcTextSizeA(badgeFontSz, FLT_MAX, 0.0f, poolBuf);
                    dl->AddText(monoBold, badgeFontSz,
                                ImVec2(rPos.x, floorf(rPos.y + (rowH - badgeFontSz) * 0.5f)),
                                ImGui::GetColorU32(p.InkSoft), poolBuf);

                    const char* lblAll = Loc("Все", "All");
                    const char* lblRifles = Loc("Винтовки", "Rifles");
                    const char* lblPistols = Loc("Пистолеты", "Pistols");
                    float pGap = 5.0f * scale;
                    float wAll = 44.0f * scale;
                    float wRif = 74.0f * scale;
                    float wPis = 78.0f * scale;
                    float totalBtnsW = wAll + wRif + wPis + pGap * 2.0f;

                    ImGui::SetCursorScreenPos(ImVec2(rPos.x + ImMax(pTxtSz.x + 10.0f * scale, innerW - totalBtnsW), rPos.y));
                    if (DrawPoolPresetPill("##gg_preset_all", lblAll, ggMask == GG_MASK_ALL, wAll, rowH, scale))
                    {
                        ggMask = GG_MASK_ALL;
                        SetCVarInt("csdm_gg_mask", ggMask);
                        SendGunGameConfig(bGg, ggMask, ggRifleKills, ggSniperKills);
                    }
                    ImGui::SameLine(0.0f, pGap);
                    if (DrawPoolPresetPill("##gg_preset_rifles", lblRifles, ggMask == GG_MASK_PRIMARIES, wRif, rowH, scale))
                    {
                        ggMask = GG_MASK_PRIMARIES;
                        SetCVarInt("csdm_gg_mask", ggMask);
                        SendGunGameConfig(bGg, ggMask, ggRifleKills, ggSniperKills);
                    }
                    ImGui::SameLine(0.0f, pGap);
                    if (DrawPoolPresetPill("##gg_preset_pistols", lblPistols, ggMask == GG_MASK_PISTOLS, wPis, rowH, scale))
                    {
                        ggMask = GG_MASK_PISTOLS;
                        SetCVarInt("csdm_gg_mask", ggMask);
                        SendGunGameConfig(bGg, ggMask, ggRifleKills, ggSniperKills);
                    }

                    ImGui::SetCursorScreenPos(ImVec2(rPos.x, rPos.y + rowH));
                }

                ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));
            }

            char primBadge[48] = "";
            if (bGg)
            {
                if (ggRifleKills == ggSniperKills)
                {
                    FormatKillBadge(ggRifleKills, primBadge, sizeof(primBadge));
                }
                else
                {
                    snprintf(primBadge, sizeof(primBadge), Loc("ОСН: %d  •  СН: %d", "PRI: %d  •  SNP: %d"),
                             ggRifleKills, ggSniperKills);
                }
            }
            DrawSectionHeader(Loc("ОСНОВНОЕ ОРУЖИЕ", "PRIMARY WEAPONS"), scale, bGg ? primBadge : nullptr);
            ImGui::Dummy(ImVec2(1.0f, 3.0f * scale));

            if (bGg)
            {
                if (DrawWeaponCardGrid("PrimaryWeaponsGridGG", s_PrimaryWeapons, 7, 2, nullptr, 52.0f * scale, scale,
                                       &bM4Silencer, &bM4SilChanged, true, &ggMask, 0))
                {
                    SetCVarInt("csdm_gg_mask", ggMask);
                    SendGunGameConfig(bGg, ggMask, ggRifleKills, ggSniperKills);
                    MasterMenu_MarkDirty(true);
                }
            }
            else
            {
                if (DrawWeaponCardGrid("PrimaryWeaponsGrid", s_PrimaryWeapons, 7, 2, &curPrimary, 54.0f * scale, scale,
                                       &bM4Silencer, &bM4SilChanged))
                {
                    SetCVarInt("csdm_primary_idx", curPrimary);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "csdm_set_primary %d", curPrimary);
                    ExecCmd(cmd);
                    MasterMenu_SendWeaponsSync();
                    MasterMenu_MarkDirty(true);
                }
            }
            if (bM4SilChanged)
            {
                SetCVarBool("csdm_m4a1_silencer", bM4Silencer);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "csdm_set_m4a1_silencer %d", bM4Silencer ? 1 : 0);
                ExecCmd(cmd);
                MasterMenu_MarkDirty(true);
            }

            // Distinct visual separation between Primaries and Pistols / Knife
            ImGui::Dummy(ImVec2(1.0f, 6.0f * scale));
            {
                ImDrawList* dl = ImGui::GetWindowDrawList();
                ImVec2 dPos = ImGui::GetCursorScreenPos();
                float dw = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                dl->AddRectFilled(dPos, ImVec2(dPos.x + dw, dPos.y + 2.0f), ImGui::GetColorU32(p.BorderInk));
                ImGui::Dummy(ImVec2(1.0f, 7.0f * scale));
            }

            if (bGg)
            {
                char oneKillBadge[32];
                FormatKillBadge(1, oneKillBadge, sizeof(oneKillBadge));
                DrawSectionHeader(Loc("ПИСТОЛЕТЫ И НОЖ", "PISTOLS & KNIFE"), scale, oneKillBadge);
                ImGui::Dummy(ImVec2(1.0f, 3.0f * scale));

                const WeaponIconDef secondaryWithKnife[4] = {
                    s_SecondaryWeapons[0],
                    s_SecondaryWeapons[1],
                    s_SecondaryWeapons[2],
                    { Loc("Нож", "Knife"), "640hud10", 0, 135, 170, 45 }
                };

                if (DrawWeaponCardGrid("SecondaryKnifeGridGG", secondaryWithKnife, 4, 4, nullptr, 54.0f * scale, scale,
                                       nullptr, nullptr, true, &ggMask, 7))
                {
                    SetCVarInt("csdm_gg_mask", ggMask);
                    SendGunGameConfig(bGg, ggMask, ggRifleKills, ggSniperKills);
                    MasterMenu_MarkDirty(true);
                }
            }
            else
            {
                DrawSectionHeader(Loc("ПИСТОЛЕТЫ (ВТОРИЧНОЕ)", "PISTOLS (SECONDARY)"), scale);
                ImGui::Dummy(ImVec2(1.0f, 3.0f * scale));

                if (DrawWeaponCardGrid("SecondaryWeaponsGrid", s_SecondaryWeapons, 3, 3, &curSecondary, 54.0f * scale, scale))
                {
                    SetCVarInt("csdm_secondary_idx", curSecondary);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "csdm_set_secondary %d", curSecondary);
                    ExecCmd(cmd);
                    MasterMenu_SendWeaponsSync();
                    MasterMenu_MarkDirty(true);
                }
            }

            ImGui::Dummy(ImVec2(1.0f, 2.0f * scale));
        }
        Tac_EndModuleCard();
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, colGap);

    // -------------------------------------------------------------------------
    // RIGHT COLUMN: Bots, Spawns & Actions
    // -------------------------------------------------------------------------
    ImGui::BeginChild("WeaponsBotsCol2", ImVec2(col2W, availH), false, ImGuiWindowFlags_NoScrollbar);
    {
        if (Tac_BeginModuleCard("BotsControlCard", Loc("БОТЫ, СПАВНЫ И ДЕЙСТВИЯ", "BOTS, SPAWNS & ACTIONS")))
        {
            float innerW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
            float btnGap = 8.0f * scale;
            float halfW = floorf((innerW - btnGap) * 0.5f);
            float btnH = 32.0f * scale;

            if (DrawAnimatedAddBotButton(Loc("+ Добавить бота", "+ Add Bot"), halfW, btnH, scale))
            {
                ExecCmd("csdm_bot_add");
            }

            ImGui::SameLine(0.0f, btnGap);

            if (Tac_Button(Loc("- Кикнуть бота", "- Kick Bot"), ImVec2(ImMax(1.0f, innerW - halfW - btnGap), btnH), TAC_BTN_SECONDARY))
            {
                ExecCmd("csdm_bot_kick");
            }

            ImGui::Spacing();

            if (Tac_Button(Loc("Кикнуть всех ботов", "Kick All Bots"), ImVec2(innerW, btnH), TAC_BTN_DARK))
            {
                ExecCmd("csdm_bot_kickall");
            }

            ImGui::Spacing();

            {
                static double s_flLastDefBotsSend = -10.0;
                static bool   s_bPendingDefBotsSend = false;

                int defaultBots = ImClamp(MasterMenu_GetDefaultBots(GetCVarInt("dm_default_bots", 10)), 0, 20);
                int prevDefBots = defaultBots;

                auto SendDefBotsNow = [&](int count)
                {
                    MasterMenu_SetDefaultBotsLocal(count);
                    if (!MasterMenu_HasServerDefaultBots())
                        SetCVarInt("dm_default_bots", count);
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "amx_set_default_bots %d", count);
                    ExecCmd(cmd);
                    s_flLastDefBotsSend = ImGui::GetTime();
                    s_bPendingDefBotsSend = false;
                };

                bool bDefChanged = false;
                if (Tac_SliderInt(Loc("Ботов в DM (по дефолту)", "Default Bots (DM)"), &defaultBots, 0, 20, "%d", 1))
                {
                    if (defaultBots != prevDefBots)
                    {
                        MasterMenu_SetDefaultBotsLocal(defaultBots);
                        if (!MasterMenu_HasServerDefaultBots())
                        {
                            SetCVarInt("dm_default_bots", defaultBots);
                            MasterMenu_MarkDirty(false);
                        }
                        bDefChanged = true;
                    }
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", Loc(
                        "Сколько ботов по умолчанию будет в DM-матчах (0–20).\n"
                        "Сохраняется на сервере для следующих матчей.\n"
                        "Кнопки «+ Добавить» и «- Кикнуть» выше не меняют это значение.",
                        "Default number of bots in DM matches (0–20).\n"
                        "Saved on the server for subsequent matches.\n"
                        "The '+ Add' and '- Kick' buttons above do not change this value."));
                }

                double nowDefTime = ImGui::GetTime();
                if (bDefChanged)
                {
                    if (nowDefTime - s_flLastDefBotsSend >= 0.08)
                        SendDefBotsNow(defaultBots);
                    else
                        s_bPendingDefBotsSend = true;
                }
                else if (s_bPendingDefBotsSend && (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || nowDefTime - s_flLastDefBotsSend >= 0.08))
                {
                    SendDefBotsNow(defaultBots);
                }
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            bool bVisSpawns = GetCVarBool("csdm_visual_spawns", true);
            if (Tac_Toggle(Loc("Зелёные лучи спавнов (Visual Spawns)", "Show green spawn beams (Visual Spawns)"), &bVisSpawns))
            {
                SetCVarBool("csdm_visual_spawns", bVisSpawns);
                char cmd[64];
                snprintf(cmd, sizeof(cmd), "csdm_set_visual_spawns %d", bVisSpawns ? 1 : 0);
                ExecCmd(cmd);
                snprintf(cmd, sizeof(cmd), "say /visual_spawns %d", bVisSpawns ? 1 : 0);
                ExecCmd(cmd);
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (Tac_Button(Loc("Убить себя (Респавн)", "Suicide (Respawn)"), ImVec2(innerW, 34.0f * scale), TAC_BTN_DANGER))
            {
                ExecCmd("kill");
            }
        }
        Tac_EndModuleCard();

        ImGui::Spacing();

        if (Tac_BeginModuleCard("BotAiCard", Loc("СЛОЖНОСТЬ И ПОВЕДЕНИЕ БОТОВ", "BOT DIFFICULTY & BEHAVIOR")))
        {
            static double s_flLastBotAiSend = -10.0;
            static bool   s_bPendingBotAiSend = false;

            int botSkill = ImClamp(MasterMenu_GetBotSkill(GetCVarInt("bot_skill", 50)), 1, 100);
            bool bAntiCamp = MasterMenu_GetBotAntiCamp(GetCVarBool("bot_anticamp", true));
            int botPers = ImClamp(MasterMenu_GetBotPersonality(GetCVarInt("bot_personality", 2)), 0, 2);

            auto SendBotAiNow = [&](int sk, bool ac, int pr)
            {
                MasterMenu_SetBotAILocal(sk, ac ? 1 : 0, pr);
                if (!MasterMenu_HasServerBotAI())
                {
                    SetCVarInt("bot_skill", sk);
                    SetCVarBool("bot_anticamp", ac);
                    SetCVarInt("bot_personality", pr);
                }
                char cmd[96];
                snprintf(cmd, sizeof(cmd), "amx_set_bot_ai %d %d %d", sk, ac ? 1 : 0, pr);
                ExecCmd(cmd);
                s_flLastBotAiSend = ImGui::GetTime();
                s_bPendingBotAiSend = false;
            };

            const char* tierLbl = "";
            if (botSkill < 20)       tierLbl = Loc("Новичок", "Recruit");
            else if (botSkill < 40)  tierLbl = Loc("Лёгкий", "Easy");
            else if (botSkill < 50)  tierLbl = Loc("Средний-", "Normal-");
            else if (botSkill == 50) tierLbl = Loc("База", "Baseline");
            else if (botSkill < 70)  tierLbl = Loc("Средний+", "Normal+");
            else if (botSkill < 85)  tierLbl = Loc("Сложный", "Hard");
            else if (botSkill < 100) tierLbl = Loc("Мастер", "Master");
            else                     tierLbl = Loc("Эксперт", "Expert");

            char sliderFmt[48];
            snprintf(sliderFmt, sizeof(sliderFmt), "%%d | %s", tierLbl);

            bool bAiChanged = false;
            int prevSkill = botSkill;
            if (Tac_SliderInt(Loc("Сложность ботов", "Bot Difficulty"), &botSkill, 1, 100, sliderFmt, 1))
            {
                if (botSkill != prevSkill)
                {
                    MasterMenu_SetBotAILocal(botSkill, bAntiCamp ? 1 : 0, botPers);
                    if (!MasterMenu_HasServerBotAI())
                    {
                        SetCVarInt("bot_skill", botSkill);
                        MasterMenu_MarkDirty(false);
                    }
                    bAiChanged = true;
                }
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Loc(
                    "1-100 с плавной настройкой реакции, хэдшотов, разброса, пауз и урона.\n"
                    "50 = зафиксированная текущая сложность (DM Normal / yb_difficulty 2).\n"
                    "На низких значениях движение YaPB остаётся активным — боты не сидят по углам.",
                    "1-100 smooth tuning of reaction, headshots, aim wobble, burst delay & damage.\n"
                    "50 = saved current baseline (DM Normal / yb_difficulty 2).\n"
                    "Movement stays active even at low values — bots won't hide in corners."));
            }

            // Flush throttled slider updates at ~12 Hz during drag or immediately on release
            double nowTime = ImGui::GetTime();
            if (bAiChanged)
            {
                if (nowTime - s_flLastBotAiSend >= 0.08)
                    SendBotAiNow(botSkill, bAntiCamp, botPers);
                else
                    s_bPendingBotAiSend = true;
            }
            else if (s_bPendingBotAiSend && (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || nowTime - s_flLastBotAiSend >= 0.08))
            {
                SendBotAiNow(botSkill, bAntiCamp, botPers);
            }

            // Quick presets (50* marks the captured baseline)
            static const int s_PresetVals[5] = { 15, 30, 50, 75, 95 };
            const char* presetLabels[5] = {
                "15", "30", Loc("50*", "50*"), "75", "95"
            };
            int activePreset = -1;
            for (int k = 0; k < 5; ++k)
            {
                if (botSkill == s_PresetVals[k])
                {
                    activePreset = k;
                    break;
                }
            }
            if (Tac_PresetGrid("BotSkillPresets", &activePreset, presetLabels, 5, 5, 24.0f) &&
                activePreset >= 0 && activePreset < 5)
            {
                botSkill = s_PresetVals[activePreset];
                SendBotAiNow(botSkill, bAntiCamp, botPers);
                if (!MasterMenu_HasServerBotAI())
                    MasterMenu_MarkDirty(true);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Loc("15 Новичок | 30 Лёгкий | 50* Текущая база | 75 Сложный | 95 Эксперт",
                                            "15 Recruit | 30 Easy | 50* Saved Baseline | 75 Hard | 95 Expert"));
            }

            ImGui::Spacing();

            // Live computed telemetry box mirroring bot_ai_controller.sma math
            {
                float rMin = 0.40f, rMax = 0.60f, wobble = 0.0f, dmgPct = 100.0f;
                int hsPct = 50, ybDiff = 2, wall = 2;
                const char* ybName = "Normal";
                if (botSkill < 50)
                {
                    float t = (float)(botSkill - 1) / 49.0f;
                    ybDiff = 2; ybName = "Normal"; wall = (botSkill >= 40) ? 1 : 0;
                    rMin = 1.10f + (0.42f - 1.10f) * t;
                    rMax = 1.50f + (0.62f - 1.50f) * t;
                    hsPct = (int)(49.0f * t + 0.5f);
                    wobble = 4.20f + (0.12f - 4.20f) * (t > 0.0f ? powf(t, 0.85f) : 0.0f);
                    dmgPct = (0.45f + (1.00f - 0.45f) * t) * 100.0f;
                }
                else if (botSkill == 50)
                {
                    ybDiff = 2; ybName = "Normal"; wall = 2;
                    rMin = 0.40f; rMax = 0.60f; hsPct = 50; wobble = 0.0f; dmgPct = 100.0f;
                }
                else if (botSkill < 75)
                {
                    float t = (float)(botSkill - 51) / 24.0f;
                    ybDiff = 3; ybName = "Hard"; wall = 2;
                    rMin = 0.40f + (0.21f - 0.40f) * t;
                    rMax = 0.59f + (0.41f - 0.59f) * t;
                    hsPct = (int)(51.0f + 23.0f * t + 0.5f);
                    wobble = 0.75f + (0.03f - 0.75f) * t;
                    dmgPct = 100.0f;
                }
                else if (botSkill == 75)
                {
                    ybDiff = 3; ybName = "Hard"; wall = 2;
                    rMin = 0.20f; rMax = 0.40f; hsPct = 75; wobble = 0.0f; dmgPct = 100.0f;
                }
                else if (botSkill < 100)
                {
                    float t = (float)(botSkill - 76) / 24.0f;
                    ybDiff = 4; ybName = "Expert"; wall = 2;
                    rMin = 0.20f + (0.11f - 0.20f) * t;
                    rMax = 0.39f + (0.21f - 0.39f) * t;
                    hsPct = (int)(76.0f + 23.0f * t + 0.5f);
                    wobble = 0.25f + (0.01f - 0.25f) * t;
                    dmgPct = 100.0f;
                }
                else
                {
                    ybDiff = 4; ybName = "Expert"; wall = 2;
                    rMin = 0.10f; rMax = 0.20f; hsPct = 100; wobble = 0.0f; dmgPct = 100.0f;
                }

                ImDrawList* dl = ImGui::GetWindowDrawList();
                ImFont* mono = MasterTheme_GetFontMonoBold();
                if (!mono) mono = ImGui::GetFont();
                float lineSz = ImMin(mono->FontSize, 10.6f * scale);
                float boxW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                float boxH = 38.0f * scale;
                ImVec2 bPos = ImGui::GetCursorScreenPos();
                ImGui::Dummy(ImVec2(boxW, boxH));

                dl->AddRectFilled(bPos, ImVec2(bPos.x + boxW, bPos.y + boxH), ImGui::GetColorU32(p.Well));
                dl->AddRectFilled(bPos, ImVec2(bPos.x + 3.0f * scale, bPos.y + boxH), ImGui::GetColorU32(p.Accent));
                dl->AddRect(bPos, ImVec2(bPos.x + boxW, bPos.y + boxH), ImGui::GetColorU32(p.BorderInk), 0.0f, 0, 1.0f);

                char row1[96], row2[96];
                snprintf(row1, sizeof(row1), Loc("Реакц: %.2f-%.2fс  |  HS: %d%%  |  Урон: %.0f%%",
                                                 "React: %.2f-%.2fs  |  HS: %d%%  |  DMG: %.0f%%"),
                         rMin, rMax, hsPct, dmgPct);
                snprintf(row2, sizeof(row2), Loc("YaPB: %s (%d)  |  Разбр: %.1f°  |  Простр: %d",
                                                 "YaPB: %s (%d)  |  Wobble: %.1f°  |  Wall: %d"),
                         ybName, ybDiff, wobble, wall);

                float tx = bPos.x + 9.0f * scale;
                float maxTW = ImMax(10.0f, boxW - 14.0f * scale);
                Tac_DrawTruncatedText(dl, mono, lineSz, ImVec2(tx, bPos.y + 5.0f * scale), maxTW, ImGui::GetColorU32(p.Ink), row1);
                Tac_DrawTruncatedText(dl, mono, lineSz, ImVec2(tx, bPos.y + 20.0f * scale), maxTW, ImGui::GetColorU32(p.InkSoft), row2);
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (Tac_Toggle(Loc("Без кемпа (активные боты)", "Anti-Camp (Active Bots)"), &bAntiCamp))
            {
                SendBotAiNow(botSkill, bAntiCamp, botPers);
                if (!MasterMenu_HasServerBotAI())
                    MasterMenu_MarkDirty(true);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Loc(
                    "Запрещает ботам сидеть по углам и красться на Shift, повышает YaPB think FPS до 50.\n"
                    "В Retake защита плента сохраняется, вентиляции не ломаются.",
                    "Stops corner camping and slow shift-walking, raises YaPB think FPS to 50.\n"
                    "Preserves C4 site defense in Retake and safe crouching inside vents."));
            }

            ImGui::Spacing();
            ImGui::TextColored(p.InkSoft, "%s", Loc("Характер ботов (для новых):", "Bot personality (new bots):"));
            const char* persItems[3] = {
                Loc("Обычный", "Normal"),
                Loc("Смешан.", "Mixed"),
                Loc("Агрессия", "Rusher")
            };
            if (Tac_Segmented("BotPersonalitySeg", &botPers, persItems, 3, 25.0f))
            {
                SendBotAiNow(botSkill, bAntiCamp, botPers);
                if (!MasterMenu_HasServerBotAI())
                    MasterMenu_MarkDirty(true);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Loc(
                    "Агрессия (rusher) исключает осторожных кемперов. Применяется к новым ботам (кик + добавить).",
                    "Rusher prevents 'careful' campers. Applies to newly added bots (kick & re-add)."));
            }

            // Helpful 1-click link when Scoutsman is using a fixed fairness preset instead of 1-100
            if (GetCVarInt("amx_gamemode", 0) == 3 && GetCVarInt("sm_bot_fairness", 1) != 4)
            {
                ImGui::Spacing();
                float wBtn = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
                if (Tac_Button(Loc("Подключить 1–100 к Scoutsman", "Use 1–100 in Scoutsman"), ImVec2(wBtn, 26.0f * scale), TAC_BTN_SECONDARY))
                {
                    SetCVarInt("sm_bot_fairness", 4);
                    int smGrav = ImClamp(GetCVarInt("sm_gravity", 230), 100, 800);
                    int smAir = ImClamp(GetCVarInt("sm_airaccel", 477), 10, 2000);
                    int smAirAcc = GetCVarBool("sm_air_accuracy", true) ? 1 : 0;
                    int smBots = ImClamp(GetCVarInt("sm_bot_count", 6), 0, 12);
                    int smFFA = GetCVarBool("sm_ffa", true) ? 1 : 0;
                    char cmd[128];
                    snprintf(cmd, sizeof(cmd), "scoutsman_set_config %d %d %d %d 4 %d", smGrav, smAir, smAirAcc, smBots, smFFA);
                    ExecCmd(cmd);
                    MasterMenu_MarkDirty(true);
                }
            }
        }
        Tac_EndModuleCard();
    }
    ImGui::EndChild();
}
