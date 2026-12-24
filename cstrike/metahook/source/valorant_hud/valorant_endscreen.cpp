#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <cl_entity.h>
#include <studio.h>
#include "valorant_hud.h"
#include <math.h>
#include <string.h>

static const float kPi = 3.14159265358979323846f;
static const float kDeg2Rad = kPi / 180.0f;

// Live root horizontal offset per slot so cards track walking players seamlessly!
static float s_SlotRootOffset[ENDSCREEN_MAX_SLOTS][3] = { { 0 } };

enum CoreBoneIdx
{
	B_PELVIS = 0,
	B_SPINE,
	B_SPINE1,
	B_SPINE2,
	B_SPINE3,
	B_NECK,
	B_HEAD,
	B_L_CLAV,
	B_L_UPPER,
	B_L_FORE,
	B_L_HAND,
	B_R_CLAV,
	B_R_UPPER,
	B_R_FORE,
	B_R_HAND,
	B_L_THIGH,
	B_L_CALF,
	B_L_FOOT,
	B_R_THIGH,
	B_R_CALF,
	B_R_FOOT,
	B_COUNT
};

static const char *s_CoreBoneNames[B_COUNT] = {
	"Bip01 Pelvis",
	"Bip01 Spine",
	"Bip01 Spine1",
	"Bip01 Spine2",
	"Bip01 Spine3",
	"Bip01 Neck",
	"Bip01 Head",
	"Bip01 L Clavicle",
	"Bip01 L UpperArm",
	"Bip01 L Forearm",
	"Bip01 L Hand",
	"Bip01 R Clavicle",
	"Bip01 R UpperArm",
	"Bip01 R Forearm",
	"Bip01 R Hand",
	"Bip01 L Thigh",
	"Bip01 L Calf",
	"Bip01 L Foot",
	"Bip01 R Thigh",
	"Bip01 R Calf",
	"Bip01 R Foot"
};

static inline float ClampF(float v, float lo, float hi)
{
	return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline float SmoothStep(float x)
{
	x = ClampF(x, 0.0f, 1.0f);
	return x * x * (3.0f - 2.0f * x);
}

static inline void BuildAxisAngle3x3(const float axis[3], float angleRad, float R[3][3])
{
	float x = axis[0], y = axis[1], z = axis[2];
	float len = sqrtf(x * x + y * y + z * z);
	if (len > 1e-6f) { x /= len; y /= len; z /= len; }
	float c = cosf(angleRad);
	float s = sinf(angleRad);
	float t = 1.0f - c;

	R[0][0] = t * x * x + c;     R[0][1] = t * x * y - s * z; R[0][2] = t * x * z + s * y;
	R[1][0] = t * x * y + s * z; R[1][1] = t * y * y + c;     R[1][2] = t * y * z - s * x;
	R[2][0] = t * x * z - s * y; R[2][1] = t * y * z + s * x; R[2][2] = t * z * z + c;
}

static inline bool IsDescendantOrSelf(const mstudiobone_t *bones, int numBones, int boneIdx, int ancestorIdx)
{
	int cur = boneIdx;
	int guard = 0;
	while (cur >= 0 && cur < numBones && guard < 64)
	{
		if (cur == ancestorIdx)
			return true;
		cur = bones[cur].parent;
		guard++;
	}
	return false;
}

static void RotateBoneSubtreeWorld(
	const mstudiobone_t *bones,
	int numBones,
	float (*boneMat)[3][4],
	int rootIdx,
	const float axisWorld[3],
	float angleDeg)
{
	if (rootIdx < 0 || rootIdx >= numBones || fabsf(angleDeg) < 0.05f)
		return;

	float pivot[3] = {
		boneMat[rootIdx][0][3],
		boneMat[rootIdx][1][3],
		boneMat[rootIdx][2][3]
	};

	float R[3][3];
	BuildAxisAngle3x3(axisWorld, angleDeg * kDeg2Rad, R);

	for (int i = 0; i < numBones; i++)
	{
		if (!IsDescendantOrSelf(bones, numBones, i, rootIdx))
			continue;

		float m[3][4];
		memcpy(m, boneMat[i], sizeof(m));

		for (int c = 0; c < 3; c++)
		{
			float vx = m[0][c], vy = m[1][c], vz = m[2][c];
			boneMat[i][0][c] = R[0][0] * vx + R[0][1] * vy + R[0][2] * vz;
			boneMat[i][1][c] = R[1][0] * vx + R[1][1] * vy + R[1][2] * vz;
			boneMat[i][2][c] = R[2][0] * vx + R[2][1] * vy + R[2][2] * vz;
		}

		float px = m[0][3] - pivot[0];
		float py = m[1][3] - pivot[1];
		float pz = m[2][3] - pivot[2];
		boneMat[i][0][3] = pivot[0] + R[0][0] * px + R[0][1] * py + R[0][2] * pz;
		boneMat[i][1][3] = pivot[1] + R[1][0] * px + R[1][1] * py + R[1][2] * pz;
		boneMat[i][2][3] = pivot[2] + R[2][0] * px + R[2][1] * py + R[2][2] * pz;
	}
}

static void RotateAllAroundPoint(
	int numBones,
	float (*boneMat)[3][4],
	const float pivot[3],
	const float axisWorld[3],
	float angleDeg)
{
	if (fabsf(angleDeg) < 0.05f)
		return;

	float R[3][3];
	BuildAxisAngle3x3(axisWorld, angleDeg * kDeg2Rad, R);

	for (int i = 0; i < numBones; i++)
	{
		float m[3][4];
		memcpy(m, boneMat[i], sizeof(m));

		for (int c = 0; c < 3; c++)
		{
			float vx = m[0][c], vy = m[1][c], vz = m[2][c];
			boneMat[i][0][c] = R[0][0] * vx + R[0][1] * vy + R[0][2] * vz;
			boneMat[i][1][c] = R[1][0] * vx + R[1][1] * vy + R[1][2] * vz;
			boneMat[i][2][c] = R[2][0] * vx + R[2][1] * vy + R[2][2] * vz;
		}

		float px = m[0][3] - pivot[0];
		float py = m[1][3] - pivot[1];
		float pz = m[2][3] - pivot[2];
		boneMat[i][0][3] = pivot[0] + R[0][0] * px + R[0][1] * py + R[0][2] * pz;
		boneMat[i][1][3] = pivot[1] + R[1][0] * px + R[1][1] * py + R[1][2] * pz;
		boneMat[i][2][3] = pivot[2] + R[2][0] * px + R[2][1] * py + R[2][2] * pz;
	}
}

static void TranslateAllBones(int numBones, float (*boneMat)[3][4], float dx, float dy, float dz)
{
	if (fabsf(dx) < 0.001f && fabsf(dy) < 0.001f && fabsf(dz) < 0.001f)
		return;
	for (int i = 0; i < numBones; i++)
	{
		boneMat[i][0][3] += dx;
		boneMat[i][1][3] += dy;
		boneMat[i][2][3] += dz;
	}
}

// Verified character-space rotation signs (yaw=0 -> fwd=+X, left=+Y, up=+Z):
//   +fwdDeg : LEFT arm swings OUT, RIGHT arm swings IN, spine/head tilt RIGHT
//   -fwdDeg : RIGHT arm swings OUT, LEFT arm swings IN, spine/head tilt LEFT
//   +leftDeg: spine/head bow FORWARD, arm/thigh swing BACK, knee/elbow? (elbow bend forward is -leftDeg!)
//   -leftDeg: spine/head lean BACK, arm/thigh swing FORWARD, forearm bends FORWARD (natural elbow hinge!)
//   +upDeg  : twist toward character's LEFT
static inline void RotBone(
	const mstudiobone_t *bones,
	int numBones,
	float (*boneMat)[3][4],
	int idx,
	const float fwd[3],
	const float left[3],
	const float up[3],
	float fwdDeg,
	float leftDeg,
	float upDeg)
{
	if (idx < 0) return;
	if (fabsf(fwdDeg)  > 0.05f) RotateBoneSubtreeWorld(bones, numBones, boneMat, idx, fwd,  fwdDeg);
	if (fabsf(leftDeg) > 0.05f) RotateBoneSubtreeWorld(bones, numBones, boneMat, idx, left, leftDeg);
	if (fabsf(upDeg)   > 0.05f) RotateBoneSubtreeWorld(bones, numBones, boneMat, idx, up,   upDeg);
}

// Helper: rotate a limb STRICTLY bottom-up (forearm hinge FIRST while hanging neutral, THEN upper arm!)
// This completely eliminates twisted/hyperextended elbows on all CS 1.6 models!
static void PoseArmNatural(
	const mstudiobone_t *bones,
	int numBones,
	float (*boneMat)[3][4],
	int upperIdx,
	int foreIdx,
	const float fwd[3],
	const float left[3],
	const float up[3],
	float elbowBendDeg,  // >= 0: natural forward elbow bend!
	float shoulderOutDeg, // signed: +left for L arm out, -fwd for R arm out (pass positive to raise OUT!)
	float shoulderFwdDeg, // positive = swing arm FORWARD in front of body!
	bool isLeft)
{
	// 1. Bend elbow FIRST while arm is in neutral vertical orientation (strictly natural flexion!)
	float bend = ClampF(elbowBendDeg, 0.0f, 115.0f);
	if (bend > 0.1f)
		RotBone(bones, numBones, boneMat, foreIdx, fwd, left, up, 0.0f, -bend, 0.0f);

	// 2. Now swing the shoulder carrying the naturally bent forearm!
	float outAxis = isLeft ? shoulderOutDeg : -shoulderOutDeg;
	RotBone(bones, numBones, boneMat, upperIdx, fwd, left, up, outAxis, -shoulderFwdDeg, 0.0f);
}

// Helper: natural bottom-up leg pose (ankle -> knee -> thigh!)
static void PoseLegNatural(
	const mstudiobone_t *bones,
	int numBones,
	float (*boneMat)[3][4],
	int thighIdx,
	int calfIdx,
	int footIdx,
	const float fwd[3],
	const float left[3],
	const float up[3],
	float kneeBendDeg,    // >= 0: natural backward knee bend!
	float hipFwdDeg,      // positive = swing leg FORWARD!
	float hipOutDeg,      // positive = spread leg OUTWARD!
	bool isLeft)
{
	float knee = ClampF(kneeBendDeg, 0.0f, 120.0f);
	if (knee > 0.1f)
	{
		RotBone(bones, numBones, boneMat, footIdx, fwd, left, up, 0.0f, -knee * 0.45f, 0.0f);
		RotBone(bones, numBones, boneMat, calfIdx, fwd, left, up, 0.0f,  knee, 0.0f);
	}
	float outAxis = isLeft ? hipOutDeg : -hipOutDeg;
	RotBone(bones, numBones, boneMat, thighIdx, fwd, left, up, outAxis, -hipFwdDeg, 0.0f);
}

// Natural knee bounce squat (bottom-up!)
static void ApplyKneeSquat(
	const mstudiobone_t *bones,
	int numBones,
	float (*boneMat)[3][4],
	const int map[B_COUNT],
	const float fwd[3],
	const float left[3],
	const float up[3],
	float amount01)
{
	amount01 = ClampF(amount01, 0.0f, 1.0f);
	if (amount01 <= 0.01f) return;
	PoseLegNatural(bones, numBones, boneMat, map[B_L_THIGH], map[B_L_CALF], map[B_L_FOOT], fwd, left, up,
		52.0f * amount01, 28.0f * amount01, 4.0f * amount01, true);
	PoseLegNatural(bones, numBones, boneMat, map[B_R_THIGH], map[B_R_CALF], map[B_R_FOOT], fwd, left, up,
		52.0f * amount01, 28.0f * amount01, 4.0f * amount01, false);
	TranslateAllBones(numBones, boneMat, 0.0f, 0.0f, -6.5f * amount01);
}

// Smooth crisp walking stride helper (legs + counter-swinging bent arms + vertical bob!)
static void ApplyWalkCycle(
	const mstudiobone_t *bones,
	int numBones,
	float (*boneMat)[3][4],
	const int map[B_COUNT],
	const float fwd[3],
	const float left[3],
	const float up[3],
	float phaseRad,
	float blend01)
{
	blend01 = ClampF(blend01, 0.0f, 1.0f);
	if (blend01 <= 0.01f) return;

	float s = sinf(phaseRad);
	float bob = fabsf(cosf(phaseRad)) * 2.2f * blend01;

	float lHip =  26.0f * s * blend01;
	float rHip = -26.0f * s * blend01;
	float lKnee = (s < 0.0f ? (-s * 34.0f) : 6.0f) * blend01;
	float rKnee = (s > 0.0f ? ( s * 34.0f) : 6.0f) * blend01;

	PoseLegNatural(bones, numBones, boneMat, map[B_L_THIGH], map[B_L_CALF], map[B_L_FOOT], fwd, left, up, lKnee, lHip, 0.0f, true);
	PoseLegNatural(bones, numBones, boneMat, map[B_R_THIGH], map[B_R_CALF], map[B_R_FOOT], fwd, left, up, rKnee, rHip, 0.0f, false);

	// Natural opposite arm swing with relaxed slight elbow bend
	PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up, 18.0f * blend01, 6.0f * blend01, -24.0f * s * blend01, true);
	PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up, 18.0f * blend01, 6.0f * blend01,  24.0f * s * blend01, false);

	// Gentle torso twist & vertical step bounce
	RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up, 0.0f, 4.0f * blend01, -s * 6.0f * blend01);
	TranslateAllBones(numBones, boneMat, 0.0f, 0.0f, bob);
}

void ValorantEndScreen_GetSlotFeetWorld(int slotIdx, float outFeet[3])
{
	if (slotIdx < 0 || slotIdx >= g_HUDState.endScreen.count)
	{
		outFeet[0] = outFeet[1] = outFeet[2] = 0.0f;
		return;
	}
	const ValorantEndScreenSlot &slot = g_HUDState.endScreen.slots[slotIdx];
	outFeet[0] = slot.origin[0] + s_SlotRootOffset[slotIdx][0];
	outFeet[1] = slot.origin[1] + s_SlotRootOffset[slotIdx][1];
	outFeet[2] = slot.origin[2] + 2.0f; // Keep card anchor smoothly on floor level
}

void ValorantEndScreen_ApplyBoneEmote(int slotIdx, void *pHdrVoid, float (*boneMat)[3][4])
{
	if (!pHdrVoid || !boneMat || !g_HUDState.endScreen.active)
		return;
	if (slotIdx < 0 || slotIdx >= g_HUDState.endScreen.count)
		return;

	studiohdr_t *hdr = (studiohdr_t *)pHdrVoid;
	int numBones = hdr->numbones;
	if (numBones < 16 || numBones > 128)
		return;

	const mstudiobone_t *bones = (const mstudiobone_t *)((const unsigned char *)hdr + hdr->boneindex);

	// Resolve Bip01 core indices by name (works on ALL player MDLs: 22..55+ bones!)
	int map[B_COUNT];
	for (int k = 0; k < B_COUNT; k++) map[k] = -1;
	for (int i = 0; i < numBones; i++)
	{
		for (int k = 0; k < B_COUNT; k++)
		{
			if (map[k] < 0 && strcmp(bones[i].name, s_CoreBoneNames[k]) == 0)
			{
				map[k] = i;
				break;
			}
		}
	}
	if (map[B_PELVIS] < 0 || map[B_L_UPPER] < 0 || map[B_R_UPPER] < 0)
		return;

	float yawDeg = 0.0f;
	ValorantEndScreen_GetSlotFacingYaw(slotIdx, yawDeg);
	float yr = yawDeg * kDeg2Rad;
	float fwd[3]  = {  cosf(yr), sinf(yr), 0.0f };
	float left[3] = { -sinf(yr), cosf(yr), 0.0f };
	float up[3]   = {  0.0f,     0.0f,     1.0f };

	float elapsed = gEngfuncs.GetClientTime() - g_HUDState.endScreen.startTime;
	if (elapsed < 0.0f) elapsed = 0.0f;
	float t = elapsed + (float)slotIdx * 0.25f;

	float rootOff[3] = { 0.0f, 0.0f, 0.0f };
	int anim = g_HUDState.endScreen.slots[slotIdx].animId;
	if (anim < 0) anim = 0;
	anim %= 6;

	switch (anim)
	{
	case 0:
	{
		// EMOTE 0: "ВЫХОД + САЛЮТ / ПРИВЕТ" — walks smoothly forward from behind, stops, looks & waves!
		float walkT = SmoothStep(elapsed / 2.6f);
		float walkDist = -42.0f * (1.0f - walkT); // Starts 42u behind, lands right on mark!
		float walkBlend = 1.0f - SmoothStep((elapsed - 2.1f) / 0.6f);
		float poseBlend = SmoothStep((elapsed - 2.3f) / 0.5f);

		ApplyWalkCycle(bones, numBones, boneMat, map, fwd, left, up, elapsed * 6.8f, walkBlend);

		if (poseBlend > 0.01f)
		{
			float wave = sinf(t * 5.8f);
			// Natural cheerful wave: elbow bent ~48° forward, arm raised high & swaying!
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up,
				45.0f * poseBlend, (118.0f + wave * 18.0f) * poseBlend, 18.0f * poseBlend, false);
			// Left hand resting casually near hip
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up,
				38.0f * poseBlend, 16.0f * poseBlend, 6.0f * poseBlend, true);
			RotBone(bones, numBones, boneMat, map[B_HEAD], fwd, left, up, -6.0f * poseBlend, -4.0f * poseBlend, wave * 6.0f * poseBlend);
		}

		rootOff[0] = fwd[0] * walkDist;
		rootOff[1] = fwd[1] * walkDist;
		break;
	}
	case 1:
	{
		// EMOTE 1: "САЛЬТО НАЗАД!" — crouch wind-up -> 360° mid-air backflip -> hero landing -> V cheer!
		float cyc = fmodf(elapsed, 4.6f);
		if (cyc < 0.7f)
		{
			// Walk slightly in & hype bounce
			float bob = 0.5f + 0.5f * sinf(cyc * 9.0f);
			ApplyKneeSquat(bones, numBones, boneMat, map, fwd, left, up, bob * 0.25f);
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up, 35.0f, 18.0f, 12.0f, true);
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up, 35.0f, 18.0f, 12.0f, false);
		}
		else if (cyc < 1.2f)
		{
			// Wind-up deep crouch
			float p = SmoothStep((cyc - 0.7f) / 0.5f);
			ApplyKneeSquat(bones, numBones, boneMat, map, fwd, left, up, 0.85f * p);
			RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up, 0.0f, 18.0f * p, 0.0f);
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up, 28.0f * p, 12.0f * p, -32.0f * p, true);
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up, 28.0f * p, 12.0f * p, -32.0f * p, false);
		}
		else if (cyc < 2.25f)
		{
			// AIRBORNE 360° BACKFLIP!
			float p = (cyc - 1.2f) / 1.05f;
			float height = 46.0f * 4.0f * p * (1.0f - p); // Crisp parabolic jump arc
			float flipDeg = -360.0f * SmoothStep(p);       // Negative leftDeg = lean/rotate BACKWARD!
			float tuck = sinf(p * kPi);                    // Tuck knees cleanly mid-air!

			PoseLegNatural(bones, numBones, boneMat, map[B_L_THIGH], map[B_L_CALF], map[B_L_FOOT], fwd, left, up, 88.0f * tuck, 58.0f * tuck, 4.0f, true);
			PoseLegNatural(bones, numBones, boneMat, map[B_R_THIGH], map[B_R_CALF], map[B_R_FOOT], fwd, left, up, 88.0f * tuck, 58.0f * tuck, 4.0f, false);
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up, 65.0f * tuck, 22.0f, 52.0f * tuck, true);
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up, 65.0f * tuck, 22.0f, 52.0f * tuck, false);

			float pelvisPivot[3] = {
				boneMat[map[B_PELVIS]][0][3],
				boneMat[map[B_PELVIS]][1][3],
				boneMat[map[B_PELVIS]][2][3]
			};
			RotateAllAroundPoint(numBones, boneMat, pelvisPivot, left, flipDeg);
			TranslateAllBones(numBones, boneMat, 0.0f, 0.0f, height);
			rootOff[2] = height;
		}
		else if (cyc < 2.75f)
		{
			// Soft athletic landing absorb!
			float p = 1.0f - SmoothStep((cyc - 2.25f) / 0.5f);
			ApplyKneeSquat(bones, numBones, boneMat, map, fwd, left, up, 0.65f * p);
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up, 35.0f, 32.0f, 18.0f, true);
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up, 35.0f, 32.0f, 18.0f, false);
		}
		else
		{
			// Proud V victory pose after sticking the landing!
			float p = SmoothStep((cyc - 2.75f) / 0.4f);
			float pump = sinf(cyc * 7.0f) * 8.0f;
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up, 22.0f * p, (124.0f + pump) * p, 12.0f * p, true);
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up, 22.0f * p, (124.0f + pump) * p, 12.0f * p, false);
			RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up, 0.0f, -8.0f * p, 0.0f);
		}
		break;
	}
	case 2:
	{
		// EMOTE 2: "ПОДКРАЛСЯ + ОГЛЯДЫВАЕТСЯ + ПОЖАЛ ПЛЕЧАМИ"
		float walkT = SmoothStep(elapsed / 2.2f);
		float walkDist = -36.0f * (1.0f - walkT);
		float sideDist =  14.0f * (1.0f - walkT);
		float walkBlend = 1.0f - SmoothStep((elapsed - 1.8f) / 0.5f);
		float lookBlend = SmoothStep((elapsed - 2.0f) / 0.5f);

		ApplyWalkCycle(bones, numBones, boneMat, map, fwd, left, up, elapsed * 6.4f, walkBlend);

		if (lookBlend > 0.01f)
		{
			float scan = sinf((elapsed - 2.0f) * 1.9f);
			float shrug = 0.5f + 0.5f * sinf((elapsed - 2.0f) * 3.8f);
			// Natural open-palmed shrug ("where is everyone?")
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up,
				(52.0f + 12.0f * shrug) * lookBlend, (28.0f + 14.0f * shrug) * lookBlend, 10.0f * lookBlend, true);
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up,
				(52.0f + 12.0f * shrug) * lookBlend, (28.0f + 14.0f * shrug) * lookBlend, 10.0f * lookBlend, false);
			RotBone(bones, numBones, boneMat, map[B_L_CLAV], fwd, left, up,  14.0f * shrug * lookBlend, 0.0f, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_R_CLAV], fwd, left, up, -14.0f * shrug * lookBlend, 0.0f, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up, 0.0f, 0.0f, scan * 22.0f * lookBlend);
			RotBone(bones, numBones, boneMat, map[B_HEAD],   fwd, left, up, scan * 8.0f * lookBlend, 0.0f, scan * 24.0f * lookBlend);
		}

		rootOff[0] = fwd[0] * walkDist + left[0] * sideDist;
		rootOff[1] = fwd[1] * walkDist + left[1] * sideDist;
		break;
	}
	case 3:
	{
		// EMOTE 3: "JUMPING JACKS!" — crisp athletic jumps with clean sweeping arcs!
		float cyc = t * 5.2f;
		float u = 0.5f + 0.5f * sinf(cyc); // 0 = closed, 1 = wide star!
		float hop = u * 9.5f;

		PoseLegNatural(bones, numBones, boneMat, map[B_L_THIGH], map[B_L_CALF], map[B_L_FOOT], fwd, left, up, 10.0f * u, 0.0f, 20.0f * u, true);
		PoseLegNatural(bones, numBones, boneMat, map[B_R_THIGH], map[B_R_CALF], map[B_R_FOOT], fwd, left, up, 10.0f * u, 0.0f, 20.0f * u, false);

		// Clean natural bent elbows arcing overhead!
		PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up, 20.0f * u, 16.0f + 128.0f * u, 8.0f, true);
		PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up, 20.0f * u, 16.0f + 128.0f * u, 8.0f, false);

		RotBone(bones, numBones, boneMat, map[B_HEAD], fwd, left, up, 0.0f, -5.0f * u, 0.0f);
		TranslateAllBones(numBones, boneMat, 0.0f, 0.0f, hop);
		rootOff[2] = hop;
		break;
	}
	case 4:
	{
		// EMOTE 4: "БОКСЁР!" — walks in, drops into guard, throws crisp left-right jabs!
		float walkT = SmoothStep(elapsed / 1.8f);
		float walkDist = -28.0f * (1.0f - walkT);
		float walkBlend = 1.0f - SmoothStep((elapsed - 1.5f) / 0.4f);
		float fightBlend = SmoothStep((elapsed - 1.6f) / 0.4f);

		ApplyWalkCycle(bones, numBones, boneMat, map, fwd, left, up, elapsed * 7.2f, walkBlend);

		if (fightBlend > 0.01f)
		{
			float p = sinf((elapsed - 1.6f) * 8.5f);
			float lPunch = ClampF( p, 0.0f, 1.0f);
			float rPunch = ClampF(-p, 0.0f, 1.0f);
			float bounce = 0.5f + 0.5f * cosf((elapsed - 1.6f) * 8.5f);

			ApplyKneeSquat(bones, numBones, boneMat, map, fwd, left, up, (0.28f + 0.14f * bounce) * fightBlend);

			// Clean boxing guard (bent elbows!) extending straight forward on each jab!
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up,
				(86.0f - 70.0f * lPunch) * fightBlend, 14.0f * fightBlend, (34.0f + 54.0f * lPunch) * fightBlend, true);
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up,
				(86.0f - 70.0f * rPunch) * fightBlend, 14.0f * fightBlend, (34.0f + 54.0f * rPunch) * fightBlend, false);

			RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up, 0.0f, 10.0f * fightBlend, (rPunch - lPunch) * 20.0f * fightBlend);
			RotBone(bones, numBones, boneMat, map[B_HEAD],   fwd, left, up, 0.0f, -6.0f * fightBlend, -(rPunch - lPunch) * 14.0f * fightBlend);
		}

		rootOff[0] = fwd[0] * walkDist;
		rootOff[1] = fwd[1] * walkDist;
		break;
	}
	default:
	{
		// EMOTE 5: "ПОКЛОН + ПОБЕДНЫЙ ЖЕСТ!" — steps forward, dramatic royal bow, pops up smiling!
		float cyc = fmodf(elapsed, 4.8f);
		float stepT = SmoothStep(elapsed / 1.4f);
		float stepDist = -22.0f * (1.0f - stepT);
		float walkBlend = 1.0f - SmoothStep((elapsed - 1.1f) / 0.4f);
		ApplyWalkCycle(bones, numBones, boneMat, map, fwd, left, up, elapsed * 6.0f, walkBlend);

		if (cyc > 1.4f && cyc < 3.1f)
		{
			float p = sinf(((cyc - 1.4f) / 1.7f) * kPi);
			float bow = p * p;
			ApplyKneeSquat(bones, numBones, boneMat, map, fwd, left, up, 0.16f * bow);
			// Right arm cleanly folded across chest, left arm swept gracefully out
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up, 78.0f * bow, -12.0f * bow, 40.0f * bow, false);
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up, 22.0f * bow,  38.0f * bow, -12.0f * bow, true);
			RotBone(bones, numBones, boneMat, map[B_SPINE],  fwd, left, up, 0.0f, 20.0f * bow, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_SPINE2], fwd, left, up, 0.0f, 20.0f * bow, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_HEAD],   fwd, left, up, 0.0f, 12.0f * bow, 0.0f);
		}
		else if (cyc >= 3.1f)
		{
			float p = sinf(((cyc - 3.1f) / 1.7f) * kPi);
			PoseArmNatural(bones, numBones, boneMat, map[B_L_UPPER], map[B_L_FORE], fwd, left, up, 24.0f * p, (20.0f + 98.0f * p), 10.0f * p, true);
			PoseArmNatural(bones, numBones, boneMat, map[B_R_UPPER], map[B_R_FORE], fwd, left, up, 24.0f * p, (20.0f + 98.0f * p), 10.0f * p, false);
			RotBone(bones, numBones, boneMat, map[B_HEAD], fwd, left, up, 0.0f, sinf(t * 6.0f) * 6.0f * p, 0.0f);
		}

		rootOff[0] = fwd[0] * stepDist;
		rootOff[1] = fwd[1] * stepDist;
		break;
	}
	}

	// Apply live root displacement & publish for smooth card tracking!
	TranslateAllBones(numBones, boneMat, rootOff[0], rootOff[1], 0.0f);
	s_SlotRootOffset[slotIdx][0] = rootOff[0];
	s_SlotRootOffset[slotIdx][1] = rootOff[1];
	s_SlotRootOffset[slotIdx][2] = rootOff[2];
}
