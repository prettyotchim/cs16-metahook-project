#pragma once

#include <metahook.h>
#include <vector>
#include <string>

#define MAX_PLAYERS 33

struct MatchPlayerStats
{
	int kills;
	int deaths;
	int headshots;
	int knifeKills;
	short ping;
	bool active;
};

struct AllTimePlayerEntry
{
	uint64 steamId;
	char name[32];
	int kills;
	int deaths;
	int headshots;
	int knifeKills;
	unsigned int lastSeen;
};

void ValorantStats_Init(void);
void ValorantStats_Shutdown(void);
void ValorantStats_ResetMatch(void);

void ValorantStats_OnDeathMsg(int killer, int victim, bool isHs, const char* weapon);
void ValorantStats_UpdateFromScoreInfo(int playerIndex, int frags, int deaths);
void ValorantStats_UpdatePings(void);

void ValorantStats_SaveAllTime(void);
void ValorantStats_LoadAllTime(void);

const MatchPlayerStats& ValorantStats_GetMatchStats(int playerIndex);
const std::vector<AllTimePlayerEntry>& ValorantStats_GetAllTimePlayers(void);
