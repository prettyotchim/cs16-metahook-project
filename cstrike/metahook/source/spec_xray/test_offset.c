#include <stdio.h>
#include <stddef.h>
#include <windows.h>
#include "C:\MetaHookSDK\include\HLSDK\common\cl_entity.h"

int main() {
    printf("curstate offset: 0x%x\n", (int)offsetof(cl_entity_t, curstate));
    printf("curstate.rendermode offset: 0x%x\n", (int)offsetof(cl_entity_t, curstate.rendermode));
    printf("curstate.renderamt offset: 0x%x\n", (int)offsetof(cl_entity_t, curstate.renderamt));
    printf("curstate.renderfx offset: 0x%x\n", (int)offsetof(cl_entity_t, curstate.renderfx));
    printf("model offset: 0x%x\n", (int)offsetof(cl_entity_t, model));
    printf("sizeof(cl_entity_t): 0x%x\n", (int)sizeof(cl_entity_t));
    return 0;
}
