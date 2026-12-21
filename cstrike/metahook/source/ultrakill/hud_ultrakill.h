#ifndef HUD_ULTRAKILL_H
#define HUD_ULTRAKILL_H

#include <stdint.h>
#include "ultrakill_protocol.h"
#include "ultrakill_pm_shared.h"

#define UK_STYLE_FEED_MAX 5

struct UKStyleFeedEntry {
	char label[32];
	float expireTime;
	uint8_t evtType;
};

struct UKClientState {
	bool enabled;
	bool explicitlyDisabled;
	bool hasReceivedToggle;

	/* Server-replicated HUD & ability state (UKState) */
	uint16_t serverStamina;
	uint8_t flagsMask;
	int16_t railCdX10;
	int16_t whipCdX10;
	uint8_t styleRank;
	int16_t stylePts;
	uint8_t activeWeapon;

	/* Whiplash state (UKWhiplash + local cancellation) */
	bool whipActive;
	uint8_t whipMode;
	int whipTargetEnt;
	float whipTarget[3];
	bool sawServerWhipPull;

	/* Client prediction cache */
	bool hasPredData;
	UKMoveOutput lastPredOut;
	float predVelocity[3];
	float predOrigin[3];
	float cachedClientVel[3];
	float cachedClientViewOfsZ;
	int cachedClientFlags;
	int cachedClientDeadflag;
	bool hasCachedPostRun;

	/* Camera & visual smoothing */
	float smoothFovDelta;
	float smoothRoll;
	float smoothViewOfsZ;
	float hitstopEndTime;
	float parryFlashEndTime;
	bool localDead;

	/* Cached final camera basis for 3D FX (e.g. Whiplash hand anchor) */
	bool camValid;
	float camOrg[3];
	float camFwd[3];
	float camRight[3];
	float camUp[3];

	/* Input & latched hold flags */
	bool keyDash;
	bool dashQueued;
	bool keySlide;
	bool keySlam;
	bool slamQueued;
	bool keyWhiplash;
	uint16_t prevButtons;
	float lastSideMove;
	float lastForwardMove;

	/* Style feed */
	UKStyleFeedEntry feed[UK_STYLE_FEED_MAX];
	int feedCount;

	/* Predicted runfuncs edge tracking */
	bool hasPlayedPredSound;
	uint32_t lastPredSoundTimeMs;
};

extern cl_exportfuncs_t gExportfuncs;
extern cl_enginefunc_t gEngfuncs;
extern mh_interface_t *g_pInterface;
extern metahook_api_t *g_pMetaHookAPI;
extern mh_enginesave_t *g_pMetaSave;

bool UK_IsEnabled(void);
const UKClientState *UK_GetClientState(void);

void UK_HudInit(void);
void UK_HudVidInit(void);
void UK_HudShutdown(void);
void UK_HudReset(void);
void UK_HudFrame(double time);
int UK_HudRedraw(float time, int intermission);
int UK_HudUpdateClientData(struct client_data_s *cdata, float flTime);
void UK_HudPlayerMoveInit(struct playermove_s *ppmove);
bool UK_HudPlayerMove(struct playermove_s *ppmove, qboolean server);
void UK_HudTxferPredictionData(struct clientdata_s *pcd, const struct clientdata_s *ppcd);
void UK_HudPostRunCmd(struct local_state_s *from, struct local_state_s *to, struct usercmd_s *cmd, int runfuncs, double time, unsigned int random_seed);
void UK_HudCreateMove(float frametime, struct usercmd_s *cmd, int active);
void UK_HudCalcRefdef(struct ref_params_s *pparams);

#endif /* HUD_ULTRAKILL_H */
