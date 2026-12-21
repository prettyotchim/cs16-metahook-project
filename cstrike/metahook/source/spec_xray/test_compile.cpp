#include <windows.h>
#include "plugins.h"

void CheckCvar()
{
    cvar_t *cam_thirdperson = gEngfuncs.pfnGetCvarPointer("cam_thirdperson");
    if (cam_thirdperson)
    {
        cam_thirdperson->value = 1.0f;
    }
}
