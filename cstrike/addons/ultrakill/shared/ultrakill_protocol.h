#ifndef ULTRAKILL_PROTOCOL_H
#define ULTRAKILL_PROTOCOL_H

#include <stdint.h>
#include <cmath>

#define UK_PROTOCOL_VERSION         1

/*
 * Safe usercmd_t::buttons bits (verified against ReGameDLL mp.dll & ReHLDS swds.dll):
 *   - IN_RUN (1<<12) is UNSAFE (actively read by mp.dll::PM_Move for +speed walk).
 *   - IN_ALT1 (1<<14), IN_CANCEL (1<<6), and IN_LEFT (1<<7) have 0 references in mp.dll PM_Move.
 */
#define UK_BTN_DASH                 (1 << 14)   /* IN_ALT1 */
#define UK_BTN_SLIDE                (1 << 6)    /* IN_CANCEL: ground = Slide, airborne = Slam */
#define UK_BTN_WHIPLASH_PULL        (1 << 7)    /* IN_LEFT: active Whiplash pull */

/*
 * Networked limits strictly inside cstrike/delta.lst caps:
 *   clientdata_t::velocity is DT_SIGNED|DT_FLOAT 16b scale 8.0 => [-4096.0, +4095.875]
 */
#define UK_MAX_NET_VELOCITY         3500.0f
#define UK_SV_MAXVELOCITY_ON        3800.0f
#define UK_SV_MAXVELOCITY_OFF       2000.0f
#define UK_SV_MAXSPEED_ON           2000.0f
#define UK_SV_MAXSPEED_OFF          320.0f

/* Stamina & timing constants */
#define UK_MAX_STAMINA              300u
#define UK_DASH_COST                100u
#define UK_MAX_DASH_CHARGES         3u
#define UK_TICK_MS                  12u
#define UK_MAX_WALLJUMPS            3u

/* Hull & eye height constants */
#define UK_VIEW_OFS_STAND           17.0f
#define UK_VIEW_OFS_DUCK            12.0f
#define UK_VIEW_OFS_SLIDE           4.0f

/* UserMsg names (registered on server by ultrakill_mm.dll, hooked on client by ultrakill.dll) */
#define UK_MSG_TOGGLE               "UKToggle"
#define UK_MSG_STATE                "UKState"
#define UK_MSG_WHIPLASH             "UKWhiplash"
#define UK_MSG_EVENT                "UKEvent"
#define UK_MSG_FX                   "UKFx"

/* UKState flags_bitmask (BYTE) */
enum UKStateFlags {
	UK_FLAG_SLIDING         = (1 << 0),
	UK_FLAG_SLAMMING        = (1 << 1),
	UK_FLAG_WHIPLASH        = (1 << 2),
	UK_FLAG_IFRAME          = (1 << 3),
	UK_FLAG_SLAM_GRACE      = (1 << 4),
	UK_FLAG_WALLJUMP_SHIFT  = 5,
	UK_FLAG_WALLJUMP_MASK   = (3 << 5),
	UK_FLAG_DASHING         = (1 << 7),
};

/* UKWhiplash mode (BYTE) */
enum UKWhiplashMode {
	UK_WHIP_NONE        = 0,
	UK_WHIP_PULL_SELF   = 1,
	UK_WHIP_PULL_ENEMY  = 2,
};

/* UKEvent event_type (BYTE) */
enum UKEventType {
	UK_EVT_NONE             = 0,
	UK_EVT_DASH             = 1,
	UK_EVT_DASH_JUMP        = 2,
	UK_EVT_SLIDE            = 3,
	UK_EVT_SLIDE_HOP        = 4,
	UK_EVT_SLAM             = 5,
	UK_EVT_SLAM_STORAGE     = 6,
	UK_EVT_WALLJUMP         = 7,
	UK_EVT_PARRY            = 8,
	UK_EVT_HITSTOP          = 9,
	UK_EVT_RICOSHOT         = 10,
	UK_EVT_ULTRARICOSHOT    = 11,
	UK_EVT_FISTFUL_OF_DOLLAR = 12,
	UK_EVT_PROJ_BOOST       = 13,
	UK_EVT_BLOOD_HEAL       = 14,
	UK_EVT_RAILCANNON       = 15,
	UK_EVT_ROCKET_AIRSHOT   = 16,
};

/* UKFx fx_type (BYTE) */
enum UKFxType {
	UK_FX_BEAM              = 1,
	UK_FX_SLAM_RING         = 2,
	UK_FX_PARRY_FLASH       = 3,
	UK_FX_COIN_GLINT        = 4,
	UK_FX_EXPLOSION_RING    = 5,
};

/* UKState active_uk_weapon (BYTE) */
enum UKWeaponId {
	UK_WPN_NONE             = 0,
	UK_WPN_MARKSMAN         = 1,
	UK_WPN_SHOTGUN          = 2,
	UK_WPN_RAILCANNON       = 3,
	UK_WPN_ROCKET           = 4,
	UK_WPN_FEEDBACKER       = 5,
};

/* UKState style_rank (BYTE) */
enum UKStyleRank {
	UK_STYLE_NONE           = 0,
	UK_STYLE_D              = 1,
	UK_STYLE_C              = 2,
	UK_STYLE_B              = 3,
	UK_STYLE_A              = 4,
	UK_STYLE_S              = 5,
	UK_STYLE_SS             = 6,
	UK_STYLE_SSS            = 7,
	UK_STYLE_ULTRAKILL      = 8,
};

/* Internal movement state machine (3 bits: 0..7) */
enum UKMoveState {
	UK_STATE_IDLE           = 0,
	UK_STATE_DASH           = 1,
	UK_STATE_SLIDE          = 2,
	UK_STATE_SLAM           = 3,
	UK_STATE_COYOTE         = 4,
	UK_STATE_JUMPBUF        = 5,
	UK_STATE_SLAM_GRACE     = 6,
	UK_STATE_WHIPLASH       = 7,
};

/*
 * 21-bit Mixed-Radix Prediction Packing across delta-replicated fields:
 *   fuser1: 9 bits (0..511)
 *   fuser3: 10 bits (0..1023)
 *   iuser4: 2 bits (0..3)
 * Total cardinality: 301 * 12 * 4 * 8 * 17 = 1,964,928 < 2^21 (2,097,152)
 */
#define UK_RADIX_TIMER          17u
#define UK_RADIX_STATE          8u
#define UK_RADIX_WALLJUMPS      4u
#define UK_RADIX_MS_ACCUM       12u
#define UK_RADIX_STAMINA_USED   301u
#define UK_PACKED_MAX           (UK_RADIX_STAMINA_USED * UK_RADIX_MS_ACCUM * UK_RADIX_WALLJUMPS * UK_RADIX_STATE * UK_RADIX_TIMER)

struct UKPackedMoveState {
	uint32_t stamina_used;   /* 0..300 (0 = full 300 stamina = 3 charges) */
	uint32_t ms_accum;       /* 0..11 ms remainder */
	uint32_t walljumps_used; /* 0..3 */
	uint32_t state;          /* 0..7 (UKMoveState) */
	uint32_t timer;          /* 0..16 ticks (in 12ms units) */
};

static inline uint32_t UK_EncodePacked21(const UKPackedMoveState &s) {
	uint32_t st = (s.stamina_used > 300u) ? 300u : s.stamina_used;
	uint32_t ms = (s.ms_accum >= UK_RADIX_MS_ACCUM) ? (UK_RADIX_MS_ACCUM - 1u) : s.ms_accum;
	uint32_t wj = (s.walljumps_used >= UK_RADIX_WALLJUMPS) ? (UK_RADIX_WALLJUMPS - 1u) : s.walljumps_used;
	uint32_t sm = (s.state >= UK_RADIX_STATE) ? (UK_RADIX_STATE - 1u) : s.state;
	uint32_t tm = (s.timer >= UK_RADIX_TIMER) ? (UK_RADIX_TIMER - 1u) : s.timer;

	uint32_t v = st;
	v = v * UK_RADIX_MS_ACCUM + ms;
	v = v * UK_RADIX_WALLJUMPS + wj;
	v = v * UK_RADIX_STATE + sm;
	v = v * UK_RADIX_TIMER + tm;
	return v;
}

static inline UKPackedMoveState UK_DecodePacked21(uint32_t v) {
	UKPackedMoveState s;
	if (v >= UK_PACKED_MAX) {
		s.stamina_used = 0u;
		s.ms_accum = 0u;
		s.walljumps_used = 0u;
		s.state = UK_STATE_IDLE;
		s.timer = 0u;
		return s;
	}
	s.timer = v % UK_RADIX_TIMER;
	v /= UK_RADIX_TIMER;
	s.state = v % UK_RADIX_STATE;
	v /= UK_RADIX_STATE;
	s.walljumps_used = v % UK_RADIX_WALLJUMPS;
	v /= UK_RADIX_WALLJUMPS;
	s.ms_accum = v % UK_RADIX_MS_ACCUM;
	v /= UK_RADIX_MS_ACCUM;
	s.stamina_used = v;
	return s;
}

static inline void UK_SplitPacked21(uint32_t packed, float *out_fuser1, float *out_fuser3, int *out_iuser4) {
	packed &= 0x1FFFFFu;
	*out_fuser1 = (float)(packed & 0x1FFu);
	*out_fuser3 = (float)((packed >> 9) & 0x3FFu);
	*out_iuser4 = (int)((packed >> 19) & 0x3u);
}

static inline uint32_t UK_JoinPacked21(float fuser1, float fuser3, int iuser4) {
	if (!std::isfinite(fuser1) || !std::isfinite(fuser3)) {
		return 0u;
	}
	float r0 = fuser1 + 0.5f;
	float r1 = fuser3 + 0.5f;
	int b0 = (r0 <= 0.0f) ? 0 : ((r0 >= 511.0f) ? 511 : (int)r0);
	int b1 = (r1 <= 0.0f) ? 0 : ((r1 >= 1023.0f) ? 1023 : (int)r1);
	int b2 = iuser4;
	if (b2 < 0) b2 = 0; else if (b2 > 3) b2 = 3;
	return (uint32_t)b0 | ((uint32_t)b1 << 9) | ((uint32_t)b2 << 19);
}

/*
 * Non-networked Server entvars_t Bridge (pev->fuser4, 23-bit exact unsigned int in IEEE-754 float):
 *   Bit  0:     UK_SRV_IFRAME
 *   Bit  1:     UK_SRV_SLIDING
 *   Bit  2:     UK_SRV_SLAMMING
 *   Bit  3:     UK_SRV_WHIPLASH_PULLING
 *   Bits 4..7:  slam_impact_seq (0..15)
 *   Bits 8..11: slam_storage_seq (0..15)
 *   Bits 12..13: walljumps_used (0..3)
 *   Bits 14..22: stamina_0_300 (0..300)
 */
#define UK_SRV_IFRAME               (1u << 0)
#define UK_SRV_SLIDING              (1u << 1)
#define UK_SRV_SLAMMING             (1u << 2)
#define UK_SRV_WHIPLASH_PULLING    (1u << 3)

static inline float UK_PackServerFuser4(
	bool iframe,
	bool sliding,
	bool slamming,
	bool whiplash_pulling,
	uint8_t slam_impact_seq,
	uint8_t slam_storage_seq,
	uint8_t walljumps_used,
	uint16_t stamina_0_300)
{
	uint32_t bits = 0u;
	if (iframe) bits |= UK_SRV_IFRAME;
	if (sliding) bits |= UK_SRV_SLIDING;
	if (slamming) bits |= UK_SRV_SLAMMING;
	if (whiplash_pulling) bits |= UK_SRV_WHIPLASH_PULLING;
	bits |= ((uint32_t)(slam_impact_seq & 0xFu) << 4);
	bits |= ((uint32_t)(slam_storage_seq & 0xFu) << 8);
	bits |= ((uint32_t)(walljumps_used & 0x3u) << 12);
	if (stamina_0_300 > 300u) stamina_0_300 = 300u;
	bits |= ((uint32_t)(stamina_0_300 & 0x1FFu) << 14);
	return (float)bits;
}

#endif /* ULTRAKILL_PROTOCOL_H */
