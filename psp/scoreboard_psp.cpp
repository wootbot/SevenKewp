/***
*
*	Copyright (c) 1999, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
//
// scoreboard_psp.cpp - the HUD scoreboard of hlsdk-portable (psp-hl), in place of the VGUI one
//
// implementation of CHudScoreboard class
//

#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "triangleapi.h"

#include <string.h>
#include <stdio.h>

cvar_t *cl_scoreboard_bg;
cvar_t *cl_showpacketloss;


#if USE_VGUI
#include "vgui_TeamFortressViewport.h"
#endif

DECLARE_COMMAND( m_Scoreboard, ShowScores )
DECLARE_COMMAND( m_Scoreboard, HideScores )

#if 0 // SevenKewp: hud.cpp hooks these, the PSP viewport (vgui_psp.cpp) passes them on
DECLARE_MESSAGE( m_Scoreboard, ScoreInfo )
DECLARE_MESSAGE( m_Scoreboard, TeamInfo )
DECLARE_MESSAGE( m_Scoreboard, TeamScore )
#endif

int CHudScoreboard::Init( void )
{
	gHUD.AddHudElem( this );

	// Hook messages & commands here
	// HOOK_COMMAND( "+showscores", ShowScores );
	// HOOK_COMMAND( "-showscores", HideScores );

#if 0 // SevenKewp: hud.cpp hooks these, the PSP viewport (vgui_psp.cpp) passes them on
	HOOK_MESSAGE( ScoreInfo );
	HOOK_MESSAGE( TeamScore );
	HOOK_MESSAGE( TeamInfo );
#endif

	InitHUDData();

	cl_scoreboard_bg = CVAR_CREATE( "cl_scoreboard_bg", "1", FCVAR_ARCHIVE );
	cl_showpacketloss = CVAR_CREATE( "cl_showpacketloss", "0", FCVAR_ARCHIVE );

	return 1;
}

int CHudScoreboard::VidInit( void )
{
	// Load sprites here
	return 1;
}

void CHudScoreboard::InitHUDData( void )
{
	memset( g_PlayerExtraInfo, 0, sizeof g_PlayerExtraInfo );
	m_iLastKilledBy = 0;
	m_fLastKillTime = 0;
	m_iPlayerNum = 0;
	m_iNumTeams = 0;
	memset( g_TeamInfo, 0, sizeof g_TeamInfo );

	m_iFlags &= ~HUD_ACTIVE;  // starts out inactive

	m_iFlags |= HUD_INTERMISSION; // is always drawn during an intermission
}

/* The scoreboard, laid out like the VGUI one of the PC game: a dark panel with the
server name, SCORE / DEATHS / LATENCY columns on the right and a row per player in
the team colour (HL orange without teams), the own row highlighted, the killer's
row in fading red. In teamplay, a header row per team with its totals.
It isn't drawn when dead, only while +showscores is held and during intermissions.
The text is in the smallest console font (font0), not the big HUD font.
*/

static const int sb_teamcolors[5][3] =
{
	{ 255, 170, 0 },	// HL orange (default)
	{ 125, 165, 210 },	// Blue
	{ 200, 90, 70 },	// Red
	{ 225, 205, 45 },	// Yellow
	{ 145, 215, 140 },	// Green
};

#define SB_TEAMCOLOR( n )	sb_teamcolors[( n ) % 5]
#define SB_BORDER	6

// the panel and its columns, set up each frame by Draw
static int sb_x0, sb_x1, sb_y1;
static int sb_ytop; // the rows are drawn between sb_ytop and sb_y1
static int sb_score_x, sb_deaths_x, sb_latency_x; // right edges
static int sb_name_max;

// the text: the engine draws console strings in the font con_fontsize selects,
// set to the smallest one (0) while the scoreboard is drawn
static cvar_t *sb_fontsize;
static float sb_fontsave;
static int sb_charh;

static void SB_FontBegin( void )
{
	int w;

	if( !sb_fontsize )
		sb_fontsize = gEngfuncs.pfnGetCvarPointer( "con_fontsize" );

	if( sb_fontsize )
	{
		sb_fontsave = sb_fontsize->value;
		sb_fontsize->value = 0;
	}

	sb_charh = 0;
	gEngfuncs.pfnDrawConsoleStringLen( "M", &w, &sb_charh );
	if( sb_charh <= 0 )
		sb_charh = 10;
}

static void SB_FontEnd( void )
{
	if( sb_fontsize )
		sb_fontsize->value = sb_fontsave;
}

static int SB_TextLen( const char *text )
{
	int w = 0, h;

	gEngfuncs.pfnDrawConsoleStringLen( text, &w, &h );
	return w;
}

// at x, cut (by whole UTF-8 characters) where it would pass maxx
static void SB_Text( int x, int y, int maxx, const char *text, int r, int g, int b )
{
	char buf[128];
	int len;

	strncpy( buf, text, sizeof( buf ) - 1 );
	buf[sizeof( buf ) - 1] = 0;
	len = strlen( buf );

	while( len > 0 && x + SB_TextLen( buf ) > maxx )
	{
		do
			len--;
		while( len > 0 && ( buf[len] & 0xC0 ) == 0x80 );
		buf[len] = 0;
	}

	if( !len )
		return;

	gEngfuncs.pfnDrawSetTextColor( r / 255.0f, g / 255.0f, b / 255.0f );
	gEngfuncs.pfnDrawConsoleString( x, y, buf );
}

// ending at right
static void SB_TextRight( int right, int y, const char *text, int r, int g, int b )
{
	gEngfuncs.pfnDrawSetTextColor( r / 255.0f, g / 255.0f, b / 255.0f );
	gEngfuncs.pfnDrawConsoleString( right - SB_TextLen( text ), y, (char *)text );
}

static void SB_DrawNumber( int right, int y, int value, int r, int g, int b )
{
	char buf[16];

	sprintf( buf, "%d", value );
	SB_TextRight( right, y, buf, r, g, b );
}

static void SB_DrawRowNumbers( int y, int frags, int deaths, int ping, int r, int g, int b )
{
	SB_DrawNumber( sb_score_x, y, frags, r, g, b );
	SB_DrawNumber( sb_deaths_x, y, deaths, r, g, b );
	SB_DrawNumber( sb_latency_x, y, ping, r, g, b );
}

int CHudScoreboard::Draw( float fTime )
{

	if( !m_iShowscoresHeld && !gHUD.m_iIntermission )
		return 1;


	GetAllPlayersInfo();

	SB_FontBegin();
	DrawBoard();
	SB_FontEnd();

	return 1;
}

void CHudScoreboard::DrawBoard( void )
{
	int i, j;
	const int charh = sb_charh;
	const int rowh = charh + 3;
	const int wide = V_min( ScreenWidth * 85 / 100, 640 );
	const int ydent = ScreenHeight * 5 / 100;
	const int colw = SB_TextLen( "LATENCY" ) + 12;

	sb_x0 = ( ScreenWidth - wide ) / 2;
	sb_x1 = sb_x0 + wide;
	sb_y1 = ScreenHeight - ydent;
	sb_latency_x = sb_x1 - SB_BORDER;
	sb_deaths_x = sb_latency_x - colw;
	sb_score_x = sb_deaths_x - colw;
	sb_name_max = sb_score_x - colw + 8;

	gEngfuncs.pfnFillRGBABlend( sb_x0, ydent, wide, sb_y1 - ydent, 0, 0, 0, 160 );

	const int *orange = sb_teamcolors[0];
	int ypos = ydent + 4;

	// the title: the server name
	if( m_szServerName[0] )
		SB_Text( sb_x0 + SB_BORDER, ypos, sb_x1 - SB_BORDER, m_szServerName, orange[0], orange[1], orange[2] );
	ypos += charh + 6;

	// the column titles
	SB_TextRight( sb_score_x, ypos, "SCORE", orange[0], orange[1], orange[2] );
	SB_TextRight( sb_deaths_x, ypos, "DEATHS", orange[0], orange[1], orange[2] );
	SB_TextRight( sb_latency_x, ypos, "LATENCY", orange[0], orange[1], orange[2] );
	ypos += rowh + 2;

	// the rows scroll under the titles
	sb_ytop = ypos;
	if( m_flScroll < 0.0f )
		m_flScroll = 0.0f;
	ypos -= (int)m_flScroll;

	if( !gHUD.m_Teamplay )
	{
		ypos = DrawPlayers( 0, ypos );
		SB_ClampScroll( ypos );
		return;
	}

	// team totals from the players
	for( i = 1; i <= m_iNumTeams; i++ )
	{
		if( !g_TeamInfo[i].scores_overriden )
			g_TeamInfo[i].frags = g_TeamInfo[i].deaths = 0;
		g_TeamInfo[i].ping = g_TeamInfo[i].packetloss = 0;
		g_TeamInfo[i].ownteam = FALSE;
	}

	for( i = 1; i < MAX_PLAYERS; i++ )
	{
		if( g_PlayerExtraInfo[i].teamname[0] == 0 )
			continue; // not in a team

		for( j = 1; j <= m_iNumTeams; j++ )
		{
			if( !stricmp( g_PlayerExtraInfo[i].teamname, g_TeamInfo[j].name ) )
				break;
		}
		if( j > m_iNumTeams )
			continue;

		if( !g_TeamInfo[j].scores_overriden )
		{
			g_TeamInfo[j].frags += g_PlayerExtraInfo[i].frags;
			g_TeamInfo[j].deaths += g_PlayerExtraInfo[i].deaths;
		}

		g_TeamInfo[j].ping += g_PlayerInfoList[i].ping;
		g_TeamInfo[j].teamnumber = g_PlayerExtraInfo[i].teamnumber;

		if( g_PlayerInfoList[i].thisplayer )
			g_TeamInfo[j].ownteam = TRUE;
	}

	for( i = 1; i <= m_iNumTeams; i++ )
	{
		g_TeamInfo[i].already_drawn = FALSE;

		if( g_TeamInfo[i].players > 0 )
			g_TeamInfo[i].ping /= g_TeamInfo[i].players; // the average
	}

	// the teams, best first, each with its players
	while( 1 )
	{
		int highest_frags = -99999, lowest_deaths = 99999;
		int best_team = 0;

		for( i = 1; i <= m_iNumTeams; i++ )
		{
			if( g_TeamInfo[i].players < 0 || g_TeamInfo[i].already_drawn )
				continue;

			if( g_TeamInfo[i].frags > highest_frags
				|| ( g_TeamInfo[i].frags == highest_frags && g_TeamInfo[i].deaths < lowest_deaths ))
			{
				best_team = i;
				lowest_deaths = g_TeamInfo[i].deaths;
				highest_frags = g_TeamInfo[i].frags;
			}
		}

		if( !best_team )
			break;

		team_info_t *team_info = &g_TeamInfo[best_team];
		team_info->already_drawn = TRUE;

		const int *c = SB_TEAMCOLOR( team_info->teamnumber );

		if( ypos >= sb_ytop && ypos + rowh + 4 <= sb_y1 )
		{
			char buf[MAX_TEAM_NAME + 32];
			const int ytext = ypos + 2;

			sprintf( buf, "%s (%d %s)", team_info->name, team_info->players, team_info->players == 1 ? "player" : "players" );
			SB_Text( sb_x0 + SB_BORDER, ytext, sb_name_max, buf, c[0], c[1], c[2] );
			SB_DrawRowNumbers( ytext, team_info->frags, team_info->deaths, team_info->ping, c[0], c[1], c[2] );
			FillRGBA( sb_x0 + SB_BORDER, ypos + rowh + 2, sb_x1 - sb_x0 - SB_BORDER * 2, 1, c[0], c[1], c[2], 255 );
		}

		ypos += rowh + 4;

		ypos = DrawPlayers( 0, ypos, 0, team_info->name );
	}

	// the players without a team: spectators, under a header of their own as on the PC
	int numspec = 0;
	for( i = 1; i < MAX_PLAYERS; i++ )
	{
		if( g_PlayerInfoList[i].name && g_PlayerInfoList[i].name[0] && g_PlayerExtraInfo[i].teamname[0] == 0 )
			numspec++;
	}

	if( numspec )
	{
		ypos += 2;
		if( ypos >= sb_ytop && ypos + rowh + 4 <= sb_y1 )
		{
			char buf[64];
			const int ytext = ypos + 2;

			sprintf( buf, "Spectators (%d %s)", numspec, numspec == 1 ? "player" : "players" );
			SB_Text( sb_x0 + SB_BORDER, ytext, sb_name_max, buf, 160, 160, 160 );
			FillRGBA( sb_x0 + SB_BORDER, ypos + rowh + 2, sb_x1 - sb_x0 - SB_BORDER * 2, 1, 160, 160, 160, 255 );
		}
		ypos += rowh + 4;
	}

	ypos = DrawPlayers( 0, ypos + 2, 0, "" );
	SB_ClampScroll( ypos );
}

// ybottom: the bottom of the last row as drawn; don't scroll past it
void CHudScoreboard::SB_ClampScroll( int ybottom )
{
	const float overflow = ( ybottom + m_flScroll ) - sb_y1;

	m_flScroll = V_max( 0.0f, V_min( m_flScroll, overflow ));
}

// the players of a team (all of them without one), best first; returns the y below them
int CHudScoreboard::DrawPlayers( int xoffset, float ystart, int nameoffset, const char *team )
{
	const int rowh = sb_charh + 3;
	int ypos = (int)ystart;

	while( 1 )
	{
		int highest_frags = -99999, lowest_deaths = 99999;
		int best_player = 0;

		for( int i = 1; i < MAX_PLAYERS; i++ )
		{
			if( !g_PlayerInfoList[i].name )
				continue;

			if( team && stricmp( g_PlayerExtraInfo[i].teamname, team ))
				continue;

			const extra_player_info_t *ex = &g_PlayerExtraInfo[i];
			if( ex->frags > highest_frags || ( ex->frags == highest_frags && ex->deaths < lowest_deaths ))
			{
				best_player = i;
				lowest_deaths = ex->deaths;
				highest_frags = ex->frags;
			}
		}

		if( !best_player )
			break;

		hud_player_info_t *pl_info = &g_PlayerInfoList[best_player];
		const extra_player_info_t *ex = &g_PlayerExtraInfo[best_player];

		const char *name = pl_info->name;
		pl_info->name = NULL; // drawn

		if( ypos < sb_ytop || ypos + rowh > sb_y1 )
		{
			ypos += rowh; // scrolled out of the board
			continue;
		}

		const int *c = SB_TEAMCOLOR( ex->teamnumber );
		int r = c[0], g = c[1], b = c[2];
		const int rowx = sb_x0 + SB_BORDER - 2, roww = sb_x1 - sb_x0 - ( SB_BORDER - 2 ) * 2;

		if( g_PlayerInfoList[best_player].thisplayer )
		{
			gEngfuncs.pfnFillRGBABlend( rowx, ypos, roww, rowh, r, g, b, 60 );
			r = g = b = 255;
		}
		else if( best_player == m_iLastKilledBy && m_fLastKillTime && m_fLastKillTime > gHUD.m_flTime )
		{
			gEngfuncs.pfnFillRGBABlend( rowx, ypos, roww, rowh, 255, 0, 0, (int)( 15 * ( m_fLastKillTime - gHUD.m_flTime )));
		}

		SB_Text( sb_x0 + SB_BORDER + nameoffset, ypos + 1, sb_name_max, name, r, g, b );
		SB_DrawRowNumbers( ypos + 1, ex->frags, ex->deaths, g_PlayerInfoList[best_player].ping, r, g, b );

		ypos += rowh;
	}

	return ypos;
}

void CHudScoreboard::GetAllPlayersInfo( void )
{
	for( int i = 1; i < MAX_PLAYERS; i++ )
	{
		gEngfuncs.pfnGetPlayerInfo( i, &g_PlayerInfoList[i] );

		if( g_PlayerInfoList[i].thisplayer )
			m_iPlayerNum = i;  // !!!HACK: this should be initialized elsewhere... maybe gotten from the engine
	}
}

int CHudScoreboard::MsgFunc_ScoreInfo( const char *pszName, int iSize, void *pbuf )
{
	m_iFlags |= HUD_ACTIVE;

	BEGIN_READ( pbuf, iSize );
	short cl = READ_BYTE();
	short frags = READ_SHORT();
	short deaths = READ_SHORT();
	short playerclass = READ_SHORT();
	short teamnumber = READ_SHORT();

	if( cl > 0 && cl <= MAX_PLAYERS )
	{
		g_PlayerExtraInfo[cl].frags = frags;
		g_PlayerExtraInfo[cl].deaths = deaths;
		g_PlayerExtraInfo[cl].playerclass = playerclass;
		g_PlayerExtraInfo[cl].teamnumber = teamnumber;

#if USE_VGUI
		gViewPort->UpdateOnPlayerInfo();
#endif
	}

	return 1;
}

// Message handler for TeamInfo message
// accepts two values:
//		byte: client number
//		string: client team name
int CHudScoreboard::MsgFunc_TeamInfo( const char *pszName, int iSize, void *pbuf )
{
	int i, j;
	BEGIN_READ( pbuf, iSize );
	short cl = READ_BYTE();

	if( cl > 0 && cl <= MAX_PLAYERS )
	{
		// set the players team
		strncpy( g_PlayerExtraInfo[cl].teamname, READ_STRING(), MAX_TEAM_NAME );
	}

	// rebuild the list of teams
	// clear out player counts from teams
	for( i = 1; i <= m_iNumTeams; i++ )
	{
		g_TeamInfo[i].players = 0;
	}

	// rebuild the team list
	GetAllPlayersInfo();
	m_iNumTeams = 0;
	for( i = 1; i < MAX_PLAYERS; i++ )
	{
		//if ( g_PlayerInfoList[i].name == NULL )
		//	continue;

		if( g_PlayerExtraInfo[i].teamname[0] == 0 )
			continue; // skip over players who are not in a team

		// is this player in an existing team?
		for( j = 1; j <= m_iNumTeams; j++ )
		{
			if( g_TeamInfo[j].name[0] == '\0' )
				break;

			if( !stricmp( g_PlayerExtraInfo[i].teamname, g_TeamInfo[j].name ) )
				break;
		}

		if( j > m_iNumTeams )
		{
			// they aren't in a listed team, so make a new one
			// search through for an empty team slot
			for( j = 1; j <= m_iNumTeams; j++ )
			{
				if( g_TeamInfo[j].name[0] == '\0' )
					break;
			}
			m_iNumTeams = V_max( j, m_iNumTeams );

			strncpy( g_TeamInfo[j].name, g_PlayerExtraInfo[i].teamname, MAX_TEAM_NAME );
			g_TeamInfo[j].players = 0;
		}

		g_TeamInfo[j].players++;
	}

	// clear out any empty teams
	for( i = 1; i <= m_iNumTeams; i++ )
	{
		if( g_TeamInfo[i].players < 1 )
			memset( &g_TeamInfo[i], 0, sizeof(team_info_t) );
	}

	return 1;
}

// Message handler for TeamScore message
// accepts three values:
//		string: team name
//		short: teams kills
//		short: teams deaths 
// if this message is never received, then scores will simply be the combined totals of the players.
int CHudScoreboard::MsgFunc_TeamScore( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	char *TeamName = READ_STRING();
	int i;

	// find the team matching the name
	for( i = 1; i <= m_iNumTeams; i++ )
	{
		if( !stricmp( TeamName, g_TeamInfo[i].name ) )
			break;
	}
	if( i > m_iNumTeams )
		return 1;

	// use this new score data instead of combined player scores
	g_TeamInfo[i].scores_overriden = TRUE;
	g_TeamInfo[i].frags = READ_SHORT();
	g_TeamInfo[i].deaths = READ_SHORT();

	return 1;
}

// the title of the scoreboard
int CHudScoreboard::MsgFunc_ServerName( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	strncpy( m_szServerName, READ_STRING(), sizeof( m_szServerName ) - 1 );
	m_szServerName[sizeof( m_szServerName ) - 1] = 0;
	return 1;
}

void CHudScoreboard::DeathMsg( int killer, int victim )
{
	// if we were the one killed,  or the world killed us, set the scoreboard to indicate suicide
	if( victim == m_iPlayerNum || killer == 0 )
	{
		m_iLastKilledBy = killer ? killer : m_iPlayerNum;
		m_fLastKillTime = gHUD.m_flTime + 10;	// display who we were killed by for 10 seconds

		if( killer == m_iPlayerNum )
			m_iLastKilledBy = m_iPlayerNum;
	}
}

void CHudScoreboard::UserCmd_ShowScores( void )
{
	m_iShowscoresHeld = TRUE;
	m_flScroll = 0.0f;
}

void CHudScoreboard::UserCmd_HideScores( void )
{
	m_iShowscoresHeld = FALSE;
}
