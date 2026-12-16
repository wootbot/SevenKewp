// input_psp.cpp - the PSP's input, in place of inputw32.cpp (Win32/SDL mouse and joystick)
//
// The engine reads the buttons and the stick and hands the client the moves and the view
// turns (IN_ClientMoveEvent, IN_ClientLookEvent), like Xash3D FWGS's mobile ports. Based
// on hlsdk-portable's input_xash3d.cpp.

#include "hud.h"
#include "cl_util.h"
#include "usercmd.h"
#include "cvardef.h"
#include "kbutton.h"
#include "keydefs.h"
#include "Exports.h"

#ifndef PITCH
#define PITCH 0
#define YAW 1
#endif

cvar_t *sensitivity;
cvar_t *in_joystick;

extern kbutton_t in_speed;
extern kbutton_t in_forward;
extern kbutton_t in_back;
extern kbutton_t in_moveleft;
extern kbutton_t in_moveright;

extern cvar_t *cl_pitchdown;
extern cvar_t *cl_pitchup;
extern cvar_t *cl_sidespeed;
extern cvar_t *cl_forwardspeed;
extern cvar_t *cl_movespeedkey;
static cvar_t *cl_laddermode;

int CL_IsDead( void );
Vector dead_viewangles( 0, 0, 0 );

// what the rest of the client reads from the PC input code
int g_iVisibleMouse = 0;
int mouseactive = 1;

static float ac_forwardmove, ac_sidemove, rel_yaw, rel_pitch;
static int ac_movecount;

bool IN_UseRawInput( void ) { return false; }
float IN_GetMouseSensitivity( void ) { return sensitivity ? sensitivity->value : 1.0f; }
void IN_GetMousePos( int *mx, int *my ) { *mx = *my = 0; }
void IN_ResetMouse( void ) {}
void IN_ResetRelativeMouseState( void ) {}
void UndoOrCaptureMouse( void ) {}

#define F ( 1U << 0 ) // forward
#define B ( 1U << 1 ) // back
#define L ( 1U << 2 ) // left
#define R ( 1U << 3 ) // right
#define T ( 1U << 4 ) // forward stop
#define S ( 1U << 5 ) // side stop
#define BUTTON_DOWN 1

// the stick presses the move buttons too, for the code that reads them (ladders, the HUD)
static void IN_ToggleButtons( float forwardmove, float sidemove )
{
	static unsigned int moveflags = T | S;

	if( forwardmove )
		moveflags &= ~T;
	else if( !( moveflags & T ))
	{
		in_forward.state &= ~BUTTON_DOWN;
		in_back.state &= ~BUTTON_DOWN;
		moveflags |= T;
	}

	if( sidemove )
		moveflags &= ~S;
	else if( !( moveflags & S ))
	{
		in_moveleft.state &= ~BUTTON_DOWN;
		in_moveright.state &= ~BUTTON_DOWN;
		moveflags |= S;
	}

	if( forwardmove > 0.7f && !( moveflags & F )) { moveflags |= F; in_forward.state |= BUTTON_DOWN; }
	if( forwardmove < 0.7f && ( moveflags & F )) { moveflags &= ~F; in_forward.state &= ~BUTTON_DOWN; }
	if( forwardmove < -0.7f && !( moveflags & B )) { moveflags |= B; in_back.state |= BUTTON_DOWN; }
	if( forwardmove > -0.7f && ( moveflags & B )) { moveflags &= ~B; in_back.state &= ~BUTTON_DOWN; }
	if( sidemove > 0.9f && !( moveflags & R )) { moveflags |= R; in_moveright.state |= BUTTON_DOWN; }
	if( sidemove < 0.9f && ( moveflags & R )) { moveflags &= ~R; in_moveright.state &= ~BUTTON_DOWN; }
	if( sidemove < -0.9f && !( moveflags & L )) { moveflags |= L; in_moveleft.state |= BUTTON_DOWN; }
	if( sidemove > -0.9f && ( moveflags & L )) { moveflags &= ~L; in_moveleft.state &= ~BUTTON_DOWN; }
}

extern "C" void CL_DLLEXPORT IN_ClientMoveEvent( float forwardmove, float sidemove )
{
	ac_forwardmove += forwardmove;
	ac_sidemove += sidemove;
	ac_movecount++;
}

extern "C" void CL_DLLEXPORT IN_ClientLookEvent( float relyaw, float relpitch )
{
	rel_yaw += relyaw;
	rel_pitch += relpitch;
}

// turn the view and add the moves to the command
void IN_Move( float frametime, usercmd_t *cmd )
{
	Vector viewangles;
	bool fLadder = false;

	if( gHUD.m_iIntermission )
		return;

	if( cl_laddermode->value != 2 )
	{
		cl_entity_t *pplayer = gEngfuncs.GetLocalPlayer();
		if( pplayer )
			fLadder = pplayer->curstate.movetype == MOVETYPE_FLY;
	}

	if( CL_IsDead( ))
		viewangles = dead_viewangles;
	else
		gEngfuncs.GetViewAngles( viewangles );

	const float sens = gHUD.GetSensitivity() != 0 ? gHUD.GetSensitivity() : sensitivity->value;
	rel_yaw *= sens;
	rel_pitch *= sens;

	// the scoreboard is up: the stick scrolls it and doesn't turn the view
	if( gHUD.m_Scoreboard.m_iShowscoresHeld )
	{
		gHUD.m_Scoreboard.m_flScroll += rel_pitch * 2.0f;
		rel_yaw = rel_pitch = 0.0f;
	}

	viewangles[YAW] += rel_yaw;
	if( fLadder )
	{
		if( cl_laddermode->value == 1 )
			viewangles[YAW] -= ac_sidemove * 5;
		ac_sidemove = 0;
	}
	if( gHUD.m_MOTD.m_bShow ) // the MOTD box is up: the stick scrolls it
		gHUD.m_MOTD.scroll += rel_pitch;
	else
		viewangles[PITCH] += rel_pitch;

	if( viewangles[PITCH] > cl_pitchdown->value )
		viewangles[PITCH] = cl_pitchdown->value;
	if( viewangles[PITCH] < -cl_pitchup->value )
		viewangles[PITCH] = -cl_pitchup->value;

	// while dead the angles change only here, not on the server
	if( !CL_IsDead( ))
		gEngfuncs.SetViewAngles( viewangles );
	dead_viewangles = viewangles;

	if( ac_movecount )
	{
		IN_ToggleButtons( ac_forwardmove / ac_movecount, ac_sidemove / ac_movecount );

		if( ac_forwardmove )
			cmd->forwardmove = ac_forwardmove * cl_forwardspeed->value / ac_movecount;
		if( ac_sidemove )
			cmd->sidemove = ac_sidemove * cl_sidespeed->value / ac_movecount;
		if(( in_speed.state & 1 ) && ( ac_sidemove || ac_forwardmove ))
		{
			cmd->forwardmove *= cl_movespeedkey->value;
			cmd->sidemove *= cl_movespeedkey->value;
		}
	}

	ac_sidemove = ac_forwardmove = rel_pitch = rel_yaw = 0;
	ac_movecount = 0;
}

extern "C" void CL_DLLEXPORT IN_MouseEvent( int mstate )
{
	static int mouse_oldbuttonstate;

	for( int i = 0; i < 5; i++ )
	{
		if(( mstate & ( 1 << i )) && !( mouse_oldbuttonstate & ( 1 << i )))
			gEngfuncs.Key_Event( K_MOUSE1 + i, 1 );
		if( !( mstate & ( 1 << i )) && ( mouse_oldbuttonstate & ( 1 << i )))
			gEngfuncs.Key_Event( K_MOUSE1 + i, 0 );
	}

	mouse_oldbuttonstate = mstate;
}

extern "C" void CL_DLLEXPORT IN_ClearStates( void ) {}
extern "C" void CL_DLLEXPORT IN_ActivateMouse( void ) {}
extern "C" void CL_DLLEXPORT IN_DeactivateMouse( void ) {}
extern "C" void CL_DLLEXPORT IN_Accumulate( void ) {}
void IN_Commands( void ) {}
void IN_Shutdown( void ) {}

static void Force_CenterView_f( void )
{
	Vector viewangles;

	if( !CL_IsDead( ))
	{
		gEngfuncs.GetViewAngles( viewangles );
		viewangles[PITCH] = 0;
		gEngfuncs.SetViewAngles( viewangles );
	}
}

void IN_Init( void )
{
	sensitivity = gEngfuncs.pfnRegisterVariable( "sensitivity", "3", FCVAR_ARCHIVE );
	in_joystick = gEngfuncs.pfnRegisterVariable( "joystick", "0", FCVAR_ARCHIVE );
	cl_laddermode = gEngfuncs.pfnRegisterVariable( "cl_laddermode", "2", FCVAR_ARCHIVE );
	gEngfuncs.pfnAddCommand( "force_centerview", Force_CenterView_f );
	ac_forwardmove = ac_sidemove = rel_yaw = rel_pitch = 0;
}
