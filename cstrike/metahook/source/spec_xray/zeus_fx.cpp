#include "zeus_fx.h"
#include "spec_xray.h"
#include <GL/gl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <event_api.h>
#include <pm_defs.h>
#include <pmtrace.h>
#include <r_efx.h>
#include <dlight.h>
#include <triangleapi.h>

extern cl_enginefunc_t gEngfuncs;

namespace
{
	constexpr int   kMaxBolts = 8;
	constexpr float kBoltDuration = 0.56f;
	constexpr float kPi = 3.14159265f;

	struct ZeusBolt
	{
		bool  active;
		float start[3];
		float end[3];
		float spawnTime;
		int   hitId;
		unsigned int seed;
	};

	struct ZeusState
	{
		bool  active = false;
		int   players = 0;
		int   taggerId = 0;
		int   stunId = 0;
		float stunLeft = 0.0f;
		float stunMax = 6.0f;
		float cdLeft = 0.0f;
		float cdMax = 3.0f;
		float range = 240.0f;
		float syncTime = 0.0f;
		char  taggerName[48] = { 0 };

		// Live aim ray telemetry computed in 3D pass, consumed by ImGui HUD
		bool  aimValid = false;
		float aimDist = 0.0f;
		bool  aimLocked = false;
		float lockedDist = 0.0f;
	};

	static ZeusState g_Zeus;
	static ZeusBolt  g_Bolts[kMaxBolts];
	static int       g_NextBoltIdx = 0;

	static inline float Clamp01(float v)
	{
		if (v < 0.0f) return 0.0f;
		if (v > 1.0f) return 1.0f;
		return v;
	}

	static inline float VecLen3(const float v[3])
	{
		return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
	}

	static inline float VecDist3(const float a[3], const float b[3])
	{
		float d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
		return VecLen3(d);
	}

	static inline void VecSub3(const float a[3], const float b[3], float out[3])
	{
		out[0] = a[0] - b[0];
		out[1] = a[1] - b[1];
		out[2] = a[2] - b[2];
	}

	static inline void VecCross3(const float a[3], const float b[3], float out[3])
	{
		out[0] = a[1] * b[2] - a[2] * b[1];
		out[1] = a[2] * b[0] - a[0] * b[2];
		out[2] = a[0] * b[1] - a[1] * b[0];
	}

	static inline void VecNorm3(float v[3])
	{
		float l = VecLen3(v);
		if (l > 0.0001f)
		{
			float inv = 1.0f / l;
			v[0] *= inv;
			v[1] *= inv;
			v[2] *= inv;
		}
		else
		{
			v[0] = 1.0f; v[1] = 0.0f; v[2] = 0.0f;
		}
	}

	static inline float HashSigned(unsigned int h)
	{
		h ^= h >> 16;
		h *= 0x7feb352du;
		h ^= h >> 15;
		h *= 0x846ca68bu;
		h ^= h >> 16;
		return ((float)(h & 0xFFFFu) / 32767.5f) - 1.0f;
	}

	static void BuildBasis(const float dir[3], float right[3], float up[3])
	{
		float ref[3] = { 0.0f, 0.0f, 1.0f };
		if (fabsf(dir[2]) > 0.90f)
		{
			ref[0] = 1.0f; ref[1] = 0.0f; ref[2] = 0.0f;
		}
		VecCross3(dir, ref, right);
		VecNorm3(right);
		VecCross3(right, dir, up);
		VecNorm3(up);
	}

	// Draws a camera-facing billboard quad-strip ribbon through polyline points.
	// Immune to GPU glLineWidth clamping — gives lush volumetric additive plasma on every driver!
	static void DrawPlasmaRibbon3D(const float pts[][3], int count, float halfWidth,
	                               float r, float g, float b, float alpha,
	                               const float camPos[3], bool taperEnds = false)
	{
		if (count < 2 || alpha <= 0.005f || halfWidth <= 0.01f)
			return;

		glColor4f(r, g, b, alpha);
		glBegin(GL_TRIANGLE_STRIP);
		for (int i = 0; i < count; i++)
		{
			float tang[3];
			if (i == 0)
				VecSub3(pts[1], pts[0], tang);
			else if (i == count - 1)
				VecSub3(pts[count - 1], pts[count - 2], tang);
			else
				VecSub3(pts[i + 1], pts[i - 1], tang);
			VecNorm3(tang);

			float toCam[3];
			VecSub3(camPos, pts[i], toCam);
			VecNorm3(toCam);

			float side[3];
			VecCross3(tang, toCam, side);
			VecNorm3(side);

			float w = halfWidth;
			if (taperEnds)
			{
				float u = (float)i / (float)(count - 1);
				float env = sinf(u * kPi);
				w *= (0.20f + 0.80f * env);
			}

			glVertex3f(pts[i][0] + side[0] * w, pts[i][1] + side[1] * w, pts[i][2] + side[2] * w);
			glVertex3f(pts[i][0] - side[0] * w, pts[i][1] - side[1] * w, pts[i][2] - side[2] * w);
		}
		glEnd();
	}

	static void DrawGlowSegment3D(const float a[3], const float b[3], float halfWidth,
	                              float r, float g, float bl, float alpha, const float camPos[3])
	{
		float pts[2][3] = {
			{ a[0], a[1], a[2] },
			{ b[0], b[1], b[2] }
		};
		DrawPlasmaRibbon3D(pts, 2, halfWidth, r, g, bl, alpha, camPos, false);
	}

	// Builds a jagged procedural lightning polyline from a -> b using deterministic time-jittered noise.
	static void BuildJaggedPolyline(const float a[3], const float b[3], int segs, float jitter,
	                                unsigned int seed, float outPts[][3])
	{
		float dir[3];
		VecSub3(b, a, dir);
		float len = VecLen3(dir);
		if (len < 0.1f)
		{
			for (int i = 0; i <= segs; i++)
			{
				outPts[i][0] = a[0]; outPts[i][1] = a[1]; outPts[i][2] = a[2];
			}
			return;
		}
		VecNorm3(dir);
		float right[3], up[3];
		BuildBasis(dir, right, up);

		for (int i = 0; i <= segs; i++)
		{
			float t = (float)i / (float)segs;
			float env = sinf(t * kPi); // Pin exact endpoints, max crackle in middle
			float ox = 0.0f, oy = 0.0f;
			if (i > 0 && i < segs)
			{
				// Layered coarse + fine displacement for realistic forked-lightning silhouette
				unsigned int h1 = seed + (unsigned int)i * 747796405u;
				unsigned int h2 = seed + (unsigned int)(i / 2) * 2891336453u;
				ox = (HashSigned(h1) * 0.65f + HashSigned(h2) * 0.35f) * jitter * env;
				oy = (HashSigned(h1 ^ 0x9E3779B9u) * 0.65f + HashSigned(h2 ^ 0x85EBCA6Bu) * 0.35f) * jitter * env;
			}
			outPts[i][0] = a[0] + (b[0] - a[0]) * t + right[0] * ox + up[0] * oy;
			outPts[i][1] = a[1] + (b[1] - a[1]) * t + right[1] * ox + up[1] * oy;
			outPts[i][2] = a[2] + (b[2] - a[2]) * t + right[2] * ox + up[2] * oy;
		}
	}

	static void DrawBillboardRing3D(const float center[3], float radius, float halfThick, int segs,
	                                float r, float g, float b, float alpha, const float camPos[3])
	{
		float fwd[3];
		VecSub3(camPos, center, fwd);
		VecNorm3(fwd);
		float right[3], up[3];
		BuildBasis(fwd, right, up);

		glColor4f(r, g, b, alpha);
		glBegin(GL_TRIANGLE_STRIP);
		for (int i = 0; i <= segs; i++)
		{
			float ang = (2.0f * kPi * (float)i) / (float)segs;
			float ca = cosf(ang), sa = sinf(ang);
			float r0 = radius - halfThick;
			float r1 = radius + halfThick;
			float nx = right[0] * ca + up[0] * sa;
			float ny = right[1] * ca + up[1] * sa;
			float nz = right[2] * ca + up[2] * sa;
			glVertex3f(center[0] + nx * r0, center[1] + ny * r0, center[2] + nz * r0);
			glVertex3f(center[0] + nx * r1, center[1] + ny * r1, center[2] + nz * r1);
		}
		glEnd();
	}

	static void DrawFlatCircleBand3D(const float center[3], float radius, float halfWidth, int segs,
	                                 int dashStep, float rotPhase, float r, float g, float b, float alpha)
	{
		if (alpha <= 0.005f || radius <= 1.0f)
			return;
		float r0 = radius - halfWidth;
		float r1 = radius + halfWidth;
		glColor4f(r, g, b, alpha);
		if (dashStep <= 1)
		{
			glBegin(GL_TRIANGLE_STRIP);
			for (int i = 0; i <= segs; i++)
			{
				float ang = rotPhase + (2.0f * kPi * (float)i) / (float)segs;
				float ca = cosf(ang), sa = sinf(ang);
				glVertex3f(center[0] + ca * r0, center[1] + sa * r0, center[2]);
				glVertex3f(center[0] + ca * r1, center[1] + sa * r1, center[2]);
			}
			glEnd();
		}
		else
		{
			glBegin(GL_QUADS);
			for (int i = 0; i < segs; i += dashStep)
			{
				float a0 = rotPhase + (2.0f * kPi * (float)i) / (float)segs;
				float a1 = rotPhase + (2.0f * kPi * (float)(i + 1)) / (float)segs;
				float c0 = cosf(a0), s0 = sinf(a0);
				float c1 = cosf(a1), s1 = sinf(a1);
				glVertex3f(center[0] + c0 * r0, center[1] + s0 * r0, center[2]);
				glVertex3f(center[0] + c0 * r1, center[1] + s0 * r1, center[2]);
				glVertex3f(center[0] + c1 * r1, center[1] + s1 * r1, center[2]);
				glVertex3f(center[0] + c1 * r0, center[1] + s1 * r0, center[2]);
			}
			glEnd();
		}
	}

	static void SpawnDlight(int key, const float pos[3], float radius, unsigned char r, unsigned char g, unsigned char b, float life)
	{
		if (!gEngfuncs.pEfxAPI || !gEngfuncs.pEfxAPI->CL_AllocDlight)
			return;
		dlight_t *dl = gEngfuncs.pEfxAPI->CL_AllocDlight(key);
		if (!dl)
			return;
		dl->origin[0] = pos[0];
		dl->origin[1] = pos[1];
		dl->origin[2] = pos[2];
		dl->radius = radius;
		dl->color.r = r;
		dl->color.g = g;
		dl->color.b = b;
		dl->die = (float)gEngfuncs.GetClientTime() + life;
		dl->decay = radius / (life + 0.01f);
	}

	static float GetLiveStunLeft(float now)
	{
		if (!g_Zeus.active || g_Zeus.stunId <= 0)
			return 0.0f;
		float rem = g_Zeus.stunLeft - (now - g_Zeus.syncTime);
		return rem > 0.0f ? rem : 0.0f;
	}

	static float GetLiveCooldownLeft(float now)
	{
		if (!g_Zeus.active || g_Zeus.taggerId <= 0)
			return 0.0f;
		float rem = g_Zeus.cdLeft - (now - g_Zeus.syncTime);
		return rem > 0.0f ? rem : 0.0f;
	}

	static float DistPointToSegSq3(const float p[3], const float a[3], const float b[3])
	{
		float ab[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
		float ap[3] = { p[0] - a[0], p[1] - a[1], p[2] - a[2] };
		float abSq = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
		if (abSq < 0.0001f)
			return ap[0] * ap[0] + ap[1] * ap[1] + ap[2] * ap[2];
		float t = (ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2]) / abSq;
		t = Clamp01(t);
		float dx = p[0] - (a[0] + ab[0] * t);
		float dy = p[1] - (a[1] + ab[1] * t);
		float dz = p[2] - (a[2] + ab[2] * t);
		return dx * dx + dy * dy + dz * dz;
	}
}

void ZeusFX_Reset(void)
{
	g_Zeus = ZeusState();
	memset(g_Bolts, 0, sizeof(g_Bolts));
	g_NextBoltIdx = 0;
}

bool ZeusFX_IsActive(void)
{
	return g_Zeus.active;
}

bool ZeusFX_DirectorMessage(const char *msg)
{
	if (!msg || strncmp(msg, "ZEUS:", 5) != 0)
		return false;

	char type = msg[5];
	if (type == 'S' && msg[6] == ':')
	{
		int active = 0, players = 0, taggerId = 0, stunId = 0;
		float stunLeft = 0.0f, stunMax = 6.0f, cdLeft = 0.0f, cdMax = 3.0f, range = 240.0f;
		if (sscanf(msg + 7, "%d:%d:%d:%d:%f:%f:%f:%f:%f",
		           &active, &players, &taggerId, &stunId,
		           &stunLeft, &stunMax, &cdLeft, &cdMax, &range) >= 4)
		{
			g_Zeus.active = (active != 0);
			g_Zeus.players = players;
			g_Zeus.taggerId = taggerId;
			g_Zeus.stunId = stunId;
			g_Zeus.stunLeft = stunLeft > 0.0f ? stunLeft : 0.0f;
			g_Zeus.stunMax = stunMax > 0.1f ? stunMax : 6.0f;
			g_Zeus.cdLeft = cdLeft > 0.0f ? cdLeft : 0.0f;
			g_Zeus.cdMax = cdMax > 0.1f ? cdMax : 3.0f;
			g_Zeus.range = (range >= 80.0f && range <= 600.0f) ? range : 240.0f;
			g_Zeus.syncTime = (float)gEngfuncs.GetClientTime();
			if (!g_Zeus.active)
				g_Zeus.aimValid = false;
		}
		return true;
	}
	if (type == 'N' && msg[6] == ':')
	{
		int tid = 0;
		const char *colon = strchr(msg + 7, ':');
		if (colon)
		{
			tid = atoi(msg + 7);
			if (tid == g_Zeus.taggerId || tid >= 0)
			{
				strncpy(g_Zeus.taggerName, colon + 1, sizeof(g_Zeus.taggerName) - 1);
				g_Zeus.taggerName[sizeof(g_Zeus.taggerName) - 1] = '\0';
			}
		}
		return true;
	}
	if (type == 'F' && msg[6] == ':')
	{
		float sx = 0, sy = 0, sz = 0, ex = 0, ey = 0, ez = 0;
		int hitId = 0;
		if (sscanf(msg + 7, "%f:%f:%f:%f:%f:%f:%d", &sx, &sy, &sz, &ex, &ey, &ez, &hitId) >= 6)
		{
			float now = (float)gEngfuncs.GetClientTime();
			ZeusBolt &b = g_Bolts[g_NextBoltIdx];
			g_NextBoltIdx = (g_NextBoltIdx + 1) % kMaxBolts;
			b.active = true;
			b.start[0] = sx; b.start[1] = sy; b.start[2] = sz;
			b.end[0] = ex; b.end[1] = ey; b.end[2] = ez;
			b.spawnTime = now;
			b.hitId = hitId;
			b.seed = (unsigned int)(now * 10000.0f) ^ (unsigned int)(g_NextBoltIdx * 2654435761u);

			// Real GoldSrc dynamic light flash illuminating snow, walls, fences & water!
			SpawnDlight(400 + g_NextBoltIdx * 2, b.start, 185.0f, 70, 225, 255, 0.28f);
			SpawnDlight(401 + g_NextBoltIdx * 2, b.end, (hitId > 0) ? 310.0f : 230.0f,
			            (hitId > 0) ? 110 : 55, (hitId > 0) ? 245 : 210, 255, 0.42f);
		}
		return true;
	}
	return false;
}

void ZeusFX_Draw3D(void)
{
	float now = (float)gEngfuncs.GetClientTime();
	bool anyBolt = false;
	for (int i = 0; i < kMaxBolts; i++)
	{
		if (g_Bolts[i].active)
		{
			if (now - g_Bolts[i].spawnTime >= kBoltDuration)
				g_Bolts[i].active = false;
			else
				anyBolt = true;
		}
	}

	g_Zeus.aimValid = false;
	g_Zeus.aimLocked = false;

	if (!g_Zeus.active && !anyBolt)
		return;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
	if (!pLocal || pLocal->index <= 0)
		return;

	float camPos[3] = { pLocal->origin[0], pLocal->origin[1], pLocal->origin[2] + 18.0f };
	SpecXRay_GetCameraOrigin(camPos);

	glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_POLYGON_BIT | GL_LINE_BIT);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glDisable(GL_FOG);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);

	// -------------------------------------------------------------------------
	// 1. Live Tagger Range Visualizer (Ground Ring + Aim-Ray Distance Guide)
	// -------------------------------------------------------------------------
	float stunLeft = GetLiveStunLeft(now);
	float cdLeft = GetLiveCooldownLeft(now);
	bool isLocalTagger = g_Zeus.active && (pLocal->index == g_Zeus.taggerId);
	bool isLocalStunned = isLocalTagger && (g_Zeus.stunId == pLocal->index) && (stunLeft > 0.0f);

	if (isLocalTagger && !isLocalStunned)
	{
		float range = g_Zeus.range;
		bool ready = (cdLeft <= 0.01f);
		float chargeFrac = ready ? 1.0f : Clamp01(1.0f - (cdLeft / (g_Zeus.cdMax > 0.1f ? g_Zeus.cdMax : 3.0f)));

		// Trace ground height below player so ring hugs floors/curbs cleanly
		float floorPos[3] = { pLocal->origin[0], pLocal->origin[1], pLocal->origin[2] - 32.0f };
		if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_PlayerTrace)
		{
			float pStart[3] = { pLocal->origin[0], pLocal->origin[1], pLocal->origin[2] };
			float pEnd[3]   = { pLocal->origin[0], pLocal->origin[1], pLocal->origin[2] - 96.0f };
			pmtrace_t trFloor;
			gEngfuncs.pEventAPI->EV_PushPMStates();
			gEngfuncs.pEventAPI->EV_SetSolidPlayers(-1);
			gEngfuncs.pEventAPI->EV_SetTraceHull(2);
			gEngfuncs.pEventAPI->EV_PlayerTrace(pStart, pEnd, PM_WORLD_ONLY, -1, &trFloor);
			gEngfuncs.pEventAPI->EV_PopPMStates();
			floorPos[2] = trFloor.endpos[2] + 4.0f;
		}

		// Compute aim ray (eye -> wall/range) + detect runner target in range
		float viewAng[3] = { 0 };
		if (gEngfuncs.GetViewAngles)
			gEngfuncs.GetViewAngles(viewAng);
		float fwd[3], right[3], up[3];
		if (gEngfuncs.pfnAngleVectors)
		{
			gEngfuncs.pfnAngleVectors(viewAng, fwd, right, up);
		}
		else
		{
			SpecXRay_GetCameraForward(fwd);
			BuildBasis(fwd, right, up);
		}

		float eyePos[3] = { camPos[0], camPos[1], camPos[2] };
		float rayMax[3] = { eyePos[0] + fwd[0] * range, eyePos[1] + fwd[1] * range, eyePos[2] + fwd[2] * range };
		float wallEnd[3] = { rayMax[0], rayMax[1], rayMax[2] };

		if (gEngfuncs.pEventAPI && gEngfuncs.pEventAPI->EV_PlayerTrace)
		{
			pmtrace_t trAim;
			gEngfuncs.pEventAPI->EV_PushPMStates();
			gEngfuncs.pEventAPI->EV_SetSolidPlayers(-1);
			gEngfuncs.pEventAPI->EV_SetTraceHull(2);
			gEngfuncs.pEventAPI->EV_PlayerTrace(eyePos, rayMax, PM_WORLD_ONLY, -1, &trAim);
			gEngfuncs.pEventAPI->EV_PopPMStates();
			wallEnd[0] = trAim.endpos[0];
			wallEnd[1] = trAim.endpos[1];
			wallEnd[2] = trAim.endpos[2];
		}

		// Check if any alive runner is inside range & lockable under aim ray
		float bestLockSq = 1e9f;
		float lockPt[3] = { wallEnd[0], wallEnd[1], wallEnd[2] };
		bool bLocked = false;
		float lockedDist = 0.0f;
		const float kHitRadSq = 30.0f * 30.0f;

		for (int i = 1; i <= 32; i++)
		{
			if (i == pLocal->index) continue;
			cl_entity_t *pe = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(i) : NULL;
			if (!pe || !pe->player || !SpecXRay_IsPlayerAliveAndFresh(i, pe, false))
				continue;

			float dPlayer = VecDist3(eyePos, pe->origin);
			if (dPlayer <= range + 14.0f)
			{
				// Subtle feet halo under every runner currently inside Zeus reach!
				float rFloor[3] = { pe->origin[0], pe->origin[1], pe->origin[2] - 32.0f };
				float pulse = 0.35f + 0.25f * sinf(now * 9.0f + (float)i);
				DrawFlatCircleBand3D(rFloor, 24.0f, 3.0f, 20, 1, 0.0f,
				                     ready ? 1.0f : 0.35f, ready ? 0.85f : 0.65f, ready ? 0.25f : 0.95f,
				                     pulse * (ready ? 0.9f : 0.45f));

				// Ray proximity check (knees / chest / head)
				for (int s = 0; s < 3; s++)
				{
					float pt[3] = { pe->origin[0], pe->origin[1], pe->origin[2] + (s == 0 ? -12.0f : (s == 1 ? 6.0f : 22.0f)) };
					float segSq = DistPointToSegSq3(pt, eyePos, wallEnd);
					if (segSq <= kHitRadSq)
					{
						float toT[3] = { pt[0] - eyePos[0], pt[1] - eyePos[1], pt[2] - eyePos[2] };
						if (toT[0] * fwd[0] + toT[1] * fwd[1] + toT[2] * fwd[2] > 0.0f)
						{
							float dSq = toT[0] * toT[0] + toT[1] * toT[1] + toT[2] * toT[2];
							if (dSq < bestLockSq)
							{
								bestLockSq = dSq;
								lockPt[0] = pt[0]; lockPt[1] = pt[1]; lockPt[2] = pt[2];
								bLocked = true;
								lockedDist = sqrtf(dSq);
							}
						}
					}
				}
			}
		}

		// Color palette shifts instantly: Dim Slate-Blue (charging) -> Electric Cyan (ready) -> Bright Gold (target locked!)
		float colR = bLocked && ready ? 1.0f : (ready ? 0.18f : 0.22f);
		float colG = bLocked && ready ? 0.88f : (ready ? 0.92f : 0.50f);
		float colB = bLocked && ready ? 0.28f : (ready ? 1.0f : 0.78f);

		// A) 3D Ground Range Perimeter Ring (rotates smoothly, shows exact Zeus hit distance around you!)
		float rot = now * (ready ? 0.55f : 0.22f);
		DrawFlatCircleBand3D(floorPos, range, ready ? 4.2f : 2.6f, 64, 2, rot,
		                     colR, colG, colB, ready ? 0.52f : 0.24f);
		DrawFlatCircleBand3D(floorPos, range, 1.4f, 64, 1, 0.0f,
		                     colR, colG, colB, ready ? 0.28f : 0.14f);
		// Expanding cooldown fill ring when recharging!
		if (!ready)
		{
			DrawFlatCircleBand3D(floorPos, range * chargeFrac, 3.0f, 48, 1, 0.0f,
			                     0.22f, 0.86f, 1.0f, 0.45f);
		}

		// B) 3D Aim-Ray Distance Guide & Terminal Target Ring
		float muzPos[3] = {
			eyePos[0] + fwd[0] * 18.0f + right[0] * 6.5f - up[0] * 5.2f,
			eyePos[1] + fwd[1] * 18.0f + right[1] * 6.5f - up[1] * 5.2f,
			eyePos[2] + fwd[2] * 18.0f + right[2] * 6.5f - up[2] * 5.2f
		};
		float targetEnd[3] = {
			bLocked ? lockPt[0] : wallEnd[0],
			bLocked ? lockPt[1] : wallEnd[1],
			bLocked ? lockPt[2] : wallEnd[2]
		};
		float beamLen = VecDist3(eyePos, targetEnd);
		g_Zeus.aimValid = true;
		g_Zeus.aimDist = beamLen;
		g_Zeus.aimLocked = (bLocked && ready);
		g_Zeus.lockedDist = lockedDist;

		// Translucent laser-plasma guide line + ticks every 60u
		DrawGlowSegment3D(muzPos, targetEnd, bLocked && ready ? 1.5f : 0.85f,
		                  colR, colG, colB, bLocked && ready ? 0.65f : (ready ? 0.30f : 0.14f), camPos);
		for (float tickD = 60.0f; tickD < beamLen - 10.0f && tickD < range; tickD += 60.0f)
		{
			float tp[3] = { eyePos[0] + fwd[0] * tickD, eyePos[1] + fwd[1] * tickD, eyePos[2] + fwd[2] * tickD };
			DrawBillboardRing3D(tp, 3.2f, 0.7f, 10, colR, colG, colB, ready ? 0.38f : 0.15f, camPos);
		}
		// Exact max-range / hit-point terminal reticle!
		float termRad = bLocked && ready ? (11.0f + 2.5f * sinf(now * 16.0f)) : 6.8f;
		DrawBillboardRing3D(targetEnd, termRad, bLocked && ready ? 1.9f : 1.2f, 20,
		                    colR, colG, colB, bLocked && ready ? 0.90f : (ready ? 0.62f : 0.28f), camPos);
		DrawBillboardRing3D(targetEnd, termRad * 0.32f, 0.9f, 12,
		                    1.0f, 1.0f, 1.0f, bLocked && ready ? 0.95f : (ready ? 0.55f : 0.22f), camPos);
	}

	// -------------------------------------------------------------------------
	// 2. Active Fired Zeus Bolts (Volumetric Multi-Branch 3D Lightning + Helix + Sparks!)
	// -------------------------------------------------------------------------
	for (int bi = 0; bi < kMaxBolts; bi++)
	{
		const ZeusBolt &b = g_Bolts[bi];
		if (!b.active) continue;

		float age = now - b.spawnTime;
		float t = Clamp01(age / kBoltDuration);
		float life = 1.0f - t;
		float flash = powf(life, 0.55f); // Punchy bright start, crisp crackling fade
		unsigned int jitterTick = (unsigned int)(now * 20.0f);
		unsigned int dynSeed = b.seed ^ (jitterTick * 2654435761u);

		float dir[3];
		VecSub3(b.end, b.start, dir);
		float len = VecLen3(dir);
		if (len < 1.0f) continue;
		VecNorm3(dir);
		float right[3], up[3];
		BuildBasis(dir, right, up);

		// A) Main jagged lightning bolt (3 volumetric plasma layers!)
		constexpr int kSegs = 16;
		float mainPts[kSegs + 1][3];
		float mainJitter = (len * 0.065f) + 5.0f;
		if (mainJitter > 22.0f) mainJitter = 22.0f;
		BuildJaggedPolyline(b.start, b.end, kSegs, mainJitter, dynSeed, mainPts);

		DrawPlasmaRibbon3D(mainPts, kSegs + 1, 7.5f * flash, 0.08f, 0.45f, 1.0f, 0.24f * flash, camPos, true);
		DrawPlasmaRibbon3D(mainPts, kSegs + 1, 3.2f * flash, 0.22f, 0.92f, 1.0f, 0.68f * flash, camPos, true);
		DrawPlasmaRibbon3D(mainPts, kSegs + 1, 1.15f * flash, 0.96f, 1.0f, 1.0f, 0.98f * flash, camPos, true);

		// B) 6 Branching Secondary Forks flaring off main nodes!
		for (int fi = 0; fi < 6; fi++)
		{
			unsigned int fSeed = dynSeed ^ ((unsigned int)(fi + 1) * 1597334677u);
			int nodeIdx = 2 + (fi * 2) % (kSegs - 3);
			float root[3] = { mainPts[nodeIdx][0], mainPts[nodeIdx][1], mainPts[nodeIdx][2] };
			float forkLen = 22.0f + 28.0f * (0.5f + 0.5f * HashSigned(fSeed + 17u));
			float spreadR = HashSigned(fSeed + 31u) * 0.95f;
			float spreadU = HashSigned(fSeed + 47u) * 0.95f;
			float fDir[3] = {
				dir[0] * 0.72f + right[0] * spreadR + up[0] * spreadU,
				dir[1] * 0.72f + right[1] * spreadR + up[1] * spreadU,
				dir[2] * 0.72f + right[2] * spreadR + up[2] * spreadU
			};
			VecNorm3(fDir);
			float tip[3] = { root[0] + fDir[0] * forkLen, root[1] + fDir[1] * forkLen, root[2] + fDir[2] * forkLen };
			float forkPts[6][3];
			BuildJaggedPolyline(root, tip, 5, 7.5f, fSeed, forkPts);
			DrawPlasmaRibbon3D(forkPts, 6, 2.2f * flash, 0.20f, 0.85f, 1.0f, 0.52f * flash, camPos, true);
			DrawPlasmaRibbon3D(forkPts, 6, 0.75f * flash, 0.95f, 1.0f, 1.0f, 0.85f * flash, camPos, true);
		}

		// C) Futuristic CS:GO Helical Plasma Coil spiraling around the bolt!
		if (t < 0.45f)
		{
			float hFade = Clamp01(1.0f - (t / 0.45f));
			constexpr int kHelixPts = 28;
			float helixPts[kHelixPts][3];
			for (int hi = 0; hi < kHelixPts; hi++)
			{
				float u = (float)hi / (float)(kHelixPts - 1);
				float ang = u * 4.5f * kPi + now * 28.0f;
				float rad = (5.0f + 6.0f * sinf(u * kPi)) * (0.65f + 0.35f * t);
				helixPts[hi][0] = b.start[0] + (b.end[0] - b.start[0]) * u + (right[0] * cosf(ang) + up[0] * sinf(ang)) * rad;
				helixPts[hi][1] = b.start[1] + (b.end[1] - b.start[1]) * u + (right[1] * cosf(ang) + up[1] * sinf(ang)) * rad;
				helixPts[hi][2] = b.start[2] + (b.end[2] - b.start[2]) * u + (right[2] * cosf(ang) + up[2] * sinf(ang)) * rad;
			}
			DrawPlasmaRibbon3D(helixPts, kHelixPts, 1.4f * hFade, 0.35f, 0.95f, 1.0f, 0.72f * hFade, camPos, true);
		}

		// D) Impact Shockwave Rings + Muzzle Flare + 16 Radial Crackling Spark Streaks!
		float impactScale = (b.hitId > 0) ? 1.45f : 1.0f;
		DrawBillboardRing3D(b.start, 6.0f + 16.0f * t, 2.2f * flash, 16, 0.45f, 0.95f, 1.0f, 0.70f * flash, camPos);
		DrawBillboardRing3D(b.end, (8.0f + 46.0f * t) * impactScale, 3.2f * flash, 24, 0.28f, 0.90f, 1.0f, 0.85f * flash, camPos);
		DrawBillboardRing3D(b.end, (4.0f + 22.0f * t) * impactScale, 4.0f * flash, 18, 1.0f, 1.0f, 1.0f, 0.65f * flash, camPos);

		for (int si = 0; si < 16; si++)
		{
			unsigned int sSeed = b.seed ^ ((unsigned int)(si + 1) * 2246822519u);
			float sd[3] = {
				HashSigned(sSeed + 11u),
				HashSigned(sSeed + 23u),
				HashSigned(sSeed + 37u) + 0.25f
			};
			VecNorm3(sd);
			float spd = (55.0f + 65.0f * (0.5f + 0.5f * HashSigned(sSeed + 53u))) * impactScale;
			float r0 = spd * t * 0.65f;
			float r1 = r0 + (12.0f + 14.0f * flash);
			float sa[3] = { b.end[0] + sd[0] * r0, b.end[1] + sd[1] * r0, b.end[2] + sd[2] * r0 };
			float sb[3] = { b.end[0] + sd[0] * r1, b.end[1] + sd[1] * r1, b.end[2] + sd[2] * r1 };
			DrawGlowSegment3D(sa, sb, 1.15f * flash, 0.72f, 0.96f, 1.0f, 0.90f * flash, camPos);
		}
	}

	// -------------------------------------------------------------------------
	// 3. Stunned Player 3D Spiraling Electric Cage (6.0 seconds, visible to ALL!)
	// -------------------------------------------------------------------------
	if (g_Zeus.active && g_Zeus.stunId >= 1 && g_Zeus.stunId <= 32 && stunLeft > 0.0f)
	{
		cl_entity_t *ps = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(g_Zeus.stunId) : NULL;
		if (ps && ps->player)
		{
			float sOrg[3] = { ps->origin[0], ps->origin[1], ps->origin[2] };
			unsigned int stunTick = (unsigned int)(now * 16.0f);
			// Pulsing cyan ground ring at stunned player's feet
			float feetPos[3] = { sOrg[0], sOrg[1], sOrg[2] - 32.0f };
			DrawFlatCircleBand3D(feetPos, 26.0f + 3.0f * sinf(now * 14.0f), 3.6f, 28, 1, 0.0f,
			                     0.15f, 0.88f, 1.0f, 0.68f);

			// 3 rotating spiraling electric arcs wrapping around their torso!
			if (g_Zeus.stunId != pLocal->index)
			{
				for (int ai = 0; ai < 3; ai++)
				{
					constexpr int kArcPts = 14;
					float arcPts[kArcPts][3];
					float baseAng = now * 5.2f + (float)ai * (2.0f * kPi / 3.0f);
					for (int k = 0; k < kArcPts; k++)
					{
						float u = (float)k / (float)(kArcPts - 1);
						float ang = baseAng + u * 2.4f * kPi;
						unsigned int hh = stunTick * 73856093u ^ ((unsigned int)(ai * 31 + k) * 19349663u);
						float rad = 21.0f + HashSigned(hh) * 5.5f;
						arcPts[k][0] = sOrg[0] + cosf(ang) * rad;
						arcPts[k][1] = sOrg[1] + sinf(ang) * rad;
						arcPts[k][2] = (sOrg[2] - 28.0f) + u * 62.0f + HashSigned(hh ^ 0x5A5Au) * 2.8f;
					}
					DrawPlasmaRibbon3D(arcPts, kArcPts, 2.3f, 0.12f, 0.72f, 1.0f, 0.55f, camPos, true);
					DrawPlasmaRibbon3D(arcPts, kArcPts, 0.85f, 0.92f, 1.0f, 1.0f, 0.92f, camPos, true);
				}
			}
		}
	}

	glPopAttrib();
}

void ZeusFX_RenderHUD(ImDrawList *drawList, int screenW, int screenH, float scale, ImFont *pFontSmall, ImFont *pFontBoldSmall)
{
	if (!drawList || !g_Zeus.active || screenW <= 0 || screenH <= 0)
		return;

	cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer ? gEngfuncs.GetLocalPlayer() : NULL;
	if (!pLocal || pLocal->index <= 0)
		return;

	float now = (float)gEngfuncs.GetClientTime();
	float stunLeft = GetLiveStunLeft(now);
	float cdLeft = GetLiveCooldownLeft(now);
	bool isTagger = (pLocal->index == g_Zeus.taggerId);
	bool isLocalStunned = (g_Zeus.stunId == pLocal->index) && (stunLeft > 0.0f);

	ImFont *font = pFontSmall ? pFontSmall : ImGui::GetFont();
	ImFont *bold = pFontBoldSmall ? pFontBoldSmall : font;
	float fSmall = 12.5f * scale;
	float fBold = 13.5f * scale;

	// -------------------------------------------------------------------------
	// 1. Top-Center Role Status Pill
	// -------------------------------------------------------------------------
	char pillText[128];
	ImU32 accentCol = IM_COL32(60, 225, 255, 255);

	if (g_Zeus.players < 2)
	{
		snprintf(pillText, sizeof(pillText), "ЗЕВС-ДОГОНЯЛКИ  •  ОЖИДАНИЕ ИГРОКОВ (%d/2)", g_Zeus.players);
		accentCol = IM_COL32(120, 210, 255, 240);
	}
	else if (isLocalStunned)
	{
		snprintf(pillText, sizeof(pillText), "ВЫ ДОГОНЯЕТЕ  •  ОГЛУШЕНЫ %.1f с", stunLeft);
		accentCol = IM_COL32(80, 200, 255, 255);
	}
	else if (isTagger)
	{
		snprintf(pillText, sizeof(pillText), "ВЫ ДОГОНЯЕТЕ  •  ЗЕВС x27");
		accentCol = g_Zeus.aimLocked ? IM_COL32(255, 224, 90, 255) : IM_COL32(50, 232, 255, 255);
	}
	else
	{
		if (g_Zeus.taggerName[0])
			snprintf(pillText, sizeof(pillText), "УБЕГАЙТЕ ОТ: %s", g_Zeus.taggerName);
		else
			snprintf(pillText, sizeof(pillText), "УБЕГАЙТЕ ОТ ДОГОНЯЮЩЕГО");
		accentCol = IM_COL32(75, 245, 165, 255);
	}

	ImVec2 pillSz = bold->CalcTextSizeA(fBold, FLT_MAX, 0.0f, pillText);
	float pillPadX = 16.0f * scale;
	float pillH = 28.0f * scale;
	float pillW = pillSz.x + pillPadX * 2.0f;
	float pillX = (screenW - pillW) * 0.5f;
	float pillY = 18.0f * scale;

	drawList->AddRectFilled(ImVec2(pillX, pillY), ImVec2(pillX + pillW, pillY + pillH), IM_COL32(10, 14, 22, 215), 6.0f * scale);
	drawList->AddRect(ImVec2(pillX, pillY), ImVec2(pillX + pillW, pillY + pillH), accentCol, 6.0f * scale, 0, 1.4f * scale);
	drawList->AddText(bold, fBold, ImVec2(pillX + pillPadX, pillY + (pillH - pillSz.y) * 0.5f), accentCol, pillText);

	// -------------------------------------------------------------------------
	// 2. Electric Shock Screen-Edge Vignette + 6.0s Stun Progress Bar (Local Victim!)
	// -------------------------------------------------------------------------
	if (isLocalStunned)
	{
		float stunMax = g_Zeus.stunMax > 0.1f ? g_Zeus.stunMax : 6.0f;
		float frac = Clamp01(stunLeft / stunMax);
		float pulse = 0.72f + 0.28f * sinf(now * 18.0f);
		int edgeA = (int)(55.0f * pulse * (0.4f + 0.6f * frac));
		float edgeW = 36.0f * scale;

		// Soft electric blue shock vignette on screen borders
		drawList->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(screenW, edgeW),
			IM_COL32(45, 200, 255, edgeA), IM_COL32(45, 200, 255, edgeA), IM_COL32(45, 200, 255, 0), IM_COL32(45, 200, 255, 0));
		drawList->AddRectFilledMultiColor(ImVec2(0, screenH - edgeW), ImVec2(screenW, screenH),
			IM_COL32(45, 200, 255, 0), IM_COL32(45, 200, 255, 0), IM_COL32(45, 200, 255, edgeA), IM_COL32(45, 200, 255, edgeA));
		drawList->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(edgeW, screenH),
			IM_COL32(45, 200, 255, edgeA), IM_COL32(45, 200, 255, 0), IM_COL32(45, 200, 255, 0), IM_COL32(45, 200, 255, edgeA));
		drawList->AddRectFilledMultiColor(ImVec2(screenW - edgeW, 0), ImVec2(screenW, screenH),
			IM_COL32(45, 200, 255, 0), IM_COL32(45, 200, 255, edgeA), IM_COL32(45, 200, 255, edgeA), IM_COL32(45, 200, 255, 0));

		float cardW = 340.0f * scale;
		float cardH = 62.0f * scale;
		float cardX = (screenW - cardW) * 0.5f;
		float cardY = screenH * 0.68f;

		drawList->AddRectFilled(ImVec2(cardX, cardY), ImVec2(cardX + cardW, cardY + cardH), IM_COL32(8, 13, 24, 230), 8.0f * scale);
		drawList->AddRect(ImVec2(cardX, cardY), ImVec2(cardX + cardW, cardY + cardH),
		                  IM_COL32(70, 220, 255, (int)(220.0f * pulse)), 8.0f * scale, 0, 1.8f * scale);

		const char *stunTitle = "ОГЛУШЁН (ЗЕВС)";
		char timerStr[32];
		snprintf(timerStr, sizeof(timerStr), "%.1f с", stunLeft);
		ImVec2 ts = bold->CalcTextSizeA(fBold, FLT_MAX, 0.0f, timerStr);
		drawList->AddText(bold, fBold, ImVec2(cardX + 14.0f * scale, cardY + 8.0f * scale), IM_COL32(235, 250, 255, 255), stunTitle);
		drawList->AddText(bold, fBold, ImVec2(cardX + cardW - 14.0f * scale - ts.x, cardY + 8.0f * scale), IM_COL32(90, 235, 255, 255), timerStr);

		float barX = cardX + 14.0f * scale;
		float barY = cardY + 30.0f * scale;
		float barW = cardW - 28.0f * scale;
		float barH = 11.0f * scale;
		float fillW = barW * frac;
		drawList->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW, barY + barH), IM_COL32(20, 32, 52, 235), 4.0f * scale);
		if (fillW > 2.0f)
		{
			drawList->AddRectFilledMultiColor(ImVec2(barX, barY), ImVec2(barX + fillW, barY + barH),
				IM_COL32(0, 145, 255, 255), IM_COL32(140, 250, 255, 255),
				IM_COL32(140, 250, 255, 255), IM_COL32(0, 145, 255, 255));
			// Glowing leading spark tip
			drawList->AddCircleFilled(ImVec2(barX + fillW, barY + barH * 0.5f), 6.5f * scale * pulse, IM_COL32(190, 252, 255, 210), 12);
		}
		drawList->AddText(font, fSmall * 0.88f, ImVec2(barX, cardY + 45.0f * scale),
		                  IM_COL32(190, 215, 240, 220), "После оглушения вы догоняете!");
	}

	// -------------------------------------------------------------------------
	// 3. Crosshair-Adjacent Zeus Charge / Range Bar (Local Tagger Only!)
	// -------------------------------------------------------------------------
	if (isTagger && !isLocalStunned)
	{
		bool ready = (cdLeft <= 0.01f);
		float cdMax = g_Zeus.cdMax > 0.1f ? g_Zeus.cdMax : 3.0f;
		float chargeFrac = ready ? 1.0f : Clamp01(1.0f - (cdLeft / cdMax));

		float barW = 164.0f * scale;
		float barH = 7.0f * scale;
		float barX = (screenW - barW) * 0.5f;
		float barY = screenH * 0.5f + 46.0f * scale;

		drawList->AddRectFilled(ImVec2(barX - 2.0f * scale, barY - 2.0f * scale),
		                        ImVec2(barX + barW + 2.0f * scale, barY + barH + 2.0f * scale),
		                        IM_COL32(8, 12, 20, 210), 4.0f * scale);
		if (chargeFrac > 0.01f)
		{
			ImU32 cL = ready ? (g_Zeus.aimLocked ? IM_COL32(255, 195, 45, 255) : IM_COL32(0, 175, 255, 255)) : IM_COL32(45, 110, 165, 240);
			ImU32 cR = ready ? (g_Zeus.aimLocked ? IM_COL32(255, 248, 175, 255) : IM_COL32(140, 250, 255, 255)) : IM_COL32(75, 215, 255, 240);
			drawList->AddRectFilledMultiColor(ImVec2(barX, barY), ImVec2(barX + barW * chargeFrac, barY + barH),
			                                  cL, cR, cR, cL);
		}

		char infoTxt[64];
		ImU32 txtCol;
		if (!ready)
		{
			snprintf(infoTxt, sizeof(infoTxt), "ЗАРЯД  %.1f с", cdLeft);
			txtCol = IM_COL32(175, 220, 255, 240);
		}
		else if (g_Zeus.aimLocked)
		{
			snprintf(infoTxt, sizeof(infoTxt), "В ЗОНЕ!  %.0f / %.0f u", g_Zeus.lockedDist, g_Zeus.range);
			txtCol = IM_COL32(255, 232, 115, 255);
		}
		else
		{
			snprintf(infoTxt, sizeof(infoTxt), "ГОТОВ  •  %.0f / %.0f u", g_Zeus.aimValid ? g_Zeus.aimDist : g_Zeus.range, g_Zeus.range);
			txtCol = IM_COL32(145, 242, 255, 245);
		}
		ImVec2 isz = bold->CalcTextSizeA(fSmall, FLT_MAX, 0.0f, infoTxt);
		drawList->AddText(bold, fSmall, ImVec2((screenW - isz.x) * 0.5f, barY + barH + 4.0f * scale), txtCol, infoTxt);
	}

	// -------------------------------------------------------------------------
	// 4. World-Space Mini Stun Bar Above Other Stunned Player
	// -------------------------------------------------------------------------
	if (g_Zeus.stunId >= 1 && g_Zeus.stunId <= 32 && g_Zeus.stunId != pLocal->index && stunLeft > 0.0f)
	{
		cl_entity_t *ps = gEngfuncs.GetEntityByIndex ? gEngfuncs.GetEntityByIndex(g_Zeus.stunId) : NULL;
		if (ps && ps->player && gEngfuncs.pTriAPI && gEngfuncs.pTriAPI->WorldToScreen)
		{
			float wp[3] = { ps->origin[0], ps->origin[1], ps->origin[2] + 52.0f };
			float sc[3] = { 0 };
			if (!gEngfuncs.pTriAPI->WorldToScreen(wp, sc))
			{
				float sx = (1.0f + sc[0]) * 0.5f * screenW;
				float sy = (1.0f - sc[1]) * 0.5f * screenH;
				float stunMax = g_Zeus.stunMax > 0.1f ? g_Zeus.stunMax : 6.0f;
				float frac = Clamp01(stunLeft / stunMax);
				float bw = 88.0f * scale;
				float bh = 7.0f * scale;
				drawList->AddRectFilled(ImVec2(sx - bw * 0.5f - 2, sy - 2), ImVec2(sx + bw * 0.5f + 2, sy + bh + 2), IM_COL32(8, 12, 22, 220), 3.0f * scale);
				drawList->AddRectFilled(ImVec2(sx - bw * 0.5f, sy), ImVec2(sx - bw * 0.5f + bw * frac, sy + bh), IM_COL32(65, 225, 255, 255), 2.0f * scale);

				char sbuf[32];
				snprintf(sbuf, sizeof(sbuf), "ОГЛУШЁН %.1fс", stunLeft);
				ImVec2 ssz = bold->CalcTextSizeA(fSmall * 0.9f, FLT_MAX, 0.0f, sbuf);
				drawList->AddText(bold, fSmall * 0.9f, ImVec2(sx - ssz.x * 0.5f, sy - ssz.y - 3.0f * scale), IM_COL32(140, 245, 255, 255), sbuf);
			}
		}
	}
}
