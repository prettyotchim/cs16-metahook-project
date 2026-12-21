#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

#define DID_VEC3_T_DEFINE
typedef float vec_t;
typedef vec_t vec3_t[3];

#include "const.h"
#include "progdefs.h"
#include "edict.h"
#include "entity_state.h"
#include "usercmd.h"
#include "pm_movevars.h"
#include "pm_defs.h"
#include "ultrakill_protocol.h"
#include "ultrakill_pm_shared.h"

/* --- Mock GoldSrc World Collision Environment --- */

struct MockBox {
	float mins[3];
	float maxs[3];
};

struct MockWorld {
	MockBox boxes[16];
	int num_boxes;
	float water_z_max;
	bool has_water;
};

static MockWorld g_MockWorld;
static playermove_t *g_ActiveMockPM = NULL;
static movevars_t g_MockMoveVars;

static void MockWorld_Reset(void) {
	memset(&g_MockWorld, 0, sizeof(g_MockWorld));
	/* Default ground slab z in [-64, 0] across [-4096, 4096] */
	g_MockWorld.boxes[0] = { { -4096.0f, -4096.0f, -64.0f }, { 4096.0f, 4096.0f, 0.0f } };
	g_MockWorld.num_boxes = 1;
	g_MockWorld.has_water = false;
	g_MockWorld.water_z_max = -1000.0f;
}

static void MockWorld_AddBox(float minx, float miny, float minz, float maxx, float maxy, float maxz) {
	if (g_MockWorld.num_boxes < 16) {
		g_MockWorld.boxes[g_MockWorld.num_boxes++] = { { minx, miny, minz }, { maxx, maxy, maxz } };
	}
}

static int Mock_PointContents(float *p, int *truecontents) {
	if (g_MockWorld.has_water && p[2] <= g_MockWorld.water_z_max) {
		if (truecontents) *truecontents = CONTENTS_WATER;
		return CONTENTS_WATER;
	}
	if (truecontents) *truecontents = CONTENTS_EMPTY;
	return CONTENTS_EMPTY;
}

/* Slab-method swept AABB vs AABB trace for current hull */
static pmtrace_t Mock_PlayerTrace(float *start, float *end, int traceFlags, int ignore_pe) {
	(void)traceFlags;
	(void)ignore_pe;

	pmtrace_t best;
	memset(&best, 0, sizeof(best));
	best.fraction = 1.0f;
	best.endpos[0] = end[0];
	best.endpos[1] = end[1];
	best.endpos[2] = end[2];
	best.ent = -1;
	best.inopen = 1;

	int hull = g_ActiveMockPM ? g_ActiveMockPM->usehull : 0;
	const float *pmin = g_ActiveMockPM->player_mins[hull];
	const float *pmax = g_ActiveMockPM->player_maxs[hull];
	const float eps = 0.03125f;

	for (int b = 0; b < g_MockWorld.num_boxes; ++b) {
		/* Minkowski sum: expand box by player hull */
		float bmin[3], bmax[3];
		for (int i = 0; i < 3; ++i) {
			bmin[i] = g_MockWorld.boxes[b].mins[i] - pmax[i];
			bmax[i] = g_MockWorld.boxes[b].maxs[i] - pmin[i];
		}

		/* Check if strictly inside Minkowski box (startsolid) */
		if (start[0] > bmin[0] + 0.001f && start[0] < bmax[0] - 0.001f &&
		    start[1] > bmin[1] + 0.001f && start[1] < bmax[1] - 0.001f &&
		    start[2] > bmin[2] + 0.001f && start[2] < bmax[2] - 0.001f) {
			best.startsolid = 1;
			best.allsolid = 1;
			best.fraction = 0.0f;
			best.endpos[0] = start[0];
			best.endpos[1] = start[1];
			best.endpos[2] = start[2];
			best.ent = 0;
			return best;
		}

		/* Check zero-length overlap test */
		float dx = end[0] - start[0];
		float dy = end[1] - start[1];
		float dz = end[2] - start[2];
		if (fabsf(dx) < 1e-6f && fabsf(dy) < 1e-6f && fabsf(dz) < 1e-6f) {
			if (start[0] > bmin[0] && start[0] < bmax[0] &&
			    start[1] > bmin[1] && start[1] < bmax[1] &&
			    start[2] > bmin[2] && start[2] < bmax[2]) {
				best.startsolid = 1;
				best.allsolid = 1;
				best.fraction = 0.0f;
				best.endpos[0] = start[0];
				best.endpos[1] = start[1];
				best.endpos[2] = start[2];
				best.ent = 0;
				return best;
			}
			continue;
		}

		float t_enter = -1.0f;
		float t_exit = 1.0f;
		float hit_normal[3] = { 0.0f, 0.0f, 0.0f };
		bool miss = false;

		float d[3] = { dx, dy, dz };
		for (int i = 0; i < 3; ++i) {
			if (fabsf(d[i]) < 1e-7f) {
				if (start[i] <= bmin[i] || start[i] >= bmax[i]) {
					miss = true;
					break;
				}
			} else {
				float inv = 1.0f / d[i];
				float t1 = (bmin[i] - start[i]) * inv;
				float t2 = (bmax[i] - start[i]) * inv;
				float n1 = -1.0f, n2 = 1.0f;
				if (t1 > t2) {
					float tmp = t1; t1 = t2; t2 = tmp;
					float tn = n1; n1 = n2; n2 = tn;
				}
				/* Allow grazing surface contact within eps when moving inward */
				if (t1 < 0.0f && t1 >= -eps * fabsf(inv)) {
					t1 = 0.0f;
				}
				if (t1 > t_enter) {
					t_enter = t1;
					hit_normal[0] = hit_normal[1] = hit_normal[2] = 0.0f;
					hit_normal[i] = n1;
				}
				if (t2 < t_exit) {
					t_exit = t2;
				}
				if (t_enter > t_exit) {
					miss = true;
					break;
				}
			}
		}

		if (!miss && t_enter >= 0.0f && t_enter <= 1.0f && t_enter < best.fraction) {
			float len = sqrtf(dx * dx + dy * dy + dz * dz);
			float pullback = (len > 1e-4f) ? (0.001f / len) : 0.0f;
			float frac = t_enter - pullback;
			if (frac < 0.0f) frac = 0.0f;
			best.fraction = frac;
			best.endpos[0] = start[0] + dx * frac;
			best.endpos[1] = start[1] + dy * frac;
			best.endpos[2] = start[2] + dz * frac;
			best.plane.normal[0] = hit_normal[0];
			best.plane.normal[1] = hit_normal[1];
			best.plane.normal[2] = hit_normal[2];
			best.ent = 0;
		}
	}

	return best;
}

static void InitMockPlayerMove(playermove_t *pm, float x, float y, float z) {
	memset(pm, 0, sizeof(*pm));
	memset(&g_MockMoveVars, 0, sizeof(g_MockMoveVars));
	g_MockMoveVars.gravity = 900.0f;
	g_MockMoveVars.stopspeed = 100.0f;
	g_MockMoveVars.maxspeed = 2000.0f;
	g_MockMoveVars.stepsize = 18.0f;

	pm->player_index = 0;
	pm->server = 1;
	pm->multiplayer = 1;
	pm->movetype = MOVETYPE_WALK;
	pm->gravity = 1.0f;
	pm->friction = 1.0f;
	pm->onground = 0;
	pm->usehull = 0;
	pm->origin[0] = x;
	pm->origin[1] = y;
	pm->origin[2] = z;
	pm->view_ofs[2] = UK_VIEW_OFS_STAND;

	pm->player_mins[0][0] = -16.0f; pm->player_mins[0][1] = -16.0f; pm->player_mins[0][2] = -36.0f;
	pm->player_maxs[0][0] =  16.0f; pm->player_maxs[0][1] =  16.0f; pm->player_maxs[0][2] =  36.0f;
	pm->player_mins[1][0] = -16.0f; pm->player_mins[1][1] = -16.0f; pm->player_mins[1][2] = -18.0f;
	pm->player_maxs[1][0] =  16.0f; pm->player_maxs[1][1] =  16.0f; pm->player_maxs[1][2] =  18.0f;
	pm->player_mins[2][0] =   0.0f; pm->player_mins[2][1] =   0.0f; pm->player_mins[2][2] =   0.0f;
	pm->player_maxs[2][0] =   0.0f; pm->player_maxs[2][1] =   0.0f; pm->player_maxs[2][2] =   0.0f;

	pm->movevars = &g_MockMoveVars;
	pm->PM_PlayerTrace = Mock_PlayerTrace;
	pm->PM_PointContents = Mock_PointContents;
	g_ActiveMockPM = pm;
}

static bool StepPM(
	playermove_t *pm,
	const UKPhysicsConfig &cfg,
	uint8_t msec,
	uint16_t buttons,
	float forwardmove,
	float sidemove,
	float yaw,
	bool whip_active = false,
	const float *whip_target = NULL,
	UKMoveOutput *out = NULL)
{
	g_ActiveMockPM = pm;
	pm->cmd.msec = msec;
	pm->frametime = (float)msec * 0.001f;
	pm->cmd.buttons = buttons;
	pm->cmd.forwardmove = forwardmove;
	pm->cmd.sidemove = sidemove;
	pm->cmd.viewangles[0] = 0.0f;
	pm->cmd.viewangles[1] = yaw;
	pm->cmd.viewangles[2] = 0.0f;
	return UK_PM_Move(pm, &cfg, true, whip_active, whip_target, out);
}

#define ASSERT_TRUE(cond, msg) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
			return false; \
		} \
	} while (0)

/* --- Test Suites --- */

static bool Test1_Packed21AndButtonSafety(void) {
	/* Button collision safety vs ReGameDLL mp.dll */
	ASSERT_TRUE(UK_BTN_DASH == (1 << 14), "UK_BTN_DASH must be IN_ALT1 (1<<14)");
	ASSERT_TRUE(UK_BTN_SLIDE == (1 << 6), "UK_BTN_SLIDE must be IN_CANCEL (1<<6)");
	ASSERT_TRUE(UK_BTN_WHIPLASH_PULL == (1 << 7), "UK_BTN_WHIPLASH_PULL must be IN_LEFT (1<<7)");
	ASSERT_TRUE((UK_BTN_DASH & IN_RUN) == 0 && (UK_BTN_SLIDE & IN_RUN) == 0 && (UK_BTN_WHIPLASH_PULL & IN_RUN) == 0,
		"Must NOT overlap IN_RUN (1<<12)");

	/* Zero-init spawn invariant */
	UKPackedMoveState zero = UK_DecodePacked21(0u);
	ASSERT_TRUE(zero.stamina_used == 0 && zero.ms_accum == 0 && zero.walljumps_used == 0 &&
	            zero.state == UK_STATE_IDLE && zero.timer == 0,
		"Packed 0 must decode to full stamina IDLE");

	/* Boundary max state */
	UKPackedMoveState maxs = { 300u, 11u, 3u, 7u, 16u };
	uint32_t pmax = UK_EncodePacked21(maxs);
	ASSERT_TRUE(pmax == UK_PACKED_MAX - 1u, "Max state encoding mismatch");
	ASSERT_TRUE(pmax < (1u << 21), "21-bit bound exceeded");

	float f1 = 0, f3 = 0;
	int i4 = 0;
	UK_SplitPacked21(pmax, &f1, &f3, &i4);
	ASSERT_TRUE(f1 >= 0.0f && f1 <= 511.0f, "fuser1 out of 9-bit delta.lst range");
	ASSERT_TRUE(f3 >= 0.0f && f3 <= 1023.0f, "fuser3 out of 10-bit delta.lst range");
	ASSERT_TRUE(i4 >= 0 && i4 <= 3, "iuser4 out of 2-bit delta.lst range");
	UKPackedMoveState dec = UK_DecodePacked21(UK_JoinPacked21(f1, f3, i4));
	ASSERT_TRUE(dec.stamina_used == 300 && dec.ms_accum == 11 && dec.walljumps_used == 3 &&
	            dec.state == 7 && dec.timer == 16, "Round-trip max state failed");

	/* Exhaustive sample check across all radices */
	for (uint32_t st = 0; st <= 300; st += 37) {
		for (uint32_t ms = 0; ms < 12; ms += 3) {
			for (uint32_t wj = 0; wj < 4; ++wj) {
				for (uint32_t sm = 0; sm < 8; ++sm) {
					for (uint32_t tm = 0; tm <= 16; tm += 4) {
						UKPackedMoveState in = { st, ms, wj, sm, tm };
						uint32_t enc = UK_EncodePacked21(in);
						UK_SplitPacked21(enc, &f1, &f3, &i4);
						UKPackedMoveState out = UK_DecodePacked21(UK_JoinPacked21(f1, f3, i4));
						ASSERT_TRUE(out.stamina_used == st && out.ms_accum == ms &&
						            out.walljumps_used == wj && out.state == sm && out.timer == tm,
						            "Exhaustive pack round-trip failed");
					}
				}
			}
		}
	}
	printf("[PASS] Test 1: 21-bit mixed-radix packing & button bit safety\n");
	return true;
}

static bool Test2_DashChargesIFramesAndDashJump(void) {
	MockWorld_Reset();
	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();

	/* Test across 60Hz (16ms), 100Hz (10ms), 144Hz (7ms) */
	const uint8_t rates[3] = { 16, 10, 7 };
	for (int r = 0; r < 3; ++r) {
		playermove_t pm;
		InitMockPlayerMove(&pm, 0.0f, 0.0f, 36.0f);
		UKMoveOutput out;

		/* Consume 3 dash charges */
		for (int charge = 0; charge < 3; ++charge) {
			StepPM(&pm, cfg, rates[r], UK_BTN_DASH, 400.0f, 0.0f, 0.0f, false, NULL, &out);
			ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_DASH) != 0, "Dash did not trigger");
			ASSERT_TRUE(out.has_iframes, "Dash missing i-frames");
			ASSERT_TRUE(fabsf(pm.velocity[0] - cfg.dash_speed) < 1.0f, "Dash horizontal speed wrong");
			ASSERT_TRUE(fabsf(pm.velocity[2]) < 0.01f, "Dash vertical velocity must be 0");

			/* Wait out dash (~180ms) */
			int elapsed = 0;
			while (elapsed < 180) {
				StepPM(&pm, cfg, rates[r], 0, 0.0f, 0.0f, 0.0f, false, NULL, &out);
				elapsed += rates[r];
			}
			ASSERT_TRUE(!out.has_iframes, "Dash i-frames did not expire");
		}

		/* 4th dash immediately should fail */
		StepPM(&pm, cfg, rates[r], UK_BTN_DASH, 400.0f, 0.0f, 0.0f, false, NULL, &out);
		ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_DASH) == 0, "4th dash should be rejected when stamina < 100");

		/* Wait 1250ms to regenerate 1 full charge */
		int waited = 0;
		while (waited < 1250) {
			StepPM(&pm, cfg, rates[r], 0, 0.0f, 0.0f, 0.0f, false, NULL, &out);
			waited += rates[r];
		}
		ASSERT_TRUE(out.stamina_0_300 >= 100, "Stamina did not regen 1 charge in 1.25s");

		/* 4th dash now succeeds */
		StepPM(&pm, cfg, rates[r], UK_BTN_DASH, 400.0f, 0.0f, 0.0f, false, NULL, &out);
		ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_DASH) != 0, "Regenerated dash failed");

		/* Dash-Jump on next tick */
		StepPM(&pm, cfg, rates[r], IN_JUMP, 400.0f, 0.0f, 0.0f, false, NULL, &out);
		ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_DASH_JUMP) != 0, "Dash-Jump failed");
		ASSERT_TRUE(pm.velocity[0] > cfg.dash_speed * 1.2f, "Dash-Jump did not amplify horizontal momentum");
		ASSERT_TRUE(pm.velocity[2] > 280.0f, "Dash-Jump vertical velocity missing");
		ASSERT_TRUE(!out.has_iframes, "Dash-Jump must end dash state");
	}

	printf("[PASS] Test 2: Dash 3 charges, regen, i-frames, Dash-Jump at 60/100/144Hz\n");
	return true;
}

static bool Test3_SlideHullCeilingSafetyAndSlideHop(void) {
	MockWorld_Reset();
	/* Low ceiling overhead at x in [50, 300], z in [54, 120] (clears duck hull 36u, blocks standing 72u) */
	MockWorld_AddBox(50.0f, -200.0f, 54.0f, 300.0f, 200.0f, 120.0f);

	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();
	playermove_t pm;
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 36.0f);
	UKMoveOutput out;

	/* Start slide toward +X */
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_SLIDE_START) != 0, "Slide start missing");
	ASSERT_TRUE(out.is_sliding, "is_sliding flag missing");
	ASSERT_TRUE(pm.usehull == 1, "Slide did not switch to duck hull 1");
	ASSERT_TRUE(fabsf(pm.view_ofs[2] - UK_VIEW_OFS_SLIDE) < 0.01f, "Slide eye height must be 4.0f");
	ASSERT_TRUE(pm.velocity[0] >= cfg.slide_speed - 1.0f, "Slide speed too low");

	/* Slide under low ceiling (approx 150ms -> x ~ 108) */
	for (int i = 0; i < 15; ++i) {
		StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	}
	ASSERT_TRUE(pm.origin[0] > 70.0f && pm.origin[0] < 250.0f, "Player did not slide under low ceiling");

	/* Release Slide while under low ceiling -> must stay ducked (hull 1, eye 12) */
	StepPM(&pm, cfg, 10, 0, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE(!out.is_sliding, "Should exit slide state when button released");
	ASSERT_TRUE(pm.usehull == 1, "Must remain in duck hull under low ceiling");
	ASSERT_TRUE(fabsf(pm.view_ofs[2] - UK_VIEW_OFS_DUCK) < 0.01f, "Duck eye height under ceiling must be 12.0f");

	/* Keep moving until past x > 320 -> must automatically unduck safely */
	for (int i = 0; i < 100; ++i) {
		StepPM(&pm, cfg, 10, 0, 400.0f, 0.0f, 0.0f, false, NULL, &out);
		if (pm.origin[0] > 330.0f) break;
	}
	ASSERT_TRUE(pm.origin[0] > 320.0f, "Player got stuck under ceiling");
	ASSERT_TRUE(pm.usehull == 0, "Player failed to unduck after clearing ceiling");
	ASSERT_TRUE(fabsf(pm.view_ofs[2] - UK_VIEW_OFS_STAND) < 0.01f, "Standing eye height must be 17.0f");

	/* Slide-Hop */
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE | IN_JUMP, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_SLIDE_HOP) != 0, "Slide-Hop did not trigger");
	ASSERT_TRUE(pm.velocity[0] > cfg.slide_speed * 1.05f, "Slide-Hop did not boost momentum");
	ASSERT_TRUE(pm.velocity[2] > 280.0f, "Slide-Hop vertical jump missing");

	printf("[PASS] Test 3: Slide hull, eye height, low-ceiling safety & Slide-Hop\n");
	return true;
}

static bool Test4_SlamSlamStorageAndVelocityClamp(void) {
	MockWorld_Reset();
	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();
	playermove_t pm;
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 400.0f);
	pm.onground = -1;
	UKMoveOutput out;

	/* Initiate Slam in midair */
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE(out.is_slamming, "Slam state not entered");
	ASSERT_TRUE(fabsf(pm.velocity[2] + cfg.slam_speed) < 1.0f, "Slam velocity must be -1800");

	/* Descend until ground impact */
	bool impacted = false;
	for (int i = 0; i < 40; ++i) {
		StepPM(&pm, cfg, 10, 0, 0.0f, 0.0f, 0.0f, false, NULL, &out);
		if (out.evt_mask & UK_MOVEEVT_SLAM_IMPACT) {
			impacted = true;
			break;
		}
	}
	ASSERT_TRUE(impacted, "Slam impact did not fire on landing");
	ASSERT_TRUE(out.is_slam_grace, "Did not enter SLAM_GRACE window");

	/* Jump during SLAM_GRACE -> Slam Storage super jump */
	StepPM(&pm, cfg, 10, IN_JUMP, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_SLAM_STORAGE) != 0, "Slam Storage jump failed");
	ASSERT_TRUE(fabsf(pm.velocity[2] - cfg.slam_jump_speed) < 50.0f, "Slam Storage jump velocity mismatch");

	/* Also test Slam Storage horizontal Slide boost + max velocity clamp <= 3500 */
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 200.0f);
	pm.onground = -1;
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	for (int i = 0; i < 30; ++i) {
		StepPM(&pm, cfg, 10, 0, 0.0f, 0.0f, 0.0f, false, NULL, &out);
		if (out.evt_mask & UK_MOVEEVT_SLAM_IMPACT) break;
	}
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_SLAM_STORAGE) != 0, "Slam Storage slide failed");
	ASSERT_TRUE(pm.velocity[0] >= cfg.slam_slide_speed - 1.0f, "Slam Storage slide boost speed too low");

	/* Velocity clamp check */
	pm.velocity[0] = 9000.0f;
	pm.velocity[1] = -9000.0f;
	pm.velocity[2] = 9000.0f;
	StepPM(&pm, cfg, 10, 0, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE(fabsf(pm.velocity[0]) <= UK_MAX_NET_VELOCITY &&
	            fabsf(pm.velocity[1]) <= UK_MAX_NET_VELOCITY &&
	            fabsf(pm.velocity[2]) <= UK_MAX_NET_VELOCITY,
		"Velocity exceeded UK_MAX_NET_VELOCITY (3500.0f)");

	printf("[PASS] Test 4: Slam, Slam Storage (jump & slide) & velocity clamp <= 3500\n");
	return true;
}

static bool Test5_WallJumpCoyoteAndJumpBuffer(void) {
	/* A. Wall-Jump x3 max + ground reset */
	MockWorld_Reset();
	MockWorld_AddBox(128.0f, -500.0f, 0.0f, 200.0f, 500.0f, 800.0f); /* Vertical wall at x=128 */
	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();
	playermove_t pm;
	InitMockPlayerMove(&pm, 108.0f, 0.0f, 150.0f); /* 4u gap from wall (108 + 16 = 124) */
	pm.onground = -1;
	UKMoveOutput out;

	for (int w = 1; w <= 3; ++w) {
		/* Position next to wall and wall-jump */
		pm.origin[0] = 108.0f;
		StepPM(&pm, cfg, 10, 0, 0.0f, 0.0f, 0.0f, false, NULL, &out);
		StepPM(&pm, cfg, 10, IN_JUMP, 0.0f, 0.0f, 0.0f, false, NULL, &out);
		ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_WALLJUMP) != 0, "Wall-jump failed");
		ASSERT_TRUE(out.walljumps_used == w, "walljumps_used mismatch");
		ASSERT_TRUE(pm.velocity[0] < -200.0f, "Wall-jump must push away from +X wall");
		ASSERT_TRUE(pm.velocity[2] > 300.0f, "Wall-jump vertical boost missing");
	}
	/* 4th wall-jump before landing must be rejected */
	pm.origin[0] = 108.0f;
	StepPM(&pm, cfg, 10, 0, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	StepPM(&pm, cfg, 10, IN_JUMP, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_WALLJUMP) == 0, "4th wall-jump should be blocked");

	/* Touch ground to reset walljumps_used */
	pm.origin[0] = 0.0f;
	pm.origin[2] = 36.0f;
	pm.velocity[0] = pm.velocity[1] = pm.velocity[2] = 0.0f;
	StepPM(&pm, cfg, 10, 0, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE(out.walljumps_used == 0, "Walljumps did not reset on ground touch");

	/* B. Coyote Time: walk off elevated ledge at z=100, x<=100 */
	MockWorld_Reset();
	MockWorld_AddBox(-200.0f, -200.0f, 0.0f, 100.0f, 200.0f, 100.0f);
	InitMockPlayerMove(&pm, 95.0f, 0.0f, 136.0f);
	/* Run off ledge at x=100 */
	for (int i = 0; i < 15; ++i) {
		StepPM(&pm, cfg, 10, 0, 400.0f, 0.0f, 0.0f, false, NULL, &out);
		if (pm.onground == -1) break;
	}
	ASSERT_TRUE(pm.onground == -1, "Player did not walk off ledge");
	/* Wait 50ms (< 120ms coyote window) then jump */
	for (int i = 0; i < 5; ++i) {
		StepPM(&pm, cfg, 10, 0, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	}
	StepPM(&pm, cfg, 10, IN_JUMP, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE(pm.velocity[2] > 280.0f, "Coyote Time jump failed within grace window");

	/* C. Jump Buffer: press IN_JUMP 50ms before touching floor z=0 */
	MockWorld_Reset();
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 48.0f); /* 12u above ground */
	pm.onground = -1;
	pm.velocity[2] = -300.0f;
	StepPM(&pm, cfg, 10, IN_JUMP, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	bool buffered_jumped = false;
	for (int i = 0; i < 8; ++i) {
		StepPM(&pm, cfg, 10, 0, 0.0f, 0.0f, 0.0f, false, NULL, &out);
		if (pm.velocity[2] > 280.0f) {
			buffered_jumped = true;
			break;
		}
	}
	ASSERT_TRUE(buffered_jumped, "Jump Buffer failed to fire on landing");

	printf("[PASS] Test 5: Wall-Jump x3, Coyote Time & Jump Buffer\n");
	return true;
}

static bool Test6_WhiplashPullAndCancel(void) {
	MockWorld_Reset();
	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();
	playermove_t pm;
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 36.0f);
	float target[3] = { 500.0f, 0.0f, 300.0f };
	UKMoveOutput out;

	StepPM(&pm, cfg, 10, UK_BTN_WHIPLASH_PULL, 0.0f, 0.0f, 0.0f, true, target, &out);
	ASSERT_TRUE(out.is_whiplash_pulling, "Whiplash pull state not active");
	ASSERT_TRUE(pm.velocity[0] > 1000.0f && pm.velocity[2] > 500.0f, "Whiplash pull vector wrong");

	/* Jump cancels Whiplash pull */
	StepPM(&pm, cfg, 10, UK_BTN_WHIPLASH_PULL | IN_JUMP, 0.0f, 0.0f, 0.0f, true, target, &out);
	ASSERT_TRUE(!out.is_whiplash_pulling, "Jump must cancel Whiplash pull");

	printf("[PASS] Test 6: Whiplash pull & Jump cancel\n");
	return true;
}

static float QuantizeFloat(float v, float scale) {
	return floorf(v * scale + 0.5f) / scale;
}

static bool Test7_PredictionReplayWithDeltaQuantization(void) {
	MockWorld_Reset();
	MockWorld_AddBox(260.0f, -500.0f, 0.0f, 320.0f, 500.0f, 800.0f); /* Wall for walljump */
	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();

	struct InputCmd {
		uint8_t msec;
		uint16_t buttons;
		float fwd;
		float side;
		float yaw;
	};
	InputCmd cmds[50];
	for (int i = 0; i < 50; ++i) {
		cmds[i] = { 10, 0, 400.0f, 0.0f, 0.0f };
	}
	/* Choreography: walk -> dash -> dash-jump -> slide -> slide-hop -> slam -> slam-storage jump */
	cmds[2].buttons  = UK_BTN_DASH;
	cmds[5].buttons  = IN_JUMP;
	cmds[18].buttons = UK_BTN_SLIDE; /* Airborne slam */
	cmds[19].buttons = 0;
	for (int i = 20; i <= 32; ++i) cmds[i].buttons = 0;
	cmds[33].buttons = UK_BTN_SLIDE; /* Ground slide */
	cmds[34].buttons = UK_BTN_SLIDE;
	cmds[35].buttons = UK_BTN_SLIDE | IN_JUMP; /* Slide-hop */
	cmds[40].buttons = UK_BTN_DASH;

	playermove_t srv, cli;
	InitMockPlayerMove(&srv, 0.0f, 0.0f, 36.0f);
	InitMockPlayerMove(&cli, 0.0f, 0.0f, 36.0f);
	cli.server = 0;

	/* Run server ticks 0..49 and client ticks 0..49, taking quantized snapshot at tick 30 for rollback replay */
	playermove_t snap30;
	for (int t = 0; t < 50; ++t) {
		StepPM(&srv, cfg, cmds[t].msec, cmds[t].buttons, cmds[t].fwd, cmds[t].side, cmds[t].yaw);
		StepPM(&cli, cfg, cmds[t].msec, cmds[t].buttons, cmds[t].fwd, cmds[t].side, cmds[t].yaw);

		if (t == 30) {
			/* Simulate delta.lst snapshot quantization (server -> client) + pfnUpdateClientData_Post + HUD_TxferPredictionData */
			snap30 = srv;
			snap30.server = 0;
			snap30.velocity[0] = QuantizeFloat(srv.velocity[0], 8.0f);
			snap30.velocity[1] = QuantizeFloat(srv.velocity[1], 8.0f);
			snap30.velocity[2] = QuantizeFloat(srv.velocity[2], 8.0f);
			snap30.view_ofs[2] = QuantizeFloat(srv.view_ofs[2], 4.0f);
			/* 21-bit packed state is exact integer across fuser1 (9b), fuser3 (10b), iuser4 (2b) */
			snap30.fuser1 = floorf(srv.fuser1 + 0.5f);
			snap30.fuser3 = floorf(srv.fuser3 + 0.5f);
			snap30.iuser4 = srv.iuser4;
		}
	}

	/* Direct 50-tick lockstep check */
	for (int i = 0; i < 3; ++i) {
		ASSERT_TRUE(fabsf(cli.origin[i] - srv.origin[i]) < 0.001f, "Direct lockstep origin diverged");
		ASSERT_TRUE(fabsf(cli.velocity[i] - srv.velocity[i]) < 0.001f, "Direct lockstep velocity diverged");
	}
	ASSERT_TRUE(cli.fuser1 == srv.fuser1 && cli.fuser3 == srv.fuser3 && cli.iuser4 == srv.iuser4,
		"Direct lockstep packed state diverged");

	/* Rollback replay check: replay cmds 31..49 starting from quantized tick-30 snapshot */
	playermove_t replay = snap30;
	for (int t = 31; t < 50; ++t) {
		StepPM(&replay, cfg, cmds[t].msec, cmds[t].buttons, cmds[t].fwd, cmds[t].side, cmds[t].yaw);
	}

	float max_org_err = 0.0f;
	float max_vel_err = 0.0f;
	for (int i = 0; i < 3; ++i) {
		float oe = fabsf(replay.origin[i] - srv.origin[i]);
		float ve = fabsf(replay.velocity[i] - srv.velocity[i]);
		if (oe > max_org_err) max_org_err = oe;
		if (ve > max_vel_err) max_vel_err = ve;
	}
	ASSERT_TRUE(max_org_err <= 0.25f, "Prediction rollback origin error > 0.25u");
	ASSERT_TRUE(max_vel_err <= 0.25f, "Prediction rollback velocity error > 0.25 u/s");
	ASSERT_TRUE(replay.fuser1 == srv.fuser1 && replay.fuser3 == srv.fuser3 && replay.iuser4 == srv.iuser4,
		"Prediction rollback packed state diverged");

	printf("[PASS] Test 7: 50-tick client/server sync + 19-cmd quantized rollback replay (org_err=%.5f, vel_err=%.5f)\n",
		max_org_err, max_vel_err);
	return true;
}

static bool Test8_DisabledAndBypassCheck(void) {
	MockWorld_Reset();
	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();
	playermove_t pm;
	InitMockPlayerMove(&pm, 12.0f, -34.0f, 36.0f);
	pm.velocity[0] = 55.0f;
	pm.fuser1 = 77.0f;

	/* uk_enable = false must return false and mutate nothing */
	bool ran = UK_PM_Move(&pm, &cfg, false, false, NULL, NULL);
	ASSERT_TRUE(!ran, "uk_enable=false should return false");
	ASSERT_TRUE(pm.origin[0] == 12.0f && pm.velocity[0] == 55.0f && pm.fuser1 == 77.0f,
		"uk_enable=false mutated playermove_t");

	/* dead / spectator / noclip must return false */
	pm.dead = 1;
	ASSERT_TRUE(!UK_PM_Move(&pm, &cfg, true, false, NULL, NULL), "dead player should return false");
	pm.dead = 0;
	pm.spectator = 1;
	ASSERT_TRUE(!UK_PM_Move(&pm, &cfg, true, false, NULL, NULL), "spectator should return false");
	pm.spectator = 0;
	pm.movetype = MOVETYPE_NOCLIP;
	ASSERT_TRUE(!UK_PM_Move(&pm, &cfg, true, false, NULL, NULL), "MOVETYPE_NOCLIP should return false");

	printf("[PASS] Test 8: uk_enable=0 & dead/spectator/noclip clean bypass\n");
	return true;
}

static bool Test9_Iteration2Regressions(void) {
	UKPhysicsConfig cfg = UK_DefaultPhysicsConfig();
	UKMoveOutput out;

	/* 9a. Open-air Slide-Hop immediately unducks to usehull=0, view_ofs[2]=17.0f on tick 0 */
	MockWorld_Reset();
	playermove_t pm;
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 36.0f);
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE(pm.usehull == 1, "Slide should enter duck hull 1");
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE | IN_JUMP, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_SLIDE_HOP) != 0, "Open-air Slide-Hop did not trigger");
	ASSERT_TRUE(pm.usehull == 0, "Open-air Slide-Hop must immediately unduck to hull 0 on tick 0");
	ASSERT_TRUE(fabsf(pm.view_ofs[2] - UK_VIEW_OFS_STAND) < 0.01f, "Open-air Slide-Hop must set view_ofs[2]=17.0f on tick 0");

	/* 9b. 54u low-ceiling Slide-Hop stays ducked (usehull=1, view_ofs[2]=12.0f) */
	MockWorld_Reset();
	MockWorld_AddBox(-200.0f, -200.0f, 54.0f, 400.0f, 200.0f, 120.0f);
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 36.0f);
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE | IN_JUMP, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_SLIDE_HOP) != 0, "Low-ceiling Slide-Hop did not trigger");
	ASSERT_TRUE(pm.usehull == 1, "54u low-ceiling Slide-Hop must stay ducked (usehull=1)");
	ASSERT_TRUE(fabsf(pm.view_ofs[2] - UK_VIEW_OFS_DUCK) < 0.01f, "54u low-ceiling Slide-Hop must have view_ofs[2]=12.0f");
	ASSERT_TRUE(pm.origin[2] + pm.player_maxs[pm.usehull][2] <= 54.0f + 0.01f, "54u low-ceiling Slide-Hop clipped ceiling");

	/* 9c. Open-air Slam Storage Jump (both SLAM_GRACE and landing-tick) immediately unducks to hull 0, eye 17 */
	MockWorld_Reset();
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 200.0f);
	pm.onground = -1;
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	for (int i = 0; i < 30; ++i) {
		StepPM(&pm, cfg, 10, 0, 0.0f, 0.0f, 0.0f, false, NULL, &out);
		if (out.evt_mask & UK_MOVEEVT_SLAM_IMPACT) break;
	}
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out); /* enter duck hull via slide during grace */
	/* Also test direct Slam Storage Jump from ducked SLAM_GRACE */
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 18.0f);
	pm.usehull = 1;
	pm.view_ofs[2] = UK_VIEW_OFS_DUCK;
	UKPackedMoveState slam_grace = { 0u, 0u, 0u, UK_STATE_SLAM_GRACE, 10u };
	UK_PackState(&pm, slam_grace);
	StepPM(&pm, cfg, 10, IN_JUMP, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_SLAM_STORAGE) != 0, "Slam Storage Jump from SLAM_GRACE failed");
	ASSERT_TRUE(pm.usehull == 0 && fabsf(pm.view_ofs[2] - UK_VIEW_OFS_STAND) < 0.01f,
		"Open-air Slam Storage Jump must immediately unduck to hull 0, view_ofs[2]=17.0f on tick 0");

	/* Landing-tick Slam Storage Jump when starting ducked */
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 24.0f);
	pm.onground = -1;
	pm.usehull = 1;
	pm.view_ofs[2] = UK_VIEW_OFS_DUCK;
	UKPackedMoveState slam_fall = { 0u, 0u, 0u, UK_STATE_SLAM, 4u };
	UK_PackState(&pm, slam_fall);
	StepPM(&pm, cfg, 10, IN_JUMP, 0.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_SLAM_STORAGE) != 0, "Landing-tick Slam Storage Jump failed");
	ASSERT_TRUE(pm.usehull == 0 && fabsf(pm.view_ofs[2] - UK_VIEW_OFS_STAND) < 0.01f,
		"Landing-tick Slam Storage Jump must immediately unduck to hull 0, view_ofs[2]=17.0f");

	/* 9d. Slide into wall (cur_h == 0) -> turn 180 + hold W + UK_BTN_SLIDE moves away from wall */
	MockWorld_Reset();
	MockWorld_AddBox(100.0f, -500.0f, 0.0f, 200.0f, 500.0f, 400.0f);
	InitMockPlayerMove(&pm, 20.0f, 0.0f, 36.0f);
	for (int i = 0; i < 30; ++i) {
		StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	}
	ASSERT_TRUE(UK_Len2D(pm.velocity) < 1.0f, "Expected slide to hit wall and stop");
	float wall_x = pm.origin[0];
	for (int i = 0; i < 10; ++i) {
		StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 180.0f, false, NULL, &out);
	}
	ASSERT_TRUE(pm.velocity[0] < -50.0f, "Slide-into-wall turn 180 deadlock persisted");
	ASSERT_TRUE(pm.origin[0] < wall_x - 2.0f, "Player did not move away from wall while holding slide");

	/* 9e. 50ms vs 25ms+25ms Dash+Run produces identical stamina_0_300 and zero excess air carry */
	MockWorld_Reset();
	playermove_t pm50, pm25;
	InitMockPlayerMove(&pm50, 0.0f, 0.0f, 36.0f);
	InitMockPlayerMove(&pm25, 0.0f, 0.0f, 36.0f);
	UKMoveOutput out50, out25;
	/* Start dash on identical initial tick, then compare 500ms at 50ms vs 25ms+25ms */
	StepPM(&pm50, cfg, 10, UK_BTN_DASH, 400.0f, 0.0f, 0.0f, false, NULL, &out50);
	StepPM(&pm25, cfg, 10, UK_BTN_DASH, 400.0f, 0.0f, 0.0f, false, NULL, &out25);
	for (int i = 0; i < 10; ++i) {
		StepPM(&pm50, cfg, 50, 0, 400.0f, 0.0f, 0.0f, false, NULL, &out50);
		StepPM(&pm25, cfg, 25, 0, 400.0f, 0.0f, 0.0f, false, NULL, &out25);
		StepPM(&pm25, cfg, 25, 0, 400.0f, 0.0f, 0.0f, false, NULL, &out25);
	}
	ASSERT_TRUE(out50.stamina_0_300 == out25.stamina_0_300, "50ms vs 25ms+25ms Dash+Run stamina_0_300 diverged");
	ASSERT_TRUE(fabsf(pm50.origin[0] - pm25.origin[0]) < 15.0f, "50ms vs 25ms+25ms Dash+Run position diverged excessively");

	/* 9f. 16u stair step-up verification */
	MockWorld_Reset();
	MockWorld_AddBox(80.0f, -200.0f, 0.0f, 300.0f, 200.0f, 16.0f);
	InitMockPlayerMove(&pm, 40.0f, 0.0f, 36.0f);
	for (int i = 0; i < 30; ++i) {
		StepPM(&pm, cfg, 10, 0, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	}
	ASSERT_TRUE(pm.origin[0] > 90.0f && pm.origin[2] >= 51.9f, "Player failed to climb 16u stair step");

	/* 9g. UK_JoinPacked21(NaN, -Inf, 999) safe without UB */
	uint32_t nan_p = UK_JoinPacked21(NAN, -INFINITY, 999);
	ASSERT_TRUE(nan_p == 0u, "UK_JoinPacked21(NaN, -Inf, 999) must safely return 0");
	UKPackedMoveState nan_dec = UK_DecodePacked21(nan_p);
	ASSERT_TRUE(nan_dec.stamina_used == 0 && nan_dec.state == UK_STATE_IDLE, "NaN packed decode mismatch");
	uint32_t big_p = UK_JoinPacked21(1e30f, -1e30f, -5);
	UKPackedMoveState big_dec = UK_DecodePacked21(big_p);
	ASSERT_TRUE(big_dec.stamina_used <= 300u && big_dec.state < 8u, "Huge finite JoinPacked21 out of range");

	/* 9h. Jump Buffer while holding UK_BTN_SLIDE triggers Slide-Hop cleanly */
	MockWorld_Reset();
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 44.0f);
	pm.onground = -1;
	pm.velocity[2] = -300.0f;
	/* Holding slide while pressing jump in air -> buffer jump without slamming */
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	/* Re-elevate and test already-held slide + rising_jump in air -> lands with slide held */
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 44.0f);
	pm.onground = -1;
	pm.velocity[2] = -300.0f;
	pm.oldbuttons = UK_BTN_SLIDE;
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE | IN_JUMP, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	bool jb_slidehop = false;
	for (int i = 0; i < 6; ++i) {
		StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
		if (out.evt_mask & UK_MOVEEVT_SLIDE_HOP) {
			jb_slidehop = true;
			break;
		}
	}
	ASSERT_TRUE(jb_slidehop, "Jump Buffer while holding UK_BTN_SLIDE failed to fire Slide-Hop");

	/* Also test Jump Buffer already active when grounded at tick start while holding UK_BTN_SLIDE */
	MockWorld_Reset();
	InitMockPlayerMove(&pm, 0.0f, 0.0f, 36.0f);
	pm.oldbuttons = UK_BTN_SLIDE;
	UKPackedMoveState jb_st = { 0u, 0u, 0u, UK_STATE_JUMPBUF, 5u };
	UK_PackState(&pm, jb_st);
	StepPM(&pm, cfg, 10, UK_BTN_SLIDE, 400.0f, 0.0f, 0.0f, false, NULL, &out);
	ASSERT_TRUE((out.evt_mask & UK_MOVEEVT_SLIDE_HOP) != 0, "Grounded Jump Buffer with held slide eaten by Slide");

	printf("[PASS] Test 9: Iteration 2 regressions (unduck, wall-slide, dash stamina, 16u step, NaN Join, JumpBuf+Slide)\n");
	return true;
}

int main(void) {
	printf("=== ULTRAKILL Shared Physics Unit Test Suite ===\n");
	bool ok = true;
	ok &= Test1_Packed21AndButtonSafety();
	ok &= Test2_DashChargesIFramesAndDashJump();
	ok &= Test3_SlideHullCeilingSafetyAndSlideHop();
	ok &= Test4_SlamSlamStorageAndVelocityClamp();
	ok &= Test5_WallJumpCoyoteAndJumpBuffer();
	ok &= Test6_WhiplashPullAndCancel();
	ok &= Test7_PredictionReplayWithDeltaQuantization();
	ok &= Test8_DisabledAndBypassCheck();
	ok &= Test9_Iteration2Regressions();
	if (!ok) {
		printf("=== SOME TESTS FAILED ===\n");
		return 1;
	}
	printf("=== ALL 9 TEST SUITES PASSED ===\n");
	return 0;
}
