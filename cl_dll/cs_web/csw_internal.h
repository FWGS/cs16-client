#pragma once

// Internal CSWeb header: shared state of the client-side glue.

#include "hud.h"
#include "cl_util.h"
#include "csw_view.h" // 3rdparty/csweb
#include <cstdint>

namespace csw
{

struct Api
{
	uint32_t   ( *abi_version )();
	ServoView *( *create )( const ServoViewConfig * );
	void       ( *shutdown )();
	void       ( *destroy )( ServoView * );
	void       ( *set_visible )( ServoView *, bool );
	void       ( *resize )( ServoView *, uint32_t, uint32_t );
    void       ( *reload )( ServoView * );
	void       ( *load_url )( ServoView *, const char * );
	void       ( *go_back )( ServoView * );
	void       ( *go_forward )( ServoView * );
	int        ( *acquire )( ServoView *, ServoViewFrame * );
	void       ( *mouse_move )( ServoView *, float, float );
	void       ( *mouse_button )( ServoView *, int, int, float, float );
	void       ( *wheel )( ServoView *, float, float, float, float );
	void       ( *key )( ServoView *, int, uint32_t, int, uint32_t );
    void       ( *hidpi_scale )( ServoView *, float );
	void       ( *set_debug_level )( int );
};

struct State
{
	// loader
	Api        api = {};
	bool       apiReady = false; // symbols bound, ABI checked
	void      *lib = nullptr;    // never unloaded: Servo threads outlive any view
	ServoView *view = nullptr;

	// cvars
	cvar_t *cvDebug = nullptr;       // 0 = info only, 1 = everything
	cvar_t *cvScrollScale = nullptr;
    cvar_t *cvHiDPIScale = nullptr;
    float   developer = 0;
	float   hidpiSynced = 0.0f; // last scale sent to the view
	int     debugSynced = -1;

	// render
	int      tex = 0;
	uint32_t texW = 0, texH = 0;
	uint32_t viewW = 0, viewH = 0; // size asked from the library = page coordinate range
	int      texSerial = 0;
	float    rx1 = 0, ry1 = 0, rx2 = 0, ry2 = 0; // page rect, real pixels

	// input
	int   lastMx = -1, lastMy = -1;       // last cursor position
	float sentPx = -1.0f, sentPy = -1.0f; // last position sent to the page
	bool  shift = false, ctrl = false, alt = false, caps = false;
};

extern State g; // csw_loader.cpp

// Same numbers as LogLevel in rust/src/console.rs.
enum { Info, Debug, Warn, Error, Panic };

// Info is always printed, the rest only with csweb_debug 1.
// Also the log callback of the rust library (ServoViewConfig::log).
void Log( int level, const char *fmt, ... );

// Pushes csweb_debug to the rust library when it changes.
void SyncDebug();

}