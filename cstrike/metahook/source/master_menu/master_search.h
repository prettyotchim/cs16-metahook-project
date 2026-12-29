#pragma once

#include <vector>

struct MasterSearchEntry
{
    int         tabIdx;     // 0..9
    int         subTabIdx;  // Subtab index (Maps: 0=DM,1=Retake,2=Esca,3=Scouts,4=DM Winter,5=Others Snowballs,6=Others BHOP,10..15=DM categories; Skins: -1/0/1/2)
    const char* cardId;     // Exact Tac_BeginModuleCard id for highlight + scroll
    const char* titleRu;
    const char* titleEn;
    const char* cardRu;
    const char* cardEn;
    const char* subTabRu;
    const char* subTabEn;
    const char* keywords;   // Bilingual synonyms, slang, abbreviations, transliterations
    const char* cvar;       // Optional cvar for power-user search & live ON/OFF badge
    bool        isToggle;   // True if cvar represents a boolean toggle
};

struct MasterSearchResult
{
    const MasterSearchEntry* entry;
    float                    score;
};

void        MasterSearch_Query(const char* queryUtf8, int lang, std::vector<MasterSearchResult>& outResults, int maxResults = 24);
const char* MasterSearch_GetTabNum(int tabIdx);
const char* MasterSearch_GetTabTitle(int tabIdx, int lang);
int         MasterSearch_GetEntryCount(void);
