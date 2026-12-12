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
// MOTD.cpp
//
// for displaying a server-sent message of the day
//

#include "hud.h"
#include "cl_util.h"
#include "parsemsg.h"
#include "draw_util.h"
#include "keydefs.h"
#ifdef _CSWEB_ENABLE
#include "csw_interface.h"
#endif

#define MOTD_PAD          16
#define MOTD_BTN_W        144
#define MOTD_BTN_H        32
#define MOTD_BTN_GAP      24
#define MOTD_BTN_GAP_X    8     // gap between buttons in a row
#define MOTD_MARGIN       30
#define MOTD_TEXT_H       13
#define MOTD_TAP_SLOP     12    // real px, a touch that moves farther is a drag
#define MOTD_DRAG_PX_LINE 20.0f // real px of a drag per scrolled line
#define MOTD_TITLE_H      24    // server name line + spacing under it

// touchEventType of the engine
enum { MOTD_TOUCH_DOWN = 0, MOTD_TOUCH_UP = 1, MOTD_TOUCH_MOTION = 2 };

static const char *const g_szMotdBtnLabels[] = { "OK", "Back", "Forward", "Refresh" };

// On desktop the engine emulates touch with the mouse (Touch_KeyEvent):
// left button = finger 0, other buttons = finger 1, motion only while a button is held.
// On mobile finger 0 is a real finger, so this is a build-time choice.
#if defined( __ANDROID__ )
#define MOTD_MOUSE_INPUT 0
#else
#define MOTD_MOUSE_INPUT 1
#endif

static bool IsMouseFinger( int fingerID )
{
	return MOTD_MOUSE_INPUT != 0;
}

static void GetBrowserSize( int &w, int &h )
{
	static const int pts[2][4][2] =
	{
		{ { 640, 450 }, { 800, 590 }, { 1024, 760 }, { 1600, 960 } }, // ScreenWidth  -> width
		{ { 480, 400 }, { 600, 460 }, {  768, 600 }, { 1200, 850 } }  // ScreenHeight -> height
	};
	const int screen[2] = { ScreenWidth, ScreenHeight };
	int size[2];

	for( int i = 0; i < 2; i++ )
	{
		const int ( *p )[2] = pts[i];
		int k = 0;

		while( k < 2 && screen[i] > p[k + 1][0] ) // the last segment is extended
			k++;

		if( screen[i] <= p[0][0] )
			size[i] = p[0][1] * screen[i] / p[0][0];
		else
			size[i] = p[k][1] + ( screen[i] - p[k][0] ) * ( p[k + 1][1] - p[k][1] ) / ( p[k + 1][0] - p[k][0] );
	}

	w = max( 1, min( size[0], ScreenWidth  - MOTD_MARGIN * 2 - MOTD_PAD * 2 ) );
	h = max( 1, min( size[1], ScreenHeight - MOTD_MARGIN * 2 - MOTD_PAD * 2 - MOTD_TITLE_H - MOTD_BTN_GAP - MOTD_BTN_H ) );
}

int CHudMOTD :: Init( void )
{
	gHUD.AddHudElem( this );

	HOOK_MESSAGE( gHUD.m_MOTD, MOTD );
	HOOK_COMMAND( gHUD.m_MOTD, "cl_motd_openurl", OpenURL );
	HOOK_COMMAND( gHUD.m_MOTD, "cl_motd_close", Close );

	cl_motd_hide = CVAR_CREATE( "cl_motd_hide", "0", FCVAR_ARCHIVE ); // hide motd
	Deactivate();

	return 1;
}

int CHudMOTD :: VidInit( void )
{
	// Load sprites here
	return 1;
}

void CHudMOTD :: Deactivate( void )
{
	m_iFlags &= ~HUD_DRAW;
	m_szMOTD.Clear();
	m_bShow = false;
	m_iBrowserW = m_iBrowserH = 0;
	for( int i = 0; i < BTN_COUNT; i++ )
		m_iBtnX[i] = -10000; // until the first Draw
	m_iBtnY = -10000;
	m_iBtnW = 0;
	m_iPressBtn = -1;
	m_iFinger = -1;
	m_bMouse = false;

	if( g_iMobileAPIVersion )
		gMobileAPI.pfnTouchSetClientOnly( false );

#ifdef _CSWEB_ENABLE
	CSW_SetVisible( false );
#endif
}

int CHudMOTD::Activate( const char *url )
{
#ifdef _CSWEB_ENABLE
	GetBrowserSize( m_iBrowserW, m_iBrowserH );

	if( !CSW_Create( m_iBrowserW, m_iBrowserH, url ) )
		return 0;

	m_iFlags |= HUD_DRAW;
	m_bShow = true;

	strncpy( m_szTitle, gHUD.m_szServerName, sizeof( m_szTitle ) );
	if( g_iMobileAPIVersion )
		gMobileAPI.pfnTouchSetClientOnly( true );
	CSW_SetVisible( true );
	return 1;
#else
	return 0;
#endif
}

// x, y: real pixels (mouse or touch)
int CHudMOTD::ButtonAt( int x, int y ) const
{
	x = x * ScreenWidth / TrueWidth;
	y = y * ScreenHeight / TrueHeight;

	if( y < m_iBtnY || y >= m_iBtnY + MOTD_BTN_H )
		return -1;

	for( int i = 0; i < BTN_COUNT; i++ )
	{
		if( x >= m_iBtnX[i] && x < m_iBtnX[i] + m_iBtnW )
			return i;
	}

	return -1;
}

void CHudMOTD::ButtonAction( int btn )
{
	switch( btn )
	{
	case BTN_OK:
		Deactivate();
		break;
#ifdef _CSWEB_ENABLE
	case BTN_BACK:
		CSW_GoBack();
		break;
	case BTN_FORWARD:
		CSW_GoForward();
		break;
	case BTN_REFRESH:
		CSW_Reload();
		break;
#endif
	default:
		break;
	}
}

int CHudMOTD::KeyEvent( int down, int keynum )
{
	if( !m_bShow )
		return 1;

	if( keynum == K_ESCAPE )
	{
		if( down )
			Deactivate();
		return 0;
	}
	// tilde and F* keys skip
	if( keynum == 96 || ( keynum >= K_F1 && keynum <= K_F12 ) )
		return 1;

#ifdef _CSWEB_ENABLE
	return CSW_Key( down, keynum ) ? 0 : 1;
#else
	return 1;
#endif
}

// Touch (IN_ClientTouchEvent), x, y, dy are normalized to the screen.
// Tap = click, drag = scroll. Every touch is swallowed while the window is open.
int CHudMOTD::TouchEvent(
    int type,
    int fingerID,
    float x,
    float y,
    float dx,
    float dy )
{
    if( !m_bShow )
        return 0;
#ifdef _CSWEB_ENABLE
    // Normalized coordinates -> real screen pixels
    const int tx = (int)( x * TrueWidth );
    const int ty = (int)( y * TrueHeight );

    switch( type )
    {
    case MOTD_TOUCH_DOWN:
        if( m_iFinger != -1 )
            break;
		
		// mouse: only the left button (finger 0)
		if( IsMouseFinger( fingerID ) && fingerID != 0 )
			break;

        m_iFinger = fingerID;
		m_bMouse = IsMouseFinger( fingerID );
        m_iTouchX = tx;
        m_iTouchY = ty;
        m_bDragged = false;
        m_iPressBtn = ButtonAt( tx, ty );

		// mouse: press right away, so dragging selects
		if( m_bMouse && m_iPressBtn == -1 )
		{
			CSW_MouseMove( tx, ty );
			CSW_MouseButton( 0, true );
		}
        break;

    case MOTD_TOUCH_MOTION:
        if( fingerID != m_iFinger || m_iPressBtn != -1 )
            break;

		if( m_bMouse )
		{
			CSW_MouseMove( tx, ty );
			break;
		}
        {
            const int ox = tx - m_iTouchX;
            const int oy = ty - m_iTouchY;

            if( ox * ox + oy * oy > MOTD_TAP_SLOP * MOTD_TAP_SLOP )
                m_bDragged = true;
        }

        if( m_bDragged )
        {
            CSW_MouseMove( tx, ty );
            CSW_Scroll( dy * TrueHeight / MOTD_DRAG_PX_LINE );
        }
        break;

    case MOTD_TOUCH_UP:
		if( fingerID != m_iFinger )
			break;

		m_iFinger = -1;

		if( m_iPressBtn != -1 )
		{
			const int btn = m_iPressBtn;

			m_iPressBtn = -1;
			if( ButtonAt( tx, ty ) == btn )
				ButtonAction( btn );
		}
		else if( m_bMouse )
		{
			CSW_MouseMove( tx, ty );
			CSW_MouseButton( 0, false );
		}
		else if( !m_bDragged )
		{
			CSW_MouseMove( m_iTouchX, m_iTouchY );
			CSW_MouseButton( 0, true );
			CSW_MouseButton( 0, false );
		}
		m_bMouse = false;
		break;
    }

#endif
    return 1;
}

int CHudMOTD :: Draw( float flTime )
{
	gHUD.m_iNoConsolePrint &= ~( 1 << 1 );
	if( !m_bShow )
		return 1;

	if( cl_motd_hide->value )
	{
		Deactivate();
		return 1;
	}

#ifdef _CSWEB_ENABLE
	int bw, bh, mx, my;

	if( !CSW_Active() )
	{
		Deactivate();
		return 1;
	}

	GetBrowserSize( bw, bh );

	// the window size changed, the page stays loaded
	if( bw != m_iBrowserW || bh != m_iBrowserH )
	{
		CSW_Resize( bw, bh );
		m_iBrowserW = bw;
		m_iBrowserH = bh;
	}

	const int pw = bw + MOTD_PAD * 2;
	const int ph = bh + MOTD_PAD * 2 + MOTD_TITLE_H + MOTD_BTN_GAP + MOTD_BTN_H;
	const int px = ( ScreenWidth - pw ) / 2;
	const int py = ( ScreenHeight - ph ) / 2;
	const float sx = (float)TrueWidth / ScreenWidth;
	const float sy = (float)TrueHeight / ScreenHeight;

	m_iBtnW = max( 1, min( MOTD_BTN_W, ( bw - MOTD_BTN_GAP_X * 3 ) / 4 ) );
	m_iBtnY = py + ph - MOTD_PAD - MOTD_BTN_H;

	const int left = px + MOTD_PAD;
	const int midW = m_iBtnW * 2 + MOTD_BTN_GAP_X;

	m_iBtnX[BTN_OK]      = left;
	m_iBtnX[BTN_BACK]    = left + ( bw - midW ) / 2;
	m_iBtnX[BTN_FORWARD] = m_iBtnX[BTN_BACK] + m_iBtnW + MOTD_BTN_GAP_X;
	m_iBtnX[BTN_REFRESH] = left + bw - m_iBtnW;

	DrawUtils::DrawRectangle( px, py, pw, ph );
	DrawUtils::DrawHudString( left, py + MOTD_PAD, left + bw, m_szTitle, 255, 180, 0 );

	gEngfuncs.GetMousePosition( &mx, &my );

	// desktop: the cursor is free while the MOTD is open, pass it to the page
	// only when it moves, so it doesn't fight with the touch input
	if( m_iFinger == -1 && ( mx != m_iMouseX || my != m_iMouseY ))
	{
		m_iMouseX = mx;
		m_iMouseY = my;
		CSW_MouseMove( mx, my );
	}

	const int hotBtn = m_iPressBtn != -1 ? m_iPressBtn : ButtonAt( mx, my );

	for( int i = 0; i < BTN_COUNT; i++ )
	{
		const bool hot = ( i == hotBtn );
		const char *label = g_szMotdBtnLabels[i];

		DrawUtils::DrawRectangle( m_iBtnX[i], m_iBtnY, m_iBtnW, MOTD_BTN_H );
		DrawUtils::DrawHudString( m_iBtnX[i] + ( m_iBtnW - DrawUtils::HudStringLen( label ) ) / 2,
								  m_iBtnY + ( MOTD_BTN_H - MOTD_TEXT_H ) / 2, ScreenWidth, label,
								  255, hot ? 255 : 180, hot ? 255 : 0 );
	}

	// orange border aroud the web page
	const int pageY = py + MOTD_PAD + MOTD_TITLE_H;
	DrawUtils::DrawRectangle( left - 1, pageY - 1, bw + 2, bh + 2 );

	CSW_Draw( bw * sx, bh * sy, left * sx, ( py + MOTD_PAD + MOTD_TITLE_H ) * sy );
#endif
	return 1;
}

int CHudMOTD::MsgFunc_MOTD( const char *pszName, int iSize, void *pbuf )
{
	if( cl_motd_hide->value )
		return 1;

	if ( m_iFlags & HUD_DRAW )
	{
		Deactivate(); // clear the current MOTD in prep for this one
	}

	BufferReader reader( pszName, pbuf, iSize );

	int is_finished = reader.ReadByte();
	m_szMOTD.Append( reader.ReadString() );

	if( is_finished )
		Activate( m_szMOTD.String() );
	return 1;
}

void CHudMOTD::UserCmd_Close()
{
	Deactivate();
}

void CHudMOTD::UserCmd_OpenURL()
{
	if( gEngfuncs.Cmd_Argc() < 2 )
		return;

	Activate( gEngfuncs.Cmd_Argv( 1 ) );
}