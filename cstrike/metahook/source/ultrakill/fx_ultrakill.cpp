#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverloaded-virtual"
#endif
#include <metahook.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#include <entity_state.h>
#include <cl_entity.h>
#include <GL/gl.h>
#include <math.h>
#include <string.h>

#include "fx_ultrakill.h"
#include "hud_ultrakill.h"
#include "ultrakill_protocol.h"

#ifndef APIENTRY
#define APIENTRY __stdcall
#endif

#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#endif
#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE 0x84E0
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif

typedef void (APIENTRY *PFN_GLUseProgram)(GLuint program);
typedef void (APIENTRY *PFN_GLActiveTexture)(GLenum texture);

static PFN_GLUseProgram s_pfnGLUseProgram = NULL;
static PFN_GLActiveTexture s_pfnGLActiveTexture = NULL;
static bool s_bGLProcsResolved = false;

static void *UK_GetGLProc(const char *name) {
	void *p = (void *)wglGetProcAddress(name);
	if (!p || p == (void *)1 || p == (void *)2 || p == (void *)3 || p == (void *)-1) {
		HMODULE hSDL = GetModuleHandleA("SDL2.dll");
		if (hSDL) {
			typedef void *(*PFN_SDL_GL_GetProcAddress)(const char *);
			FARPROC pAddr = GetProcAddress(hSDL, "SDL_GL_GetProcAddress");
			PFN_SDL_GL_GetProcAddress pSDL = NULL;
			if (pAddr) {
				memcpy(&pSDL, &pAddr, sizeof(pSDL));
			}
			if (pSDL) p = pSDL(name);
		}
	}
	if (!p || p == (void *)1 || p == (void *)2 || p == (void *)3 || p == (void *)-1) {
		HMODULE hGL = GetModuleHandleA("opengl32.dll");
		if (hGL) p = (void *)GetProcAddress(hGL, name);
	}
	return p;
}

static void EnsureGLProcs(void) {
	if (s_bGLProcsResolved) return;
	s_bGLProcsResolved = true;
	s_pfnGLUseProgram = (PFN_GLUseProgram)UK_GetGLProc("glUseProgram");
	s_pfnGLActiveTexture = (PFN_GLActiveTexture)UK_GetGLProc("glActiveTexture");
}

#define UK_MAX_FX_INSTANCES 64

struct UKFxInstance {
	bool active;
	uint8_t fxType;
	float p1[3];
	float p2[3];
	uint8_t r;
	uint8_t g;
	uint8_t b;
	float startTime;
	float duration;
};

static UKFxInstance s_FxPool[UK_MAX_FX_INSTANCES];

static inline void VecSub(const float a[3], const float b[3], float out[3]) {
	out[0] = a[0] - b[0];
	out[1] = a[1] - b[1];
	out[2] = a[2] - b[2];
}

static inline void VecCross(const float a[3], const float b[3], float out[3]) {
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

static inline float VecNormalize(float v[3]) {
	float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
	if (len > 0.0001f) {
		float inv = 1.0f / len;
		v[0] *= inv;
		v[1] *= inv;
		v[2] *= inv;
	}
	return len;
}

static void DrawBillboardQuadSegment(
	const float p1[3],
	const float p2[3],
	const float camOrg[3],
	float halfWidth,
	float r, float g, float b, float a)
{
	float dir[3];
	VecSub(p2, p1, dir);
	if (VecNormalize(dir) < 0.01f) return;

	float mid[3] = {
		(p1[0] + p2[0]) * 0.5f,
		(p1[1] + p2[1]) * 0.5f,
		(p1[2] + p2[2]) * 0.5f
	};
	float toCam[3];
	VecSub(camOrg, mid, toCam);
	if (VecNormalize(toCam) < 0.001f) {
		toCam[0] = 0.0f; toCam[1] = 0.0f; toCam[2] = 1.0f;
	}

	float side[3];
	VecCross(dir, toCam, side);
	if (VecNormalize(side) < 0.001f) {
		side[0] = 1.0f; side[1] = 0.0f; side[2] = 0.0f;
	}

	float ox = side[0] * halfWidth;
	float oy = side[1] * halfWidth;
	float oz = side[2] * halfWidth;

	glColor4f(r, g, b, a);
	glBegin(GL_QUADS);
	glVertex3f(p1[0] - ox, p1[1] - oy, p1[2] - oz);
	glVertex3f(p1[0] + ox, p1[1] + oy, p1[2] + oz);
	glVertex3f(p2[0] + ox, p2[1] + oy, p2[2] + oz);
	glVertex3f(p2[0] - ox, p2[1] - oy, p2[2] - oz);
	glEnd();
}

static void DrawBillboardStar(
	const float pos[3],
	const float camRight[3],
	const float camUp[3],
	float radius,
	float r, float g, float b, float a)
{
	const float thin = radius * 0.22f;

	glColor4f(r, g, b, a);
	glBegin(GL_QUADS);
	/* Horizontal spike */
	glVertex3f(pos[0] - camRight[0] * radius - camUp[0] * thin, pos[1] - camRight[1] * radius - camUp[1] * thin, pos[2] - camRight[2] * radius - camUp[2] * thin);
	glVertex3f(pos[0] + camRight[0] * radius - camUp[0] * thin, pos[1] + camRight[1] * radius - camUp[1] * thin, pos[2] + camRight[2] * radius - camUp[2] * thin);
	glVertex3f(pos[0] + camRight[0] * radius + camUp[0] * thin, pos[1] + camRight[1] * radius + camUp[1] * thin, pos[2] + camRight[2] * radius + camUp[2] * thin);
	glVertex3f(pos[0] - camRight[0] * radius + camUp[0] * thin, pos[1] - camRight[1] * radius + camUp[1] * thin, pos[2] - camRight[2] * radius + camUp[2] * thin);

	/* Vertical spike */
	glVertex3f(pos[0] - camUp[0] * radius - camRight[0] * thin, pos[1] - camUp[1] * radius - camRight[1] * thin, pos[2] - camUp[2] * radius - camRight[2] * thin);
	glVertex3f(pos[0] + camUp[0] * radius - camRight[0] * thin, pos[1] + camUp[1] * radius - camRight[1] * thin, pos[2] + camUp[2] * radius - camRight[2] * thin);
	glVertex3f(pos[0] + camUp[0] * radius + camRight[0] * thin, pos[1] + camUp[1] * radius + camRight[1] * thin, pos[2] + camUp[2] * radius + camRight[2] * thin);
	glVertex3f(pos[0] - camUp[0] * radius + camRight[0] * thin, pos[1] - camUp[1] * radius + camRight[1] * thin, pos[2] - camUp[2] * radius + camRight[2] * thin);
	glEnd();
}

static void DrawHorizontalShockwaveRing(
	const float center[3],
	float innerR,
	float outerR,
	float r, float g, float b, float a)
{
	const int segs = 32;
	const float twoPi = 6.28318530718f;
	float z = center[2] + 2.0f;

	glBegin(GL_QUAD_STRIP);
	for (int i = 0; i <= segs; ++i) {
		float ang = ((float)i / (float)segs) * twoPi;
		float cs = cosf(ang);
		float sn = sinf(ang);
		glColor4f(r, g, b, a * 0.15f);
		glVertex3f(center[0] + cs * innerR, center[1] + sn * innerR, z);
		glColor4f(r, g, b, a);
		glVertex3f(center[0] + cs * outerR, center[1] + sn * outerR, z);
	}
	glEnd();
}

void UK_FxInit(void) {
	UK_FxReset();
}

void UK_FxReset(void) {
	memset(s_FxPool, 0, sizeof(s_FxPool));
}

void UK_FxShutdown(void) {
	UK_FxReset();
}

void UK_FxSpawn(uint8_t fx_type, const float p1[3], const float p2[3], uint8_t r, uint8_t g, uint8_t b) {
	float now = gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : 0.0f;

	int slot = -1;
	float oldestTime = 1e30f;
	int oldestIdx = 0;

	for (int i = 0; i < UK_MAX_FX_INSTANCES; ++i) {
		if (!s_FxPool[i].active) {
			slot = i;
			break;
		}
		if (s_FxPool[i].startTime < oldestTime) {
			oldestTime = s_FxPool[i].startTime;
			oldestIdx = i;
		}
	}
	if (slot < 0) slot = oldestIdx;

	UKFxInstance &inst = s_FxPool[slot];
	inst.active = true;
	inst.fxType = fx_type;
	inst.p1[0] = p1[0]; inst.p1[1] = p1[1]; inst.p1[2] = p1[2];
	inst.p2[0] = p2[0]; inst.p2[1] = p2[1]; inst.p2[2] = p2[2];
	inst.r = r;
	inst.g = g;
	inst.b = b;
	inst.startTime = now;

	switch (fx_type) {
	case UK_FX_BEAM:
		inst.duration = 0.40f;
		break;
	case UK_FX_SLAM_RING:
		inst.duration = 0.35f;
		break;
	case UK_FX_EXPLOSION_RING:
		inst.duration = 0.40f;
		break;
	case UK_FX_PARRY_FLASH:
		inst.duration = 0.22f;
		break;
	case UK_FX_COIN_GLINT:
		inst.duration = 0.30f;
		break;
	default:
		inst.duration = 0.35f;
		break;
	}
}

void UK_FxDrawTransparentTriangles(void) {
	if (!UK_IsEnabled()) return;
	const UKClientState *st = UK_GetClientState();
	if (!st || !st->camValid) return;

	float now = gEngfuncs.GetClientTime ? gEngfuncs.GetClientTime() : 0.0f;

	bool hasActiveFx = false;
	for (int i = 0; i < UK_MAX_FX_INSTANCES; ++i) {
		if (!s_FxPool[i].active) continue;
		float age = now - s_FxPool[i].startTime;
		if (age < 0.0f) age = 0.0f;
		if (age >= s_FxPool[i].duration) {
			s_FxPool[i].active = false;
			continue;
		}
		hasActiveFx = true;
	}

	bool hasWhip = st->whipActive && (st->whipMode != UK_WHIP_NONE);
	if (!hasWhip && !hasActiveFx) return;

	EnsureGLProcs();

	GLint prevProg = 0;
	if (s_pfnGLUseProgram) {
		glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
		if (prevProg != 0) s_pfnGLUseProgram(0);
	}

	GLint prevActiveTex = GL_TEXTURE0;
	if (s_pfnGLActiveTexture) {
		glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
		if (prevActiveTex != GL_TEXTURE0) s_pfnGLActiveTexture(GL_TEXTURE0);
	}

	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_LIGHTING);
	glDisable(GL_FOG);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_CULL_FACE);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glDepthMask(GL_FALSE);
	glEnable(GL_BLEND);

	/* 1. 3D Whiplash Tether Cable */
	if (hasWhip) {
		float handPos[3] = {
			st->camOrg[0] + st->camRight[0] * 7.5f - st->camUp[0] * 5.0f + st->camFwd[0] * 10.0f,
			st->camOrg[1] + st->camRight[1] * 7.5f - st->camUp[1] * 5.0f + st->camFwd[1] * 10.0f,
			st->camOrg[2] + st->camRight[2] * 7.5f - st->camUp[2] * 5.0f + st->camFwd[2] * 10.0f
		};

		float endPos[3] = { st->whipTarget[0], st->whipTarget[1], st->whipTarget[2] };
		if (st->whipMode == UK_WHIP_PULL_ENEMY && st->whipTargetEnt > 0 && gEngfuncs.GetEntityByIndex) {
			cl_entity_t *ent = gEngfuncs.GetEntityByIndex(st->whipTargetEnt);
			if (ent && ent->index == st->whipTargetEnt && !(ent->curstate.effects & 128)) {
				endPos[0] = ent->origin[0];
				endPos[1] = ent->origin[1];
				endPos[2] = ent->origin[2] + 12.0f;
			}
		}

		float cr = (st->whipMode == UK_WHIP_PULL_ENEMY) ? 1.00f : 0.25f;
		float cg = (st->whipMode == UK_WHIP_PULL_ENEMY) ? 0.35f : 0.90f;
		float cb = (st->whipMode == UK_WHIP_PULL_ENEMY) ? 0.15f : 1.00f;

		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		DrawBillboardQuadSegment(handPos, endPos, st->camOrg, 2.5f, cr, cg, cb, 0.55f);
		DrawBillboardStar(endPos, st->camRight, st->camUp, 12.0f, cr, cg, cb, 0.85f);

		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		DrawBillboardQuadSegment(handPos, endPos, st->camOrg, 0.75f, 0.95f, 0.98f, 1.00f, 0.95f);
	}

	/* 2. Timed 3D FX (Beams, Slam/Explosion Shockwaves, Parry Flash, Coin Glints) */
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	for (int i = 0; i < UK_MAX_FX_INSTANCES; ++i) {
		const UKFxInstance &inst = s_FxPool[i];
		if (!inst.active) continue;

		float t = (now - inst.startTime) / inst.duration;
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) continue;
		float fade = 1.0f - t;

		float cr = (float)inst.r / 255.0f;
		float cg = (float)inst.g / 255.0f;
		float cb = (float)inst.b / 255.0f;
		if (inst.r == 0 && inst.g == 0 && inst.b == 0) {
			cr = 1.0f; cg = 0.84f; cb = 0.16f;
		}

		switch (inst.fxType) {
		case UK_FX_BEAM: {
			float outerW = 4.2f * (0.35f + 0.65f * fade);
			float innerW = 1.4f * fade;
			DrawBillboardQuadSegment(inst.p1, inst.p2, st->camOrg, outerW, cr, cg, cb, 0.75f * fade);
			DrawBillboardQuadSegment(inst.p1, inst.p2, st->camOrg, innerW, 1.0f, 1.0f, 1.0f, 0.95f * fade);
			break;
		}
		case UK_FX_SLAM_RING: {
			float outerR = 16.0f + t * 204.0f;
			float innerR = outerR - 22.0f * (0.4f + 0.6f * fade);
			if (innerR < 4.0f) innerR = 4.0f;
			DrawHorizontalShockwaveRing(inst.p1, innerR, outerR, cr, cg, cb, 0.85f * fade);
			break;
		}
		case UK_FX_EXPLOSION_RING: {
			float outerR = 20.0f + t * 240.0f;
			float innerR = outerR - 30.0f * (0.3f + 0.7f * fade);
			if (innerR < 4.0f) innerR = 4.0f;
			DrawHorizontalShockwaveRing(inst.p1, innerR, outerR, cr, cg, cb, 0.90f * fade);
			DrawBillboardStar(inst.p1, st->camRight, st->camUp, 28.0f * (0.5f + t), cr, cg, cb, 0.75f * fade);
			break;
		}
		case UK_FX_PARRY_FLASH: {
			float rad = 18.0f + t * 34.0f;
			DrawBillboardStar(inst.p1, st->camRight, st->camUp, rad, cr, cg, cb, 0.95f * fade);
			DrawBillboardStar(inst.p1, st->camRight, st->camUp, rad * 0.55f, 1.0f, 1.0f, 1.0f, 0.95f * fade);
			break;
		}
		case UK_FX_COIN_GLINT: {
			float rad = 14.0f * (0.4f + 0.6f * fade);
			DrawBillboardStar(inst.p1, st->camRight, st->camUp, rad, cr, cg, cb, 0.90f * fade);
			DrawBillboardStar(inst.p1, st->camRight, st->camUp, rad * 0.45f, 1.0f, 0.98f, 0.80f, 0.95f * fade);
			break;
		}
		default:
			break;
		}
	}

	glPopAttrib();

	if (s_pfnGLActiveTexture && prevActiveTex != GL_TEXTURE0) {
		s_pfnGLActiveTexture((GLenum)prevActiveTex);
	}
	if (s_pfnGLUseProgram && prevProg != 0) {
		s_pfnGLUseProgram((GLuint)prevProg);
	}
}
