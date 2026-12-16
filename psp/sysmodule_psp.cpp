// sysmodule_psp.cpp - no particleman module on the PSP (public/interface.cpp loads it
// on the PC): CL_LoadParticleMan finds none and the client runs without it

#include <stddef.h>
#include "../public/interface_hlsdk.h"

CSysModule *Sys_LoadModule( const char *pModuleName ) { return NULL; }
void Sys_UnloadModule( CSysModule *pModule ) {}
CreateInterfaceFn Sys_GetFactory( CSysModule *pModule ) { return NULL; }
