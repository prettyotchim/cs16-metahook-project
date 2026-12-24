#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <cl_entity.h>
#include <studio.h>
#include "valorant_hud.h"
#include <math.h>
#include <string.h>

static const float kDeg2Rad = 3.14159265358979323846f / 180.0f;

// Core Bip01 bone lookup table (matches all 11 player MDLs by name regardless of count/order!)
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
	if (rootIdx < 0 || rootIdx >= numBones || fabsf(angleDeg) < 0.01f)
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

		// Rotate 3x3 orientation basis columns
		for (int c = 0; c < 3; c++)
		{
			float vx = m[0][c], vy = m[1][c], vz = m[2][c];
			boneMat[i][0][c] = R[0][0] * vx + R[0][1] * vy + R[0][2] * vz;
			boneMat[i][1][c] = R[1][0] * vx + R[1][1] * vy + R[1][2] * vz;
			boneMat[i][2][c] = R[2][0] * vx + R[2][1] * vy + R[2][2] * vz;
		}

		// Rotate bone world origin around joint pivot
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
	// Verified right-hand rule signs (yaw = 0 -> fwd=+X, left=+Y, up=+Z):
	//   +fwdDeg : LEFT arm raises OUT, RIGHT arm moves IN, torso/head tilt RIGHT
	//   -fwdDeg : RIGHT arm raises OUT, LEFT arm moves IN, torso/head tilt LEFT
	//   +leftDeg: torso/head bow FORWARD, arm/thigh swing BACK, knee bends BACK
	//   -leftDeg: torso/head lean BACK, arm/thigh swing FORWARD
	//   +upDeg  : twist toward character's LEFT
	if (fabsf(fwdDeg)  > 0.05f) RotateBoneSubtreeWorld(bones, numBones, boneMat, idx, fwd,  fwdDeg);
	if (fabsf(leftDeg) > 0.05f) RotateBoneSubtreeWorld(bones, numBones, boneMat, idx, left, leftDeg);
	if (fabsf(upDeg)   > 0.05f) RotateBoneSubtreeWorld(bones, numBones, boneMat, idx, up,   upDeg);
}

// Helper for crisp smooth knee-bounce squat (keeps feet near floor by dropping pelvis + bending thighs/calves)
static void ApplyKneeBounce(
	const mstudiobone_t *bones,
	int numBones,
	float (*boneMat)[3][4],
	const int map[B_COUNT],
	const float fwd[3],
	const float left[3],
	const float up[3],
	float amount01)
{
	if (amount01 <= 0.01f) return;
	float drop = 5.5f * amount01;
	TranslateAllBones(numBones, boneMat, 0.0f, 0.0f, -drop);
	RotBone(bones, numBones, boneMat, map[B_L_THIGH], fwd, left, up, 0.0f, -24.0f * amount01, 0.0f);
	RotBone(bones, numBones, boneMat, map[B_L_CALF],  fwd, left, up, 0.0f,  46.0f * amount01, 0.0f);
	RotBone(bones, numBones, boneMat, map[B_L_FOOT],  fwd, left, up, 0.0f, -22.0f * amount01, 0.0f);
	RotBone(bones, numBones, boneMat, map[B_R_THIGH], fwd, left, up, 0.0f, -24.0f * amount01, 0.0f);
	RotBone(bones, numBones, boneMat, map[B_R_CALF],  fwd, left, up, 0.0f,  46.0f * amount01, 0.0f);
	RotBone(bones, numBones, boneMat, map[B_R_FOOT],  fwd, left, up, 0.0f, -22.0f * amount01, 0.0f);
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

	// Resolve Bip01 core indices by name (works on ANY skin with 22..55+ bones!)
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

	// Small phase offset per slot so nobody looks synchronized like a robot
	float t = elapsed + (float)slotIdx * 0.43f;
	int anim = g_HUDState.endScreen.slots[slotIdx].animId;
	if (anim < 0) anim = 0;
	anim %= 5;

	switch (anim)
	{
	case 0:
	{
		// EMOTE 0: "БОЛЬШОЙ ПРИВЕТ!" — enthusiastic overhead wave + cheerful bounce!
		float wave = sinf(t * 7.2f);
		float bounce = 0.5f + 0.5f * sinf(t * 5.0f);
		ApplyKneeBounce(bones, numBones, boneMat, map, fwd, left, up, bounce * 0.35f);

		// Playful happy side lean & head tilt
		RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up, -6.0f + sinf(t * 2.5f) * 3.0f, -4.0f, sinf(t * 2.0f) * 6.0f);
		RotBone(bones, numBones, boneMat, map[B_HEAD],   fwd, left, up,  8.0f + wave * 3.5f, -5.0f, 8.0f);

		// Right arm raised high waving vigorously!
		RotBone(bones, numBones, boneMat, map[B_R_CLAV],  fwd, left, up,  -15.0f, 0.0f, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_R_UPPER], fwd, left, up, -125.0f + wave * 12.0f, -20.0f, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_R_FORE],  fwd, left, up,  -20.0f + wave * 30.0f, -15.0f, 0.0f);

		// Left arm relaxed out on hip/side
		RotBone(bones, numBones, boneMat, map[B_L_UPPER], fwd, left, up,  22.0f + sinf(t * 2.5f) * 6.0f, 6.0f, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_L_FORE],  fwd, left, up, -12.0f, -28.0f, 0.0f);
		break;
	}
	case 1:
	{
		// EMOTE 1: "ПОБЕДНЫЙ ФЛЕКС!" — double-arm V victory celebration with rhythmic fist pumps!
		float pump = sinf(t * 6.0f);
		float bounce = 0.5f + 0.5f * cosf(t * 6.0f);
		ApplyKneeBounce(bones, numBones, boneMat, map, fwd, left, up, bounce * 0.55f);

		// Proud chest arched slightly back
		RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up, sinf(t * 3.0f) * 4.0f, -10.0f - pump * 4.0f, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_HEAD],   fwd, left, up, sinf(t * 3.0f) * 6.0f,  -8.0f + pump * 5.0f, 0.0f);

		// Both arms flung wide & high in V pose pumping to the beat!
		float lift = 122.0f + pump * 20.0f;
		RotBone(bones, numBones, boneMat, map[B_L_CLAV],  fwd, left, up,  16.0f, 0.0f, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_L_UPPER], fwd, left, up,  lift, -18.0f, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_L_FORE],  fwd, left, up, -22.0f - pump * 16.0f, -24.0f, 0.0f);

		RotBone(bones, numBones, boneMat, map[B_R_CLAV],  fwd, left, up, -16.0f, 0.0f, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_R_UPPER], fwd, left, up, -lift, -18.0f, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_R_FORE],  fwd, left, up,  22.0f + pump * 16.0f, -24.0f, 0.0f);
		break;
	}
	case 2:
	{
		// EMOTE 2: "ФЛОСС-ДЭНС!" — funky hip-sway dance swinging both arms across body!
		float beat = sinf(t * 6.2f);
		float hipBounce = fabsf(sinf(t * 6.2f));
		float sway = beat * 5.2f;
		TranslateAllBones(numBones, boneMat, left[0] * sway, left[1] * sway, 0.0f);
		ApplyKneeBounce(bones, numBones, boneMat, map, fwd, left, up, (1.0f - hipBounce) * 0.42f);

		// Counter-sway torso so hips really pop!
		RotBone(bones, numBones, boneMat, map[B_PELVIS], fwd, left, up, -beat * 12.0f, 0.0f, beat * 12.0f);
		RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up,  beat * 14.0f, 4.0f, -beat * 14.0f);
		RotBone(bones, numBones, boneMat, map[B_HEAD],   fwd, left, up, -beat * 9.0f,  0.0f,  beat * 10.0f);

		// Alternate arms sweeping in front & behind hips in opposite sync
		float armSwing = beat * 54.0f;
		float frontBack = (sinf(t * 3.1f) > 0.0f) ? 1.0f : -1.0f;
		RotBone(bones, numBones, boneMat, map[B_L_UPPER], fwd, left, up, 28.0f + armSwing, -frontBack * 32.0f * beat, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_L_FORE],  fwd, left, up, 10.0f, -18.0f, 0.0f);

		RotBone(bones, numBones, boneMat, map[B_R_UPPER], fwd, left, up, -28.0f + armSwing, frontBack * 32.0f * beat, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_R_FORE],  fwd, left, up, -10.0f, -18.0f, 0.0f);
		break;
	}
	case 3:
	{
		// EMOTE 3: "ДИСКО / В НЕБО!" — Saturday Night Fever diagonal sky-point groove!
		float s = sinf(t * 3.6f);
		float u = 0.5f + 0.5f * s; // 0 = low across left hip, 1 = pointing high up-right!
		float hipBounce = 0.5f + 0.5f * sinf(t * 7.2f);
		float hipShift = (u - 0.5f) * 6.0f;
		TranslateAllBones(numBones, boneMat, left[0] * hipShift, left[1] * hipShift, 0.0f);
		ApplyKneeBounce(bones, numBones, boneMat, map, fwd, left, up, hipBounce * 0.45f);

		// Groovy torso tilt & head following the pointing hand
		RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up, -10.0f * (u - 0.4f), -8.0f * u, -18.0f * (u - 0.5f));
		RotBone(bones, numBones, boneMat, map[B_HEAD],   fwd, left, up, -10.0f * u, -10.0f * u, -16.0f * (u - 0.5f));

		// Right arm shoots from across left hip high up-right into the sky!
		float rOut = 22.0f - 165.0f * u;    // +22 (across body) -> -143 (high right!)
		float rFwd = -48.0f + 22.0f * u;    // sweeps forward dramatically
		RotBone(bones, numBones, boneMat, map[B_R_UPPER], fwd, left, up, rOut, rFwd, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_R_FORE],  fwd, left, up, 0.0f, -15.0f * (1.0f - u), 0.0f);

		// Left arm stylish counter-balance low out to the side
		RotBone(bones, numBones, boneMat, map[B_L_UPPER], fwd, left, up, 35.0f + 22.0f * (1.0f - u), 14.0f * u, 0.0f);
		RotBone(bones, numBones, boneMat, map[B_L_FORE],  fwd, left, up, 12.0f, -26.0f, 0.0f);
		break;
	}
	default:
	{
		// EMOTE 4: "КОРОЛЕВСКИЙ ПОКЛОН!" — dramatic bow toward camera then confident double cheer!
		float cycle = fmodf(t, 4.4f);
		float bow = 0.0f;
		float cheer = 0.0f;
		if (cycle < 1.8f)
		{
			float p = cycle / 1.8f;
			bow = sinf(p * 3.14159265f);
			bow = bow * bow;
		}
		else if (cycle > 2.2f && cycle < 4.0f)
		{
			float p = (cycle - 2.2f) / 1.8f;
			cheer = sinf(p * 3.14159265f);
		}

		// Bow phase: graceful forward torso bow + arm sweep across chest
		if (bow > 0.01f)
		{
			ApplyKneeBounce(bones, numBones, boneMat, map, fwd, left, up, bow * 0.22f);
			RotBone(bones, numBones, boneMat, map[B_SPINE],  fwd, left, up, 0.0f, 22.0f * bow, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_SPINE2], fwd, left, up, 0.0f, 22.0f * bow, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_HEAD],   fwd, left, up, 0.0f, 16.0f * bow, 0.0f);
			// Right arm sweeps across chest
			RotBone(bones, numBones, boneMat, map[B_R_UPPER], fwd, left, up,  36.0f * bow, -48.0f * bow, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_R_FORE],  fwd, left, up,  22.0f * bow, -62.0f * bow, 0.0f);
			// Left arm gracefully back out
			RotBone(bones, numBones, boneMat, map[B_L_UPPER], fwd, left, up,  45.0f * bow,  38.0f * bow, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_L_FORE],  fwd, left, up,   0.0f, -15.0f * bow, 0.0f);
		}
		else
		{
			// Cheer phase: pops up throwing both arms happily outward + confident nod
			ApplyKneeBounce(bones, numBones, boneMat, map, fwd, left, up, cheer * 0.35f);
			RotBone(bones, numBones, boneMat, map[B_SPINE1], fwd, left, up, 0.0f, -9.0f * cheer, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_HEAD],   fwd, left, up, 0.0f,  sinf(t * 7.0f) * 8.0f * cheer, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_L_UPPER], fwd, left, up,  120.0f * cheer + 12.0f, -18.0f * cheer, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_L_FORE],  fwd, left, up,  -15.0f * cheer, -22.0f * cheer, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_R_UPPER], fwd, left, up, -120.0f * cheer - 12.0f, -18.0f * cheer, 0.0f);
			RotBone(bones, numBones, boneMat, map[B_R_FORE],  fwd, left, up,   15.0f * cheer, -22.0f * cheer, 0.0f);
		}
		break;
	}
	}
}
