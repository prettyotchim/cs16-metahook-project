#include "valorant_stats.h"
#include "valorant_hud.h"
#include "plugins.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>
#include <string>
#include <time.h>

static MatchPlayerStats g_MatchStats[MAX_PLAYERS];
static bool g_bMatchFirstBloodTaken = false;
static std::vector<AllTimePlayerEntry> g_AllTimePlayers;
static bool g_bAllTimeStatsDirty = false;
static float g_flLastAutoSaveTime = 0.0f;

static const char* GetStatsFilePath(void)
{
	static char szPath[260] = { 0 };
	if (szPath[0] == '\0')
	{
		// Try writing to cstrike/metahook/valorant/stats_alltime.json
		FILE* test = fopen("cstrike/metahook/valorant/stats_alltime.json", "a");
		if (test)
		{
			fclose(test);
			strncpy(szPath, "cstrike/metahook/valorant/stats_alltime.json", sizeof(szPath) - 1);
		}
		else
		{
			strncpy(szPath, "metahook/valorant/stats_alltime.json", sizeof(szPath) - 1);
		}
	}
	return szPath;
}

void ValorantStats_Init(void)
{
	ValorantStats_ResetMatch();
	ValorantStats_LoadAllTime();
}

void ValorantStats_Shutdown(void)
{
	if (g_bAllTimeStatsDirty)
	{
		ValorantStats_SaveAllTime();
	}
}

void ValorantStats_ResetMatch(void)
{
	memset(g_MatchStats, 0, sizeof(g_MatchStats));
	g_bMatchFirstBloodTaken = false;
}

const MatchPlayerStats& ValorantStats_GetMatchStats(int playerIndex)
{
	static MatchPlayerStats s_empty = { 0 };
	if (playerIndex >= 1 && playerIndex < MAX_PLAYERS)
		return g_MatchStats[playerIndex];
	return s_empty;
}

const std::vector<AllTimePlayerEntry>& ValorantStats_GetAllTimePlayers(void)
{
	return g_AllTimePlayers;
}

void ValorantStats_UpdateFromScoreInfo(int playerIndex, int frags, int deaths)
{
	if (playerIndex >= 1 && playerIndex < MAX_PLAYERS)
	{
		g_MatchStats[playerIndex].kills = frags;
		g_MatchStats[playerIndex].deaths = deaths;
		g_MatchStats[playerIndex].active = true;
	}
}

void ValorantStats_UpdatePings(void)
{
	for (int i = 1; i < MAX_PLAYERS; i++)
	{
		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		gEngfuncs.pfnGetPlayerInfo(i, &info);
		if (info.name && info.name[0])
		{
			g_MatchStats[i].ping = info.ping;
			g_MatchStats[i].active = true;
		}
	}
}

static AllTimePlayerEntry* FindOrCreateAllTimePlayer(uint64 steamId, const char* name)
{
	if (!name || name[0] == '\0')
		return NULL;

	// 1. Search by Steam ID if valid non-zero
	if (steamId != 0)
	{
		for (size_t i = 0; i < g_AllTimePlayers.size(); i++)
		{
			if (g_AllTimePlayers[i].steamId == steamId)
			{
				// Update nickname to latest
				strncpy(g_AllTimePlayers[i].name, name, sizeof(g_AllTimePlayers[i].name) - 1);
				return &g_AllTimePlayers[i];
			}
		}
	}

	// 2. Search by Nickname for non-steam or fallback
	for (size_t i = 0; i < g_AllTimePlayers.size(); i++)
	{
		if (!stricmp(g_AllTimePlayers[i].name, name))
		{
			if (steamId != 0 && g_AllTimePlayers[i].steamId == 0)
			{
				g_AllTimePlayers[i].steamId = steamId;
			}
			return &g_AllTimePlayers[i];
		}
	}

	// 3. Create new entry
	AllTimePlayerEntry entry;
	memset(&entry, 0, sizeof(entry));
	entry.steamId = steamId;
	strncpy(entry.name, name, sizeof(entry.name) - 1);
	entry.lastSeen = (unsigned int)time(NULL);
	g_AllTimePlayers.push_back(entry);
	return &g_AllTimePlayers.back();
}

static int GetWeaponBucketBit(const char* wpn)
{
	if (!wpn || !wpn[0]) return -1;
	if (!stricmp(wpn, "knife") || strstr(wpn, "knife")) return 0;
	if (!stricmp(wpn, "grenade") || !stricmp(wpn, "hegrenade")) return 1;
	if (!stricmp(wpn, "awp")) return 2;
	if (!stricmp(wpn, "scout")) return 3;
	if (!stricmp(wpn, "g3sg1")) return 4;
	if (!stricmp(wpn, "sg550")) return 5;
	if (!stricmp(wpn, "ak47")) return 6;
	if (!stricmp(wpn, "m4a1")) return 7;
	if (!stricmp(wpn, "famas")) return 8;
	if (!stricmp(wpn, "galil")) return 9;
	if (!stricmp(wpn, "aug")) return 10;
	if (!stricmp(wpn, "sg552")) return 11;
	if (!stricmp(wpn, "deagle")) return 12;
	if (!stricmp(wpn, "usp")) return 13;
	if (!stricmp(wpn, "glock18")) return 14;
	if (!stricmp(wpn, "p228")) return 15;
	if (!stricmp(wpn, "fiveseven")) return 16;
	if (!stricmp(wpn, "elite")) return 17;
	if (!stricmp(wpn, "m3")) return 18;
	if (!stricmp(wpn, "xm1014")) return 19;
	if (!stricmp(wpn, "mp5navy")) return 20;
	if (!stricmp(wpn, "p90")) return 21;
	if (!stricmp(wpn, "tmp")) return 22;
	if (!stricmp(wpn, "mac10")) return 23;
	if (!stricmp(wpn, "ump45")) return 24;
	if (!stricmp(wpn, "m249")) return 25;
	return 26;
}

void ValorantStats_OnDeathMsg(int killer, int victim, bool isHs, const char* weapon)
{
	const char* wpn = weapon ? weapon : "";
	if (strncmp(wpn, "d_", 2) == 0) wpn += 2;
	if (strncmp(wpn, "weapon_", 7) == 0) wpn += 7;

	bool isKnife = (!stricmp(wpn, "knife") || strstr(wpn, "knife") != NULL);
	bool isGrenade = (!stricmp(wpn, "grenade") || !stricmp(wpn, "hegrenade"));
	bool isSniper = (!stricmp(wpn, "awp") || !stricmp(wpn, "scout") || !stricmp(wpn, "g3sg1") || !stricmp(wpn, "sg550"));
	bool isPistol = (!stricmp(wpn, "deagle") || !stricmp(wpn, "usp") || !stricmp(wpn, "glock18") ||
	                 !stricmp(wpn, "p228") || !stricmp(wpn, "fiveseven") || !stricmp(wpn, "elite"));
	bool isShotgun = (!stricmp(wpn, "m3") || !stricmp(wpn, "xm1014"));
	bool isSmg = (!stricmp(wpn, "mp5navy") || !stricmp(wpn, "p90") || !stricmp(wpn, "tmp") ||
	              !stricmp(wpn, "mac10") || !stricmp(wpn, "ump45"));
	bool isAkM4 = (!stricmp(wpn, "ak47") || !stricmp(wpn, "m4a1"));
	bool isMg = (!stricmp(wpn, "m249"));

	float curTimeNow = gEngfuncs.GetClientTime();

	// 1. Update Match Stats (rich weapon/streak/fun stats; kills and deaths are authoritative from ScoreInfo)
	if (killer >= 1 && killer < MAX_PLAYERS && killer != victim)
	{
		MatchPlayerStats& ks = g_MatchStats[killer];
		if (isHs) ks.headshots++;
		if (isKnife) ks.knifeKills++;
		if (isGrenade) ks.grenadeKills++;
		if (isSniper) ks.sniperKills++;
		if (isPistol) ks.pistolKills++;
		if (isShotgun) ks.shotgunKills++;
		if (isSmg) ks.smgKills++;
		if (isAkM4) ks.akM4Kills++;
		if (isMg) ks.mgKills++;

		int wBit = GetWeaponBucketBit(wpn);
		if (wBit >= 0 && wBit < 32)
			ks.uniqueWeaponMask |= (1u << wBit);

		ks.currentStreak++;
		if (ks.currentStreak > ks.bestStreak)
			ks.bestStreak = ks.currentStreak;
		ks.currentDeathStreak = 0;

		if (ks.lastKillTime > 0.0f && (curTimeNow - ks.lastKillTime) <= 4.0f)
			ks.multiKillCount++;
		else
			ks.multiKillCount = 1;
		ks.lastKillTime = curTimeNow;
		if (ks.multiKillCount > ks.maxMultiKill)
			ks.maxMultiKill = ks.multiKillCount;

		if (!g_bMatchFirstBloodTaken)
		{
			ks.firstBlood = true;
			g_bMatchFirstBloodTaken = true;
		}
		if (ks.lastKillerId == victim)
		{
			ks.revengeKills++;
			ks.lastKillerId = 0;
		}
		ks.active = true;
	}
	else if (victim >= 1 && victim < MAX_PLAYERS && (killer == 0 || killer == victim))
	{
		g_MatchStats[victim].suicides++;
	}

	if (victim >= 1 && victim < MAX_PLAYERS)
	{
		MatchPlayerStats& vs = g_MatchStats[victim];
		if (isKnife && killer != victim) vs.knifedDeaths++;
		if (isHs && killer != victim) vs.headshotDeaths++;
		vs.currentStreak = 0;
		vs.currentDeathStreak++;
		if (vs.currentDeathStreak > vs.maxDeathStreak)
			vs.maxDeathStreak = vs.currentDeathStreak;
		if (killer >= 1 && killer < MAX_PLAYERS && killer != victim)
			vs.lastKillerId = killer;
		vs.active = true;
	}

	// 2. Update All-Time Persistent Stats (HUMAN PLAYERS ONLY - bots and suicides strictly excluded!)
	if (killer >= 1 && killer < MAX_PLAYERS && killer != victim && !ValorantHUD_IsPlayerBot(killer))
	{
		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		gEngfuncs.pfnGetPlayerInfo(killer, &info);
		if (info.name && info.name[0])
		{
			AllTimePlayerEntry* p = FindOrCreateAllTimePlayer(info.m_nSteamID, info.name);
			if (p)
			{
				p->kills++;
				if (isHs) p->headshots++;
				if (isKnife) p->knifeKills++;
				p->lastSeen = (unsigned int)time(NULL);
				g_bAllTimeStatsDirty = true;
			}
		}
	}

	if (victim >= 1 && victim < MAX_PLAYERS && !ValorantHUD_IsPlayerBot(victim))
	{
		hud_player_info_t info;
		memset(&info, 0, sizeof(info));
		gEngfuncs.pfnGetPlayerInfo(victim, &info);
		if (info.name && info.name[0])
		{
			AllTimePlayerEntry* p = FindOrCreateAllTimePlayer(info.m_nSteamID, info.name);
			if (p)
			{
				p->deaths++;
				p->lastSeen = (unsigned int)time(NULL);
				g_bAllTimeStatsDirty = true;
			}
		}
	}

	// Periodic auto-save every 5 seconds if dirty
	float curTime = gEngfuncs.GetClientTime();
	if (g_bAllTimeStatsDirty && (curTime - g_flLastAutoSaveTime > 5.0f || g_flLastAutoSaveTime == 0.0f))
	{
		ValorantStats_SaveAllTime();
		g_flLastAutoSaveTime = curTime;
	}
}

void ValorantStats_SaveAllTime(void)
{
	const char* path = GetStatsFilePath();
	FILE* f = fopen(path, "w");
	if (!f)
		return;

	// Sort players by kills descending before saving
	std::sort(g_AllTimePlayers.begin(), g_AllTimePlayers.end(), [](const AllTimePlayerEntry& a, const AllTimePlayerEntry& b) {
		if (a.kills != b.kills)
			return a.kills > b.kills;
		float kda = (a.deaths == 0) ? (float)a.kills : ((float)a.kills / (float)a.deaths);
		float kdb = (b.deaths == 0) ? (float)b.kills : ((float)b.kills / (float)b.deaths);
		return kda > kdb;
	});

	fprintf(f, "{\n");
	fprintf(f, "  \"version\": 1,\n");
	fprintf(f, "  \"total_players\": %zu,\n", g_AllTimePlayers.size());
	fprintf(f, "  \"players\": [\n");

	for (size_t i = 0; i < g_AllTimePlayers.size(); i++)
	{
		const AllTimePlayerEntry& p = g_AllTimePlayers[i];
		// Escape JSON string for name
		char safeName[64] = { 0 };
		int snIdx = 0;
		for (int c = 0; p.name[c] != '\0' && snIdx < 60; c++)
		{
			if (p.name[c] == '"' || p.name[c] == '\\')
				safeName[snIdx++] = '\\';
			safeName[snIdx++] = p.name[c];
		}

		fprintf(f, "    {\n");
		fprintf(f, "      \"steam_id\": %llu,\n", p.steamId);
		fprintf(f, "      \"name\": \"%s\",\n", safeName);
		fprintf(f, "      \"kills\": %d,\n", p.kills);
		fprintf(f, "      \"deaths\": %d,\n", p.deaths);
		fprintf(f, "      \"headshots\": %d,\n", p.headshots);
		fprintf(f, "      \"knife_kills\": %d,\n", p.knifeKills);
		fprintf(f, "      \"last_seen\": %u\n", p.lastSeen);
		fprintf(f, "    }%s\n", (i + 1 < g_AllTimePlayers.size()) ? "," : "");
	}

	fprintf(f, "  ]\n");
	fprintf(f, "}\n");
	fclose(f);

	g_bAllTimeStatsDirty = false;
}

void ValorantStats_LoadAllTime(void)
{
	g_AllTimePlayers.clear();
	const char* path = GetStatsFilePath();
	FILE* f = fopen(path, "r");
	if (!f)
		return;

	fseek(f, 0, SEEK_END);
	long sz = ftell(f);
	fseek(f, 0, SEEK_SET);

	if (sz <= 0 || sz > 10 * 1024 * 1024)
	{
		fclose(f);
		return;
	}

	char* buf = (char*)malloc(sz + 1);
	if (!buf)
	{
		fclose(f);
		return;
	}

	size_t readBytes = fread(buf, 1, sz, f);
	buf[readBytes] = '\0';
	fclose(f);

	// Parse JSON objects inside "players"
	const char* p = strstr(buf, "\"players\"");
	if (!p)
	{
		free(buf);
		return;
	}

	p = strchr(p, '[');
	if (!p)
	{
		free(buf);
		return;
	}
	p++;

	while (*p)
	{
		p = strchr(p, '{');
		if (!p) break;
		const char* endObj = strchr(p, '}');
		if (!endObj) break;

		AllTimePlayerEntry entry;
		memset(&entry, 0, sizeof(entry));

		// Extract steam_id
		const char* kSteam = strstr(p, "\"steam_id\"");
		if (kSteam && kSteam < endObj)
		{
			const char* col = strchr(kSteam, ':');
			if (col && col < endObj)
				sscanf(col + 1, " %llu", &entry.steamId);
		}

		// Extract name
		const char* kName = strstr(p, "\"name\"");
		if (kName && kName < endObj)
		{
			const char* col = strchr(kName, ':');
			if (col && col < endObj)
			{
				const char* q1 = strchr(col, '"');
				if (q1 && q1 < endObj)
				{
					const char* q2 = strchr(q1 + 1, '"');
					if (q2 && q2 <= endObj)
					{
						int len = (int)(q2 - (q1 + 1));
						if (len > 31) len = 31;
						strncpy(entry.name, q1 + 1, len);
						entry.name[len] = '\0';
					}
				}
			}
		}

		// Extract kills
		const char* kKills = strstr(p, "\"kills\"");
		if (kKills && kKills < endObj)
		{
			const char* col = strchr(kKills, ':');
			if (col && col < endObj)
				sscanf(col + 1, " %d", &entry.kills);
		}

		// Extract deaths
		const char* kDeaths = strstr(p, "\"deaths\"");
		if (kDeaths && kDeaths < endObj)
		{
			const char* col = strchr(kDeaths, ':');
			if (col && col < endObj)
				sscanf(col + 1, " %d", &entry.deaths);
		}

		// Extract headshots
		const char* kHs = strstr(p, "\"headshots\"");
		if (kHs && kHs < endObj)
		{
			const char* col = strchr(kHs, ':');
			if (col && col < endObj)
				sscanf(col + 1, " %d", &entry.headshots);
		}

		// Extract knife_kills
		const char* kKnife = strstr(p, "\"knife_kills\"");
		if (kKnife && kKnife < endObj)
		{
			const char* col = strchr(kKnife, ':');
			if (col && col < endObj)
				sscanf(col + 1, " %d", &entry.knifeKills);
		}

		// Extract last_seen
		const char* kSeen = strstr(p, "\"last_seen\"");
		if (kSeen && kSeen < endObj)
		{
			const char* col = strchr(kSeen, ':');
			if (col && col < endObj)
				sscanf(col + 1, " %u", &entry.lastSeen);
		}

		if (entry.name[0] != '\0')
		{
			g_AllTimePlayers.push_back(entry);
		}

		p = endObj + 1;
	}

	free(buf);

	// Sort loaded players
	std::sort(g_AllTimePlayers.begin(), g_AllTimePlayers.end(), [](const AllTimePlayerEntry& a, const AllTimePlayerEntry& b) {
		if (a.kills != b.kills)
			return a.kills > b.kills;
		float kda = (a.deaths == 0) ? (float)a.kills : ((float)a.kills / (float)a.deaths);
		float kdb = (b.deaths == 0) ? (float)b.kills : ((float)b.kills / (float)b.deaths);
		return kda > kdb;
	});
}
