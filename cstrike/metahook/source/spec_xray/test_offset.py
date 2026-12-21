import subprocess

code = r'''#include <stdio.h>
#include <stddef.h>
#include <windows.h>
#include <metahook.h>
#include <cl_entity.h>

int main() {
    printf("curstate offset: 0x%x\n", (int)offsetof(cl_entity_t, curstate));
    printf("curstate.rendermode offset: 0x%x\n", (int)offsetof(cl_entity_t, curstate.rendermode));
    printf("curstate.renderamt offset: 0x%x\n", (int)offsetof(cl_entity_t, curstate.renderamt));
    printf("curstate.renderfx offset: 0x%x\n", (int)offsetof(cl_entity_t, curstate.renderfx));
    printf("model offset: 0x%x\n", (int)offsetof(cl_entity_t, model));
    printf("sizeof(cl_entity_t): 0x%x\n", (int)sizeof(cl_entity_t));
    return 0;
}
'''
with open('test_offset.cpp', 'w') as f:
    f.write(code)

subprocess.run([
    r'C:\w64devkit\w64devkit\bin\g++.exe', '-m32',
    '-I', r'C:\MetaHookSDK\include',
    '-I', r'C:\MetaHookSDK\include\HLSDK\common',
    '-I', r'C:\MetaHookSDK\include\HLSDK\pm_shared',
    '-I', r'C:\MetaHookSDK\include\HLSDK\engine',
    'test_offset.cpp', '-o', 'test_offset.exe'
], check=True)
res = subprocess.run(['test_offset.exe'], capture_output=True, text=True)
print(res.stdout)
