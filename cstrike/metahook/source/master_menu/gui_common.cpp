#include "gui_common.h"
#include "master_demos.h"
#include "master_theme.h"
#include "plugins.h"

#include <metahook.h>
#include <cdll_export.h>
#include <cvardef.h>
#include <keydefs.h>
#include <imgui_internal.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <float.h>
#include <map>
#include <unordered_map>
#include <string>
#include <commdlg.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// -----------------------------------------------------------------------------
// Safe CVar Accessors & Command Executor
// -----------------------------------------------------------------------------
float GetCVarFloat(const char* name, float defVal)
{
    if (name && gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv) return cv->value;
    }
    return defVal;
}

bool GetCVarBool(const char* name, bool defVal)
{
    if (name && gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv)
        {
            if (cv->value <= 0.0f) return false;
            if (cv->string && (cv->string[0] == '0' || stricmp(cv->string, "false") == 0 || stricmp(cv->string, "off") == 0))
                return false;
            return true;
        }
    }
    return defVal;
}

int GetCVarInt(const char* name, int defVal)
{
    return (int)GetCVarFloat(name, (float)defVal);
}

const char* GetCVarString(const char* name, const char* defVal)
{
    if (name && gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv && cv->string) return cv->string;
    }
    return defVal;
}

void GetCVarColor(const char* name, float col[3], float defR, float defG, float defB)
{
    col[0] = defR;
    col[1] = defG;
    col[2] = defB;
    if (name && gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv && cv->string && cv->string[0])
        {
            int r = 0, g = 0, b = 0;
            if (sscanf(cv->string, "%d %d %d", &r, &g, &b) == 3)
            {
                col[0] = r / 255.0f;
                col[1] = g / 255.0f;
                col[2] = b / 255.0f;
            }
        }
    }
}

void ExecCmd(const char* cmd)
{
    if (gEngfuncs.pfnClientCmd && cmd && cmd[0])
    {
        char buf[256];
        snprintf(buf, sizeof(buf), "%s\n", cmd);
        gEngfuncs.pfnClientCmd(buf);
    }
}

void SetCVarFloat(const char* name, float val)
{
    if (!name || !name[0]) return;

    char buf[64];
    snprintf(buf, sizeof(buf), "%g", val);

    if (gEngfuncs.pfnGetCvarPointer)
    {
        cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
        if (cv)
            cv->value = val;
    }

    if (gEngfuncs.Cvar_Set)
        gEngfuncs.Cvar_Set((char*)name, buf);

    if (gEngfuncs.Cvar_SetValue)
        gEngfuncs.Cvar_SetValue((char*)name, val);

    char cmd[128];
    snprintf(cmd, sizeof(cmd), "%s \"%s\"", name, buf);
    ExecCmd(cmd);

    MasterMenu_MarkDirty(false);
}

void SetCVarBool(const char* name, bool val)
{
    SetCVarFloat(name, val ? 1.0f : 0.0f);
    MasterMenu_MarkDirty(true);
}

void SetCVarInt(const char* name, int val)
{
    SetCVarFloat(name, (float)val);
}

void SetCVarString(const char* name, const char* val)
{
    if (!name || !name[0]) return;
    const char* safeVal = val ? val : "";

    if (gEngfuncs.Cvar_Set)
    {
        gEngfuncs.Cvar_Set((char*)name, (char*)safeVal);
    }
    else
    {
        char cmd[540];
        snprintf(cmd, sizeof(cmd), "%s \"%s\"", name, safeVal);
        ExecCmd(cmd);
    }
    MasterMenu_MarkDirty(true);
}

void SetCVarColor(const char* name, const float col[3])
{
    if (!name || !name[0] || !col) return;

    char buf[64];
    snprintf(buf, sizeof(buf), "%d %d %d",
             (int)(col[0] * 255.0f + 0.5f),
             (int)(col[1] * 255.0f + 0.5f),
             (int)(col[2] * 255.0f + 0.5f));
    if (gEngfuncs.Cvar_Set)
        gEngfuncs.Cvar_Set((char*)name, buf);

    char cmd[128];
    snprintf(cmd, sizeof(cmd), "%s \"%s\"", name, buf);
    ExecCmd(cmd);

    MasterMenu_MarkDirty(false);
}

// -----------------------------------------------------------------------------
// Key Name Converters
// -----------------------------------------------------------------------------
const char* VirtualKeyToGoldSrcKey(int vk, char* outBuf, size_t bufSize)
{
    if (vk >= 'a' && vk <= 'z')
    {
        snprintf(outBuf, bufSize, "%c", (char)vk);
        return outBuf;
    }
    if (vk >= 'A' && vk <= 'Z')
    {
        snprintf(outBuf, bufSize, "%c", (char)(vk + 32));
        return outBuf;
    }
    if (vk >= '0' && vk <= '9')
    {
        snprintf(outBuf, bufSize, "%c", (char)vk);
        return outBuf;
    }
    if (vk >= VK_F1 && vk <= VK_F12)
    {
        snprintf(outBuf, bufSize, "f%d", vk - VK_F1 + 1);
        return outBuf;
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
    {
        snprintf(outBuf, bufSize, "kp_%d", vk - VK_NUMPAD0);
        return outBuf;
    }
    switch (vk)
    {
    case VK_MBUTTON:    return "mouse3";
    case VK_XBUTTON1:   return "mouse4";
    case VK_XBUTTON2:   return "mouse5";
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT:     return "shift";
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL:   return "ctrl";
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU:      return "alt";
    case VK_SPACE:      return "space";
    case VK_TAB:        return "tab";
    case VK_CAPITAL:    return "capslock";
    case VK_RETURN:     return "enter";
    case VK_BACK:       return "backspace";
    case VK_ESCAPE:     return "escape";
    case VK_UP:         return "uparrow";
    case VK_DOWN:       return "downarrow";
    case VK_LEFT:       return "leftarrow";
    case VK_RIGHT:      return "rightarrow";
    case VK_INSERT:     return "ins";
    case VK_DELETE:     return "del";
    case VK_HOME:       return "home";
    case VK_END:        return "end";
    case VK_PRIOR:      return "pgup";
    case VK_NEXT:       return "pgdn";
    case VK_OEM_3:      return "`";
    case VK_OEM_MINUS:  return "-";
    case VK_OEM_PLUS:   return "=";
    case VK_OEM_4:      return "[";
    case VK_OEM_6:      return "]";
    case VK_OEM_1:      return ";";
    case VK_OEM_7:      return "'";
    case VK_OEM_COMMA:  return ",";
    case VK_OEM_PERIOD: return ".";
    case VK_OEM_2:      return "/";
    case VK_OEM_5:      return "\\";
    default:
        snprintf(outBuf, bufSize, "key%d", vk);
        return outBuf;
    }
}

const char* GoldSrcKeyToName(int keynum, char* outBuf, size_t bufSize)
{
    if (keynum >= 'a' && keynum <= 'z')
    {
        snprintf(outBuf, bufSize, "%c", (char)keynum);
        return outBuf;
    }
    if (keynum >= 'A' && keynum <= 'Z')
    {
        snprintf(outBuf, bufSize, "%c", (char)(keynum + 32));
        return outBuf;
    }
    if (keynum >= '0' && keynum <= '9')
    {
        snprintf(outBuf, bufSize, "%c", (char)keynum);
        return outBuf;
    }
    if (keynum >= K_F1 && keynum <= K_F12)
    {
        snprintf(outBuf, bufSize, "f%d", keynum - K_F1 + 1);
        return outBuf;
    }
    if (keynum >= K_KP_HOME && keynum <= K_KP_PLUS)
    {
        static const char* kpNames[] = {
            "kp_home", "kp_uparrow", "kp_pgup", "kp_leftarrow", "kp_5",
            "kp_rightarrow", "kp_end", "kp_downarrow", "kp_pgdn", "kp_enter",
            "kp_ins", "kp_del", "kp_slash", "kp_minus", "kp_plus"
        };
        int idx = keynum - K_KP_HOME;
        if (idx >= 0 && idx < (int)(sizeof(kpNames) / sizeof(kpNames[0])))
            return kpNames[idx];
    }
    switch (keynum)
    {
    case K_TAB:        return "tab";
    case K_ENTER:      return "enter";
    case K_ESCAPE:     return "escape";
    case K_SPACE:      return "space";
    case K_BACKSPACE:  return "backspace";
    case K_UPARROW:    return "uparrow";
    case K_DOWNARROW:  return "downarrow";
    case K_LEFTARROW:  return "leftarrow";
    case K_RIGHTARROW: return "rightarrow";
    case K_ALT:        return "alt";
    case K_CTRL:       return "ctrl";
    case K_SHIFT:      return "shift";
    case K_INS:        return "ins";
    case K_DEL:        return "del";
    case K_PGDN:       return "pgdn";
    case K_PGUP:       return "pgup";
    case K_HOME:       return "home";
    case K_END:        return "end";
    case K_CAPSLOCK:   return "capslock";
    case K_MWHEELDOWN: return "mwheeldown";
    case K_MWHEELUP:   return "mwheelup";
    case K_MOUSE1:     return "mouse1";
    case K_MOUSE2:     return "mouse2";
    case K_MOUSE3:     return "mouse3";
    case K_MOUSE4:     return "mouse4";
    case K_MOUSE5:     return "mouse5";
    case '`': case '~': return "`";
    case '-': case '_': return "-";
    case '=': case '+': return "=";
    case '[': case '{': return "[";
    case ']': case '}': return "]";
    case ';': case ':': return ";";
    case '\'': case '\"': return "'";
    case ',': case '<': return ",";
    case '.': case '>': return ".";
    case '/': case '?': return "/";
    case '\\': case '|': return "\\";
    default:
        snprintf(outBuf, bufSize, "key%d", keynum);
        return outBuf;
    }
}

void FormatKeyDisplay(const char* key, char* outBuf, size_t bufSize)
{
    if (!key || !key[0])
    {
        snprintf(outBuf, bufSize, "%s", Loc("Не назначен", "Unassigned"));
        return;
    }
    if (!stricmp(key, "shift")) { snprintf(outBuf, bufSize, "SHIFT"); return; }
    if (!stricmp(key, "ctrl")) { snprintf(outBuf, bufSize, "CTRL"); return; }
    if (!stricmp(key, "alt")) { snprintf(outBuf, bufSize, "ALT"); return; }
    if (!stricmp(key, "space")) { snprintf(outBuf, bufSize, "SPACE"); return; }
    if (!stricmp(key, "tab")) { snprintf(outBuf, bufSize, "TAB"); return; }
    if (!stricmp(key, "enter")) { snprintf(outBuf, bufSize, "ENTER"); return; }
    if (!stricmp(key, "backspace")) { snprintf(outBuf, bufSize, "BACKSPACE"); return; }
    if (!stricmp(key, "capslock")) { snprintf(outBuf, bufSize, "CAPS"); return; }
    if (!stricmp(key, "mouse1")) { snprintf(outBuf, bufSize, "MOUSE 1 (LMB)"); return; }
    if (!stricmp(key, "mouse2")) { snprintf(outBuf, bufSize, "MOUSE 2 (RMB)"); return; }
    if (!stricmp(key, "mouse3")) { snprintf(outBuf, bufSize, "MOUSE 3 (WHEEL)"); return; }
    if (!stricmp(key, "mouse4")) { snprintf(outBuf, bufSize, "MOUSE 4"); return; }
    if (!stricmp(key, "mouse5")) { snprintf(outBuf, bufSize, "MOUSE 5"); return; }
    if (!stricmp(key, "mwheelup")) { snprintf(outBuf, bufSize, "MWHEEL UP"); return; }
    if (!stricmp(key, "mwheeldown")) { snprintf(outBuf, bufSize, "MWHEEL DOWN"); return; }

    char upper[32];
    size_t i = 0;
    for (; key[i] && i < sizeof(upper) - 1; i++)
        upper[i] = (char)toupper((unsigned char)key[i]);
    upper[i] = '\0';
    snprintf(outBuf, bufSize, "%s", upper);
}

// -----------------------------------------------------------------------------
// Reusable Keybind Capture Row
// -----------------------------------------------------------------------------
bool Tac_KeybindRow(const char* id, const char* label, const char* keyDisplay, bool isWaiting, bool* outClearClicked)
{
    if (outClearClicked)
        *outClearClicked = false;

    float scale = Tac_GetScale();
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float rowH = 30.0f * scale;
    float btnH = 26.0f * scale;
    float gap = 6.0f * scale;
    float clearW = (outClearClicked != nullptr) ? (28.0f * scale) : 0.0f;
    float keyBtnW = ImClamp(availW * 0.36f, 118.0f * scale, 170.0f * scale);

    float totalRightW = keyBtnW + ((outClearClicked != nullptr) ? (gap + clearW) : 0.0f);
    if (totalRightW > availW * 0.65f)
    {
        keyBtnW = ImMax(70.0f * scale, availW * 0.65f - ((outClearClicked != nullptr) ? (gap + clearW) : 0.0f));
        totalRightW = keyBtnW + ((outClearClicked != nullptr) ? (gap + clearW) : 0.0f);
    }

    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImFont* regFont = MasterTheme_GetFontRegular();
    if (!regFont) regFont = ImGui::GetFont();
    ImFont* monoBold = MasterTheme_GetFontMonoBold();
    if (!monoBold) monoBold = regFont;
    ImFont* boldFont = MasterTheme_GetFontBold();
    if (!boldFont) boldFont = regFont;

    ImGui::BeginGroup();
    ImGui::PushID(id ? id : "##TacKeybindRow");

    float maxLabelW = ImMax(0.0f, availW - totalRightW - 10.0f * scale);
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(ImMax(1.0f, maxLabelW), rowH));
    bool labelHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip);

    bool truncated = false;
    if (label && label[0])
    {
        float labelY = pos.y + (rowH - regFont->FontSize) * 0.5f;
        Tac_DrawTruncatedText(dl, regFont, regFont->FontSize, ImVec2(pos.x, labelY), maxLabelW, ImGui::GetColorU32(p.Ink), label, &truncated);
        if (truncated && labelHovered)
        {
            const char* textEnd = ImGui::FindRenderedTextEnd(label);
            if (textEnd > label)
            {
                ImGui::BeginTooltip();
                ImGui::TextUnformatted(label, textEnd);
                ImGui::EndTooltip();
            }
        }
    }

    float keyBtnX = pos.x + availW - totalRightW;
    float btnY = pos.y + (rowH - btnH) * 0.5f;
    ImGui::SetCursorScreenPos(ImVec2(keyBtnX, btnY));
    bool clicked = ImGui::InvisibleButton("##bind", ImVec2(keyBtnW, btnH));
    if (clicked)
        MasterMenu_PlayClickSFX();
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();

    if (!held)
    {
        dl->AddRectFilled(ImVec2(keyBtnX + 2.0f, btnY + 2.0f),
                          ImVec2(keyBtnX + keyBtnW + 2.0f, btnY + btnH + 2.0f),
                          ImGui::GetColorU32(p.ShadowHard));
    }

    ImVec4 fillCol = isWaiting
        ? (held ? p.AccentDark : (hovered ? p.AccentHover : p.Accent))
        : (held ? p.Well : (hovered ? p.Panel : p.PanelHi));
    ImVec4 borderCol = (isWaiting || hovered) ? p.Accent : p.BorderInk;
    ImVec4 textCol = isWaiting ? p.AccentText : p.Ink;

    dl->AddRectFilled(ImVec2(keyBtnX, btnY), ImVec2(keyBtnX + keyBtnW, btnY + btnH), ImGui::GetColorU32(fillCol));
    if (!held)
    {
        dl->AddLine(ImVec2(keyBtnX + 1.0f, btnY + 1.0f),
                    ImVec2(keyBtnX + keyBtnW - 1.0f, btnY + 1.0f),
                    ImGui::GetColorU32(p.Bevel), 1.0f);
    }
    dl->AddRect(ImVec2(keyBtnX, btnY), ImVec2(keyBtnX + keyBtnW, btnY + btnH), ImGui::GetColorU32(borderCol), 0.0f, 0, 1.5f);

    const char* btnText = isWaiting ? Loc("НАЖМИТЕ...", "PRESS KEY...") : (keyDisplay && keyDisplay[0] ? keyDisplay : "--");
    ImFont* btnFont = isWaiting ? boldFont : monoBold;
    float btnFontSize = btnFont->FontSize;
    const char* btnEnd = ImGui::FindRenderedTextEnd(btnText);
    ImVec2 btnTextSz = (btnEnd > btnText)
                           ? btnFont->CalcTextSizeA(btnFontSize, FLT_MAX, 0.0f, btnText, btnEnd)
                           : ImVec2(0.0f, btnFontSize);
    float padX = 6.0f * scale;
    float maxBtnTextW = ImMax(0.0f, keyBtnW - padX * 2.0f);
    float drawW = ImMin(btnTextSz.x, maxBtnTextW);
    float tx = keyBtnX + (keyBtnW - drawW) * 0.5f;
    float ty = btnY + (btnH - btnFontSize) * 0.5f;
    bool btnTrunc = false;
    Tac_DrawTruncatedText(dl, btnFont, btnFontSize, ImVec2(tx, ty), maxBtnTextW, ImGui::GetColorU32(textCol), btnText, &btnTrunc);
    if (btnTrunc && hovered)
    {
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(btnText, btnEnd);
        ImGui::EndTooltip();
    }

    if (outClearClicked != nullptr)
    {
        ImGui::SetCursorScreenPos(ImVec2(keyBtnX + keyBtnW + gap, btnY));
        if (Tac_Button("X##clr", ImVec2(clearW, btnH), TAC_BTN_DANGER))
        {
            *outClearClicked = true;
        }
    }

    ImGui::PopID();
    ImGui::EndGroup();

    return clicked;
}

void DrawDDRunSettingsSection(const char* idSuffix, float scale, bool* pbWaitingDDRunKey)
{
    ImGui::PushID(idSuffix ? idSuffix : "ddrun");

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    bool bDDRun = GetCVarBool("spec_ddrun", false);
    if (Tac_Toggle(Loc("Авто-даблдак / SGS (приседания)", "Auto Double-Duck / SGS"), &bDDRun))
    {
        SetCVarBool("spec_ddrun", bDDRun);
        if (!bDDRun)
            MasterMenu_ResetDDRun();
        MasterMenu_MarkDirty(true);
    }

    if (!bDDRun)
        ImGui::BeginDisabled();

    int ddMode = (GetCVarInt("mm_ddrun_mode", 0) >= 1) ? 1 : 0;
    const char* modeItems[2] = {
        Loc("GS / DDRun (быстрее на ровном, 2-FOG)", "GS / DDRun (Faster Flat, 2-FOG)"),
        Loc("SGS (дольше полёт, выше отскок, 3-FOG)", "SGS (Longer Air, High Bounce, 3-FOG)")
    };
    if (Tac_Combo(Loc("Режим GS / SGS", "GS / SGS Mode"), &ddMode, modeItems, 2))
    {
        SetCVarInt("mm_ddrun_mode", ddMode);
        MasterMenu_MarkDirty(true);
    }

    bool bHybrid = GetCVarBool("mm_ddrun_hybrid", true);
    if (Tac_Toggle(Loc("Гибрид: ПКМ (без альт-огня) / клавиша (AWP+)", "Hybrid: RMB (No Alt-Fire) / Key (AWP+)"), &bHybrid))
    {
        SetCVarBool("mm_ddrun_hybrid", bHybrid);
        MasterMenu_ResetDDRun();
        MasterMenu_MarkDirty(true);
    }

    const char* ddKey = GetCVarString("mm_ddrun_key", "mouse5");
    char keyDisp[64];
    FormatKeyDisplay(ddKey, keyDisp, sizeof(keyDisp));
    bool bWaiting = pbWaitingDDRunKey ? *pbWaitingDDRunKey : false;
    bool bClear = false;
    const char* keyLabel = bHybrid
        ? Loc("Клавиша для AWP / ножа / M4A1", "Key for AWP / Knife / M4A1")
        : Loc("Клавиша удержания", "Hold Key");
    if (Tac_KeybindRow("ddrun_hold_key", keyLabel, keyDisp, bWaiting, &bClear))
    {
        if (pbWaitingDDRunKey)
            *pbWaitingDDRunKey = !(*pbWaitingDDRunKey);
    }
    if (bClear)
    {
        SetCVarString("mm_ddrun_key", "");
        if (pbWaitingDDRunKey)
            *pbWaitingDDRunKey = false;
        MasterMenu_ResetDDRun();
        MasterMenu_MarkDirty(true);
    }

    bool bAutoStrafe = GetCVarBool("mm_ddrun_autostrafe", false);
    if (Tac_Toggle(Loc("Авто-стрейф при GS/SGS (без тряски)", "Auto-Strafe in GS/SGS (No Shake)"), &bAutoStrafe))
    {
        SetCVarBool("mm_ddrun_autostrafe", bAutoStrafe);
        MasterMenu_MarkDirty(true);
    }

    if (!bDDRun)
        ImGui::EndDisabled();

    (void)scale;
    ImGui::PopID();
}

// -----------------------------------------------------------------------------
// Map Thumbnail & Ability Texture Caches
// -----------------------------------------------------------------------------
static std::map<std::string, GLuint> s_MapTextureCache;

GLuint GetMapThumbnailTexture(const char* mapName)
{
    if (!mapName || !mapName[0])
        return 0;

    auto it = s_MapTextureCache.find(mapName);
    if (it != s_MapTextureCache.end())
        return it->second;

    char path[260];
    snprintf(path, sizeof(path), "cstrike/metahook/maps/%s.png", mapName);

    int w = 0, h = 0, comp = 0;
    stbi_set_flip_vertically_on_load(false);
    unsigned char* data = stbi_load(path, &w, &h, &comp, 4);
    if (!data)
    {
        snprintf(path, sizeof(path), "metahook/maps/%s.png", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "cstrike/metahook/maps/%s.jpg", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "cstrike/overviews/%s.bmp", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "overviews/%s.bmp", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "cstrike/overviews/%s.tga", mapName);
        data = stbi_load(path, &w, &h, &comp, 4);
    }

    if (!data)
    {
        s_MapTextureCache[mapName] = 0;
        return 0;
    }

    GLuint texId = 0;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);

    s_MapTextureCache[mapName] = texId;
    return texId;
}

void ClearMapTextureCache(void)
{
    for (auto& pair : s_MapTextureCache)
    {
        if (pair.second != 0)
            glDeleteTextures(1, &pair.second);
    }
    s_MapTextureCache.clear();
}

static std::unordered_map<std::string, GLuint> s_AbilityTextureCache;

GLuint GetAbilityTexture(const char* id)
{
    if (!id || !id[0])
        return 0;

    auto it = s_AbilityTextureCache.find(id);
    if (it != s_AbilityTextureCache.end())
        return it->second;

    char path[260];
    snprintf(path, sizeof(path), "cstrike/metahook/abilities/%s.jpg", id);

    int w = 0, h = 0, comp = 0;
    stbi_set_flip_vertically_on_load(false);
    unsigned char* data = stbi_load(path, &w, &h, &comp, 4);
    if (!data)
    {
        snprintf(path, sizeof(path), "metahook/abilities/%s.jpg", id);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "cstrike/metahook/abilities/%s.png", id);
        data = stbi_load(path, &w, &h, &comp, 4);
    }
    if (!data)
    {
        snprintf(path, sizeof(path), "metahook/abilities/%s.png", id);
        data = stbi_load(path, &w, &h, &comp, 4);
    }

    if (!data)
    {
        s_AbilityTextureCache[id] = 0;
        return 0;
    }

    GLuint texId = 0;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);

    s_AbilityTextureCache[id] = texId;
    return texId;
}

void ClearAbilityTextureCache(void)
{
    for (auto& pair : s_AbilityTextureCache)
    {
        if (pair.second != 0)
            glDeleteTextures(1, &pair.second);
    }
    s_AbilityTextureCache.clear();
}

static std::unordered_map<std::string, TextureInfo> s_KnifeIconTextureCache;

TextureInfo GetKnifeIconTexture(const char* knifeKey)
{
    TextureInfo empty = { 0, 0, 0 };
    if (!knifeKey || !knifeKey[0])
        return empty;

    auto it = s_KnifeIconTextureCache.find(knifeKey);
    if (it != s_KnifeIconTextureCache.end())
        return it->second;

    char path[260];
    snprintf(path, sizeof(path), "cstrike/metahook/textures/knives/%s.png", knifeKey);

    int w = 0, h = 0, comp = 0;
    stbi_set_flip_vertically_on_load(false);
    unsigned char* data = stbi_load(path, &w, &h, &comp, 4);
    if (!data)
    {
        snprintf(path, sizeof(path), "metahook/textures/knives/%s.png", knifeKey);
        data = stbi_load(path, &w, &h, &comp, 4);
    }

    if (!data)
    {
        s_KnifeIconTextureCache[knifeKey] = empty;
        return empty;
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
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);

    glBindTexture(GL_TEXTURE_2D, (GLuint)lastTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, lastUnpack);

    TextureInfo info = { texId, w, h };
    s_KnifeIconTextureCache[knifeKey] = info;
    return info;
}

void ClearKnifeIconTextureCache(void)
{
    for (auto& pair : s_KnifeIconTextureCache)
    {
        if (pair.second.texId != 0)
            glDeleteTextures(1, &pair.second.texId);
    }
    s_KnifeIconTextureCache.clear();
}

// -----------------------------------------------------------------------------
// Async Explorer Dialogs (Skybox, Particle PNG & Demo Folder — Wide-char / UTF-8)
// -----------------------------------------------------------------------------
struct AsyncFileDialog
{
    HANDLE hThread;
    volatile bool bActive;
    volatile bool bHasNewResult;
    char szResult[MAX_PATH * 3];       // UTF-8
    wchar_t wszInitialDir[MAX_PATH * 2];
    wchar_t wszTitle[160];
    const wchar_t* lpstrFilter;
};

static AsyncFileDialog g_SkyboxAsyncDialog = {
    NULL, false, false, { 0 }, { 0 }, { 0 },
    L"Image & GIF Files (*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif\0All Files (*.*)\0*.*\0"
};

static AsyncFileDialog g_ParticleAsyncDialog = {
    NULL, false, false, { 0 }, { 0 }, { 0 },
    L"PNG & Image Files (*.png;*.jpg;*.jpeg;*.bmp;*.tga)\0*.png;*.jpg;*.jpeg;*.bmp;*.tga\0All Files (*.*)\0*.*\0"
};

static char s_szLastPickedParticlePath[MAX_PATH * 3] = "";

static DWORD WINAPI AsyncFileDialogThread(LPVOID lpParam)
{
    AsyncFileDialog* pDlg = (AsyncFileDialog*)lpParam;
    if (!pDlg) return 0;

    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

    HRESULT hrCom = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    wchar_t wszFile[MAX_PATH * 2] = { 0 };
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFilter = pDlg->lpstrFilter;
    ofn.lpstrFile = wszFile;
    ofn.nMaxFile = (DWORD)(sizeof(wszFile) / sizeof(wszFile[0]));
    ofn.lpstrTitle = pDlg->wszTitle;
    ofn.lpstrInitialDir = pDlg->wszInitialDir[0] ? pDlg->wszInitialDir : NULL;
    ofn.Flags = OFN_EXPLORER | OFN_ENABLESIZING | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;

    if (GetOpenFileNameW(&ofn))
    {
        std::string utf8 = Demos_WideToUtf8(wszFile);
        strncpy(pDlg->szResult, utf8.c_str(), sizeof(pDlg->szResult) - 1);
        pDlg->szResult[sizeof(pDlg->szResult) - 1] = '\0';
        pDlg->bHasNewResult = true;
    }

    if (SUCCEEDED(hrCom))
        CoUninitialize();

    pDlg->bActive = false;
    return 0;
}

static void StartAsyncFileDialog(AsyncFileDialog* pDlg, const char* title, const char* relSubDir)
{
    if (!pDlg || pDlg->bActive)
        return;

    pDlg->bActive = true;
    pDlg->bHasNewResult = false;
    pDlg->szResult[0] = '\0';

    std::wstring wTitle = Demos_Utf8ToWide(title ? title : "");
    wcsncpy(pDlg->wszTitle, wTitle.c_str(), (sizeof(pDlg->wszTitle) / sizeof(pDlg->wszTitle[0])) - 1);
    pDlg->wszTitle[(sizeof(pDlg->wszTitle) / sizeof(pDlg->wszTitle[0])) - 1] = L'\0';

    wchar_t wszCwd[MAX_PATH * 2] = { 0 };
    DWORD len = GetCurrentDirectoryW((DWORD)(sizeof(wszCwd) / sizeof(wszCwd[0])), wszCwd);
    if (len > 0 && relSubDir && relSubDir[0])
    {
        std::wstring wSub = Demos_Utf8ToWide(relSubDir);
        std::wstring wInit = std::wstring(wszCwd) + wSub;
        wcsncpy(pDlg->wszInitialDir, wInit.c_str(), (sizeof(pDlg->wszInitialDir) / sizeof(pDlg->wszInitialDir[0])) - 1);
        pDlg->wszInitialDir[(sizeof(pDlg->wszInitialDir) / sizeof(pDlg->wszInitialDir[0])) - 1] = L'\0';
    }
    else
    {
        pDlg->wszInitialDir[0] = L'\0';
    }

    if (pDlg->hThread)
    {
        CloseHandle(pDlg->hThread);
        pDlg->hThread = NULL;
    }

    pDlg->hThread = CreateThread(NULL, 0, AsyncFileDialogThread, pDlg, 0, NULL);
}

void StartSkyboxAsyncDialog(void)
{
    StartAsyncFileDialog(
        &g_SkyboxAsyncDialog,
        Loc("Выберите кастомный скайбокс (Изображение или GIF)",
            "Select Custom Skybox (Image or GIF)"),
        "\\cstrike\\metahook\\skyboxes");
}

void PollSkyboxAsyncDialog(void)
{
    if (g_SkyboxAsyncDialog.bHasNewResult)
    {
        g_SkyboxAsyncDialog.bHasNewResult = false;
        SetCVarString("wm_custom_sky_path", g_SkyboxAsyncDialog.szResult);
        SetCVarBool("wm_custom_sky_enable", true);
        MasterMenu_MarkDirty(true);
    }

    if (!g_SkyboxAsyncDialog.bActive && g_SkyboxAsyncDialog.hThread)
    {
        CloseHandle(g_SkyboxAsyncDialog.hThread);
        g_SkyboxAsyncDialog.hThread = NULL;
    }
}

bool IsSkyboxDialogActive(void)
{
    return g_SkyboxAsyncDialog.bActive;
}

void StartParticleAsyncDialog(void)
{
    StartAsyncFileDialog(
        &g_ParticleAsyncDialog,
        Loc("Выберите спрайт частиц (PNG / Изображение)",
            "Select Particle Sprite (PNG / Image)"),
        "\\cstrike\\metahook\\valorant");
}

void PollParticleAsyncDialog(void)
{
    if (g_ParticleAsyncDialog.bHasNewResult)
    {
        g_ParticleAsyncDialog.bHasNewResult = false;
        strncpy(s_szLastPickedParticlePath, g_ParticleAsyncDialog.szResult, sizeof(s_szLastPickedParticlePath) - 1);
        s_szLastPickedParticlePath[sizeof(s_szLastPickedParticlePath) - 1] = '\0';

        SetCVarString("wm_part_custom_path", g_ParticleAsyncDialog.szResult);
        SetCVarInt("wm_part_shape", 5); // PARTICLE_SHAPE_CUSTOM_PNG
        MasterMenu_MarkDirty(true);
    }

    if (!g_ParticleAsyncDialog.bActive && g_ParticleAsyncDialog.hThread)
    {
        CloseHandle(g_ParticleAsyncDialog.hThread);
        g_ParticleAsyncDialog.hThread = NULL;
    }
}

bool IsParticleDialogActive(void)
{
    return g_ParticleAsyncDialog.bActive;
}

const char* GetLastPickedParticlePath(void)
{
    return s_szLastPickedParticlePath;
}

void ClearLastPickedParticlePath(void)
{
    s_szLastPickedParticlePath[0] = '\0';
}

// -----------------------------------------------------------------------------
// Async Folder Picker Dialog (Demo Storage Folder — IFileOpenDialog + SHBrowseForFolderW fallback)
// -----------------------------------------------------------------------------
struct AsyncFolderDialog
{
    HANDLE hThread;
    volatile bool bActive;
    volatile bool bHasNewResult;
    char szResult[MAX_PATH * 3]; // UTF-8
    wchar_t wszInitialDir[MAX_PATH * 2];
    wchar_t wszTitle[160];
};

static AsyncFolderDialog g_DemoFolderAsyncDialog = { NULL, false, false, { 0 }, { 0 }, { 0 } };

typedef HRESULT (WINAPI *PFN_SHCreateItemFromParsingName)(PCWSTR pszPath, IBindCtx *pbc, REFIID riid, void **ppv);

static int CALLBACK BrowseForFolderCallbackW(HWND hwnd, UINT uMsg, LPARAM lParam, LPARAM lpData)
{
    (void)lParam;
    if (uMsg == BFFM_INITIALIZED && lpData != 0)
        SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, lpData);
    return 0;
}

static DWORD WINAPI AsyncFolderDialogThread(LPVOID lpParam)
{
    AsyncFolderDialog* pDlg = (AsyncFolderDialog*)lpParam;
    if (!pDlg) return 0;

    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    HRESULT hrCom = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    bool picked = false;
    std::wstring chosenW;

    // 1. Modern Windows Explorer folder picker (also supported on modern Wine/Proton)
    IFileOpenDialog* pFod = NULL;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, (void**)&pFod);
    if (SUCCEEDED(hr) && pFod)
    {
        DWORD opts = 0;
        if (SUCCEEDED(pFod->GetOptions(&opts)))
            pFod->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);

        if (pDlg->wszTitle[0])
            pFod->SetTitle(pDlg->wszTitle);

        if (pDlg->wszInitialDir[0])
        {
            HMODULE hShell32 = GetModuleHandleW(L"shell32.dll");
            if (!hShell32) hShell32 = LoadLibraryW(L"shell32.dll");
            PFN_SHCreateItemFromParsingName pfnCreateItem = hShell32
                ? (PFN_SHCreateItemFromParsingName)GetProcAddress(hShell32, "SHCreateItemFromParsingName")
                : NULL;
            if (pfnCreateItem)
            {
                IShellItem* pInitItem = NULL;
                if (SUCCEEDED(pfnCreateItem(pDlg->wszInitialDir, NULL, IID_IShellItem, (void**)&pInitItem)) && pInitItem)
                {
                    pFod->SetFolder(pInitItem);
                    pInitItem->Release();
                }
            }
        }

        hr = pFod->Show(NULL);
        if (SUCCEEDED(hr))
        {
            IShellItem* pItem = NULL;
            if (SUCCEEDED(pFod->GetResult(&pItem)) && pItem)
            {
                PWSTR pszPath = NULL;
                if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath)
                {
                    chosenW = pszPath;
                    CoTaskMemFree(pszPath);
                    picked = true;
                }
                pItem->Release();
            }
        }
        else if (hr != HRESULT_FROM_WIN32(ERROR_CANCELLED))
        {
            // Some minimal Wine/Proton builds fail Show() with E_NOTIMPL -> fall through to SHBrowseForFolderW
            pFod->Release();
            pFod = NULL;
        }
        if (pFod)
            pFod->Release();
    }

    // 2. Fallback for older Wine/Proton prefixes where IFileOpenDialog is unavailable
    if (!picked && hr != HRESULT_FROM_WIN32(ERROR_CANCELLED))
    {
        wchar_t wszDisplay[MAX_PATH] = { 0 };
        BROWSEINFOW bi;
        memset(&bi, 0, sizeof(bi));
        bi.hwndOwner = NULL;
        bi.pszDisplayName = wszDisplay;
        bi.lpszTitle = pDlg->wszTitle;
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_USENEWUI;
        bi.lpfn = BrowseForFolderCallbackW;
        bi.lParam = (LPARAM)(pDlg->wszInitialDir[0] ? pDlg->wszInitialDir : NULL);

        PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
        if (pidl)
        {
            wchar_t wszPath[MAX_PATH * 2] = { 0 };
            if (SHGetPathFromIDListW(pidl, wszPath))
            {
                chosenW = wszPath;
                picked = true;
            }
            CoTaskMemFree(pidl);
        }
    }

    if (picked && !chosenW.empty())
    {
        std::string utf8 = Demos_WideToUtf8(chosenW.c_str());
        strncpy(pDlg->szResult, utf8.c_str(), sizeof(pDlg->szResult) - 1);
        pDlg->szResult[sizeof(pDlg->szResult) - 1] = '\0';
        pDlg->bHasNewResult = true;
    }

    if (SUCCEEDED(hrCom))
        CoUninitialize();

    pDlg->bActive = false;
    return 0;
}

void StartDemoFolderAsyncDialog(void)
{
    if (g_DemoFolderAsyncDialog.bActive)
        return;

    g_DemoFolderAsyncDialog.bActive = true;
    g_DemoFolderAsyncDialog.bHasNewResult = false;
    g_DemoFolderAsyncDialog.szResult[0] = '\0';

    std::wstring wTitle = Demos_Utf8ToWide(Loc("Выберите папку для сохранения демок", "Select Demo Storage Folder"));
    wcsncpy(g_DemoFolderAsyncDialog.wszTitle, wTitle.c_str(), (sizeof(g_DemoFolderAsyncDialog.wszTitle) / sizeof(g_DemoFolderAsyncDialog.wszTitle[0])) - 1);
    g_DemoFolderAsyncDialog.wszTitle[(sizeof(g_DemoFolderAsyncDialog.wszTitle) / sizeof(g_DemoFolderAsyncDialog.wszTitle[0])) - 1] = L'\0';

    std::string curDir = Demos_GetResolvedDir();
    Demos_EnsureDirExists(curDir);
    std::wstring wInit = Demos_Utf8ToWide(curDir.c_str());
    wcsncpy(g_DemoFolderAsyncDialog.wszInitialDir, wInit.c_str(), (sizeof(g_DemoFolderAsyncDialog.wszInitialDir) / sizeof(g_DemoFolderAsyncDialog.wszInitialDir[0])) - 1);
    g_DemoFolderAsyncDialog.wszInitialDir[(sizeof(g_DemoFolderAsyncDialog.wszInitialDir) / sizeof(g_DemoFolderAsyncDialog.wszInitialDir[0])) - 1] = L'\0';

    if (g_DemoFolderAsyncDialog.hThread)
    {
        CloseHandle(g_DemoFolderAsyncDialog.hThread);
        g_DemoFolderAsyncDialog.hThread = NULL;
    }

    g_DemoFolderAsyncDialog.hThread = CreateThread(NULL, 0, AsyncFolderDialogThread, &g_DemoFolderAsyncDialog, 0, NULL);
}

void PollDemoFolderAsyncDialog(void)
{
    if (g_DemoFolderAsyncDialog.bHasNewResult)
    {
        g_DemoFolderAsyncDialog.bHasNewResult = false;
        SetCVarString("mm_demo_dir", g_DemoFolderAsyncDialog.szResult);
        Demos_EnsureDirExists(g_DemoFolderAsyncDialog.szResult);
        Demos_MarkDirtyList();
        MasterMenu_MarkDirty(true);
        Demos_SetStatusMessage(Loc("Папка сохранения демок обновлена.", "Demo storage folder updated."), false);
    }

    if (!g_DemoFolderAsyncDialog.bActive && g_DemoFolderAsyncDialog.hThread)
    {
        CloseHandle(g_DemoFolderAsyncDialog.hThread);
        g_DemoFolderAsyncDialog.hThread = NULL;
    }
}

bool IsDemoFolderDialogActive(void)
{
    return g_DemoFolderAsyncDialog.bActive;
}
