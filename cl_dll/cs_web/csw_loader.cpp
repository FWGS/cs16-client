// Loads the CSWeb library (dlopen / LoadLibrary) and binds its symbols.

#include "csw_internal.h"
#include "csw_interface.h"

#include <cstdarg>
#include <cstdio>
#include <string>

#if defined( _WIN32 )
	#ifndef WIN32_LEAN_AND_MEAN
		#define WIN32_LEAN_AND_MEAN
	#endif
	#define HSPRITE WINDOWS_HSPRITE
	#include <windows.h>
	#undef HSPRITE
	#define CSW_LIB_SYM( h, n ) ( (void *)GetProcAddress( (HMODULE)( h ), n ) )
#else
	#include <dlfcn.h>
	#if defined( __ANDROID__ )
		#include <malloc.h> // M_BIONIC_SET_HEAP_TAGGING_LEVEL
	#endif
	#define CSW_LIB_SYM( h, n ) dlsym( h, n )
#endif

#if defined( __ANDROID__ ) && defined( __aarch64__ )
	#define CSWEB_LIB_FILE "libcsweb_android_arm64.so"
#elif defined( __ANDROID__ ) && defined( __arm__ )
	#define CSWEB_LIB_FILE "libcsweb_android_armv7.so"
#elif defined( __ANDROID__ ) && defined( __x86_64__ )
	#define CSWEB_LIB_FILE "libcsweb_android_amd64.so"
#elif defined( __ANDROID__ ) && defined( __i386__ )
	#define CSWEB_LIB_FILE "libcsweb_android_i686.so"
#elif defined( _WIN64 )
	#define CSWEB_LIB_FILE "csweb_amd64.dll"
#elif defined( _WIN32 )
	#define CSWEB_LIB_FILE "csweb.dll"
#elif defined( __APPLE__ ) && defined( __aarch64__ )
	#define CSWEB_LIB_FILE "csweb_arm64.dylib"
#elif defined( __APPLE__ ) && defined( __x86_64__ )
	#define CSWEB_LIB_FILE "csweb_amd64.dylib"
#elif defined( __linux__ ) && defined( __aarch64__ )
	#define CSWEB_LIB_FILE "csweb_arm64.so"
#elif defined( __linux__ ) && defined( __x86_64__ )
	#define CSWEB_LIB_FILE "csweb_amd64.so"
#elif defined( __linux__ ) && defined( __arm__ )
	#define CSWEB_LIB_FILE "csweb_arm.so"
#elif defined( __linux__ ) && defined( __i386__ )
	#define CSWEB_LIB_FILE "csweb.so"
#else
	#error "Unsupported platform or architecture"
#endif

namespace csw
{

State g;

void Log( int level, const char *fmt, ... )
{
	static const char *const tags[] = { "", "^5debug^7: ", "^3warning^7: ", "^1error^7: ", "^1PANIC^7: " };
	char text[2048];
	va_list args;

	if( level < Info || level > Panic )
		level = Debug;

	// HACK: g.apiReady = false help to view logs on load stage when csweb_debug doesn't load by engine
    if( g.apiReady && level != Info && ( !g.cvDebug || !g.cvDebug->value ) )
        return;

	va_start( args, fmt );
	vsnprintf( text, sizeof( text ), fmt, args );
	va_end( args );

	gEngfuncs.Con_Printf( "CSWeb: %s%s\n", tags[level], text );
}

void SyncDebug()
{
	const int level = g.cvDebug ? (int)g.cvDebug->value : 0;

	if( !g.apiReady || level == g.debugSynced )
		return;

	g.debugSynced = level;
	g.api.set_debug_level( level );
}

}

// find the csweb library
static std::string ModuleDir()
{
	std::string path;
#if defined( _WIN32 )
	HMODULE mod = nullptr;
	char buf[MAX_PATH] = {};

	if( GetModuleHandleExA( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			(LPCSTR)&ModuleDir, &mod ) && GetModuleFileNameA( mod, buf, MAX_PATH ) )
		path = buf;

	const size_t slash = path.find_last_of( "\\/" );
#else
	Dl_info info;

	if( dladdr( (void *)&ModuleDir, &info ) && info.dli_fname )
		path = info.dli_fname;

	const size_t slash = path.rfind( '/' );
#endif
	return slash != std::string::npos ? path.substr( 0, slash ) : std::string( "." );
}

void CSW_Init()
{
	using csw::g;

	if( g.lib ) // loaded already, or a previous attempt failed
		return;

	CVAR_CREATE( "csweb_version", CSWEB_VERSION, 0 );
	g.cvDebug = CVAR_CREATE( "csweb_debug", "0", FCVAR_ARCHIVE );
	g.cvScrollScale = CVAR_CREATE( "csweb_scroll_scale", "1", FCVAR_ARCHIVE );
    g.cvHiDPIScale = CVAR_CREATE( "csweb_hidpi_scale", "1", FCVAR_ARCHIVE );
    g.developer = CVAR_GET_FLOAT( "developer" );


	const std::string dir = ModuleDir();
	const std::string path = dir + "/" + CSWEB_LIB_FILE;

	csw::Log( csw::Debug, "loading: %s", path.c_str() );

#if defined( _WIN32 )
	SetDllDirectoryA( dir.c_str() );
	g.lib = (void *)LoadLibraryExA( path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS );

	if( !g.lib )
	{
		csw::Log( csw::Error, "LoadLibrary(%s) failed, error %lu", path.c_str(), GetLastError() );
		return;
	}
#else
#if defined( __ANDROID__ )
	// the library needs the shared C++ runtime
	const std::string cxxPath = dir + "/libc++_shared.so";

	if( !dlopen( cxxPath.c_str(), RTLD_NOW | RTLD_GLOBAL ) )
	{
		csw::Log( csw::Error, "dlopen(%s) failed: %s", cxxPath.c_str(), dlerror() );
		return;
	}
#endif
	g.lib = dlopen( path.c_str(), RTLD_NOW | RTLD_LOCAL );

	if( !g.lib )
	{
		csw::Log( csw::Error, "dlopen(%s) failed: %s", path.c_str(), dlerror() );
		return;
	}
#endif

#define BIND( field, sym ) \
	do \
	{ \
		g.api.field = reinterpret_cast<decltype( g.api.field )>( CSW_LIB_SYM( g.lib, sym ) ); \
		if( !g.api.field ) \
		{ \
			csw::Log( csw::Error, "missing symbol %s", sym ); \
			return; \
		} \
	} while( 0 )

	BIND( abi_version, "cs_web_abi_version" );
	BIND( set_debug_level, "cs_web_set_debug_level" );
	BIND( create, "cs_web_create" );
	BIND( shutdown, "cs_web_shutdown" );
	BIND( destroy, "cs_web_destroy" );
	BIND( set_visible, "cs_web_set_visible" );
	BIND( resize, "cs_web_resize" );
    BIND( reload, "cs_web_reload" );
	BIND( load_url, "cs_web_load_url" );
	BIND( acquire, "cs_web_acquire" );
	BIND( mouse_move, "cs_web_mouse_move" );
	BIND( mouse_button, "cs_web_mouse_button" );
	BIND( wheel, "cs_web_wheel" );
	BIND( key, "cs_web_key" );
    BIND( hidpi_scale, "cs_web_hidpi_scale" );

#undef BIND

	if( g.api.abi_version() != CS_WEB_ABI_VERSION )
	{
		csw::Log( csw::Error, "ABI mismatch: library: %u, client: %u", g.api.abi_version(), (unsigned)CS_WEB_ABI_VERSION );
		return;
	}

	g.apiReady = true;

#if defined( __ANDROID__ ) && defined( __aarch64__ )
	// SpiderMonkey cannot hold tagged heap pointers, so tagging must be off. Also needs
	// android:allowNativeHeapPointerTagging="false" in the engine's AndroidManifest.xml.
	typedef int ( *mallopt_fn )( int, int );
	mallopt_fn mallopt = (mallopt_fn)dlsym( RTLD_DEFAULT, "mallopt" );

	if( mallopt )
		csw::Log( csw::Warn, "heap tagging off: %d", mallopt( M_BIONIC_SET_HEAP_TAGGING_LEVEL, M_HEAP_TAGGING_LEVEL_NONE ) );
#endif

	csw::Log( csw::Info, "^2library loaded^7 ABI ver. %u", (unsigned)CS_WEB_ABI_VERSION );
	csw::SyncDebug();
}