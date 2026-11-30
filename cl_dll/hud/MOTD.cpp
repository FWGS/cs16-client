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
#define MOTD_MARGIN       30
#define MOTD_TEXT_H       13
#define MOTD_TAP_SLOP     12    // real px, a touch that moves farther is a drag
#define MOTD_DRAG_PX_LINE 20.0f // real px of a drag per scrolled line

// touchEventType of the engine
enum { MOTD_TOUCH_DOWN = 0, MOTD_TOUCH_UP = 1, MOTD_TOUCH_MOTION = 2 };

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
	h = max( 1, min( size[1], ScreenHeight - MOTD_MARGIN * 2 - MOTD_PAD * 2 - MOTD_BTN_GAP - MOTD_BTN_H ) );
}

int CHudMOTD :: Init( void )
{
	gHUD.AddHudElem( this );

	HOOK_MESSAGE( gHUD.m_MOTD, MOTD );
	HOOK_COMMAND( gHUD.m_MOTD, "cl_motd_openurl", OpenURL );
	HOOK_COMMAND( gHUD.m_MOTD, "cl_motd_close", Close );
	HOOK_COMMAND( gHUD.m_MOTD, "cl_motd_refresh", Refresh );

	cl_motd_hide = CVAR_CREATE( "cl_motd_hide", "0", FCVAR_ARCHIVE ); // hide motd
	Reset();

	return 1;
}

int CHudMOTD :: VidInit( void )
{
	// Load sprites here
	return 1;
}

void CHudMOTD :: Reset( void )
{
	m_iFlags &= ~HUD_DRAW;
	m_szMOTD.Clear();
	m_bShow = false;
	m_iBrowserW = m_iBrowserH = 0;
	m_iBtnX = m_iBtnY = -10000; // until the first Draw
	m_iFinger = -1;

	if( g_iMobileAPIVersion )
		gMobileAPI.pfnTouchSetClientOnly( false );

#ifdef _CSWEB_ENABLE
	CSW_SetVisible( false );
#endif
}

void CHudMOTD::UserCmd_Close()
{
	Reset();
}

void CHudMOTD::UserCmd_OpenURL()
{
	if( gEngfuncs.Cmd_Argc() < 2 )
		return;

	CreateBrowser( gEngfuncs.Cmd_Argv( 1 ) );
}

void CHudMOTD::UserCmd_Refresh()
{
#ifdef _CSWEB_ENABLE
	if( m_bShow )
		CSW_Reload();
#endif
}

bool CHudMOTD::CreateBrowser( const char *url )
{
	Reset();

#ifdef _CSWEB_ENABLE
	GetBrowserSize( m_iBrowserW, m_iBrowserH );

	if( !CSW_Create( m_iBrowserW, m_iBrowserH, url ) )
		return false;

	m_iFlags |= HUD_DRAW;
	m_bShow = true;

	if( g_iMobileAPIVersion )
		gMobileAPI.pfnTouchSetClientOnly( true );
	CSW_SetVisible( true );
	return true;
#else
	return false;
#endif
}

// x, y: real pixels (mouse or touch)
bool CHudMOTD::OverButton( int x, int y ) const
{
	x = x * ScreenWidth / TrueWidth;
	y = y * ScreenHeight / TrueHeight;

	return x >= m_iBtnX && x < m_iBtnX + MOTD_BTN_W &&
	       y >= m_iBtnY && y < m_iBtnY + MOTD_BTN_H;
}

int CHudMOTD::KeyEvent( int down, int keynum )
{
	if( !m_bShow )
		return 1;

	if( keynum == K_ESCAPE )
	{
		if( down )
			Reset();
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
bool CHudMOTD::TouchEvent(
    int type,
    int fingerID,
    float x,
    float y,
    float dx,
    float dy )
{
    if( !m_bShow )
        return false;

#ifdef _CSWEB_ENABLE

    // Normalized coordinates -> real screen pixels
    const int tx = (int)( x * TrueWidth );
    const int ty = (int)( y * TrueHeight );

    switch( type )
    {
    case MOTD_TOUCH_DOWN:
        if( m_iFinger != -1 )
            break;

        m_iFinger = fingerID;
        m_iTouchX = tx;
        m_iTouchY = ty;
        m_bDragged = false;
        m_bOnButton = OverButton( tx, ty );
        break;

    case MOTD_TOUCH_MOTION:
        if( fingerID != m_iFinger || m_bOnButton )
            break;

        {
            const int ox = tx - m_iTouchX;
            const int oy = ty - m_iTouchY;

            if( ox * ox + oy * oy >
                MOTD_TAP_SLOP * MOTD_TAP_SLOP )
                m_bDragged = true;
        }

        if( m_bDragged )
        {
            CSW_MouseMove( tx, ty );
            CSW_Scroll(
                dy * TrueHeight / MOTD_DRAG_PX_LINE
            );
        }
        break;

    case MOTD_TOUCH_UP:
        if( fingerID != m_iFinger )
            break;

        m_iFinger = -1;

        if( m_bOnButton )
        {
            if( OverButton( tx, ty ) )
                Reset();
        }
        else if( !m_bDragged )
        {
            CSW_MouseMove( m_iTouchX, m_iTouchY );
            CSW_MouseButton( 0, true );
            CSW_MouseButton( 0, false );
        }
        break;
    }

#endif

    return true;
}

int CHudMOTD :: Draw( float flTime )
{
	gHUD.m_iNoConsolePrint &= ~( 1 << 1 );
	if( !m_bShow )
		return 1;

	if( cl_motd_hide->value )
	{
		Reset();
		return 1;
	}

#ifdef _CSWEB_ENABLE
	int bw, bh, mx, my;

	if( !CSW_Active() )
	{
		Reset();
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
	const int ph = bh + MOTD_PAD * 2 + MOTD_BTN_GAP + MOTD_BTN_H;
	const int px = ( ScreenWidth - pw ) / 2;
	const int py = ( ScreenHeight - ph ) / 2;
	const float sx = (float)TrueWidth / ScreenWidth;
	const float sy = (float)TrueHeight / ScreenHeight;

	m_iBtnX = px + MOTD_PAD;
	m_iBtnY = py + ph - MOTD_PAD - MOTD_BTN_H;

	DrawUtils::DrawRectangle( px, py, pw, ph );
	DrawUtils::DrawRectangle( m_iBtnX, m_iBtnY, MOTD_BTN_W, MOTD_BTN_H );

	const bool hot = g_iMobileAPIVersion ? ( m_iFinger != -1 && m_bOnButton ) : OverButton( mx, my );

	DrawUtils::DrawHudString( m_iBtnX + ( MOTD_BTN_W - DrawUtils::HudStringLen( "OK" ) ) / 2,
							  m_iBtnY + ( MOTD_BTN_H - MOTD_TEXT_H ) / 2, ScreenWidth, "OK",
							  255, hot ? 255 : 180, hot ? 255 : 0 );

	CSW_Draw( bw * sx, bh * sy, ( px + MOTD_PAD ) * sx, ( py + MOTD_PAD ) * sy );
#endif
	return 1;
}

int CHudMOTD::MsgFunc_MOTD( const char *pszName, int iSize, void *pbuf )
{
	if( cl_motd_hide->value )
		return 1;

	if ( m_iFlags & HUD_DRAW )
	{
		Reset(); // clear the current MOTD in prep for this one
	}


	BufferReader reader( pszName, pbuf, iSize );

	int is_finished = reader.ReadByte();
	m_szMOTD.Append( reader.ReadString() );

#ifdef _CSWEB_ENABLE
	if( is_finished )
	{
		CUtlString head( m_szMOTD ), html, url;

		head.TrimWhitespace();

		if( head.BStartsWithCaseless( "http://" ) \
			|| head.BStartsWithCaseless( "https://" ) )
		{
			url = head;
		}
		else
		{
			if( head.String()[0] == '<' )
			{
				html = m_szMOTD; // raw HTML
			}
			else
			{
				// plain text in an escaped <pre>
				CUtlString text( m_szMOTD );

				text.Replace( "&", "&amp;" ); // '&' first
				text.Replace( "<", "&lt;" );
				text.Replace( ">", "&gt;" );

				html = "<!DOCTYPE html><meta charset=\"utf-8\">"
					"<body style=\"margin:8px;background:#111;color:#ffb400;font:14px monospace\">"
					"<pre style=\"white-space:pre-wrap;margin:0\">";
				html += text;
				html += "</pre></body>";
			}

			url = "data:text/html;charset=utf-8;base64,";
			url.AppendBase64( (const uint8_t *)html.String(), html.Length() );
		}

		CreateBrowser( url.String() );
	}
#endif
	return 1;
}