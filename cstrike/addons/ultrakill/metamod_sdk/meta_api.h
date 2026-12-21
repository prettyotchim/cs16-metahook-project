#ifndef MM_META_API_H
#define MM_META_API_H

#include <stdarg.h>
#include "plinfo.h"
#include "mutil.h"
#include "dllapi.h"
#include "engine_api.h"

#define META_INTERFACE_VERSION "5:13"

typedef enum {
	MRES_UNSET = 0,
	MRES_IGNORED,
	MRES_HANDLED,
	MRES_OVERRIDE,
	MRES_SUPERCEDE,
} META_RES;

typedef struct meta_globals_s {
	META_RES mres;
	META_RES prev_mres;
	META_RES status;
	void *orig_ret;
	void *override_ret;
} meta_globals_t;

typedef struct {
	GETENTITYAPI_FN         pfnGetEntityAPI;
	GETENTITYAPI_FN         pfnGetEntityAPI_Post;
	GETENTITYAPI2_FN        pfnGetEntityAPI2;
	GETENTITYAPI2_FN        pfnGetEntityAPI2_Post;
	GETNEWDLLFUNCTIONS_FN   pfnGetNewDLLFunctions;
	GETNEWDLLFUNCTIONS_FN   pfnGetNewDLLFunctions_Post;
	GET_ENGINE_FUNCTIONS_FN pfnGetEngineFunctions;
	GET_ENGINE_FUNCTIONS_FN pfnGetEngineFunctions_Post;
} META_FUNCTIONS;

typedef struct {
	DLL_FUNCTIONS *dllapi_table;
	NEW_DLL_FUNCTIONS *newapi_table;
} gamedll_funcs_t;

extern meta_globals_t *gpMetaGlobals;
extern gamedll_funcs_t *gpGamedllFuncs;
extern mutil_funcs_t *gpMetaUtilFuncs;

#define SET_META_RESULT(result) \
	do { gpMetaGlobals->mres = (result); } while (0)

#define RETURN_META(result) \
	do { gpMetaGlobals->mres = (result); return; } while (0)

#define RETURN_META_VALUE(result, value) \
	do { gpMetaGlobals->mres = (result); return (value); } while (0)

#define META_RESULT_STATUS          (gpMetaGlobals->status)
#define META_RESULT_PREVIOUS        (gpMetaGlobals->prev_mres)
#define META_RESULT_ORIG_RET(type)  (*(type *)(gpMetaGlobals->orig_ret))
#define META_RESULT_OVERRIDE_RET(type) (*(type *)(gpMetaGlobals->override_ret))

#ifdef __cplusplus
extern "C" {
#endif

void Meta_Init(void);
int  Meta_Query(const char *interfaceVersion, plugin_info_t **pPlugInfo, mutil_funcs_t *pMetaUtilFuncs);
int  Meta_Attach(PLUG_LOADTIME now, META_FUNCTIONS *pFunctionTable, meta_globals_t *pMGlobals, gamedll_funcs_t *pGamedllFuncs);
int  Meta_Detach(PLUG_LOADTIME now, PL_UNLOAD_REASON reason);

#ifdef __cplusplus
}
#endif

#endif /* MM_META_API_H */
