#ifndef MM_ENGINE_API_H
#define MM_ENGINE_API_H

#ifndef ENGINE_INTERFACE_VERSION
#define ENGINE_INTERFACE_VERSION 138
#endif

typedef int (*GET_ENGINE_FUNCTIONS_FN)(enginefuncs_t *pengfuncsFromEngine, int *interfaceVersion);

#ifdef __cplusplus
extern "C" {
#endif

int GetEngineFunctions(enginefuncs_t *pengfuncsFromEngine, int *interfaceVersion);
int GetEngineFunctions_Post(enginefuncs_t *pengfuncsFromEngine, int *interfaceVersion);

#ifdef __cplusplus
}
#endif

#endif /* MM_ENGINE_API_H */
