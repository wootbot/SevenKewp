// Command menu without VGUI (PSP): commandmenu_sk.txt drawn as text columns in the console
// font, a column a menu level; the submenu under the cursor shows in the next column, like the
// PC menu on hover. D-pad up/down moves, right or Cross steps into the submenu, Cross runs a
// command, left or Circle steps back (closes at the top), Triangle closes it.

#include "hud.h"
#include "cl_util.h"
#include "keydefs.h"
#include "vgui_TeamFortressViewport.h"

#define CMENU_FILE		"commandmenu_sk.txt"
#define CMENU_MAX_ITEMS	256
#define CMENU_ROOT		-1

#ifndef K_AUX1
#define K_AUX1 207
#endif
#define K_CROSS		( K_AUX1 )		// K_A_BUTTON
#define K_CIRCLE	( K_AUX1 + 1 )	// K_B_BUTTON
#define K_TRIANGLE	( K_AUX1 + 3 )	// K_Y_BUTTON

struct cmenu_item_t
{
	char text[32];
	char cmd[128];
	short parent;
	bool submenu;
};

static cmenu_item_t g_items[CMENU_MAX_ITEMS];
static int g_numItems;
static bool g_loaded;
static bool g_open;

#define CMENU_MAX_DEPTH	8
static int g_path[CMENU_MAX_DEPTH];	// the menus entered: the root, then submenu items
static int g_cursor[CMENU_MAX_DEPTH];	// the selected line in each
static int g_depth;					// the active level (index in g_path)

static int CMenu_AddItem( int parent, const char *text, const char *cmd, bool submenu )
{
	if( g_numItems >= CMENU_MAX_ITEMS )
		return -1;

	cmenu_item_t *it = &g_items[g_numItems];
	CHudTextMessage::LocaliseTextString( text, it->text, sizeof( it->text ));
	strncpy( it->cmd, cmd, sizeof( it->cmd ) - 1 );
	it->cmd[sizeof( it->cmd ) - 1] = 0;
	it->parent = parent;
	it->submenu = submenu;
	return g_numItems++;
}

// parses the items of a menu up to its '}' (or the end of the file)
static char *CMenu_Parse( char *pfile, int parent, bool hidden )
{
	char token[1024];
	const char *level = gEngfuncs.pfnGetLevelName();

	while( 1 )
	{
		pfile = gEngfuncs.COM_ParseFile( pfile, token );
		if( !pfile || !token[0] || token[0] == '}' )
			return pfile;

		bool custom = false, skip = hidden;

		if( !strcmp( token, "CUSTOM" ))
		{
			custom = true;
			pfile = gEngfuncs.COM_ParseFile( pfile, token );
		}
		else if( !strcmp( token, "MAP" ))
		{
			pfile = gEngfuncs.COM_ParseFile( pfile, token );
			if( !level || !strstr( level, token ))
				skip = true;
			pfile = gEngfuncs.COM_ParseFile( pfile, token );
		}
		else if( !strncmp( token, "TEAM", 4 ) || !strncmp( token, "TOGGLE", 6 ))
		{
			pfile = gEngfuncs.COM_ParseFile( pfile, token );
		}

		// token is the bound key (unused here), then the text
		char text[64];
		pfile = gEngfuncs.COM_ParseFile( pfile, token );
		strncpy( text, token, sizeof( text ) - 1 );
		text[sizeof( text ) - 1] = 0;

		pfile = gEngfuncs.COM_ParseFile( pfile, token );
		if( !pfile )
			return pfile;

		if( token[0] == '{' )
		{
			int item = skip ? -1 : CMenu_AddItem( parent, text, "", true );
			pfile = CMenu_Parse( pfile, item, skip || item < 0 );
			continue;
		}

		// a command; custom buttons (client updates, restarts) do nothing on the PSP
		char cmd[256];
		strncpy( cmd, token, sizeof( cmd ) - 1 );
		cmd[sizeof( cmd ) - 1] = 0;

		if( custom )
		{
			// a custom button can still have a submenu after its command
			char *peek = gEngfuncs.COM_ParseFile( pfile, token );
			if( peek && token[0] == '{' )
				pfile = CMenu_Parse( peek, -1, true );
			continue;
		}

		if( !skip )
			CMenu_AddItem( parent, text, cmd, false );
	}
}

static void CMenu_Load( void )
{
	g_numItems = 0;
	g_loaded = true;

	char *data = (char *)gEngfuncs.COM_LoadFile( CMENU_FILE, 5, NULL );
	if( !data )
	{
		gEngfuncs.Con_Printf( "Unable to open %s\n", CMENU_FILE );
		return;
	}

	CMenu_Parse( data, CMENU_ROOT, false );
	gEngfuncs.COM_FreeFile( data );
}

// the items of a menu, in file order
static int CMenu_Children( int menu, int *out, int max )
{
	int n = 0;
	for( int i = 0; i < g_numItems && n < max; i++ )
	{
		if( g_items[i].parent == menu )
			out[n++] = i;
	}
	return n;
}

static void CMenu_Close( void )
{
	g_open = false;
	g_depth = 0;
	g_path[0] = CMENU_ROOT;
	g_cursor[0] = 0;
}

// the item under the cursor of a level, or -1
static int CMenu_Hovered( int level )
{
	int items[CMENU_MAX_ITEMS];
	int n = CMenu_Children( g_path[level], items, CMENU_MAX_ITEMS );
	return g_cursor[level] >= 0 && g_cursor[level] < n ? items[g_cursor[level]] : -1;
}

static void CMenu_Enter( void )
{
	int item = CMenu_Hovered( g_depth );
	if( item < 0 || !g_items[item].submenu || g_depth + 1 >= CMENU_MAX_DEPTH )
		return;

	int items[1];
	if( !CMenu_Children( item, items, 1 ))
		return;

	g_depth++;
	g_path[g_depth] = item;
	g_cursor[g_depth] = 0;
}

static void CMenu_Activate( void )
{
	int item = CMenu_Hovered( g_depth );
	if( item < 0 )
		return;

	if( g_items[item].submenu )
	{
		CMenu_Enter();
		return;
	}

	CMenu_Close();
	if( g_items[item].cmd[0] )
	{
		char cmd[160];
		snprintf( cmd, sizeof( cmd ), "%s\n", g_items[item].cmd );
		gEngfuncs.pfnClientCmd( cmd );
	}
}

static void CMenu_Back( void )
{
	if( g_depth == 0 )
		CMenu_Close();
	else
		g_depth--;
}

void TeamFortressViewport::ShowCommandMenu( CCommandMenu *menu )
{
	if( g_open ) // the SELECT overlay sends +commandmenu again to close it
	{
		CMenu_Close();
		return;
	}

	if( !g_loaded )
		CMenu_Load();

	CMenu_Close();
	g_open = g_numItems > 0;
}

void TeamFortressViewport::InputSignalHideCommandMenu( void )
{
	// -commandmenu: stays open until a choice is made (the SELECT overlay releases at once)
}

void TeamFortressViewport::HideCommandMenu( void )
{
	CMenu_Close();
}

void TeamFortressViewport::ReloadCommandMenu( void )
{
	g_loaded = false;
	CMenu_Close();
}

bool PSP_CommandMenuOpen( void )
{
	return g_open;
}

int TeamFortressViewport::KeyInput( int down, int keynum, const char *pszCurrentBinding )
{
	// the MOTD box (server info, briefing): Cross or Circle closes it
	if( gHUD.m_MOTD.m_bShow && !g_open && ( keynum == K_CROSS || keynum == K_CIRCLE ))
	{
		if( down )
			gHUD.m_MOTD.Reset();
		return 0;
	}

	// a text menu (votes, plugins): Right picks from it with the d-pad
	if( !g_open && down && gHUD.m_Menu.KeyInput( keynum ))
		return 0;

	// the open weapon menu takes the d-pad
	if( !g_open && down && gHUD.m_Ammo.MenuDpad( keynum ))
		return 0;

	if( !g_open )
		return 1;

	int items[CMENU_MAX_ITEMS];
	int n = CMenu_Children( g_path[g_depth], items, CMENU_MAX_ITEMS );

	switch( keynum )
	{
	case K_UPARROW:
		if( down && n )
			g_cursor[g_depth] = ( g_cursor[g_depth] + n - 1 ) % n;
		return 0;
	case K_DOWNARROW:
		if( down && n )
			g_cursor[g_depth] = ( g_cursor[g_depth] + 1 ) % n;
		return 0;
	case K_RIGHTARROW:
		if( down )
			CMenu_Enter();
		return 0;
	case K_CROSS:
	case K_ENTER:
		if( down )
			CMenu_Activate();
		return 0;
	case K_CIRCLE:
	case K_LEFTARROW:
	case K_BACKSPACE:
		if( down )
			CMenu_Back();
		return 0;
	case K_TRIANGLE:
	case K_ESCAPE:
		if( down )
			CMenu_Close();
		return 0;
	}

	return 1;
}

// one column: the items of a menu, the cursor line highlighted (bright on the active level)
struct cmenu_col_t
{
	int menu, cursor, x, y, w, n, first, shown;
	bool active;
};

void PSP_DrawCommandMenu( void )
{
	if( !g_open )
		return;

	int lineH, cw;
	gEngfuncs.pfnDrawConsoleStringLen( "M", &cw, &lineH );
	lineH += 2;
	const int pad = 4, maxShown = ( ScreenHeight - 16 ) / lineH;

	// the levels entered, plus a preview of the submenu under the active cursor
	cmenu_col_t cols[CMENU_MAX_DEPTH + 1];
	int numCols = 0;
	for( int level = 0; level <= g_depth; level++ )
	{
		cols[numCols].menu = g_path[level];
		cols[numCols].cursor = g_cursor[level];
		cols[numCols].active = level == g_depth;
		numCols++;
	}
	int hovered = CMenu_Hovered( g_depth );
	if( hovered >= 0 && g_items[hovered].submenu )
	{
		cols[numCols].menu = hovered;
		cols[numCols].cursor = -1;
		cols[numCols].active = false;
		numCols++;
	}

	int x = 8, rowY = -1;
	for( int c = 0; c < numCols; c++ )
	{
		cmenu_col_t *col = &cols[c];
		int items[CMENU_MAX_ITEMS];
		col->n = CMenu_Children( col->menu, items, CMENU_MAX_ITEMS );
		if( !col->n )
		{
			numCols = c;
			break;
		}
		if( col->cursor >= col->n )
			col->cursor = g_cursor[c] = col->n - 1;

		col->w = 0;
		for( int i = 0; i < col->n; i++ )
		{
			int w, h;
			gEngfuncs.pfnDrawConsoleStringLen( g_items[items[i]].text, &w, &h );
			if( w > col->w )
				col->w = w;
		}
		col->w += pad * 2 + cw;

		col->shown = col->n < maxShown ? col->n : maxShown;
		col->first = 0;
		if( col->n > col->shown && col->cursor >= 0 ) // scroll to keep the cursor visible
		{
			col->first = col->cursor - col->shown / 2;
			if( col->first < 0 )
				col->first = 0;
			if( col->first > col->n - col->shown )
				col->first = col->n - col->shown;
		}

		// the root is centered, a submenu starts at the line it opens from
		int h = col->shown * lineH + pad * 2;
		col->y = rowY < 0 ? ( ScreenHeight - h ) / 2 : rowY - pad;
		if( col->y + h > ScreenHeight - 4 )
			col->y = ScreenHeight - 4 - h;
		if( col->y < 4 )
			col->y = 4;
		col->x = x;
		x += col->w + 2;

		if( col->cursor >= 0 )
			rowY = col->y + pad + ( col->cursor - col->first ) * lineH;
	}

	// keep the last columns on the screen
	int shift = x - ( ScreenWidth - 6 );
	if( shift < 0 )
		shift = 0;

	for( int c = 0; c < numCols; c++ )
	{
		cmenu_col_t *col = &cols[c];
		int items[CMENU_MAX_ITEMS];
		CMenu_Children( col->menu, items, CMENU_MAX_ITEMS );
		int cx = col->x - shift;
		if( cx + col->w < 0 )
			continue;

		gEngfuncs.pfnFillRGBABlend( cx, col->y, col->w, col->shown * lineH + pad * 2, 0, 0, 0, 180 );

		for( int i = col->first; i < col->first + col->shown; i++ )
		{
			int ly = col->y + pad + ( i - col->first ) * lineH;
			bool sel = i == col->cursor;

			if( sel )
			{
				if( col->active )
					gEngfuncs.pfnFillRGBABlend( cx + 1, ly - 1, col->w - 2, lineH, 255, 160, 0, 200 );
				else
					gEngfuncs.pfnFillRGBABlend( cx + 1, ly - 1, col->w - 2, lineH, 90, 90, 90, 200 );
			}

			if( sel || col->active )
				gEngfuncs.pfnDrawSetTextColor( 1.0f, 1.0f, 1.0f );
			else
				gEngfuncs.pfnDrawSetTextColor( 0.6f, 0.6f, 0.6f );
			gEngfuncs.pfnDrawConsoleString( cx + pad, ly, g_items[items[i]].text );
		}
	}
}
