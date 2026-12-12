// Mouse / keyboard forwarding

#include "csw_internal.h"
#include "csw_interface.h"
#include "keydefs.h"

#include <cstring>

using csw::g;

static bool ToPage(float sx, float sy, float &px, float &py)
{
    if (!g.view || !g.viewW || g.rx2 <= g.rx1 || g.ry2 <= g.ry1)
        return false;

    if (sx < g.rx1 || sx > g.rx2 || sy < g.ry1 || sy > g.ry2)
        return false;

    px = (sx - g.rx1) / (g.rx2 - g.rx1) * (float)g.viewW;
    py = (sy - g.ry1) / (g.ry2 - g.ry1) * (float)g.viewH;
    return true;
}

// Numbering is shared with resolve_key() in rust/src/input.rs.
static int SpecialKey( int key )
{
	switch( key )
	{
	case K_ENTER: case K_KP_ENTER: return 1;
	case K_BACKSPACE: return 2;
	case K_TAB: return 3;
	case K_UPARROW: return 5;
	case K_DOWNARROW: return 6;
	case K_LEFTARROW: return 7;
	case K_RIGHTARROW: return 8;
	case K_HOME: return 9;
	case K_END: return 10;
	case K_PGUP: return 11;
	case K_PGDN: return 12;
	case K_INS: return 13;
	case K_DEL: return 14;
	}

	return 0;
}

// Engine key numbers are lowercase ASCII for printable keys. 
// US layout only.
static uint32_t PrintableKey( int key )
{
	static const char from[] = "`1234567890-=[]\\;',./";
	static const char to[]   = "~!@#$%^&*()_+{}|:\"<>?";
	const char *p;

	if( key < 32 || key > 126 )
		return 0;

	if( key >= 'a' && key <= 'z' )
		return ( g.shift != g.caps ) ? key - 'a' + 'A' : key;

	if( g.shift && ( p = strchr( from, key ) ) )
		return to[p - from];

	return key;
}

void CSW_MouseMove( int sx, int sy )
{
	float px, py;

	if( !g.view )
		return;

	g.lastMx = sx;
	g.lastMy = sy;

	if( !ToPage( sx, sy, px, py ) )
	{
		g.sentPx = g.sentPy = -1.0f; // outside of the page
		return;
	}

	// the page moves under a still cursor on resize, so compare page coordinates
	if( px == g.sentPx && py == g.sentPy )
		return;

	g.sentPx = px;
	g.sentPy = py;
	g.api.mouse_move( g.view, px, py );
}

void CSW_MouseButton( int button, bool down )
{
	float px, py;

	if( ToPage( g.lastMx, g.lastMy, px, py ) )
		g.api.mouse_button( g.view, button, down ? 1 : 0, px, py );
}

// Scrolls the page under the last CSW_MouseMove position, positive = up.
// csweb_scroll_scale applies to the wheel and to touch scrolling.
void CSW_Scroll( float dy )
{
	float px, py;

	if( ToPage( g.lastMx, g.lastMy, px, py ) )
		g.api.wheel( g.view, 0.0f, dy * ( g.cvScrollScale->value > 0.0f ? g.cvScrollScale->value : 1.0f ), px, py );
}

bool CSW_Key( int down, int key )
{
	if( key == K_SHIFT ) g.shift = down != 0;
	else if( key == K_CTRL ) g.ctrl = down != 0;
	else if( key == K_ALT ) g.alt = down != 0;
	else if( key == K_CAPSLOCK && down ) g.caps = !g.caps;

	if( key == K_MOUSE1 || key == K_MOUSE2 || key == K_MOUSE3 )
	{
		CSW_MouseButton( ( key == K_MOUSE1 ) ? 0 : ( key == K_MOUSE2 ) ? 2 : 1, down != 0 );
		return down != 0;
	}

	if( key == K_SHIFT || key == K_CTRL || key == K_ALT || key == K_CAPSLOCK )
		return true;

	if( key == K_MWHEELUP || key == K_MWHEELDOWN )
	{
		if( down )
			CSW_Scroll( key == K_MWHEELUP ? 15.0f : -15.0f );
		return true;
	}

	const uint32_t mods = ( g.shift ? 1u : 0u ) | ( g.ctrl ? 2u : 0u ) | ( g.alt ? 4u : 0u );
	const uint32_t cp = PrintableKey( key );
	const int special = cp ? 0 : SpecialKey( key );

	if( cp || special )
		g.api.key( g.view, down ? 1 : 0, cp, special, mods );

	return true;
}