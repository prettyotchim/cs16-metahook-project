#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <cl_entity.h>
#include <com_model.h>
#include <studio.h>
#include <r_studioint.h>
#include <GL/gl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <algorithm>

#include "plugins.h"
#include "valorant_hud.h"
#include "valorant_holo.h"
#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// GL constants not always declared in MinGW GL/gl.h (OpenGL 1.1)
#ifndef GL_TEXTURE0
#define GL_TEXTURE0                    0x84C0
#endif
#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE              0x84E0
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE               0x812F
#endif
#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM             0x8B8D
#endif
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER                 0x8D40
#endif
#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER            0x8CA8
#endif
#ifndef GL_DRAW_FRAMEBUFFER
#define GL_DRAW_FRAMEBUFFER            0x8CA9
#endif
#ifndef GL_FRAMEBUFFER_BINDING
#define GL_FRAMEBUFFER_BINDING         0x8CA6
#endif
#ifndef GL_READ_FRAMEBUFFER_BINDING
#define GL_READ_FRAMEBUFFER_BINDING    0x8CAA
#endif
#ifndef GL_COLOR_ATTACHMENT0
#define GL_COLOR_ATTACHMENT0           0x8CE0
#endif
#ifndef GL_FRAMEBUFFER_COMPLETE
#define GL_FRAMEBUFFER_COMPLETE        0x8CD5
#endif
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER                0x8892
#endif
#ifndef GL_ELEMENT_ARRAY_BUFFER
#define GL_ELEMENT_ARRAY_BUFFER        0x8893
#endif
#ifndef GL_ARRAY_BUFFER_BINDING
#define GL_ARRAY_BUFFER_BINDING        0x8894
#endif
#ifndef GL_ELEMENT_ARRAY_BUFFER_BINDING
#define GL_ELEMENT_ARRAY_BUFFER_BINDING 0x8895
#endif

#define HOLO_TEX_W 640
#define HOLO_TEX_H 320

// CVars
cvar_t *vh_holo_enable      = NULL;
cvar_t *vh_holo_hide_bottom = NULL;
cvar_t *vh_holo_depth_test  = NULL;
cvar_t *vh_holo_follow_mode = NULL;
cvar_t *vh_holo_knife_mode  = NULL;
cvar_t *vh_holo_scale       = NULL;
cvar_t *vh_holo_alpha       = NULL;
cvar_t *vh_holo_offset_x    = NULL;
cvar_t *vh_holo_offset_y    = NULL;
cvar_t *vh_holo_offset_z    = NULL;
cvar_t *vh_holo_tilt_yaw    = NULL;
cvar_t *vh_holo_tilt_pitch  = NULL;
cvar_t *vh_holo_show_ammo   = NULL;
cvar_t *vh_holo_show_hp     = NULL;
cvar_t *vh_holo_show_armor  = NULL;
cvar_t *vh_holo_show_wasd   = NULL;
cvar_t *vh_holo_show_spd    = NULL;
cvar_t *vh_holo_low_alert   = NULL;

// GL extension function pointers
typedef void   (APIENTRY *PFN_glGenFramebuffers_t)(GLsizei n, GLuint* ids);
typedef void   (APIENTRY *PFN_glDeleteFramebuffers_t)(GLsizei n, const GLuint* ids);
typedef void   (APIENTRY *PFN_glBindFramebuffer_t)(GLenum target, GLuint fb);
typedef void   (APIENTRY *PFN_glFramebufferTexture2D_t)(GLenum target, GLenum attachment, GLenum textarget, GLuint tex, GLint level);
typedef GLenum (APIENTRY *PFN_glCheckFramebufferStatus_t)(GLenum target);
typedef void   (APIENTRY *PFN_glUseProgram_t)(GLuint program);
typedef void   (APIENTRY *PFN_glActiveTexture_t)(GLenum texture);
typedef void   (APIENTRY *PFN_glBlendFuncSeparate_t)(GLenum srcRGB, GLenum dstRGB, GLenum srcAlpha, GLenum dstAlpha);
typedef void   (APIENTRY *PFN_glBindBuffer_t)(GLenum target, GLuint buffer);

static bool s_bGLProcsLoaded = false;
static PFN_glGenFramebuffers_t        pfnGenFramebuffers        = NULL;
static PFN_glDeleteFramebuffers_t     pfnDeleteFramebuffers     = NULL;
static PFN_glBindFramebuffer_t        pfnBindFramebuffer        = NULL;
static PFN_glFramebufferTexture2D_t   pfnFramebufferTexture2D   = NULL;
static PFN_glCheckFramebufferStatus_t pfnCheckFramebufferStatus = NULL;
static PFN_glUseProgram_t             pfnUseProgram             = NULL;
static PFN_glActiveTexture_t          pfnActiveTexture          = NULL;
static PFN_glBlendFuncSeparate_t      pfnBlendFuncSeparate      = NULL;
static PFN_glBindBuffer_t             pfnBindBuffer             = NULL;

static void EnsureHoloGLProcs(void)
{
	if (s_bGLProcsLoaded)
		return;
	s_bGLProcsLoaded = true;

	pfnGenFramebuffers = (PFN_glGenFramebuffers_t)wglGetProcAddress("glGenFramebuffers");
	if (!pfnGenFramebuffers) pfnGenFramebuffers = (PFN_glGenFramebuffers_t)wglGetProcAddress("glGenFramebuffersEXT");

	pfnDeleteFramebuffers = (PFN_glDeleteFramebuffers_t)wglGetProcAddress("glDeleteFramebuffers");
	if (!pfnDeleteFramebuffers) pfnDeleteFramebuffers = (PFN_glDeleteFramebuffers_t)wglGetProcAddress("glDeleteFramebuffersEXT");

	pfnBindFramebuffer = (PFN_glBindFramebuffer_t)wglGetProcAddress("glBindFramebuffer");
	if (!pfnBindFramebuffer) pfnBindFramebuffer = (PFN_glBindFramebuffer_t)wglGetProcAddress("glBindFramebufferEXT");

	pfnFramebufferTexture2D = (PFN_glFramebufferTexture2D_t)wglGetProcAddress("glFramebufferTexture2D");
	if (!pfnFramebufferTexture2D) pfnFramebufferTexture2D = (PFN_glFramebufferTexture2D_t)wglGetProcAddress("glFramebufferTexture2DEXT");

	pfnCheckFramebufferStatus = (PFN_glCheckFramebufferStatus_t)wglGetProcAddress("glCheckFramebufferStatus");
	if (!pfnCheckFramebufferStatus) pfnCheckFramebufferStatus = (PFN_glCheckFramebufferStatus_t)wglGetProcAddress("glCheckFramebufferStatusEXT");

	pfnUseProgram = (PFN_glUseProgram_t)wglGetProcAddress("glUseProgram");
	if (!pfnUseProgram) pfnUseProgram = (PFN_glUseProgram_t)wglGetProcAddress("glUseProgramObjectARB");

	pfnActiveTexture = (PFN_glActiveTexture_t)wglGetProcAddress("glActiveTexture");
	if (!pfnActiveTexture) pfnActiveTexture = (PFN_glActiveTexture_t)wglGetProcAddress("glActiveTextureARB");

	pfnBlendFuncSeparate = (PFN_glBlendFuncSeparate_t)wglGetProcAddress("glBlendFuncSeparate");
	if (!pfnBlendFuncSeparate) pfnBlendFuncSeparate = (PFN_glBlendFuncSeparate_t)wglGetProcAddress("glBlendFuncSeparateEXT");

	pfnBindBuffer = (PFN_glBindBuffer_t)wglGetProcAddress("glBindBuffer");
	if (!pfnBindBuffer) pfnBindBuffer = (PFN_glBindBuffer_t)wglGetProcAddress("glBindBufferARB");
}

// =========================================================================
// Standalone Dedicated Font Atlas (ASCII only, TexGlyphPadding=4 -> zero bleed!)
// =========================================================================
static ImFontAtlas* s_pHoloAtlas       = NULL;
static ImFont*      s_pHoloFontClip    = NULL;
static ImFont*      s_pHoloFontReserve = NULL;
static ImFont*      s_pHoloFontStat    = NULL;
static ImFont*      s_pHoloFontLabel   = NULL;
static GLuint       s_uiHoloFontTex    = 0;

static void DestroyHoloFontAtlas(void)
{
	if (s_uiHoloFontTex)
	{
		glDeleteTextures(1, &s_uiHoloFontTex);
		s_uiHoloFontTex = 0;
	}
	if (s_pHoloAtlas)
	{
		delete s_pHoloAtlas;
		s_pHoloAtlas = NULL;
	}
	s_pHoloFontClip = NULL;
	s_pHoloFontReserve = NULL;
	s_pHoloFontStat = NULL;
	s_pHoloFontLabel = NULL;
}

static bool EnsureHoloFontAtlas(void)
{
	if (s_pHoloAtlas && s_uiHoloFontTex && s_pHoloFontClip && s_pHoloFontLabel)
		return true;

	DestroyHoloFontAtlas();

	s_pHoloAtlas = new ImFontAtlas();
	s_pHoloAtlas->TexGlyphPadding = 4;

	ImFontConfig cfg;
	cfg.OversampleH = 2;
	cfg.OversampleV = 2;
	cfg.PixelSnapH = true;

	static const ImWchar kAsciiRanges[] = { 0x0020, 0x007E, 0 };

	s_pHoloFontClip    = s_pHoloAtlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\framd.ttf",    104.0f, &cfg, kAsciiRanges);
	s_pHoloFontReserve = s_pHoloAtlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\framd.ttf",     40.0f, &cfg, kAsciiRanges);
	s_pHoloFontStat    = s_pHoloAtlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\framd.ttf",     46.0f, &cfg, kAsciiRanges);
	s_pHoloFontLabel   = s_pHoloAtlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf",  24.0f, &cfg, kAsciiRanges);

	if (!s_pHoloFontClip || !s_pHoloFontLabel)
	{
		s_pHoloAtlas->AddFontDefault(&cfg);
		if (!s_pHoloFontClip)    s_pHoloFontClip    = s_pHoloAtlas->Fonts[0];
		if (!s_pHoloFontReserve) s_pHoloFontReserve = s_pHoloAtlas->Fonts[0];
		if (!s_pHoloFontStat)    s_pHoloFontStat    = s_pHoloAtlas->Fonts[0];
		if (!s_pHoloFontLabel)   s_pHoloFontLabel   = s_pHoloAtlas->Fonts[0];
	}
	if (!s_pHoloFontReserve) s_pHoloFontReserve = s_pHoloFontClip;
	if (!s_pHoloFontStat)    s_pHoloFontStat    = s_pHoloFontReserve;

	unsigned char* pixels = NULL;
	int w = 0, h = 0;
	s_pHoloAtlas->GetTexDataAsRGBA32(&pixels, &w, &h);
	if (!pixels || w <= 0 || h <= 0)
	{
		DestroyHoloFontAtlas();
		return false;
	}

	EnsureHoloGLProcs();
	GLint prevActiveTex = GL_TEXTURE0, prevTex = 0;
	GLint prevUnpackAlign = 4, prevUnpackRowLen = 0, prevUnpackSkipRows = 0, prevUnpackSkipPixels = 0;
	glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
	if (pfnActiveTexture && prevActiveTex != GL_TEXTURE0)
		pfnActiveTexture(GL_TEXTURE0);
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevUnpackAlign);
	glGetIntegerv(GL_UNPACK_ROW_LENGTH, &prevUnpackRowLen);
	glGetIntegerv(GL_UNPACK_SKIP_ROWS, &prevUnpackSkipRows);
	glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &prevUnpackSkipPixels);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);

	glGenTextures(1, &s_uiHoloFontTex);
	glBindTexture(GL_TEXTURE_2D, s_uiHoloFontTex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

	s_pHoloAtlas->SetTexID((ImTextureID)(intptr_t)s_uiHoloFontTex);

	glPixelStorei(GL_UNPACK_ALIGNMENT, prevUnpackAlign);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, prevUnpackRowLen);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, prevUnpackSkipRows);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, prevUnpackSkipPixels);
	glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);
	if (pfnActiveTexture && prevActiveTex != GL_TEXTURE0)
		pfnActiveTexture((GLenum)prevActiveTex);

	return (s_uiHoloFontTex != 0);
}

// =========================================================================
// Offscreen FBO state
// =========================================================================
static GLuint s_uiHoloFBO = 0;
static GLuint s_uiHoloTex = 0;
static bool   s_bTexReady = false;

struct HoloDirtyKey
{
	int clip;
	int reserve;
	int hp;
	int armor;
	int speed;
	int moveKeys;
	int weaponId;
	int maskFlags;
	GLuint fontTexId;
	bool valid;
};

static HoloDirtyKey s_LastKey = { 0 };

// =========================================================================
// 3x4 Row-major math helpers
// =========================================================================
struct Vec3
{
	float x, y, z;
};

static inline Vec3 V3(float x, float y, float z) { Vec3 v = { x, y, z }; return v; }
static inline Vec3 VAdd(Vec3 a, Vec3 b) { return V3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline Vec3 VSub(Vec3 a, Vec3 b) { return V3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline Vec3 VScale(Vec3 a, float s) { return V3(a.x * s, a.y * s, a.z * s); }
static inline float VDot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec3 VCross(Vec3 a, Vec3 b)
{
	return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline float VLen(Vec3 a) { return sqrtf(VDot(a, a)); }
static inline Vec3 VNorm(Vec3 a)
{
	float l = VLen(a);
	return (l > 1e-6f) ? VScale(a, 1.0f / l) : V3(0, 0, 0);
}

static inline Vec3 RotateAroundAxis(Vec3 v, Vec3 axis, float rad)
{
	axis = VNorm(axis);
	float c = cosf(rad);
	float s = sinf(rad);
	return VAdd(VAdd(VScale(v, c), VScale(VCross(axis, v), s)), VScale(axis, VDot(axis, v) * (1.0f - c)));
}

static void Mat3x4_Mul(const float a[3][4], const float b[3][4], float out[3][4])
{
	float tmp[3][4];
	for (int i = 0; i < 3; ++i)
	{
		for (int j = 0; j < 3; ++j)
			tmp[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
		tmp[i][3] = a[i][0] * b[0][3] + a[i][1] * b[1][3] + a[i][2] * b[2][3] + a[i][3];
	}
	memcpy(out, tmp, sizeof(tmp));
}

static void GLMat4_To_3x4(const GLfloat m[16], float out[3][4])
{
	for (int i = 0; i < 3; ++i)
	{
		out[i][0] = m[0 * 4 + i];
		out[i][1] = m[1 * 4 + i];
		out[i][2] = m[2 * 4 + i];
		out[i][3] = m[3 * 4 + i];
	}
}

static bool Mat3x4_Inv(const float m[3][4], float out[3][4])
{
	float a00 = m[0][0], a01 = m[0][1], a02 = m[0][2];
	float a10 = m[1][0], a11 = m[1][1], a12 = m[1][2];
	float a20 = m[2][0], a21 = m[2][1], a22 = m[2][2];

	float c00 =  (a11 * a22 - a12 * a21);
	float c01 = -(a10 * a22 - a12 * a20);
	float c02 =  (a10 * a21 - a11 * a20);

	float det = a00 * c00 + a01 * c01 + a02 * c02;
	if (fabsf(det) < 1e-8f)
		return false;

	float invDet = 1.0f / det;
	float r[3][3];
	r[0][0] = c00 * invDet;
	r[0][1] = -(a01 * a22 - a02 * a21) * invDet;
	r[0][2] =  (a01 * a12 - a02 * a11) * invDet;
	r[1][0] = c01 * invDet;
	r[1][1] =  (a00 * a22 - a02 * a20) * invDet;
	r[1][2] = -(a00 * a12 - a02 * a10) * invDet;
	r[2][0] = c02 * invDet;
	r[2][1] = -(a00 * a21 - a01 * a20) * invDet;
	r[2][2] =  (a00 * a11 - a01 * a10) * invDet;

	for (int i = 0; i < 3; ++i)
	{
		out[i][0] = r[i][0];
		out[i][1] = r[i][1];
		out[i][2] = r[i][2];
		out[i][3] = -(r[i][0] * m[0][3] + r[i][1] * m[1][3] + r[i][2] * m[2][3]);
	}
	return true;
}

static inline Vec3 Mat3x4_MulPoint(const float m[3][4], Vec3 p)
{
	return V3(
		m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3],
		m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3],
		m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3]
	);
}

static inline Vec3 Mat3x4_MulVec(const float m[3][4], Vec3 v)
{
	return V3(
		m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
		m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
		m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z
	);
}

// =========================================================================
// Rig Classifier & Weapon-Body Anchor Picker
// =========================================================================
static void LowerCopy(const char* src, char* dst, size_t dstSize)
{
	if (!src || dstSize == 0)
	{
		if (dstSize > 0) dst[0] = '\0';
		return;
	}
	size_t i = 0;
	for (; i + 1 < dstSize && src[i]; ++i)
		dst[i] = (char)tolower((unsigned char)src[i]);
	dst[i] = '\0';
}

static bool IsKnifeModelOrWeapon(int weaponId, const char* mdlName)
{
	if (weaponId == 29)
		return true;
	if (!mdlName || !mdlName[0])
		return false;
	char low[128];
	LowerCopy(mdlName, low, sizeof(low));
	return (strstr(low, "knife") != NULL || strstr(low, "katana") != NULL);
}

static bool IsExcludedWeaponBodyBone(const char* lowName)
{
	static const char* const kSkip[] = {
		"hand", "arm", "elbow", "shoulder", "clavicle", "forearm", "upperarm", "wrist",
		"finger", "thumb", "index", "middle", "ring", "pinky", "twist", "sleeve",
		"mag", "clip", "slide", "bolt", "charging", "trigger", "hammer", "bullet",
		"shell", "charm", "muzzle", "ejector", "spine", "pelvis", "neck", "head",
		"bip01", "root", "skeleton", "wing", "gunbuddy", "battery"
	};
	for (size_t i = 0; i < sizeof(kSkip) / sizeof(kSkip[0]); ++i)
	{
		if (strstr(lowName, kSkip[i]) != NULL)
			return true;
	}
	return false;
}

static int PickWeaponBodyByVertexCount(const studiohdr_t* hdr)
{
	if (!hdr || hdr->numbones <= 0 || hdr->numbones > 128 || hdr->numbodyparts <= 0 || hdr->length <= 244)
		return -1;

	const unsigned char* base = (const unsigned char*)hdr;
	const unsigned char* end = base + hdr->length;
	const mstudiobone_t* bones = (const mstudiobone_t*)(base + hdr->boneindex);
	const mstudiobodyparts_t* bps = (const mstudiobodyparts_t*)(base + hdr->bodypartindex);
	if ((const unsigned char*)(bones + hdr->numbones) > end)
		return -1;
	if ((const unsigned char*)(bps + hdr->numbodyparts) > end)
		return -1;

	int vertCounts[128];
	memset(vertCounts, 0, sizeof(vertCounts));

	for (int bp = 0; bp < hdr->numbodyparts; ++bp)
	{
		if (bps[bp].nummodels <= 0 || bps[bp].modelindex <= 0)
			continue;
		const mstudiomodel_t* mods = (const mstudiomodel_t*)(base + bps[bp].modelindex);
		if ((const unsigned char*)(mods + bps[bp].nummodels) > end)
			continue;
		for (int m = 0; m < bps[bp].nummodels; ++m)
		{
			int nv = mods[m].numverts;
			if (nv <= 0 || mods[m].vertinfoindex <= 0)
				continue;
			const unsigned char* vinfo = base + mods[m].vertinfoindex;
			if (vinfo + nv > end)
				continue;
			for (int k = 0; k < nv; ++k)
			{
				int b = vinfo[k];
				if (b >= 0 && b < hdr->numbones)
					vertCounts[b]++;
			}
		}
	}

	int bestBone = -1;
	int bestCount = 0;
	char name[64];
	for (int i = 0; i < hdr->numbones; ++i)
	{
		if (vertCounts[i] <= bestCount)
			continue;
		LowerCopy(bones[i].name, name, sizeof(name));
		if (IsExcludedWeaponBodyBone(name))
			continue;
		bestCount = vertCounts[i];
		bestBone = i;
	}
	return (bestCount >= 20) ? bestBone : -1;
}

static int FindExactBone(const studiohdr_t* hdr, const char* const* keys, size_t count)
{
	const mstudiobone_t* bones = (const mstudiobone_t*)((const unsigned char*)hdr + hdr->boneindex);
	char name[64];
	for (size_t k = 0; k < count; ++k)
	{
		for (int i = 0; i < hdr->numbones; ++i)
		{
			LowerCopy(bones[i].name, name, sizeof(name));
			if (strcmp(name, keys[k]) == 0)
				return i;
		}
	}
	return -1;
}

static int PickAnchorBone(const studiohdr_t* hdr, int weaponId, const char* mdlName, int knifeMode)
{
	if (!hdr || hdr->numbones <= 0 || hdr->numbones > 128)
		return 0;

	const mstudiobone_t* bones = (const mstudiobone_t*)((const unsigned char*)hdr + hdr->boneindex);
	char name[64];

	static const char* const kRHandKeys[] = {
		"v_weapon.bip01_r_hand", "r_hand", "bip01 r hand", "fvarm-bone r hand", "right hand", "bone_righthand"
	};
	static const char* const kLHandKeys[] = {
		"v_weapon.bip01_l_hand", "l_hand", "bip01 l hand", "fvarm-bone l hand", "left hand", "bone_lefthand"
	};
	static const char* const kKnifeKeys[] = {
		"v_weapon.knife", "root2", "masterweapon", "r_weaponmaster"
	};
	static const char* const kValKeys[] = {
		"root2", "masterweapon", "r_weaponmaster"
	};

	bool isKnife = IsKnifeModelOrWeapon(weaponId, mdlName);
	if (isKnife)
	{
		if (knifeMode == 1) // Right hand
		{
			int b = FindExactBone(hdr, kRHandKeys, sizeof(kRHandKeys) / sizeof(kRHandKeys[0]));
			if (b >= 0) return b;
		}
		else if (knifeMode == 2) // Left hand
		{
			int b = FindExactBone(hdr, kLHandKeys, sizeof(kLHandKeys) / sizeof(kLHandKeys[0]));
			if (b >= 0) return b;
		}
		// Mode 0 (Knife bone) or fallback
		int bk = FindExactBone(hdr, kKnifeKeys, sizeof(kKnifeKeys) / sizeof(kKnifeKeys[0]));
		if (bk >= 0) return bk;
		int bv = PickWeaponBodyByVertexCount(hdr);
		if (bv >= 0) return bv;
		int br = FindExactBone(hdr, kRHandKeys, sizeof(kRHandKeys) / sizeof(kRHandKeys[0]));
		return (br >= 0) ? br : 0;
	}

	// Non-knife Priority 1: CS:GO/CS2 v_weapon.*_parent (skip magazines, slides, bullets, charms)
	for (int i = 0; i < hdr->numbones; ++i)
	{
		LowerCopy(bones[i].name, name, sizeof(name));
		if (strncmp(name, "v_weapon.", 9) == 0 && strstr(name, "_parent") != NULL)
		{
			if (!strstr(name, "mag") && !strstr(name, "slide") && !strstr(name, "bullet") &&
			    !strstr(name, "shell") && !strstr(name, "charm") && !strstr(name, "clip"))
			{
				return i;
			}
		}
	}

	// Priority 2: Valorant / custom rig weapon body root (Root2, MasterWeapon, R_WeaponMaster)
	int bVal = FindExactBone(hdr, kValKeys, sizeof(kValKeys) / sizeof(kValKeys[0]));
	if (bVal >= 0) return bVal;

	// Priority 3: Classic CS 1.6 skins -> pick the REAL WEAPON BODY bone by vertex count
	// (hits Bone_AK47, Bone02, Bone03, BONE_SteyrTMP, Bone47, Bone52, Bone01, m3_dragon — NOT the bolt-racking hand!)
	int bBody = PickWeaponBodyByVertexCount(hdr);
	if (bBody >= 0) return bBody;

	// Priority 4: Fallback right hand
	int bRH = FindExactBone(hdr, kRHandKeys, sizeof(kRHandKeys) / sizeof(kRHandKeys[0]));
	if (bRH >= 0) return bRH;

	return 0;
}

static int FindIdleSequence(const studiohdr_t* hdr)
{
	if (!hdr || hdr->numseq <= 0 || hdr->seqindex <= 0 || hdr->length <= 244)
		return 0;
	const unsigned char* base = (const unsigned char*)hdr;
	const unsigned char* end = base + hdr->length;
	const mstudioseqdesc_t* seqs = (const mstudioseqdesc_t*)(base + hdr->seqindex);
	if ((const unsigned char*)(seqs + hdr->numseq) > end)
		return 0;

	char lbl[64];
	for (int s = 0; s < hdr->numseq; ++s)
	{
		LowerCopy(seqs[s].label, lbl, sizeof(lbl));
		if (strcmp(lbl, "idle") == 0 || strcmp(lbl, "idle1") == 0)
			return s;
	}
	for (int s = 0; s < hdr->numseq; ++s)
	{
		LowerCopy(seqs[s].label, lbl, sizeof(lbl));
		if (strstr(lbl, "idle") != NULL)
			return s;
	}
	return 0;
}

static bool IsIdleSequence(const studiohdr_t* hdr, int seqIdx, int idleSeq)
{
	if (seqIdx == idleSeq)
		return true;
	if (!hdr || seqIdx < 0 || seqIdx >= hdr->numseq || hdr->seqindex <= 0)
		return false;
	const mstudioseqdesc_t* seqs = (const mstudioseqdesc_t*)((const unsigned char*)hdr + hdr->seqindex);
	char lbl[64];
	LowerCopy(seqs[seqIdx].label, lbl, sizeof(lbl));
	if (strstr(lbl, "idle") != NULL)
		return true;
	return false;
}

// =========================================================================
// Weapon Class Placement & Calibration Cache
// =========================================================================
static void GetWeaponBasePlacement(int weaponId, bool isKnife, bool isRightHand, float& outNdcX, float& outNdcY, float& outHalfFracW)
{
	float sign = isRightHand ? 1.0f : -1.0f;

	if (isKnife || weaponId == 4 || weaponId == 6 || weaponId == 9 || weaponId == 25 || weaponId == 29)
	{
		outNdcX = sign * 0.27f;
		outNdcY = -0.36f;
		outHalfFracW = 0.128f;
		return;
	}

	switch (weaponId)
	{
	// Pistols — sit slightly higher & closer to screen center
	case 1:  // P228
	case 10: // Elite
	case 11: // FiveSeven
	case 16: // USP
	case 17: // Glock18
	case 26: // Deagle
		outNdcX = sign * 0.29f;
		outNdcY = -0.35f;
		outHalfFracW = 0.138f;
		break;

	// Rifles, SMGs, Snipers, Shotguns, M249
	default:
		outNdcX = sign * 0.34f;
		outNdcY = -0.39f;
		outHalfFracW = 0.150f;
		break;
	}
}

static int GetWeaponMaxClip(int weaponId)
{
	switch (weaponId)
	{
	case 1:  return 13;  // P228
	case 3:  return 10;  // Scout
	case 5:  return 7;   // XM1014
	case 7:  return 30;  // MAC10
	case 8:  return 30;  // AUG
	case 10: return 30;  // Elite
	case 11: return 20;  // FiveSeven
	case 12: return 25;  // UMP45
	case 13: return 30;  // SG550
	case 14: return 35;  // Galil
	case 15: return 25;  // FAMAS
	case 16: return 12;  // USP
	case 17: return 20;  // Glock18
	case 18: return 10;  // AWP
	case 19: return 30;  // MP5
	case 20: return 100; // M249
	case 21: return 8;   // M3
	case 22: return 30;  // M4A1
	case 23: return 30;  // TMP
	case 24: return 20;  // G3SG1
	case 26: return 7;   // Deagle
	case 27: return 30;  // SG552
	case 28: return 30;  // AK47
	case 30: return 50;  // P90
	default: return 0;
	}
}

struct HoloModelCacheEntry
{
	bool valid;
	bool idleRefined;
	char modelName[128];
	int weaponId;
	bool isKnife;
	bool isRightHand;
	int aspectKey;
	int knifeModeKey;
	int anchorBone;
	int idleSeq;
	int settledIdleFrames;
	Vec3 localCenter;
	Vec3 localRight;
	Vec3 localUp;
	Vec3 localFwd;
	float baseHW;
	float baseHH;
	float scaleUnit;
};

#define MAX_HOLO_MODEL_CACHE 64
static HoloModelCacheEntry s_ModelCache[MAX_HOLO_MODEL_CACHE];
static int s_ModelCacheCount = 0;
static int s_ModelCacheNextSlot = 0;

struct HoloCapturedFrame
{
	bool valid;
	bool hasBone;
	bool isKnife;
	float captureTime;
	int cacheIdx;
	int weaponId;
	bool isRightHand;
	GLfloat projMat[16];
	GLfloat mvMat[16];
	GLdouble depthRange[2];
	GLint viewport[4];
	float boneMat[3][4];
};

static HoloCapturedFrame s_HoloFrame = { 0 };
static float s_flLastFrameMarker = -1000.0f;
static int s_iCaptureSeqCounter = 0;
static int s_iRenderedSeqCounter = -1;

// Smooth roll state for optional follow_mode == 1 (stabilized roll)
static Vec3 s_SmoothedUp = { 0.0f, 1.0f, 0.0f };
static bool s_bSmoothedUpInit = false;
static float s_flLastRenderTime = 0.0f;

static bool IsRightHandEnabled(void)
{
	static cvar_t* s_pRH = NULL;
	if (!s_pRH && gEngfuncs.pfnGetCvarPointer)
		s_pRH = gEngfuncs.pfnGetCvarPointer("cl_righthand");
	return (!s_pRH || s_pRH->value != 0.0f);
}

static int GetKnifeMode(void)
{
	if (!vh_holo_knife_mode)
		return 3;
	int m = (int)vh_holo_knife_mode->value;
	if (m < 0) m = 0;
	if (m > 3) m = 3;
	return m;
}

static bool IsPlayerThirdPerson(void)
{
	if (gExportfuncs.CL_IsThirdPerson)
		return (gExportfuncs.CL_IsThirdPerson() != 0);
	return false;
}

static bool IsSnowballActiveQuick(void)
{
	if (!g_HUDState.snowball.active)
		return false;
	float curTime = gEngfuncs.GetClientTime();
	return (curTime - g_HUDState.snowball.lastUpdateTime < 3.0f);
}

static bool IsHoloMasterAllowed(void)
{
	if (!vh_enable || vh_enable->value <= 0.0f)
		return false;
	if (!vh_holo_enable || vh_holo_enable->value <= 0.0f)
		return false;
	if (!g_HUDState.isAlive || g_HUDState.isSpectating)
		return false;
	if (ValorantEndScreen_IsActive() || ValorantMapVote_IsActive())
		return false;
	if (g_HUDState.fov > 0.0f && g_HUDState.fov < 85.0f)
		return false;
	if (IsPlayerThirdPerson())
		return false;
	if (IsSnowballActiveQuick())
		return false;
	return true;
}

static int FindOrCreateModelCache(const char* modelName, int weaponId, bool isKnife, bool isRightHand, int aspectKey, int knifeModeKey)
{
	for (int i = 0; i < s_ModelCacheCount; ++i)
	{
		if (s_ModelCache[i].valid &&
		    s_ModelCache[i].isRightHand == isRightHand &&
		    s_ModelCache[i].weaponId == weaponId &&
		    s_ModelCache[i].aspectKey == aspectKey &&
		    s_ModelCache[i].knifeModeKey == knifeModeKey &&
		    strcmp(s_ModelCache[i].modelName, modelName) == 0)
		{
			return i;
		}
	}

	int slot;
	if (s_ModelCacheCount < MAX_HOLO_MODEL_CACHE)
	{
		slot = s_ModelCacheCount++;
	}
	else
	{
		slot = s_ModelCacheNextSlot;
		s_ModelCacheNextSlot = (s_ModelCacheNextSlot + 1) % MAX_HOLO_MODEL_CACHE;
	}

	memset(&s_ModelCache[slot], 0, sizeof(s_ModelCache[slot]));
	strncpy(s_ModelCache[slot].modelName, modelName, sizeof(s_ModelCache[slot].modelName) - 1);
	s_ModelCache[slot].weaponId = weaponId;
	s_ModelCache[slot].isKnife = isKnife;
	s_ModelCache[slot].isRightHand = isRightHand;
	s_ModelCache[slot].aspectKey = aspectKey;
	s_ModelCache[slot].knifeModeKey = knifeModeKey;
	s_ModelCache[slot].anchorBone = -1;
	s_ModelCache[slot].idleSeq = -1;
	s_ModelCache[slot].valid = true;
	return slot;
}

static bool CalibrateFromSettledIdle(
	HoloModelCacheEntry& entry,
	int anchorBone,
	const float boneWorldMat[3][4],
	const GLfloat mvMat[16],
	const GLfloat projMat[16])
{
	float mv3x4[3][4], bvIdle[3][4];
	GLMat4_To_3x4(mvMat, mv3x4);
	Mat3x4_Mul(mv3x4, boneWorldMat, bvIdle);

	float dBone = -bvIdle[2][3];
	if (dBone < 2.0f || dBone > 600.0f || !isfinite(dBone))
		return false;

	float dTarget = dBone * 0.88f;
	if (dTarget < 3.0f) dTarget = 3.0f;
	if (dTarget > 300.0f) dTarget = 300.0f;

	float ndcX = 0.34f, ndcY = -0.39f, halfFracW = 0.150f;
	GetWeaponBasePlacement(entry.weaponId, entry.isKnife, entry.isRightHand, ndcX, ndcY, halfFracW);

	float px = projMat[0];
	float py = projMat[5];
	if (px < 0.05f || py < 0.05f)
		return false;

	Vec3 targetView = V3(
		ndcX * dTarget / px,
		ndcY * dTarget / py,
		-dTarget
	);

	float hw = halfFracW * dTarget / px;
	float hh = hw * ((float)HOLO_TEX_H / (float)HOLO_TEX_W);

	float invBVIdle[3][4];
	if (!Mat3x4_Inv(bvIdle, invBVIdle))
		return false;

	entry.anchorBone  = anchorBone;
	entry.localCenter = Mat3x4_MulPoint(invBVIdle, targetView);
	entry.localRight  = Mat3x4_MulVec(invBVIdle, V3(1.0f, 0.0f, 0.0f));
	entry.localUp     = Mat3x4_MulVec(invBVIdle, V3(0.0f, 1.0f, 0.0f));
	entry.localFwd    = Mat3x4_MulVec(invBVIdle, V3(0.0f, 0.0f, 1.0f));
	entry.baseHW      = hw;
	entry.baseHH      = hh;
	entry.scaleUnit   = hw * 0.14f;
	entry.idleRefined = true;
	return true;
}

// =========================================================================
// Public Lifecycle & CVar Registration
// =========================================================================
void ValorantHolo_RegisterCVars(cvar_t* (*pfnReg)(const char*, const char*, int))
{
	if (!pfnReg)
		return;
	vh_holo_enable      = pfnReg("vh_holo_enable",      "1",    FCVAR_ARCHIVE);
	vh_holo_hide_bottom = pfnReg("vh_holo_hide_bottom", "1",    FCVAR_ARCHIVE);
	vh_holo_depth_test  = pfnReg("vh_holo_depth_test",  "1",    FCVAR_ARCHIVE);
	vh_holo_follow_mode = pfnReg("vh_holo_follow_mode", "0",    FCVAR_ARCHIVE);
	vh_holo_knife_mode  = pfnReg("vh_holo_knife_mode",  "3",    FCVAR_ARCHIVE);
	vh_holo_scale       = pfnReg("vh_holo_scale",       "1.0",  FCVAR_ARCHIVE);
	vh_holo_alpha       = pfnReg("vh_holo_alpha",       "0.96", FCVAR_ARCHIVE);
	vh_holo_offset_x    = pfnReg("vh_holo_offset_x",    "0.0",  FCVAR_ARCHIVE);
	vh_holo_offset_y    = pfnReg("vh_holo_offset_y",    "0.0",  FCVAR_ARCHIVE);
	vh_holo_offset_z    = pfnReg("vh_holo_offset_z",    "0.0",  FCVAR_ARCHIVE);
	vh_holo_tilt_yaw    = pfnReg("vh_holo_tilt_yaw",    "18.0", FCVAR_ARCHIVE);
	vh_holo_tilt_pitch  = pfnReg("vh_holo_tilt_pitch",  "-4.0", FCVAR_ARCHIVE);
	vh_holo_show_ammo   = pfnReg("vh_holo_show_ammo",   "1",    FCVAR_ARCHIVE);
	vh_holo_show_hp     = pfnReg("vh_holo_show_hp",     "1",    FCVAR_ARCHIVE);
	vh_holo_show_armor  = pfnReg("vh_holo_show_armor",  "1",    FCVAR_ARCHIVE);
	vh_holo_show_wasd   = pfnReg("vh_holo_show_wasd",   "1",    FCVAR_ARCHIVE);
	vh_holo_show_spd    = pfnReg("vh_holo_show_spd",    "1",    FCVAR_ARCHIVE);
	vh_holo_low_alert   = pfnReg("vh_holo_low_alert",   "1",    FCVAR_ARCHIVE);
}

static void DestroyHoloFBO(void)
{
	EnsureHoloGLProcs();
	if (s_uiHoloFBO && pfnDeleteFramebuffers)
	{
		pfnDeleteFramebuffers(1, &s_uiHoloFBO);
		s_uiHoloFBO = 0;
	}
	if (s_uiHoloTex)
	{
		glDeleteTextures(1, &s_uiHoloTex);
		s_uiHoloTex = 0;
	}
	s_bTexReady = false;
	memset(&s_LastKey, 0, sizeof(s_LastKey));
}

static bool EnsureHoloFBO(void)
{
	EnsureHoloGLProcs();
	if (!pfnGenFramebuffers || !pfnBindFramebuffer || !pfnFramebufferTexture2D || !pfnCheckFramebufferStatus)
		return false;

	if (s_uiHoloFBO && s_uiHoloTex)
		return true;

	DestroyHoloFBO();

	GLint prevTex = 0, prevDrawFBO = 0, prevReadFBO = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevDrawFBO);
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevReadFBO);

	unsigned char* zeroBuf = (unsigned char*)calloc(HOLO_TEX_W * HOLO_TEX_H * 4, 1);

	glGenTextures(1, &s_uiHoloTex);
	glBindTexture(GL_TEXTURE_2D, s_uiHoloTex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, HOLO_TEX_W, HOLO_TEX_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, zeroBuf);

	if (zeroBuf)
		free(zeroBuf);

	pfnGenFramebuffers(1, &s_uiHoloFBO);
	pfnBindFramebuffer(GL_FRAMEBUFFER, s_uiHoloFBO);
	pfnFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_uiHoloTex, 0);

	GLenum status = pfnCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (prevDrawFBO == prevReadFBO)
		pfnBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevDrawFBO);
	else
	{
		pfnBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prevDrawFBO);
		pfnBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)prevReadFBO);
	}
	glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);

	if (status != GL_FRAMEBUFFER_COMPLETE)
	{
		DestroyHoloFBO();
		return false;
	}
	return true;
}

void ValorantHolo_Init(void)
{
	memset(&s_HoloFrame, 0, sizeof(s_HoloFrame));
	memset(s_ModelCache, 0, sizeof(s_ModelCache));
	s_ModelCacheCount = 0;
	s_ModelCacheNextSlot = 0;
	s_bSmoothedUpInit = false;
	memset(&s_LastKey, 0, sizeof(s_LastKey));
}

void ValorantHolo_VidInit(void)
{
	DestroyHoloFBO();
	DestroyHoloFontAtlas();
	memset(&s_HoloFrame, 0, sizeof(s_HoloFrame));
	memset(s_ModelCache, 0, sizeof(s_ModelCache));
	s_ModelCacheCount = 0;
	s_ModelCacheNextSlot = 0;
	s_bSmoothedUpInit = false;
}

void ValorantHolo_Shutdown(void)
{
	DestroyHoloFBO();
	DestroyHoloFontAtlas();
	memset(&s_HoloFrame, 0, sizeof(s_HoloFrame));
}

bool ValorantHolo_ShouldHideBottomHUD(void)
{
	if (!IsHoloMasterAllowed())
		return false;
	if (!vh_holo_hide_bottom || vh_holo_hide_bottom->value <= 0.0f)
		return false;
	if (!s_HoloFrame.valid || !s_bTexReady)
		return false;
	float curTime = gEngfuncs.GetClientTime();
	return (curTime - s_HoloFrame.captureTime < 0.25f);
}

// =========================================================================
// Studio Hook Capture (runs inside VH_Hook_StudioDrawPoints with live csldr matrices)
// =========================================================================
void ValorantHolo_CaptureFromStudioDrawPoints(void* pStudioRenderer, struct engine_studio_api_s* pEngineStudio)
{
	if (!IsHoloMasterAllowed() || !pEngineStudio || !pEngineStudio->StudioGetBoneTransform)
		return;

	cl_entity_t* pViewModel = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
	if (!pViewModel || !pViewModel->model)
		return;

	cl_entity_t* pCurEnt = pEngineStudio->GetCurrentEntity ? pEngineStudio->GetCurrentEntity() : NULL;
	if (!pCurEnt && pStudioRenderer && !IsBadReadPtr(pStudioRenderer, 0x48))
		pCurEnt = *(cl_entity_t**)((char*)pStudioRenderer + 0x30);

	if (pCurEnt != pViewModel)
		return;

	studiohdr_t* hdr = NULL;
	if (pStudioRenderer && !IsBadReadPtr(pStudioRenderer, 0x48))
		hdr = *(studiohdr_t**)((char*)pStudioRenderer + 0x44);
	if (!hdr && pEngineStudio->Mod_Extradata)
		hdr = (studiohdr_t*)pEngineStudio->Mod_Extradata(pViewModel->model);
	if (!hdr || IsBadReadPtr(hdr, sizeof(studiohdr_t)))
		return;
	if (hdr->numbones < 4 || hdr->numbones > 128)
		return;

	float curTime = gEngfuncs.GetClientTime();
	if (s_HoloFrame.valid && fabsf(curTime - s_flLastFrameMarker) < 0.0001f && s_iRenderedSeqCounter != s_iCaptureSeqCounter)
		return;

	GLfloat proj[16] = { 0 };
	GLfloat mv[16] = { 0 };
	glGetFloatv(GL_PROJECTION_MATRIX, proj);
	glGetFloatv(GL_MODELVIEW_MATRIX, mv);

	// Verify symmetric perspective projection (ignore ortho/2D passes)
	if (fabsf(proj[11] + 1.0f) > 0.05f || fabsf(proj[15]) > 0.05f || proj[0] < 0.05f || proj[5] < 0.05f)
		return;

	const char* mdlName = pViewModel->model->name;
	int wpnId = g_HUDState.weaponId;
	bool isKnife = IsKnifeModelOrWeapon(wpnId, mdlName);
	bool isRightHand = IsRightHandEnabled();
	float aspect = proj[5] / proj[0];
	int aspectKey = (int)(aspect * 100.0f + 0.5f);
	int knifeMode = isKnife ? GetKnifeMode() : 0;

	// Always save valid projection/viewport first so view-space static/pre-calibration fallback works immediately!
	int cacheIdx = FindOrCreateModelCache(mdlName, wpnId, isKnife, isRightHand, aspectKey, knifeMode);
	HoloModelCacheEntry& entry = s_ModelCache[cacheIdx];

	s_HoloFrame.valid = true;
	s_HoloFrame.hasBone = false;
	s_HoloFrame.isKnife = isKnife;
	s_HoloFrame.captureTime = curTime;
	s_HoloFrame.cacheIdx = cacheIdx;
	s_HoloFrame.weaponId = wpnId;
	s_HoloFrame.isRightHand = isRightHand;
	memcpy(s_HoloFrame.projMat, proj, sizeof(proj));
	memcpy(s_HoloFrame.mvMat, mv, sizeof(mv));
	glGetDoublev(GL_DEPTH_RANGE, s_HoloFrame.depthRange);
	glGetIntegerv(GL_VIEWPORT, s_HoloFrame.viewport);
	s_flLastFrameMarker = curTime;
	s_iCaptureSeqCounter++;

	// Knife Mode 3 = Static HUD-locked view-space (never flies off-screen during inspect!)
	if (isKnife && knifeMode == 3)
		return;

	float (*boneMat)[3][4] = (float (*)[3][4])pEngineStudio->StudioGetBoneTransform();
	if (!boneMat || IsBadReadPtr(boneMat, (size_t)hdr->numbones * sizeof(float[3][4])))
		return;

	if (entry.idleSeq < 0 || entry.idleSeq >= hdr->numseq)
		entry.idleSeq = FindIdleSequence(hdr);

	int anchorBone = (entry.anchorBone >= 0 && entry.anchorBone < hdr->numbones)
		? entry.anchorBone
		: PickAnchorBone(hdr, wpnId, mdlName, knifeMode);
	entry.anchorBone = anchorBone;

	int curSeq = pViewModel->curstate.sequence;
	bool isIdleNow = IsIdleSequence(hdr, curSeq, entry.idleSeq);
	bool notBlending = (pViewModel->latched.prevsequence == curSeq) ||
	                   (pViewModel->curstate.animtime > 0.0f && (curTime - pViewModel->curstate.animtime) >= 0.25f);

	// Only snap-lock bone calibration on a genuinely settled calm idle pose (3 consecutive frames)!
	// Never lock onto a spinning draw/deploy or draw->idle blend frame!
	if (!entry.idleRefined)
	{
		if (isIdleNow && notBlending)
		{
			entry.settledIdleFrames++;
			if (entry.settledIdleFrames >= 3)
			{
				CalibrateFromSettledIdle(entry, anchorBone, boneMat[anchorBone], mv, proj);
			}
		}
		else
		{
			entry.settledIdleFrames = 0;
		}
	}

	if (entry.idleRefined)
	{
		memcpy(s_HoloFrame.boneMat, boneMat[anchorBone], sizeof(s_HoloFrame.boneMat));
		s_HoloFrame.hasBone = true;
	}
}

// =========================================================================
// Crisp Strict Esports UI Drawing into 640x320 Transparent Premultiplied FBO
// =========================================================================
static void DrawShadowText(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col, const char* text, float shadowA = 0.62f)
{
	if (!font || !text || !text[0])
		return;
	ImU32 shCol = IM_COL32(0, 0, 0, (int)(255.0f * shadowA));
	dl->AddText(font, size, ImVec2(pos.x + 2.0f, pos.y + 2.0f), shCol, text);
	dl->AddText(font, size, ImVec2(pos.x + 1.0f, pos.y + 1.0f), IM_COL32(0, 0, 0, (int)(110.0f * shadowA)), text);
	dl->AddText(font, size, pos, col, text);
}

static void DrawBulletIcon(ImDrawList* dl, float x, float y, float h, ImU32 col)
{
	float w = h * 0.30f;
	float tipH = h * 0.34f;
	float cx = x + w * 0.5f;
	float bodyTop = y + tipH;
	float bot = y + h;
	ImU32 sh = IM_COL32(0, 0, 0, 145);

	dl->AddTriangleFilled(ImVec2(cx + 1.5f, y + 1.5f), ImVec2(x + 1.5f, bodyTop + 1.5f), ImVec2(x + w + 1.5f, bodyTop + 1.5f), sh);
	dl->AddRectFilled(ImVec2(x + 1.5f, bodyTop + 1.5f), ImVec2(x + w + 1.5f, bot + 1.5f), sh);

	dl->AddTriangleFilled(ImVec2(cx, y), ImVec2(x, bodyTop), ImVec2(x + w, bodyTop), col);
	dl->AddRectFilled(ImVec2(x, bodyTop), ImVec2(x + w, bot - 4.0f), col);
	dl->AddRectFilled(ImVec2(x - 1.0f, bot - 2.5f), ImVec2(x + w + 1.0f, bot), col);
}

static void DrawCrossIcon(ImDrawList* dl, float cx, float cy, float halfArm, float thick, ImU32 col)
{
	ImU32 sh = IM_COL32(0, 0, 0, 155);
	dl->AddRectFilled(ImVec2(cx - thick + 1.5f, cy - halfArm + 1.5f), ImVec2(cx + thick + 1.5f, cy + halfArm + 1.5f), sh);
	dl->AddRectFilled(ImVec2(cx - halfArm + 1.5f, cy - thick + 1.5f), ImVec2(cx + halfArm + 1.5f, cy + thick + 1.5f), sh);

	dl->AddRectFilled(ImVec2(cx - thick, cy - halfArm), ImVec2(cx + thick, cy + halfArm), col);
	dl->AddRectFilled(ImVec2(cx - halfArm, cy - thick), ImVec2(cx + halfArm, cy + thick), col);
}

static void DrawShieldIcon(ImDrawList* dl, float cx, float cy, float w, float h, ImU32 col, bool filled)
{
	float hw = w * 0.5f;
	float top = cy - h * 0.5f;
	float mid = cy + h * 0.08f;
	float bot = cy + h * 0.5f;
	ImVec2 ptsL[6] = {
		ImVec2(cx, top),
		ImVec2(cx + hw, top + h * 0.16f),
		ImVec2(cx + hw * 0.82f, mid),
		ImVec2(cx, bot),
		ImVec2(cx - hw * 0.82f, mid),
		ImVec2(cx - hw, top + h * 0.16f)
	};
	ImVec2 shPts[6];
	for (int i = 0; i < 6; ++i) shPts[i] = ImVec2(ptsL[i].x + 1.5f, ptsL[i].y + 1.5f);

	if (filled)
	{
		dl->AddConvexPolyFilled(shPts, 6, IM_COL32(0, 0, 0, 150));
		dl->AddConvexPolyFilled(ptsL, 6, col);
	}
	else
	{
		dl->AddPolyline(shPts, 6, IM_COL32(0, 0, 0, 145), ImDrawFlags_Closed, 2.6f);
		dl->AddPolyline(ptsL, 6, col, ImDrawFlags_Closed, 2.4f);
	}
}

static void RenderImDrawListPremultiplied(ImDrawList* dl, float w, float h)
{
	if (!dl || dl->CmdBuffer.Size == 0 || dl->VtxBuffer.Size == 0)
		return;

	glDisable(GL_CULL_FACE);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_FOG);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_DITHER);
	glEnable(GL_SCISSOR_TEST);
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);

	if (pfnBlendFuncSeparate)
		pfnBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	else
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glShadeModel(GL_SMOOTH);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0.0, (double)w, (double)h, 0.0, -1.0, 1.0);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	glDisableClientState(GL_NORMAL_ARRAY);

	const ImDrawVert* vtxBase = dl->VtxBuffer.Data;
	const ImDrawIdx* idxBase = dl->IdxBuffer.Data;
	glVertexPointer(2, GL_FLOAT, sizeof(ImDrawVert), (const GLvoid*)((const char*)vtxBase + offsetof(ImDrawVert, pos)));
	glTexCoordPointer(2, GL_FLOAT, sizeof(ImDrawVert), (const GLvoid*)((const char*)vtxBase + offsetof(ImDrawVert, uv)));
	glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(ImDrawVert), (const GLvoid*)((const char*)vtxBase + offsetof(ImDrawVert, col)));

	for (int cmd_i = 0; cmd_i < dl->CmdBuffer.Size; ++cmd_i)
	{
		const ImDrawCmd* pcmd = &dl->CmdBuffer[cmd_i];
		if (pcmd->ElemCount == 0 || pcmd->UserCallback)
			continue;

		GLint sx = (GLint)pcmd->ClipRect.x;
		GLint sy = (GLint)(h - pcmd->ClipRect.w);
		GLint sw = (GLint)(pcmd->ClipRect.z - pcmd->ClipRect.x);
		GLint sh = (GLint)(pcmd->ClipRect.w - pcmd->ClipRect.y);
		if (sw <= 0 || sh <= 0)
			continue;

		glScissor(sx, sy, sw, sh);
		glBindTexture(GL_TEXTURE_2D, (GLuint)(intptr_t)pcmd->GetTexID());
		glDrawElements(GL_TRIANGLES, (GLsizei)pcmd->ElemCount, sizeof(ImDrawIdx) == 2 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, idxBase + pcmd->IdxOffset);
	}

	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);
}

void ValorantHolo_UpdateTexture(float curTime)
{
	(void)curTime;
	if (!IsHoloMasterAllowed())
		return;

	ImGuiContext* ctx = ImGui::GetCurrentContext();
	if (!ctx)
		return;

	if (!EnsureHoloFontAtlas() || !EnsureHoloFBO())
		return;

	bool showAmmo  = (!vh_holo_show_ammo  || vh_holo_show_ammo->value  > 0.0f);
	bool showHP    = (!vh_holo_show_hp    || vh_holo_show_hp->value    > 0.0f);
	bool showArmor = (!vh_holo_show_armor || vh_holo_show_armor->value > 0.0f);
	bool showWASD  = (!vh_holo_show_wasd  || vh_holo_show_wasd->value  > 0.0f);
	bool showSPD   = (!vh_holo_show_spd   || vh_holo_show_spd->value   > 0.0f);
	bool lowAlert  = (!vh_holo_low_alert  || vh_holo_low_alert->value  > 0.0f);

	int maskFlags = (showAmmo ? 1 : 0) | (showHP ? 2 : 0) | (showArmor ? 4 : 0) |
	                (showWASD ? 8 : 0) | (showSPD ? 16 : 0) | (lowAlert ? 32 : 0);

	int clip    = g_HUDState.clip;
	int reserve = g_HUDState.ammoReserve;
	int hp      = g_HUDState.health;
	if (hp < 0) hp = 0;
	int armor   = g_HUDState.armor;
	if (armor < 0) armor = 0;
	int spd     = (int)(g_HUDState.speed2D + 0.5f);
	int keys    = g_HUDState.moveKeys;
	int wpnId   = g_HUDState.weaponId;

	if (s_bTexReady && s_LastKey.valid &&
	    s_LastKey.clip == clip &&
	    s_LastKey.reserve == reserve &&
	    s_LastKey.hp == hp &&
	    s_LastKey.armor == armor &&
	    s_LastKey.speed == spd &&
	    s_LastKey.moveKeys == keys &&
	    s_LastKey.weaponId == wpnId &&
	    s_LastKey.maskFlags == maskFlags &&
	    s_LastKey.fontTexId == s_uiHoloFontTex)
	{
		return;
	}

	s_LastKey.clip = clip;
	s_LastKey.reserve = reserve;
	s_LastKey.hp = hp;
	s_LastKey.armor = armor;
	s_LastKey.speed = spd;
	s_LastKey.moveKeys = keys;
	s_LastKey.weaponId = wpnId;
	s_LastKey.maskFlags = maskFlags;
	s_LastKey.fontTexId = s_uiHoloFontTex;
	s_LastKey.valid = true;

	ImFont* fClip  = s_pHoloFontClip;
	ImFont* fRsv   = s_pHoloFontReserve;
	ImFont* fStat  = s_pHoloFontStat;
	ImFont* fLabel = s_pHoloFontLabel;

	const float szClip  = fClip->FontSize;
	const float szRsv   = fRsv->FontSize;
	const float szStat  = fStat->FontSize;
	const float szLabel = fLabel->FontSize;

	ImDrawListSharedData* sharedData = ImGui::GetDrawListSharedData();
	ImFont* prevShFont = sharedData->Font;
	float prevShFontSize = sharedData->FontSize;
	ImVec2 prevWhiteUv = sharedData->TexUvWhitePixel;
	const ImVec4* prevLinesUv = sharedData->TexUvLines;

	sharedData->Font = fLabel;
	sharedData->FontSize = szLabel;
	sharedData->TexUvWhitePixel = s_pHoloAtlas->TexUvWhitePixel;
	sharedData->TexUvLines = s_pHoloAtlas->TexUvLines;

	ImDrawList dl(sharedData);
	dl._ResetForNewFrame();
	dl.PushTextureID((ImTextureID)(intptr_t)s_uiHoloFontTex);
	dl.PushClipRect(ImVec2(0.0f, 0.0f), ImVec2((float)HOLO_TEX_W, (float)HOLO_TEX_H), false);

	const ImU32 colWhite  = IM_COL32(252, 253, 255, 255);
	const ImU32 colSoft   = IM_COL32(215, 220, 228, 215);
	const ImU32 colDim    = IM_COL32(205, 210, 218, 138);
	const ImU32 colTrack  = IM_COL32(255, 255, 255, 48);
	const ImU32 colKeyOn  = IM_COL32(248, 204, 62, 255);
	const ImU32 colAlert  = IM_COL32(255, 86, 76, 255);
	const ImU32 colCross  = (lowAlert && hp <= 30) ? colAlert : IM_COL32(236, 114, 108, 255);

	const float leftColX  = 46.0f;
	const float rightColX = 286.0f;
	const float colBarW   = 196.0f;

	// 1) AMMO ROW
	if (showAmmo && clip >= 0)
	{
		int maxClip = GetWeaponMaxClip(wpnId);
		bool isLowClip = lowAlert && (clip == 0 || (maxClip > 0 && clip * 4 <= maxClip));
		ImU32 clipCol = isLowClip ? colAlert : colWhite;

		char clipBuf[16];
		snprintf(clipBuf, sizeof(clipBuf), "%d", clip);
		ImVec2 clipSz = fClip->CalcTextSizeA(szClip, 1000.0f, 0.0f, clipBuf);
		float clipX = leftColX + 12.0f;
		float clipY = 32.0f;
		DrawShadowText(&dl, fClip, szClip, ImVec2(clipX, clipY), clipCol, clipBuf, 0.65f);

		if (reserve >= 0)
		{
			char rsvBuf[24];
			snprintf(rsvBuf, sizeof(rsvBuf), "/ %d", reserve);
			float rsvX = rightColX + 4.0f;
			if (rsvX < clipX + clipSz.x + 22.0f)
				rsvX = clipX + clipSz.x + 22.0f;
			float rsvY = clipY + (clipSz.y - szRsv) * 0.56f;
			DrawShadowText(&dl, fRsv, szRsv, ImVec2(rsvX, rsvY), colSoft, rsvBuf, 0.58f);

			ImVec2 rsvSz = fRsv->CalcTextSizeA(szRsv, 1000.0f, 0.0f, rsvBuf);
			DrawBulletIcon(&dl, rsvX + rsvSz.x + 18.0f, rsvY + 6.0f, szRsv - 10.0f, colSoft);
		}
	}

	// 2) HP ROW
	const float statY = 148.0f;
	if (showHP)
	{
		bool isLowHP = lowAlert && hp <= 30;
		ImU32 hpCol = isLowHP ? colAlert : colWhite;

		char hpBuf[16];
		snprintf(hpBuf, sizeof(hpBuf), "%d", hp);
		DrawCrossIcon(&dl, leftColX + 26.0f, statY + szStat * 0.50f, 11.0f, 3.6f, colCross);
		DrawShadowText(&dl, fStat, szStat, ImVec2(leftColX + 52.0f, statY), hpCol, hpBuf, 0.62f);

		float frac = (float)hp / 100.0f;
		if (frac < 0.0f) frac = 0.0f;
		if (frac > 1.0f) frac = 1.0f;
		float barY = statY + szStat + 3.0f;
		dl.AddRectFilled(ImVec2(leftColX + 12.0f, barY + 1.5f), ImVec2(leftColX + 12.0f + colBarW, barY + 4.5f), IM_COL32(0, 0, 0, 120));
		dl.AddRectFilled(ImVec2(leftColX + 12.0f, barY), ImVec2(leftColX + 12.0f + colBarW, barY + 3.0f), colTrack);
		if (frac > 0.001f)
			dl.AddRectFilled(ImVec2(leftColX + 12.0f, barY), ImVec2(leftColX + 12.0f + colBarW * frac, barY + 3.0f), isLowHP ? colAlert : colWhite);
	}

	// 3) ARMOR ROW
	if (showArmor)
	{
		char armBuf[16];
		snprintf(armBuf, sizeof(armBuf), "%d", armor);
		ImU32 armCol = (armor > 0) ? colWhite : colDim;
		DrawShieldIcon(&dl, rightColX + 22.0f, statY + szStat * 0.50f, 24.0f, 26.0f, armCol, armor > 0);
		DrawShadowText(&dl, fStat, szStat, ImVec2(rightColX + 48.0f, statY), armCol, armBuf, 0.60f);

		float frac = (float)armor / 100.0f;
		if (frac < 0.0f) frac = 0.0f;
		if (frac > 1.0f) frac = 1.0f;
		float barY = statY + szStat + 3.0f;
		float armBarW = 166.0f;
		dl.AddRectFilled(ImVec2(rightColX + 4.0f, barY + 1.5f), ImVec2(rightColX + 4.0f + armBarW, barY + 4.5f), IM_COL32(0, 0, 0, 120));
		dl.AddRectFilled(ImVec2(rightColX + 4.0f, barY), ImVec2(rightColX + 4.0f + armBarW, barY + 3.0f), colTrack);
		if (frac > 0.001f)
			dl.AddRectFilled(ImVec2(rightColX + 4.0f, barY), ImVec2(rightColX + 4.0f + armBarW * frac, barY + 3.0f), colWhite);
	}

	// 4) WASD KEYSTROKE INDICATOR
	if (showWASD)
	{
		const float cx = leftColX + 12.0f + colBarW * 0.50f;
		const float rowWY = 212.0f;
		const float rowASDY = 248.0f;
		const float stepX = 40.0f;

		bool wOn = (keys & 1) != 0;
		bool sOn = (keys & 2) != 0;
		bool aOn = (keys & 4) != 0;
		bool dOn = (keys & 8) != 0;

		auto drawKey = [&](const char* lbl, float kx, float ky, bool on)
		{
			ImVec2 tsz = fLabel->CalcTextSizeA(szLabel, 1000.0f, 0.0f, lbl);
			float tx = kx - tsz.x * 0.5f;
			DrawShadowText(&dl, fLabel, szLabel, ImVec2(tx, ky), on ? colKeyOn : colDim, lbl, on ? 0.68f : 0.48f);
			if (on)
				dl.AddRectFilled(ImVec2(tx - 2.0f, ky + tsz.y + 1.0f), ImVec2(tx + tsz.x + 2.0f, ky + tsz.y + 3.0f), colKeyOn);
		};

		drawKey("W", cx, rowWY, wOn);
		drawKey("A", cx - stepX, rowASDY, aOn);
		drawKey("S", cx,         rowASDY, sOn);
		drawKey("D", cx + stepX, rowASDY, dOn);
	}

	// 5) SPEED ROW
	if (showSPD)
	{
		char spdNum[16];
		snprintf(spdNum, sizeof(spdNum), "%d", spd);
		const float spdY = 214.0f;
		DrawShadowText(&dl, fLabel, szLabel, ImVec2(rightColX + 4.0f, spdY), colSoft, "SPD", 0.55f);
		ImVec2 lblSz = fLabel->CalcTextSizeA(szLabel, 1000.0f, 0.0f, "SPD");
		DrawShadowText(&dl, fLabel, szLabel, ImVec2(rightColX + 4.0f + lblSz.x + 12.0f, spdY), colWhite, spdNum, 0.62f);
	}

	dl.PopClipRect();
	dl.PopTextureID();

	sharedData->Font = prevShFont;
	sharedData->FontSize = prevShFontSize;
	sharedData->TexUvWhitePixel = prevWhiteUv;
	sharedData->TexUvLines = prevLinesUv;

	// Save full GL state including VBO/EBO bindings!
	GLint prevDrawFBO = 0, prevReadFBO = 0, prevProg = 0, prevActiveTex = GL_TEXTURE0, prevTex = 0;
	GLint prevArrayBuf = 0, prevElemBuf = 0;
	GLint prevViewport[4] = { 0 };
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevDrawFBO);
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevReadFBO);
	glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
	glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
	glGetIntegerv(GL_VIEWPORT, prevViewport);
	if (pfnBindBuffer)
	{
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prevArrayBuf);
		glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &prevElemBuf);
	}

	glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_SCISSOR_BIT | GL_TEXTURE_BIT | GL_POLYGON_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();

	if (pfnUseProgram && prevProg != 0)
		pfnUseProgram(0);
	if (pfnActiveTexture)
		pfnActiveTexture(GL_TEXTURE0);
	if (pfnBindBuffer)
	{
		pfnBindBuffer(GL_ARRAY_BUFFER, 0);
		pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	}
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);

	pfnBindFramebuffer(GL_FRAMEBUFFER, s_uiHoloFBO);
	glViewport(0, 0, HOLO_TEX_W, HOLO_TEX_H);

	// Guaranteed full RGBA clear — immune to prior scissor/colormask/stencil/dither/blend state!
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_DITHER);
	glDisable(GL_BLEND);
	glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	RenderImDrawListPremultiplied(&dl, (float)HOLO_TEX_W, (float)HOLO_TEX_H);
	glFlush();

	// Restore GL state cleanly
	glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);
	if (prevDrawFBO == prevReadFBO)
		pfnBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevDrawFBO);
	else
	{
		pfnBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prevDrawFBO);
		pfnBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)prevReadFBO);
	}
	glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);

	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glPopAttrib();

	if (pfnBindBuffer)
	{
		if (prevArrayBuf != 0) pfnBindBuffer(GL_ARRAY_BUFFER, (GLuint)prevArrayBuf);
		if (prevElemBuf != 0)  pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, (GLuint)prevElemBuf);
	}
	if (pfnActiveTexture && prevActiveTex != GL_TEXTURE0)
		pfnActiveTexture((GLenum)prevActiveTex);
	if (pfnUseProgram && prevProg != 0)
		pfnUseProgram((GLuint)prevProg);

	s_bTexReady = true;
}

// =========================================================================
// 3D Depth-Tested Quad Render (called by world_mod inside Hook_R_DrawViewModel)
// =========================================================================
extern "C" __declspec(dllexport) void ValorantHolo_Render3D(void)
{
	if (!s_bTexReady || !s_uiHoloTex || !s_HoloFrame.valid)
		return;
	if (!IsHoloMasterAllowed())
		return;
	if (s_HoloFrame.cacheIdx < 0 || s_HoloFrame.cacheIdx >= s_ModelCacheCount)
		return;

	float curTime = gEngfuncs.GetClientTime();
	if (curTime - s_HoloFrame.captureTime > 0.25f)
		return;

	const HoloModelCacheEntry& entry = s_ModelCache[s_HoloFrame.cacheIdx];
	if (!entry.valid)
		return;

	EnsureHoloGLProcs();

	bool useBoneFrame = s_HoloFrame.hasBone && entry.idleRefined &&
	                    !(s_HoloFrame.isKnife && GetKnifeMode() == 3);

	Vec3 center, right, up, fwd;
	float baseHW, baseHH, scaleUnit;

	if (useBoneFrame)
	{
		float mv3x4[3][4], bvLive[3][4];
		GLMat4_To_3x4(s_HoloFrame.mvMat, mv3x4);
		Mat3x4_Mul(mv3x4, s_HoloFrame.boneMat, bvLive);

		center = Mat3x4_MulPoint(bvLive, entry.localCenter);
		right  = VNorm(Mat3x4_MulVec(bvLive, entry.localRight));
		up     = VNorm(Mat3x4_MulVec(bvLive, entry.localUp));
		fwd    = VNorm(Mat3x4_MulVec(bvLive, entry.localFwd));

		if (VLen(right) < 0.1f || VLen(up) < 0.1f)
			useBoneFrame = false;
		else
		{
			fwd = VNorm(VCross(right, up));
			up  = VNorm(VCross(fwd, right));
			if (VLen(fwd) < 0.1f || VLen(up) < 0.1f)
				useBoneFrame = false;
		}
		baseHW = entry.baseHW;
		baseHH = entry.baseHH;
		scaleUnit = entry.scaleUnit;
	}

	if (useBoneFrame)
	{
		// Optional follow_mode == 1: gently damp extreme roll during reload flips; default 0 = rigid 1:1
		int followMode = vh_holo_follow_mode ? (int)vh_holo_follow_mode->value : 0;
		if (followMode == 1)
		{
			float dt = curTime - s_flLastRenderTime;
			if (dt < 0.0f || dt > 0.2f) dt = 0.016f;
			s_flLastRenderTime = curTime;
			Vec3 targetUp = VAdd(VScale(up, 0.35f), VScale(V3(0.0f, 1.0f, 0.0f), 0.65f));
			if (!s_bSmoothedUpInit)
			{
				s_SmoothedUp = VNorm(targetUp);
				s_bSmoothedUpInit = true;
			}
			else
			{
				float k = 1.0f - expf(-12.0f * dt);
				s_SmoothedUp = VNorm(VAdd(VScale(s_SmoothedUp, 1.0f - k), VScale(VNorm(targetUp), k)));
			}
			Vec3 rNew = VNorm(VCross(s_SmoothedUp, fwd));
			if (VLen(rNew) > 0.1f)
			{
				right = rNew;
				up = VNorm(VCross(fwd, right));
			}
		}
		else
		{
			s_bSmoothedUpInit = false;
			s_flLastRenderTime = curTime;
		}
	}
	else
	{
		// Static HUD-locked view-space fallback (for knife mode 3 OR first-draw frames before calm idle!)
		float px = s_HoloFrame.projMat[0];
		float py = s_HoloFrame.projMat[5];
		if (px < 0.05f || py < 0.05f)
			return;
		float dTarget = 22.0f;
		float ndcX = 0.34f, ndcY = -0.39f, halfFracW = 0.150f;
		GetWeaponBasePlacement(s_HoloFrame.weaponId, s_HoloFrame.isKnife, s_HoloFrame.isRightHand, ndcX, ndcY, halfFracW);

		center = V3(ndcX * dTarget / px, ndcY * dTarget / py, -dTarget);
		right  = V3(1.0f, 0.0f, 0.0f);
		up     = V3(0.0f, 1.0f, 0.0f);
		fwd    = V3(0.0f, 0.0f, 1.0f);
		baseHW = halfFracW * dTarget / px;
		baseHH = baseHW * ((float)HOLO_TEX_H / (float)HOLO_TEX_W);
		scaleUnit = baseHW * 0.14f;
		s_bSmoothedUpInit = false;
		s_flLastRenderTime = curTime;
	}

	float userScale = vh_holo_scale ? vh_holo_scale->value : 1.0f;
	if (userScale < 0.4f) userScale = 0.4f;
	if (userScale > 2.5f) userScale = 2.5f;

	float userAlpha = vh_holo_alpha ? vh_holo_alpha->value : 0.96f;
	if (userAlpha < 0.1f) userAlpha = 0.1f;
	if (userAlpha > 1.0f) userAlpha = 1.0f;

	float sign = s_HoloFrame.isRightHand ? 1.0f : -1.0f;
	float offX = (vh_holo_offset_x ? vh_holo_offset_x->value : 0.0f) * sign;
	float offY = (vh_holo_offset_y ? vh_holo_offset_y->value : 0.0f);
	float offZ = (vh_holo_offset_z ? vh_holo_offset_z->value : 0.0f);
	float tiltYawDeg   = (vh_holo_tilt_yaw   ? vh_holo_tilt_yaw->value   : 18.0f) * sign;
	float tiltPitchDeg = (vh_holo_tilt_pitch ? vh_holo_tilt_pitch->value : -4.0f);

	center = VAdd(center, VScale(right, offX * scaleUnit));
	center = VAdd(center, VScale(up,    offZ * scaleUnit));
	center = VAdd(center, VScale(fwd,   offY * scaleUnit));

	float yawRad = tiltYawDeg * (float)(M_PI / 180.0);
	float pitchRad = tiltPitchDeg * (float)(M_PI / 180.0);
	right = RotateAroundAxis(right, up, yawRad);
	fwd   = RotateAroundAxis(fwd,   up, yawRad);
	up    = RotateAroundAxis(up,    right, pitchRad);
	fwd   = RotateAroundAxis(fwd,   right, pitchRad);

	Vec3 uExt = VScale(right, baseHW * userScale);
	Vec3 vExt = VScale(up,    baseHH * userScale);

	Vec3 tl = VAdd(VSub(center, uExt), vExt);
	Vec3 tr = VAdd(VAdd(center, uExt), vExt);
	Vec3 br = VSub(VAdd(center, uExt), vExt);
	Vec3 bl = VSub(VSub(center, uExt), vExt);

	GLint prevProg = 0, prevActiveTex = GL_TEXTURE0, prevTex = 0, prevMatrixMode = GL_MODELVIEW;
	GLint prevArrayBuf = 0, prevElemBuf = 0;
	GLint prevViewport[4] = { 0 };
	GLdouble prevDepthRange[2] = { 0.0, 1.0 };

	glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
	glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
	glGetIntegerv(GL_MATRIX_MODE, &prevMatrixMode);
	glGetIntegerv(GL_VIEWPORT, prevViewport);
	glGetDoublev(GL_DEPTH_RANGE, prevDepthRange);
	if (pfnBindBuffer)
	{
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prevArrayBuf);
		glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &prevElemBuf);
	}

	glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT | GL_POLYGON_BIT | GL_CURRENT_BIT);

	if (pfnUseProgram && prevProg != 0)
		pfnUseProgram(0);
	if (pfnActiveTexture)
		pfnActiveTexture(GL_TEXTURE0);
	if (pfnBindBuffer)
	{
		pfnBindBuffer(GL_ARRAY_BUFFER, 0);
		pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	}
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);

	glViewport(s_HoloFrame.viewport[0], s_HoloFrame.viewport[1], s_HoloFrame.viewport[2], s_HoloFrame.viewport[3]);
	glDepthRange(s_HoloFrame.depthRange[0], s_HoloFrame.depthRange[1]);

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(s_HoloFrame.projMat);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_LIGHTING);
	glDisable(GL_FOG);
	glDisable(GL_CULL_FACE);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_SCISSOR_TEST);
	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

	// Only depth-test when attached to a bone; static view-space knife HUD stays cleanly on top
	bool depthTest = useBoneFrame && (!vh_holo_depth_test || vh_holo_depth_test->value > 0.0f);
	if (depthTest)
	{
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
	}
	else
	{
		glDisable(GL_DEPTH_TEST);
	}
	glDepthMask(GL_FALSE);

	glBindTexture(GL_TEXTURE_2D, s_uiHoloTex);
	glColor4f(userAlpha, userAlpha, userAlpha, userAlpha);

	glBegin(GL_QUADS);
		glTexCoord2f(0.0f, 1.0f); glVertex3f(tl.x, tl.y, tl.z);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(tr.x, tr.y, tr.z);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(br.x, br.y, br.z);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(bl.x, bl.y, bl.z);
	glEnd();

	glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glPopAttrib();

	glDepthRange(prevDepthRange[0], prevDepthRange[1]);
	glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
	glMatrixMode(prevMatrixMode);
	if (pfnBindBuffer)
	{
		if (prevArrayBuf != 0) pfnBindBuffer(GL_ARRAY_BUFFER, (GLuint)prevArrayBuf);
		if (prevElemBuf != 0)  pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, (GLuint)prevElemBuf);
	}
	if (pfnActiveTexture && prevActiveTex != GL_TEXTURE0)
		pfnActiveTexture((GLenum)prevActiveTex);
	if (pfnUseProgram && prevProg != 0)
		pfnUseProgram((GLuint)prevProg);

	s_iRenderedSeqCounter = s_iCaptureSeqCounter;
}
