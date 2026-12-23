#include "player_preview.h"
#include "master_theme.h"
#include "master_widgets.h"
#include "master_menu.h"
#include "plugins.h"

#include <metahook.h>
#include <cdll_export.h>
#include <cvardef.h>
#include <windows.h>
#include <commdlg.h>
#include <objbase.h>
#include <GL/gl.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

typedef float vec3_t[3];
typedef unsigned char byte;
#include "HLSDK/engine/studio.h"

#ifndef GL_COMBINE
#define GL_COMBINE 0x8570
#endif
#ifndef GL_COMBINE_RGB
#define GL_COMBINE_RGB 0x8571
#endif
#ifndef GL_COMBINE_ALPHA
#define GL_COMBINE_ALPHA 0x8572
#endif
#ifndef GL_SOURCE0_RGB
#define GL_SOURCE0_RGB 0x8580
#endif
#ifndef GL_SOURCE0_ALPHA
#define GL_SOURCE0_ALPHA 0x8588
#endif
#ifndef GL_OPERAND0_RGB
#define GL_OPERAND0_RGB 0x8590
#endif
#ifndef GL_OPERAND0_ALPHA
#define GL_OPERAND0_ALPHA 0x8598
#endif
#ifndef GL_CONSTANT
#define GL_CONSTANT 0x8576
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_LINE_SMOOTH
#define GL_LINE_SMOOTH 0x0B20
#endif
#ifndef GL_LINE_SMOOTH_HINT
#define GL_LINE_SMOOTH_HINT 0x0C52
#endif

// -----------------------------------------------------------------------------
// Safe CVar Accessors
// -----------------------------------------------------------------------------
static float PreviewGetCVarFloat(const char* name, float defVal = 0.0f)
{
	if (gEngfuncs.pfnGetCvarPointer)
	{
		cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
		if (cv) return cv->value;
	}
	return defVal;
}

static bool PreviewGetCVarBool(const char* name, bool defVal = false)
{
	if (gEngfuncs.pfnGetCvarPointer)
	{
		cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
		if (cv)
		{
			if (cv->value <= 0.0f) return false;
			if (cv->string && (cv->string[0] == '0' || stricmp(cv->string, "false") == 0 || stricmp(cv->string, "off") == 0)) return false;
			return true;
		}
	}
	return defVal;
}

static int PreviewGetCVarInt(const char* name, int defVal = 0)
{
	return (int)PreviewGetCVarFloat(name, (float)defVal);
}

static void PreviewGetCVarColor(const char* name, int &r, int &g, int &b, int defR, int defG, int defB)
{
	r = defR; g = defG; b = defB;
	if (gEngfuncs.pfnGetCvarPointer)
	{
		cvar_t* cv = gEngfuncs.pfnGetCvarPointer(name);
		if (cv && cv->string && cv->string[0])
		{
			int cr, cg, cb;
			if (sscanf(cv->string, "%d %d %d", &cr, &cg, &cb) == 3)
			{
				r = cr; g = cg; b = cb;
			}
		}
	}
}

// -----------------------------------------------------------------------------
// Bone Mapping Definitions & Resolvers
// -----------------------------------------------------------------------------
struct PlayerBoneMapping
{
	int pelvis;
	int spine;
	int spine3;
	int neck;
	int head;
	int l_shoulder;
	int l_upperarm;
	int l_forearm;
	int l_hand;
	int r_shoulder;
	int r_upperarm;
	int r_forearm;
	int r_hand;
	int l_thigh;
	int l_calf;
	int l_foot;
	int r_thigh;
	int r_calf;
	int r_foot;
};

static bool StrContainsCaseInsensitive(const char* haystack, const char* needle)
{
	if (!haystack || !needle) return false;
	for (const char* h = haystack; *h; h++)
	{
		const char* h_sub = h;
		const char* n_sub = needle;
		while (*h_sub && *n_sub && (tolower((unsigned char)*h_sub) == tolower((unsigned char)*n_sub)))
		{
			h_sub++;
			n_sub++;
		}
		if (!*n_sub) return true;
	}
	return false;
}

static bool MatchSide(const char* name, char side)
{
	if (!name) return false;
	if (side == 'l')
	{
		return StrContainsCaseInsensitive(name, " l ") ||
		       StrContainsCaseInsensitive(name, " l_") ||
		       StrContainsCaseInsensitive(name, "_l_") ||
		       StrContainsCaseInsensitive(name, ".l.") ||
		       StrContainsCaseInsensitive(name, "left") ||
		       StrContainsCaseInsensitive(name, "l upper") ||
		       StrContainsCaseInsensitive(name, "l fore") ||
		       StrContainsCaseInsensitive(name, "l hand") ||
		       StrContainsCaseInsensitive(name, "l thigh") ||
		       StrContainsCaseInsensitive(name, "l calf") ||
		       StrContainsCaseInsensitive(name, "l foot") ||
		       StrContainsCaseInsensitive(name, "l clavicle");
	}
	else
	{
		return StrContainsCaseInsensitive(name, " r ") ||
		       StrContainsCaseInsensitive(name, " r_") ||
		       StrContainsCaseInsensitive(name, "_r_") ||
		       StrContainsCaseInsensitive(name, ".r.") ||
		       StrContainsCaseInsensitive(name, "right") ||
		       StrContainsCaseInsensitive(name, "r upper") ||
		       StrContainsCaseInsensitive(name, "r fore") ||
		       StrContainsCaseInsensitive(name, "r hand") ||
		       StrContainsCaseInsensitive(name, "r thigh") ||
		       StrContainsCaseInsensitive(name, "r calf") ||
		       StrContainsCaseInsensitive(name, "r foot") ||
		       StrContainsCaseInsensitive(name, "r clavicle");
	}
}

static bool IsHelperBone(const char* name)
{
	if (!name) return true;
	return StrContainsCaseInsensitive(name, "sub") ||
	       StrContainsCaseInsensitive(name, "twist") ||
	       StrContainsCaseInsensitive(name, "outside") ||
	       StrContainsCaseInsensitive(name, "inside") ||
	       StrContainsCaseInsensitive(name, "finger") ||
	       StrContainsCaseInsensitive(name, "toe") ||
	       StrContainsCaseInsensitive(name, "wrist") ||
	       StrContainsCaseInsensitive(name, "ankle") ||
	       StrContainsCaseInsensitive(name, "knuckle") ||
	       StrContainsCaseInsensitive(name, "butt") ||
	       StrContainsCaseInsensitive(name, "cloth") ||
	       StrContainsCaseInsensitive(name, "hair") ||
	       StrContainsCaseInsensitive(name, "weapon") ||
	       StrContainsCaseInsensitive(name, "shield") ||
	       StrContainsCaseInsensitive(name, "bomb") ||
	       StrContainsCaseInsensitive(name, "smooth") ||
	       StrContainsCaseInsensitive(name, "object");
}

static void SpecXRay_ResolveModelBones(studiohdr_t* hdr, PlayerBoneMapping& map)
{
	map.pelvis = -1; map.spine = -1; map.spine3 = -1; map.neck = -1; map.head = -1;
	map.l_shoulder = -1; map.l_upperarm = -1; map.l_forearm = -1; map.l_hand = -1;
	map.r_shoulder = -1; map.r_upperarm = -1; map.r_forearm = -1; map.r_hand = -1;
	map.l_thigh = -1; map.l_calf = -1; map.l_foot = -1;
	map.r_thigh = -1; map.r_calf = -1; map.r_foot = -1;

	if (!hdr || hdr->numbones <= 0 || hdr->boneindex <= 0)
		return;

	mstudiobone_t* pbones = (mstudiobone_t*)((byte*)hdr + hdr->boneindex);
	int nBones = hdr->numbones;
	if (nBones > 128) nBones = 128;

	// Pass 1: Direct name matching ignoring helper/twist bones
	for (int b = 0; b < nBones; b++)
	{
		const char* nm = pbones[b].name;
		if (IsHelperBone(nm))
			continue;

		if (map.pelvis == -1 && StrContainsCaseInsensitive(nm, "pelvis")) map.pelvis = b;
		if (map.head == -1 && StrContainsCaseInsensitive(nm, "head")) map.head = b;
		if (map.neck == -1 && StrContainsCaseInsensitive(nm, "neck")) map.neck = b;
		if (StrContainsCaseInsensitive(nm, "spine3") || StrContainsCaseInsensitive(nm, "spine2")) map.spine3 = b;
		if (map.spine == -1 && (StrContainsCaseInsensitive(nm, "spine1") || StrContainsCaseInsensitive(nm, "spine"))) map.spine = b;

		// Left side
		if (MatchSide(nm, 'l'))
		{
			if (map.l_hand == -1 && StrContainsCaseInsensitive(nm, "hand")) map.l_hand = b;
			else if (map.l_forearm == -1 && StrContainsCaseInsensitive(nm, "forearm")) map.l_forearm = b;
			else if (map.l_upperarm == -1 && StrContainsCaseInsensitive(nm, "upperarm")) map.l_upperarm = b;
			else if (map.l_shoulder == -1 && (StrContainsCaseInsensitive(nm, "clavicle") || StrContainsCaseInsensitive(nm, "shoulder"))) map.l_shoulder = b;
			else if (map.l_foot == -1 && StrContainsCaseInsensitive(nm, "foot")) map.l_foot = b;
			else if (map.l_calf == -1 && StrContainsCaseInsensitive(nm, "calf")) map.l_calf = b;
			else if (map.l_thigh == -1 && StrContainsCaseInsensitive(nm, "thigh")) map.l_thigh = b;
		}

		// Right side
		if (MatchSide(nm, 'r'))
		{
			if (map.r_hand == -1 && StrContainsCaseInsensitive(nm, "hand")) map.r_hand = b;
			else if (map.r_forearm == -1 && StrContainsCaseInsensitive(nm, "forearm")) map.r_forearm = b;
			else if (map.r_upperarm == -1 && StrContainsCaseInsensitive(nm, "upperarm")) map.r_upperarm = b;
			else if (map.r_shoulder == -1 && (StrContainsCaseInsensitive(nm, "clavicle") || StrContainsCaseInsensitive(nm, "shoulder"))) map.r_shoulder = b;
			else if (map.r_foot == -1 && StrContainsCaseInsensitive(nm, "foot")) map.r_foot = b;
			else if (map.r_calf == -1 && StrContainsCaseInsensitive(nm, "calf")) map.r_calf = b;
			else if (map.r_thigh == -1 && StrContainsCaseInsensitive(nm, "thigh")) map.r_thigh = b;
		}
	}

	// Pass 2: Parent tree hierarchy completion for missing joints
	if (map.neck == -1 && map.head != -1 && pbones[map.head].parent >= 0)
		map.neck = pbones[map.head].parent;
	if (map.spine3 == -1 && map.neck != -1 && pbones[map.neck].parent >= 0)
		map.spine3 = pbones[map.neck].parent;
	if (map.pelvis == -1)
		map.pelvis = (nBones > 1) ? 1 : 0;

	// Left arm parent chain: Hand -> Forearm -> UpperArm -> Clavicle
	if (map.l_hand != -1)
	{
		if (map.l_forearm == -1 && pbones[map.l_hand].parent >= 0)
			map.l_forearm = pbones[map.l_hand].parent;
		if (map.l_forearm != -1 && map.l_upperarm == -1 && pbones[map.l_forearm].parent >= 0)
			map.l_upperarm = pbones[map.l_forearm].parent;
		if (map.l_upperarm != -1 && map.l_shoulder == -1 && pbones[map.l_upperarm].parent >= 0)
			map.l_shoulder = pbones[map.l_upperarm].parent;
	}

	// Right arm parent chain: Hand -> Forearm -> UpperArm -> Clavicle
	if (map.r_hand != -1)
	{
		if (map.r_forearm == -1 && pbones[map.r_hand].parent >= 0)
			map.r_forearm = pbones[map.r_hand].parent;
		if (map.r_forearm != -1 && map.r_upperarm == -1 && pbones[map.r_forearm].parent >= 0)
			map.r_upperarm = pbones[map.r_forearm].parent;
		if (map.r_upperarm != -1 && map.r_shoulder == -1 && pbones[map.r_upperarm].parent >= 0)
			map.r_shoulder = pbones[map.r_upperarm].parent;
	}

	// Left leg parent chain: Foot -> Calf -> Thigh
	if (map.l_foot != -1)
	{
		if (map.l_calf == -1 && pbones[map.l_foot].parent >= 0)
			map.l_calf = pbones[map.l_foot].parent;
		if (map.l_calf != -1 && map.l_thigh == -1 && pbones[map.l_calf].parent >= 0)
			map.l_thigh = pbones[map.l_calf].parent;
	}

	// Right leg parent chain: Foot -> Calf -> Thigh
	if (map.r_foot != -1)
	{
		if (map.r_calf == -1 && pbones[map.r_foot].parent >= 0)
			map.r_calf = pbones[map.r_foot].parent;
		if (map.r_calf != -1 && map.r_thigh == -1 && pbones[map.r_calf].parent >= 0)
			map.r_thigh = pbones[map.r_calf].parent;
	}
}

// -----------------------------------------------------------------------------
// 3D GoldSrc Studio Model Loader & Preview Data Structures
// -----------------------------------------------------------------------------
struct PreviewStudioModel
{
	bool valid;
	char filePath[MAX_PATH];
	unsigned char* fileData;
	size_t fileSize;
	studiohdr_t* pHdr;
	GLuint* glTexIds;
	int* texWidths;
	int* texHeights;
	int numTextures;
	float bonematrix[128][3][4];
	PlayerBoneMapping boneMap;
	bool hasBones;

	PreviewStudioModel()
	{
		valid = false;
		filePath[0] = '\0';
		fileData = NULL;
		fileSize = 0;
		pHdr = NULL;
		glTexIds = NULL;
		texWidths = NULL;
		texHeights = NULL;
		numTextures = 0;
		memset(bonematrix, 0, sizeof(bonematrix));
		memset(&boneMap, 0, sizeof(boneMap));
		hasBones = false;
	}

	void Cleanup()
	{
		if (glTexIds)
		{
			for (int t = 0; t < numTextures; t++)
			{
				if (glTexIds[t])
				{
					glDeleteTextures(1, &glTexIds[t]);
					glTexIds[t] = 0;
				}
			}
			free(glTexIds);
			glTexIds = NULL;
		}
		if (texWidths)
		{
			free(texWidths);
			texWidths = NULL;
		}
		if (texHeights)
		{
			free(texHeights);
			texHeights = NULL;
		}
		if (fileData)
		{
			free(fileData);
			fileData = NULL;
		}
		valid = false;
		pHdr = NULL;
		numTextures = 0;
		filePath[0] = '\0';
		hasBones = false;
	}

	bool Load(const char* path)
	{
		if (!path || !path[0])
			return false;

		if (valid && strcmp(filePath, path) == 0)
			return true;

		Cleanup();

		FILE* f = fopen(path, "rb");
		if (!f && strncmp(path, "cstrike/", 8) != 0)
		{
			char csPath[MAX_PATH];
			snprintf(csPath, sizeof(csPath), "cstrike/%s", path);
			f = fopen(csPath, "rb");
		}
		if (!f)
			return false;

		fseek(f, 0, SEEK_END);
		long sz = ftell(f);
		fseek(f, 0, SEEK_SET);

		if (sz < (long)sizeof(studiohdr_t))
		{
			fclose(f);
			return false;
		}

		fileData = (unsigned char*)malloc(sz);
		if (!fileData)
		{
			fclose(f);
			return false;
		}

		if (fread(fileData, 1, sz, f) != (size_t)sz)
		{
			fclose(f);
			Cleanup();
			return false;
		}
		fclose(f);

		fileSize = (size_t)sz;
		pHdr = (studiohdr_t*)fileData;

		// Verify IDST magic and version 10
		if (pHdr->id != (('T' << 24) + ('S' << 16) + ('D' << 8) + 'I') || pHdr->version != 10)
		{
			Cleanup();
			return false;
		}

		strncpy(filePath, path, sizeof(filePath) - 1);
		filePath[sizeof(filePath) - 1] = '\0';

		// Upload 8-bit indexed textures to OpenGL RGBA textures
		numTextures = pHdr->numtextures;
		const mstudiotexture_t* pTextures = NULL;
		const unsigned char* texData = fileData;
		size_t texDataSize = fileSize;
		unsigned char* tFileData = NULL;

		// If numtextures == 0, GoldSrc models store textures in an external <model>T.mdl file (e.g. sas.mdl -> sasT.mdl)
		if (numTextures == 0 && pHdr->textureindex == 0)
		{
			char tPath[MAX_PATH];
			strncpy(tPath, path, sizeof(tPath) - 1);
			tPath[sizeof(tPath) - 1] = '\0';
			size_t pathLen = strlen(tPath);
			if (pathLen > 4 && (stricmp(tPath + pathLen - 4, ".mdl") == 0))
			{
				tPath[pathLen - 4] = 'T';
				tPath[pathLen - 3] = '.';
				tPath[pathLen - 2] = 'm';
				tPath[pathLen - 1] = 'd';
				tPath[pathLen] = 'l';
				tPath[pathLen + 1] = '\0';

				FILE* ft = fopen(tPath, "rb");
				if (!ft)
				{
					tPath[pathLen - 4] = 't';
					ft = fopen(tPath, "rb");
				}
				if (ft)
				{
					fseek(ft, 0, SEEK_END);
					long tSz = ftell(ft);
					fseek(ft, 0, SEEK_SET);
					if (tSz >= (long)sizeof(studiohdr_t))
					{
						tFileData = (unsigned char*)malloc(tSz);
						if (tFileData && fread(tFileData, 1, tSz, ft) == (size_t)tSz)
						{
							studiohdr_t* tHdr = (studiohdr_t*)tFileData;
							if (tHdr->id == (('T' << 24) + ('S' << 16) + ('D' << 8) + 'I') && tHdr->version == 10)
							{
								if (tHdr->numtextures > 0 && tHdr->textureindex > 0)
								{
									numTextures = tHdr->numtextures;
									pTextures = (const mstudiotexture_t*)(tFileData + tHdr->textureindex);
									texData = tFileData;
									texDataSize = (size_t)tSz;
								}
							}
						}
					}
					fclose(ft);
				}
			}
		}
		else if (numTextures > 0 && pHdr->textureindex > 0)
		{
			pTextures = (const mstudiotexture_t*)(fileData + pHdr->textureindex);
		}

		if (numTextures > 0 && pTextures != NULL)
		{
			glTexIds = (GLuint*)calloc(numTextures, sizeof(GLuint));
			texWidths = (int*)calloc(numTextures, sizeof(int));
			texHeights = (int*)calloc(numTextures, sizeof(int));

			for (int t = 0; t < numTextures; t++)
			{
				int w = pTextures[t].width;
				int h = pTextures[t].height;
				int offset = pTextures[t].index;
				texWidths[t] = w;
				texHeights[t] = h;

				if (w <= 0 || h <= 0 || offset <= 0 || (size_t)(offset + w * h + 768) > texDataSize)
					continue;

				const unsigned char* pixels = texData + offset;
				const unsigned char* pal = pixels + (w * h);

				unsigned char* rgba = (unsigned char*)malloc(w * h * 4);
				if (!rgba) continue;

				for (int p = 0; p < w * h; p++)
				{
					unsigned char idx = pixels[p];
					rgba[p * 4 + 0] = pal[idx * 3 + 0];
					rgba[p * 4 + 1] = pal[idx * 3 + 1];
					rgba[p * 4 + 2] = pal[idx * 3 + 2];
					rgba[p * 4 + 3] = (idx == 255 && (pTextures[t].flags & 1)) ? 0 : 255;
				}

				glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
				glGenTextures(1, &glTexIds[t]);
				glBindTexture(GL_TEXTURE_2D, glTexIds[t]);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
				glBindTexture(GL_TEXTURE_2D, 0);
				glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

				free(rgba);
			}
		}

		if (tFileData)
		{
			free(tFileData);
			tFileData = NULL;
		}

		SpecXRay_ResolveModelBones(pHdr, boneMap);
		valid = true;
		return true;
	}
};

static PreviewStudioModel g_PreviewPlayerModel;
static PreviewStudioModel g_PreviewWeaponModel;

float g_flPreviewYaw = 145.0f;
float g_flPreviewCamDist = 125.0f;
int   g_iPreviewTeam = 1; // 1 = T, 2 = CT
int   g_iPreviewModelChoice = 0; // 0 = Auto by team, 1..10 = CS models, 11 = Custom
int   g_iPreviewAnimMode = 0; // 0 = Idle, 1 = Walk, 2 = Run
int   g_iPreviewBgType = 0; // 0 = Dark Slate, 1 = Dust II, 2 = Mirage, 3 = Checkerboard
char  g_szCustomModelPath[MAX_PATH] = "";
static bool  s_bPreviewCanvasHovered = false;

// -----------------------------------------------------------------------------
// Math & Bone Animation Evaluation
// -----------------------------------------------------------------------------
static inline float GetAnimVal(const unsigned char* data, size_t fileSize, int panim_off, int dof, int frame, float base_val, float scale_val)
{
	if (panim_off <= 0 || (size_t)(panim_off + dof * 2 + 2) > fileSize)
		return base_val;

	unsigned short offset = *(const unsigned short*)(data + panim_off + dof * 2);
	if (offset == 0)
		return base_val;

	int v_off = panim_off + offset;
	int k = frame;
	while (v_off >= 0 && (size_t)(v_off + 2) <= fileSize)
	{
		unsigned char valid = data[v_off + 0];
		unsigned char total = data[v_off + 1];
		if (total == 0)
			return base_val;

		if (k < total)
		{
			short sh = 0;
			int sampleIdx = (k < valid) ? (k + 1) : valid;
			if ((size_t)(v_off + (sampleIdx + 1) * 2) <= fileSize)
			{
				sh = *(const short*)(data + v_off + sampleIdx * 2);
			}
			return base_val + (float)sh * scale_val;
		}

		k -= total;
		v_off += (valid + 1) * 2;
	}
	return base_val;
}

static inline void AngleQuaternion(const float angles[3], float q[4])
{
	float sy = sinf(angles[2] * 0.5f); float cy = cosf(angles[2] * 0.5f);
	float sp = sinf(angles[1] * 0.5f); float cp = cosf(angles[1] * 0.5f);
	float sr = sinf(angles[0] * 0.5f); float cr = cosf(angles[0] * 0.5f);

	q[0] = sr * cp * cy - cr * sp * sy;
	q[1] = cr * sp * cy + sr * cp * sy;
	q[2] = cr * cp * sy - sr * sp * cy;
	q[3] = cr * cp * cy + sr * sp * sy;
}

static inline void QuaternionMatrix(const float q[4], const float pos[3], float m[3][4])
{
	float x = q[0], y = q[1], z = q[2], w = q[3];
	m[0][0] = 1.0f - 2.0f * (y * y + z * z);
	m[0][1] = 2.0f * (x * y - w * z);
	m[0][2] = 2.0f * (x * z + w * y);
	m[0][3] = pos[0];

	m[1][0] = 2.0f * (x * y + w * z);
	m[1][1] = 1.0f - 2.0f * (x * x + z * z);
	m[1][2] = 2.0f * (y * z - w * x);
	m[1][3] = pos[1];

	m[2][0] = 2.0f * (x * z - w * y);
	m[2][1] = 2.0f * (y * z + w * x);
	m[2][2] = 1.0f - 2.0f * (x * x + y * y);
	m[2][3] = pos[2];
}

static inline void ConcatTransforms(const float in1[3][4], const float in2[3][4], float out[3][4])
{
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			out[i][j] = in1[i][0] * in2[0][j] + in1[i][1] * in2[1][j] + in1[i][2] * in2[2][j];
		}
		out[i][3] = in1[i][0] * in2[0][3] + in1[i][1] * in2[1][3] + in1[i][2] * in2[2][3] + in1[i][3];
	}
}

static inline void VectorTransform(const float in1[3], const float in2[3][4], float out[3])
{
	out[0] = in1[0] * in2[0][0] + in1[1] * in2[0][1] + in1[2] * in2[0][2] + in2[0][3];
	out[1] = in1[0] * in2[1][0] + in1[1] * in2[1][1] + in1[2] * in2[1][2] + in2[1][3];
	out[2] = in1[0] * in2[2][0] + in1[1] * in2[2][1] + in1[2] * in2[2][2] + in2[2][3];
}

static int FindPreviewSequence(const studiohdr_t* pHdr, const unsigned char* fileData, int animMode)
{
	if (!pHdr || !fileData || pHdr->numseq <= 0) return 0;
	const mstudioseqdesc_t* pseqs = (const mstudioseqdesc_t*)(fileData + pHdr->seqindex);

	const char* preferred = "idle1";
	if (animMode == 1) preferred = "walk";
	else if (animMode == 2) preferred = "run";

	// 1. Exact match with preferred
	for (int s = 0; s < pHdr->numseq; s++)
	{
		if (stricmp(pseqs[s].label, preferred) == 0)
			return s;
	}

	// 2. Contains preferred, not crouching/ducking/dying
	for (int s = 0; s < pHdr->numseq; s++)
	{
		const char* lbl = pseqs[s].label;
		if (strstr(lbl, "crouch") || strstr(lbl, "duck") || strstr(lbl, "die") || strstr(lbl, "death"))
			continue;
		if (strstr(lbl, preferred))
			return s;
	}

	// 3. Fallback for idle: look for "idle", "stand", or "look"
	if (animMode == 0)
	{
		for (int s = 0; s < pHdr->numseq; s++)
		{
			const char* lbl = pseqs[s].label;
			if (strstr(lbl, "crouch") || strstr(lbl, "duck") || strstr(lbl, "die") || strstr(lbl, "death"))
				continue;
			if (strstr(lbl, "idle") || strstr(lbl, "stand") || strstr(lbl, "look"))
				return s;
		}
	}

	// 4. Any sequence with > 1 frame not crouching/ducking/dying
	for (int s = 0; s < pHdr->numseq; s++)
	{
		const char* lbl = pseqs[s].label;
		if (strstr(lbl, "crouch") || strstr(lbl, "duck") || strstr(lbl, "die") || strstr(lbl, "death"))
			continue;
		if (pseqs[s].numframes > 1)
			return s;
	}

	// 5. If index 1 exists and is not crouch
	if (pHdr->numseq > 1)
	{
		if (!strstr(pseqs[1].label, "crouch") && !strstr(pseqs[1].label, "duck"))
			return 1;
	}

	return 0;
}

static void EvaluatePreviewBones(PreviewStudioModel& mdl, int seqIdx, float frameFraction, float yawDeg, int blendIdx = 0)
{
	if (!mdl.valid || !mdl.pHdr) return;
	studiohdr_t* pHdr = mdl.pHdr;
	int numBones = pHdr->numbones;
	if (numBones > 128) numBones = 128;

	if (seqIdx < 0 || seqIdx >= pHdr->numseq) seqIdx = 0;
	mstudioseqdesc_t* pseqdesc = (mstudioseqdesc_t*)(mdl.fileData + pHdr->seqindex) + seqIdx;
	mstudiobone_t* pbones = (mstudiobone_t*)(mdl.fileData + pHdr->boneindex);

	int numFrames = pseqdesc->numframes;
	if (numFrames < 1) numFrames = 1;
	int frame0 = ((int)frameFraction) % numFrames;
	if (frame0 < 0) frame0 += numFrames;
	int frame1 = (frame0 + 1) % numFrames;
	float frac = frameFraction - floorf(frameFraction);

	int numBlends = pseqdesc->numblends;
	if (numBlends < 1) numBlends = 1;
	if (blendIdx < 0) blendIdx = 0;
	if (blendIdx >= numBlends) blendIdx = numBlends - 1;

	int animIndex = pseqdesc->animindex + blendIdx * numBones * (int)sizeof(mstudioanim_t);

	float rad = yawDeg * (3.1415926535f / 180.0f);
	float cosY = cosf(rad);
	float sinY = sinf(rad);
	float rootRot[3][4] = {
		{ cosY, -sinY, 0.0f, 0.0f },
		{ sinY,  cosY, 0.0f, 0.0f },
		{ 0.0f,  0.0f, 1.0f, 0.0f }
	};

	float localBones[128][3][4];

	for (int b = 0; b < numBones; b++)
	{
		int panim_off = animIndex + b * (int)sizeof(mstudioanim_t);
		float pos0[3], rot0[3];
		for (int j = 0; j < 3; j++)
			pos0[j] = GetAnimVal(mdl.fileData, mdl.fileSize, panim_off, j, frame0, pbones[b].value[j], pbones[b].scale[j]);
		for (int j = 0; j < 3; j++)
			rot0[j] = GetAnimVal(mdl.fileData, mdl.fileSize, panim_off, j + 3, frame0, pbones[b].value[j + 3], pbones[b].scale[j + 3]);

		float pos[3];
		float q[4];

		if (numFrames > 1 && frac > 0.001f)
		{
			float pos1[3], rot1[3];
			for (int j = 0; j < 3; j++)
				pos1[j] = GetAnimVal(mdl.fileData, mdl.fileSize, panim_off, j, frame1, pbones[b].value[j], pbones[b].scale[j]);
			for (int j = 0; j < 3; j++)
				rot1[j] = GetAnimVal(mdl.fileData, mdl.fileSize, panim_off, j + 3, frame1, pbones[b].value[j + 3], pbones[b].scale[j + 3]);

			for (int j = 0; j < 3; j++)
				pos[j] = pos0[j] * (1.0f - frac) + pos1[j] * frac;

			float q0[4], q1[4];
			AngleQuaternion(rot0, q0);
			AngleQuaternion(rot1, q1);

			float dot = q0[0] * q1[0] + q0[1] * q1[1] + q0[2] * q1[2] + q0[3] * q1[3];
			float q1_sign = (dot < 0.0f) ? -1.0f : 1.0f;
			for (int j = 0; j < 4; j++)
				q[j] = q0[j] * (1.0f - frac) + q1[j] * (frac * q1_sign);

			float len = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
			if (len > 0.0001f)
			{
				float invL = 1.0f / len;
				q[0] *= invL; q[1] *= invL; q[2] *= invL; q[3] *= invL;
			}
		}
		else
		{
			for (int j = 0; j < 3; j++)
				pos[j] = pos0[j];
			AngleQuaternion(rot0, q);
		}

		float m[3][4];
		QuaternionMatrix(q, pos, m);

		int p = pbones[b].parent;
		if (p == -1)
		{
			memcpy(localBones[b], m, sizeof(m));
			ConcatTransforms(rootRot, localBones[b], mdl.bonematrix[b]);
		}
		else if (p >= 0 && p < numBones)
		{
			ConcatTransforms(localBones[p], m, localBones[b]);
			ConcatTransforms(rootRot, localBones[b], mdl.bonematrix[b]);
		}
		else
		{
			memcpy(localBones[b], m, sizeof(m));
			ConcatTransforms(rootRot, localBones[b], mdl.bonematrix[b]);
		}
	}

	mdl.hasBones = true;
}

static void MergeWeaponBones(PreviewStudioModel& wpn, const PreviewStudioModel& player, float yawDeg)
{
	if (!wpn.valid || !wpn.pHdr || !player.valid || !player.pHdr) return;
	studiohdr_t* wHdr = wpn.pHdr;
	studiohdr_t* pHdr = player.pHdr;
	int wBones = wHdr->numbones;
	if (wBones > 128) wBones = 128;
	int pBones = pHdr->numbones;
	if (pBones > 128) pBones = 128;

	mstudiobone_t* pwbones = (mstudiobone_t*)(wpn.fileData + wHdr->boneindex);
	mstudiobone_t* ppbones = (mstudiobone_t*)(player.fileData + pHdr->boneindex);

	mstudioseqdesc_t* pseqdesc = (mstudioseqdesc_t*)(wpn.fileData + wHdr->seqindex);
	int animIndex = pseqdesc->animindex;

	float rad = yawDeg * (3.1415926535f / 180.0f);
	float cosY = cosf(rad);
	float sinY = sinf(rad);
	float rootRot[3][4] = {
		{ cosY, -sinY, 0.0f, 0.0f },
		{ sinY,  cosY, 0.0f, 0.0f },
		{ 0.0f,  0.0f, 1.0f, 0.0f }
	};

	for (int b = 0; b < wBones; b++)
	{
		int matchPlayerBone = -1;
		for (int pb = 0; pb < pBones; pb++)
		{
			if (stricmp(pwbones[b].name, ppbones[pb].name) == 0)
			{
				matchPlayerBone = pb;
				break;
			}
		}

		if (matchPlayerBone != -1)
		{
			memcpy(wpn.bonematrix[b], player.bonematrix[matchPlayerBone], sizeof(wpn.bonematrix[b]));
		}
		else
		{
			int panim_off = animIndex + b * (int)sizeof(mstudioanim_t);
			float pos[3], rot[3];
			for (int j = 0; j < 3; j++)
				pos[j] = GetAnimVal(wpn.fileData, wpn.fileSize, panim_off, j, 0, pwbones[b].value[j], pwbones[b].scale[j]);
			for (int j = 0; j < 3; j++)
				rot[j] = GetAnimVal(wpn.fileData, wpn.fileSize, panim_off, j + 3, 0, pwbones[b].value[j + 3], pwbones[b].scale[j + 3]);

			float q[4];
			AngleQuaternion(rot, q);
			float m[3][4];
			QuaternionMatrix(q, pos, m);

			int p = pwbones[b].parent;
			if (p >= 0 && p < wBones)
			{
				ConcatTransforms(wpn.bonematrix[p], m, wpn.bonematrix[b]);
			}
			else
			{
				ConcatTransforms(rootRot, m, wpn.bonematrix[b]);
			}
		}
	}

	wpn.hasBones = true;
}

// -----------------------------------------------------------------------------
// 3D Perspective Projection for Preview Canvas
// -----------------------------------------------------------------------------
struct PreviewCamera
{
	float camPos[3];
	float camFwd[3];
	float camRight[3];
	float camUp[3];
	float focal;
	ImVec2 center;
	ImVec2 clipMin;
	ImVec2 clipMax;
};

static bool PreviewWorldToScreen(const PreviewCamera& cam, const float world[3], float& sx, float& sy, float& cz)
{
	float dx = world[0] - cam.camPos[0];
	float dy = world[1] - cam.camPos[1];
	float dz = world[2] - cam.camPos[2];

	cz = dx * cam.camFwd[0] + dy * cam.camFwd[1] + dz * cam.camFwd[2];
	if (cz < 4.0f)
		return false;

	float cx = dx * cam.camRight[0] + dy * cam.camRight[1] + dz * cam.camRight[2];
	float cy = dx * cam.camUp[0] + dy * cam.camUp[1] + dz * cam.camUp[2];

	sx = cam.center.x + (cx / cz) * cam.focal;
	sy = cam.center.y - (cy / cz) * cam.focal;

	return true;
}

// -----------------------------------------------------------------------------
// OpenGL Studio Model Triangle Rendering
// -----------------------------------------------------------------------------
static void DrawPreviewStudioModelGL(const PreviewStudioModel& mdl, const PreviewCamera& cam)
{
	if (!mdl.valid || !mdl.pHdr || !mdl.hasBones) return;
	studiohdr_t* pHdr = mdl.pHdr;

	float lightDir[3] = { 0.45f, -0.65f, 0.60f };
	float lLen = sqrtf(lightDir[0] * lightDir[0] + lightDir[1] * lightDir[1] + lightDir[2] * lightDir[2]);
	lightDir[0] /= lLen; lightDir[1] /= lLen; lightDir[2] /= lLen;

	short* pskinref = (short*)(mdl.fileData + pHdr->skinindex);
	int numskinref = pHdr->numskinref;

	mstudiobodyparts_t* pbodyparts = (mstudiobodyparts_t*)(mdl.fileData + pHdr->bodypartindex);
	for (int bp = 0; bp < pHdr->numbodyparts; bp++)
	{
		int modelIndex = pbodyparts[bp].modelindex;
		mstudiomodel_t* psubmodel = (mstudiomodel_t*)(mdl.fileData + modelIndex);
		if (psubmodel->numverts <= 0) continue;

		vec3_t* pverts = (vec3_t*)(mdl.fileData + psubmodel->vertindex);
		unsigned char* pvertinfo = (unsigned char*)(mdl.fileData + psubmodel->vertinfoindex);
		vec3_t* pnorms = (vec3_t*)(mdl.fileData + psubmodel->normindex);
		unsigned char* pnorminfo = (unsigned char*)(mdl.fileData + psubmodel->norminfoindex);

		int numV = psubmodel->numverts;
		if (numV > 2048) numV = 2048;

		static float transVerts[2048][3];
		static float screenVerts[2048][3];
		static bool  vertValid[2048];

		for (int v = 0; v < numV; v++)
		{
			int bone = pvertinfo[v];
			if (bone < 0 || bone >= pHdr->numbones) bone = 0;
			VectorTransform(pverts[v], mdl.bonematrix[bone], transVerts[v]);
			vertValid[v] = PreviewWorldToScreen(cam, transVerts[v], screenVerts[v][0], screenVerts[v][1], screenVerts[v][2]);
		}

		mstudiomesh_t* pmesh = (mstudiomesh_t*)(mdl.fileData + psubmodel->meshindex);
		for (int m = 0; m < psubmodel->nummesh; m++)
		{
			int skinRef = pmesh[m].skinref;
			int texIdx = (skinRef >= 0 && skinRef < numskinref) ? pskinref[skinRef] : skinRef;

			float invW = 1.0f / 256.0f;
			float invH = 1.0f / 256.0f;
			bool hasTex = (texIdx >= 0 && texIdx < mdl.numTextures && mdl.glTexIds && mdl.glTexIds[texIdx]);
			if (hasTex)
			{
				glEnable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, mdl.glTexIds[texIdx]);
				if (mdl.texWidths && mdl.texWidths[texIdx] > 0)
					invW = 1.0f / (float)mdl.texWidths[texIdx];
				if (mdl.texHeights && mdl.texHeights[texIdx] > 0)
					invH = 1.0f / (float)mdl.texHeights[texIdx];
			}
			else
			{
				glDisable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, 0);
			}

			short* ptricmds = (short*)(mdl.fileData + pmesh[m].triindex);
			while (*ptricmds != 0)
			{
				int count = *ptricmds++;
				GLenum mode = (count > 0) ? GL_TRIANGLE_STRIP : GL_TRIANGLE_FAN;
				if (count < 0) count = -count;

				glBegin(mode);
				for (int i = 0; i < count; i++)
				{
					short vi = ptricmds[0];
					short ni = ptricmds[1];
					short s = ptricmds[2];
					short t = ptricmds[3];
					ptricmds += 4;

					if (vi >= 0 && vi < numV && vertValid[vi])
					{
						float normTrans[3] = { 0, 0, 1 };
						if (ni >= 0 && ni < psubmodel->numnorms)
						{
							int nbone = pnorminfo[ni];
							if (nbone < 0 || nbone >= pHdr->numbones) nbone = 0;
							normTrans[0] = pnorms[ni][0] * mdl.bonematrix[nbone][0][0] + pnorms[ni][1] * mdl.bonematrix[nbone][0][1] + pnorms[ni][2] * mdl.bonematrix[nbone][0][2];
							normTrans[1] = pnorms[ni][0] * mdl.bonematrix[nbone][1][0] + pnorms[ni][1] * mdl.bonematrix[nbone][1][1] + pnorms[ni][2] * mdl.bonematrix[nbone][1][2];
							normTrans[2] = pnorms[ni][0] * mdl.bonematrix[nbone][2][0] + pnorms[ni][1] * mdl.bonematrix[nbone][2][1] + pnorms[ni][2] * mdl.bonematrix[nbone][2][2];
						}

						float dot = normTrans[0] * lightDir[0] + normTrans[1] * lightDir[1] + normTrans[2] * lightDir[2];
						if (dot < 0.0f) dot = 0.0f;
						float light = 0.38f + 0.62f * dot;
						if (light > 1.0f) light = 1.0f;

						float u = (float)s * invW;
						float v = (float)t * invH;
						float cz = screenVerts[vi][2];

						float zNdc = (cz - cam.camPos[0]) / 80.0f;
						if (zNdc < -0.95f) zNdc = -0.95f;
						if (zNdc > 0.95f) zNdc = 0.95f;

						glColor4f(light, light, light, 1.0f);
						glTexCoord2f(u, v);
						glVertex3f(screenVerts[vi][0], screenVerts[vi][1], zNdc);
					}
				}
				glEnd();
			}
		}
	}
}

struct Preview3DCallbackData
{
	PreviewCamera cam;
	int screenW;
	int screenH;
	bool drawWeapon;
};

static void RenderPreview3DCallback(const ImDrawList* parent_list, const ImDrawCmd* cmd)
{
	Preview3DCallbackData* pData = (Preview3DCallbackData*)cmd->UserCallbackData;
	if (!pData) return;

	float scissorX1 = cmd->ClipRect.x;
	float scissorY1 = cmd->ClipRect.y;
	float scissorX2 = cmd->ClipRect.z;
	float scissorY2 = cmd->ClipRect.w;

	if (pData->cam.clipMin.x > scissorX1) scissorX1 = pData->cam.clipMin.x;
	if (pData->cam.clipMin.y > scissorY1) scissorY1 = pData->cam.clipMin.y;
	if (pData->cam.clipMax.x < scissorX2) scissorX2 = pData->cam.clipMax.x;
	if (pData->cam.clipMax.y < scissorY2) scissorY2 = pData->cam.clipMax.y;

	int scX = (int)scissorX1;
	int scY = (int)((float)pData->screenH - scissorY2);
	int scW = (int)(scissorX2 - scissorX1);
	int scH = (int)(scissorY2 - scissorY1);

	if (scW <= 0 || scH <= 0)
	{
		delete pData;
		return;
	}

	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);

	glEnable(GL_SCISSOR_TEST);
	glScissor(scX, scY, scW, scH);

	glClear(GL_DEPTH_BUFFER_BIT);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glDepthMask(GL_TRUE);

	glDisable(GL_CULL_FACE);

	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.3f);

	DrawPreviewStudioModelGL(g_PreviewPlayerModel, pData->cam);
	if (pData->drawWeapon)
	{
		DrawPreviewStudioModelGL(g_PreviewWeaponModel, pData->cam);
	}

	// Dynamic Glow / Chams Render Pass
	if (PreviewGetCVarBool("spec_xray_glow", true))
	{
		int gr = 255, gg = 45, gb = 45;
		bool bTeamCol = PreviewGetCVarBool("spec_xray_glow_team_col", true);
		if (bTeamCol)
		{
			if (g_iPreviewTeam == 1) { gr = 255; gg = 60; gb = 60; }
			else { gr = 60; gg = 160; gb = 255; }
		}
		else
		{
			PreviewGetCVarColor("spec_xray_glow_color", gr, gg, gb, 255, 45, 45);
		}

		float power = PreviewGetCVarFloat("spec_xray_glow_power", 2.2f);
		if (power < 0.5f) power = 0.5f;
		if (power > 5.0f) power = 5.0f;

		int gStyle = PreviewGetCVarInt("spec_xray_glow_style", 0);

		float fR = (float)gr / 255.0f;
		float fG = (float)gg / 255.0f;
		float fB = (float)gb / 255.0f;
		float maxC = fR;
		if (fG > maxC) maxC = fG;
		if (fB > maxC) maxC = fB;
		if (maxC > 0.001f && maxC < 0.60f)
		{
			float scale = 0.60f / maxC;
			fR *= scale; fG *= scale; fB *= scale;
		}

		glPushAttrib(GL_ALL_ATTRIB_BITS);
		glEnable(GL_BLEND);
		glDepthMask(GL_FALSE);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_ALPHA_TEST);
		glDisable(GL_LIGHTING);
		glDisable(GL_CULL_FACE);

		glEnable(GL_TEXTURE_2D);
		glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_REPLACE);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB, GL_CONSTANT);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
		glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_REPLACE);
		glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA, GL_CONSTANT);
		glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);

		// Body silhouette fill
		if (gStyle == 1 || gStyle == 2)
		{
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			float bA = 0.50f + (power / 5.0f) * 0.45f;
			if (bA > 0.95f) bA = 0.95f;
			float glowColor[4] = { fR, fG, fB, bA };
			glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, glowColor);
			glColor4f(fR, fG, fB, bA);
			glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
			glEnable(GL_POLYGON_OFFSET_FILL);
			glPolygonOffset(-1.0f, -1.0f);
			DrawPreviewStudioModelGL(g_PreviewPlayerModel, pData->cam);
		}

		// Shell / Wireframe outline
		if (gStyle == 0 || gStyle == 2)
		{
			if (gStyle == 0)
			{
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				float sA = 0.85f + (power / 5.0f) * 0.15f;
				if (sA > 1.0f) sA = 1.0f;
				float glowColor[4] = { fR, fG, fB, sA };
				glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, glowColor);
				glColor4f(fR, fG, fB, sA);
			}
			else
			{
				glBlendFunc(GL_SRC_ALPHA, GL_ONE);
				float sA = 0.65f + (power / 5.0f) * 0.35f;
				if (sA > 1.0f) sA = 1.0f;
				float glowColor[4] = { fR, fG, fB, sA };
				glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, glowColor);
				glColor4f(fR, fG, fB, sA);
			}
			glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
			glEnable(GL_LINE_SMOOTH);
			glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
			glLineWidth(2.2f + power * 0.9f);
			glEnable(GL_POLYGON_OFFSET_LINE);
			glPolygonOffset(-1.5f, -1.5f);
			DrawPreviewStudioModelGL(g_PreviewPlayerModel, pData->cam);
		}

		glPopAttrib();
	}

	glBindTexture(GL_TEXTURE_2D, 0);
	glDisable(GL_TEXTURE_2D);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	delete pData;
}

// -----------------------------------------------------------------------------
// Public Lifecycle & Hover Accessor
// -----------------------------------------------------------------------------
void PlayerPreview_Init(void)
{
	PlayerPreview_LoadConfig();
}

void PlayerPreview_Shutdown(void)
{
	PlayerPreview_SaveConfig();
	g_PreviewPlayerModel.Cleanup();
	g_PreviewWeaponModel.Cleanup();
}

bool PlayerPreview_IsHovered(void)
{
	return s_bPreviewCanvasHovered;
}

struct ModelAsyncDialog
{
	HANDLE hThread;
	volatile bool bActive;
	volatile bool bHasNewResult;
	char szResult[MAX_PATH];
};

static ModelAsyncDialog g_ModelAsyncDialog = { NULL, false, false, { 0 } };

static DWORD WINAPI ModelFileDialogThread(LPVOID lpParam)
{
	ModelAsyncDialog* pDlg = (ModelAsyncDialog*)lpParam;
	if (!pDlg) return 0;

	// Lower thread priority so Explorer folder scanning/thumbnails never starve
	// the GoldSrc engine main thread or listen server (maintains solid 100 FPS).
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

	// Initialize COM apartment for shell dialog. Calling GetOpenFileName on a worker
	// thread without an initialized COM apartment causes Explorer shell extensions
	// (preview handlers, cloud providers) to block on RPC/DDE timeouts, freezing the process.
	HRESULT hrCom = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

	char szFile[MAX_PATH] = { 0 };
	OPENFILENAMEA ofn;
	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = NULL; // Desktop owner so game loop / networking is never blocked
	ofn.lpstrFilter = "GoldSrc Studio Model (*.mdl)\0*.mdl\0All Files (*.*)\0*.*\0";
	ofn.lpstrFile = szFile;
	ofn.nMaxFile = sizeof(szFile);
	ofn.lpstrTitle = Loc("Выберите 3D модель игрока (.mdl)", "Select Player 3D Model (.mdl)");
	ofn.Flags = OFN_EXPLORER | OFN_ENABLESIZING | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;

	char initialDir[MAX_PATH] = { 0 };
	DWORD len = GetCurrentDirectoryA(sizeof(initialDir), initialDir);
	if (len > 0)
	{
		strncat(initialDir, "\\cstrike\\models\\player", sizeof(initialDir) - strlen(initialDir) - 1);
		ofn.lpstrInitialDir = initialDir;
	}

	if (GetOpenFileNameA(&ofn))
	{
		strncpy(pDlg->szResult, szFile, sizeof(pDlg->szResult) - 1);
		pDlg->szResult[sizeof(pDlg->szResult) - 1] = '\0';
		pDlg->bHasNewResult = true;
	}

	if (SUCCEEDED(hrCom))
	{
		CoUninitialize();
	}

	pDlg->bActive = false;
	return 0;
}

static void StartModelAsyncDialog(void)
{
	if (g_ModelAsyncDialog.bActive)
		return;

	g_ModelAsyncDialog.bActive = true;
	g_ModelAsyncDialog.bHasNewResult = false;
	g_ModelAsyncDialog.szResult[0] = '\0';

	if (g_ModelAsyncDialog.hThread)
	{
		CloseHandle(g_ModelAsyncDialog.hThread);
		g_ModelAsyncDialog.hThread = NULL;
	}

	g_ModelAsyncDialog.hThread = CreateThread(NULL, 0, ModelFileDialogThread, &g_ModelAsyncDialog, 0, NULL);
}

static void PollModelAsyncDialog(void)
{
	if (g_ModelAsyncDialog.bHasNewResult)
	{
		g_ModelAsyncDialog.bHasNewResult = false;
		strncpy(g_szCustomModelPath, g_ModelAsyncDialog.szResult, sizeof(g_szCustomModelPath) - 1);
		g_szCustomModelPath[sizeof(g_szCustomModelPath) - 1] = '\0';
		MasterMenu_MarkDirty(true);
	}

	if (!g_ModelAsyncDialog.bActive && g_ModelAsyncDialog.hThread)
	{
		CloseHandle(g_ModelAsyncDialog.hThread);
		g_ModelAsyncDialog.hThread = NULL;
	}
}

// -----------------------------------------------------------------------------
// Interactive 3D Preview Rendering & Control Panel
// -----------------------------------------------------------------------------
void PlayerPreview_Render(float canvasW, float canvasH, float scale, HWND hGameWnd)
{
	(void)hGameWnd;
	PollModelAsyncDialog();

	const TacPalette& pal = MasterTheme_GetPalette();
	ImVec2 availInside = ImGui::GetContentRegionAvail();
	float dynCanvasW = (availInside.x > 10.0f) ? availInside.x : canvasW;
	float availHInside = (availInside.y > 10.0f) ? availInside.y : canvasH;

	float controlsH =
		7.0f * scale +
		(24.0f + 7.0f) * scale +
		(48.0f + 7.0f) * scale +
		((g_iPreviewModelChoice == 11) ? (24.0f + 7.0f) * scale : 0.0f) +
		(24.0f + 7.0f) * scale +
		(42.0f + 7.0f) * scale +
		24.0f * scale +
		4.0f * scale;

	float dynCanvasH = ImClamp(availHInside - controlsH, 130.0f * scale, 210.0f * scale);
	ImVec2 canvas_size(dynCanvasW, dynCanvasH);

	ImVec2 p0 = ImGui::GetCursorScreenPos();
	ImVec2 p1 = ImVec2(p0.x + canvas_size.x, p0.y + canvas_size.y);
	ImDrawList* draw_list = ImGui::GetWindowDrawList();

	ImVec2 winClipMin = draw_list->GetClipRectMin();
	ImVec2 winClipMax = draw_list->GetClipRectMax();
	ImVec2 visibleMin(p0.x > winClipMin.x ? p0.x : winClipMin.x,
	                  p0.y > winClipMin.y ? p0.y : winClipMin.y);
	ImVec2 visibleMax(p1.x < winClipMax.x ? p1.x : winClipMax.x,
	                  p1.y < winClipMax.y ? p1.y : winClipMax.y);

	draw_list->PushClipRect(visibleMin, visibleMax, true);

	// Background drawing
	if (g_iPreviewBgType == 0) // Dark Slate
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(10, 12, 15, 255));
	}
	else if (g_iPreviewBgType == 1) // Dust II Sandstone
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(185, 155, 110, 255));
	}
	else if (g_iPreviewBgType == 2) // Mirage Sky
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(95, 150, 215, 255));
	}
	else // Checkerboard grid
	{
		draw_list->AddRectFilled(p0, p1, IM_COL32(22, 26, 34, 255));
		int step = 16;
		for (int x = (int)p0.x; x < (int)p1.x; x += step)
		{
			for (int y = (int)p0.y; y < (int)p1.y; y += step)
			{
				if (((x / step) + (y / step)) % 2 == 0)
				{
					float rx1 = (float)x;
					float ry1 = (float)y;
					float rx2 = (rx1 + step > p1.x) ? p1.x : rx1 + step;
					float ry2 = (ry1 + step > p1.y) ? p1.y : ry1 + step;
					draw_list->AddRectFilled(ImVec2(rx1, ry1), ImVec2(rx2, ry2), IM_COL32(34, 40, 52, 255));
				}
			}
		}
	}

	// Crisp border & corner L-brackets from theme palette
	draw_list->AddRect(p0, p1, ImGui::GetColorU32(pal.BorderInk), 0.0f, 0, 1.5f);
	{
		float brkLen = 12.0f * scale;
		float brkTh = 2.0f * scale;
		ImU32 accU32 = ImGui::GetColorU32(pal.Accent);
		draw_list->AddLine(ImVec2(p0.x, p0.y), ImVec2(p0.x + brkLen, p0.y), accU32, brkTh);
		draw_list->AddLine(ImVec2(p0.x, p0.y), ImVec2(p0.x, p0.y + brkLen), accU32, brkTh);
		draw_list->AddLine(ImVec2(p1.x - brkLen, p0.y), ImVec2(p1.x, p0.y), accU32, brkTh);
		draw_list->AddLine(ImVec2(p1.x, p0.y), ImVec2(p1.x, p0.y + brkLen), accU32, brkTh);
		draw_list->AddLine(ImVec2(p0.x, p1.y), ImVec2(p0.x + brkLen, p1.y), accU32, brkTh);
		draw_list->AddLine(ImVec2(p0.x, p1.y - brkLen), ImVec2(p0.x, p1.y), accU32, brkTh);
		draw_list->AddLine(ImVec2(p1.x - brkLen, p1.y), ImVec2(p1.x, p1.y), accU32, brkTh);
		draw_list->AddLine(ImVec2(p1.x, p1.y - brkLen), ImVec2(p1.x, p1.y), accU32, brkTh);
	}

	// Turntable and mouse interaction
	ImGui::SetCursorScreenPos(p0);
	ImGui::InvisibleButton("##Visuals3DPreviewCanvas", canvas_size);
	bool isHovered = ImGui::IsItemHovered();
	bool isActive = ImGui::IsItemActive();

	s_bPreviewCanvasHovered = isHovered && (visibleMin.y < visibleMax.y);

	if (isActive && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
	{
		ImGuiIO& io = ImGui::GetIO();
		g_flPreviewYaw += io.MouseDelta.x * 0.90f;
		while (g_flPreviewYaw < 0.0f) g_flPreviewYaw += 360.0f;
		while (g_flPreviewYaw >= 360.0f) g_flPreviewYaw -= 360.0f;
	}

	if (isHovered)
	{
		float wheel = ImGui::GetIO().MouseWheel;
		if (wheel != 0.0f)
		{
			g_flPreviewCamDist -= wheel * 6.0f;
			if (g_flPreviewCamDist < 70.0f) g_flPreviewCamDist = 70.0f;
			if (g_flPreviewCamDist > 190.0f) g_flPreviewCamDist = 190.0f;
			ImGui::GetIO().MouseWheel = 0.0f;
		}
	}

	if (isHovered && (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right)))
	{
		g_flPreviewYaw = 145.0f;
		g_flPreviewCamDist = 125.0f;
	}

	ImVec2 center = ImVec2(p0.x + canvas_size.x * 0.5f, p0.y + canvas_size.y * 0.50f);

	if (!PreviewGetCVarBool("spec_xray", true))
	{
		ImU32 disCol = ImGui::GetColorU32(pal.Danger);
		draw_list->AddLine(ImVec2(center.x - 20.0f * scale, center.y - 20.0f * scale),
		                   ImVec2(center.x + 20.0f * scale, center.y + 20.0f * scale), disCol, 2.0f);
		draw_list->AddLine(ImVec2(center.x - 20.0f * scale, center.y + 20.0f * scale),
		                   ImVec2(center.x + 20.0f * scale, center.y - 20.0f * scale), disCol, 2.0f);
		const char* disTxt = Loc("X-RAY ВЫКЛЮЧЕН", "X-RAY DISABLED");
		ImVec2 disSz = ImGui::CalcTextSize(disTxt);
		draw_list->AddText(ImVec2(center.x - disSz.x * 0.5f, center.y + 28.0f * scale), disCol, disTxt);
		draw_list->PopClipRect();
	}
	else
	{
		// Resolve player and weapon model paths
		const char* playerModelPath = NULL;
		const char* weaponModelPath = NULL;

		if (g_iPreviewModelChoice == 0) // Auto by preview team
		{
			if (g_iPreviewTeam == 1)
			{
				playerModelPath = "cstrike/models/player/leet/leet.mdl";
				weaponModelPath = "cstrike/models/p_ak47.mdl";
			}
			else
			{
				playerModelPath = "cstrike/models/player/urban/urban.mdl";
				weaponModelPath = "cstrike/models/p_m4a1.mdl";
			}
		}
		else
		{
			static const char* s_defaultModelPaths[] = {
				"",
				"cstrike/models/player/leet/leet.mdl",
				"cstrike/models/player/terror/terror.mdl",
				"cstrike/models/player/guerilla/guerilla.mdl",
				"cstrike/models/player/arctic/arctic.mdl",
				"cstrike/models/player/urban/urban.mdl",
				"cstrike/models/player/gsg9/gsg9.mdl",
				"cstrike/models/player/gign/gign.mdl",
				"cstrike/models/player/sas/sas.mdl",
				"cstrike/models/player/vip/vip.mdl",
				"cstrike/models/player/asuka/asuka.mdl"
			};

			if (g_iPreviewModelChoice >= 1 && g_iPreviewModelChoice <= 10)
			{
				playerModelPath = s_defaultModelPaths[g_iPreviewModelChoice];
				weaponModelPath = (g_iPreviewModelChoice <= 4) ? "cstrike/models/p_ak47.mdl" : "cstrike/models/p_m4a1.mdl";
			}
			else if (g_iPreviewModelChoice == 11 && g_szCustomModelPath[0])
			{
				playerModelPath = g_szCustomModelPath;
				weaponModelPath = (g_iPreviewTeam == 1) ? "cstrike/models/p_ak47.mdl" : "cstrike/models/p_m4a1.mdl";
			}
			else
			{
				playerModelPath = (g_iPreviewTeam == 1) ? "cstrike/models/player/leet/leet.mdl" : "cstrike/models/player/urban/urban.mdl";
				weaponModelPath = (g_iPreviewTeam == 1) ? "cstrike/models/p_ak47.mdl" : "cstrike/models/p_m4a1.mdl";
			}
		}

		// Load models
		bool modelLoaded = g_PreviewPlayerModel.Load(playerModelPath);
		if (!modelLoaded && g_iPreviewTeam == 1) modelLoaded = g_PreviewPlayerModel.Load("cstrike/models/player/terror/terror.mdl");
		if (!modelLoaded && g_iPreviewTeam != 1) modelLoaded = g_PreviewPlayerModel.Load("cstrike/models/player/gsg9/gsg9.mdl");

		bool weaponLoaded = false;
		if (weaponModelPath)
		{
			weaponLoaded = g_PreviewWeaponModel.Load(weaponModelPath);
		}

		// Setup 3D camera
		PreviewCamera cam;
		cam.center = center;
		cam.clipMin = visibleMin;
		cam.clipMax = visibleMax;
		cam.focal = (dynCanvasH * 0.5f) / tanf(42.0f * 0.5f * (3.14159265f / 180.0f));

		cam.camPos[0] = g_flPreviewCamDist;
		cam.camPos[1] = 0.0f;
		cam.camPos[2] = -5.5f;

		cam.camFwd[0] = -1.0f; cam.camFwd[1] = 0.0f; cam.camFwd[2] = 0.0f;
		cam.camRight[0] = 0.0f; cam.camRight[1] = -1.0f; cam.camRight[2] = 0.0f;
		cam.camUp[0] = 0.0f; cam.camUp[1] = 0.0f; cam.camUp[2] = 1.0f;

		// Evaluate 3D skeleton animation
		int animSeq = 0;
		float animFps = 20.0f;
		if (g_PreviewPlayerModel.valid && g_PreviewPlayerModel.pHdr)
		{
			studiohdr_t* pHdr = g_PreviewPlayerModel.pHdr;
			animSeq = FindPreviewSequence(pHdr, g_PreviewPlayerModel.fileData, g_iPreviewAnimMode);
			if (animSeq >= 0 && animSeq < pHdr->numseq)
			{
				mstudioseqdesc_t* pseqs = (mstudioseqdesc_t*)(g_PreviewPlayerModel.fileData + pHdr->seqindex);
				if (pseqs[animSeq].fps > 1.0f)
					animFps = pseqs[animSeq].fps;
			}
		}

		float animTime = (float)ImGui::GetTime();
		float frameFrac = animTime * animFps;

		EvaluatePreviewBones(g_PreviewPlayerModel, animSeq, frameFrac, g_flPreviewYaw, 0);
		if (weaponLoaded)
		{
			MergeWeaponBones(g_PreviewWeaponModel, g_PreviewPlayerModel, g_flPreviewYaw);
		}

		// 1. OpenGL Hardware 3D Render Callback
		if (modelLoaded && visibleMin.x < visibleMax.x && visibleMin.y < visibleMax.y)
		{
			SCREENINFO scrinfo;
			memset(&scrinfo, 0, sizeof(scrinfo));
			scrinfo.iSize = sizeof(scrinfo);
			if (gEngfuncs.pfnGetScreenInfo)
				gEngfuncs.pfnGetScreenInfo(&scrinfo);

			Preview3DCallbackData* pCbData = new Preview3DCallbackData();
			pCbData->cam = cam;
			pCbData->screenW = scrinfo.iWidth;
			pCbData->screenH = scrinfo.iHeight;
			pCbData->drawWeapon = weaponLoaded;

			draw_list->AddCallback(RenderPreview3DCallback, pCbData);
			draw_list->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
		}

		// Colors setup dynamically from cvars
		int r = 255, g = 255, b = 255;
		if (PreviewGetCVarBool("spec_xray_common_color", true))
		{
			PreviewGetCVarColor("spec_xray_color", r, g, b, 255, 255, 255);
		}
		else
		{
			if (g_iPreviewTeam == 1)
				PreviewGetCVarColor("spec_xray_t_color", r, g, b, 235, 125, 35);
			else
				PreviewGetCVarColor("spec_xray_ct_color", r, g, b, 45, 155, 245);
		}
		int a = PreviewGetCVarInt("spec_xray_alpha", 220);

		// Calculate 3D oriented bounding box corners
		float rad = g_flPreviewYaw * (3.1415926535f / 180.0f);
		float cosY = cosf(rad);
		float sinY = sinf(rad);
		float fwd[3] = { cosY, sinY, 0.0f };
		float right[3] = { sinY, -cosY, 0.0f };

		float xMin = -16.0f, xMax = 16.0f;
		float yMin = -16.0f, yMax = 16.0f;
		float zMin = -36.0f, zMax = 36.0f;

		float localPts[8][3] = {
			{ xMin, yMin, zMin }, { xMax, yMin, zMin }, { xMax, yMax, zMin }, { xMin, yMax, zMin },
			{ xMin, yMin, zMax }, { xMax, yMin, zMax }, { xMax, yMax, zMax }, { xMin, yMax, zMax }
		};

		float worldBoxPts[8][3];
		ImVec2 scrBoxPts[8];
		bool validBoxPts[8];
		float boxCz[8];

		float outMinX = 99999.0f, outMaxX = -99999.0f;
		float outMinY = 99999.0f, outMaxY = -99999.0f;

		for (int i = 0; i < 8; i++)
		{
			worldBoxPts[i][0] = fwd[0] * localPts[i][0] + right[0] * localPts[i][1];
			worldBoxPts[i][1] = fwd[1] * localPts[i][0] + right[1] * localPts[i][1];
			worldBoxPts[i][2] = localPts[i][2];

			validBoxPts[i] = PreviewWorldToScreen(cam, worldBoxPts[i], scrBoxPts[i].x, scrBoxPts[i].y, boxCz[i]);
			if (validBoxPts[i])
			{
				if (scrBoxPts[i].x < outMinX) outMinX = scrBoxPts[i].x;
				if (scrBoxPts[i].x > outMaxX) outMaxX = scrBoxPts[i].x;
				if (scrBoxPts[i].y < outMinY) outMinY = scrBoxPts[i].y;
				if (scrBoxPts[i].y > outMaxY) outMaxY = scrBoxPts[i].y;
			}
		}

		float boxW = (outMaxX > outMinX) ? (outMaxX - outMinX) : (dynCanvasH * 0.28f);
		float boxH = (outMaxY > outMinY) ? (outMaxY - outMinY) : (dynCanvasH * 0.58f);
		float boxX = outMinX;
		float boxY = outMinY;

		// 2. Real Studio Bone Skeleton projected from 3D model bones
		if (PreviewGetCVarBool("spec_xray_skeleton", true) && g_PreviewPlayerModel.hasBones)
		{
			const auto& bm = g_PreviewPlayerModel.boneMap;
			int skelA = PreviewGetCVarInt("spec_xray_skeleton_alpha", 220);
			if (skelA <= 0) skelA = a;
			float skelTh = PreviewGetCVarFloat("spec_xray_skeleton_thick", 1.2f);
			if (skelTh < 0.3f) skelTh = 0.3f;
			float baseThick = skelTh * scale;
			float shadowOffset = (baseThick <= 0.8f) ? 0.6f : (baseThick <= 1.2f ? 0.9f : (baseThick <= 1.8f ? 1.3f : 1.6f));
			int shadowA = (skelA * 150) / 255;
			ImU32 skelShadow = IM_COL32(0, 0, 0, shadowA);
			ImU32 skelCol = IM_COL32(r, g, b, skelA);

			auto DrawSkelBone = [&](int bA, int bB) {
				if (bA < 0 || bA >= g_PreviewPlayerModel.pHdr->numbones ||
				    bB < 0 || bB >= g_PreviewPlayerModel.pHdr->numbones)
					return;

				float wA[3] = { g_PreviewPlayerModel.bonematrix[bA][0][3], g_PreviewPlayerModel.bonematrix[bA][1][3], g_PreviewPlayerModel.bonematrix[bA][2][3] };
				float wB[3] = { g_PreviewPlayerModel.bonematrix[bB][0][3], g_PreviewPlayerModel.bonematrix[bB][1][3], g_PreviewPlayerModel.bonematrix[bB][2][3] };

				float sx1, sy1, cz1, sx2, sy2, cz2;
				if (PreviewWorldToScreen(cam, wA, sx1, sy1, cz1) && PreviewWorldToScreen(cam, wB, sx2, sy2, cz2))
				{
					draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), skelShadow, baseThick + shadowOffset);
					draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), skelCol, baseThick);
				}
			};

			if (bm.head != -1)
			{
				float wHead[3] = { g_PreviewPlayerModel.bonematrix[bm.head][0][3], g_PreviewPlayerModel.bonematrix[bm.head][1][3], g_PreviewPlayerModel.bonematrix[bm.head][2][3] };
				float wHeadTop[3] = { wHead[0], wHead[1], wHead[2] + 7.0f };
				float sx1, sy1, cz1, sx2, sy2, cz2;
				if (PreviewWorldToScreen(cam, wHeadTop, sx1, sy1, cz1) && PreviewWorldToScreen(cam, wHead, sx2, sy2, cz2))
				{
					draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), skelShadow, baseThick + shadowOffset);
					draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), skelCol, baseThick);
				}
			}

			if (bm.head != -1 && bm.neck != -1) DrawSkelBone(bm.head, bm.neck);
			if (bm.neck != -1 && bm.spine3 != -1) DrawSkelBone(bm.neck, bm.spine3);
			if (bm.spine3 != -1 && bm.spine != -1) DrawSkelBone(bm.spine3, bm.spine);
			if (bm.spine != -1 && bm.pelvis != -1) DrawSkelBone(bm.spine, bm.pelvis);

			if (bm.l_shoulder != -1 && bm.neck != -1) DrawSkelBone(bm.l_shoulder, bm.neck);
			if (bm.r_shoulder != -1 && bm.neck != -1) DrawSkelBone(bm.r_shoulder, bm.neck);

			if (bm.l_shoulder != -1 && bm.l_upperarm != -1) DrawSkelBone(bm.l_shoulder, bm.l_upperarm);
			if (bm.l_upperarm != -1 && bm.l_forearm != -1) DrawSkelBone(bm.l_upperarm, bm.l_forearm);
			if (bm.l_forearm != -1 && bm.l_hand != -1) DrawSkelBone(bm.l_forearm, bm.l_hand);

			if (bm.r_shoulder != -1 && bm.r_upperarm != -1) DrawSkelBone(bm.r_shoulder, bm.r_upperarm);
			if (bm.r_upperarm != -1 && bm.r_forearm != -1) DrawSkelBone(bm.r_upperarm, bm.r_forearm);
			if (bm.r_forearm != -1 && bm.r_hand != -1) DrawSkelBone(bm.r_forearm, bm.r_hand);

			if (bm.pelvis != -1 && bm.l_thigh != -1) DrawSkelBone(bm.pelvis, bm.l_thigh);
			if (bm.l_thigh != -1 && bm.l_calf != -1) DrawSkelBone(bm.l_thigh, bm.l_calf);
			if (bm.l_calf != -1 && bm.l_foot != -1) DrawSkelBone(bm.l_calf, bm.l_foot);

			if (bm.pelvis != -1 && bm.r_thigh != -1) DrawSkelBone(bm.pelvis, bm.r_thigh);
			if (bm.r_thigh != -1 && bm.r_calf != -1) DrawSkelBone(bm.r_thigh, bm.r_calf);
			if (bm.r_calf != -1 && bm.r_foot != -1) DrawSkelBone(bm.r_calf, bm.r_foot);
		}

		// 3. Real 3D Head Hitbox & Highlight from mstudiobbox_t
		int headMode = PreviewGetCVarInt("spec_xray_head", 1);
		if (headMode > 0 && g_PreviewPlayerModel.hasBones)
		{
			int hr = r, hg = g, hb = b;
			if (PreviewGetCVarBool("spec_xray_head_custom_color", false))
			{
				PreviewGetCVarColor("spec_xray_head_color", hr, hg, hb, 255, 0, 0);
			}

			float headThick = (PreviewGetCVarFloat("spec_xray_thickness", 1.6f) * 0.85f) * scale;
			if (headThick < 0.5f) headThick = 0.5f;
			float headShadowOff = (headThick <= 0.8f) ? 0.6f : (headThick <= 1.2f ? 0.9f : 1.2f);

			int headBone = g_PreviewPlayerModel.boneMap.head;
			if (headBone < 0 || headBone >= g_PreviewPlayerModel.pHdr->numbones)
				headBone = 0;

			float hbbmin[3] = { -0.3f, -4.5f, -2.5f };
			float hbbmax[3] = {  8.0f,  4.5f,  2.5f };

			studiohdr_t* pHdr = g_PreviewPlayerModel.pHdr;
			if (pHdr->numhitboxes > 0 && pHdr->hitboxindex > 0)
			{
				mstudiobbox_t* pbboxes = (mstudiobbox_t*)(g_PreviewPlayerModel.fileData + pHdr->hitboxindex);
				for (int h = 0; h < pHdr->numhitboxes; h++)
				{
					if (pbboxes[h].group == 1) // HITGROUP_HEAD
					{
						headBone = pbboxes[h].bone;
						memcpy(hbbmin, pbboxes[h].bbmin, sizeof(hbbmin));
						memcpy(hbbmax, pbboxes[h].bbmax, sizeof(hbbmax));
						break;
					}
				}
			}

			float hCorners[8][3];
			ImVec2 scrHCorners[8];
			bool validHCorners[8];
			float hcz[8];

			for (int c = 0; c < 8; c++)
			{
				float lpt[3] = {
					(c & 1) ? hbbmax[0] : hbbmin[0],
					(c & 2) ? hbbmax[1] : hbbmin[1],
					(c & 4) ? hbbmax[2] : hbbmin[2]
				};
				VectorTransform(lpt, g_PreviewPlayerModel.bonematrix[headBone], hCorners[c]);
				validHCorners[c] = PreviewWorldToScreen(cam, hCorners[c], scrHCorners[c].x, scrHCorners[c].y, hcz[c]);
			}

			float hCenterLocal[3] = { (hbbmin[0] + hbbmax[0]) * 0.5f, (hbbmin[1] + hbbmax[1]) * 0.5f, (hbbmin[2] + hbbmax[2]) * 0.5f };
			float hCenterWorld[3];
			VectorTransform(hCenterLocal, g_PreviewPlayerModel.bonematrix[headBone], hCenterWorld);
			ImVec2 scrHCenter;
			float hCenterCz;
			bool validHCenter = PreviewWorldToScreen(cam, hCenterWorld, scrHCenter.x, scrHCenter.y, hCenterCz);

			// 3D Oriented Head Hitbox (modes 1 & 2)
			if (headMode == 1 || headMode == 2)
			{
				static const int hfaces[6][4] = {
					{ 0, 1, 3, 2 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 },
					{ 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 3, 7, 5 }
				};

				ImU32 faceCol = IM_COL32(hr, hg, hb, (a * 35) / 255);
				for (int f = 0; f < 6; f++)
				{
					int i0 = hfaces[f][0], i1 = hfaces[f][1], i2 = hfaces[f][2], i3 = hfaces[f][3];
					if (validHCorners[i0] && validHCorners[i1] && validHCorners[i2] && validHCorners[i3])
					{
						ImVec2 quad[4] = { scrHCorners[i0], scrHCorners[i1], scrHCorners[i2], scrHCorners[i3] };
						draw_list->AddConvexPolyFilled(quad, 4, faceCol);
					}
				}

				static const int hedges[12][2] = {
					{ 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 },
					{ 4, 5 }, { 5, 7 }, { 7, 6 }, { 6, 4 },
					{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
				};

				for (int e = 0; e < 12; e++)
				{
					int iA = hedges[e][0], iB = hedges[e][1];
					if (validHCorners[iA] && validHCorners[iB])
					{
						draw_list->AddLine(scrHCorners[iA], scrHCorners[iB], IM_COL32(0, 0, 0, (a * 170) / 255), headThick + headShadowOff);
						draw_list->AddLine(scrHCorners[iA], scrHCorners[iB], IM_COL32(hr, hg, hb, a), headThick);
					}
				}
			}

			// Glow Aura / Pip / Dot (modes 1, 3, 4)
			if (validHCenter)
			{
				float dx = hbbmax[0] - hbbmin[0];
				float dy = hbbmax[1] - hbbmin[1];
				float dz = hbbmax[2] - hbbmin[2];
				float headRadius = 0.5f * sqrtf(dx * dx + dy * dy + dz * dz);
				if (headRadius < 4.0f) headRadius = 6.5f;

				float ptUp[3] = { hCenterWorld[0], hCenterWorld[1], hCenterWorld[2] + headRadius };
				float scUpX, scUpY, scUpCz;
				float screenR = 7.0f * scale;
				if (PreviewWorldToScreen(cam, ptUp, scUpX, scUpY, scUpCz))
				{
					screenR = fabsf(scUpY - scrHCenter.y);
				}
				if (screenR < 4.0f * scale) screenR = 4.0f * scale;
				if (screenR > 35.0f * scale) screenR = 35.0f * scale;

				if (headMode == 1 || headMode == 3)
				{
					draw_list->AddCircleFilled(scrHCenter, screenR * 1.35f, IM_COL32(hr, hg, hb, (a * 35) / 255), 20);
					draw_list->AddCircleFilled(scrHCenter, screenR * 0.90f, IM_COL32(hr, hg, hb, (a * 55) / 255), 20);
					draw_list->AddCircle(scrHCenter, screenR + 1.0f, IM_COL32(0, 0, 0, (a * 170) / 255), 20, headThick + headShadowOff);
					draw_list->AddCircle(scrHCenter, screenR, IM_COL32(hr, hg, hb, a), 20, headThick);
					draw_list->AddCircleFilled(scrHCenter, 2.0f, IM_COL32(0, 0, 0, (a * 200) / 255));
					draw_list->AddCircleFilled(scrHCenter, 1.3f, IM_COL32(255, 255, 255, a));
				}
				else if (headMode == 4) // CS2 Precision Dot
				{
					float pipR = screenR * 0.55f;
					draw_list->AddCircle(scrHCenter, pipR + 1.0f, IM_COL32(0, 0, 0, (a * 190) / 255), 16, headThick + headShadowOff);
					draw_list->AddCircle(scrHCenter, pipR, IM_COL32(hr, hg, hb, a), 16, headThick);
					draw_list->AddCircleFilled(scrHCenter, 1.6f, IM_COL32(255, 255, 255, a));
				}
			}
		}

		// 4. Bounding Box & Overlays
		if (PreviewGetCVarBool("spec_xray_box", true))
		{
			float th = PreviewGetCVarFloat("spec_xray_thickness", 1.6f) * scale;
			if (th < 0.3f) th = 0.3f;
			float boxShadowOff = (th <= 0.8f) ? 0.6f : (th <= 1.2f ? 0.9f : (th <= 2.0f ? 1.3f : 1.7f));
			float outTh = th + boxShadowOff;
			ImU32 shadowCol = IM_COL32(0, 0, 0, (a * 160) / 255);
			ImU32 boxCol = IM_COL32(r, g, b, a);

			int bStyle = PreviewGetCVarInt("spec_xray_box_style", 0);
			int hpMode = PreviewGetCVarInt("spec_xray_health", 1);
			int fillAlpha = PreviewGetCVarInt("spec_xray_fill", 15);

			if (bStyle == 0) // 3D Box (Real 3D Rotated Parallelepiped)
			{
				if (hpMode == 2 || hpMode == 3)
				{
					float hpFrac = (g_iPreviewTeam == 1) ? 0.20f : 1.0f;
					float zHp = zMin + (zMax - zMin) * hpFrac;
					int hpFillAlpha = PreviewGetCVarInt("spec_xray_hp_fill_alpha", 25);
					int fillA = (hpFillAlpha * a) / 100;
					if (fillA < 5) fillA = 5;
					ImU32 hpFillCol = (hpFrac > 0.5f) ? IM_COL32(70, 215, 110, fillA) : (hpFrac > 0.25f ? IM_COL32(235, 175, 40, fillA) : IM_COL32(235, 55, 65, fillA));

					float hpLocalPts[8][3] = {
						{ xMin, yMin, zMin }, { xMax, yMin, zMin }, { xMax, yMax, zMin }, { xMin, yMax, zMin },
						{ xMin, yMin, zHp },  { xMax, yMin, zHp },  { xMax, yMax, zHp },  { xMin, yMax, zHp }
					};

					ImVec2 scrHp[8];
					bool validHp[8];
					float hpCz[8];
					for (int k = 0; k < 8; k++)
					{
						float w[3] = { fwd[0] * hpLocalPts[k][0] + right[0] * hpLocalPts[k][1],
						               fwd[1] * hpLocalPts[k][0] + right[1] * hpLocalPts[k][1],
						               hpLocalPts[k][2] };
						validHp[k] = PreviewWorldToScreen(cam, w, scrHp[k].x, scrHp[k].y, hpCz[k]);
					}

					static const int faceIndices[6][4] = {
						{ 1, 2, 6, 5 }, { 2, 3, 7, 6 }, { 3, 0, 4, 7 },
						{ 0, 1, 5, 4 }, { 4, 5, 6, 7 }, { 0, 3, 2, 1 }
					};

					float faceNormals[6][3] = {
						{  fwd[0],   fwd[1],   0.0f },
						{  right[0], right[1], 0.0f },
						{ -fwd[0],  -fwd[1],   0.0f },
						{ -right[0],-right[1], 0.0f },
						{  0.0f,     0.0f,     1.0f },
						{  0.0f,     0.0f,    -1.0f }
					};

					for (int f = 0; f < 6; f++)
					{
						int i0 = faceIndices[f][0], i1 = faceIndices[f][1], i2 = faceIndices[f][2], i3 = faceIndices[f][3];
						if (validHp[i0] && validHp[i1] && validHp[i2] && validHp[i3])
						{
							float dot = faceNormals[f][0] * (0.0f - cam.camPos[0]) +
							            faceNormals[f][1] * (0.0f - cam.camPos[1]) +
							            faceNormals[f][2] * (0.0f - cam.camPos[2]);
							if (dot < 0.0f)
							{
								draw_list->AddQuadFilled(scrHp[i0], scrHp[i1], scrHp[i2], scrHp[i3], hpFillCol);
							}
						}
					}

					if (hpFrac < 1.0f && validHp[4] && validHp[5] && validHp[6] && validHp[7])
					{
						ImU32 rimCol = (hpFrac > 0.5f) ? IM_COL32(70, 215, 110, (a * 180) / 255) : (hpFrac > 0.25f ? IM_COL32(235, 175, 40, (a * 180) / 255) : IM_COL32(235, 55, 65, (a * 180) / 255));
						draw_list->AddLine(scrHp[4], scrHp[5], rimCol, 1.2f);
						draw_list->AddLine(scrHp[5], scrHp[6], rimCol, 1.2f);
						draw_list->AddLine(scrHp[6], scrHp[7], rimCol, 1.2f);
						draw_list->AddLine(scrHp[7], scrHp[4], rimCol, 1.2f);
					}
				}

				static const int boxEdges[12][2] = {
					{ 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
					{ 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
					{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
				};

				for (int e = 0; e < 12; e++)
				{
					int i1 = boxEdges[e][0], i2 = boxEdges[e][1];
					if (validBoxPts[i1] && validBoxPts[i2])
					{
						draw_list->AddLine(scrBoxPts[i1], scrBoxPts[i2], shadowCol, th + boxShadowOff);
						draw_list->AddLine(scrBoxPts[i1], scrBoxPts[i2], boxCol, th);
					}
				}

				if (PreviewGetCVarBool("spec_xray_sight_line", true))
				{
					float headZ = 23.0f;
					float sA[3] = { fwd[0] * 16.0f, fwd[1] * 16.0f, headZ };
					float sB[3] = { fwd[0] * 45.0f, fwd[1] * 45.0f, headZ };
					float sx1, sy1, cz1, sx2, sy2, cz2;
					if (PreviewWorldToScreen(cam, sA, sx1, sy1, cz1) && PreviewWorldToScreen(cam, sB, sx2, sy2, cz2))
					{
						draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), shadowCol, th + boxShadowOff);
						draw_list->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), IM_COL32(255, 255, 255, a), th);
					}
				}
			}
			else
			{
				// 2D Box Styles
				if (fillAlpha > 0)
				{
					draw_list->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + boxW, boxY + boxH), IM_COL32(r, g, b, (fillAlpha * a) / 255));
				}

				if (bStyle == 1 || bStyle == 3) // Corners
				{
					int cLenVal = PreviewGetCVarInt("spec_xray_corner_len", 28);
					float cPct = (float)cLenVal / 100.0f;
					float len = boxW * cPct;
					if (len > boxW * 0.45f) len = boxW * 0.45f;
					if (len > boxH * 0.45f) len = boxH * 0.45f;

					if (bStyle == 3) // Glow
					{
						draw_list->AddRect(ImVec2(boxX - 2, boxY - 2), ImVec2(boxX + boxW + 2, boxY + boxH + 2), IM_COL32(r, g, b, (a * 50) / 255), 0, 0, th + boxShadowOff);
					}

					float out = 1.0f;
					draw_list->AddRectFilled(ImVec2(boxX - out, boxY - out), ImVec2(boxX + len + out, boxY + outTh), shadowCol);
					draw_list->AddRectFilled(ImVec2(boxX - out, boxY - out), ImVec2(boxX + outTh, boxY + len + out), shadowCol);
					draw_list->AddRectFilled(ImVec2(boxX + boxW - len - out, boxY - out), ImVec2(boxX + boxW + out, boxY + outTh), shadowCol);
					draw_list->AddRectFilled(ImVec2(boxX + boxW - th - out, boxY - out), ImVec2(boxX + boxW + out, boxY + len + out), shadowCol);

					draw_list->AddRectFilled(ImVec2(boxX - out, boxY + boxH - th - out), ImVec2(boxX + len + out, boxY + boxH + out), shadowCol);
					draw_list->AddRectFilled(ImVec2(boxX - out, boxY + boxH - len - out), ImVec2(boxX + outTh, boxY + boxH + out), shadowCol);
					draw_list->AddRectFilled(ImVec2(boxX + boxW - len - out, boxY + boxH - th - out), ImVec2(boxX + boxW + out, boxY + boxH + out), shadowCol);
					draw_list->AddRectFilled(ImVec2(boxX + boxW - th - out, boxY + boxH - len - out), ImVec2(boxX + boxW + out, boxY + boxH + out), shadowCol);

					draw_list->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + len, boxY + th), boxCol);
					draw_list->AddRectFilled(ImVec2(boxX, boxY), ImVec2(boxX + th, boxY + len), boxCol);
					draw_list->AddRectFilled(ImVec2(boxX + boxW - len, boxY), ImVec2(boxX + boxW, boxY + th), boxCol);
					draw_list->AddRectFilled(ImVec2(boxX + boxW - th, boxY), ImVec2(boxX + boxW, boxY + len), boxCol);

					draw_list->AddRectFilled(ImVec2(boxX, boxY + boxH - th), ImVec2(boxX + len, boxY + boxH), boxCol);
					draw_list->AddRectFilled(ImVec2(boxX, boxY + boxH - len), ImVec2(boxX + th, boxY + boxH), boxCol);
					draw_list->AddRectFilled(ImVec2(boxX + boxW - len, boxY + boxH - th), ImVec2(boxX + boxW, boxY + boxH), boxCol);
					draw_list->AddRectFilled(ImVec2(boxX + boxW - th, boxY + boxH - len), ImVec2(boxX + boxW, boxY + boxH), boxCol);
				}
				else if (bStyle == 2) // Full Rect
				{
					draw_list->AddRect(ImVec2(boxX - 1.0f, boxY - 1.0f), ImVec2(boxX + boxW + 1.0f, boxY + boxH + 1.0f), shadowCol, 0, 0, th + boxShadowOff);
					draw_list->AddRect(ImVec2(boxX, boxY), ImVec2(boxX + boxW, boxY + boxH), boxCol, 0, 0, th);
				}

				if (hpMode == 2 || hpMode == 3)
				{
					float hpFrac = (g_iPreviewTeam == 1) ? 0.20f : 1.0f;
					float fillH = boxH * hpFrac;
					float fillTop = boxY + (boxH - fillH);
					int hpFillAlpha = PreviewGetCVarInt("spec_xray_hp_fill_alpha", 25);
					int fillA = (hpFillAlpha * a) / 100;
					if (fillA < 5) fillA = 5;
					ImU32 hpFillCol = (hpFrac > 0.5f) ? IM_COL32(70, 215, 110, fillA) : (hpFrac > 0.25f ? IM_COL32(235, 175, 40, fillA) : IM_COL32(235, 55, 65, fillA));
					draw_list->AddRectFilled(ImVec2(boxX, fillTop), ImVec2(boxX + boxW, boxY + boxH), hpFillCol, 2.0f);
				}
			}
		}

		// 5. Feet screen anchor for tracer rays and snaplines
		float feetWorld[3] = { 0.0f, 0.0f, -36.0f };
		float feetSx, feetSy, feetCz;
		bool validFeet = PreviewWorldToScreen(cam, feetWorld, feetSx, feetSy, feetCz);
		float feetAnchorX = validFeet ? feetSx : center.x;
		float feetAnchorY = validFeet ? feetSy : (boxY + boxH);

		if (PreviewGetCVarBool("spec_xray_rays", false))
		{
			float rayStartX = p0.x + canvas_size.x * 0.5f;
			float rayStartY = p0.y + canvas_size.y;
			float rThick = 2.4f;
			bool bPinkRays = PreviewGetCVarBool("spec_xray_rays_human_pink", false);
			int rR = bPinkRays ? 255 : r;
			int rG = bPinkRays ? 75 : g;
			int rB = bPinkRays ? 145 : b;
			draw_list->AddLine(ImVec2(rayStartX, rayStartY), ImVec2(feetAnchorX, feetAnchorY), IM_COL32(0, 0, 0, (a * 140) / 255), rThick + 1.0f);
			draw_list->AddLine(ImVec2(rayStartX, rayStartY), ImVec2(feetAnchorX, feetAnchorY), IM_COL32(rR, rG, rB, (a * 210) / 255), rThick);
		}

		if (PreviewGetCVarBool("spec_xray_snaplines", false))
		{
			ImU32 snapCol = IM_COL32(r, g, b, (a * 90) / 255);
			draw_list->AddLine(ImVec2(p0.x + canvas_size.x * 0.5f, p1.y), ImVec2(feetAnchorX, feetAnchorY), snapCol, 1.2f);
		}

		// Left Health Bar
		int hpSetting = PreviewGetCVarInt("spec_xray_health", 1);
		if (hpSetting == 1 || hpSetting == 3)
		{
			float barW = 2.5f * scale;
			float barX = boxX - barW - 3.5f * scale;
			float barY = boxY;

			draw_list->AddRectFilled(ImVec2(barX - 0.5f, barY - 0.5f), ImVec2(barX + barW + 0.5f, barY + boxH + 0.5f), IM_COL32(10, 14, 20, (a * 210) / 255), 1.5f);
			float hpFrac = (g_iPreviewTeam == 1) ? 0.20f : 1.0f;
			float curBarH = boxH * hpFrac;
			float curBarY = barY + (boxH - curBarH);
			ImU32 hpColor = (hpFrac > 0.5f) ? IM_COL32(70, 215, 110, a) : (hpFrac > 0.25f ? IM_COL32(235, 175, 40, a) : IM_COL32(235, 55, 65, a));
			draw_list->AddRectFilled(ImVec2(barX, curBarY), ImVec2(barX + barW, barY + boxH), hpColor, 1.5f);
		}

		// Modern Esports Nickname Badge
		if (PreviewGetCVarBool("spec_xray_name", true))
		{
			const char* sampleName = (g_iPreviewTeam == 1) ? "s1mple" : "b1t";
			const char* sampleHp = (g_iPreviewTeam == 1) ? " 20" : " 100";
			int badgeStyle = PreviewGetCVarInt("spec_xray_badge_style", 0);

			ImVec2 nameSz = ImGui::CalcTextSize(sampleName);
			bool showHpNum = PreviewGetCVarBool("spec_xray_health_num", true);
			ImVec2 hpSz = showHpNum ? ImGui::CalcTextSize(sampleHp) : ImVec2(0, 0);

			float padX = 6.0f * scale;
			float padY = 2.0f * scale;
			float badgeW = nameSz.x + hpSz.x + padX * 2.0f + 3.0f * scale;
			float badgeH = nameSz.y + padY * 2.0f;
			float badgeX = (boxX + boxW * 0.5f) - badgeW * 0.5f;
			float badgeY = boxY - badgeH - 3.5f * scale;

			if (badgeStyle != 1) // 0=CS2 Modern, 2=Dark (1=Minimal has no card backing)
			{
				ImU32 bgU32 = (badgeStyle == 2) ? IM_COL32(6, 8, 12, (a * 225) / 255) : IM_COL32(12, 16, 24, (a * 190) / 255);
				draw_list->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeW, badgeY + badgeH), bgU32, 2.0f);
				draw_list->AddRectFilled(ImVec2(badgeX, badgeY), ImVec2(badgeX + 2.5f * scale, badgeY + badgeH), IM_COL32(r, g, b, a));
				draw_list->AddRect(ImVec2(badgeX, badgeY), ImVec2(badgeX + badgeW, badgeY + badgeH), IM_COL32(50, 65, 85, (a * 140) / 255), 2.0f, 0, 1.0f);
			}

			float textX = badgeX + padX + 2.0f * scale;
			float textY = badgeY + padY;
			draw_list->AddText(ImVec2(textX + 1.0f, textY + 1.0f), IM_COL32(0, 0, 0, (a * 190) / 255), sampleName);
			draw_list->AddText(ImVec2(textX, textY), IM_COL32(245, 248, 252, 255), sampleName);

			if (showHpNum)
			{
				float hpX = textX + nameSz.x;
				ImU32 hpNumCol = (g_iPreviewTeam == 1) ? IM_COL32(235, 55, 65, 255) : IM_COL32(70, 215, 110, 255);
				draw_list->AddText(ImVec2(hpX + 1.0f, textY + 1.0f), IM_COL32(0, 0, 0, (a * 190) / 255), sampleHp);
				draw_list->AddText(ImVec2(hpX, textY), hpNumCol, sampleHp);
			}
		}

		// Distance label
		if (PreviewGetCVarBool("spec_xray_distance", true))
		{
			const char* sampleDist = "14m";
			ImVec2 txtSz = ImGui::CalcTextSize(sampleDist);
			float padX = 4.0f * scale;
			float padY = 1.5f * scale;
			float dW = txtSz.x + padX * 2.0f;
			float dH = txtSz.y + padY * 2.0f;
			float dX = boxX + boxW - dW;
			float dY = boxY + boxH + 2.0f * scale;

			draw_list->AddRectFilled(ImVec2(dX, dY), ImVec2(dX + dW, dY + dH), IM_COL32(12, 16, 24, (a * 185) / 255), 2.0f);
			draw_list->AddRect(ImVec2(dX, dY), ImVec2(dX + dW, dY + dH), IM_COL32(55, 70, 90, (a * 130) / 255), 2.0f, 0, 1.0f);
			draw_list->AddText(ImVec2(dX + padX + 1.0f, dY + padY + 1.0f), IM_COL32(0, 0, 0, (a * 180) / 255), sampleDist);
			draw_list->AddText(ImVec2(dX + padX, dY + padY), IM_COL32(220, 228, 238, 255), sampleDist);
		}

		{
			float hintH = 18.0f * scale;
			draw_list->AddRectFilled(ImVec2(p0.x + 1.0f, p1.y - hintH - 1.0f),
			                         ImVec2(p1.x - 1.0f, p1.y - 1.0f),
			                         IM_COL32(8, 10, 14, 185));
			ImFont* regF = MasterTheme_GetFontRegular();
			if (!regF) regF = ImGui::GetFont();
			float fSz = ImMin(regF->FontSize, 12.5f * scale);
			Tac_DrawTruncatedText(draw_list, regF, fSz,
			                      ImVec2(p0.x + 8.0f * scale, p1.y - hintH + (hintH - fSz) * 0.5f - 1.0f),
			                      ImMax(10.0f, canvas_size.x - 16.0f * scale),
			                      IM_COL32(220, 226, 234, 220),
			                      Loc("ЛКМ: вращать | Колесо: зум | ПКМ: сброс", "LMB: Rotate | Wheel: Zoom | RMB: Reset"));
		}
		draw_list->PopClipRect();
	}

	// -------------------------------------------------------------------------
	// Interactive Controls Below Viewport Canvas
	// -------------------------------------------------------------------------
	ImGui::Dummy(ImVec2(1.0f, 4.0f * scale));

	// 1. Team Segmented (T | CT)
	{
		const char* teamItems[] = {
			Loc("Террорист (T)", "T (Terrorist)"),
			Loc("Спецназ (CT)", "CT (Counter)")
		};
		int teamIdx = (g_iPreviewTeam == 2) ? 1 : 0;
		if (Tac_Segmented("##preview_team", &teamIdx, teamItems, 2, 24.0f))
		{
			g_iPreviewTeam = (teamIdx == 1) ? 2 : 1;
			MasterMenu_MarkDirty(true);
		}
	}

	// 2. Model Tac_Combo
	{
		const char* modelOptionNames[] = {
			Loc("По умолчанию (по команде)", "Default (by team)"),
			"T: Leet (leet.mdl)",
			"T: Terror (terror.mdl)",
			"T: Guerilla (guerilla.mdl)",
			"T: Arctic (arctic.mdl)",
			"CT: Urban (urban.mdl)",
			"CT: GSG-9 (gsg9.mdl)",
			"CT: GIGN (gign.mdl)",
			"CT: SAS (sas.mdl)",
			"VIP (vip.mdl)",
			"Asuka (asuka.mdl)",
			Loc("Кастомная модель (.mdl)...", "Custom model (.mdl)...")
		};
		if (Tac_Combo(Loc("3D Модель предпросмотра", "Preview 3D Model"), &g_iPreviewModelChoice, modelOptionNames, 12))
		{
			if (g_iPreviewModelChoice == 11 && !g_szCustomModelPath[0])
			{
				StartModelAsyncDialog();
			}
			MasterMenu_MarkDirty(true);
		}
	}

	if (g_iPreviewModelChoice == 11)
	{
		float rowAvailW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
		float browseBtnW = 92.0f * scale;
		float rowH = 24.0f * scale;
		ImVec2 bPos = ImGui::GetCursorScreenPos();
		if (g_ModelAsyncDialog.bActive)
		{
			ImGui::TextColored(pal.Success, "%s", Loc("[Проводник открыт...]", "[Explorer opened...]"));
		}
		else
		{
			if (Tac_Button(Loc("Обзор...", "Browse..."), ImVec2(browseBtnW, rowH), TAC_BTN_SECONDARY))
			{
				StartModelAsyncDialog();
			}
		}

		const char* pFileName = g_szCustomModelPath[0] ? strrchr(g_szCustomModelPath, '\\') : NULL;
		if (!pFileName && g_szCustomModelPath[0]) pFileName = strrchr(g_szCustomModelPath, '/');
		if (pFileName) pFileName++;
		else pFileName = g_szCustomModelPath[0] ? g_szCustomModelPath : Loc("Файл не выбран", "No file selected");

		ImFont* regF = MasterTheme_GetFontRegular();
		if (!regF) regF = ImGui::GetFont();
		float txtX = bPos.x + browseBtnW + 8.0f * scale;
		float maxTxtW = ImMax(10.0f, rowAvailW - browseBtnW - 8.0f * scale);
		float txtY = bPos.y + (rowH - regF->FontSize) * 0.5f;
		ImDrawList* dl = ImGui::GetWindowDrawList();
		Tac_DrawTruncatedText(dl, regF, regF->FontSize, ImVec2(txtX, txtY), maxTxtW, ImGui::GetColorU32(pal.InkSoft), pFileName);
		if (g_szCustomModelPath[0] && ImGui::IsWindowHovered(ImGuiHoveredFlags_ForTooltip) &&
		    ImGui::IsMouseHoveringRect(ImVec2(txtX, bPos.y), ImVec2(bPos.x + rowAvailW, bPos.y + rowH)))
		{
			ImGui::BeginTooltip();
			ImGui::TextUnformatted(g_szCustomModelPath);
			ImGui::EndTooltip();
		}
	}

	// 3. Pose Tac_Segmented
	{
		const char* animNames[] = {
			Loc("Покой (Idle)", "Idle"),
			Loc("Ходьба (Walk)", "Walk"),
			Loc("Бег (Run)", "Run")
		};
		if (Tac_Segmented("##preview_anim", &g_iPreviewAnimMode, animNames, 3, 24.0f))
		{
			MasterMenu_MarkDirty(true);
		}
	}

	// 4. Zoom Tac_SliderFloat (reversed 190..70) + inline Reset (~72% / 28%)
	{
		float rowAvailW = ImMax(1.0f, ImGui::GetContentRegionAvail().x);
		float gap = 8.0f * scale;
		float btnW = floorf(rowAvailW * 0.28f);
		float sliderW = ImMax(40.0f * scale, rowAvailW - btnW - gap);
		ImVec2 rowStart = ImGui::GetCursorScreenPos();

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::BeginChild("##prev_zoom_wrap", ImVec2(sliderW, 42.0f * scale), ImGuiChildFlags_None,
		                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
		{
			if (Tac_SliderFloat(Loc("Дистанция камеры", "Camera Zoom"), &g_flPreviewCamDist, 190.0f, 70.0f, "%.0f u"))
			{
				MasterMenu_MarkDirty(false);
			}
			if (ImGui::IsItemDeactivatedAfterEdit())
			{
				MasterMenu_MarkDirty(true);
			}
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("%s", Loc("Также можно крутить колёсиком мыши над окном предпросмотра",
				                            "You can also scroll the mouse wheel over preview window"));
			}
		}
		ImGui::EndChild();
		ImGui::PopStyleVar();

		ImGui::SetCursorScreenPos(ImVec2(rowStart.x + sliderW + gap, rowStart.y + 14.0f * scale));
		if (Tac_Button(Loc("Сброс", "Reset"), ImVec2(btnW, 28.0f * scale), TAC_BTN_SECONDARY))
		{
			g_flPreviewCamDist = 125.0f;
			g_flPreviewYaw = 145.0f;
			MasterMenu_MarkDirty(true);
		}
		ImGui::SetCursorScreenPos(ImVec2(rowStart.x, rowStart.y + 42.0f * scale));
		ImGui::Dummy(ImVec2(1.0f, 0.0f));
	}

	// 5. Preview Background Tac_Segmented
	{
		const char* bgNames[] = {
			Loc("Тёмный", "Dark"),
			"Dust II",
			"Mirage",
			Loc("Сетка", "Grid")
		};
		if (Tac_Segmented("##preview_bg", &g_iPreviewBgType, bgNames, 4, 24.0f))
		{
			MasterMenu_MarkDirty(true);
		}
	}
}

// -----------------------------------------------------------------------------
// Config Save & Load for Player Preview Preferences
// -----------------------------------------------------------------------------
void PlayerPreview_LoadConfig(void)
{
	const char* szConfigPath = "cstrike/metahook/configs/master_menu.ini";
	FILE* fp = fopen(szConfigPath, "r");
	if (!fp) return;

	char line[256];
	while (fgets(line, sizeof(line), fp))
	{
		char key[64], val[192];
		if (sscanf(line, "%63[^=]=%191[^\r\n]", key, val) == 2)
		{
			if (!strcmp(key, "preview_team"))
				g_iPreviewTeam = atoi(val);
			else if (!strcmp(key, "preview_model"))
				g_iPreviewModelChoice = atoi(val);
			else if (!strcmp(key, "preview_anim"))
				g_iPreviewAnimMode = atoi(val);
			else if (!strcmp(key, "preview_bg"))
				g_iPreviewBgType = atoi(val);
			else if (!strcmp(key, "preview_dist"))
				g_flPreviewCamDist = (float)atof(val);
			else if (!strcmp(key, "preview_yaw"))
				g_flPreviewYaw = (float)atof(val);
			else if (!strcmp(key, "preview_custom_path"))
			{
				strncpy(g_szCustomModelPath, val, sizeof(g_szCustomModelPath) - 1);
				g_szCustomModelPath[sizeof(g_szCustomModelPath) - 1] = '\0';
			}
		}
	}
	fclose(fp);
}

void PlayerPreview_SaveConfig(void)
{
	MasterMenu_SaveConfig();
}

