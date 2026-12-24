#pragma once

#include <stdint.h>
#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <cl_entity.h>

extern cvar_t *spec_xray;
extern cvar_t *spec_xray_box;
extern cvar_t *spec_xray_box_style;
extern cvar_t *spec_xray_corner_len;
extern cvar_t *spec_xray_thickness;
extern cvar_t *spec_xray_fill;
extern cvar_t *spec_xray_name;
extern cvar_t *spec_xray_health;
extern cvar_t *spec_xray_health_num;
extern cvar_t *spec_xray_avatar;
extern cvar_t *spec_xray_distance;
extern cvar_t *spec_xray_snaplines;
extern cvar_t *spec_xray_head;
extern cvar_t *spec_xray_head_custom_color;
extern cvar_t *spec_xray_head_color;
extern cvar_t *spec_xray_sight_line;
extern cvar_t *spec_xray_skeleton;
extern cvar_t *spec_xray_skeleton_thick;
extern cvar_t *spec_xray_skeleton_alpha;
extern cvar_t *spec_xray_common_color;
extern cvar_t *spec_xray_color;
extern cvar_t *spec_xray_key;
extern cvar_t *spec_xray_t_color;
extern cvar_t *spec_xray_ct_color;
extern cvar_t *spec_xray_alpha;
extern cvar_t *spec_xray_fade_dist;
extern cvar_t *spec_xray_badge_style;
extern cvar_t *spec_xray_unblock_pvs;
extern cvar_t *spec_xray_humans_only;
extern cvar_t *spec_xray_hp_fill_alpha;
extern cvar_t *spec_xray_rays;
extern cvar_t *spec_xray_team_rays;
extern cvar_t *spec_xray_rays_human_pink;
extern cvar_t *spec_xray_glow;
extern cvar_t *spec_xray_glow_vis_only;
extern cvar_t *spec_xray_glow_style;
extern cvar_t *spec_xray_glow_power;
extern cvar_t *spec_xray_glow_color;
extern cvar_t *spec_xray_glow_team_col;
extern cvar_t *spec_xray_glow_team;
extern cvar_t *spec_xray_glow_wall;
extern cvar_t *spec_xray_cull_hidden;
extern cvar_t *spec_xray_perf;

// Escalation Round-Start Spawn WH Box CVars
extern cvar_t *esca_spawn_box;
extern cvar_t *esca_spawn_box_dur;

// Third-Person Mode CVars
extern cvar_t *spec_tp;
extern cvar_t *spec_tp_dist;
extern cvar_t *spec_tp_right;
extern cvar_t *spec_tp_up;
extern cvar_t *spec_tp_shoulder;
extern cvar_t *spec_tp_aim_converge;
extern cvar_t *spec_tp_collision;
extern cvar_t *spec_tp_smooth;
extern cvar_t *spec_tp_smooth_speed;
extern cvar_t *spec_tp_auto_scope;
extern cvar_t *spec_tp_model_alpha;
extern cvar_t *spec_tp_close_fade;
extern cvar_t *spec_tp_pitch_anim;
extern cvar_t *spec_tp_laser;
extern cvar_t *spec_tp_laser_color;
extern cvar_t *spec_tp_key;
extern cvar_t *spec_tp_key_mods;
extern cvar_t *spec_tp_swap_key;
extern cvar_t *spec_tp_swap_key_mods;

#define BOX_STYLE_3D          0 // 3D Parallellepiped (Куб / Параллелепипед)
#define BOX_STYLE_2D_CORNERS  1 // 2D CS2 Уголки
#define BOX_STYLE_2D_RECT     2 // 2D Полная рамка
#define BOX_STYLE_2D_GLOW     3 // 2D Неоновые уголки с Glow

#define GLOW_STYLE_SHELL      0 // 3D Wireframe Model Shell (Edge Outline)
#define GLOW_STYLE_BODY       1 // 3D Model Silhouette (Chams / Body Aura)
#define GLOW_STYLE_FULL       2 // Full 3D Model Glow (Body Fill + Outline Shell)

void SpecXRay_Init(void);
void SpecXRay_VidInit(void);
void SpecXRay_Redraw(float time, int intermission);
void SpecXRay_EndFrame(void);
void SpecXRay_UpdateClientData(struct client_data_s *cdata, float flTime);
void SpecXRay_TxferPredictionData(struct clientdata_s *pcd);
void SpecXRay_Reset(void);
int  SpecXRay_KeyEvent(int down, int keynum, const char *pszCurrentBinding);
void SpecXRay_Shutdown(void);
void SpecXRay_DirectorMessage(int iSize, void *pbuf);
void SpecXRay_CapturePlayerBones(int playerIndex, struct cl_entity_s *pEnt, void *pStudioHdr);
void SpecXRay_ShowToast(const char* msg);

// DM Kill-Pulse WH, VIP Bounty & Retake 3D C4 marker state queries
bool  SpecXRay_IsKillPulseActive(void);
float SpecXRay_GetKillPulseAlphaFactor(void);
bool  SpecXRay_IsBountyActive(void);
int   SpecXRay_GetBountyTarget(void);
bool  SpecXRay_IsBountyTarget(int playerIndex);
bool  SpecXRay_IsEscaBoxActive(void);
bool  SpecXRay_IsEscaBoxTarget(int playerIndex);
float SpecXRay_GetEscaBoxAlphaFactor(void);
bool  SpecXRay_IsRetakeC4Active(void);
bool  SpecXRay_IsPlayerAliveAndFresh(int playerIndex, struct cl_entity_s *pEnt, bool bRequireCurrentSnapshot);

// User cmd, camera & movement control
void SpecXRay_IN_MouseEvent(int mstate);
void SpecXRay_IN_Accumulate(void);
void SpecXRay_CL_CreateMove(float frametime, struct usercmd_s *cmd, int active);
void SpecXRay_V_CalcRefdef(struct ref_params_s *pparams);

void SpecXRay_GetCameraOrigin(float outPos[3]);
void SpecXRay_GetCameraForward(float outFwd[3]);

bool SpecXRay_IsSpectator(void);
bool SpecXRay_IsEndScreenActive(void);
bool SpecXRay_IsActive(void);
bool SpecXRay_IsThirdPersonActive(void);
int  SpecXRay_GetThirdPersonModelAlpha(void);
void SpecXRay_GetThirdPersonAimAngles(float outAngles[3]);
void SpecXRay_ToggleThirdPerson(void);
void SpecXRay_SwapShoulder(void);

enum SpecXRayPlayerRenderMode
{
	SPEC_RENDER_SKIP_ALL = 0,     // Occluded behind wall and X-Ray OFF or beyond fade distance -> skip StudioDrawPlayer completely
	SPEC_RENDER_BONES_ONLY = 1,   // Occluded behind wall and X-Ray ON -> run StudioSetupBones, capture bones, skip StudioDrawPoints
	SPEC_RENDER_FULL_VISIBLE = 2  // Visible in line-of-sight -> full model render + capture bones if X-Ray ON
};

int  SpecXRay_EvaluatePlayerRenderMode(int playerIndex, struct entity_state_s *pplayer, struct cl_entity_s *pEnt);
bool SpecXRay_ShouldCaptureBonesForPlayer(int playerIndex, struct cl_entity_s *pEnt);
void SpecXRay_CaptureViewProjMatrix(void);
bool SpecXRay_IsPerfOverlayActive(void);
void SpecXRay_PerfAddStudioTime(double ms, int renderMode, const char *modelName = NULL);
void SpecXRay_PerfSetHudTime(double ms);
void SpecXRay_PerfSetHookReady(bool ready);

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

void SpecXRay_ResolveModelBones(void* pStudioHdr, PlayerBoneMapping& map);

bool SpecXRay_IsPlayerEnemy(int playerIndex);
bool SpecXRay_IsPlayerBot(int playerIndex);
unsigned int SpecXRay_GetPlayerAvatar(int playerIndex, bool* pIsBot = NULL);
bool SpecXRay_IsPlayerVisible(int playerIndex, struct cl_entity_s *pEnt = NULL, float *pViewPos = NULL);
void SpecXRay_GetPlayerGlowColor(int playerIndex, int &r, int &g, int &b);
bool SpecXRay_ShouldGlowPlayer(int playerIndex, struct cl_entity_s *pEnt = NULL);
bool SpecXRay_ShouldGlowPlayerModel(int playerIndex, struct cl_entity_s *pEnt = NULL);
void SpecXRay_DrawPlayerModelGlow(int playerIndex, int flags, struct entity_state_s *pplayer);

static inline bool SpecXRay_IsValidUserPtr(const void *ptr)
{
	uintptr_t addr = (uintptr_t)ptr;
	return (addr >= 0x10000u && addr < 0xFFF00000u);
}

static inline struct cl_entity_s* SafeGetLocalPlayer(void)
{
	if (!gEngfuncs.GetLocalPlayer)
		return NULL;
	struct cl_entity_s *pLocal = gEngfuncs.GetLocalPlayer();
	if (!SpecXRay_IsValidUserPtr(pLocal))
		return NULL;
	if (pLocal->index < 1 || pLocal->index > 32)
		return NULL;
	return pLocal;
}

#ifdef __cplusplus
struct ImDrawList;
struct ImFont;
void SpecXRay_RenderInGameHUD(ImDrawList* drawList, int screenW, int screenH, float scale, ImFont* pFontSmall, ImFont* pFontBoldSmall);
void SpecXRay_RenderPerfOverlay(ImDrawList* drawList, int screenW, int screenH, float scale, ImFont* pFontSmall);
void SpecXRay_DrawEnemyGlow_Aura(ImDrawList* drawList, int playerIndex, struct cl_entity_s *pEnt, const float entOrigin[3], const float camPos[3], const float camFwd[3], float screenW, float screenH, float scale, int r, int g, int b, int curAlpha, float boxX, float boxY, float boxW, float boxH);
#endif

