/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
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
// menu.cpp
//
// generic menu handler
//
#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"

#include <string.h>
#include <stdio.h>

#include "vgui_TeamFortressViewport.h"
#if XASH_PSP
#include "keydefs.h"
#endif

#define MAX_MENU_STRING	512
char g_szMenuString[MAX_MENU_STRING];
char g_szPrelocalisedMenuString[MAX_MENU_STRING];

int KB_ConvertString( char *in, char **ppout );

DECLARE_MESSAGE( m_Menu, ShowMenu );

int CHudMenu :: Init( void )
{
	gHUD.AddHudElem( this );

	HOOK_MESSAGE( ShowMenu );

	InitHUDData();

	return 1;
}

void CHudMenu :: InitHUDData( void )
{
	m_fMenuDisplayed = 0;
	m_bitsValidSlots = 0;
#if XASH_PSP
	m_iSelMode = m_iSelItem = 0;
	m_flSelectTime = 0;
#endif
	Reset();
}

void CHudMenu :: Reset( void )
{
	g_szPrelocalisedMenuString[0] = 0;
	m_fWaitingForMore = FALSE;
}


/*=================================
  ParseEscapeToken

  Interprets the given escape token (backslash followed by a letter). The
  first character of the token must be a backslash.  The second character
  specifies the operation to perform:

   \w : White text (this is the default)
   \d : Dim (gray) text
   \y : Yellow text
   \r : Red text
   \R : Right-align (just for the remainder of the current line)
=================================*/

static int menu_r, menu_g, menu_b, menu_x, menu_ralign;

static inline const char* ParseEscapeToken( const char* token )
{
	if ( *token != '\\' )
		return token;

	token++;

	switch ( *token )
	{
	case '\0':
		return token;

	case 'w':
		menu_r = 255;
		menu_g = 255;
		menu_b = 255;
		break;

	case 'd':
		menu_r = 100;
		menu_g = 100;
		menu_b = 100;
		break;

	case 'y':
		menu_r = 255;
		menu_g = 210;
		menu_b = 64;
		break;

	case 'r':
		menu_r = 210;
		menu_g = 24;
		menu_b = 0;
		break;

	case 'R':
		menu_x = ScreenWidth/2;
		menu_ralign = TRUE;
		break;
	}

	return ++token;
}


#if XASH_PSP
/*
No number keys on the PSP. Right, while a menu is up, starts picking an item with the d-pad
(instead of the weapon menu): up and down move the highlight over the items the menu accepts,
R picks it, L closes the menu, Right again stops. When a pick brings up another menu (a
submenu or the next page), it goes on in that one.
*/
#ifndef K_AUX5
#define K_AUX5 211
#endif
#define K_L_TRIGGER	( K_AUX5 )		// K_L1_BUTTON
#define K_R_TRIGGER	( K_AUX5 + 1 )	// K_R1_BUTTON

// a color or alignment code (see ParseEscapeToken)
static bool Menu_IsCode( const char *s )
{
	return s[0] == '\\' && s[1] && strchr( "wdyrR", s[1] );
}

// the item number of a line ("1. text", "\\y2:\\w text", "3) text", 0 is 10), 0 when it isn't one
static int Menu_LineItem( const char *s )
{
	for( ;; )
	{
		if( *s == ' ' || *s == '\t' )
			s++;
		else if( Menu_IsCode( s ))
			s += 2;
		else break;
	}

	if( *s < '0' || *s > '9' )
		return 0;

	const int item = *s == '0' ? 10 : *s - '0';
	s++;
	while( Menu_IsCode( s ))
		s += 2;

	return *s == '.' || *s == ')' || *s == ':' || *s == ' ' ? item : 0;
}

static int Menu_LineWidth( const char *s )
{
	int w = 0;

	for( ; *s && *s != '\n'; s++ )
	{
		if( Menu_IsCode( s ))
			s++;
		else w += gHUD.m_scrinfo.charWidths[(unsigned char)*s];
	}
	return w;
}

// the valid items of the menu, top to bottom
static int Menu_Items( int bits, int *items )
{
	int n = 0;

	for( const char *s = g_szMenuString; *s; )
	{
		const int item = Menu_LineItem( s );

		if( item && ( bits & ( 1 << ( item - 1 ))))
		{
			int j;
			for( j = 0; j < n && items[j] != item; j++ );
			if( j == n && n < 10 )
				items[n++] = item;
		}

		while( *s && *s != '\n' )
			s++;
		if( *s )
			s++;
	}

	return n;
}

// a valid highlighted item, the first one if it isn't
static void Menu_CheckSel( CHudMenu *menu )
{
	int items[10];
	const int n = Menu_Items( menu->m_bitsValidSlots, items );

	for( int i = 0; i < n; i++ )
	{
		if( items[i] == menu->m_iSelItem )
			return;
	}

	menu->m_iSelItem = n ? items[0] : 0;
}

static void Menu_Sound( const char *name )
{
	PlaySound( RemapFile( name ), 1 );
}

int CHudMenu :: KeyInput( int key )
{
	if( !m_fMenuDisplayed || !( m_iFlags & HUD_ACTIVE ))
	{
		m_iSelMode = 0;
		return 0;
	}

	int items[10];
	const int n = Menu_Items( m_bitsValidSlots, items );

	if( key == K_RIGHTARROW )
	{
		if( !m_iSelMode && !n )
			return 0; // nothing to pick: Right does what it's bound to

		m_iSelMode = !m_iSelMode;
		if( m_iSelMode )
		{
			Menu_CheckSel( this );
			Menu_Sound( "common/wpn_hudon.wav" );
		}
		return 1;
	}

	if( !m_iSelMode )
		return 0;

	if( key == K_UPARROW || key == K_DOWNARROW )
	{
		int cur = 0;

		if( !n )
			return 1;

		while( cur < n && items[cur] != m_iSelItem )
			cur++;

		if( cur == n )
			cur = 0;
		else cur = ( cur + ( key == K_DOWNARROW ? 1 : n - 1 )) % n;

		m_iSelItem = items[cur];
		Menu_Sound( "common/wpn_moveselect.wav" );
		return 1;
	}

	if( key == K_R_TRIGGER )
	{
		if( m_iSelItem )
		{
			m_flSelectTime = gHUD.m_flTime;
			SelectMenuItem( m_iSelItem );
			Menu_Sound( "common/wpn_select.wav" );
		}
		return 1;
	}

	if( key == K_L_TRIGGER )
	{
		// closes the menu here only, as when its time runs out
		m_iSelMode = 0;
		m_fMenuDisplayed = 0;
		m_iFlags &= ~HUD_ACTIVE;
		Menu_Sound( "common/wpn_hudoff.wav" );
		return 1;
	}

	return 0;
}
#endif


int CHudMenu :: Draw( float flTime )
{
	// check for if menu is set to disappear
	if ( m_flShutoffTime > 0 )
	{
		if ( m_flShutoffTime <= gHUD.m_flTime )
		{  // times up, shutoff
			m_fMenuDisplayed = 0;
			m_iFlags &= ~HUD_ACTIVE;
			return 1;
		}
	}

	// don't draw the menu if the scoreboard is being shown
	if ( gViewPort && gViewPort->IsScoreBoardVisible() )
		return 1;

	SCREENINFO screenInfo;
    screenInfo.iSize = sizeof( SCREENINFO );
    gEngfuncs.pfnGetScreenInfo( &screenInfo );

	// draw the menu, along the left-hand side of the screen

	// count the number of newlines
	int nlc = 0;
	int i;
	for ( i = 0; i < MAX_MENU_STRING && g_szMenuString[i] != '\0'; i++ )
	{
		if ( g_szMenuString[i] == '\n' )
			nlc++;
	}

	int nFontHeight = V_max(12, screenInfo.iCharHeight);

	// center it
	int y = (ScreenHeight/2) - ((nlc/2)* nFontHeight) - (3 * nFontHeight + nFontHeight / 3); // make sure it is above the say text

	menu_r		= 255;
	menu_g		= 255;
	menu_b		= 255;
	menu_x		= 20;
	menu_ralign	 = FALSE;

	const char* sptr = g_szMenuString;

#if XASH_PSP
	// the highlight goes under the text of the item picked with the d-pad
	for ( int ly = y; m_iSelMode && *sptr; ly += nFontHeight )
	{
		if ( Menu_LineItem( sptr ) == m_iSelItem )
		{
			gEngfuncs.pfnFillRGBABlend( menu_x - 4, ly - 1, Menu_LineWidth( sptr ) + 8, nFontHeight, 255, 160, 0, 110 );
			break;
		}
		sptr = strchr( sptr, '\n' );
		if ( !sptr )
			break;
		sptr++;
	}
	sptr = g_szMenuString;
#endif

	while ( *sptr != '\0' )
	{
		if ( *sptr == '\\' )
		{
			sptr = ParseEscapeToken( sptr );
		}
		else if ( *sptr == '\n' )
		{
			menu_ralign	 = FALSE;
			menu_x		 = 20;
			y += nFontHeight;
			
			sptr++;
		}
		else
		{
			char menubuf[ 80 ];
			const char *ptr = sptr;
			while ( *sptr != '\0' && *sptr != '\n' && *sptr != '\\')
			{
				sptr++;
			}
			strncpy( menubuf, ptr, V_min( ( sptr - ptr), (int)sizeof( menubuf ) ));
			menubuf[ V_min( ( sptr - ptr), (int)(sizeof( menubuf )-1) ) ] = '\0';
			
			if ( menu_ralign )
			{		
				// IMPORTANT: Right-to-left rendered text does not parse escape tokens!
				menu_x = gHUD.DrawHudStringReverse( menu_x, y, 0, menubuf, menu_r, menu_g, menu_b );
			}
			else
			{
				menu_x = gHUD.DrawHudString( menu_x, y, 320, menubuf, menu_r, menu_g, menu_b );
			}
		}
	}

#if XASH_PSP
	char hint[] = "Right: pick an item";
	char hintSel[] = "Up/Down: choose  R: select  L: close  Right: back";
	gHUD.DrawHudString( 20, y + nFontHeight + 4, ScreenWidth, m_iSelMode ? hintSel : hint, 140, 140, 140 );
#endif

	return 1;
}

// selects an item from the menu
void CHudMenu :: SelectMenuItem( int menu_item )
{
	// if menu_item is in a valid slot,  send a menuselect command to the server
	if ( (menu_item > 0) && (m_bitsValidSlots & (1 << (menu_item-1))) )
	{
		char szbuf[32];
		sprintf( szbuf, "menuselect %d\n", menu_item );
		EngineClientCmd( szbuf );

		// remove the menu
		m_fMenuDisplayed = 0;
		m_iFlags &= ~HUD_ACTIVE;
	}
}


// Message handler for ShowMenu message
// takes four values:
//		short: a bitfield of keys that are valid input
//		char : the duration, in seconds, the menu should stay up. -1 means is stays until something is chosen.
//		byte : a boolean, TRUE if there is more string yet to be received before displaying the menu, FALSE if it's the last string
//		string: menu string to display
// if this message is never received, then scores will simply be the combined totals of the players.
int CHudMenu :: MsgFunc_ShowMenu( const char *pszName, int iSize, void *pbuf )
{
	char *temp = NULL;

	BEGIN_READ( pbuf, iSize );

	m_bitsValidSlots = READ_SHORT();
	int DisplayTime = READ_CHAR();
	int NeedMore = READ_BYTE();

	if ( DisplayTime > 0 )
		m_flShutoffTime = DisplayTime + gHUD.m_flTime;
	else
		m_flShutoffTime = -1;

	if ( m_bitsValidSlots )
	{
		if ( !m_fWaitingForMore ) // this is the start of a new menu
		{
			strncpy( g_szPrelocalisedMenuString, READ_STRING(), MAX_MENU_STRING );
		}
		else
		{  // append to the current menu string
			strncat( g_szPrelocalisedMenuString, READ_STRING(), MAX_MENU_STRING - strlen(g_szPrelocalisedMenuString) - 1 );
		}
		g_szPrelocalisedMenuString[MAX_MENU_STRING-1] = 0;  // ensure null termination (strncat/strncpy does not)

		if ( !NeedMore )
		{  // we have the whole string, so we can localise it now
			strncpy( g_szMenuString, gHUD.m_TextMessage.BufferedLocaliseTextString( g_szPrelocalisedMenuString ), MAX_MENU_STRING );
			g_szMenuString[MAX_MENU_STRING - 1] = '\0';

			// Swap in characters
			if ( KB_ConvertString( g_szMenuString, &temp ) )
			{
				strncpy( g_szMenuString, temp, MAX_MENU_STRING );
				g_szMenuString[MAX_MENU_STRING - 1] = '\0';
				free( temp );
			}
		}

#if XASH_PSP
		// d-pad picking goes on in a menu that replaces the shown one or comes right after a pick
		if ( !NeedMore && m_iSelMode )
		{
			if ( m_fMenuDisplayed || gHUD.m_flTime - m_flSelectTime < 1.0f )
				Menu_CheckSel( this );
			else
				m_iSelMode = 0;
		}
#endif

		m_fMenuDisplayed = 1;
		m_iFlags |= HUD_ACTIVE;
	}
	else
	{
		m_fMenuDisplayed = 0; // no valid slots means that the menu should be turned off
		m_iFlags &= ~HUD_ACTIVE;
	}

	m_fWaitingForMore = NeedMore;

	return 1;
}
