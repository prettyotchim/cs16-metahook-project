#include "valorant_radar.h"
#include "valorant_hud.h"
#include "valorant_render.h"
#include "plugins.h"

#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <ctype.h>

#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>

#include <triangleapi.h>
#include <event_api.h>
#include <pm_defs.h>
#include <pmtrace.h>
#include <cl_entity.h>
#include <entity_state.h>
#include <com_model.h>
#include "stb_image.h"

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#ifndef EF_MUZZLEFLASH
#define EF_MUZZLEFLASH 2
#endif

#ifndef SOLID_NOT
#define SOLID_NOT 0
#endif

#ifndef MOVETYPE_NONE
#define MOVETYPE_NONE 0
#endif

#ifndef OBS_NONE
#define OBS_NONE 0
#define OBS_CHASE_LOCKED 1
#define OBS_CHASE_FREE 2
#define OBS_ROAMING 3
#define OBS_IN_EYE 4
#endif

// =========================================================================
// CVars
// =========================================================================
cvar_t *vh_radar_enable  = NULL;
cvar_t *vh_radar_style   = NULL;
cvar_t *vh_radar_enemies = NULL;
cvar_t *vh_radar_rotate  = NULL;
cvar_t *vh_radar_alpha   = NULL;
cvar_t *vh_radar_size    = NULL;
cvar_t *vh_radar_zoom    = NULL;

void ValorantRadar_RegisterCVars(cvar_t* (*regFn)(const char*, const char*, int))
{
	if (!regFn)
		return;
	vh_radar_enable  = regFn("vh_radar_enable",  "1",    FCVAR_ARCHIVE);
	vh_radar_style   = regFn("vh_radar_style",   "0",    FCVAR_ARCHIVE);
	vh_radar_enemies = regFn("vh_radar_enemies", "0",    FCVAR_ARCHIVE);
	vh_radar_rotate  = regFn("vh_radar_rotate",  "1",    FCVAR_ARCHIVE);
	vh_radar_alpha   = regFn("vh_radar_alpha",   "0.85", FCVAR_ARCHIVE);
	vh_radar_size    = regFn("vh_radar_size",    "120",  FCVAR_ARCHIVE);
	vh_radar_zoom    = regFn("vh_radar_zoom",    "1.15", FCVAR_ARCHIVE);
}

// =========================================================================
// Constants & Helpers
// =========================================================================
static const int RADAR_CACHE_VERSION = 2;
static const int BAKE_RES = 1024;
static const int BAKE_BORDER_PX = 2;
static const int BAKE_LAYERS = 5;
static const float kPi = 3.14159265358979323846f;

static inline float ClampF(float v, float lo, float hi)
{
	return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline int ClampI(int v, int lo, int hi)
{
	return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static bool GetExeDir(char* out, size_t outSize)
{
	if (!out || outSize < 4)
		return false;
	char buf[MAX_PATH] = { 0 };
	DWORD n = GetModuleFileNameA(NULL, buf, MAX_PATH);
	if (n == 0 || n >= MAX_PATH)
		return false;
	char* s = strrchr(buf, '\\');
	if (!s) s = strrchr(buf, '/');
	if (!s) return false;
	*s = '\0';
	int w = snprintf(out, outSize, "%s", buf);
	return (w > 0 && (size_t)w < outSize);
}

static void ExtractMapName(const char* levelName, char* out, size_t outSize)
{
	out[0] = '\0';
	if (!levelName || !levelName[0])
		return;
	const char* p = levelName;
	const char* s1 = strrchr(p, '/');
	const char* s2 = strrchr(p, '\\');
	if (s1 && s1 + 1 > p) p = s1 + 1;
	if (s2 && s2 + 1 > p) p = s2 + 1;

	strncpy(out, p, outSize - 1);
	out[outSize - 1] = '\0';
	size_t len = strlen(out);
	if (len > 4 && _stricmp(out + len - 4, ".bsp") == 0)
		out[len - 4] = '\0';
}

static bool GetFileStamp(const char* path, uint64_t* outSize, uint64_t* outMtime)
{
	WIN32_FILE_ATTRIBUTE_DATA fad;
	if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad))
		return false;
	if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		return false;
	ULARGE_INTEGER sz;
	sz.LowPart = fad.nFileSizeLow;
	sz.HighPart = fad.nFileSizeHigh;
	ULARGE_INTEGER mt;
	mt.LowPart = fad.ftLastWriteTime.dwLowDateTime;
	mt.HighPart = fad.ftLastWriteTime.dwHighDateTime;
	if (outSize) *outSize = sz.QuadPart;
	if (outMtime) *outMtime = mt.QuadPart;
	return true;
}

static void EnsureDirRecursive(const char* path)
{
	if (!path || !path[0])
		return;
	char tmp[MAX_PATH];
	strncpy(tmp, path, sizeof(tmp) - 1);
	tmp[sizeof(tmp) - 1] = '\0';
	for (char* p = tmp + 3; *p; ++p)
	{
		if (*p == '\\' || *p == '/')
		{
			char c = *p;
			*p = '\0';
			CreateDirectoryA(tmp, NULL);
			*p = c;
		}
	}
	CreateDirectoryA(tmp, NULL);
}

static std::string ToLowerStr(const char* s)
{
	std::string r;
	if (!s) return r;
	r.reserve(strlen(s));
	for (; *s; ++s)
		r.push_back((char)tolower((unsigned char)*s));
	return r;
}

static bool StartsWithI(const char* s, const char* prefix)
{
	if (!s || !prefix) return false;
	while (*prefix)
	{
		if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix))
			return false;
		++s; ++prefix;
	}
	return true;
}

static int InferTeamFromModelName(const char* model)
{
	if (!model || !model[0])
		return 0;
	std::string m = ToLowerStr(model);
	if (m.find("terror") != std::string::npos || m.find("leet") != std::string::npos ||
	    m.find("arctic") != std::string::npos || m.find("guerilla") != std::string::npos ||
	    m.find("militia") != std::string::npos)
		return 1;
	if (m.find("urban") != std::string::npos || m.find("gsg9") != std::string::npos ||
	    m.find("sas") != std::string::npos || m.find("gign") != std::string::npos ||
	    m.find("spetsnaz") != std::string::npos || m.find("vip") != std::string::npos)
		return 2;
	return 0;
}

// =========================================================================
// GoldSrc BSP v30 + WAD3 Data Structures
// =========================================================================
#pragma pack(push, 1)
struct bsp_lump_t { int32_t fileofs; int32_t filelen; };
struct bsp_header_t { int32_t version; bsp_lump_t lumps[15]; };
struct bsp_plane_t { float normal[3]; float dist; int32_t type; };
struct bsp_vertex_t { float point[3]; };
struct bsp_edge_t { uint16_t v[2]; };
struct bsp_texinfo_t { float vecs[2][4]; int32_t miptex; int32_t flags; };
struct bsp_face_t
{
	int16_t planenum;
	int16_t side;
	int32_t firstedge;
	int16_t numedges;
	int16_t texinfo;
	uint8_t styles[4];
	int32_t lightofs;
};
struct bsp_node_t
{
	int32_t planenum;
	int16_t children[2];
	int16_t mins[3];
	int16_t maxs[3];
	uint16_t firstface;
	uint16_t numfaces;
};
struct bsp_leaf_t
{
	int32_t contents;
	int32_t visofs;
	int16_t mins[3];
	int16_t maxs[3];
	uint16_t firstmarksurface;
	uint16_t nummarksurfaces;
	uint8_t ambient_level[4];
};
struct bsp_model_t
{
	float mins[3];
	float maxs[3];
	float origin[3];
	int32_t headnode[4];
	int32_t visleafs;
	int32_t firstface;
	int32_t numfaces;
};
struct bsp_miptex_t
{
	char name[16];
	uint32_t width;
	uint32_t height;
	uint32_t offsets[4];
};
struct wad3_header_t { char id[4]; int32_t numlumps; int32_t infotableofs; };
struct wad3_lump_t
{
	int32_t filepos;
	int32_t disksize;
	int32_t size;
	char type;
	char compression;
	char pad[2];
	char name[16];
};
#pragma pack(pop)

enum {
	LUMP_ENTITIES  = 0,
	LUMP_PLANES    = 1,
	LUMP_TEXTURES  = 2,
	LUMP_VERTEXES  = 3,
	LUMP_NODES     = 5,
	LUMP_TEXINFO   = 6,
	LUMP_FACES     = 7,
	LUMP_LIGHTING  = 8,
	LUMP_LEAFS     = 10,
	LUMP_EDGES     = 12,
	LUMP_SURFEDGES = 13,
	LUMP_MODELS    = 14
};

enum {
	BSP_CONTENTS_EMPTY = -1,
	BSP_CONTENTS_SOLID = -2,
	BSP_CONTENTS_WATER = -3,
	BSP_CONTENTS_SLIME = -4,
	BSP_CONTENTS_LAVA  = -5,
	BSP_CONTENTS_SKY   = -6
};

enum {
	RF_WATER  = 1 << 0,
	RF_RAMP   = 1 << 1,
	RF_PROP   = 1 << 2,
	RF_LIQUID = 1 << 3
};

struct DecodedTex
{
	uint32_t width;
	uint32_t height;
	uint8_t mipDiv;
	bool alphaMasked;
	bool skip;
	bool isWater;
	bool isLava;
	bool isSlime;
	std::vector<uint8_t> rgba; // width * height * 4
};

struct AnchorPt
{
	float x, y, z;
	float weight;
};

struct BrushModelDraw
{
	int modelIdx;
	float ox, oy, oz;
	bool forceWater;
	bool isProp;
};

struct ColSample
{
	float z;
	uint8_t r, g, b;
	uint8_t flags; // RF_* + 0x80 valid bit
};

struct ColumnBuffer
{
	ColSample hits[BAKE_LAYERS];
};

struct BspOverviewMeta
{
	bool valid;
	int version;
	uint64_t bspSize;
	uint64_t bspMtime;
	float minX;
	float maxY;
	float span;
	float zMin;
	float zMax;
};

struct BakeJob
{
	std::string mapName;
	std::string bspPath;
	std::string gameDir;
	std::string valveDir;
	std::string cacheDir;
	uint64_t bspSize;
	uint64_t bspMtime;
};

static bool IsSkipTextureName(const char* rawName)
{
	if (!rawName || !rawName[0])
		return true;
	std::string n = ToLowerStr(rawName);
	if (n == "sky" || n == "clip" || n == "aaatrigger" || n == "hint" ||
	    n == "skip" || n == "origin" || n == "null" || n == "nodraw" ||
	    n == "bevel" || n == "invisible" || n == "{invisible" || n == "{blue" ||
	    n == "scroll" || n == "black_rad")
		return true;
	if (n.find("aaatrigger") != std::string::npos ||
	    n.find("nodraw") != std::string::npos ||
	    n.find("playerclip") != std::string::npos ||
	    n.find("monsterclip") != std::string::npos)
		return true;
	if (n.size() >= 3 && n.compare(0, 3, "sky") == 0 &&
	    (n.size() == 3 || n[3] == '_' || n[3] == '0' || n[3] == '1'))
		return true;
	return false;
}

static bool DecodeMiptexBytes(const uint8_t* base, size_t maxBytes, const char* nameOverride, DecodedTex& out)
{
	out.width = 0; out.height = 0;
	out.mipDiv = 1;
	out.alphaMasked = false;
	out.skip = false;
	out.isWater = false;
	out.isLava = false;
	out.isSlime = false;
	out.rgba.clear();

	if (maxBytes < sizeof(bsp_miptex_t))
		return false;

	const bsp_miptex_t* mt = (const bsp_miptex_t*)base;
	char nameBuf[17];
	memset(nameBuf, 0, sizeof(nameBuf));
	if (nameOverride && nameOverride[0])
		strncpy(nameBuf, nameOverride, 16);
	else
		memcpy(nameBuf, mt->name, 16);
	nameBuf[16] = '\0';

	if (IsSkipTextureName(nameBuf))
	{
		out.skip = true;
		return true;
	}

	if (mt->width == 0 || mt->height == 0 || mt->width > 4096 || mt->height > 4096)
		return false;
	if (mt->offsets[0] == 0)
		return false;

	std::string ln = ToLowerStr(nameBuf);
	bool alphaTest = (!ln.empty() && ln[0] == '{');
	bool isLiquid = (!ln.empty() && ln[0] == '!');
	if (isLiquid)
	{
		if (ln.find("lava") != std::string::npos) out.isLava = true;
		else if (ln.find("slime") != std::string::npos || ln.find("radio") != std::string::npos) out.isSlime = true;
		else out.isWater = true;
	}
	else if (ln.find("water") != std::string::npos && ln.find("wall") == std::string::npos && ln.find("crate") == std::string::npos)
	{
		// Only mark explicit liquid-named textures if not wall/crate
		if (StartsWithI(nameBuf, "water") || StartsWithI(nameBuf, "~water") || StartsWithI(nameBuf, "pool"))
			out.isWater = true;
	}

	// Pick best mip level (mip0 if small, or mip1 if huge to keep baker blazing fast)
	int mipIdx = 0;
	if (mt->width >= 512 || mt->height >= 512)
		mipIdx = 1;
	uint32_t mw = mt->width >> mipIdx; if (mw < 1) mw = 1;
	uint32_t mh = mt->height >> mipIdx; if (mh < 1) mh = 1;

	size_t mipOff = (size_t)mt->offsets[mipIdx];
	size_t mipPx = (size_t)mw * (size_t)mh;
	if (mipOff + mipPx > maxBytes)
		return false;

	uint32_t m3w = mt->width >> 3; if (m3w < 1) m3w = 1;
	uint32_t m3h = mt->height >> 3; if (m3h < 1) m3h = 1;
	size_t palOff = (size_t)mt->offsets[3] + (size_t)m3w * (size_t)m3h;
	if (mt->offsets[3] == 0 || palOff + 2 + 768 > maxBytes)
		return false;

	uint16_t numColors = *(const uint16_t*)(base + palOff);
	if (numColors == 0 || numColors > 256)
		return false;

	const uint8_t* pal = base + palOff + 2;
	const uint8_t* idxPtr = base + mipOff;

	out.width = mw;
	out.height = mh;
	out.mipDiv = (uint8_t)(1 << mipIdx);
	out.alphaMasked = alphaTest;
	out.rgba.resize(mipPx * 4);
	for (size_t p = 0; p < mipPx; ++p)
	{
		uint8_t idx = idxPtr[p];
		uint8_t r = 0, g = 0, b = 0, a = 255;
		if (idx < numColors)
		{
			r = pal[idx * 3 + 0];
			g = pal[idx * 3 + 1];
			b = pal[idx * 3 + 2];
		}
		if (alphaTest && idx == 255)
			a = 0;
		out.rgba[p * 4 + 0] = r;
		out.rgba[p * 4 + 1] = g;
		out.rgba[p * 4 + 2] = b;
		out.rgba[p * 4 + 3] = a;
	}
	return true;
}

static bool ReadEntireFile(const char* path, std::vector<uint8_t>& out)
{
	out.clear();
	FILE* fp = fopen(path, "rb");
	if (!fp)
		return false;
	fseek(fp, 0, SEEK_END);
	long sz = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	if (sz <= 0 || sz > 128L * 1024L * 1024L)
	{
		fclose(fp);
		return false;
	}
	out.resize((size_t)sz);
	size_t got = fread(out.data(), 1, (size_t)sz, fp);
	fclose(fp);
	if (got != (size_t)sz)
	{
		out.clear();
		return false;
	}
	return true;
}

struct WadCacheEntry
{
	std::string path;
	int32_t filepos;
	int32_t disksize;
};

static void IndexWadFile(const std::string& wadPath, std::unordered_map<std::string, WadCacheEntry>& index)
{
	FILE* fp = fopen(wadPath.c_str(), "rb");
	if (!fp)
		return;
	wad3_header_t hdr;
	if (fread(&hdr, 1, sizeof(hdr), fp) != sizeof(hdr) || memcmp(hdr.id, "WAD3", 4) != 0 ||
	    hdr.numlumps <= 0 || hdr.numlumps > 16384 || hdr.infotableofs <= 0)
	{
		fclose(fp);
		return;
	}
	if (fseek(fp, hdr.infotableofs, SEEK_SET) != 0)
	{
		fclose(fp);
		return;
	}
	std::vector<wad3_lump_t> lumps((size_t)hdr.numlumps);
	size_t need = sizeof(wad3_lump_t) * (size_t)hdr.numlumps;
	if (fread(lumps.data(), 1, need, fp) == need)
	{
		for (const auto& l : lumps)
		{
			if (l.type != 0x43) //TYP_MIPTEX
				continue;
			char nameBuf[17];
			memcpy(nameBuf, l.name, 16);
			nameBuf[16] = '\0';
			std::string key = ToLowerStr(nameBuf);
			if (!key.empty() && index.find(key) == index.end())
			{
				WadCacheEntry e;
				e.path = wadPath;
				e.filepos = l.filepos;
				e.disksize = l.disksize;
				index.emplace(std::move(key), std::move(e));
			}
		}
	}
	fclose(fp);
}

static void IndexAllWadsInDir(const std::string& dir, std::unordered_map<std::string, WadCacheEntry>& index)
{
	std::string pattern = dir + "\\*.wad";
	WIN32_FIND_DATAA fd;
	HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
	if (hFind == INVALID_HANDLE_VALUE)
		return;
	do
	{
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		IndexWadFile(dir + "\\" + fd.cFileName, index);
	} while (FindNextFileA(hFind, &fd));
	FindClose(hFind);
}

static void ParseEntityKV(const char* blockStart, const char* blockEnd,
                          std::vector<std::pair<std::string, std::string>>& kvs)
{
	kvs.clear();
	const char* p = blockStart;
	while (p < blockEnd)
	{
		const char* q1 = (const char*)memchr(p, '"', (size_t)(blockEnd - p));
		if (!q1) break;
		const char* q2 = (const char*)memchr(q1 + 1, '"', (size_t)(blockEnd - (q1 + 1)));
		if (!q2) break;
		const char* q3 = (const char*)memchr(q2 + 1, '"', (size_t)(blockEnd - (q2 + 1)));
		if (!q3) break;
		const char* q4 = (const char*)memchr(q3 + 1, '"', (size_t)(blockEnd - (q3 + 1)));
		if (!q4) break;
		kvs.emplace_back(std::string(q1 + 1, (size_t)(q2 - q1 - 1)),
		                 std::string(q3 + 1, (size_t)(q4 - q3 - 1)));
		p = q4 + 1;
	}
}

static bool WriteTGA32(const char* path, int width, int height, const uint8_t* rgbaTopDown)
{
	FILE* fp = fopen(path, "wb");
	if (!fp)
		return false;
	uint8_t header[18];
	memset(header, 0, sizeof(header));
	header[2]  = 2; // Uncompressed true-color
	header[12] = (uint8_t)(width & 0xFF);
	header[13] = (uint8_t)((width >> 8) & 0xFF);
	header[14] = (uint8_t)(height & 0xFF);
	header[15] = (uint8_t)((height >> 8) & 0xFF);
	header[16] = 32;   // 32 bpp BGRA
	header[17] = 0x28; // top-to-bottom origin + 8 alpha bits

	if (fwrite(header, 1, sizeof(header), fp) != sizeof(header))
	{
		fclose(fp);
		return false;
	}

	std::vector<uint8_t> row((size_t)width * 4);
	for (int y = 0; y < height; ++y)
	{
		const uint8_t* src = rgbaTopDown + (size_t)y * (size_t)width * 4;
		for (int x = 0; x < width; ++x)
		{
			row[x * 4 + 0] = src[x * 4 + 2]; // B
			row[x * 4 + 1] = src[x * 4 + 1]; // G
			row[x * 4 + 2] = src[x * 4 + 0]; // R
			row[x * 4 + 3] = src[x * 4 + 3]; // A
		}
		if (fwrite(row.data(), 1, row.size(), fp) != row.size())
		{
			fclose(fp);
			return false;
		}
	}
	fclose(fp);
	return true;
}

static bool WriteMetaFile(const char* path, const BspOverviewMeta& meta)
{
	FILE* fp = fopen(path, "w");
	if (!fp)
		return false;
	fprintf(fp, "version=%d\n", meta.version);
	fprintf(fp, "bsp_size=%llu\n", (unsigned long long)meta.bspSize);
	fprintf(fp, "bsp_mtime=%llu\n", (unsigned long long)meta.bspMtime);
	fprintf(fp, "min_x=%.3f\n", meta.minX);
	fprintf(fp, "max_y=%.3f\n", meta.maxY);
	fprintf(fp, "span=%.3f\n", meta.span);
	fprintf(fp, "z_min=%.3f\n", meta.zMin);
	fprintf(fp, "z_max=%.3f\n", meta.zMax);
	fclose(fp);
	return true;
}

static bool ReadMetaFile(const char* path, BspOverviewMeta& meta)
{
	memset(&meta, 0, sizeof(meta));
	FILE* fp = fopen(path, "r");
	if (!fp)
		return false;
	char line[256];
	int got = 0;
	while (fgets(line, sizeof(line), fp))
	{
		char k[64], v[128];
		if (sscanf(line, "%63[^=]=%127s", k, v) == 2)
		{
			if (!strcmp(k, "version")) { meta.version = atoi(v); got++; }
			else if (!strcmp(k, "bsp_size")) { meta.bspSize = _strtoui64(v, NULL, 10); got++; }
			else if (!strcmp(k, "bsp_mtime")) { meta.bspMtime = _strtoui64(v, NULL, 10); got++; }
			else if (!strcmp(k, "min_x")) { meta.minX = (float)atof(v); got++; }
			else if (!strcmp(k, "max_y")) { meta.maxY = (float)atof(v); got++; }
			else if (!strcmp(k, "span")) { meta.span = (float)atof(v); got++; }
			else if (!strcmp(k, "z_min")) { meta.zMin = (float)atof(v); }
			else if (!strcmp(k, "z_max")) { meta.zMax = (float)atof(v); }
		}
	}
	fclose(fp);
	meta.valid = (got >= 6 && meta.version == RADAR_CACHE_VERSION && meta.span > 16.0f);
	return meta.valid;
}

static int BspPointContents(const bsp_plane_t* planes, int numPlanes,
                            const bsp_node_t* nodes, int numNodes,
                            const bsp_leaf_t* leafs, int numLeafs,
                            int rootNode, float x, float y, float z)
{
	int num = rootNode;
	int steps = 0;
	while (num >= 0 && steps < 256)
	{
		if (num >= numNodes)
			return BSP_CONTENTS_SOLID;
		const bsp_node_t& node = nodes[num];
		if (node.planenum < 0 || node.planenum >= numPlanes)
			return BSP_CONTENTS_SOLID;
		const bsp_plane_t& pl = planes[node.planenum];
		float d = x * pl.normal[0] + y * pl.normal[1] + z * pl.normal[2] - pl.dist;
		num = (d >= 0.0f) ? node.children[0] : node.children[1];
		++steps;
	}
	int leafIdx = -(num + 1);
	if (leafIdx < 0 || leafIdx >= numLeafs)
		return BSP_CONTENTS_SOLID;
	return leafs[leafIdx].contents;
}

static void InsertColumnSample(ColumnBuffer& col, float z, uint8_t r, uint8_t g, uint8_t b, uint8_t flags)
{
	uint8_t storedFlags = (uint8_t)(flags | 0x80);
	// Merge nearly identical heights (prefer non-water or higher z slightly)
	for (int i = 0; i < BAKE_LAYERS; ++i)
	{
		if (!(col.hits[i].flags & 0x80))
			break;
		if (fabsf(col.hits[i].z - z) < 5.0f)
		{
			if ((col.hits[i].flags & RF_WATER) && !(flags & RF_WATER))
				return;
			if (z >= col.hits[i].z)
			{
				col.hits[i].z = z;
				col.hits[i].r = r;
				col.hits[i].g = g;
				col.hits[i].b = b;
				col.hits[i].flags = storedFlags;
			}
			return;
		}
	}

	// Keep sorted descending by Z
	int pos = BAKE_LAYERS;
	for (int i = 0; i < BAKE_LAYERS; ++i)
	{
		if (!(col.hits[i].flags & 0x80) || z > col.hits[i].z)
		{
			pos = i;
			break;
		}
	}
	if (pos >= BAKE_LAYERS)
		return;
	for (int i = BAKE_LAYERS - 1; i > pos; --i)
		col.hits[i] = col.hits[i - 1];
	col.hits[pos].z = z;
	col.hits[pos].r = r;
	col.hits[pos].g = g;
	col.hits[pos].b = b;
	col.hits[pos].flags = storedFlags;
}

static volatile LONG s_lCancelBake = 0;

static bool BakeMapOverview(const BakeJob& job, BspOverviewMeta& outMeta)
{
	memset(&outMeta, 0, sizeof(outMeta));

	std::vector<uint8_t> bsp;
	if (!ReadEntireFile(job.bspPath.c_str(), bsp))
		return false;
	if (bsp.size() < sizeof(bsp_header_t))
		return false;

	const bsp_header_t* hdr = (const bsp_header_t*)bsp.data();
	if (hdr->version != 30)
		return false;

	auto getLump = [&](int idx, const uint8_t** ptr, size_t* len) -> bool {
		if (idx < 0 || idx >= 15) return false;
		const bsp_lump_t& l = hdr->lumps[idx];
		if (l.fileofs < 0 || l.filelen < 0) return false;
		if ((uint64_t)l.fileofs + (uint64_t)l.filelen > (uint64_t)bsp.size()) return false;
		*ptr = bsp.data() + l.fileofs;
		*len = (size_t)l.filelen;
		return true;
	};

	const uint8_t *pEnt, *pPln, *pTex, *pVtx, *pNod, *pTi, *pFac, *pLm, *pLeaf, *pEdg, *pSedg, *pMod;
	size_t nEntB, nPlnB, nTexB, nVtxB, nNodB, nTiB, nFacB, nLmB, nLeafB, nEdgB, nSedgB, nModB;
	if (!getLump(LUMP_ENTITIES, &pEnt, &nEntB) ||
	    !getLump(LUMP_PLANES, &pPln, &nPlnB) ||
	    !getLump(LUMP_TEXTURES, &pTex, &nTexB) ||
	    !getLump(LUMP_VERTEXES, &pVtx, &nVtxB) ||
	    !getLump(LUMP_NODES, &pNod, &nNodB) ||
	    !getLump(LUMP_TEXINFO, &pTi, &nTiB) ||
	    !getLump(LUMP_FACES, &pFac, &nFacB) ||
	    !getLump(LUMP_LIGHTING, &pLm, &nLmB) ||
	    !getLump(LUMP_LEAFS, &pLeaf, &nLeafB) ||
	    !getLump(LUMP_EDGES, &pEdg, &nEdgB) ||
	    !getLump(LUMP_SURFEDGES, &pSedg, &nSedgB) ||
	    !getLump(LUMP_MODELS, &pMod, &nModB))
		return false;

	const bsp_plane_t* planes = (const bsp_plane_t*)pPln;
	int numPlanes = (int)(nPlnB / sizeof(bsp_plane_t));
	const bsp_vertex_t* verts = (const bsp_vertex_t*)pVtx;
	int numVerts = (int)(nVtxB / sizeof(bsp_vertex_t));
	const bsp_node_t* nodes = (const bsp_node_t*)pNod;
	int numNodes = (int)(nNodB / sizeof(bsp_node_t));
	const bsp_texinfo_t* texinfos = (const bsp_texinfo_t*)pTi;
	int numTexinfos = (int)(nTiB / sizeof(bsp_texinfo_t));
	const bsp_face_t* faces = (const bsp_face_t*)pFac;
	int numFaces = (int)(nFacB / sizeof(bsp_face_t));
	const bsp_leaf_t* leafs = (const bsp_leaf_t*)pLeaf;
	int numLeafs = (int)(nLeafB / sizeof(bsp_leaf_t));
	const bsp_edge_t* edges = (const bsp_edge_t*)pEdg;
	int numEdges = (int)(nEdgB / sizeof(bsp_edge_t));
	const int32_t* surfedges = (const int32_t*)pSedg;
	int numSurfedges = (int)(nSedgB / sizeof(int32_t));
	const bsp_model_t* models = (const bsp_model_t*)pMod;
	int numModels = (int)(nModB / sizeof(bsp_model_t));

	if (numModels <= 0 || numFaces <= 0 || numVerts <= 0 || numTexinfos <= 0)
		return false;

	// 1. Parse entities -> anchors, brush entities, worldspawn.wad list
	std::vector<AnchorPt> anchors;
	std::vector<BrushModelDraw> drawModels;
	drawModels.push_back({ 0, 0.0f, 0.0f, 0.0f, false, false });
	std::vector<std::string> requestedWads;

	const char* eCur = (const char*)pEnt;
	const char* eEnd = eCur + nEntB;
	std::vector<std::pair<std::string, std::string>> kvs;
	while (eCur < eEnd)
	{
		const char* open = (const char*)memchr(eCur, '{', (size_t)(eEnd - eCur));
		if (!open) break;
		const char* close = (const char*)memchr(open + 1, '}', (size_t)(eEnd - (open + 1)));
		if (!close) break;
		ParseEntityKV(open + 1, close, kvs);
		eCur = close + 1;

		std::string cls, modelStr, wadStr;
		float ox = 0.0f, oy = 0.0f, oz = 0.0f;
		int rendermode = 0, renderamt = 255;
		bool hasOrigin = false;
		for (const auto& kv : kvs)
		{
			if (kv.first == "classname") cls = kv.second;
			else if (kv.first == "model") modelStr = kv.second;
			else if (kv.first == "wad") wadStr = kv.second;
			else if (kv.first == "origin")
			{
				if (sscanf(kv.second.c_str(), "%f %f %f", &ox, &oy, &oz) == 3)
					hasOrigin = true;
			}
			else if (kv.first == "rendermode") rendermode = atoi(kv.second.c_str());
			else if (kv.first == "renderamt") renderamt = atoi(kv.second.c_str());
		}

		if (cls == "worldspawn" && !wadStr.empty())
		{
			size_t start = 0;
			while (start < wadStr.size())
			{
				size_t semi = wadStr.find(';', start);
				std::string part = (semi == std::string::npos) ? wadStr.substr(start) : wadStr.substr(start, semi - start);
				start = (semi == std::string::npos) ? wadStr.size() : semi + 1;
				size_t sl1 = part.find_last_of('\\');
				size_t sl2 = part.find_last_of('/');
				size_t sl = (sl1 == std::string::npos) ? sl2 : ((sl2 == std::string::npos) ? sl1 : (sl1 > sl2 ? sl1 : sl2));
				if (sl != std::string::npos) part = part.substr(sl + 1);
				if (!part.empty()) requestedWads.push_back(ToLowerStr(part.c_str()));
			}
		}

		if (hasOrigin)
		{
			float w = 0.0f;
			if (cls == "info_player_start" || cls == "info_player_deathmatch") w = 2.0f;
			else if (cls == "info_hostage_rescue" || cls == "hostage_entity" || cls == "info_bomb_target") w = 2.5f;
			else if (cls == "armoury_entity" || cls == "game_player_equip") w = 1.0f;
			if (w > 0.0f)
				anchors.push_back({ ox, oy, oz, w });
		}

		if (modelStr.size() >= 2 && modelStr[0] == '*')
		{
			int mIdx = atoi(modelStr.c_str() + 1);
			if (mIdx > 0 && mIdx < numModels)
			{
				if (cls == "func_bomb_target" || cls == "func_buyzone" || cls == "func_hostage_rescue")
				{
					const bsp_model_t& bm = models[mIdx];
					anchors.push_back({
						(bm.mins[0] + bm.maxs[0]) * 0.5f + ox,
						(bm.mins[1] + bm.maxs[1]) * 0.5f + oy,
						bm.mins[2] + 36.0f + oz,
						3.0f
					});
					continue;
				}

				bool isWaterEnt = (cls == "func_water");
				bool isWallEnt = (cls == "func_wall" || cls == "func_wall_toggle" ||
				                  cls == "func_illusionary" || cls == "func_door" ||
				                  cls == "func_door_rotating" || cls == "func_breakable" ||
				                  cls == "func_plat" || cls == "func_button" ||
				                  cls == "func_conveyor" || isWaterEnt);
				if (!isWallEnt)
					continue;

				if (!isWaterEnt && (rendermode == 1 || rendermode == 2 || rendermode == 4 || rendermode == 5) && renderamt < 95)
					continue;
				if (cls == "func_breakable" && rendermode == 2 && renderamt < 180)
					continue;

				bool isProp = (cls == "func_door" || cls == "func_door_rotating" || cls == "func_breakable");
				drawModels.push_back({ mIdx, ox, oy, oz, isWaterEnt, isProp });
			}
		}
	}

	if (InterlockedCompareExchange(&s_lCancelBake, 0, 0) != 0)
		return false;

	// 2. Decode textures (embedded + WAD3)
	if (nTexB < 4)
		return false;
	int32_t numMiptex = *(const int32_t*)pTex;
	if (numMiptex <= 0 || numMiptex > 4096 || (size_t)numMiptex * 4 + 4 > nTexB)
		return false;
	const int32_t* miptexOfs = (const int32_t*)(pTex + 4);

	std::vector<DecodedTex> textures((size_t)numMiptex);
	bool needExternalWad = false;
	for (int i = 0; i < numMiptex; ++i)
	{
		int32_t ofs = miptexOfs[i];
		if (ofs < 0 || (size_t)ofs + sizeof(bsp_miptex_t) > nTexB)
			continue;
		const bsp_miptex_t* mt = (const bsp_miptex_t*)(pTex + ofs);
		if (IsSkipTextureName(mt->name))
		{
			textures[i].skip = true;
			continue;
		}
		if (mt->offsets[0] != 0)
		{
			DecodeMiptexBytes(pTex + ofs, nTexB - (size_t)ofs, NULL, textures[i]);
		}
		else
		{
			needExternalWad = true;
		}
	}

	if (needExternalWad)
	{
		std::unordered_map<std::string, WadCacheEntry> wadIndex;
		// First index WADs explicitly requested in worldspawn (silently skipping missing legacy Hammer entries)
		for (const auto& wname : requestedWads)
		{
			std::string p1 = job.gameDir + "\\" + wname;
			if (GetFileAttributesA(p1.c_str()) != INVALID_FILE_ATTRIBUTES)
				IndexWadFile(p1, wadIndex);
			else
			{
				std::string p2 = job.valveDir + "\\" + wname;
				if (GetFileAttributesA(p2.c_str()) != INVALID_FILE_ATTRIBUTES)
					IndexWadFile(p2, wadIndex);
			}
		}

		// Resolve missing textures; if any still missing, fall back to scanning all cstrike/*.wad and valve/*.wad
		auto loadMissingFromIndex = [&]() -> int {
			int missing = 0;
			std::unordered_map<std::string, FILE*> openWads;
			for (int i = 0; i < numMiptex; ++i)
			{
				if (textures[i].skip || !textures[i].rgba.empty())
					continue;
				int32_t ofs = miptexOfs[i];
				if (ofs < 0 || (size_t)ofs + sizeof(bsp_miptex_t) > nTexB)
					continue;
				const bsp_miptex_t* mt = (const bsp_miptex_t*)(pTex + ofs);
				char nameBuf[17];
				memcpy(nameBuf, mt->name, 16);
				nameBuf[16] = '\0';
				std::string key = ToLowerStr(nameBuf);
				auto it = wadIndex.find(key);
				if (it == wadIndex.end())
				{
					missing++;
					continue;
				}
				FILE* fp = NULL;
				auto fit = openWads.find(it->second.path);
				if (fit != openWads.end())
					fp = fit->second;
				else
				{
					fp = fopen(it->second.path.c_str(), "rb");
					openWads[it->second.path] = fp;
				}
				if (!fp || it->second.disksize <= 0 || it->second.disksize > 16 * 1024 * 1024)
					continue;
				if (fseek(fp, it->second.filepos, SEEK_SET) != 0)
					continue;
				std::vector<uint8_t> lumpBuf((size_t)it->second.disksize);
				if (fread(lumpBuf.data(), 1, lumpBuf.size(), fp) == lumpBuf.size())
					DecodeMiptexBytes(lumpBuf.data(), lumpBuf.size(), nameBuf, textures[i]);
			}
			for (auto& kv : openWads)
			{
				if (kv.second) fclose(kv.second);
			}
			return missing;
		};

		if (loadMissingFromIndex() > 0)
		{
			IndexAllWadsInDir(job.gameDir, wadIndex);
			IndexAllWadsInDir(job.valveDir, wadIndex);
			loadMissingFromIndex();
		}
	}

	if (InterlockedCompareExchange(&s_lCancelBake, 0, 0) != 0)
		return false;

	// 3. Determine playable Z range from anchors (fallback to world model bounds)
	float anchorZMin = 1e9f, anchorZMax = -1e9f;
	if (!anchors.empty())
	{
		for (const auto& a : anchors)
		{
			if (a.z < anchorZMin) anchorZMin = a.z;
			if (a.z > anchorZMax) anchorZMax = a.z;
		}
	}
	else
	{
		anchorZMin = models[0].mins[2] + 32.0f;
		anchorZMax = models[0].maxs[2] - 64.0f;
	}

	// 4. Compute tight XY bounds from upward-facing faces near playable Z band
	float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
	float zMinSeen = 1e9f, zMaxSeen = -1e9f;
	float bandLo = anchorZMin - 420.0f;
	float bandHi = anchorZMax + 260.0f;

	for (const auto& a : anchors)
	{
		if (a.x < minX) minX = a.x;
		if (a.x > maxX) maxX = a.x;
		if (a.y < minY) minY = a.y;
		if (a.y > maxY) maxY = a.y;
	}

	std::vector<float> polyX, polyY, polyZ;
	for (const auto& dm : drawModels)
	{
		const bsp_model_t& bm = models[dm.modelIdx];
		int fStart = bm.firstface;
		int fEnd = fStart + bm.numfaces;
		if (fStart < 0 || fEnd > numFaces) continue;

		for (int fi = fStart; fi < fEnd; ++fi)
		{
			const bsp_face_t& f = faces[fi];
			if (f.numedges < 3 || f.planenum < 0 || f.planenum >= numPlanes || f.texinfo < 0 || f.texinfo >= numTexinfos)
				continue;
			const bsp_plane_t& pl = planes[f.planenum];
			float nz = (f.side == 0) ? pl.normal[2] : -pl.normal[2];
			if (nz < 0.42f)
				continue;
			const bsp_texinfo_t& ti = texinfos[f.texinfo];
			if (ti.miptex < 0 || ti.miptex >= numMiptex || textures[ti.miptex].skip)
				continue;
			if (f.firstedge < 0 || f.firstedge + f.numedges > numSurfedges)
				continue;

			float fMinZ = 1e9f, fMaxZ = -1e9f;
			float fMinX = 1e9f, fMaxX = -1e9f, fMinY = 1e9f, fMaxY = -1e9f;
			bool bad = false;
			for (int k = 0; k < f.numedges; ++k)
			{
				int32_t se = surfedges[f.firstedge + k];
				int32_t eIdx = (se >= 0) ? se : -se;
				if (eIdx < 0 || eIdx >= numEdges) { bad = true; break; }
				uint16_t vi = (se >= 0) ? edges[eIdx].v[0] : edges[eIdx].v[1];
				if (vi >= (uint16_t)numVerts) { bad = true; break; }
				float vx = verts[vi].point[0] + dm.ox;
				float vy = verts[vi].point[1] + dm.oy;
				float vz = verts[vi].point[2] + dm.oz;
				if (vx < fMinX) fMinX = vx; if (vx > fMaxX) fMaxX = vx;
				if (vy < fMinY) fMinY = vy; if (vy > fMaxY) fMaxY = vy;
				if (vz < fMinZ) fMinZ = vz; if (vz > fMaxZ) fMaxZ = vz;
			}
			if (bad) continue;

			// Reject faces way outside playable band (prevents giant skybox decks inflating bounds)
			if (fMaxZ < bandLo || fMinZ > bandHi)
				continue;
			// Reject giant flat backdrop slabs that span > 4500 units when anchors exist
			if (!anchors.empty() && ((fMaxX - fMinX) > 4500.0f || (fMaxY - fMinY) > 4500.0f))
				continue;

			// Reject faces whose centroid is buried inside solid world
			float cx = (fMinX + fMaxX) * 0.5f;
			float cy = (fMinY + fMaxY) * 0.5f;
			float cz = (fMinZ + fMaxZ) * 0.5f;
			if (!dm.forceWater && !anchors.empty())
			{
				int cAbove = BspPointContents(planes, numPlanes, nodes, numNodes, leafs, numLeafs,
				                              models[0].headnode[0], cx, cy, cz + 24.0f);
				if (cAbove == BSP_CONTENTS_SOLID)
					continue;
			}

			if (fMinX < minX) minX = fMinX;
			if (fMaxX > maxX) maxX = fMaxX;
			if (fMinY < minY) minY = fMinY;
			if (fMaxY > maxY) maxY = fMaxY;
			if (fMinZ < zMinSeen) zMinSeen = fMinZ;
			if (fMaxZ > zMaxSeen) zMaxSeen = fMaxZ;
		}
	}

	if (!(minX < maxX && minY < maxY))
	{
		minX = models[0].mins[0]; maxX = models[0].maxs[0];
		minY = models[0].mins[1]; maxY = models[0].maxs[1];
		zMinSeen = models[0].mins[2]; zMaxSeen = models[0].maxs[2];
	}

	// Clamp outliers gently if anchors are far smaller than wild skybox geometry
	if (!anchors.empty())
	{
		float aMinX = 1e9f, aMaxX = -1e9f, aMinY = 1e9f, aMaxY = -1e9f;
		for (const auto& a : anchors)
		{
			if (a.x < aMinX) aMinX = a.x; if (a.x > aMaxX) aMaxX = a.x;
			if (a.y < aMinY) aMinY = a.y; if (a.y > aMaxY) aMaxY = a.y;
		}
		float aSpan = (aMaxX - aMinX > aMaxY - aMinY) ? (aMaxX - aMinX) : (aMaxY - aMinY);
		if (aSpan < 800.0f) aSpan = 800.0f;
		float expand = aSpan * 0.85f + 768.0f;
		if (minX < aMinX - expand) minX = aMinX - expand;
		if (maxX > aMaxX + expand) maxX = aMaxX + expand;
		if (minY < aMinY - expand) minY = aMinY - expand;
		if (maxY > aMaxY + expand) maxY = aMaxY + expand;
	}

	float rawW = maxX - minX;
	float rawH = maxY - minY;
	float rawSpan = (rawW > rawH) ? rawW : rawH;
	if (rawSpan < 256.0f) rawSpan = 256.0f;
	float pad = rawSpan * 0.055f + 64.0f;
	float span = rawSpan + pad * 2.0f;
	float cxWorld = (minX + maxX) * 0.5f;
	float cyWorld = (minY + maxY) * 0.5f;
	float bakeMinX = cxWorld - span * 0.5f;
	float bakeMaxY = cyWorld + span * 0.5f;
	float invSpan = 1.0f / span;
	float drawRes = (float)(BAKE_RES - BAKE_BORDER_PX * 2);

	// 5. Compute adaptive lightmap gain across lit upward-facing faces so dark indoor maps stay readable
	double lmSum = 0.0;
	uint64_t lmCount = 0;
	for (const auto& dm : drawModels)
	{
		const bsp_model_t& bm = models[dm.modelIdx];
		int fStart = bm.firstface;
		int fEnd = fStart + bm.numfaces;
		if (fStart < 0 || fEnd > numFaces) continue;
		for (int fi = fStart; fi < fEnd; ++fi)
		{
			const bsp_face_t& f = faces[fi];
			if (f.numedges < 3 || f.planenum < 0 || f.planenum >= numPlanes || f.texinfo < 0 || f.texinfo >= numTexinfos)
				continue;
			const bsp_plane_t& pl = planes[f.planenum];
			float nz = (f.side == 0) ? pl.normal[2] : -pl.normal[2];
			if (nz < 0.42f || f.lightofs < 0 || f.styles[0] == 255)
				continue;
			const bsp_texinfo_t& ti = texinfos[f.texinfo];
			if (ti.miptex < 0 || ti.miptex >= numMiptex || textures[ti.miptex].skip || textures[ti.miptex].isWater)
				continue;
			if ((size_t)f.lightofs + 3 <= nLmB)
			{
				const uint8_t* lp = pLm + f.lightofs;
				float lum = 0.299f * lp[0] + 0.587f * lp[1] + 0.114f * lp[2];
				if (lum > 4.0f)
				{
					lmSum += (double)lum;
					lmCount++;
				}
			}
		}
	}
	float avgLm = (lmCount > 20) ? (float)(lmSum / (double)lmCount) : 100.0f;
	float lmGain = ClampF(132.0f / avgLm, 0.90f, 3.0f);

	// 6. Allocate multi-layer column buffer
	std::vector<ColumnBuffer> cols((size_t)BAKE_RES * (size_t)BAKE_RES);
	memset(cols.data(), 0, cols.size() * sizeof(ColumnBuffer));

	// 7. Rasterize upward-facing faces into multi-layer column buffer
	int worldRoot = models[0].headnode[0];
	for (const auto& dm : drawModels)
	{
		if (InterlockedCompareExchange(&s_lCancelBake, 0, 0) != 0)
			return false;

		const bsp_model_t& bm = models[dm.modelIdx];
		int fStart = bm.firstface;
		int fEnd = fStart + bm.numfaces;
		if (fStart < 0 || fEnd > numFaces) continue;

		for (int fi = fStart; fi < fEnd; ++fi)
		{
			const bsp_face_t& f = faces[fi];
			if (f.numedges < 3 || f.planenum < 0 || f.planenum >= numPlanes || f.texinfo < 0 || f.texinfo >= numTexinfos)
				continue;
			const bsp_plane_t& pl = planes[f.planenum];
			float nz = (f.side == 0) ? pl.normal[2] : -pl.normal[2];
			if (nz < 0.42f)
				continue;

			const bsp_texinfo_t& ti = texinfos[f.texinfo];
			if (ti.miptex < 0 || ti.miptex >= numMiptex)
				continue;
			const DecodedTex& tex = textures[ti.miptex];
			if (tex.skip)
				continue;
			if (f.firstedge < 0 || f.firstedge + f.numedges > numSurfedges)
				continue;

			bool isWater = dm.forceWater || tex.isWater || tex.isSlime || tex.isLava;
			uint8_t baseFlags = 0;
			if (isWater) baseFlags |= RF_WATER;
			if (nz < 0.92f) baseFlags |= RF_RAMP;
			if (dm.isProp) baseFlags |= RF_PROP;
			if (tex.isLava) baseFlags |= RF_LIQUID;

			// Collect polygon vertices (in world space with entity origin offset) & compute lightmap UV extents
			polyX.clear(); polyY.clear(); polyZ.clear();
			float minU = 1e30f, maxU = -1e30f, minV = 1e30f, maxV = -1e30f;
			bool bad = false;
			for (int k = 0; k < f.numedges; ++k)
			{
				int32_t se = surfedges[f.firstedge + k];
				int32_t eIdx = (se >= 0) ? se : -se;
				if (eIdx < 0 || eIdx >= numEdges) { bad = true; break; }
				uint16_t vi = (se >= 0) ? edges[eIdx].v[0] : edges[eIdx].v[1];
				if (vi >= (uint16_t)numVerts) { bad = true; break; }
				float lx = verts[vi].point[0];
				float ly = verts[vi].point[1];
				float lz = verts[vi].point[2];
				polyX.push_back(lx + dm.ox);
				polyY.push_back(ly + dm.oy);
				polyZ.push_back(lz + dm.oz);

				float su = lx * ti.vecs[0][0] + ly * ti.vecs[0][1] + lz * ti.vecs[0][2] + ti.vecs[0][3];
				float sv = lx * ti.vecs[1][0] + ly * ti.vecs[1][1] + lz * ti.vecs[1][2] + ti.vecs[1][3];
				if (su < minU) minU = su; if (su > maxU) maxU = su;
				if (sv < minV) minV = sv; if (sv > maxV) maxV = sv;
			}
			if (bad) continue;

			// Lightmap metadata
			int lmW = 0, lmH = 0;
			int texMinU = 0, texMinV = 0;
			bool hasLm = false;
			if (!isWater && f.lightofs >= 0 && f.styles[0] != 255)
			{
				int bminU = (int)floorf(minU / 16.0f);
				int bmaxU = (int)ceilf(maxU / 16.0f);
				int bminV = (int)floorf(minV / 16.0f);
				int bmaxV = (int)ceilf(maxV / 16.0f);
				lmW = (bmaxU - bminU) + 1;
				lmH = (bmaxV - bminV) + 1;
				texMinU = bminU * 16;
				texMinV = bminV * 16;
				if (lmW > 0 && lmH > 0 && lmW <= 256 && lmH <= 256)
				{
					size_t endOff = (size_t)f.lightofs + (size_t)lmW * (size_t)lmH * 3;
					if (endOff <= nLmB)
						hasLm = true;
				}
			}

			// Slope normal shade (subtle bevel lift for ramps/crates)
			float normalShade = 0.90f + 0.12f * nz;

			// Scale texcoords using the decoded texture's actual mip divisor (handles replaced HD WADs)
			float mipScaleX = (tex.width > 0) ? (1.0f / (float)tex.width) : 0.0f;
			float mipScaleY = (tex.height > 0) ? (1.0f / (float)tex.height) : 0.0f;
			int texDiv = (tex.mipDiv > 0) ? (int)tex.mipDiv : 1;

			// Fan triangulate convex GoldSrc face
			int nVerts = (int)polyX.size();
			for (int k = 1; k < nVerts - 1; ++k)
			{
				float x0 = polyX[0], y0 = polyY[0], z0 = polyZ[0];
				float x1 = polyX[k], y1 = polyY[k], z1 = polyZ[k];
				float x2 = polyX[k + 1], y2 = polyY[k + 1], z2 = polyZ[k + 1];

				float px0 = (x0 - bakeMinX) * invSpan * drawRes + (float)BAKE_BORDER_PX;
				float py0 = (bakeMaxY - y0) * invSpan * drawRes + (float)BAKE_BORDER_PX;
				float px1 = (x1 - bakeMinX) * invSpan * drawRes + (float)BAKE_BORDER_PX;
				float py1 = (bakeMaxY - y1) * invSpan * drawRes + (float)BAKE_BORDER_PX;
				float px2 = (x2 - bakeMinX) * invSpan * drawRes + (float)BAKE_BORDER_PX;
				float py2 = (bakeMaxY - y2) * invSpan * drawRes + (float)BAKE_BORDER_PX;

				float area = (px1 - px0) * (py2 - py0) - (px2 - px0) * (py1 - py0);
				if (fabsf(area) < 0.001f)
					continue;
				float invArea = 1.0f / area;

				// Constant UV step per pixel for area-aware box filtering (eliminates moire stripes)
				float u0t = (x0 - dm.ox) * ti.vecs[0][0] + (y0 - dm.oy) * ti.vecs[0][1] + (z0 - dm.oz) * ti.vecs[0][2] + ti.vecs[0][3];
				float v0t = (x0 - dm.ox) * ti.vecs[1][0] + (y0 - dm.oy) * ti.vecs[1][1] + (z0 - dm.oz) * ti.vecs[1][2] + ti.vecs[1][3];
				float u1t = (x1 - dm.ox) * ti.vecs[0][0] + (y1 - dm.oy) * ti.vecs[0][1] + (z1 - dm.oz) * ti.vecs[0][2] + ti.vecs[0][3];
				float v1t = (x1 - dm.ox) * ti.vecs[1][0] + (y1 - dm.oy) * ti.vecs[1][1] + (z1 - dm.oz) * ti.vecs[1][2] + ti.vecs[1][3];
				float u2t = (x2 - dm.ox) * ti.vecs[0][0] + (y2 - dm.oy) * ti.vecs[0][1] + (z2 - dm.oz) * ti.vecs[0][2] + ti.vecs[0][3];
				float v2t = (x2 - dm.ox) * ti.vecs[1][0] + (y2 - dm.oy) * ti.vecs[1][1] + (z2 - dm.oz) * ti.vecs[1][2] + ti.vecs[1][3];
				float dUdx = ((u1t - u0t) * (py2 - py0) - (u2t - u0t) * (py1 - py0)) * invArea;
				float dUdy = ((u2t - u0t) * (px1 - px0) - (u1t - u0t) * (px2 - px0)) * invArea;
				float dVdx = ((v1t - v0t) * (py2 - py0) - (v2t - v0t) * (py1 - py0)) * invArea;
				float dVdy = ((v2t - v0t) * (px1 - px0) - (v1t - v0t) * (px2 - px0)) * invArea;
				float uvStep = sqrtf(dUdx * dUdx + dVdx * dVdx);
				float uvStepY = sqrtf(dUdy * dUdy + dVdy * dVdy);
				if (uvStepY > uvStep) uvStep = uvStepY;
				uvStep /= (float)texDiv;
				int filterGrid = (uvStep > 2.6f) ? 3 : ((uvStep > 1.35f) ? 2 : 1);

				int bbMinX = (int)floorf((px0 < px1 ? (px0 < px2 ? px0 : px2) : (px1 < px2 ? px1 : px2)));
				int bbMaxX = (int)ceilf((px0 > px1 ? (px0 > px2 ? px0 : px2) : (px1 > px2 ? px1 : px2)));
				int bbMinY = (int)floorf((py0 < py1 ? (py0 < py2 ? py0 : py2) : (py1 < py2 ? py1 : py2)));
				int bbMaxY = (int)ceilf((py0 > py1 ? (py0 > py2 ? py0 : py2) : (py1 > py2 ? py1 : py2)));

				if (bbMinX < BAKE_BORDER_PX) bbMinX = BAKE_BORDER_PX;
				if (bbMinY < BAKE_BORDER_PX) bbMinY = BAKE_BORDER_PX;
				if (bbMaxX >= BAKE_RES - BAKE_BORDER_PX) bbMaxX = BAKE_RES - BAKE_BORDER_PX - 1;
				if (bbMaxY >= BAKE_RES - BAKE_BORDER_PX) bbMaxY = BAKE_RES - BAKE_BORDER_PX - 1;
				if (bbMinX > bbMaxX || bbMinY > bbMaxY)
					continue;

				for (int py = bbMinY; py <= bbMaxY; ++py)
				{
					float sy = (float)py + 0.5f;
					for (int px = bbMinX; px <= bbMaxX; ++px)
					{
						float sx = (float)px + 0.5f;
						float w0 = ((px1 - sx) * (py2 - sy) - (px2 - sx) * (py1 - sy)) * invArea;
						float w1 = ((px2 - sx) * (py0 - sy) - (px0 - sx) * (py2 - sy)) * invArea;
						float w2 = 1.0f - w0 - w1;
						if (w0 < -0.002f || w1 < -0.002f || w2 < -0.002f)
							continue;

						float wz = w0 * z0 + w1 * z1 + w2 * z2;
						if (wz < bandLo - 128.0f)
							continue;

						float uCoord = w0 * u0t + w1 * u1t + w2 * u2t;
						float vCoord = w0 * v0t + w1 * v1t + w2 * v2t;

						// Area-aware texture sampling
						uint8_t tr = 158, tg = 148, tb = 132;
						if (!tex.rgba.empty() && tex.width > 0 && tex.height > 0)
						{
							int tw = (int)tex.width;
							int th = (int)tex.height;
							if (filterGrid == 1)
							{
								int iu = ((int)floorf(uCoord / (float)texDiv)) % tw;
								int iv = ((int)floorf(vCoord / (float)texDiv)) % th;
								if (iu < 0) iu += tw;
								if (iv < 0) iv += th;
								const uint8_t* tp = &tex.rgba[((size_t)iv * (size_t)tw + (size_t)iu) * 4];
								if (tex.alphaMasked && tp[3] == 0)
									continue;
								tr = tp[0]; tg = tp[1]; tb = tp[2];
							}
							else
							{
								int sumR = 0, sumG = 0, sumB = 0, opaque = 0;
								float invG = 1.0f / (float)filterGrid;
								float invDiv = 1.0f / (float)texDiv;
								for (int fy = 0; fy < filterGrid; ++fy)
								{
									float oy = (((float)fy + 0.5f) * invG - 0.5f);
									for (int fx = 0; fx < filterGrid; ++fx)
									{
										float ox = (((float)fx + 0.5f) * invG - 0.5f);
										float su = (uCoord + ox * dUdx + oy * dUdy) * invDiv;
										float sv = (vCoord + ox * dVdx + oy * dVdy) * invDiv;
										int iu = ((int)floorf(su)) % tw;
										int iv = ((int)floorf(sv)) % th;
										if (iu < 0) iu += tw;
										if (iv < 0) iv += th;
										const uint8_t* tp = &tex.rgba[((size_t)iv * (size_t)tw + (size_t)iu) * 4];
										if (tex.alphaMasked && tp[3] == 0)
											continue;
										sumR += tp[0]; sumG += tp[1]; sumB += tp[2];
										opaque++;
									}
								}
								if (opaque == 0)
									continue;
								tr = (uint8_t)(sumR / opaque);
								tg = (uint8_t)(sumG / opaque);
								tb = (uint8_t)(sumB / opaque);
							}
						}

						if (isWater)
						{
							if (tex.isLava) { tr = 212; tg = 96; tb = 40; }
							else if (tex.isSlime) { tr = 92; tg = 158; tb = 98; }
							else
							{
								tr = (uint8_t)(tr * 0.35f + 34.0f);
								tg = (uint8_t)(tg * 0.45f + 78.0f);
								tb = (uint8_t)(tb * 0.55f + 114.0f);
							}
						}

						// Sample GoldSrc bilinear lightmap with adaptive per-map gain & readable ambient floor
						float lr = 0.90f, lg = 0.90f, lb = 0.92f;
						if (hasLm)
						{
							float fu = ClampF((uCoord - (float)texMinU) / 16.0f, 0.0f, (float)(lmW - 1));
							float fv = ClampF((vCoord - (float)texMinV) / 16.0f, 0.0f, (float)(lmH - 1));
							int u0 = (int)fu; int u1 = (u0 + 1 < lmW) ? u0 + 1 : u0;
							int v0 = (int)fv; int v1 = (v0 + 1 < lmH) ? v0 + 1 : v0;
							float du = fu - (float)u0;
							float dv = fv - (float)v0;

							const uint8_t* lmBase = pLm + f.lightofs;
							auto lmPx = [&](int lu, int lv, int c) -> float {
								return (float)lmBase[((size_t)lv * (size_t)lmW + (size_t)lu) * 3 + c];
							};
							float rr = (lmPx(u0, v0, 0) * (1.0f - du) + lmPx(u1, v0, 0) * du) * (1.0f - dv) +
							           (lmPx(u0, v1, 0) * (1.0f - du) + lmPx(u1, v1, 0) * du) * dv;
							float gg = (lmPx(u0, v0, 1) * (1.0f - du) + lmPx(u1, v0, 1) * du) * (1.0f - dv) +
							           (lmPx(u0, v1, 1) * (1.0f - du) + lmPx(u1, v1, 1) * du) * dv;
							float bb = (lmPx(u0, v0, 2) * (1.0f - du) + lmPx(u1, v0, 2) * du) * (1.0f - dv) +
							           (lmPx(u0, v1, 2) * (1.0f - du) + lmPx(u1, v1, 2) * du) * dv;

							lr = powf(ClampF((rr / 255.0f) * lmGain, 0.0f, 1.0f), 0.72f);
							lg = powf(ClampF((gg / 255.0f) * lmGain, 0.0f, 1.0f), 0.72f);
							lb = powf(ClampF((bb / 255.0f) * lmGain, 0.0f, 1.0f), 0.72f);
							lr = 0.42f + 0.58f * lr;
							lg = 0.42f + 0.58f * lg;
							lb = 0.44f + 0.56f * lb;
						}

						uint8_t outR = (uint8_t)ClampI((int)((float)tr * lr * normalShade), 0, 255);
						uint8_t outG = (uint8_t)ClampI((int)((float)tg * lg * normalShade), 0, 255);
						uint8_t outB = (uint8_t)ClampI((int)((float)tb * lb * normalShade), 0, 255);

						(void)mipScaleX; (void)mipScaleY;
						InsertColumnSample(cols[(size_t)py * (size_t)BAKE_RES + (size_t)px], wz, outR, outG, outB, baseFlags);
					}
				}
			}
		}
	}

	if (InterlockedCompareExchange(&s_lCancelBake, 0, 0) != 0)
		return false;

	// 7. Build coarse 32x32 localTargetZ grid from anchors so indoor roofs (de_nuke, cs_office, de_dust2 B-tunnels) strip cleanly
	const int ZGRID = 32;
	std::vector<float> localCapZ((size_t)ZGRID * (size_t)ZGRID, anchorZMax + 115.0f);
	if (!anchors.empty())
	{
		for (int gy = 0; gy < ZGRID; ++gy)
		{
			float wy = bakeMaxY - ((float)gy + 0.5f) / (float)ZGRID * span;
			for (int gx = 0; gx < ZGRID; ++gx)
			{
				float wx = bakeMinX + ((float)gx + 0.5f) / (float)ZGRID * span;
				float num = 0.0f, den = 0.0f;
				float maxNearZ = -1e9f;
				for (const auto& a : anchors)
				{
					float dx = wx - a.x;
					float dy = wy - a.y;
					float d2 = dx * dx + dy * dy + 220.0f * 220.0f;
					float w = a.weight / d2;
					num += a.z * w;
					den += w;
					if (dx * dx + dy * dy <= 760.0f * 760.0f && a.z > maxNearZ)
						maxNearZ = a.z;
				}
				float estZ = (den > 0.0f) ? (num / den) : anchorZMax;
				if (maxNearZ > -1e8f && maxNearZ > estZ)
					estZ = estZ * 0.45f + maxNearZ * 0.55f;
				localCapZ[(size_t)gy * (size_t)ZGRID + (size_t)gx] = estZ + 115.0f;
			}
		}
	}

	// 8. Select best visible walkable layer per pixel (strip solid-buried faces & roofs above playable floor)
	size_t totalPx = (size_t)BAKE_RES * (size_t)BAKE_RES;
	std::vector<uint8_t> validMask(totalPx, 0);
	std::vector<float> chosenZ(totalPx, 0.0f);
	std::vector<uint8_t> chosenFlags(totalPx, 0);
	std::vector<uint8_t> texImg(totalPx * 4, 0);
	std::vector<uint8_t> tacImg(totalPx * 4, 0);

	float zRange = zMaxSeen - zMinSeen;
	if (zRange < 64.0f) zRange = 64.0f;

	for (int py = BAKE_BORDER_PX; py < BAKE_RES - BAKE_BORDER_PX; ++py)
	{
		if ((py & 63) == 0 && InterlockedCompareExchange(&s_lCancelBake, 0, 0) != 0)
			return false;
		float wy = bakeMaxY - ((float)py + 0.5f - (float)BAKE_BORDER_PX) / drawRes * span;
		int gy = ClampI((int)(((float)py - (float)BAKE_BORDER_PX) / drawRes * (float)ZGRID), 0, ZGRID - 1);
		for (int px = BAKE_BORDER_PX; px < BAKE_RES - BAKE_BORDER_PX; ++px)
		{
			size_t idx = (size_t)py * (size_t)BAKE_RES + (size_t)px;
			const ColumnBuffer& col = cols[idx];
			if (!(col.hits[0].flags & 0x80))
				continue;

			float wx = bakeMinX + ((float)px + 0.5f - (float)BAKE_BORDER_PX) / drawRes * span;
			int gx = ClampI((int)(((float)px - (float)BAKE_BORDER_PX) / drawRes * (float)ZGRID), 0, ZGRID - 1);
			float capZ = localCapZ[(size_t)gy * (size_t)ZGRID + (size_t)gx];

			// Find highest valid hit under localCapZ (preferring open headroom!)
			int chosen = -1;
			int fallback = -1;
			bool waterOverlay = false;
			int waterIdx = -1;

			for (int i = 0; i < BAKE_LAYERS; ++i)
			{
				if (!(col.hits[i].flags & 0x80))
					break;
				float hz = col.hits[i].z;
				bool isW = (col.hits[i].flags & RF_WATER) != 0;

				// Check open headroom in world BSP (fast, protects against solid roof slabs & buried brushes)
				int cHead = BSP_CONTENTS_EMPTY;
				if (!isW)
				{
					cHead = BspPointContents(planes, numPlanes, nodes, numNodes, leafs, numLeafs,
					                         worldRoot, wx, wy, hz + 20.0f);
					if (cHead == BSP_CONTENTS_SOLID)
						continue;
				}

				if (fallback < 0 && hz <= anchorZMax + 260.0f)
					fallback = i;

				if (hz <= capZ)
				{
					if (isW && !waterOverlay)
					{
						waterOverlay = true;
						waterIdx = i;
						continue;
					}
					chosen = i;
					break;
				}
			}

			if (chosen < 0)
			{
				if (waterIdx >= 0) chosen = waterIdx;
				else if (fallback >= 0) chosen = fallback;
				else
				{
					// Last resort: check top hit if it's not inside solid
					int cTop = BspPointContents(planes, numPlanes, nodes, numNodes, leafs, numLeafs,
					                            worldRoot, wx, wy, col.hits[0].z + 20.0f);
					if (cTop != BSP_CONTENTS_SOLID && col.hits[0].z <= anchorZMax + 220.0f)
						chosen = 0;
					else
						continue;
				}
			}

			const ColSample& s = col.hits[chosen];
			float hz = s.z;
			float hNorm = ClampF((hz - zMinSeen) / zRange, 0.0f, 1.0f);
			float elevShade = 0.88f + 0.16f * hNorm;

			float r = (float)s.r * elevShade;
			float g = (float)s.g * elevShade;
			float b = (float)s.b * elevShade;
			uint8_t fl = (uint8_t)(s.flags & 0x7F);

			if (waterOverlay && waterIdx >= 0 && waterIdx != chosen)
			{
				const ColSample& ws = col.hits[waterIdx];
				r = r * 0.24f + (float)ws.r * 0.76f;
				g = g * 0.24f + (float)ws.g * 0.76f;
				b = b * 0.24f + (float)ws.b * 0.76f;
				fl |= RF_WATER;
			}

			validMask[idx] = 1;
			chosenZ[idx] = hz;
			chosenFlags[idx] = fl;

			texImg[idx * 4 + 0] = (uint8_t)ClampI((int)r, 0, 255);
			texImg[idx * 4 + 1] = (uint8_t)ClampI((int)g, 0, 255);
			texImg[idx * 4 + 2] = (uint8_t)ClampI((int)b, 0, 255);
			texImg[idx * 4 + 3] = 255;

			// Tactical schematic base fill (clean CS2 muted slate-blue/gray elevation ramp)
			if (fl & RF_WATER)
			{
				if (fl & RF_LIQUID)
				{
					tacImg[idx * 4 + 0] = 175;
					tacImg[idx * 4 + 1] = 88;
					tacImg[idx * 4 + 2] = 52;
				}
				else
				{
					tacImg[idx * 4 + 0] = 36;
					tacImg[idx * 4 + 1] = 74;
					tacImg[idx * 4 + 2] = 104;
				}
				tacImg[idx * 4 + 3] = 235;
			}
			else
			{
				float baseL = 78.0f + 58.0f * hNorm;
				if (fl & RF_PROP) baseL += 18.0f;
				if (fl & RF_RAMP) baseL += 10.0f;
				tacImg[idx * 4 + 0] = (uint8_t)ClampI((int)(baseL * 0.94f), 0, 255);
				tacImg[idx * 4 + 1] = (uint8_t)ClampI((int)(baseL * 1.00f), 0, 255);
				tacImg[idx * 4 + 2] = (uint8_t)ClampI((int)(baseL * 1.08f), 0, 255);
				tacImg[idx * 4 + 3] = 242;
			}
		}
	}

	// Free large multi-layer buffer early
	cols.clear();
	cols.shrink_to_fit();

	// 9. Crisp edge contact AO (textured) + clean CS2 wall outlines (tactical)
	std::vector<uint8_t> texOut = texImg;
	std::vector<uint8_t> tacOut = tacImg;
	for (int py = BAKE_BORDER_PX; py < BAKE_RES - BAKE_BORDER_PX; ++py)
	{
		for (int px = BAKE_BORDER_PX; px < BAKE_RES - BAKE_BORDER_PX; ++px)
		{
			size_t idx = (size_t)py * (size_t)BAKE_RES + (size_t)px;
			if (!validMask[idx])
			{
				// 1-2px outer wall border in Tactical mode (clean crisp silhouette!)
				bool nearFloor1 = (validMask[idx - 1] || validMask[idx + 1] ||
				                   validMask[idx - BAKE_RES] || validMask[idx + BAKE_RES]);
				bool nearFloor2 = false;
				if (!nearFloor1 && px >= 2 && px < BAKE_RES - 2 && py >= 2 && py < BAKE_RES - 2)
				{
					nearFloor2 = (validMask[idx - 2] || validMask[idx + 2] ||
					              validMask[idx - BAKE_RES * 2] || validMask[idx + BAKE_RES * 2] ||
					              validMask[idx - BAKE_RES - 1] || validMask[idx - BAKE_RES + 1] ||
					              validMask[idx + BAKE_RES - 1] || validMask[idx + BAKE_RES + 1]);
				}
				if (nearFloor1)
				{
					tacOut[idx * 4 + 0] = 212;
					tacOut[idx * 4 + 1] = 224;
					tacOut[idx * 4 + 2] = 240;
					tacOut[idx * 4 + 3] = 235;
					texOut[idx * 4 + 0] = 18;
					texOut[idx * 4 + 1] = 20;
					texOut[idx * 4 + 2] = 24;
					texOut[idx * 4 + 3] = 170;
				}
				else if (nearFloor2)
				{
					tacOut[idx * 4 + 0] = 36;
					tacOut[idx * 4 + 1] = 44;
					tacOut[idx * 4 + 2] = 56;
					tacOut[idx * 4 + 3] = 160;
				}
				continue;
			}

			float cz = chosenZ[idx];
			bool isStepEdge = false;
			bool isWallEdge = false;
			int nOffsets[4] = { -1, 1, -BAKE_RES, BAKE_RES };
			for (int n = 0; n < 4; ++n)
			{
				size_t ni = idx + nOffsets[n];
				if (!validMask[ni])
					isWallEdge = true;
				else if (fabsf(chosenZ[ni] - cz) > 22.0f)
					isStepEdge = true;
			}

			if (isWallEdge)
			{
				// Subtle dark inner contact shadow on textured overview
				texOut[idx * 4 + 0] = (uint8_t)(texImg[idx * 4 + 0] * 0.68f);
				texOut[idx * 4 + 1] = (uint8_t)(texImg[idx * 4 + 1] * 0.68f);
				texOut[idx * 4 + 2] = (uint8_t)(texImg[idx * 4 + 2] * 0.68f);
				// Crisp wall highlight border on tactical schematic
				tacOut[idx * 4 + 0] = (uint8_t)ClampI((int)tacImg[idx * 4 + 0] + 58, 0, 255);
				tacOut[idx * 4 + 1] = (uint8_t)ClampI((int)tacImg[idx * 4 + 1] + 62, 0, 255);
				tacOut[idx * 4 + 2] = (uint8_t)ClampI((int)tacImg[idx * 4 + 2] + 70, 0, 255);
			}
			else if (isStepEdge)
			{
				texOut[idx * 4 + 0] = (uint8_t)(texImg[idx * 4 + 0] * 0.78f);
				texOut[idx * 4 + 1] = (uint8_t)(texImg[idx * 4 + 1] * 0.78f);
				texOut[idx * 4 + 2] = (uint8_t)(texImg[idx * 4 + 2] * 0.78f);
				tacOut[idx * 4 + 0] = (uint8_t)(tacImg[idx * 4 + 0] * 0.74f);
				tacOut[idx * 4 + 1] = (uint8_t)(tacImg[idx * 4 + 1] * 0.74f);
				tacOut[idx * 4 + 2] = (uint8_t)(tacImg[idx * 4 + 2] * 0.78f);
			}
		}
	}

	EnsureDirRecursive(job.cacheDir.c_str());

	std::string texPath = job.cacheDir + "\\" + job.mapName + "_tex.tga";
	std::string tacPath = job.cacheDir + "\\" + job.mapName + "_tac.tga";
	std::string metaPath = job.cacheDir + "\\" + job.mapName + ".rmeta";

	if (!WriteTGA32(texPath.c_str(), BAKE_RES, BAKE_RES, texOut.data()))
		return false;
	if (!WriteTGA32(tacPath.c_str(), BAKE_RES, BAKE_RES, tacOut.data()))
		return false;

	outMeta.valid = true;
	outMeta.version = RADAR_CACHE_VERSION;
	outMeta.bspSize = job.bspSize;
	outMeta.bspMtime = job.bspMtime;
	outMeta.minX = bakeMinX;
	outMeta.maxY = bakeMaxY;
	outMeta.span = span;
	outMeta.zMin = zMinSeen;
	outMeta.zMax = zMaxSeen;

	if (!WriteMetaFile(metaPath.c_str(), outMeta))
		return false;

	return true;
}

// =========================================================================
// Runtime Radar State & Background Bake Manager
// =========================================================================
struct RadarPlayerTrack
{
	float netX, netY;
	float netUpdateTime;
	uint8_t netFlags; // 1 = firing, 2 = hasC4

	float msgX, msgY, msgZ;
	float msgUpdateTime;

	float lastFireTime;
	float lastFireX, lastFireY;

	float lastSpotTime;
	float lastSpotX, lastSpotY;

	int deadAtMsgNum;
	float deadAtTime;
	int teamCached;
};

static CRITICAL_SECTION g_BakeCS;
static bool g_bBakeCSInit = false;
static HANDLE g_hBakeThread = NULL;
static volatile LONG g_lBakeState = 0; // 0=idle, 1=running, 2=done_ok, 3=done_fail
static BakeJob g_ActiveJob;
static BspOverviewMeta g_PendingMeta;

static char g_szCurMapName[64] = { 0 };
static BspOverviewMeta g_CurMeta;
static GLuint g_TexOverviewTex = 0;
static GLuint g_TexOverviewTac = 0;
static bool g_bTexturesAttempted = false;
static bool g_bBakeStartedForMap = false;

static bool g_bServerHasRinf = false;
static bool g_bServerFFA = false;
static int  g_iServerGameMode = -1;
static float g_flKillPulseUntil = 0.0f;
static bool g_bKillPulseFFA = false;

static int g_iLastSentRadarMode = -1;
static float g_flLastModeSyncTime = -100.0f;

static RadarPlayerTrack g_Track[MAX_PLAYERS];
static float g_flLastLosCheckTime = -100.0f;

static DWORD WINAPI BakeThreadProc(LPVOID)
{
	BakeJob jobCopy;
	EnterCriticalSection(&g_BakeCS);
	jobCopy = g_ActiveJob;
	LeaveCriticalSection(&g_BakeCS);

	BspOverviewMeta meta;
	bool ok = BakeMapOverview(jobCopy, meta);

	EnterCriticalSection(&g_BakeCS);
	if (ok)
		g_PendingMeta = meta;
	LeaveCriticalSection(&g_BakeCS);

	InterlockedExchange(&g_lBakeState, ok ? 2 : 3);
	return 0;
}

static bool StopBakeThread(DWORD timeoutMs)
{
	if (g_hBakeThread)
	{
		InterlockedExchange(&s_lCancelBake, 1);
		DWORD waitRes = WaitForSingleObject(g_hBakeThread, timeoutMs);
		if (waitRes != WAIT_OBJECT_0)
			return false;
		CloseHandle(g_hBakeThread);
		g_hBakeThread = NULL;
	}
	InterlockedExchange(&s_lCancelBake, 0);
	InterlockedExchange(&g_lBakeState, 0);
	return true;
}

static void FreeOverviewTextures(void)
{
	if (g_TexOverviewTex) { glDeleteTextures(1, &g_TexOverviewTex); g_TexOverviewTex = 0; }
	if (g_TexOverviewTac) { glDeleteTextures(1, &g_TexOverviewTac); g_TexOverviewTac = 0; }
	g_bTexturesAttempted = false;
}

static GLuint LoadTGATexture(const char* path)
{
	int w = 0, h = 0, ch = 0;
	unsigned char* data = stbi_load(path, &w, &h, &ch, 4);
	if (!data || w <= 0 || h <= 0)
	{
		if (data) stbi_image_free(data);
		return 0;
	}
	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

	bool isPow2 = ((w & (w - 1)) == 0) && ((h & (h - 1)) == 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	if (isPow2)
	{
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);

		// Build alpha-weighted box mipmaps in CPU (OpenGL 1.1 safe) while preserving a clean
		// transparent outer rim on every mip level so GL_CLAMP_TO_EDGE never streaks map edges.
		int cw = w, chh = h, level = 0;
		std::vector<unsigned char> prev(data, data + (size_t)w * (size_t)h * 4);
		while (cw > 1 || chh > 1)
		{
			int nw = (cw > 1) ? (cw >> 1) : 1;
			int nh = (chh > 1) ? (chh >> 1) : 1;
			level++;
			std::vector<unsigned char> next((size_t)nw * (size_t)nh * 4, 0);
			for (int y = 0; y < nh; ++y)
			{
				for (int x = 0; x < nw; ++x)
				{
					// Keep 1px transparent border at every mip level >= 1
					if (nw >= 2 && nh >= 2 && (x == 0 || y == 0 || x == nw - 1 || y == nh - 1))
						continue;
					int rSum = 0, gSum = 0, bSum = 0, aSum = 0;
					int sx0 = x * 2, sy0 = y * 2;
					for (int dy = 0; dy < 2; ++dy)
					{
						int sy = (sy0 + dy < chh) ? (sy0 + dy) : (chh - 1);
						for (int dx = 0; dx < 2; ++dx)
						{
							int sx = (sx0 + dx < cw) ? (sx0 + dx) : (cw - 1);
							const unsigned char* p = &prev[((size_t)sy * (size_t)cw + (size_t)sx) * 4];
							int a = p[3];
							rSum += p[0] * a;
							gSum += p[1] * a;
							bSum += p[2] * a;
							aSum += a;
						}
					}
					unsigned char* dst = &next[((size_t)y * (size_t)nw + (size_t)x) * 4];
					if (aSum > 0)
					{
						dst[0] = (unsigned char)ClampI(rSum / aSum, 0, 255);
						dst[1] = (unsigned char)ClampI(gSum / aSum, 0, 255);
						dst[2] = (unsigned char)ClampI(bSum / aSum, 0, 255);
						dst[3] = (unsigned char)ClampI(aSum / 4, 0, 255);
					}
				}
			}
			glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA, nw, nh, 0, GL_RGBA, GL_UNSIGNED_BYTE, next.data());
			prev.swap(next);
			cw = nw;
			chh = nh;
		}
	}
	else
	{
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
	}

	glBindTexture(GL_TEXTURE_2D, 0);
	stbi_image_free(data);
	return tex;
}

static bool ResolveMapPaths(const char* mapName, BakeJob& job)
{
	char exeDir[MAX_PATH] = { 0 };
	if (!GetExeDir(exeDir, sizeof(exeDir)))
		return false;

	const char* gameDirRel = (gEngfuncs.pfnGetGameDirectory) ? gEngfuncs.pfnGetGameDirectory() : "cstrike";
	if (!gameDirRel || !gameDirRel[0]) gameDirRel = "cstrike";

	char gameAbs[MAX_PATH], valveAbs[MAX_PATH], bspAbs[MAX_PATH], cacheAbs[MAX_PATH];
	if (strchr(gameDirRel, ':') != NULL)
		snprintf(gameAbs, sizeof(gameAbs), "%s", gameDirRel);
	else
		snprintf(gameAbs, sizeof(gameAbs), "%s\\%s", exeDir, gameDirRel);

	snprintf(valveAbs, sizeof(valveAbs), "%s\\valve", exeDir);
	snprintf(bspAbs, sizeof(bspAbs), "%s\\maps\\%s.bsp", gameAbs, mapName);
	snprintf(cacheAbs, sizeof(cacheAbs), "%s\\metahook\\radar_cache", gameAbs);

	uint64_t fsize = 0, fmtime = 0;
	if (!GetFileStamp(bspAbs, &fsize, &fmtime))
	{
		// Fallback to valve/maps if map resides there
		snprintf(bspAbs, sizeof(bspAbs), "%s\\maps\\%s.bsp", valveAbs, mapName);
		if (!GetFileStamp(bspAbs, &fsize, &fmtime))
			return false;
	}

	job.mapName = mapName;
	job.bspPath = bspAbs;
	job.gameDir = gameAbs;
	job.valveDir = valveAbs;
	job.cacheDir = cacheAbs;
	job.bspSize = fsize;
	job.bspMtime = fmtime;
	return true;
}

static void EnsureOverviewForCurrentMap(void)
{
	const char* lvl = (gEngfuncs.pfnGetLevelName) ? gEngfuncs.pfnGetLevelName() : NULL;
	char mapName[64] = { 0 };
	ExtractMapName(lvl, mapName, sizeof(mapName));
	if (!mapName[0])
		return;

	if (_stricmp(mapName, g_szCurMapName) != 0)
	{
		FreeOverviewTextures();
		memset(&g_CurMeta, 0, sizeof(g_CurMeta));
		strncpy(g_szCurMapName, mapName, sizeof(g_szCurMapName) - 1);
		g_szCurMapName[sizeof(g_szCurMapName) - 1] = '\0';
		g_bBakeStartedForMap = false;
		g_bTexturesAttempted = false;
		g_iLastSentRadarMode = -1;
		g_flLastModeSyncTime = -100.0f;
		g_bServerHasRinf = false;
		g_bServerFFA = false;
		g_iServerGameMode = -1;
		// Cancel any in-flight bake for the previous map without stalling indefinitely
		if (g_hBakeThread)
			InterlockedExchange(&s_lCancelBake, 1);
	}

	// Reap finished or cancelled background bake thread
	if (g_hBakeThread)
	{
		LONG bs = InterlockedCompareExchange(&g_lBakeState, 0, 0);
		if (bs == 2 || bs == 3 || WaitForSingleObject(g_hBakeThread, 0) == WAIT_OBJECT_0)
		{
			WaitForSingleObject(g_hBakeThread, 1000);
			CloseHandle(g_hBakeThread);
			g_hBakeThread = NULL;
			bs = InterlockedCompareExchange(&g_lBakeState, 0, 0);
			bool cancelled = (InterlockedCompareExchange(&s_lCancelBake, 0, 0) != 0);
			InterlockedExchange(&s_lCancelBake, 0);
			InterlockedExchange(&g_lBakeState, 0);
			if (bs == 2 && !cancelled && g_bBakeStartedForMap)
			{
				EnterCriticalSection(&g_BakeCS);
				g_CurMeta = g_PendingMeta;
				LeaveCriticalSection(&g_BakeCS);
				FreeOverviewTextures();
			}
		}
	}

	// If not loaded yet (and no previous bake thread is still unwinding), try cache first, else spawn background bake
	if (!g_CurMeta.valid && !g_bBakeStartedForMap && !g_hBakeThread)
	{
		BakeJob job;
		if (ResolveMapPaths(g_szCurMapName, job))
		{
			std::string metaPath = job.cacheDir + "\\" + job.mapName + ".rmeta";
			std::string texPath = job.cacheDir + "\\" + job.mapName + "_tex.tga";
			std::string tacPath = job.cacheDir + "\\" + job.mapName + "_tac.tga";

			BspOverviewMeta cached;
			if (ReadMetaFile(metaPath.c_str(), cached) &&
			    cached.bspSize == job.bspSize &&
			    cached.bspMtime == job.bspMtime &&
			    GetFileAttributesA(texPath.c_str()) != INVALID_FILE_ATTRIBUTES &&
			    GetFileAttributesA(tacPath.c_str()) != INVALID_FILE_ATTRIBUTES)
			{
				g_CurMeta = cached;
				g_bBakeStartedForMap = true;
			}
			else
			{
				g_bBakeStartedForMap = true;
				EnterCriticalSection(&g_BakeCS);
				g_ActiveJob = job;
				LeaveCriticalSection(&g_BakeCS);
				InterlockedExchange(&s_lCancelBake, 0);
				InterlockedExchange(&g_lBakeState, 1);
				g_hBakeThread = CreateThread(NULL, 0, BakeThreadProc, NULL, 0, NULL);
			}
		}
		else
		{
			g_bBakeStartedForMap = true;
		}
	}

	// Load GL textures on main thread once meta is valid
	if (g_CurMeta.valid && !g_bTexturesAttempted)
	{
		g_bTexturesAttempted = true;
		BakeJob job;
		if (ResolveMapPaths(g_szCurMapName, job))
		{
			std::string texPath = job.cacheDir + "\\" + job.mapName + "_tex.tga";
			std::string tacPath = job.cacheDir + "\\" + job.mapName + "_tac.tga";
			g_TexOverviewTex = LoadTGATexture(texPath.c_str());
			g_TexOverviewTac = LoadTGATexture(tacPath.c_str());
		}
	}
}

static void ClearTrackState(void)
{
	memset(g_Track, 0, sizeof(g_Track));
	for (int i = 0; i < MAX_PLAYERS; ++i)
	{
		g_Track[i].netUpdateTime = -100.0f;
		g_Track[i].msgUpdateTime = -100.0f;
		g_Track[i].lastFireTime = -100.0f;
		g_Track[i].lastSpotTime = -100.0f;
	}
}

// =========================================================================
// Public Lifecycle
// =========================================================================
void ValorantRadar_Init(void)
{
	if (!g_bBakeCSInit)
	{
		InitializeCriticalSection(&g_BakeCS);
		g_bBakeCSInit = true;
	}
	ClearTrackState();
	memset(&g_CurMeta, 0, sizeof(g_CurMeta));
	g_szCurMapName[0] = '\0';
	g_bServerHasRinf = false;
	g_bServerFFA = false;
	g_iServerGameMode = -1;
	g_flKillPulseUntil = 0.0f;
	g_bKillPulseFFA = false;
	g_iLastSentRadarMode = -1;
	g_flLastModeSyncTime = -100.0f;
	g_flLastLosCheckTime = -100.0f;
}

void ValorantRadar_VidInit(void)
{
	StopBakeThread(3000);
	FreeOverviewTextures();
	memset(&g_CurMeta, 0, sizeof(g_CurMeta));
	g_szCurMapName[0] = '\0';
	g_bBakeStartedForMap = false;
	g_bServerHasRinf = false;
	g_bServerFFA = false;
	g_iServerGameMode = -1;
	g_flKillPulseUntil = 0.0f;
	g_bKillPulseFFA = false;
	g_iLastSentRadarMode = -1;
	g_flLastModeSyncTime = -100.0f;
	g_flLastLosCheckTime = -100.0f;
	ClearTrackState();
	if (vh_radar_enable && vh_radar_enable->value > 0.0f && gEngfuncs.pfnClientCmd)
		gEngfuncs.pfnClientCmd("hideradar\n");
}

void ValorantRadar_Reset(void)
{
	ClearTrackState();
	g_flKillPulseUntil = 0.0f;
	g_bKillPulseFFA = false;
	g_flLastLosCheckTime = -100.0f;
}

void ValorantRadar_OnRoundReset(void)
{
	ClearTrackState();
	g_flKillPulseUntil = 0.0f;
	g_bKillPulseFFA = false;
	g_flLastLosCheckTime = -100.0f;
}

void ValorantRadar_Shutdown(void)
{
	bool exited = StopBakeThread(10000);
	FreeOverviewTextures();
	if (exited && g_bBakeCSInit)
	{
		DeleteCriticalSection(&g_BakeCS);
		g_bBakeCSInit = false;
	}
}

// =========================================================================
// Network & Event Handlers
// =========================================================================
void ValorantRadar_OnDirectorInfo(const char* payload)
{
	if (!payload || !payload[0])
		return;
	int ffa = 0, mode = -1;
	int n = sscanf(payload, "%d:%d", &ffa, &mode);
	if (n >= 1)
	{
		bool wasHasRinf = g_bServerHasRinf;
		g_bServerHasRinf = true;
		g_bServerFFA = (ffa != 0);
		if (n >= 2)
			g_iServerGameMode = mode;
		if (!wasHasRinf && vh_radar_enable && vh_radar_enable->value > 0.0f &&
		    vh_radar_enemies && (int)(vh_radar_enemies->value + 0.5f) > 0)
		{
			// Re-sync once after first RINF so an early pre-putinserver command is never silently dropped
			g_iLastSentRadarMode = -1;
			g_flLastModeSyncTime = -100.0f;
		}
	}
}

void ValorantRadar_OnDirectorData(const char* payload)
{
	if (!payload || !payload[0])
		return;
	// Format: <chunk>:<id,x,y,flags;id,x,y,flags;...>
	const char* colon = strchr(payload, ':');
	const char* list = colon ? (colon + 1) : payload;
	float curTime = gEngfuncs.GetClientTime();

	const char* p = list;
	while (p && *p)
	{
		int id = 0, x = 0, y = 0, flags = 0;
		if (sscanf(p, "%d,%d,%d,%d", &id, &x, &y, &flags) >= 3)
		{
			if (id >= 1 && id < MAX_PLAYERS)
			{
				RadarPlayerTrack& t = g_Track[id];
				t.netX = (float)x;
				t.netY = (float)y;
				t.netFlags = (uint8_t)(flags & 0xFF);
				t.netUpdateTime = curTime;
				g_HUDState.players[id].hasC4 = ((flags & 2) != 0);
				if (flags & 1)
				{
					t.lastFireTime = curTime;
					t.lastFireX = (float)x;
					t.lastFireY = (float)y;
				}
			}
		}
		const char* semi = strchr(p, ';');
		if (!semi) break;
		p = semi + 1;
	}
}

void ValorantRadar_OnKillPulse(float duration, int ffa)
{
	float curTime = gEngfuncs.GetClientTime();
	if (duration <= 0.0f)
	{
		g_flKillPulseUntil = 0.0f;
		g_bKillPulseFFA = false;
	}
	else
	{
		g_flKillPulseUntil = curTime + duration;
		g_bKillPulseFFA = (ffa != 0);
	}
}

void ValorantRadar_OnRadarUserMsg(int idx, float x, float y, float z)
{
	if (idx < 1 || idx >= MAX_PLAYERS)
		return;
	// ReGameDLL sends (0,0,0) for teammates during mp_freeforall 1
	if (fabsf(x) < 1.0f && fabsf(y) < 1.0f && fabsf(z) < 1.0f)
		return;
	float curTime = gEngfuncs.GetClientTime();
	g_Track[idx].msgX = x;
	g_Track[idx].msgY = y;
	g_Track[idx].msgZ = z;
	g_Track[idx].msgUpdateTime = curTime;
}

void ValorantRadar_OnDeathMsg(int victim)
{
	if (victim < 1 || victim >= MAX_PLAYERS)
		return;
	cl_entity_t* pEnt = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(victim) : NULL;
	cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
	int snap = 0;
	if (pLocal && pLocal->curstate.messagenum > snap) snap = pLocal->curstate.messagenum;
	if (pEnt && pEnt->curstate.messagenum > snap) snap = pEnt->curstate.messagenum;
	g_Track[victim].deadAtMsgNum = snap;
	g_Track[victim].deadAtTime = gEngfuncs.GetClientTime();
	g_Track[victim].netUpdateTime = -100.0f;
	g_Track[victim].msgUpdateTime = -100.0f;
	g_Track[victim].lastFireTime = -100.0f;
	g_Track[victim].lastSpotTime = -100.0f;
}

static bool IsGunFireSoundSample(const char* sample)
{
	if (!sample || !sample[0])
		return false;
	std::string s = ToLowerStr(sample);
	if (s.find("weapons/") == std::string::npos)
		return false;
	if (s.find("bolt") != std::string::npos || s.find("clip") != std::string::npos ||
	    s.find("reload") != std::string::npos || s.find("deploy") != std::string::npos ||
	    s.find("draw") != std::string::npos || s.find("pin") != std::string::npos ||
	    s.find("slide") != std::string::npos || s.find("silencer") != std::string::npos ||
	    s.find("zoom") != std::string::npos || s.find("knife") != std::string::npos ||
	    s.find("dryfire") != std::string::npos || s.find("hit") != std::string::npos ||
	    s.find("bounce") != std::string::npos || s.find("button") != std::string::npos ||
	    s.find("c4_") != std::string::npos || s.find("flashbang") != std::string::npos ||
	    s.find("sg_explode") != std::string::npos || s.find("hegrenade") != std::string::npos ||
	    s.find("explode") != std::string::npos || s.find("grenade") != std::string::npos ||
	    s.find("throw") != std::string::npos || s.find("smoke") != std::string::npos ||
	    s.find("ric") != std::string::npos || s.find("pl_") != std::string::npos ||
	    s.find("headshot") != std::string::npos || s.find("bullet") != std::string::npos)
		return false;
	return true;
}

void ValorantRadar_OnFireSound(int ent, const float* origin, const char* sample)
{
	if (ent < 1 || ent >= MAX_PLAYERS)
		return;
	if (!IsGunFireSoundSample(sample))
		return;
	float curTime = gEngfuncs.GetClientTime();
	RadarPlayerTrack& t = g_Track[ent];
	t.lastFireTime = curTime;
	if (origin)
	{
		t.lastFireX = origin[0];
		t.lastFireY = origin[1];
	}
	else
	{
		cl_entity_t* pe = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(ent) : NULL;
		if (pe)
		{
			t.lastFireX = pe->curstate.origin[0];
			t.lastFireY = pe->curstate.origin[1];
		}
	}
}

bool ValorantRadar_IsFFA(void)
{
	float curTime = gEngfuncs.GetClientTime();
	// 1. Live mode packets are always authoritative
	if (g_HUDState.scoutsman.active && (curTime - g_HUDState.scoutsman.lastUpdateTime < 4.0f))
		return g_HUDState.scoutsman.ffa;
	if (g_HUDState.snowball.active && (curTime - g_HUDState.snowball.lastUpdateTime < 4.0f))
		return g_HUDState.snowball.ffa;
	if (g_HUDState.retake.active && (curTime - g_HUDState.retake.lastUpdateTime < 4.0f))
		return false;
	if (g_HUDState.escalation.active && (curTime - g_HUDState.escalation.lastUpdateTime < 4.0f))
		return false;

	// 2. Authoritative server RINF:<ffa>:<gamemode>
	if (g_bServerHasRinf)
		return g_bServerFFA;

	// 3. Kill-pulse FFA flag from dm_upgrades.sma
	if (g_flKillPulseUntil > curTime)
		return g_bKillPulseFFA;

	// 4. Listen-server fallback (note: check csdm_ffa before mp_freeforall because DM forces mp_freeforall=1)
	if (gEngfuncs.pfnGetCvarPointer)
	{
		cvar_t* cvGm = gEngfuncs.pfnGetCvarPointer("amx_gamemode");
		cvar_t* cvCsdmFfa = gEngfuncs.pfnGetCvarPointer("csdm_ffa");
		if (cvGm && (int)cvGm->value == 0 && cvCsdmFfa)
			return (cvCsdmFfa->value > 0.0f);
		if (cvCsdmFfa && cvCsdmFfa->value > 0.0f)
			return true;
		cvar_t* cvMpFfa = gEngfuncs.pfnGetCvarPointer("mp_freeforall");
		if (cvMpFfa && cvMpFfa->value > 0.0f)
			return true;
	}
	return false;
}

static int ResolvePlayerTeam(int idx, cl_entity_t* pEnt)
{
	int team = g_HUDState.players[idx].team;
	if (team >= 1 && team <= 3)
		return team;
	if (g_Track[idx].teamCached >= 1 && g_Track[idx].teamCached <= 3)
		return g_Track[idx].teamCached;

	hud_player_info_t info;
	memset(&info, 0, sizeof(info));
	gEngfuncs.pfnGetPlayerInfo(idx, &info);
	if (info.model && info.model[0])
		team = InferTeamFromModelName(info.model);
	if (team == 0 && pEnt && pEnt->model && pEnt->model->name)
		team = InferTeamFromModelName(pEnt->model->name);
	if (team != 0)
		g_Track[idx].teamCached = team;
	return team;
}

// =========================================================================
// Drawing Helpers
// =========================================================================
static void DrawTexturedCircleFan(ImDrawList* drawList, ImTextureID tex,
                                  float cx, float cy, float radius,
                                  float centerWX, float centerWY,
                                  float pxPerUnit, float playerYawRad, bool rotate,
                                  ImU32 tintCol, const BspOverviewMeta& meta)
{
	if (!tex || !meta.valid || meta.span <= 1.0f || pxPerUnit <= 1e-6f)
		return;

	const int segs = 64;
	const float invSpan = 1.0f / meta.span;
	const float drawRes = (float)(BAKE_RES - BAKE_BORDER_PX * 2);
	const float invBakeRes = 1.0f / (float)BAKE_RES;
	const float cosY = cosf(playerYawRad);
	const float sinY = sinf(playerYawRad);

	auto worldToUV = [&](float sx, float sy) -> ImVec2 {
		float rx = sx / pxPerUnit;
		float ry = sy / pxPerUnit;
		float dx = 0.0f, dy = 0.0f;
		if (rotate)
		{
			float dotRight = rx;
			float dotFwd = -ry;
			dx = dotFwd * cosY + dotRight * sinY;
			dy = dotFwd * sinY - dotRight * cosY;
		}
		else
		{
			dx = rx;
			dy = -ry;
		}
		float wx = centerWX + dx;
		float wy = centerWY + dy;
		// Pixel-exact alignment with BakeMapOverview's [BAKE_BORDER_PX, BAKE_RES - BAKE_BORDER_PX] mapping.
		// Do NOT clamp vertex UVs to [0, 1]: GL_CLAMP_TO_EDGE clips per-fragment against the 2px
		// transparent border so maps never warp/stretch near edges or at low zoom.
		float u = ((wx - meta.minX) * invSpan * drawRes + (float)BAKE_BORDER_PX) * invBakeRes;
		float v = ((meta.maxY - wy) * invSpan * drawRes + (float)BAKE_BORDER_PX) * invBakeRes;
		return ImVec2(u, v);
	};

	ImVec2 uvCenter = worldToUV(0.0f, 0.0f);

	drawList->PushTextureID(tex);
	drawList->PrimReserve(segs * 3, segs + 1);
	ImDrawIdx baseIdx = (ImDrawIdx)drawList->_VtxCurrentIdx;
	drawList->PrimWriteVtx(ImVec2(cx, cy), uvCenter, tintCol);
	for (int i = 0; i < segs; ++i)
	{
		float ang = (float)i * (2.0f * kPi / (float)segs);
		float sx = cosf(ang) * radius;
		float sy = sinf(ang) * radius;
		drawList->PrimWriteVtx(ImVec2(cx + sx, cy + sy), worldToUV(sx, sy), tintCol);
	}
	for (int i = 0; i < segs; ++i)
	{
		ImDrawIdx i1 = (ImDrawIdx)(baseIdx + 1 + i);
		ImDrawIdx i2 = (ImDrawIdx)(baseIdx + 1 + ((i + 1) % segs));
		drawList->PrimWriteIdx(baseIdx);
		drawList->PrimWriteIdx(i1);
		drawList->PrimWriteIdx(i2);
	}
	drawList->PopTextureID();
}

static void DrawDirectionChevron(ImDrawList* drawList, float cx, float cy, float screenAng, float sz,
                                 ImU32 fillCol, ImU32 outlineCol, float outlineW)
{
	float ca = cosf(screenAng);
	float sa = sinf(screenAng);
	float nx = -sa;
	float ny = ca;

	ImVec2 pts[4] = {
		ImVec2(cx + ca * sz * 1.15f, cy + sa * sz * 1.15f),
		ImVec2(cx - ca * sz * 0.72f + nx * sz * 0.78f, cy - sa * sz * 0.72f + ny * sz * 0.78f),
		ImVec2(cx - ca * sz * 0.30f, cy - sa * sz * 0.30f),
		ImVec2(cx - ca * sz * 0.72f - nx * sz * 0.78f, cy - sa * sz * 0.72f - ny * sz * 0.78f)
	};
	// Concave dart -> 2 triangles
	drawList->AddTriangleFilled(pts[0], pts[1], pts[2], fillCol);
	drawList->AddTriangleFilled(pts[0], pts[2], pts[3], fillCol);
	drawList->AddPolyline(pts, 4, outlineCol, ImDrawFlags_Closed, outlineW);
}

static void SyncRadarModeToServer(int mode, float curTime)
{
	if (!gEngfuncs.pfnClientCmd)
		return;
	if (mode != g_iLastSentRadarMode || (curTime - g_flLastModeSyncTime > 12.0f && mode != 0))
	{
		char cmd[32];
		snprintf(cmd, sizeof(cmd), "mm_radar_mode %d\n", mode);
		gEngfuncs.pfnClientCmd(cmd);
		g_iLastSentRadarMode = mode;
		g_flLastModeSyncTime = curTime;
	}
}

static void ComputeRadarGeometry(float screenW, float screenH, float hudScale, float baseRadius,
                                 float& outCX, float& outCY, float& outR, float& outEffScale)
{
	float effScale = hudScale;
	float maxHScale = screenH / 760.0f;
	if (effScale > maxHScale) effScale = maxHScale;
	if (effScale < 0.70f) effScale = 0.70f;

	float desiredR = baseRadius * effScale;
	float maxRByH = screenH * 0.21f;
	if (desiredR > maxRByH) desiredR = maxRByH;
	if (desiredR < 60.0f) desiredR = 60.0f;

	float marginX = 16.0f * effScale;
	float marginY = 14.0f * effScale;

	// Compute left edge of active top center bar so radar never overlaps it (even at vh_scale=1.39 on 1280x720 / 1600x900)
	float barLeftX = screenW * 0.5f;
	float barBottomY = 0.0f;
	bool dmBar = (vh_dm_topbar && vh_dm_topbar->value > 0.0f);
	bool snowBar = (g_HUDState.snowball.active && (gEngfuncs.GetClientTime() - g_HUDState.snowball.lastUpdateTime < 3.0f));
	if (snowBar)
	{
		float bw = 496.0f * hudScale;
		barLeftX = screenW * 0.5f - bw * 0.5f;
		barBottomY = 106.0f * hudScale;
	}
	else if (dmBar)
	{
		int cnt = 0;
		for (int i = 1; i < MAX_PLAYERS; ++i)
		{
			hud_player_info_t info;
			memset(&info, 0, sizeof(info));
			gEngfuncs.pfnGetPlayerInfo(i, &info);
			if (info.name && info.name[0]) cnt++;
		}
		if (cnt > 10) cnt = 10;
		if (cnt < 2) cnt = 2;
		float bw = (float)cnt * 44.0f * hudScale + (float)(cnt - 1) * 6.0f * hudScale + 44.0f * hudScale;
		barLeftX = screenW * 0.5f - bw * 0.5f - 19.0f * hudScale;
		barBottomY = ((vh_dm_timer && vh_dm_timer->value > 0.0f) ? 111.0f : 82.0f) * hudScale;
	}
	else
	{
		float bw = 760.0f * hudScale;
		barLeftX = screenW * 0.5f - bw * 0.5f;
		barBottomY = 10.0f * hudScale + bw * (177.0f / 1675.0f);
	}

	float gap = 12.0f * effScale;
	float availW = barLeftX - marginX - gap;
	float radR = desiredR;
	if (availW >= desiredR * 1.44f)
	{
		if (radR * 2.0f > availW)
			radR = availW * 0.5f;
	}
	else if (availW >= 120.0f)
	{
		// Slightly narrow fit: clamp cleanly to stay flush in the top-left corner beside top bar
		radR = availW * 0.5f;
	}
	else
	{
		// Extreme scale on small screens (e.g. classic wide top bar at 1280x720 vh_scale=1.39): drop below bar cleanly
		marginY = barBottomY + 10.0f * effScale;
	}

	if (radR < 58.0f) radR = 58.0f;
	outR = radR;
	outCX = marginX + radR;
	outCY = marginY + radR;
	outEffScale = effScale;
}

// =========================================================================
// Main Radar Render Function
// =========================================================================
void ValorantRadar_Draw(ImDrawList* drawList, float screenW, float screenH, float scale, float curTime)
{
	if (!drawList)
		return;
	if (!vh_radar_enable || vh_radar_enable->value <= 0.0f)
	{
		if (g_iLastSentRadarMode > 0)
			SyncRadarModeToServer(0, curTime);
		return;
	}

	EnsureOverviewForCurrentMap();

	cl_entity_t* pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
	if (!pLocal)
		return;

	int radarStyle = vh_radar_style ? (int)(vh_radar_style->value + 0.5f) : 0;
	if (radarStyle < 0) radarStyle = 0;
	if (radarStyle > 1) radarStyle = 1;

	int enemyMode = vh_radar_enemies ? (int)(vh_radar_enemies->value + 0.5f) : 0;
	if (enemyMode < 0) enemyMode = 0;
	if (enemyMode > 2) enemyMode = 2;

	bool bRotate = (!vh_radar_rotate || vh_radar_rotate->value > 0.0f);
	float alpha = vh_radar_alpha ? ClampF(vh_radar_alpha->value, 0.25f, 1.0f) : 0.85f;
	float baseR = vh_radar_size ? ClampF(vh_radar_size->value, 80.0f, 170.0f) : 120.0f;
	float zoom = vh_radar_zoom ? ClampF(vh_radar_zoom->value, 0.5f, 2.5f) : 1.15f;

	// Sync radar mode to server (0=PVS sends zero RADR packets!)
	SyncRadarModeToServer(enemyMode, curTime);

	// Resolve center player (local or spectated target in 1st/chase spec mode)
	int centerIdx = pLocal->index;
	float centerX = pLocal->origin[0];
	float centerY = pLocal->origin[1];
	float centerZ = pLocal->origin[2];
	float viewAngles[3] = { 0 };
	gEngfuncs.GetViewAngles(viewAngles);
	float playerYawDeg = viewAngles[1];

	if (g_HUDState.isSpectating &&
	    (g_HUDState.specMode == OBS_IN_EYE || g_HUDState.specMode == OBS_CHASE_LOCKED) &&
	    g_HUDState.specTarget >= 1 && g_HUDState.specTarget < MAX_PLAYERS)
	{
		cl_entity_t* pSpec = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(g_HUDState.specTarget) : NULL;
		if (pSpec && pSpec->player)
		{
			centerIdx = g_HUDState.specTarget;
			centerX = pSpec->curstate.origin[0];
			centerY = pSpec->curstate.origin[1];
			centerZ = pSpec->curstate.origin[2];
			if (g_HUDState.specMode == OBS_IN_EYE)
				playerYawDeg = pSpec->curstate.angles[1];
		}
	}

	float playerYawRad = playerYawDeg * (kPi / 180.0f);
	float cosY = cosf(playerYawRad);
	float sinY = sinf(playerYawRad);

	// Compute clamped compact corner geometry
	float radCX = 0.0f, radCY = 0.0f, radR = 120.0f, effScale = 1.0f;
	ComputeRadarGeometry(screenW, screenH, scale, baseR, radCX, radCY, radR, effScale);

	// World units covered from center to rim at zoom=1.0
	float halfViewUnits = 1550.0f;
	if (g_CurMeta.valid && g_CurMeta.span > 200.0f)
	{
		halfViewUnits = ClampF(g_CurMeta.span * 0.36f, 950.0f, 2400.0f);
	}
	float pxPerUnit = (radR * zoom) / halfViewUnits;

	auto worldToRadar = [&](float wx, float wy, float& outSX, float& outSY) {
		float dx = wx - centerX;
		float dy = wy - centerY;
		if (bRotate)
		{
			float dotRight = dx * sinY - dy * cosY;
			float dotFwd = dx * cosY + dy * sinY;
			outSX = dotRight * pxPerUnit;
			outSY = -dotFwd * pxPerUnit;
		}
		else
		{
			outSX = dx * pxPerUnit;
			outSY = -dy * pxPerUnit;
		}
	};

	// Determine latest snapshot message number for reliable PVS checks
	int latestMsgNum = pLocal->curstate.messagenum;
	for (int i = 1; i < MAX_PLAYERS; ++i)
	{
		cl_entity_t* pe = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(i) : NULL;
		if (pe && pe->player && pe->curstate.messagenum > latestMsgNum)
			latestMsgNum = pe->curstate.messagenum;
	}

	int centerTeam = ResolvePlayerTeam(centerIdx, gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(centerIdx) : pLocal);
	bool isFFA = ValorantRadar_IsFFA();

	// 1. Soft drop shadow + frosted circular disc background
	int bgA = ClampI((int)(alpha * 175.0f), 30, 225);
	ImU32 colBg = (radarStyle == 1)
		? IM_COL32(12, 17, 26, bgA)
		: IM_COL32(14, 16, 20, bgA);
	drawList->AddCircleFilled(ImVec2(radCX, radCY + 2.0f * effScale), radR + 2.0f * effScale,
	                          IM_COL32(0, 0, 0, ClampI((int)(alpha * 95.0f), 15, 130)), 64);
	drawList->AddCircleFilled(ImVec2(radCX, radCY), radR, colBg, 64);

	// 2. Subtle tactical concentric rings & crosshair underneath map
	ImU32 colGrid = IM_COL32(255, 255, 255, ClampI((int)(alpha * 22.0f), 4, 34));
	drawList->AddCircle(ImVec2(radCX, radCY), radR * 0.38f, colGrid, 48, 1.0f);
	drawList->AddCircle(ImVec2(radCX, radCY), radR * 0.72f, colGrid, 48, 1.0f);
	drawList->AddLine(ImVec2(radCX - radR * 0.96f, radCY), ImVec2(radCX + radR * 0.96f, radCY), colGrid, 1.0f);
	drawList->AddLine(ImVec2(radCX, radCY - radR * 0.96f), ImVec2(radCX, radCY + radR * 0.96f), colGrid, 1.0f);

	// 3. Textured or Tactical BSP overview rendered inside exact circular triangle fan
	GLuint activeTex = (radarStyle == 1) ? g_TexOverviewTac : g_TexOverviewTex;
	if (!activeTex)
		activeTex = (radarStyle == 1) ? g_TexOverviewTex : g_TexOverviewTac;

	if (activeTex && g_CurMeta.valid)
	{
		int mapA = ClampI((int)(alpha * 245.0f), 45, 255);
		DrawTexturedCircleFan(drawList, (ImTextureID)(intptr_t)activeTex,
		                      radCX, radCY, radR - 1.0f,
		                      centerX, centerY, pxPerUnit, playerYawRad, bRotate,
		                      IM_COL32(255, 255, 255, mapA), g_CurMeta);
	}
	else if (InterlockedCompareExchange(&g_lBakeState, 0, 0) == 1)
	{
		// Sleek minimal animated bake indicator on first visit to a new map
		float a0 = fmodf(curTime * 3.8f, 2.0f * kPi);
		drawList->PathArcTo(ImVec2(radCX, radCY), radR * 0.24f, a0, a0 + 1.8f, 24);
		drawList->PathStroke(IM_COL32(235, 242, 255, ClampI((int)(alpha * 165.0f), 40, 210)), 0, 2.0f * effScale);
	}

	// 4. Translucent player view cone (subtle CS2 wedge)
	float coneScreenAng = bRotate ? (-kPi * 0.5f) : (-playerYawRad);
	float coneHalf = 0.58f; // ~33 deg each side
	float coneLen = radR * 0.50f;
	ImVec2 coneTip(radCX, radCY);
	ImVec2 conePts[9];
	conePts[0] = coneTip;
	for (int s = 0; s < 8; ++s)
	{
		float t = (float)s / 7.0f;
		float a = coneScreenAng - coneHalf + t * (coneHalf * 2.0f);
		conePts[s + 1] = ImVec2(radCX + cosf(a) * coneLen, radCY + sinf(a) * coneLen);
	}
	ImU32 colCone = IM_COL32(255, 255, 255, ClampI((int)(alpha * 34.0f), 8, 46));
	for (int s = 1; s < 8; ++s)
		drawList->AddTriangleFilled(conePts[0], conePts[s], conePts[s + 1], colCone);

	// 5. Optional periodic LOS check for CS2 style mode (rate-limited ~12 Hz)
	bool doLosCheck = (enemyMode == 1 && (curTime - g_flLastLosCheckTime >= 0.08f));
	if (doLosCheck)
		g_flLastLosCheckTime = curTime;

	// 6. Draw Player Blips
	float maxBlipR = radR - 7.5f * effScale;
	float edgeBlipR = radR - 3.5f * effScale;
	int blipBaseA = ClampI((int)(alpha * 255.0f), 90, 255);

	int bountyEnt = (g_HUDState.vipBounty.active && (curTime - g_HUDState.vipBounty.lastUpdateTime < 3.5f))
		? g_HUDState.vipBounty.targetEnt : 0;

	for (int i = 1; i < MAX_PLAYERS; ++i)
	{
		if (i == centerIdx)
			continue;

		cl_entity_t* pe = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(i) : NULL;
		bool pvsFresh = (pe && pe->player && pe->curstate.messagenum > 0 &&
		                 pe->curstate.messagenum >= latestMsgNum - 2 &&
		                 pe->curstate.solid != SOLID_NOT &&
		                 pe->curstate.movetype != MOVETYPE_NONE &&
		                 pe->curstate.messagenum > g_Track[i].deadAtMsgNum);

		// Skip dead players unless freshly spawned and networked again (do NOT mutate g_HUDState.players[i].alive here)
		if (g_HUDState.players[i].active && !g_HUDState.players[i].alive)
		{
			bool netFreshCheck = (curTime - g_Track[i].netUpdateTime >= 0.0f && curTime - g_Track[i].netUpdateTime <= 1.2f);
			bool respawnPvs = (g_Track[i].deadAtMsgNum > 0 && pvsFresh &&
			                   pe->curstate.messagenum > g_Track[i].deadAtMsgNum + 2);
			// Server RADR: only lists players where is_user_alive(i) is true, so a fresh packet after death proves respawn outside PVS
			bool respawnNet = (enemyMode > 0 && netFreshCheck && g_Track[i].deadAtTime > 0.0f &&
			                   g_Track[i].netUpdateTime > g_Track[i].deadAtTime + 0.35f);
			if (!respawnPvs && !respawnNet)
				continue;
		}

		int targetTeam = ResolvePlayerTeam(i, pe);
		if (targetTeam == 3) // Spectator
			continue;

		bool isBounty = (bountyEnt > 0 && i == bountyEnt);
		bool isTeammate = (!isFFA && !isBounty && centerTeam != 0 && targetTeam != 0 && targetTeam == centerTeam);

		// Determine best position & source validity
		RadarPlayerTrack& t = g_Track[i];
		bool netFresh = (curTime - t.netUpdateTime >= 0.0f && curTime - t.netUpdateTime <= 1.2f);
		bool msgFresh = (!isFFA && isTeammate && curTime - t.msgUpdateTime >= 0.0f && curTime - t.msgUpdateTime <= 3.0f);
		bool fireFresh = (curTime - t.lastFireTime >= 0.0f && curTime - t.lastFireTime <= 2.2f);

		// Muzzleflash in PVS counts as gunfire too (works without server plugin)
		if (pvsFresh && (pe->curstate.effects & EF_MUZZLEFLASH))
		{
			t.lastFireTime = curTime;
			t.lastFireX = pe->curstate.origin[0];
			t.lastFireY = pe->curstate.origin[1];
			fireFresh = true;
		}

		bool hasPos = false;
		float bx = 0.0f, by = 0.0f;
		float visibilityAlpha = 1.0f;
		bool showFiringRing = false;

		if (isTeammate)
		{
			if (pvsFresh) { bx = pe->curstate.origin[0]; by = pe->curstate.origin[1]; hasPos = true; }
			else if (netFresh) { bx = t.netX; by = t.netY; hasPos = true; }
			else if (msgFresh) { bx = t.msgX; by = t.msgY; hasPos = true; }
		}
		else
		{
			// Enemy player
			if (enemyMode == 0)
			{
				// MODE 0: PVS ONLY (DEFAULT)
				if (pvsFresh)
				{
					bx = pe->curstate.origin[0];
					by = pe->curstate.origin[1];
					hasPos = true;
					showFiringRing = fireFresh && (curTime - t.lastFireTime < 0.65f);
				}
			}
			else if (enemyMode == 1)
			{
				// MODE 1: CS2 STYLE (Firing / LOS / Close / Kill-Pulse / VIP Bounty)
				bool pulseActive = (g_flKillPulseUntil > curTime) || isBounty;
				if (pvsFresh)
				{
					float ex = pe->curstate.origin[0];
					float ey = pe->curstate.origin[1];
					float ez = pe->curstate.origin[2];
					float dx = ex - centerX;
					float dy = ey - centerY;
					float dist2D = sqrtf(dx * dx + dy * dy);

					if (dist2D <= 430.0f || pulseActive)
					{
						t.lastSpotTime = curTime;
						t.lastSpotX = ex;
						t.lastSpotY = ey;
					}
					else if (doLosCheck && dist2D > 1.0f && gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_PlayerTrace)
					{
						float dot = (dx * cosY + dy * sinY) / dist2D;
						if (dot >= 0.45f) // ~63 deg half-cone
						{
							float start[3] = { centerX, centerY, centerZ + 18.0f };
							float end[3]   = { ex, ey, ez + 18.0f };
							pmtrace_t tr;
							memset(&tr, 0, sizeof(tr));
							if (gEngfuncs.pEventAPI->EV_PushPMStates)
								gEngfuncs.pEventAPI->EV_PushPMStates();
							if (gEngfuncs.pEventAPI->EV_SetSolidPlayers)
								gEngfuncs.pEventAPI->EV_SetSolidPlayers(centerIdx - 1);
							if (gEngfuncs.pEventAPI->EV_SetTraceHull)
								gEngfuncs.pEventAPI->EV_SetTraceHull(2);
							gEngfuncs.pEventAPI->EV_PlayerTrace(start, end, PM_WORLD_ONLY, -1, &tr);
							if (gEngfuncs.pEventAPI->EV_PopPMStates)
								gEngfuncs.pEventAPI->EV_PopPMStates();
							if (!tr.startsolid && !tr.allsolid && tr.fraction >= 0.96f)
							{
								t.lastSpotTime = curTime;
								t.lastSpotX = ex;
								t.lastSpotY = ey;
							}
						}
					}
				}

				if (pulseActive && (pvsFresh || netFresh))
				{
					bx = pvsFresh ? pe->curstate.origin[0] : t.netX;
					by = pvsFresh ? pe->curstate.origin[1] : t.netY;
					hasPos = true;
					visibilityAlpha = 1.0f;
				}
				else if (fireFresh)
				{
					float age = curTime - t.lastFireTime;
					bx = (pvsFresh && age < 0.35f) ? pe->curstate.origin[0] : t.lastFireX;
					by = (pvsFresh && age < 0.35f) ? pe->curstate.origin[1] : t.lastFireY;
					hasPos = true;
					visibilityAlpha = ClampF(1.0f - (age / 2.2f), 0.0f, 1.0f);
					showFiringRing = (age < 0.85f);
				}
				else if (curTime - t.lastSpotTime >= 0.0f && curTime - t.lastSpotTime <= 2.3f)
				{
					float age = curTime - t.lastSpotTime;
					bx = (pvsFresh && age < 0.3f) ? pe->curstate.origin[0] : t.lastSpotX;
					by = (pvsFresh && age < 0.3f) ? pe->curstate.origin[1] : t.lastSpotY;
					hasPos = true;
					visibilityAlpha = ClampF(1.0f - (age / 2.3f), 0.0f, 1.0f);
				}
			}
			else
			{
				// MODE 2: ALL ENEMIES (Server RADR packet across whole map, PVS fallback)
				if (netFresh)
				{
					bx = t.netX;
					by = t.netY;
					hasPos = true;
					showFiringRing = fireFresh && (curTime - t.lastFireTime < 0.65f);
				}
				else if (pvsFresh)
				{
					bx = pe->curstate.origin[0];
					by = pe->curstate.origin[1];
					hasPos = true;
					showFiringRing = fireFresh && (curTime - t.lastFireTime < 0.65f);
				}
			}
		}

		if (!hasPos || visibilityAlpha <= 0.04f)
			continue;

		float sx = 0.0f, sy = 0.0f;
		worldToRadar(bx, by, sx, sy);
		float distPx = sqrtf(sx * sx + sy * sy);
		bool clamped = false;
		if (distPx > maxBlipR)
		{
			// Clamp teammates, bounty target, and active mode-2/firing enemies to rim cleanly
			if (isTeammate || isBounty || showFiringRing || enemyMode == 2)
			{
				float inv = maxBlipR / distPx;
				sx *= inv;
				sy *= inv;
				clamped = true;
			}
			else
			{
				continue;
			}
		}

		float px = radCX + sx;
		float py = radCY + sy;
		int finalA = ClampI((int)((float)blipBaseA * visibilityAlpha), 20, 255);

		if (isTeammate)
		{
			ImU32 colTeam = (targetTeam == 2)
				? IM_COL32(78, 196, 255, finalA)   // CT cool sky-blue
				: IM_COL32(74, 222, 168, finalA);  // T mint-teal (still clearly distinct from red enemies)
			ImU32 colDark = IM_COL32(10, 14, 20, ClampI(finalA, 40, 235));
			float br = (clamped ? 3.8f : 4.5f) * effScale;

			drawList->AddCircleFilled(ImVec2(px, py), br + 1.1f * effScale, colDark, 16);
			drawList->AddCircleFilled(ImVec2(px, py), br, colTeam, 16);

			if (g_HUDState.players[i].hasC4)
			{
				drawList->AddCircle(ImVec2(px, py), br + 2.4f * effScale, IM_COL32(255, 205, 65, finalA), 16, 1.5f * effScale);
			}
			else if (clamped)
			{
				float ang = atan2f(sy, sx);
				DrawDirectionChevron(drawList, radCX + cosf(ang) * edgeBlipR, radCY + sinf(ang) * edgeBlipR,
				                     ang, 3.6f * effScale, colTeam, colDark, 1.0f);
			}
		}
		else if (isBounty)
		{
			float pulse = 0.5f + 0.5f * sinf(curTime * 8.0f);
			ImU32 colGold = IM_COL32(255, 215, 0, finalA);
			ImU32 colDark = IM_COL32(20, 14, 6, finalA);
			float br = 5.4f * effScale;
			drawList->AddCircle(ImVec2(px, py), br + (2.0f + pulse * 5.0f) * effScale,
			                    IM_COL32(255, 215, 0, ClampI((int)(finalA * (0.75f - 0.5f * pulse)), 25, 200)),
			                    24, 1.6f * effScale);
			drawList->AddCircleFilled(ImVec2(px, py), br + 1.0f * effScale, colDark, 16);
			drawList->AddCircleFilled(ImVec2(px, py), br, colGold, 16);
			drawList->AddCircleFilled(ImVec2(px, py), br * 0.4f, IM_COL32(255, 255, 255, finalA), 12);
		}
		else
		{
			// Enemy: crisp vivid coral-red diamond/dot + optional firing pulse ring
			ImU32 colEnemy = IM_COL32(255, 68, 86, finalA);
			ImU32 colDark = IM_COL32(18, 8, 12, ClampI(finalA, 40, 240));
			float br = (clamped ? 4.2f : 4.8f) * effScale;

			if (showFiringRing)
			{
				float fAge = curTime - t.lastFireTime;
				float pT = ClampF(fAge / 0.85f, 0.0f, 1.0f);
				float ringR = br + (1.8f + pT * 8.5f) * effScale;
				int ringA = ClampI((int)((1.0f - pT) * (float)finalA), 0, 220);
				drawList->AddCircle(ImVec2(px, py), ringR, IM_COL32(255, 110, 95, ringA), 20, 1.5f * effScale);
			}

			ImVec2 diamond[4] = {
				ImVec2(px, py - br * 1.15f),
				ImVec2(px + br * 1.05f, py),
				ImVec2(px, py + br * 1.15f),
				ImVec2(px - br * 1.05f, py)
			};
			drawList->AddConvexPolyFilled(diamond, 4, colEnemy);
			drawList->AddPolyline(diamond, 4, colDark, ImDrawFlags_Closed, 1.25f * effScale);

			if (clamped)
			{
				float ang = atan2f(sy, sx);
				DrawDirectionChevron(drawList, radCX + cosf(ang) * edgeBlipR, radCY + sinf(ang) * edgeBlipR,
				                     ang, 3.8f * effScale, colEnemy, colDark, 1.0f);
			}
		}
	}

	// 7. Local / spectated player chevron in the center
	float arrowAng = bRotate ? (-kPi * 0.5f) : (-playerYawRad);
	DrawDirectionChevron(drawList, radCX, radCY, arrowAng, 6.2f * effScale,
	                     IM_COL32(255, 255, 255, ClampI((int)(alpha * 255.0f), 140, 255)),
	                     IM_COL32(10, 14, 20, ClampI((int)(alpha * 245.0f), 110, 245)),
	                     1.35f * effScale);

	// 8. Crisp outer rim & subtle North indicator on rim
	ImU32 colRimOuter = IM_COL32(0, 0, 0, ClampI((int)(alpha * 135.0f), 30, 170));
	ImU32 colRim = (radarStyle == 1)
		? IM_COL32(148, 172, 204, ClampI((int)(alpha * 195.0f), 50, 225))
		: IM_COL32(226, 232, 242, ClampI((int)(alpha * 165.0f), 45, 205));
	drawList->AddCircle(ImVec2(radCX, radCY), radR + 0.8f * effScale, colRimOuter, 64, 2.2f * effScale);
	drawList->AddCircle(ImVec2(radCX, radCY), radR, colRim, 64, 1.3f * effScale);

	// North marker 'N' orbiting rim (top when fixed North-up)
	ImFont* fSmall = g_pFontSmall ? g_pFontSmall : g_pFontTiny;
	float northScreenAng = bRotate ? (-kPi * 0.5f - (kPi * 0.5f - playerYawRad)) : (-kPi * 0.5f);
	float nx = radCX + cosf(northScreenAng) * (radR - 9.0f * effScale);
	float ny = radCY + sinf(northScreenAng) * (radR - 9.0f * effScale);
	if (fSmall)
	{
		float nFontSz = fSmall->FontSize * 0.72f;
		ImVec2 nSz = fSmall->CalcTextSizeA(nFontSz, FLT_MAX, 0.0f, "N");
		drawList->AddCircleFilled(ImVec2(nx, ny), 6.2f * effScale,
		                          IM_COL32(12, 16, 24, ClampI((int)(alpha * 195.0f), 55, 215)), 16);
		drawList->AddText(fSmall, nFontSz, ImVec2(nx - nSz.x * 0.5f, ny - nSz.y * 0.5f),
		                  IM_COL32(255, 218, 118, ClampI((int)(alpha * 255.0f), 110, 255)), "N");
	}

	// 9. Clean subtle label underneath radar (matching Reference 2 "A Long" placement)
	const char* labelText = NULL;
	char labelBuf[72] = { 0 };
	if (g_HUDState.snowball.active && g_HUDState.snowball.hillEnabled &&
	    g_HUDState.snowball.zoneName[0] && (curTime - g_HUDState.snowball.lastUpdateTime < 3.0f))
	{
		labelText = g_HUDState.snowball.zoneName;
	}
	else if (g_HUDState.retake.active && (curTime - g_HUDState.retake.lastUpdateTime < 3.5f))
	{
		snprintf(labelBuf, sizeof(labelBuf), "SITE %s", g_HUDState.retake.site[0] ? g_HUDState.retake.site : "A");
		labelText = labelBuf;
	}
	else if (g_szCurMapName[0])
	{
		snprintf(labelBuf, sizeof(labelBuf), "%s%s", g_szCurMapName, isFFA ? "  ·  FFA" : "");
		labelText = labelBuf;
	}

	if (labelText && labelText[0] && fSmall)
	{
		float lSzPx = fSmall->FontSize * 0.88f;
		ImVec2 tSz = fSmall->CalcTextSizeA(lSzPx, FLT_MAX, 0.0f, labelText);
		float lx = radCX - tSz.x * 0.5f;
		float ly = radCY + radR + 5.0f * effScale;
		if (lx < 8.0f * effScale) lx = 8.0f * effScale;
		int tA = ClampI((int)(alpha * 245.0f), 100, 255);
		drawList->AddText(fSmall, lSzPx, ImVec2(lx + 1.0f, ly + 1.0f), IM_COL32(0, 0, 0, ClampI((int)(alpha * 195.0f), 60, 215)), labelText);
		drawList->AddText(fSmall, lSzPx, ImVec2(lx, ly), IM_COL32(244, 247, 252, tA), labelText);
	}
}
