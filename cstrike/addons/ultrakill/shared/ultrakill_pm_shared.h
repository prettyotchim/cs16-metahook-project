#ifndef ULTRAKILL_PM_SHARED_H
#define ULTRAKILL_PM_SHARED_H

#include <stdint.h>
#include <math.h>
#include <string.h>

#include "const.h"
#include "pm_defs.h"
#include "pm_movevars.h"
#include "ultrakill_protocol.h"

#ifndef CONTENTS_TRANSLUCENT
#define CONTENTS_TRANSLUCENT -15
#endif

/* Single-tick movement event bitmask */
enum UKMoveOutputEvents {
	UK_MOVEEVT_DASH         = (1u << 0),
	UK_MOVEEVT_DASH_JUMP    = (1u << 1),
	UK_MOVEEVT_SLIDE_START  = (1u << 2),
	UK_MOVEEVT_SLIDE_HOP    = (1u << 3),
	UK_MOVEEVT_SLAM_IMPACT  = (1u << 4),
	UK_MOVEEVT_SLAM_STORAGE = (1u << 5),
	UK_MOVEEVT_WALLJUMP     = (1u << 6),
};

struct UKPhysicsConfig {
	float walk_speed;
	float ground_accel;
	float friction;
	float air_accel;
	float air_wish_cap;
	float gravity;
	float jump_speed;
	float dash_speed;
	uint32_t dash_ticks;
	float dash_jump_mult;
	float slide_speed;
	float slam_speed;
	float slam_jump_speed;
	float slam_slide_speed;
	float walljump_push;
	float walljump_z;
	float whiplash_speed;
	uint32_t coyote_ticks;
	uint32_t jump_buf_ticks;
	uint32_t slam_grace_ticks;
	float max_velocity;
};

static inline UKPhysicsConfig UK_DefaultPhysicsConfig(void) {
	UKPhysicsConfig c;
	c.walk_speed       = 360.0f;
	c.ground_accel     = 14.0f;
	c.friction         = 6.0f;
	c.air_accel        = 12.0f;
	c.air_wish_cap     = 120.0f;
	c.gravity          = 900.0f;
	c.jump_speed       = 310.0f;
	c.dash_speed       = 1050.0f;
	c.dash_ticks       = 13u;     /* 13 * 12ms = 156ms */
	c.dash_jump_mult   = 1.25f;
	c.slide_speed      = 720.0f;
	c.slam_speed       = 1800.0f;
	c.slam_jump_speed  = 1250.0f;
	c.slam_slide_speed = 1400.0f;
	c.walljump_push    = 380.0f;
	c.walljump_z       = 340.0f;
	c.whiplash_speed   = 1400.0f;
	c.coyote_ticks     = 10u;     /* 10 * 12ms = 120ms */
	c.jump_buf_ticks   = 10u;     /* 10 * 12ms = 120ms */
	c.slam_grace_ticks = 16u;     /* 16 * 12ms = 192ms */
	c.max_velocity     = UK_MAX_NET_VELOCITY;
	return c;
}

struct UKMoveOutput {
	uint32_t evt_mask;
	float slam_impact_power;
	uint16_t stamina_0_300;
	bool has_iframes;
	bool is_sliding;
	bool is_slamming;
	bool is_slam_grace;
	bool is_whiplash_pulling;
	bool is_dashing;
	uint8_t walljumps_used;
	uint8_t state;
};

static inline UKPackedMoveState UK_UnpackState(const playermove_t *pm) {
	return UK_DecodePacked21(UK_JoinPacked21(pm->fuser1, pm->fuser3, pm->iuser4));
}

static inline void UK_PackState(playermove_t *pm, const UKPackedMoveState &s) {
	uint32_t packed = UK_EncodePacked21(s);
	UK_SplitPacked21(packed, &pm->fuser1, &pm->fuser3, &pm->iuser4);
}

/* --- Internal Math & Trace Helpers --- */

static inline float UK_Dot(const float *a, const float *b) {
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static inline float UK_Len2D(const float *v) {
	return sqrtf(v[0] * v[0] + v[1] * v[1]);
}

static inline float UK_Len3D(const float *v) {
	return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

static inline void UK_AngleVectors2D(float yaw_deg, float *fwd, float *right) {
	float rad = yaw_deg * (3.14159265358979323846f / 180.0f);
	float sy = sinf(rad);
	float cy = cosf(rad);
	fwd[0] = cy;
	fwd[1] = sy;
	fwd[2] = 0.0f;
	right[0] = sy;
	right[1] = -cy;
	right[2] = 0.0f;
}

static inline void UK_AngleVectors3D(const float *angles, float *fwd, float *right, float *up) {
	const float deg2rad = 3.14159265358979323846f / 180.0f;
	float sp = sinf(angles[0] * deg2rad), cp = cosf(angles[0] * deg2rad);
	float sy = sinf(angles[1] * deg2rad), cy = cosf(angles[1] * deg2rad);
	float sr = sinf(angles[2] * deg2rad), cr = cosf(angles[2] * deg2rad);

	if (fwd) {
		fwd[0] = cp * cy;
		fwd[1] = cp * sy;
		fwd[2] = -sp;
	}
	if (right) {
		right[0] = -1.0f * sr * sp * cy + -1.0f * cr * -sy;
		right[1] = -1.0f * sr * sp * sy + -1.0f * cr * cy;
		right[2] = -1.0f * sr * cp;
	}
	if (up) {
		up[0] = cr * sp * cy + -sr * -sy;
		up[1] = cr * sp * sy + -sr * cy;
		up[2] = cr * cp;
	}
}

static inline void UK_ComputeWishDir2D(const playermove_t *pm, float *out_dir, float *out_speed) {
	float fwd[3], right[3];
	UK_AngleVectors2D(pm->cmd.viewangles[1], fwd, right);

	float fm = pm->cmd.forwardmove;
	float sm = pm->cmd.sidemove;
	float wish[3];
	wish[0] = fwd[0] * fm + right[0] * sm;
	wish[1] = fwd[1] * fm + right[1] * sm;
	wish[2] = 0.0f;

	float len = UK_Len2D(wish);
	if (len > 0.001f) {
		out_dir[0] = wish[0] / len;
		out_dir[1] = wish[1] / len;
		out_dir[2] = 0.0f;
		if (out_speed) *out_speed = len;
	} else {
		out_dir[0] = fwd[0];
		out_dir[1] = fwd[1];
		out_dir[2] = 0.0f;
		if (out_speed) *out_speed = 0.0f;
	}
}

static inline void UK_ClampVelocity(playermove_t *pm, float max_vel) {
	for (int i = 0; i < 3; ++i) {
		if (!isfinite(pm->velocity[i])) {
			pm->velocity[i] = 0.0f;
		} else if (pm->velocity[i] > max_vel) {
			pm->velocity[i] = max_vel;
		} else if (pm->velocity[i] < -max_vel) {
			pm->velocity[i] = -max_vel;
		}
	}
}

static inline void UK_AddToTouched(playermove_t *pm, const pmtrace_t &tr, const float *impactvelocity) {
	if (tr.ent < 0 || pm->numtouch >= MAX_PHYSENTS) {
		return;
	}
	for (int i = 0; i < pm->numtouch; ++i) {
		if (pm->touchindex[i].ent == tr.ent) {
			return;
		}
	}
	pmtrace_t rec = tr;
	rec.deltavelocity[0] = impactvelocity[0];
	rec.deltavelocity[1] = impactvelocity[1];
	rec.deltavelocity[2] = impactvelocity[2];
	pm->touchindex[pm->numtouch++] = rec;
}

static inline int UK_ClipVelocity(const float *in, const float *normal, float *out, float overbounce) {
	int blocked = 0;
	if (normal[2] > 0.0f) blocked |= 1;
	if (normal[2] == 0.0f) blocked |= 2;

	float backoff = UK_Dot(in, normal) * overbounce;
	for (int i = 0; i < 3; ++i) {
		float change = normal[i] * backoff;
		out[i] = in[i] - change;
		if (out[i] > -0.1f && out[i] < 0.1f) {
			out[i] = 0.0f;
		}
	}
	return blocked;
}

static inline int UK_FlyMove(playermove_t *pm) {
	const int numbumps = 4;
	float time_left = pm->frametime;
	float allFraction = 0.0f;
	int blocked = 0;
	int numplanes = 0;
	float planes[MAX_CLIP_PLANES][3];
	float original_velocity[3], primal_velocity[3], new_velocity[3];

	for (int i = 0; i < 3; ++i) {
		original_velocity[i] = pm->velocity[i];
		primal_velocity[i] = pm->velocity[i];
		new_velocity[i] = 0.0f;
	}

	for (int bumpcount = 0; bumpcount < numbumps; ++bumpcount) {
		if (pm->velocity[0] == 0.0f && pm->velocity[1] == 0.0f && pm->velocity[2] == 0.0f) {
			break;
		}

		float end[3];
		for (int i = 0; i < 3; ++i) {
			end[i] = pm->origin[i] + time_left * pm->velocity[i];
		}

		pmtrace_t trace = pm->PM_PlayerTrace(pm->origin, end, PM_NORMAL, -1);
		allFraction += trace.fraction;

		if (trace.allsolid) {
			pm->velocity[0] = pm->velocity[1] = pm->velocity[2] = 0.0f;
			return 4;
		}

		if (trace.fraction > 0.0f) {
			pm->origin[0] = trace.endpos[0];
			pm->origin[1] = trace.endpos[1];
			pm->origin[2] = trace.endpos[2];
			for (int i = 0; i < 3; ++i) {
				original_velocity[i] = pm->velocity[i];
			}
			numplanes = 0;
		}

		if (trace.fraction == 1.0f) {
			break;
		}

		UK_AddToTouched(pm, trace, pm->velocity);

		if (trace.plane.normal[2] > 0.7f) blocked |= 1;
		if (trace.plane.normal[2] == 0.0f) blocked |= 2;

		time_left -= time_left * trace.fraction;
		if (numplanes >= MAX_CLIP_PLANES) {
			pm->velocity[0] = pm->velocity[1] = pm->velocity[2] = 0.0f;
			break;
		}

		planes[numplanes][0] = trace.plane.normal[0];
		planes[numplanes][1] = trace.plane.normal[1];
		planes[numplanes][2] = trace.plane.normal[2];
		numplanes++;

		int i = 0;
		for (i = 0; i < numplanes; ++i) {
			UK_ClipVelocity(original_velocity, planes[i], new_velocity, 1.0f);
			int j = 0;
			for (j = 0; j < numplanes; ++j) {
				if (j != i && UK_Dot(new_velocity, planes[j]) < 0.0f) {
					break;
				}
			}
			if (j == numplanes) {
				break;
			}
		}

		if (i != numplanes) {
			pm->velocity[0] = new_velocity[0];
			pm->velocity[1] = new_velocity[1];
			pm->velocity[2] = new_velocity[2];
		} else {
			if (numplanes != 2) {
				pm->velocity[0] = pm->velocity[1] = pm->velocity[2] = 0.0f;
				break;
			}
			float dir[3];
			dir[0] = planes[0][1] * planes[1][2] - planes[0][2] * planes[1][1];
			dir[1] = planes[0][2] * planes[1][0] - planes[0][0] * planes[1][2];
			dir[2] = planes[0][0] * planes[1][1] - planes[0][1] * planes[1][0];
			float d = UK_Dot(dir, pm->velocity);
			pm->velocity[0] = dir[0] * d;
			pm->velocity[1] = dir[1] * d;
			pm->velocity[2] = dir[2] * d;
		}

		if (UK_Dot(pm->velocity, primal_velocity) <= 0.0f) {
			pm->velocity[0] = pm->velocity[1] = pm->velocity[2] = 0.0f;
			break;
		}
	}

	if (allFraction == 0.0f) {
		pm->velocity[0] = pm->velocity[1] = pm->velocity[2] = 0.0f;
	}
	return blocked;
}

static inline void UK_StepMove(playermove_t *pm) {
	float original[3], originalvel[3];
	for (int i = 0; i < 3; ++i) {
		original[i] = pm->origin[i];
		originalvel[i] = pm->velocity[i];
	}

	int clip = UK_FlyMove(pm);

	float down[3], downvel[3];
	for (int i = 0; i < 3; ++i) {
		down[i] = pm->origin[i];
		downvel[i] = pm->velocity[i];
	}

	/* Only attempt stair step-up if blocked horizontally while on ground */
	if ((clip & 2) == 0 || pm->onground == -1) {
		return;
	}

	float stepsize = (pm->movevars && pm->movevars->stepsize > 1.0f) ? pm->movevars->stepsize : 18.0f;

	for (int i = 0; i < 3; ++i) {
		pm->origin[i] = original[i];
		pm->velocity[i] = originalvel[i];
	}

	float dest[3] = { pm->origin[0], pm->origin[1], pm->origin[2] + stepsize };
	pmtrace_t trace = pm->PM_PlayerTrace(pm->origin, dest, PM_NORMAL, -1);
	if (!trace.startsolid && !trace.allsolid) {
		pm->origin[0] = trace.endpos[0];
		pm->origin[1] = trace.endpos[1];
		pm->origin[2] = trace.endpos[2];
	}

	UK_FlyMove(pm);

	dest[0] = pm->origin[0];
	dest[1] = pm->origin[1];
	dest[2] = pm->origin[2] - stepsize;
	trace = pm->PM_PlayerTrace(pm->origin, dest, PM_NORMAL, -1);
	if (trace.plane.normal[2] < 0.7f) {
		for (int i = 0; i < 3; ++i) {
			pm->origin[i] = down[i];
			pm->velocity[i] = downvel[i];
		}
		return;
	}
	if (!trace.startsolid && !trace.allsolid) {
		pm->origin[0] = trace.endpos[0];
		pm->origin[1] = trace.endpos[1];
		pm->origin[2] = trace.endpos[2];
	}

	float downdist = (down[0] - original[0]) * (down[0] - original[0]) +
	                 (down[1] - original[1]) * (down[1] - original[1]);
	float updist   = (pm->origin[0] - original[0]) * (pm->origin[0] - original[0]) +
	                 (pm->origin[1] - original[1]) * (pm->origin[1] - original[1]);

	if (downdist > updist) {
		for (int i = 0; i < 3; ++i) {
			pm->origin[i] = down[i];
			pm->velocity[i] = downvel[i];
		}
	} else {
		pm->velocity[2] = downvel[2];
	}
}

static inline void UK_CategorizePosition(playermove_t *pm, UKPackedMoveState *s) {
	/* Water level check */
	pm->waterlevel = 0;
	pm->watertype = CONTENTS_EMPTY;
	if (pm->PM_PointContents) {
		float point[3] = {
			pm->origin[0],
			pm->origin[1],
			pm->origin[2] + pm->player_mins[pm->usehull][2] + 1.0f
		};
		int truecont = 0;
		int cont = pm->PM_PointContents(point, &truecont);
		if (cont <= CONTENTS_WATER && cont > CONTENTS_TRANSLUCENT) {
			pm->watertype = cont;
			pm->waterlevel = 1;
			point[2] = pm->origin[2];
			cont = pm->PM_PointContents(point, NULL);
			if (cont <= CONTENTS_WATER && cont > CONTENTS_TRANSLUCENT) {
				pm->waterlevel = 2;
				point[2] = pm->origin[2] + pm->view_ofs[2];
				cont = pm->PM_PointContents(point, NULL);
				if (cont <= CONTENTS_WATER && cont > CONTENTS_TRANSLUCENT) {
					pm->waterlevel = 3;
				}
			}
		}
	}

	/* Ground check */
	if (pm->velocity[2] > 180.0f) {
		pm->onground = -1;
		pm->flags &= ~FL_ONGROUND;
		return;
	}

	float point[3] = { pm->origin[0], pm->origin[1], pm->origin[2] - 2.0f };
	pmtrace_t tr = pm->PM_PlayerTrace(pm->origin, point, PM_NORMAL, -1);
	if (tr.plane.normal[2] < 0.7f) {
		pm->onground = -1;
		pm->flags &= ~FL_ONGROUND;
	} else {
		pm->onground = tr.ent;
		pm->flags |= FL_ONGROUND;
		if (s) {
			s->walljumps_used = 0u;
		}
		if (!tr.startsolid && !tr.allsolid && tr.fraction > 0.0f && tr.fraction < 1.0f) {
			pm->origin[0] = tr.endpos[0];
			pm->origin[1] = tr.endpos[1];
			pm->origin[2] = tr.endpos[2];
		}
	}
}

static inline bool UK_CanUnduck(playermove_t *pm, float *out_origin_z) {
	if (pm->usehull == 0) {
		*out_origin_z = pm->origin[2];
		return true;
	}
	float test_org[3] = {
		pm->origin[0],
		pm->origin[1],
		pm->origin[2] + ((pm->onground != -1) ? 18.0f : 0.0f)
	};
	int prev_hull = pm->usehull;
	pm->usehull = 0;
	pmtrace_t tr = pm->PM_PlayerTrace(test_org, test_org, PM_NORMAL, -1);
	pm->usehull = prev_hull;
	if (tr.startsolid || tr.allsolid) {
		return false;
	}
	*out_origin_z = test_org[2];
	return true;
}

static inline void UK_EnterDuckHull(playermove_t *pm, float eye_z) {
	if (pm->usehull == 0) {
		if (pm->onground != -1) {
			pm->origin[2] -= 18.0f;
		}
		pm->usehull = 1;
	}
	pm->flags |= FL_DUCKING;
	pm->bInDuck = 0;
	pm->flDuckTime = 0.0f;
	pm->view_ofs[0] = 0.0f;
	pm->view_ofs[1] = 0.0f;
	pm->view_ofs[2] = eye_z;
}

static inline void UK_TryExitDuckHull(playermove_t *pm, float fallback_eye_z) {
	if (pm->usehull == 1) {
		float new_z = pm->origin[2];
		if (UK_CanUnduck(pm, &new_z)) {
			pm->origin[2] = new_z;
			pm->usehull = 0;
			pm->flags &= ~FL_DUCKING;
			pm->bInDuck = 0;
			pm->flDuckTime = 0.0f;
			pm->view_ofs[0] = 0.0f;
			pm->view_ofs[1] = 0.0f;
			pm->view_ofs[2] = UK_VIEW_OFS_STAND;
		} else {
			pm->flags |= FL_DUCKING;
			pm->view_ofs[0] = 0.0f;
			pm->view_ofs[1] = 0.0f;
			pm->view_ofs[2] = fallback_eye_z;
		}
	} else {
		pm->flags &= ~FL_DUCKING;
		pm->view_ofs[0] = 0.0f;
		pm->view_ofs[1] = 0.0f;
		pm->view_ofs[2] = UK_VIEW_OFS_STAND;
	}
}

static inline void UK_ApplyFriction(playermove_t *pm, float friction_val) {
	float speed = UK_Len2D(pm->velocity);
	if (speed < 0.1f) {
		pm->velocity[0] = 0.0f;
		pm->velocity[1] = 0.0f;
		return;
	}
	float stopspeed = (pm->movevars && pm->movevars->stopspeed > 1.0f) ? pm->movevars->stopspeed : 100.0f;
	float control = (speed < stopspeed) ? stopspeed : speed;
	float drop = control * friction_val * pm->frametime;
	float newspeed = speed - drop;
	if (newspeed < 0.0f) newspeed = 0.0f;
	float scale = newspeed / speed;
	pm->velocity[0] *= scale;
	pm->velocity[1] *= scale;
}

static inline void UK_Accelerate2D(playermove_t *pm, const float *wishdir, float wishspeed, float accel) {
	float currentspeed = pm->velocity[0] * wishdir[0] + pm->velocity[1] * wishdir[1];
	float addspeed = wishspeed - currentspeed;
	if (addspeed <= 0.0f) {
		return;
	}
	float accelspeed = accel * pm->frametime * wishspeed;
	if (accelspeed > addspeed) {
		accelspeed = addspeed;
	}
	pm->velocity[0] += accelspeed * wishdir[0];
	pm->velocity[1] += accelspeed * wishdir[1];
}

static inline void UK_AirAccelerate2D(playermove_t *pm, const float *wishdir, float wishspeed, float wish_cap, float accel) {
	float capped_wish = (wishspeed > wish_cap) ? wish_cap : wishspeed;
	float currentspeed = pm->velocity[0] * wishdir[0] + pm->velocity[1] * wishdir[1];
	float addspeed = capped_wish - currentspeed;
	if (addspeed <= 0.0f) {
		return;
	}
	float accelspeed = accel * pm->frametime * wishspeed;
	if (accelspeed > addspeed) {
		accelspeed = addspeed;
	}
	pm->velocity[0] += accelspeed * wishdir[0];
	pm->velocity[1] += accelspeed * wishdir[1];
}

static inline bool UK_FindWallForJump(playermove_t *pm, float *out_normal) {
	static const float kDirs[8][2] = {
		{  1.0f,  0.0f },
		{  0.70710678f,  0.70710678f },
		{  0.0f,  1.0f },
		{ -0.70710678f,  0.70710678f },
		{ -1.0f,  0.0f },
		{ -0.70710678f, -0.70710678f },
		{  0.0f, -1.0f },
		{  0.70710678f, -0.70710678f },
	};
	float best_frac = 1.0f;
	bool found = false;
	const float probe_dist = 22.0f;

	for (int i = 0; i < 8; ++i) {
		float end[3] = {
			pm->origin[0] + kDirs[i][0] * probe_dist,
			pm->origin[1] + kDirs[i][1] * probe_dist,
			pm->origin[2]
		};
		pmtrace_t tr = pm->PM_PlayerTrace(pm->origin, end, PM_STUDIO_IGNORE, -1);
		if (tr.fraction < best_frac && !tr.startsolid && !tr.allsolid && fabsf(tr.plane.normal[2]) < 0.35f) {
			if (tr.ent > 0 && tr.ent < pm->numphysent && pm->physents[tr.ent].player != 0) {
				continue;
			}
			best_frac = tr.fraction;
			out_normal[0] = tr.plane.normal[0];
			out_normal[1] = tr.plane.normal[1];
			out_normal[2] = tr.plane.normal[2];
			found = true;
		}
	}
	return found;
}

static inline const physent_t *UK_FindLadder(playermove_t *pm) {
	if (!pm->PM_TraceModel || pm->nummoveent <= 0) {
		return NULL;
	}
	for (int i = 0; i < pm->nummoveent; ++i) {
		physent_t *pe = &pm->moveents[i];
		if (pe->model && pe->skin == CONTENTS_LADDER) {
			trace_t tr;
			memset(&tr, 0, sizeof(tr));
			float hull_min[3] = { pm->player_mins[pm->usehull][0], pm->player_mins[pm->usehull][1], pm->player_mins[pm->usehull][2] };
			(void)hull_min;
			pm->PM_TraceModel(pe, pm->origin, pm->origin, &tr);
			if (tr.startsolid || tr.allsolid || tr.fraction < 1.0f) {
				return pe;
			}
		}
	}
	return NULL;
}

static inline void UK_WaterMove(playermove_t *pm, const UKPhysicsConfig *cfg) {
	float fwd[3], right[3], up[3];
	UK_AngleVectors3D(pm->cmd.viewangles, fwd, right, up);

	float wishvel[3];
	for (int i = 0; i < 3; ++i) {
		wishvel[i] = fwd[i] * pm->cmd.forwardmove + right[i] * pm->cmd.sidemove;
	}
	if (pm->cmd.buttons & IN_JUMP) {
		wishvel[2] += cfg->walk_speed;
	} else if (pm->cmd.forwardmove == 0.0f && pm->cmd.sidemove == 0.0f) {
		wishvel[2] -= 60.0f;
	} else {
		wishvel[2] += pm->cmd.upmove;
	}

	float wishspeed = UK_Len3D(wishvel);
	float wishdir[3] = { 0.0f, 0.0f, 0.0f };
	if (wishspeed > 0.001f) {
		wishdir[0] = wishvel[0] / wishspeed;
		wishdir[1] = wishvel[1] / wishspeed;
		wishdir[2] = wishvel[2] / wishspeed;
	}
	float max_water = cfg->walk_speed * 0.8f;
	if (wishspeed > max_water) {
		wishspeed = max_water;
	}

	float speed = UK_Len3D(pm->velocity);
	if (speed > 0.1f) {
		float newspeed = speed - pm->frametime * speed * 1.0f;
		if (newspeed < 0.0f) newspeed = 0.0f;
		float s = newspeed / speed;
		pm->velocity[0] *= s;
		pm->velocity[1] *= s;
		pm->velocity[2] *= s;
	}

	if (wishspeed > 0.0f) {
		float cur = UK_Dot(pm->velocity, wishdir);
		float add = wishspeed - cur;
		if (add > 0.0f) {
			float accel = 10.0f * wishspeed * pm->frametime;
			if (accel > add) accel = add;
			pm->velocity[0] += accel * wishdir[0];
			pm->velocity[1] += accel * wishdir[1];
			pm->velocity[2] += accel * wishdir[2];
		}
	}

	UK_ClampVelocity(pm, cfg->max_velocity);
	UK_FlyMove(pm);
	UK_ClampVelocity(pm, cfg->max_velocity);
}

/*
 * Main deterministic movement step shared 1-to-1 between client (HUD_PlayerMove) and server (pfnPM_Move).
 * Returns true if ULTRAKILL physics ran (server returns MRES_SUPERCEDE; client skips original PM_Move).
 * Returns false if disabled/dead/spectator/non-walk (caller delegates to vanilla CS 1.6 PM_Move).
 */
static inline bool UK_PM_Move(
	playermove_t *pm,
	const UKPhysicsConfig *cfg,
	bool uk_enabled,
	bool whiplash_active,
	const float *whiplash_target,
	UKMoveOutput *out)
{
	if (!pm || !cfg || !uk_enabled || pm->dead || pm->deadflag != 0 || pm->spectator || pm->movetype != MOVETYPE_WALK) {
		return false;
	}

	if (out) {
		memset(out, 0, sizeof(*out));
	}

	pm->numtouch = 0;
	pm->maxspeed = cfg->max_velocity;
	pm->clientmaxspeed = cfg->max_velocity;

	if (pm->frametime <= 0.0f) {
		pm->frametime = (float)pm->cmd.msec * 0.001f;
	}

	UKPackedMoveState s = UK_UnpackState(pm);
	UK_CategorizePosition(pm, &s);

	const uint16_t buttons = pm->cmd.buttons;
	const uint16_t oldbuttons = (uint16_t)pm->oldbuttons;
	const bool rising_dash  = ((buttons & UK_BTN_DASH) != 0) && ((oldbuttons & UK_BTN_DASH) == 0);
	const bool rising_slide = ((buttons & UK_BTN_SLIDE) != 0) && ((oldbuttons & UK_BTN_SLIDE) == 0);
	const bool holding_slide = ((buttons & UK_BTN_SLIDE) != 0);
	const bool rising_jump  = ((buttons & IN_JUMP) != 0) && ((oldbuttons & IN_JUMP) == 0);
	const bool holding_duck = ((buttons & IN_DUCK) != 0);
	const bool whip_pull_btn = ((buttons & UK_BTN_WHIPLASH_PULL) != 0);

	/* 1. Advance fixed 12ms deterministic tick accumulator */
	s.ms_accum += (uint32_t)pm->cmd.msec;
	uint32_t steps = s.ms_accum / UK_TICK_MS;
	s.ms_accum %= UK_TICK_MS;

	bool dash_expired_this_tick = false;
	if (steps > 0u) {
		if (s.state != UK_STATE_DASH) {
			s.stamina_used = (s.stamina_used > steps) ? (s.stamina_used - steps) : 0u;
		}
		if (s.state == UK_STATE_DASH) {
			if (s.timer <= steps) {
				uint32_t orig_timer = s.timer;
				uint32_t post_steps = steps - orig_timer;
				s.stamina_used = (s.stamina_used > post_steps) ? (s.stamina_used - post_steps) : 0u;
				s.state = UK_STATE_IDLE;
				s.timer = 0u;
				dash_expired_this_tick = true;
				float h = UK_Len2D(pm->velocity);
				if (h > cfg->walk_speed && h > 0.001f) {
					float dash_frac = (float)orig_timer / (float)steps;
					float target_h = cfg->walk_speed + (h - cfg->walk_speed) * dash_frac;
					float scale = target_h / h;
					pm->velocity[0] *= scale;
					pm->velocity[1] *= scale;
				}
			} else {
				s.timer -= steps;
			}
		} else if (s.state == UK_STATE_COYOTE || s.state == UK_STATE_JUMPBUF || s.state == UK_STATE_SLAM_GRACE) {
			if (s.timer <= steps) {
				s.state = UK_STATE_IDLE;
				s.timer = 0u;
			} else {
				s.timer -= steps;
			}
		} else if (s.state == UK_STATE_SLAM) {
			uint32_t nt = s.timer + steps;
			s.timer = (nt > 16u) ? 16u : nt;
		}
	}
	const bool was_jumpbuf_on_entry = (s.state == UK_STATE_JUMPBUF);

	/* Handle Slam landing if already grounded at start of step */
	if (s.state == UK_STATE_SLAM && pm->onground != -1) {
		if (out) {
			out->evt_mask |= UK_MOVEEVT_SLAM_IMPACT;
			out->slam_impact_power = 1.0f + (float)s.timer / 16.0f;
		}
		pm->velocity[2] = 0.0f;
		pm->flFallVelocity = 0.0f;
		s.state = UK_STATE_SLAM_GRACE;
		s.timer = cfg->slam_grace_ticks;
	}

	/* 2. Water / Ladder check (allow Dash or Jump to escape cleanly) */
	if (pm->waterlevel >= 2 && !(rising_dash && s.stamina_used <= (UK_MAX_STAMINA - UK_DASH_COST))) {
		if (s.state == UK_STATE_SLIDE || s.state == UK_STATE_SLAM) {
			s.state = UK_STATE_IDLE;
			s.timer = 0u;
		}
		if (holding_duck) {
			UK_EnterDuckHull(pm, UK_VIEW_OFS_DUCK);
		} else {
			UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);
		}
		UK_WaterMove(pm, cfg);
		UK_CategorizePosition(pm, &s);
		pm->oldbuttons = (int)buttons;
		pm->fuser2 = 0.0f;
		UK_PackState(pm, s);
		if (out) {
			out->stamina_0_300 = (uint16_t)(UK_MAX_STAMINA - s.stamina_used);
			out->walljumps_used = (uint8_t)s.walljumps_used;
			out->state = (uint8_t)s.state;
		}
		return true;
	}

	const physent_t *ladder = UK_FindLadder(pm);
	if (ladder && !rising_jump && !(rising_dash && s.stamina_used <= (UK_MAX_STAMINA - UK_DASH_COST))) {
		float fwd[3], right[3], up[3];
		UK_AngleVectors3D(pm->cmd.viewangles, fwd, right, up);
		float spd = cfg->walk_speed * 0.7f;
		pm->velocity[0] = (fwd[0] * pm->cmd.forwardmove + right[0] * pm->cmd.sidemove);
		pm->velocity[1] = (fwd[1] * pm->cmd.forwardmove + right[1] * pm->cmd.sidemove);
		float h = UK_Len2D(pm->velocity);
		if (h > spd && h > 0.001f) {
			pm->velocity[0] = (pm->velocity[0] / h) * spd;
			pm->velocity[1] = (pm->velocity[1] / h) * spd;
		}
		pm->velocity[2] = (pm->cmd.forwardmove > 10.0f) ? 200.0f : ((pm->cmd.forwardmove < -10.0f) ? -200.0f : 0.0f);
		UK_ClampVelocity(pm, cfg->max_velocity);
		UK_FlyMove(pm);
		UK_ClampVelocity(pm, cfg->max_velocity);
		UK_CategorizePosition(pm, &s);
		pm->oldbuttons = (int)buttons;
		pm->fuser2 = 0.0f;
		UK_PackState(pm, s);
		if (out) {
			out->stamina_0_300 = (uint16_t)(UK_MAX_STAMINA - s.stamina_used);
			out->walljumps_used = (uint8_t)s.walljumps_used;
			out->state = (uint8_t)s.state;
		}
		return true;
	}

	float wishdir[3], wishspeed = 0.0f;
	UK_ComputeWishDir2D(pm, wishdir, &wishspeed);

	const bool was_grounded = (pm->onground != -1);
	bool jumped_this_tick = false;
	bool did_special_boost = false;
	bool skip_gravity = false;
	bool pulling_whiplash = false;

	/* 3. Whiplash Pull Physics */
	if (whiplash_active && whip_pull_btn && whiplash_target != NULL) {
		if (rising_jump || (rising_dash && s.stamina_used <= (UK_MAX_STAMINA - UK_DASH_COST))) {
			s.state = UK_STATE_IDLE;
			s.timer = 0u;
		} else {
			pulling_whiplash = true;
			s.state = UK_STATE_WHIPLASH;
			s.timer = 0u;
			pm->onground = -1;
			pm->flags &= ~FL_ONGROUND;
			UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);

			float diff[3] = {
				whiplash_target[0] - pm->origin[0],
				whiplash_target[1] - pm->origin[1],
				whiplash_target[2] - pm->origin[2]
			};
			float dist = UK_Len3D(diff);
			if (dist > 48.0f) {
				float inv = cfg->whiplash_speed / dist;
				pm->velocity[0] = diff[0] * inv;
				pm->velocity[1] = diff[1] * inv;
				pm->velocity[2] = diff[2] * inv;
			} else {
				pm->velocity[0] *= 0.5f;
				pm->velocity[1] *= 0.5f;
				pm->velocity[2] = 0.0f;
			}
			skip_gravity = true;
		}
	} else if (s.state == UK_STATE_WHIPLASH) {
		s.state = UK_STATE_IDLE;
		s.timer = 0u;
	}

	/* 4. Dash (3 charges, i-frames, zero gravity) */
	if (!pulling_whiplash && rising_dash && s.state != UK_STATE_DASH && s.stamina_used <= (UK_MAX_STAMINA - UK_DASH_COST)) {
		s.stamina_used += UK_DASH_COST;
		s.state = UK_STATE_DASH;
		s.timer = cfg->dash_ticks;
		UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);
		pm->velocity[0] = wishdir[0] * cfg->dash_speed;
		pm->velocity[1] = wishdir[1] * cfg->dash_speed;
		pm->velocity[2] = 0.0f;
		pm->flFallVelocity = 0.0f;
		if (out) {
			out->evt_mask |= UK_MOVEEVT_DASH;
			out->has_iframes = true;
		}
	}

	/* 5. Dash-Jump */
	if (!pulling_whiplash && rising_jump && s.state == UK_STATE_DASH) {
		s.state = UK_STATE_IDLE;
		s.timer = 0u;
		pm->onground = -1;
		pm->flags &= ~FL_ONGROUND;
		jumped_this_tick = true;

		float cur_h = UK_Len2D(pm->velocity);
		float target_h = ((cur_h > cfg->dash_speed) ? cur_h : cfg->dash_speed) * cfg->dash_jump_mult;
		if (target_h > cfg->max_velocity) target_h = cfg->max_velocity;
		if (cur_h > 0.001f) {
			pm->velocity[0] = (pm->velocity[0] / cur_h) * target_h;
			pm->velocity[1] = (pm->velocity[1] / cur_h) * target_h;
		} else {
			pm->velocity[0] = wishdir[0] * target_h;
			pm->velocity[1] = wishdir[1] * target_h;
		}
		pm->velocity[2] = cfg->jump_speed * 1.05f;
		if (out) {
			out->evt_mask |= UK_MOVEEVT_DASH_JUMP;
		}
	}

	if (s.state == UK_STATE_DASH) {
		skip_gravity = true;
		pm->velocity[2] = 0.0f;
		if (out) {
			out->has_iframes = true;
		}
	}

	/* 6. Slam (airborne UK_BTN_SLIDE) & Slam Storage Jump */
	if (!pulling_whiplash && s.state != UK_STATE_DASH) {
		if (rising_slide && pm->onground == -1 && s.state != UK_STATE_SLAM) {
			s.state = UK_STATE_SLAM;
			s.timer = 0u;
			pm->velocity[0] *= 0.15f;
			pm->velocity[1] *= 0.15f;
			pm->velocity[2] = -cfg->slam_speed;
			UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);
		}
	}

	if (s.state == UK_STATE_SLAM) {
		pm->velocity[2] = -cfg->slam_speed;
		skip_gravity = true;
	}

	/* 7. Slam Storage Jump during SLAM_GRACE */
	if (!pulling_whiplash && !jumped_this_tick && rising_jump && s.state == UK_STATE_SLAM_GRACE) {
		s.state = UK_STATE_IDLE;
		s.timer = 0u;
		if (!holding_duck) {
			UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);
		} else {
			UK_EnterDuckHull(pm, UK_VIEW_OFS_DUCK);
		}
		pm->onground = -1;
		pm->flags &= ~FL_ONGROUND;
		pm->velocity[2] = cfg->slam_jump_speed;
		jumped_this_tick = true;
		did_special_boost = true;
		if (out) {
			out->evt_mask |= UK_MOVEEVT_SLAM_STORAGE;
		}
	}

	/* 7b. Consume Jump Buffer on grounded tick before Slide can overwrite s.state */
	if (!pulling_whiplash && !jumped_this_tick && was_jumpbuf_on_entry && pm->onground != -1 && s.state != UK_STATE_DASH && s.state != UK_STATE_SLAM) {
		s.state = UK_STATE_IDLE;
		s.timer = 0u;
		if (!holding_duck) {
			UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);
		} else {
			UK_EnterDuckHull(pm, UK_VIEW_OFS_DUCK);
		}
		pm->onground = -1;
		pm->flags &= ~FL_ONGROUND;
		pm->velocity[2] = cfg->jump_speed;
		jumped_this_tick = true;
		if (holding_slide) {
			did_special_boost = true;
			float cur_h = UK_Len2D(pm->velocity);
			float hop_h = ((cur_h > cfg->slide_speed) ? cur_h : cfg->slide_speed) * 1.08f;
			if (hop_h > cfg->max_velocity) hop_h = cfg->max_velocity;
			if (cur_h > 0.001f) {
				pm->velocity[0] = (pm->velocity[0] / cur_h) * hop_h;
				pm->velocity[1] = (pm->velocity[1] / cur_h) * hop_h;
			} else {
				pm->velocity[0] = wishdir[0] * hop_h;
				pm->velocity[1] = wishdir[1] * hop_h;
			}
			if (out) {
				out->evt_mask |= UK_MOVEEVT_SLIDE_HOP;
			}
		}
	}

	/* 8. Slide & Slide-Hop */
	if (!pulling_whiplash && !jumped_this_tick && s.state != UK_STATE_DASH && s.state != UK_STATE_SLAM) {
		if (holding_slide && pm->onground != -1) {
			if (s.state != UK_STATE_SLIDE) {
				bool from_slam_grace = (s.state == UK_STATE_SLAM_GRACE);
				float target_spd = from_slam_grace ? cfg->slam_slide_speed : cfg->slide_speed;
				s.state = UK_STATE_SLIDE;
				s.timer = 0u;
				UK_EnterDuckHull(pm, UK_VIEW_OFS_SLIDE);

				float cur_h = UK_Len2D(pm->velocity);
				float slide_dir[2];
				if (cur_h > 50.0f) {
					slide_dir[0] = pm->velocity[0] / cur_h;
					slide_dir[1] = pm->velocity[1] / cur_h;
				} else {
					slide_dir[0] = wishdir[0];
					slide_dir[1] = wishdir[1];
				}
				float spd = (cur_h > target_spd) ? cur_h : target_spd;
				if (spd > cfg->max_velocity) spd = cfg->max_velocity;
				pm->velocity[0] = slide_dir[0] * spd;
				pm->velocity[1] = slide_dir[1] * spd;

				if (out) {
					out->evt_mask |= UK_MOVEEVT_SLIDE_START;
					if (from_slam_grace) {
						out->evt_mask |= UK_MOVEEVT_SLAM_STORAGE;
					}
				}
			} else {
				UK_EnterDuckHull(pm, UK_VIEW_OFS_SLIDE);
			}

			if (rising_jump) {
				/* Slide-Hop */
				s.state = UK_STATE_IDLE;
				s.timer = 0u;
				if (!holding_duck) {
					UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);
				} else {
					UK_EnterDuckHull(pm, UK_VIEW_OFS_DUCK);
				}
				pm->onground = -1;
				pm->flags &= ~FL_ONGROUND;
				jumped_this_tick = true;
				did_special_boost = true;

				float cur_h = UK_Len2D(pm->velocity);
				float hop_h = ((cur_h > cfg->slide_speed) ? cur_h : cfg->slide_speed) * 1.08f;
				if (hop_h > cfg->max_velocity) hop_h = cfg->max_velocity;
				if (cur_h > 0.001f) {
					pm->velocity[0] = (pm->velocity[0] / cur_h) * hop_h;
					pm->velocity[1] = (pm->velocity[1] / cur_h) * hop_h;
				} else {
					pm->velocity[0] = wishdir[0] * hop_h;
					pm->velocity[1] = wishdir[1] * hop_h;
				}
				pm->velocity[2] = cfg->jump_speed;
				if (out) {
					out->evt_mask |= UK_MOVEEVT_SLIDE_HOP;
				}
			}
		} else {
			if (s.state == UK_STATE_SLIDE) {
				s.state = UK_STATE_IDLE;
				s.timer = 0u;
			}
			if (holding_duck) {
				UK_EnterDuckHull(pm, UK_VIEW_OFS_DUCK);
			} else {
				UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);
			}
		}
	}

	/* 9. Normal Jump, Coyote Time, Wall-Jump (x3), Jump Buffer */
	if (!pulling_whiplash && !jumped_this_tick && rising_jump && s.state != UK_STATE_DASH) {
		if (pm->onground != -1 || s.state == UK_STATE_COYOTE) {
			pm->onground = -1;
			pm->flags &= ~FL_ONGROUND;
			pm->velocity[2] = cfg->jump_speed;
			s.state = UK_STATE_IDLE;
			s.timer = 0u;
			jumped_this_tick = true;
		} else {
			float wall_norm[3] = { 0.0f, 0.0f, 0.0f };
			if (s.walljumps_used < UK_MAX_WALLJUMPS && UK_FindWallForJump(pm, wall_norm)) {
				s.walljumps_used++;
				s.state = UK_STATE_IDLE;
				s.timer = 0u;
				jumped_this_tick = true;
				did_special_boost = true;

				/* Remove velocity into wall, push outward by walljump_push */
				float vn = pm->velocity[0] * wall_norm[0] + pm->velocity[1] * wall_norm[1];
				if (vn < 0.0f) {
					pm->velocity[0] -= wall_norm[0] * vn;
					pm->velocity[1] -= wall_norm[1] * vn;
				}
				pm->velocity[0] += wall_norm[0] * cfg->walljump_push;
				pm->velocity[1] += wall_norm[1] * cfg->walljump_push;
				pm->velocity[2] = cfg->walljump_z;
				if (out) {
					out->evt_mask |= UK_MOVEEVT_WALLJUMP;
				}
			} else if (s.state != UK_STATE_SLAM) {
				s.state = UK_STATE_JUMPBUF;
				s.timer = cfg->jump_buf_ticks;
			}
		}
	}

	/* 10. Acceleration, Friction & Gravity */
	if (!pulling_whiplash && s.state != UK_STATE_DASH && s.state != UK_STATE_SLAM) {
		if (s.state == UK_STATE_SLIDE && pm->onground != -1) {
			/* Gentle steering during Slide while preserving high slide speed; allow crouch-walk escape if stopped by a wall */
			float cur_h = UK_Len2D(pm->velocity);
			float min_slide = cfg->slide_speed;
			float crouch_spd = cfg->walk_speed * 0.55f;
			float stall_thresh = (crouch_spd + 1.0f < min_slide) ? (crouch_spd + 1.0f) : (min_slide * 0.5f);
			if (cur_h <= stall_thresh) {
				if (wishspeed > 0.0f) {
					UK_Accelerate2D(pm, wishdir, crouch_spd, cfg->ground_accel);
				} else {
					UK_ApplyFriction(pm, cfg->friction);
				}
			} else if (wishspeed > 0.0f) {
				float steer = 3.0f * pm->frametime;
				if (steer > 1.0f) steer = 1.0f;
				float nx = pm->velocity[0] / cur_h + wishdir[0] * steer;
				float ny = pm->velocity[1] / cur_h + wishdir[1] * steer;
				float nlen = sqrtf(nx * nx + ny * ny);
				if (nlen > 0.001f) {
					float keep = (cur_h > min_slide) ? cur_h : min_slide;
					pm->velocity[0] = (nx / nlen) * keep;
					pm->velocity[1] = (ny / nlen) * keep;
				}
			}
		} else if (pm->onground != -1) {
			UK_ApplyFriction(pm, cfg->friction);
			float max_spd = (pm->usehull == 1) ? (cfg->walk_speed * 0.55f) : cfg->walk_speed;
			float wish_spd = (wishspeed > 0.0f) ? max_spd : 0.0f;
			UK_Accelerate2D(pm, wishdir, wish_spd, cfg->ground_accel);
		} else {
			float wish_spd = (wishspeed > 0.0f) ? cfg->walk_speed : 0.0f;
			UK_AirAccelerate2D(pm, wishdir, wish_spd, cfg->air_wish_cap, cfg->air_accel);
		}
	}

	if (!skip_gravity && pm->onground == -1) {
		float ent_grav = (pm->gravity > 0.0f) ? pm->gravity : 1.0f;
		pm->velocity[2] -= cfg->gravity * ent_grav * pm->frametime;
		pm->flFallVelocity = (pm->velocity[2] < 0.0f) ? -pm->velocity[2] : 0.0f;
	}

	if (pm->onground != -1 && !jumped_this_tick && s.state != UK_STATE_DASH) {
		pm->velocity[2] = 0.0f;
		pm->flFallVelocity = 0.0f;
	}

	/* 11. Integrate Position & Collisions */
	UK_ClampVelocity(pm, cfg->max_velocity);
	if (pm->onground != -1) {
		UK_StepMove(pm);
	} else {
		UK_FlyMove(pm);
	}
	UK_ClampVelocity(pm, cfg->max_velocity);

	if (dash_expired_this_tick && s.state == UK_STATE_IDLE && !did_special_boost) {
		float h = UK_Len2D(pm->velocity);
		if (h > cfg->walk_speed && h > 0.001f) {
			float scale = cfg->walk_speed / h;
			pm->velocity[0] *= scale;
			pm->velocity[1] *= scale;
		}
	}

	/* 12. Re-categorize Ground & Handle Post-Move Transitions */
	UK_CategorizePosition(pm, &s);

	/* Slam landing on this tick */
	if (s.state == UK_STATE_SLAM && pm->onground != -1) {
		if (out) {
			out->evt_mask |= UK_MOVEEVT_SLAM_IMPACT;
			out->slam_impact_power = 1.0f + (float)s.timer / 16.0f;
		}
		pm->velocity[2] = 0.0f;
		pm->flFallVelocity = 0.0f;
		if (rising_jump) {
			s.state = UK_STATE_IDLE;
			s.timer = 0u;
			if (!holding_duck) {
				UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);
			} else {
				UK_EnterDuckHull(pm, UK_VIEW_OFS_DUCK);
			}
			pm->onground = -1;
			pm->flags &= ~FL_ONGROUND;
			pm->velocity[2] = cfg->slam_jump_speed;
			jumped_this_tick = true;
			if (out) {
				out->evt_mask |= UK_MOVEEVT_SLAM_STORAGE;
			}
		} else {
			s.state = UK_STATE_SLAM_GRACE;
			s.timer = cfg->slam_grace_ticks;
		}
	}

	/* Jump Buffer immediate firing on landing */
	if (pm->onground != -1 && s.state == UK_STATE_JUMPBUF) {
		s.state = UK_STATE_IDLE;
		s.timer = 0u;
		if (!holding_duck) {
			UK_TryExitDuckHull(pm, UK_VIEW_OFS_DUCK);
		} else {
			UK_EnterDuckHull(pm, UK_VIEW_OFS_DUCK);
		}
		pm->onground = -1;
		pm->flags &= ~FL_ONGROUND;
		pm->velocity[2] = cfg->jump_speed;
		jumped_this_tick = true;
		if (holding_slide) {
			float cur_h = UK_Len2D(pm->velocity);
			float hop_h = ((cur_h > cfg->slide_speed) ? cur_h : cfg->slide_speed) * 1.08f;
			if (hop_h > cfg->max_velocity) hop_h = cfg->max_velocity;
			if (cur_h > 0.001f) {
				pm->velocity[0] = (pm->velocity[0] / cur_h) * hop_h;
				pm->velocity[1] = (pm->velocity[1] / cur_h) * hop_h;
			} else {
				pm->velocity[0] = wishdir[0] * hop_h;
				pm->velocity[1] = wishdir[1] * hop_h;
			}
			if (out) {
				out->evt_mask |= UK_MOVEEVT_SLIDE_HOP;
			}
		}
	}

	/* Coyote Time activation when walking off a ledge without jumping */
	if (was_grounded && pm->onground == -1 && !jumped_this_tick && s.state == UK_STATE_IDLE && pm->velocity[2] <= 50.0f) {
		s.state = UK_STATE_COYOTE;
		s.timer = cfg->coyote_ticks;
	}

	/* Finalize state & output */
	pm->oldbuttons = (int)buttons;
	pm->fuser2 = 0.0f;
	UK_PackState(pm, s);

	if (out) {
		out->stamina_0_300 = (uint16_t)(UK_MAX_STAMINA - s.stamina_used);
		out->has_iframes = (s.state == UK_STATE_DASH);
		out->is_dashing = (s.state == UK_STATE_DASH);
		out->is_sliding = (s.state == UK_STATE_SLIDE);
		out->is_slamming = (s.state == UK_STATE_SLAM);
		out->is_slam_grace = (s.state == UK_STATE_SLAM_GRACE);
		out->is_whiplash_pulling = (s.state == UK_STATE_WHIPLASH);
		out->walljumps_used = (uint8_t)s.walljumps_used;
		out->state = (uint8_t)s.state;
	}

	return true;
}

#endif /* ULTRAKILL_PM_SHARED_H */
