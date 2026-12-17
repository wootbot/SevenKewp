/*
client_psp.c - SevenKewp client module startup (from hlsdk-portable psp-hl)
Copyright (C) 2022 Sergey Galushko

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/
#include <pspkernel.h>
#include <stdio.h>
#include "pspexp.h"

PSP_MODULE_INFO( "sevenkewp_client", 0, 1, 1 );
PSP_HEAP_SIZE_KB( 192 ); // peak use ~90 KB in game (HUD lists, entity name strings)
PSP_NO_CREATE_MAIN_THREAD();

void __do_global_dtors( void );
void __do_global_ctors( void );

extern void __libcglue_init( int argc, char *argv[] );
extern void __libcglue_deinit( void );

// GCC 9+ emits C++ static constructors into .init_array instead of .ctors
typedef void (*init_func_t)( void );
extern init_func_t __init_array_start[] __attribute__(( weak ));
extern init_func_t __init_array_end[] __attribute__(( weak ));
extern init_func_t __fini_array_start[] __attribute__(( weak ));
extern init_func_t __fini_array_end[] __attribute__(( weak ));

/*
Memory for what only a SevenKewp server uses (custom weapons, their events, entity names,
sprite effects) comes from the kernel when the server sends it, from the top of user
memory, and goes back when the engine disconnects (HUD_PSPReleaseMemory): a local game's
server library loads into the same memory and needs ~1.4 MB in one block.
*/
void *PSP_KernelAlloc( unsigned int size, int *uid )
{
	SceUID id = sceKernelAllocPartitionMemory( PSP_MEMORY_PARTITION_USER, "cl_server", PSP_SMEM_High, size, NULL );

	if( id < 0 )
	{
		*uid = -1;
		return NULL;
	}
	*uid = id;
	return sceKernelGetBlockHeadAddr( id );
}

void PSP_KernelFree( int uid )
{
	if( uid >= 0 )
		sceKernelFreePartitionMemory( uid );
}

void PSP_ReleaseServerMemory( void ); // hl_weapons.cpp

// called by the engine on disconnect
void HUD_PSPReleaseMemory( void )
{
	PSP_ReleaseServerMemory();
}

// normally provided by crt0_prx, which isn't linked into this module
void _exit( int status )
{
	sceKernelExitGame();
	while( 1 );
}

PSPEXPORTFUNWD( Initialize );
PSPEXPORTFUNWD( HUD_VidInit );
PSPEXPORTFUNWD( HUD_Init );
PSPEXPORTFUNWD( HUD_Shutdown );
PSPEXPORTFUNWD( HUD_Redraw );
PSPEXPORTFUNWD( HUD_UpdateClientData );
PSPEXPORTFUNWD( HUD_Reset );
PSPEXPORTFUNWD( HUD_PlayerMove );
PSPEXPORTFUNWD( HUD_PlayerMoveInit );
PSPEXPORTFUNWD( HUD_PlayerMoveTexture );
PSPEXPORTFUNWD( HUD_ConnectionlessPacket );
PSPEXPORTFUNWD( HUD_GetHullBounds );
PSPEXPORTFUNWD( HUD_Frame );
PSPEXPORTFUNWD( HUD_PostRunCmd );
PSPEXPORTFUNWD( HUD_Key_Event );
PSPEXPORTFUNWD( HUD_AddEntity );
PSPEXPORTFUNWD( HUD_CreateEntities );
PSPEXPORTFUNWD( HUD_StudioEvent );
PSPEXPORTFUNWD( HUD_TxferLocalOverrides );
PSPEXPORTFUNWD( HUD_ProcessPlayerState );
PSPEXPORTFUNWD( HUD_TxferPredictionData );
PSPEXPORTFUNWD( HUD_TempEntUpdate );
PSPEXPORTFUNWD( HUD_DrawNormalTriangles );
PSPEXPORTFUNWD( HUD_DrawTransparentTriangles );
PSPEXPORTFUNWD( HUD_GetUserEntity );
PSPEXPORTFUNWD( Demo_ReadBuffer );
PSPEXPORTFUNWD( CAM_Think );
PSPEXPORTFUNWD( CL_IsThirdPerson );
PSPEXPORTFUNWD( CL_CameraOffset );
PSPEXPORTFUNWD( CL_CreateMove );
PSPEXPORTFUNWD( IN_ActivateMouse );
PSPEXPORTFUNWD( IN_DeactivateMouse );
PSPEXPORTFUNWD( IN_MouseEvent );
PSPEXPORTFUNWD( IN_Accumulate );
PSPEXPORTFUNWD( IN_ClearStates );
PSPEXPORTFUNWD( V_CalcRefdef );
PSPEXPORTFUNWD( KB_Find );
PSPEXPORTFUNWD( HUD_GetStudioModelInterface );
PSPEXPORTFUNWD( HUD_DirectorMessage );
PSPEXPORTFUNWD( HUD_VoiceStatus );
PSPEXPORTFUNWD( IN_ClientMoveEvent );
PSPEXPORTFUNWD( IN_ClientLookEvent );
PSPEXPORTFUNWD( HUD_ChatInputPosition );
PSPEXPORTFUNWD( HUD_PSPReleaseMemory );

extern pspexport_t __PSPEXP_end__[1];

int module_start( SceSize arglen, void *argp )
{
	void	**expptr;
	char	*rootdir;
	char	*libc_argv[2];

	expptr = (void**)((unsigned int*)argp)[0];
	rootdir = ( arglen > 4 ) ? (char*)((unsigned int*)argp)[1] : NULL;

	*expptr = PSP_ExportGetPtr();

	// --gc-sections keeps only what is referenced: this keeps the export table
	// (this file's .pspexp entries and the end marker in expend.o)
	__asm__ volatile( "" :: "r"( &__PSPEXP_Initialize ), "r"( __PSPEXP_end__ ));

	libc_argv[0] = rootdir;
	libc_argv[1] = NULL;

	__libcglue_init( 1, libc_argv );
	__do_global_ctors();
	for( init_func_t *f = __init_array_start; f && f < __init_array_end; f++ )
		( *f )();

	return 0;
}

int module_stop( SceSize arglen, void *argp )
{
	for( init_func_t *f = __fini_array_end; __fini_array_start && f > __fini_array_start; )
		( *--f )();
	__do_global_dtors();
	__libcglue_deinit();

	return 0;
}
