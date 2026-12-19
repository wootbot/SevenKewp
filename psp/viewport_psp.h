// viewport_psp.h - a stand-in for the VGUI TeamFortressViewport (no VGUI on the PSP)
//
// vgui_TeamFortressViewport.h includes this when NO_VGUI is set. The client calls the
// viewport for the scoreboard, the MOTD, spectator state and the player info, and hud.cpp
// sends it the ScoreInfo, TeamInfo, MOTD, ... messages. This class keeps that interface and
// passes the work to the HUD scoreboard and MOTD (scoreboard_psp.cpp, motd_psp.cpp);
// the VGUI menus (command menu, team/class menus, server browser) are left out.
#pragma once

#define TF_DEFS_ONLY
#include "tf_defs.h"

#define PC_LASTCLASS 10
#define PC_UNDEFINED 0
#define MENU_DEFAULT		1
#define MENU_TEAM		2
#define MENU_CLASS		3
#define MENU_MAPBRIEFING	4
#define MENU_INTRO		5
#define MENU_CLASSHELP		6
#define MENU_CLASSHELP2		7
#define MENU_REPEATHELP		8
#define MENU_SPECHELP		9
#define MENU_PATCH_NOTES	10

#define MAX_MAPNAME 256
#define TIMELEFT_UNKNOWN -2 // not sent yet, or never (a server of another SevenKewp version)
#ifndef MAX_SERVERNAME_LENGTH
#define MAX_SERVERNAME_LENGTH 64
#endif

class CCommandMenu;
class TeamFortressViewport;

extern int iTeamColors[5][3];
extern int iNumberOfTeamColors;
extern TeamFortressViewport *gViewPort;

void ScaleColors( int &r, int &g, int &b, int a );
void RunProtectedCommand( const char *cmd );

// the spectator panel's state that the spectator HUD reads and sets
class PSPImageLabel
{
public:
	void LoadImage( const char *name ) {}
};

class SpectatorPanel
{
public:
	void ShowMenu( bool show ) { m_menuVisible = show; }
	bool isVisible( void ) { return false; }
	void EnableInsetView( bool isEnabled ) {}

	PSPImageLabel m_TopBannerImage;
	PSPImageLabel *m_TopBanner = &m_TopBannerImage;
	bool m_menuVisible = false;
};

class ScorePanel
{
public:
	bool isVisible( void );
};

void PSP_DrawCommandMenu( void ); // cmdmenu_psp.cpp

// voice_psp.cpp
enum { VOICE_NEVER, VOICE_SILENT, VOICE_TALKING };
void PSP_VoiceVidInit( void );
void PSP_VoiceStatus( int entindex, bool talking );
void PSP_VoiceCreateEntities( void );
void PSP_DrawVoiceLabels( void );
int PSP_VoiceState( int entindex );
void PSP_DrawSpeaker( int x, int y, int state );

class TeamFortressViewport
{
public:
	int KeyInput( int down, int keynum, const char *pszCurrentBinding ); // cmdmenu_psp.cpp
	void UpdateCursorState( void ) {}
	bool AllowedToPrintText( void ) { return true; }
	bool SlotInput( int iSlot ) { return false; }

	void ShowScoreBoard( void );
	void HideScoreBoard( void );
	bool IsScoreBoardVisible( void );
	void GetAllPlayersInfo( void );
	void DeathMsg( int killer, int victim );
	void UpdateOnPlayerInfo( void ) {}

	void ShowVGUIMenu( int iMenu );
	void HideVGUIMenu( void ) {}
	void ShowCommandMenu( CCommandMenu *menu ); // cmdmenu_psp.cpp
	void InputSignalHideCommandMenu( void );
	void HideCommandMenu( void );
	void ReloadCommandMenu( void );
	void ToggleServerBrowser( void ) {}
	void UpdateSpectatorPanel( void ) {}
	bool IsRandomPC( void ) { return m_iRandomPC != 0; }

	int MsgFunc_ValClass( const char *pszName, int iSize, void *pbuf ) { return 1; }
	int MsgFunc_TeamNames( const char *pszName, int iSize, void *pbuf ) { return 1; }
	int MsgFunc_Feign( const char *pszName, int iSize, void *pbuf ) { return 1; }
	int MsgFunc_Detpack( const char *pszName, int iSize, void *pbuf ) { return 1; }
	int MsgFunc_VGUIMenu( const char *pszName, int iSize, void *pbuf ) { return 1; }
	int MsgFunc_MOTD( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_BuildSt( const char *pszName, int iSize, void *pbuf ) { return 1; }
	int MsgFunc_RandomPC( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_ServerName( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_NextMap( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_TimeLeft( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_ScoreInfo( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_TagInfo( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_PlayerPos( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_TeamScore( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_TeamInfo( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_Spectator( const char *pszName, int iSize, void *pbuf );
	int MsgFunc_SpecFade( const char *pszName, int iSize, void *pbuf ) { return 1; }
	int MsgFunc_ResetFade( const char *pszName, int iSize, void *pbuf ) { return 1; }
	int MsgFunc_AllowSpec( const char *pszName, int iSize, void *pbuf );

	SpectatorPanel m_SpectatorPanel;
	SpectatorPanel *m_pSpectatorPanel = &m_SpectatorPanel;
	ScorePanel m_ScorePanel;
	ScorePanel *m_pScoreBoard = &m_ScorePanel;
	CCommandMenu *m_StandardMenu = nullptr;

	char m_szServerName[MAX_SERVERNAME_LENGTH] = "";
	char m_szNextMap[MAX_MAPNAME] = "";
	int m_timeLeft = TIMELEFT_UNKNOWN; // -1: no limit
	int m_iRandomPC = 0;
	int m_iAllowSpectators = 0;
};
