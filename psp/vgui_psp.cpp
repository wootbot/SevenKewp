// vgui_psp.cpp - the PSP stand-in for the VGUI viewport (see viewport_psp.h), and stubs
// for the PC-only parts left out of the PSP build

#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "mstream.h"
#include "shared_util.h"
#include "vgui_TeamFortressViewport.h"

static TeamFortressViewport g_PSPViewport;
TeamFortressViewport *gViewPort = &g_PSPViewport;

int g_iPlayerClass;
int g_iTeamNumber;
int g_iUser1 = 0;
int g_iUser2 = 0;
int g_iUser3 = 0;

team_info_t g_TeamInfo[MAX_TEAMS + 1];
int g_IsSpectator[MAX_PLAYERS + 1];

int iNumberOfTeamColors = 5;
int iTeamColors[5][3] =
{
	{ 255, 170, 0 },	// HL orange (default)
	{ 125, 165, 210 },	// Blue
	{ 200, 90, 70 },	// Red
	{ 225, 205, 45 },	// Yellow
	{ 145, 215, 140 },	// Green
};

void RunProtectedCommand( const char *cmd )
{
	gEngfuncs.pfnClientCmd( cmd );
}

bool ScorePanel::isVisible( void )
{
	return gHUD.m_Scoreboard.m_iShowscoresHeld != 0;
}

void TeamFortressViewport::ShowScoreBoard( void )
{
	gHUD.m_Scoreboard.UserCmd_ShowScores();
}

void TeamFortressViewport::HideScoreBoard( void )
{
	gHUD.m_Scoreboard.UserCmd_HideScores();
}

bool TeamFortressViewport::IsScoreBoardVisible( void )
{
	return m_pScoreBoard->isVisible();
}

void TeamFortressViewport::GetAllPlayersInfo( void )
{
	gHUD.m_Scoreboard.GetAllPlayersInfo();
}

void TeamFortressViewport::DeathMsg( int killer, int victim )
{
	gHUD.m_Scoreboard.DeathMsg( killer, victim );
}

void TeamFortressViewport::ShowVGUIMenu( int iMenu )
{
	// the MOTD is the only VGUI menu with a HUD replacement
}

int TeamFortressViewport::MsgFunc_MOTD( const char *pszName, int iSize, void *pbuf )
{
	// don't show the MOTD to HLTV spectators
	if( gEngfuncs.IsSpectateOnly( ))
		return 1;
	return gHUD.m_MOTD.MsgFunc_MOTD( pszName, iSize, pbuf );
}

int TeamFortressViewport::MsgFunc_RandomPC( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	m_iRandomPC = READ_BYTE();
	return 1;
}

int TeamFortressViewport::MsgFunc_ServerName( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	strncpy( m_szServerName, READ_STRING(), sizeof( m_szServerName ));
	m_szServerName[sizeof( m_szServerName ) - 1] = 0;

	// the HUD scoreboard shows it in its title
	strncpy( gHUD.m_Scoreboard.m_szServerName, m_szServerName, sizeof( gHUD.m_Scoreboard.m_szServerName ));
	gHUD.m_Scoreboard.m_szServerName[sizeof( gHUD.m_Scoreboard.m_szServerName ) - 1] = 0;
	return 1;
}

int TeamFortressViewport::MsgFunc_NextMap( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	safe_strcpy( m_szNextMap, READ_STRING(), sizeof( m_szNextMap ));
	return 1;
}

int TeamFortressViewport::MsgFunc_TimeLeft( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	m_timeLeft = READ_LONG();
	return 1;
}

int TeamFortressViewport::MsgFunc_ScoreInfo( const char *pszName, int iSize, void *pbuf )
{
	gHUD.m_Scoreboard.MsgFunc_ScoreInfo( pszName, iSize, pbuf );

	for( int cl = 1; cl <= MAX_PLAYERS; cl++ )
	{
		if( g_PlayerExtraInfo[cl].teamnumber < 0 )
			g_PlayerExtraInfo[cl].teamnumber = 0;
	}
	return 1;
}

// health, armor and spectator state for the name tags (hud_nametags.cpp)
int TeamFortressViewport::MsgFunc_TagInfo( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	uint8_t cl = READ_BYTE();
	uint32_t health = UTIL_DecompressUint( READ_SHORT( ));
	uint32_t max_health = UTIL_DecompressUint( READ_SHORT( ));
	uint32_t armor = UTIL_DecompressUint( READ_SHORT( ));
	uint8_t observer = READ_BYTE();

	if( cl > 0 && cl <= MAX_PLAYERS )
	{
		g_PlayerExtraInfo[cl].health = health;
		g_PlayerExtraInfo[cl].max_health = max_health;
		g_PlayerExtraInfo[cl].armor = armor;
		g_PlayerExtraInfo[cl].specMode = observer & 0x7;
		g_PlayerExtraInfo[cl].specTarget = observer >> 3;
	}
	return 1;
}

// sign extend a fixed point value stored in an unsigned integer
static inline int32_t SIGN_EXTEND_FIXED( uint32_t x, int total_bits )
{
	uint32_t b = total_bits;
	int m = 1U << ( b - 1 );
	x = x & (( 1U << b ) - 1 );
	return ( x ^ m ) - m;
}

// player positions for the name tags
int TeamFortressViewport::MsgFunc_PlayerPos( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );

	static uint8_t tagData[32 * 8];
	mstream dat(( char *)tagData, 32 * 8 );

	int sz = READ_BYTE();
	for( int i = 0; i < sz && i < (int)sizeof( tagData ); i++ )
		tagData[i] = READ_BYTE();

	for( int i = 0; i < 32; i++ )
	{
		if( !dat.readBit( ))
			continue;

		extra_player_info_t &info = g_PlayerExtraInfo[i + 1];

		if( dat.readBit( ))
			info.x = SIGN_EXTEND_FIXED( dat.readBits( 13 ), 13 ) * 8;
		if( dat.readBit( ))
			info.y = SIGN_EXTEND_FIXED( dat.readBits( 13 ), 13 ) * 8;
		if( dat.readBit( ))
			info.z = SIGN_EXTEND_FIXED( dat.readBits( 13 ), 13 ) * 8;
	}
	return 1;
}

int TeamFortressViewport::MsgFunc_TeamScore( const char *pszName, int iSize, void *pbuf )
{
	return gHUD.m_Scoreboard.MsgFunc_TeamScore( pszName, iSize, pbuf );
}

int TeamFortressViewport::MsgFunc_TeamInfo( const char *pszName, int iSize, void *pbuf )
{
	return gHUD.m_Scoreboard.MsgFunc_TeamInfo( pszName, iSize, pbuf );
}

int TeamFortressViewport::MsgFunc_Spectator( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	short cl = READ_BYTE();
	if( cl > 0 && cl <= MAX_PLAYERS )
		g_IsSpectator[cl] = READ_BYTE();
	return 1;
}

int TeamFortressViewport::MsgFunc_AllowSpec( const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	m_iAllowSpectators = READ_BYTE();
	return 1;
}

// left out on the PSP: the hop count traces of the benchmark HUD (threads, hud_benchtrace.cpp),
// the server browser (hud_servers.cpp) and the client updater (updater.cpp, curl)
void Trace_StartTrace( int *piResult, int *piDone, const char *pszIP )
{
	*piResult = -1;
	*piDone = 1;
}

void Trace_Think( void ) {}
void ServersShutdown( void ) {}

int CHudClientUpdater::Init( void )
{
	m_updateState = 0;
	m_updateDeclined = true;
	ver_cvar = NULL;
	return 1;
}

int CHudClientUpdater::Draw( float flTime )
{
	return 1;
}

void CHudClientUpdater::Think( void ) {}

// the chat input box follows the say text (vgui_SpectatorPanel.cpp on the PC)
#include "Exports.h"
extern "C" void CL_DLLEXPORT HUD_ChatInputPosition( int *x, int *y )
{
	gHUD.m_SayText.SetChatInputPos( x, y );
	gHUD.m_last_chat_input_frame = gHUD.m_frameCount;
}

// no server browser (hud_servers.cpp), no client updater (updater.cpp)
void ServersInit( void ) {}
void ServersThink( double time ) {}
void ReconnectAfterUpdate( void ) {}

// no mouse to un-center (inputw32.cpp)
int mouse_uncenter_phase = 0;
void SaveMouseUndoPos( void ) {}

