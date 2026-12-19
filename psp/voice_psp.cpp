// voice_psp.cpp - who is talking, without VGUI (cl_dll/voice_status.cpp on the PC): a label
// with the player's name at the right edge, the icon above their head and the state for the
// scoreboard's VOICE column. No bans or own microphone here.

#include "hud.h"
#include "cl_util.h"
#include "cl_entity.h"
#include "const.h"
#include "entity_types.h"
#include "com_model.h"
#include "vgui_TeamFortressViewport.h"

#define MAX_HEAD_ICONS	8

static bool g_talking[MAX_PLAYERS + 1];
static bool g_spoken[MAX_PLAYERS + 1];
static HSPRITE g_headSprite;
static cl_entity_t g_headIcons[MAX_HEAD_ICONS];

void PSP_VoiceVidInit( void )
{
	memset( g_talking, 0, sizeof( g_talking ));
	memset( g_spoken, 0, sizeof( g_spoken ));
	g_headSprite = SPR_Load( "sprites/voiceicon.spr" );
}

// from the engine: a player starts or stops talking (-1 and -2: the own microphone)
void PSP_VoiceStatus( int entindex, bool talking )
{
	if( entindex < 1 || entindex > MAX_PLAYERS )
		return;

	g_talking[entindex] = talking;
	if( talking )
		g_spoken[entindex] = true;
}

int PSP_VoiceState( int entindex )
{
	if( g_talking[entindex] )
		return VOICE_TALKING;
	return g_spoken[entindex] ? VOICE_SILENT : VOICE_NEVER;
}

static void Speaker_Column( int x, int y, int h, const int *c )
{
	FillRGBA( x, y + ( 9 - h ) / 2, 1, h, c[0], c[1], c[2], 255 );
}

// a 12x9 speaker, with sound waves while talking
void PSP_DrawSpeaker( int x, int y, int state )
{
	static const int colors[3][3] = {{ 90, 90, 90 }, { 200, 200, 200 }, { 255, 170, 0 }};
	static const int shape[6] = { 3, 3, 3, 5, 7, 9 };
	const int *c = colors[state];

	for( int i = 0; i < 6; i++ )
		Speaker_Column( x + i, y, shape[i], c );

	if( state == VOICE_TALKING )
	{
		Speaker_Column( x + 8, y, 3, c );
		if( fmodf( gEngfuncs.GetClientTime(), 0.5f ) < 0.25f )
			Speaker_Column( x + 10, y, 7, c );
	}
}

void PSP_DrawVoiceLabels( void )
{
	if( gViewPort->IsScoreBoardVisible( ))
		return;

	const int border = 2, icon = 12;
	int y = ScreenHeight / 2;

	for( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		if( !g_talking[i] )
			continue;

		hud_player_info_t info;
		memset( &info, 0, sizeof( info ));
		gEngfuncs.pfnGetPlayerInfo( i, &info );
		if( !info.name || !info.name[0] )
			continue;

		int w = 0, h = 0;
		gEngfuncs.pfnDrawConsoleStringLen( info.name, &w, &h );

		int team = g_PlayerExtraInfo[i].teamnumber;
		if( team < 0 )
			team = 0;
		const int *c = iTeamColors[team % iNumberOfTeamColors];

		const int tall = V_max( h, 9 ) + border * 2;
		const int wide = w + icon + border * 4;
		const int x = ScreenWidth - wide - 4;

		gEngfuncs.pfnFillRGBABlend( x, y, wide, tall, c[0] / 2, c[1] / 2, c[2] / 2, 170 );
		gEngfuncs.pfnDrawSetTextColor( 1.0f, 1.0f, 1.0f );
		gEngfuncs.pfnDrawConsoleString( x + border, y + ( tall - h ) / 2, info.name );
		PSP_DrawSpeaker( x + wide - border - icon, y + ( tall - 9 ) / 2, VOICE_TALKING );

		y += tall + 2;
	}
}

void PSP_VoiceCreateEntities( void )
{
	cl_entity_t *local = gEngfuncs.GetLocalPlayer();
	int num = 0;

	if( !g_headSprite || !local )
		return;

	for( int i = 1; i <= MAX_PLAYERS && num < MAX_HEAD_ICONS; i++ )
	{
		if( !g_talking[i] )
			continue;

		cl_entity_t *pl = gEngfuncs.GetEntityByIndex( i );

		// not in the PVS, dead or spectating, or ourselves in first person
		if( !pl || pl->curstate.messagenum < local->curstate.messagenum || ( pl->curstate.effects & EF_NODRAW ))
			continue;
		if( pl == local && !gPlayerSim.cam_thirdperson )
			continue;

		cl_entity_t *ent = &g_headIcons[num];
		memset( ent, 0, sizeof( *ent ));
		ent->model = (struct model_s *)gEngfuncs.GetSpritePointer( g_headSprite );
		if( !ent->model )
			return;

		ent->curstate.rendermode = kRenderTransAdd;
		ent->curstate.renderamt = 255;
		ent->baseline.renderamt = 255;
		ent->curstate.renderfx = kRenderFxNoDissipation;
		ent->curstate.framerate = 1;
		ent->curstate.scale = 0.5f;
		VectorCopy( pl->origin, ent->origin );
		ent->origin[2] += 45;

		gEngfuncs.CL_CreateVisibleEntity( ET_NORMAL, ent );
		num++;
	}
}
