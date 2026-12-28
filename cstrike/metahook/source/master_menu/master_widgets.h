#pragma once
#include <imgui.h>

enum TacBtnVariant { TAC_BTN_PRIMARY, TAC_BTN_SECONDARY, TAC_BTN_DARK, TAC_BTN_DANGER };

void Tac_SetScale(float scale);
float Tac_GetScale(void);

void Tac_DrawTruncatedText(ImDrawList* dl, ImFont* font, float fontSize,
                           const ImVec2& pos, float maxWidth, ImU32 color,
                           const char* text, bool* outTruncated = nullptr);

bool Tac_BeginModuleCard(const char* id, const char* title, float width = 0.0f, float height = 0.0f, ImGuiWindowFlags extraWinFlags = 0);
void Tac_EndModuleCard(void);
void Tac_HighlightCard(const char* cardId, float durationSec = 2.4f);
void Tac_UpdateCardHighlight(float dt);
void Tac_ClearCardHighlight(void);

bool Tac_Toggle(const char* label, bool* v);
bool Tac_SliderFloat(const char* label, float* v, float v_min, float v_max, const char* fmt = "%.2f", float step = 0.0f);
bool Tac_SliderInt(const char* label, int* v, int v_min, int v_max, const char* fmt = "%d", int step = 1);
bool Tac_Combo(const char* label, int* current_item, const char* const items[], int items_count);
bool Tac_BeginCombo(const char* label, const char* preview_value);
void Tac_EndCombo(void);
bool Tac_Segmented(const char* id, int* current_idx, const char* const items[], int count, float height = 26.0f);
bool Tac_PresetGrid(const char* id, int* current_idx, const char* const items[], int count, int cols, float rowHeight = 28.0f);
bool Tac_ColorPicker(const char* label, float col[3], bool showHex = true);
bool Tac_ColorPicker4(const char* label, float col[4], bool showHex = true);
bool Tac_Button(const char* label, const ImVec2& size = ImVec2(0, 0), TacBtnVariant variant = TAC_BTN_SECONDARY);
