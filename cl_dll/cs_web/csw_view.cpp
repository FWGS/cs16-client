// View lifetime, frame acquisition and drawing.

#include "csw_internal.h"
#include "csw_interface.h"
#include "csw_utils.h"

#include "triangleapi.h"
#include "render_api.h"
#include "draw_util.h"

#include <cstdio>

using csw::g;

bool CSW_Create( int w, int h, const char *url )
{
	if( !g.apiReady )
	{
		csw::Log( csw::Error, "library is not ready" );
		return false;
	}
	CUtlString m_szUrl = CUtlWeb::GetSafeURL( url );
	if( g.view )
	{
		g.api.load_url( g.view, m_szUrl.String() );
		return true;
	}

	if( w < 0 || h < 0 )
	{
		csw::Log( csw::Warn, "invalid view size: %dx%d", w, h );
		return false;
	}

	ServoViewConfig cfg = {};
	cfg.abi_version = CS_WEB_ABI_VERSION;
	cfg.width = (uint32_t)w;
	cfg.height = (uint32_t)h;
	cfg.url = m_szUrl.String();
	cfg.log = csw::Log;

	g.view = g.api.create( &cfg );
	g.viewW = (uint32_t)w;
	g.viewH = (uint32_t)h;

	return g.view != nullptr;
}

void CSW_Shutdown()
{
	if ( g.apiReady )
		g.api.shutdown();

    if ( g.tex )
        gRenderAPI.GL_FreeTexture( g.tex );

	g.view = nullptr;
    g.tex = 0;
    g.lastMx = g.lastMy = -1;
    g.sentPx = g.sentPy = -1.0f;
    g.texW = g.texH = 0;
    g.viewW = g.viewH = 0;
    g.rx1 = g.ry1 = g.rx2 = g.ry2 = 0.0f;
	g.hidpiSynced = 0;
}

void CSW_Destroy()
{
	if( !g.view )
		return;

	g.api.destroy( g.view );
	g.view = nullptr;

	if( g.tex )
		gRenderAPI.GL_FreeTexture( g.tex );

	g.tex = 0;
	g.lastMx = g.lastMy = -1;
	g.sentPx = g.sentPy = -1.0f;
	g.texW = g.texH = 0;
	g.viewW = g.viewH = 0;
	g.rx1 = g.ry1 = g.rx2 = g.ry2 = 0.0f;
	g.hidpiSynced = 0;
}

void CSW_SetVisible( bool visible )
{
    if ( !g.view )
        return;

    // if ( !visible && g.tex )
    // {
    //     gRenderAPI.GL_FreeTexture( g.tex );
    //     g.tex = 0;
    //     g.lastMx = g.lastMy = -1;
    //     g.sentPx = g.sentPy = -1.0f;
    //     g.texW = g.texH = 0;
    // }

    g.api.set_visible( g.view, visible );
}

bool CSW_Active()
{
	return g.view != nullptr;
}

void CSW_Frame()
{
	ServoViewFrame frame = {};

	csw::SyncDebug();

	if( !g.view )
		return;

	const float scale = g.cvHiDPIScale->value;

    if( scale != g.hidpiSynced )
	{
		g.hidpiSynced = scale;
		g.api.hidpi_scale( g.view, scale );
	}

    const int ret = g.api.acquire( g.view, &frame );

    if( ret < 0 )
	{
		csw::Log( csw::Error, "the view failed to start" );
		CSW_Destroy();
		return;
	}

	if( !ret || !frame.pixels )
		return;

	// new dimensions: a new texture, otherwise the old one is updated
	const bool recreate = !g.tex || frame.width != g.texW || frame.height != g.texH;
	int flags = TF_NOMIPMAP | TF_CLAMP;
	char name[32];

	if( recreate )
		g.texSerial++;
	else
		flags |= TF_UPDATE;

	snprintf( name, sizeof( name ), "*csw_%d", g.texSerial );

	const int tex = gRenderAPI.GL_CreateTexture( name, frame.width, frame.height, frame.pixels, (texFlags_t)flags );

	if( !recreate )
		return;

	if( g.tex )
		gRenderAPI.GL_FreeTexture( g.tex );

	g.tex = tex;
	g.texW = frame.width;
	g.texH = frame.height;
	csw::Log( csw::Debug, "texture %s created: %ux%u, id=%d", name, frame.width, frame.height, tex );
}

// w, h, posX, posY: real pixels
void CSW_Draw( float w, float h, float posX, float posY )
{
	g.rx1 = posX;
	g.ry1 = posY;
	g.rx2 = posX + w;
	g.ry2 = posY + h;

	if( !g.tex )
		return;

	gEngfuncs.pTriAPI->RenderMode( kRenderTransAlpha );
	gEngfuncs.pTriAPI->Color4ub( 255, 255, 255, 255 );
	gRenderAPI.GL_Bind( 0, g.tex );
	DrawUtils::Draw2DQuad( posX, posY, posX + w, posY + h );
}

void CSW_Resize( int w, int h )
{
	if( !g.view )
		return;

	if( w <= 0 || h <= 0 )
	{
		csw::Log( csw::Warn, "invalid resize: %dx%d", w, h );
		return;
	}

	g.api.resize( g.view, (uint32_t)w, (uint32_t)h );
	csw::Log( csw::Debug, "view resized: %dx%d", w, h );
	g.viewW = (uint32_t)w;
	g.viewH = (uint32_t)h;
}

void CSW_Reload()
{
	if( g.view )
		g.api.reload( g.view );
}

void CSW_LoadURL( const char *url )
{
	CUtlString m_szUrl = CUtlWeb::GetSafeURL( url );
	if( g.view )
		g.api.load_url( g.view, m_szUrl.String() );
}

void CSW_GoBack()
{
	if( g.view )
		g.api.go_back( g.view );
}

void CSW_GoForward()
{
	if( g.view )
		g.api.go_forward( g.view );
}