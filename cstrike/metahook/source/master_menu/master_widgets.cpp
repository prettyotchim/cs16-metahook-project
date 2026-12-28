#include "master_widgets.h"
#include "master_theme.h"
#include "master_menu.h"

#include <imgui_internal.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <float.h>

static float s_TacScale = 1.0f;

// Card search-jump highlight & one-shot auto-scroll state
static char  s_HighlightCardId[64] = "";
static float s_HighlightTimer = 0.0f;
static float s_HighlightDuration = 2.4f;
static int   s_HighlightScrollWaitFrames = 0;
static bool  s_HighlightScrollPending = false;
static bool  s_HighlightActiveStack[16] = { false };
static int   s_HighlightStackDepth = 0;

void Tac_HighlightCard(const char* cardId, float durationSec)
{
    if (!cardId || !cardId[0])
    {
        Tac_ClearCardHighlight();
        return;
    }
    strncpy(s_HighlightCardId, cardId, sizeof(s_HighlightCardId) - 1);
    s_HighlightCardId[sizeof(s_HighlightCardId) - 1] = '\0';
    s_HighlightDuration = (durationSec > 0.2f) ? durationSec : 2.4f;
    s_HighlightTimer = s_HighlightDuration;
    s_HighlightScrollWaitFrames = 1; // Wait 1 frame so AutoResizeY child heights settle
    s_HighlightScrollPending = true;
}

void Tac_UpdateCardHighlight(float dt)
{
    if (s_HighlightTimer > 0.0f)
    {
        if (dt > 0.0f && dt < 0.25f)
            s_HighlightTimer -= dt;
        if (s_HighlightTimer <= 0.0f)
            Tac_ClearCardHighlight();
    }
    if (s_HighlightScrollPending && s_HighlightScrollWaitFrames > 0)
        s_HighlightScrollWaitFrames--;
}

void Tac_ClearCardHighlight(void)
{
    s_HighlightCardId[0] = '\0';
    s_HighlightTimer = 0.0f;
    s_HighlightScrollPending = false;
    s_HighlightScrollWaitFrames = 0;
}

static inline ImU32 ToU32(const ImVec4& col)
{
    return ImGui::GetColorU32(col);
}

static inline ImFont* GetFontReg(void)
{
    ImFont* f = MasterTheme_GetFontRegular();
    return f ? f : ImGui::GetFont();
}

static inline ImFont* GetFontBold(void)
{
    ImFont* f = MasterTheme_GetFontBold();
    return f ? f : GetFontReg();
}

static inline ImFont* GetFontMonoBold(void)
{
    ImFont* f = MasterTheme_GetFontMonoBold();
    return f ? f : GetFontReg();
}

static void ShowStrippedTooltip(const char* text)
{
    if (!text) return;
    const char* end = ImGui::FindRenderedTextEnd(text);
    if (end > text)
    {
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(text, end);
        ImGui::EndTooltip();
    }
}

void Tac_SetScale(float scale)
{
    s_TacScale = (scale > 0.1f) ? scale : 1.0f;
}

float Tac_GetScale(void)
{
    return s_TacScale;
}

void Tac_DrawTruncatedText(ImDrawList* dl, ImFont* font, float fontSize,
                           const ImVec2& pos, float maxWidth, ImU32 color,
                           const char* text, bool* outTruncated)
{
    if (outTruncated) *outTruncated = false;
    if (!dl || !text || !text[0]) return;

    if (!font) font = ImGui::GetFont();
    if (!font) return;
    if (fontSize <= 0.0f) fontSize = font->FontSize;

    const char* textEnd = ImGui::FindRenderedTextEnd(text);
    if (textEnd <= text) return;

    if (maxWidth <= 0.0f)
    {
        if (outTruncated) *outTruncated = true;
        return;
    }

    ImVec2 fullSz = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text, textEnd);
    if (fullSz.x <= maxWidth)
    {
        dl->AddText(font, fontSize, pos, color, text, textEnd);
        return;
    }

    if (outTruncated) *outTruncated = true;

    const char* ellipsis = "...";
    float ellipW = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, ellipsis, ellipsis + 3).x;
    if (maxWidth < ellipW)
    {
        if (maxWidth >= 4.0f)
        {
            dl->PushClipRect(pos, ImVec2(pos.x + maxWidth, pos.y + fontSize + 4.0f), true);
            dl->AddText(font, fontSize, pos, color, ellipsis, ellipsis + 3);
            dl->PopClipRect();
        }
        return;
    }

    float avail = maxWidth - ellipW;
    const char* fitEnd = text;
    font->CalcTextSizeA(fontSize, avail, 0.0f, text, textEnd, &fitEnd);

    // Step back across UTF-8 boundaries if rounding pushed past avail or trailing spaces
    while (fitEnd > text)
    {
        if (*(fitEnd - 1) == ' ')
        {
            --fitEnd;
            continue;
        }
        float w = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text, fitEnd).x;
        if (w <= avail)
            break;
        fitEnd = ImTextFindPreviousUtf8Codepoint(text, fitEnd);
    }

    if (fitEnd > text)
    {
        float prefixW = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text, fitEnd).x;
        dl->AddText(font, fontSize, pos, color, text, fitEnd);
        dl->AddText(font, fontSize, ImVec2(pos.x + prefixW, pos.y), color, ellipsis, ellipsis + 3);
    }
    else
    {
        dl->AddText(font, fontSize, pos, color, ellipsis, ellipsis + 3);
    }
}

bool Tac_BeginModuleCard(const char* id, const char* title, float width, float height, ImGuiWindowFlags extraWinFlags)
{
    float scale = s_TacScale;
    const TacPalette& p = MasterTheme_GetPalette();

    float w = (width <= 0.0f) ? ImMax(1.0f, ImGui::GetContentRegionAvail().x) : width;
    float h = (height <= 0.0f) ? 0.0f : height;

    ImGuiChildFlags childFlags = ImGuiChildFlags_Borders | ((height <= 0.0f) ? ImGuiChildFlags_AutoResizeY : 0);
    ImGuiWindowFlags winFlags = ((height <= 0.0f) ? ImGuiWindowFlags_NoScrollbar : 0) | extraWinFlags;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * scale, 10.0f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 2.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.5f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.Panel);
    ImGui::PushStyleColor(ImGuiCol_Border, p.BorderInk);

    bool isHighlighted = (id && id[0] && s_HighlightTimer > 0.0f && s_HighlightCardId[0] && strcmp(id, s_HighlightCardId) == 0);
    if (s_HighlightStackDepth < 16)
        s_HighlightActiveStack[s_HighlightStackDepth] = isHighlighted;
    s_HighlightStackDepth++;

    bool open = ImGui::BeginChild(id ? id : "##TacCard", ImVec2(w, h), childFlags, winFlags);
    if (open)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 childPos = ImGui::GetWindowPos();
        float cardW = ImGui::GetWindowWidth();
        float headerH = 28.0f * scale;

        // Header strip across full card width
        dl->AddRectFilled(childPos, ImVec2(childPos.x + cardW, childPos.y + headerH), ToU32(p.HeaderBg));

        // 1px top inner bevel
        dl->AddLine(ImVec2(childPos.x + 1.0f, childPos.y + 1.0f),
                    ImVec2(childPos.x + cardW - 1.0f, childPos.y + 1.0f),
                    ToU32(p.Bevel), 1.0f);

        // 2px Accent bottom border
        dl->AddRectFilled(ImVec2(childPos.x, childPos.y + headerH - 2.0f),
                          ImVec2(childPos.x + cardW, childPos.y + headerH),
                          ToU32(p.Accent));

        // 6*scale Accent square on left
        float sq = 6.0f * scale;
        float sqX = childPos.x + 10.0f * scale;
        float sqY = childPos.y + (headerH - 2.0f - sq) * 0.5f;
        dl->AddRectFilled(ImVec2(sqX, sqY), ImVec2(sqX + sq, sqY + sq), ToU32(p.Accent));

        // Truncated FontBold title
        if (title && title[0])
        {
            ImFont* boldFont = GetFontBold();
            float fontSize = boldFont->FontSize;
            float textX = sqX + sq + 8.0f * scale;
            float textY = childPos.y + (headerH - 2.0f - fontSize) * 0.5f;
            float maxTextW = ImMax(0.0f, cardW - 32.0f * scale);
            bool truncated = false;
            Tac_DrawTruncatedText(dl, boldFont, fontSize, ImVec2(textX, textY), maxTextW, ToU32(p.HeaderText), title, &truncated);
            if (truncated && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                ImGui::IsMouseHoveringRect(childPos, ImVec2(childPos.x + cardW, childPos.y + headerH)))
            {
                ShowStrippedTooltip(title);
            }
        }

        // Content start cursor below header
        ImGui::SetCursorScreenPos(ImVec2(childPos.x + 12.0f * scale, childPos.y + headerH + 10.0f * scale));
    }

    return open;
}

void Tac_EndModuleCard(void)
{
    bool isHighlighted = false;
    if (s_HighlightStackDepth > 0)
    {
        s_HighlightStackDepth--;
        if (s_HighlightStackDepth < 16)
            isHighlighted = s_HighlightActiveStack[s_HighlightStackDepth];
    }

    ImGui::EndChild();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);

    ImVec2 rMin = ImGui::GetItemRectMin();
    ImVec2 rMax = ImGui::GetItemRectMax();
    if (rMax.x > rMin.x && rMax.y > rMin.y)
    {
        const TacPalette& p = MasterTheme_GetPalette();
        float off = 3.0f * s_TacScale;
        ImDrawList* parentDl = ImGui::GetWindowDrawList();
        parentDl->AddRectFilled(
            ImVec2(rMin.x + off, rMin.y + off),
            ImVec2(rMax.x + off, rMax.y + off),
            ToU32(p.ShadowHard),
            2.0f * s_TacScale);

        if (isHighlighted && s_HighlightTimer > 0.0f)
        {
            // One-shot smooth jump-scroll into the card's scrollable parent after 1 layout frame
            if (s_HighlightScrollPending && s_HighlightScrollWaitFrames <= 0)
            {
                ImGuiWindow* parentWin = ImGui::GetCurrentWindow();
                if (parentWin && parentWin->ScrollMax.y > 0.0f)
                {
                    float marginTop = 18.0f * s_TacScale;
                    float winTop = parentWin->Pos.y;
                    float winBot = winTop + parentWin->Size.y;
                    if (rMin.y < winTop + marginTop || rMax.y > winBot - 12.0f * s_TacScale)
                    {
                        float targetScroll = parentWin->Scroll.y + (rMin.y - (winTop + marginTop));
                        targetScroll = ImClamp(targetScroll, 0.0f, parentWin->ScrollMax.y);
                        ImGui::SetScrollY(parentWin, targetScroll);
                    }
                }
                s_HighlightScrollPending = false;
            }

            float norm = ImClamp(s_HighlightTimer / ImMax(0.2f, s_HighlightDuration), 0.0f, 1.0f);
            float pulse = 0.65f + 0.35f * sinf((s_HighlightDuration - s_HighlightTimer) * 9.0f);
            float fade = ImMin(1.0f, norm * 2.2f);
            float alpha = fade * pulse;
            float rounding = 2.0f * s_TacScale;

            ImVec4 glowCol(p.Accent.x, p.Accent.y, p.Accent.z, alpha * 0.30f);
            ImVec4 edgeCol(p.Accent.x, p.Accent.y, p.Accent.z, ImClamp(fade * (0.75f + 0.25f * pulse), 0.0f, 1.0f));
            float haloPad = 3.0f * s_TacScale;
            parentDl->AddRect(
                ImVec2(rMin.x - haloPad, rMin.y - haloPad),
                ImVec2(rMax.x + haloPad, rMax.y + haloPad),
                ToU32(glowCol), rounding + haloPad, 0, 3.0f * s_TacScale);
            parentDl->AddRect(
                rMin, rMax,
                ToU32(edgeCol), rounding, 0, 2.5f * s_TacScale);
        }
    }
}

bool Tac_Toggle(const char* label, bool* v)
{
    if (!label || !v) return false;

    float scale = s_TacScale;
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float h = 26.0f * scale;
    ImVec2 pos = ImGui::GetCursorScreenPos();

    bool pressed = ImGui::InvisibleButton(label, ImVec2(availW, h));
    if (pressed)
    {
        *v = !(*v);
        MasterMenu_PlayClickSFX();
    }

    bool hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    float swW = 64.0f * scale;
    float swH = 22.0f * scale;
    float swX = pos.x + availW - swW;
    float swY = pos.y + (h - swH) * 0.5f;

    ImFont* regFont = GetFontReg();
    float regSize = regFont->FontSize;
    float maxLabelW = ImMax(0.0f, swX - pos.x - 10.0f * scale);
    float labelY = pos.y + (h - regSize) * 0.5f;
    bool truncated = false;
    Tac_DrawTruncatedText(dl, regFont, regSize, ImVec2(pos.x, labelY), maxLabelW, ToU32(p.Ink), label, &truncated);
    if (truncated && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ShowStrippedTooltip(label);

    // Switch track well
    dl->AddRectFilled(ImVec2(swX, swY), ImVec2(swX + swW, swY + swH), ToU32(p.Well));

    float halfW = swW * 0.5f;
    float inset = 2.0f * scale;
    ImFont* monoFont = GetFontMonoBold();
    float monoSize = ImMin(monoFont->FontSize, 11.5f * scale);

    ImVec2 offSz = monoFont->CalcTextSizeA(monoSize, FLT_MAX, 0.0f, "OFF", "OFF" + 3);
    ImVec2 onSz = monoFont->CalcTextSizeA(monoSize, FLT_MAX, 0.0f, "ON", "ON" + 2);

    if (*v)
    {
        // Active ON thumb on right half
        ImVec4 fillCol = hovered ? p.AccentHover : p.Accent;
        dl->AddRectFilled(ImVec2(swX + halfW, swY + inset),
                          ImVec2(swX + swW - inset, swY + swH - inset),
                          ToU32(fillCol));
        dl->AddText(monoFont, monoSize,
                    ImVec2(swX + (halfW - offSz.x) * 0.5f, swY + (swH - offSz.y) * 0.5f),
                    ToU32(p.Muted), "OFF", "OFF" + 3);
        dl->AddText(monoFont, monoSize,
                    ImVec2(swX + halfW + (halfW - onSz.x) * 0.5f, swY + (swH - onSz.y) * 0.5f),
                    ToU32(p.AccentText), "ON", "ON" + 2);
    }
    else
    {
        // Active OFF thumb on left half
        dl->AddRectFilled(ImVec2(swX + inset, swY + inset),
                          ImVec2(swX + halfW, swY + swH - inset),
                          ToU32(p.PanelHi));
        dl->AddRect(ImVec2(swX + inset, swY + inset),
                    ImVec2(swX + halfW, swY + swH - inset),
                    ToU32(p.BorderInk), 0.0f, 0, 1.0f);
        dl->AddText(monoFont, monoSize,
                    ImVec2(swX + (halfW - offSz.x) * 0.5f, swY + (swH - offSz.y) * 0.5f),
                    ToU32(p.Ink), "OFF", "OFF" + 3);
        dl->AddText(monoFont, monoSize,
                    ImVec2(swX + halfW + (halfW - onSz.x) * 0.5f, swY + (swH - onSz.y) * 0.5f),
                    ToU32(p.Muted), "ON", "ON" + 2);
    }

    dl->AddRect(ImVec2(swX, swY), ImVec2(swX + swW, swY + swH),
                ToU32(hovered ? p.Accent : p.BorderInk), 0.0f, 0, 1.0f);

    return pressed;
}

static void DrawSliderVisuals(ImDrawList* dl, const TacPalette& p, float scale,
                              const ImVec2& pos, float availW, const char* label,
                              const char* valBuf, float t, bool hovered, bool active)
{
    ImFont* regFont = GetFontReg();
    ImFont* monoFont = GetFontMonoBold();
    float regSize = regFont->FontSize;
    float monoSize = monoFont->FontSize;

    // Row 1: inverted readout badge on right, truncated label on left
    ImVec2 valSz = monoFont->CalcTextSizeA(monoSize, FLT_MAX, 0.0f, valBuf);
    float leftStripe = 3.0f * scale;
    float padX = 6.0f * scale;
    float badgeH = 18.0f * scale;
    float badgeW = ImClamp(valSz.x + leftStripe + padX * 2.0f, 38.0f * scale, ImMax(42.0f * scale, availW * 0.45f));
    float badgeX = pos.x + availW - badgeW;
    float badgeY = pos.y + 1.0f * scale;

    dl->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeW, badgeY + badgeH), ToU32(p.HeaderBg));
    dl->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + leftStripe, badgeY + badgeH), ToU32(p.Accent));

    ImVec4 readoutVec = MasterTheme_IsDark() ? ImVec4(0.224f, 1.000f, 0.078f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    Tac_DrawTruncatedText(dl, monoFont, monoSize,
                          ImVec2(badgeX + leftStripe + padX, badgeY + (badgeH - monoSize) * 0.5f),
                          ImMax(0.0f, badgeW - leftStripe - padX * 1.5f),
                          ToU32(readoutVec), valBuf);

    float maxLabelW = ImMax(0.0f, badgeX - pos.x - 8.0f * scale);
    float labelY = pos.y + (20.0f * scale - regSize) * 0.5f;
    bool truncated = false;
    Tac_DrawTruncatedText(dl, regFont, regSize, ImVec2(pos.x, labelY), maxLabelW, ToU32(p.Ink), label, &truncated);
    if (truncated && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ShowStrippedTooltip(label);

    // Row 2: 12*scale well track + striped accent fill + 11 ruler ticks + 10x18*scale sharp thumb
    float thumbW = 10.0f * scale;
    float thumbH = 18.0f * scale;
    float trackH = 12.0f * scale;
    float trackX = pos.x + thumbW * 0.5f;
    float trackW = ImMax(1.0f, availW - thumbW);
    float trackY = pos.y + 22.0f * scale + (20.0f * scale - trackH) * 0.5f;
    float fillX = trackX + ImClamp(t, 0.0f, 1.0f) * trackW;

    dl->AddRectFilled(ImVec2(trackX, trackY), ImVec2(trackX + trackW, trackY + trackH), ToU32(p.Well));

    if (fillX > trackX + 0.5f)
    {
        dl->AddRectFilled(ImVec2(trackX, trackY), ImVec2(fillX, trackY + trackH), ToU32(p.Accent));
        dl->PushClipRect(ImVec2(trackX, trackY), ImVec2(fillX, trackY + trackH), true);
        float step = 6.0f * scale;
        ImU32 stripeCol = ToU32(p.AccentDark);
        float stripeThick = ImMax(1.2f, 1.6f * scale);
        for (float sx = trackX - trackH; sx < fillX + trackH; sx += step)
        {
            dl->AddLine(ImVec2(sx, trackY + trackH), ImVec2(sx + trackH, trackY), stripeCol, stripeThick);
        }
        dl->PopClipRect();
    }

    // 11 ruler ticks along track bottom
    ImU32 tickCol = ToU32(p.LineSoft);
    for (int i = 0; i <= 10; ++i)
    {
        float tx = trackX + (trackW * (float)i) / 10.0f;
        float tickH = (i % 5 == 0) ? 5.0f * scale : 3.0f * scale;
        dl->AddLine(ImVec2(tx, trackY + trackH - tickH), ImVec2(tx, trackY + trackH), tickCol, 1.0f);
    }

    dl->AddRect(ImVec2(trackX, trackY), ImVec2(trackX + trackW, trackY + trackH), ToU32(p.BorderInk), 0.0f, 0, 1.0f);

    // 10x18*scale sharp thumb
    float thX0 = fillX - thumbW * 0.5f;
    float thY0 = trackY + (trackH - thumbH) * 0.5f;
    ImVec4 thumbBorder = (active || hovered) ? p.Accent : (MasterTheme_IsDark() ? p.InkSoft : p.BorderInk);
    dl->AddRectFilled(ImVec2(thX0, thY0), ImVec2(thX0 + thumbW, thY0 + thumbH), ToU32(p.PanelHi));
    dl->AddRect(ImVec2(thX0, thY0), ImVec2(thX0 + thumbW, thY0 + thumbH), ToU32(thumbBorder), 0.0f, 0, 1.5f);
    float notchW = ImMax(2.0f, 2.0f * scale);
    dl->AddRectFilled(ImVec2(fillX - notchW * 0.5f, thY0 + 3.0f * scale),
                      ImVec2(fillX + notchW * 0.5f, thY0 + thumbH - 3.0f * scale),
                      ToU32(p.Accent));
}

bool Tac_SliderFloat(const char* label, float* v, float v_min, float v_max, const char* fmt, float step)
{
    if (!label || !v) return false;

    float scale = s_TacScale;
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float totalH = 42.0f * scale;
    ImVec2 pos = ImGui::GetCursorScreenPos();

    ImGui::InvisibleButton(label, ImVec2(availW, totalH));
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();
    bool changed = false;

    float lo = ImMin(v_min, v_max);
    float hi = ImMax(v_min, v_max);
    float span = v_max - v_min;

    float thumbW = 10.0f * scale;
    float trackX = pos.x + thumbW * 0.5f;
    float trackW = ImMax(1.0f, availW - thumbW);

    if (active && ImGui::IsMouseDown(ImGuiMouseButton_Left) && ImGui::IsMousePosValid())
    {
        float mouseX = ImGui::GetIO().MousePos.x;
        float tDrag = ImClamp((mouseX - trackX) / trackW, 0.0f, 1.0f);
        float raw = v_min + tDrag * span;
        if (step > 0.0f)
            raw = roundf((raw - v_min) / step) * step + v_min;
        raw = ImClamp(raw, lo, hi);
        if (fabsf(raw - *v) > 1e-6f)
        {
            *v = raw;
            changed = true;
        }
    }

    float t = (fabsf(span) > 1e-7f) ? ImClamp((*v - v_min) / span, 0.0f, 1.0f) : 0.0f;
    char valBuf[64];
    snprintf(valBuf, sizeof(valBuf), fmt ? fmt : "%.2f", *v);

    DrawSliderVisuals(ImGui::GetWindowDrawList(), p, scale, pos, availW, label, valBuf, t, hovered, active);
    return changed;
}

bool Tac_SliderInt(const char* label, int* v, int v_min, int v_max, const char* fmt, int step)
{
    if (!label || !v) return false;

    float scale = s_TacScale;
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float totalH = 42.0f * scale;
    ImVec2 pos = ImGui::GetCursorScreenPos();

    ImGui::InvisibleButton(label, ImVec2(availW, totalH));
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();
    bool changed = false;

    int lo = ImMin(v_min, v_max);
    int hi = ImMax(v_min, v_max);
    float span = (float)(v_max - v_min);

    float thumbW = 10.0f * scale;
    float trackX = pos.x + thumbW * 0.5f;
    float trackW = ImMax(1.0f, availW - thumbW);

    if (active && ImGui::IsMouseDown(ImGuiMouseButton_Left) && ImGui::IsMousePosValid())
    {
        float mouseX = ImGui::GetIO().MousePos.x;
        float tDrag = ImClamp((mouseX - trackX) / trackW, 0.0f, 1.0f);
        float raw = (float)v_min + tDrag * span;
        if (step > 1)
            raw = roundf((raw - (float)v_min) / (float)step) * (float)step + (float)v_min;
        int nextV = ImClamp((int)roundf(raw), lo, hi);
        if (nextV != *v)
        {
            *v = nextV;
            changed = true;
        }
    }

    float t = (fabsf(span) > 1e-6f) ? ImClamp((float)(*v - v_min) / span, 0.0f, 1.0f) : 0.0f;
    char valBuf[64];
    snprintf(valBuf, sizeof(valBuf), fmt ? fmt : "%d", *v);

    DrawSliderVisuals(ImGui::GetWindowDrawList(), p, scale, pos, availW, label, valBuf, t, hovered, active);
    return changed;
}

bool Tac_BeginCombo(const char* label, const char* preview_value)
{
    if (!label) return false;

    float scale = s_TacScale;
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    const char* labelEnd = ImGui::FindRenderedTextEnd(label);
    bool hasLabel = (labelEnd > label);

    float labelH = hasLabel ? (20.0f * scale) : 0.0f;
    float boxH = 28.0f * scale;
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImFont* regFont = GetFontReg();
    float regSize = regFont->FontSize;

    bool labelTrunc = false;
    if (hasLabel)
    {
        float labelY = pos.y + (labelH - regSize) * 0.5f;
        Tac_DrawTruncatedText(dl, regFont, regSize, ImVec2(pos.x, labelY), availW, ToU32(p.Ink), label, &labelTrunc);
    }

    ImVec2 boxPos(pos.x, pos.y + labelH);
    ImGui::SetCursorScreenPos(boxPos);
    bool pressed = ImGui::InvisibleButton(label, ImVec2(availW, boxH));
    bool hovered = ImGui::IsItemHovered();

    char popupName[40];
    snprintf(popupName, sizeof(popupName), "##TacCmb_%08X", (unsigned int)ImGui::GetItemID());
    if (pressed)
    {
        MasterMenu_PlayClickSFX();
        ImGui::OpenPopup(popupName);
    }

    bool isOpen = ImGui::IsPopupOpen(popupName);

    // Sharp combo box
    float capW = 26.0f * scale;
    float capX = boxPos.x + availW - capW;
    dl->AddRectFilled(boxPos, ImVec2(boxPos.x + availW, boxPos.y + boxH), ToU32(p.PanelHi));
    dl->AddRectFilled(ImVec2(capX, boxPos.y), ImVec2(boxPos.x + availW, boxPos.y + boxH), ToU32(p.HeaderBg));

    // Arrow triangle in Accent (clockwise winding)
    float cx = capX + capW * 0.5f;
    float cy = boxPos.y + boxH * 0.5f;
    float triR = 4.5f * scale;
    if (isOpen)
    {
        dl->AddTriangleFilled(
            ImVec2(cx, cy - triR * 0.65f),
            ImVec2(cx + triR, cy + triR * 0.65f),
            ImVec2(cx - triR, cy + triR * 0.65f),
            ToU32(p.Accent));
    }
    else
    {
        dl->AddTriangleFilled(
            ImVec2(cx - triR, cy - triR * 0.55f),
            ImVec2(cx + triR, cy - triR * 0.55f),
            ImVec2(cx, cy + triR * 0.70f),
            ToU32(p.Accent));
    }

    dl->AddRect(boxPos, ImVec2(boxPos.x + availW, boxPos.y + boxH),
                ToU32((hovered || isOpen) ? p.Accent : p.BorderInk), 0.0f, 0, 1.0f);

    bool previewTrunc = false;
    if (preview_value && preview_value[0])
    {
        float padX = 8.0f * scale;
        float textY = boxPos.y + (boxH - regSize) * 0.5f;
        float maxPreviewW = ImMax(0.0f, capX - boxPos.x - padX - 6.0f * scale);
        Tac_DrawTruncatedText(dl, regFont, regSize, ImVec2(boxPos.x + padX, textY), maxPreviewW, ToU32(p.Ink), preview_value, &previewTrunc);
    }

    if (labelTrunc && ImGui::IsWindowHovered(ImGuiHoveredFlags_ForTooltip) &&
        ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + availW, pos.y + labelH)))
    {
        ShowStrippedTooltip(label);
    }
    else if (previewTrunc && preview_value && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
    {
        ShowStrippedTooltip(preview_value);
    }

    // Position popup cleanly below box (or above if near bottom edge)
    ImGuiIO& io = ImGui::GetIO();
    float spaceBelow = io.DisplaySize.y - (boxPos.y + boxH + 6.0f * scale);
    float maxPopupH = 240.0f * scale;
    if (spaceBelow >= 90.0f * scale || spaceBelow >= boxPos.y)
    {
        float hLimit = ImClamp(spaceBelow, 60.0f * scale, maxPopupH);
        ImGui::SetNextWindowPos(ImVec2(boxPos.x, boxPos.y + boxH + 2.0f * scale), ImGuiCond_Always);
        ImGui::SetNextWindowSizeConstraints(ImVec2(availW, 0.0f), ImVec2(availW, hLimit));
    }
    else
    {
        float hLimit = ImClamp(boxPos.y - 6.0f * scale, 60.0f * scale, maxPopupH);
        ImGui::SetNextWindowPos(ImVec2(boxPos.x, boxPos.y - 2.0f * scale), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(availW, 0.0f), ImVec2(availW, hLimit));
    }

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f * scale, 6.0f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.5f);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, p.Panel);
    ImGui::PushStyleColor(ImGuiCol_Border, p.BorderInk);

    bool popupOpen = ImGui::BeginPopup(popupName, ImGuiWindowFlags_NoMove);
    if (!popupOpen)
    {
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(3);
    }
    return popupOpen;
}

void Tac_EndCombo(void)
{
    ImGui::EndPopup();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
}

bool Tac_Combo(const char* label, int* current_item, const char* const items[], int items_count)
{
    if (!label || !current_item) return false;

    const char* preview = (*current_item >= 0 && *current_item < items_count && items && items[*current_item])
                              ? items[*current_item]
                              : "";
    bool changed = false;
    if (Tac_BeginCombo(label, preview))
    {
        for (int i = 0; i < items_count; ++i)
        {
            const char* it = (items && items[i]) ? items[i] : "";
            bool isSelected = (*current_item == i);
            ImGui::PushID(i);
            if (ImGui::Selectable(it, isSelected))
            {
                MasterMenu_PlayClickSFX();
                if (*current_item != i)
                {
                    *current_item = i;
                    changed = true;
                }
            }
            if (isSelected)
                ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        Tac_EndCombo();
    }
    return changed;
}

bool Tac_Segmented(const char* id, int* current_idx, const char* const items[], int count, float height)
{
    if (!id || !current_idx || !items || count <= 0) return false;

    float scale = s_TacScale;
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float h = height * scale;
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    bool changed = false;
    ImGui::PushID(id);

    for (int i = 0; i < count; ++i)
    {
        float x0 = pos.x + floorf((availW * (float)i) / (float)count);
        float x1 = (i == count - 1) ? (pos.x + availW) : (pos.x + floorf((availW * (float)(i + 1)) / (float)count));
        float cellW = ImMax(1.0f, x1 - x0);

        if (i > 0)
            ImGui::SameLine(0.0f, 0.0f);

        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##seg", ImVec2(cellW, h)))
        {
            MasterMenu_PlayClickSFX();
            if (*current_idx != i)
            {
                *current_idx = i;
                changed = true;
            }
        }
        bool hovered = ImGui::IsItemHovered();
        bool active = (*current_idx == i);

        ImVec4 bgCol = active ? p.HeaderBg : (hovered ? p.PanelHi : p.Well);
        dl->AddRectFilled(ImVec2(x0, pos.y), ImVec2(x1, pos.y + h), ToU32(bgCol));

        if (active)
        {
            float barH = ImMax(2.0f, 3.0f * scale);
            dl->AddRectFilled(ImVec2(x0, pos.y + h - barH), ImVec2(x1, pos.y + h), ToU32(p.Accent));
        }

        if (i > 0)
            dl->AddLine(ImVec2(x0, pos.y), ImVec2(x0, pos.y + h), ToU32(p.BorderInk), 1.0f);

        const char* itemText = items[i] ? items[i] : "";
        const char* textEnd = ImGui::FindRenderedTextEnd(itemText);
        ImFont* font = active ? GetFontBold() : GetFontReg();
        float fontSize = font->FontSize;
        float padX = 6.0f * scale;
        float maxW = ImMax(0.0f, cellW - padX * 2.0f);
        ImVec2 textSz = (textEnd > itemText) ? font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, itemText, textEnd) : ImVec2(0.0f, fontSize);

        float tx = (textSz.x <= maxW) ? (x0 + (cellW - textSz.x) * 0.5f) : (x0 + padX);
        float ty = pos.y + (h - fontSize - (active ? 1.5f * scale : 0.0f)) * 0.5f;
        ImVec4 textCol = active ? p.HeaderText : (hovered ? p.Ink : p.InkSoft);

        bool truncated = false;
        Tac_DrawTruncatedText(dl, font, fontSize, ImVec2(tx, ty), maxW, ToU32(textCol), itemText, &truncated);
        if (truncated && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
            ShowStrippedTooltip(itemText);

        ImGui::PopID();
    }

    ImGui::PopID();
    dl->AddRect(pos, ImVec2(pos.x + availW, pos.y + h), ToU32(p.BorderInk), 0.0f, 0, 1.0f);
    return changed;
}

bool Tac_PresetGrid(const char* id, int* current_idx, const char* const items[], int count, int cols, float rowHeight)
{
    if (!id || !items || count <= 0 || cols <= 0) return false;

    float scale = s_TacScale;
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float gap = 6.0f * scale;
    float btnW = floorf((availW - gap * (float)(cols - 1)) / (float)cols);
    if (btnW < 12.0f * scale) btnW = 12.0f * scale;
    float btnH = rowHeight * scale;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    bool triggered = false;
    ImGui::PushID(id);

    for (int i = 0; i < count; ++i)
    {
        int col = i % cols;
        if (col > 0)
            ImGui::SameLine(0.0f, gap);

        ImVec2 bPos = ImGui::GetCursorScreenPos();
        ImGui::PushID(i);
        bool clicked = ImGui::InvisibleButton("##preset", ImVec2(btnW, btnH));
        bool hovered = ImGui::IsItemHovered();
        bool held = ImGui::IsItemActive();
        bool isActive = (current_idx != nullptr && *current_idx == i);

        if (clicked)
        {
            MasterMenu_PlayClickSFX();
            if (current_idx) *current_idx = i;
            triggered = true;
        }

        if (!held)
        {
            float sh = 1.5f * scale;
            dl->AddRectFilled(ImVec2(bPos.x + sh, bPos.y + sh),
                              ImVec2(bPos.x + btnW + sh, bPos.y + btnH + sh),
                              ToU32(p.ShadowHard));
        }

        ImVec4 fillCol;
        ImVec4 borderCol;
        ImVec4 textCol;
        if (isActive)
        {
            fillCol = held ? p.AccentDark : (hovered ? p.AccentHover : p.Accent);
            borderCol = p.BorderInk;
            textCol = p.AccentText;
        }
        else
        {
            fillCol = held ? p.Well : p.PanelHi;
            borderCol = hovered ? p.Accent : p.BorderInk;
            textCol = p.Ink;
        }

        dl->AddRectFilled(bPos, ImVec2(bPos.x + btnW, bPos.y + btnH), ToU32(fillCol));
        dl->AddRect(bPos, ImVec2(bPos.x + btnW, bPos.y + btnH), ToU32(borderCol), 0.0f, 0, 1.0f);

        const char* itemText = items[i] ? items[i] : "";
        const char* textEnd = ImGui::FindRenderedTextEnd(itemText);
        ImFont* font = isActive ? GetFontBold() : GetFontReg();
        float fontSize = font->FontSize;
        float padX = 5.0f * scale;
        float maxW = ImMax(0.0f, btnW - padX * 2.0f);
        ImVec2 textSz = (textEnd > itemText) ? font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, itemText, textEnd) : ImVec2(0.0f, fontSize);

        float tx = (textSz.x <= maxW) ? (bPos.x + (btnW - textSz.x) * 0.5f) : (bPos.x + padX);
        float ty = bPos.y + (btnH - fontSize) * 0.5f;
        bool truncated = false;
        Tac_DrawTruncatedText(dl, font, fontSize, ImVec2(tx, ty), maxW, ToU32(textCol), itemText, &truncated);
        if (truncated && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
            ShowStrippedTooltip(itemText);

        ImGui::PopID();
    }

    ImGui::PopID();
    return triggered;
}

static bool Tac_ColorPickerInternal(const char* label, float* col, bool hasAlpha, bool showHex)
{
    if (!label || !col) return false;

    static const float s_Presets[5][3] = {
        { 0.224f, 1.000f, 0.078f }, // Acid Green #39FF14
        { 0.851f, 0.118f, 0.212f }, // Crimson    #D91E36
        { 0.000f, 0.800f, 1.000f }, // Sky Cyan   #00CCFF
        { 1.000f, 0.720f, 0.000f }, // Amber      #FFB800
        { 1.000f, 1.000f, 1.000f }  // White      #FFFFFF
    };

    float scale = s_TacScale;
    const TacPalette& p = MasterTheme_GetPalette();
    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    const char* labelEnd = ImGui::FindRenderedTextEnd(label);
    bool hasLabel = (labelEnd > label);
    float row1H = (hasLabel || showHex) ? (20.0f * scale) : 0.0f;
    ImVec2 startPos = ImGui::GetCursorScreenPos();

    ImFont* regFont = GetFontReg();
    ImFont* monoFont = GetFontMonoBold();
    float regSize = regFont->FontSize;
    float monoSize = monoFont->FontSize;

    float hexRightEdge = startPos.x + availW;
    if (row1H > 0.0f)
    {
        float hexReservedW = 0.0f;
        if (showHex)
        {
            int ir = ImClamp((int)roundf(col[0] * 255.0f), 0, 255);
            int ig = ImClamp((int)roundf(col[1] * 255.0f), 0, 255);
            int ib = ImClamp((int)roundf(col[2] * 255.0f), 0, 255);
            char hexBuf[16];
            snprintf(hexBuf, sizeof(hexBuf), "#%02X%02X%02X", ir, ig, ib);
            ImVec2 hexSz = monoFont->CalcTextSizeA(monoSize, FLT_MAX, 0.0f, hexBuf);
            float hexX = startPos.x + availW - hexSz.x;
            float hexY = startPos.y + (row1H - monoSize) * 0.5f;
            dl->AddText(monoFont, monoSize, ImVec2(hexX, hexY), ToU32(p.InkSoft), hexBuf);
            hexReservedW = hexSz.x + 8.0f * scale;
            hexRightEdge = hexX - 8.0f * scale;
        }

        if (hasLabel)
        {
            float maxLabelW = ImMax(0.0f, availW - hexReservedW);
            float labelY = startPos.y + (row1H - regSize) * 0.5f;
            bool truncated = false;
            Tac_DrawTruncatedText(dl, regFont, regSize, ImVec2(startPos.x, labelY), maxLabelW, ToU32(p.Ink), label, &truncated);
            if (truncated && ImGui::IsWindowHovered(ImGuiHoveredFlags_ForTooltip) &&
                ImGui::IsMouseHoveringRect(startPos, ImVec2(hexRightEdge, startPos.y + row1H)))
            {
                ShowStrippedTooltip(label);
            }
        }
    }

    bool changed = false;
    float gap = 6.0f * scale;
    float swW = (availW < 174.0f * scale) ? ImMax(10.0f, floorf((availW - 5.0f * gap) / 6.0f)) : (24.0f * scale);
    float swH = 20.0f * scale;
    float row2PadY = 2.0f * scale;

    ImGui::BeginGroup();
    ImGui::PushID(label);
    ImGui::SetCursorScreenPos(ImVec2(startPos.x, startPos.y + row1H + row2PadY));

    for (int i = 0; i < 5; ++i)
    {
        if (i > 0) ImGui::SameLine(0.0f, gap);
        ImVec2 sPos = ImGui::GetCursorScreenPos();
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##sw", ImVec2(swW, swH)))
        {
            MasterMenu_PlayClickSFX();
            col[0] = s_Presets[i][0];
            col[1] = s_Presets[i][1];
            col[2] = s_Presets[i][2];
            changed = true;
        }
        bool hov = ImGui::IsItemHovered();
        bool match = (fabsf(col[0] - s_Presets[i][0]) < 0.02f &&
                      fabsf(col[1] - s_Presets[i][1]) < 0.02f &&
                      fabsf(col[2] - s_Presets[i][2]) < 0.02f);

        dl->AddRectFilled(sPos, ImVec2(sPos.x + swW, sPos.y + swH),
                          ToU32(ImVec4(s_Presets[i][0], s_Presets[i][1], s_Presets[i][2], 1.0f)));
        dl->AddRect(sPos, ImVec2(sPos.x + swW, sPos.y + swH),
                    ToU32((match || hov) ? p.Ink : p.BorderInk),
                    0.0f, 0, match ? 2.0f : 1.0f);
        ImGui::PopID();
    }

    ImGui::SameLine(0.0f, gap);
    ImVec2 cPos = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##custom", ImVec2(swW, swH)))
    {
        MasterMenu_PlayClickSFX();
        ImGui::OpenPopup("##TacColPop");
    }
    bool cHov = ImGui::IsItemHovered();

    if (hasAlpha)
    {
        ImGui::RenderColorRectWithAlphaCheckerboard(
            dl, cPos, ImVec2(cPos.x + swW, cPos.y + swH),
            ToU32(ImVec4(col[0], col[1], col[2], col[3])),
            5.0f * scale, ImVec2(0.0f, 0.0f), 0.0f);
    }
    else
    {
        dl->AddRectFilled(cPos, ImVec2(cPos.x + swW, cPos.y + swH),
                          ToU32(ImVec4(col[0], col[1], col[2], 1.0f)));
    }

    // Small corner indicator triangle for popup trigger
    float tri = 5.0f * scale;
    dl->AddTriangleFilled(
        ImVec2(cPos.x + swW - tri, cPos.y + swH),
        ImVec2(cPos.x + swW, cPos.y + swH - tri),
        ImVec2(cPos.x + swW, cPos.y + swH),
        ToU32(p.HeaderBg));
    dl->AddRect(cPos, ImVec2(cPos.x + swW, cPos.y + swH),
                ToU32(cHov ? p.Accent : p.BorderInk), 0.0f, 0, 1.5f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f * scale, 8.0f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.5f);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, p.Panel);
    ImGui::PushStyleColor(ImGuiCol_Border, p.BorderInk);

    if (ImGui::BeginPopup("##TacColPop"))
    {
        ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoLabel;
        if (hasAlpha)
        {
            flags |= ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf;
            if (ImGui::ColorPicker4("##cp4", col, flags))
                changed = true;
        }
        else
        {
            if (ImGui::ColorPicker3("##cp3", col, flags))
                changed = true;
        }
        ImGui::EndPopup();
    }

    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);

    ImGui::PopID();
    ImGui::EndGroup();

    return changed;
}

bool Tac_ColorPicker(const char* label, float col[3], bool showHex)
{
    return Tac_ColorPickerInternal(label, col, false, showHex);
}

bool Tac_ColorPicker4(const char* label, float col[4], bool showHex)
{
    return Tac_ColorPickerInternal(label, col, true, showHex);
}

bool Tac_Button(const char* label, const ImVec2& size, TacBtnVariant variant)
{
    if (!label) return false;

    float scale = s_TacScale;
    const TacPalette& p = MasterTheme_GetPalette();
    ImFont* boldFont = GetFontBold();
    float fontSize = boldFont->FontSize;
    const char* textEnd = ImGui::FindRenderedTextEnd(label);
    ImVec2 textSz = (textEnd > label)
                        ? boldFont->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, label, textEnd)
                        : ImVec2(0.0f, fontSize);

    float availW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
    float w = (size.x < 0.0f) ? availW : ((size.x == 0.0f) ? (textSz.x + 22.0f * scale) : size.x);
    float h = (size.y <= 0.0f) ? (28.0f * scale) : size.y;

    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(label, ImVec2(w, h));
    if (pressed)
        MasterMenu_PlayClickSFX();
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();

    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImVec4 fillCol, borderCol, textCol;
    bool drawBevel = false;

    switch (variant)
    {
    case TAC_BTN_PRIMARY:
        fillCol = held ? p.AccentDark : (hovered ? p.AccentHover : p.Accent);
        borderCol = p.BorderInk;
        textCol = p.AccentText;
        drawBevel = true;
        break;
    case TAC_BTN_DARK:
        fillCol = held ? p.Well : p.HeaderBg;
        borderCol = hovered ? p.Accent : p.BorderInk;
        textCol = p.HeaderText;
        drawBevel = false;
        break;
    case TAC_BTN_DANGER:
        fillCol = held ? ImVec4(p.Danger.x * 0.78f, p.Danger.y * 0.78f, p.Danger.z * 0.78f, 1.0f)
                       : (hovered ? ImVec4(ImMin(1.0f, p.Danger.x + 0.08f), ImMin(1.0f, p.Danger.y + 0.06f), ImMin(1.0f, p.Danger.z + 0.06f), 1.0f)
                                  : p.Danger);
        borderCol = p.BorderInk;
        textCol = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
        drawBevel = true;
        break;
    case TAC_BTN_SECONDARY:
    default:
        fillCol = held ? p.Well : (hovered ? p.Panel : p.PanelHi);
        borderCol = hovered ? p.Accent : p.BorderInk;
        textCol = p.Ink;
        drawBevel = true;
        break;
    }

    // 2px hard shadow behind button
    if (!held)
    {
        dl->AddRectFilled(ImVec2(pos.x + 2.0f, pos.y + 2.0f),
                          ImVec2(pos.x + w + 2.0f, pos.y + h + 2.0f),
                          ToU32(p.ShadowHard));
    }

    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), ToU32(fillCol));
    if (drawBevel && !held)
    {
        dl->AddLine(ImVec2(pos.x + 1.0f, pos.y + 1.0f),
                    ImVec2(pos.x + w - 1.0f, pos.y + 1.0f),
                    ToU32(p.Bevel), 1.0f);
    }
    dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), ToU32(borderCol), 0.0f, 0, 1.5f);

    float padX = 8.0f * scale;
    float maxTextW = ImMax(0.0f, w - padX * 2.0f);
    float drawW = ImMin(textSz.x, maxTextW);
    float tx = floorf(pos.x + (w - drawW) * 0.5f);
    float ty = floorf(pos.y + (h - textSz.y) * 0.5f);

    bool truncated = false;
    Tac_DrawTruncatedText(dl, boldFont, fontSize, ImVec2(tx, ty), maxTextW, ToU32(textCol), label, &truncated);
    if (truncated && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ShowStrippedTooltip(label);

    return pressed;
}
