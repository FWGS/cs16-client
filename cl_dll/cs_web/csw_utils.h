#pragma once

#include <utlstring.h>

class CUtlWeb
{
public:
    static bool IsAllowedURLScheme( const CUtlString &url );
    static bool IsBlockedURLScheme( const CUtlString &url );

    static CUtlString CreateHTMLDataURL( const CUtlString &html );
    static CUtlString GetBlockedURLPage();
    static CUtlString GetSteamProfileURL( const CUtlString &url );
    static CUtlString GetSafeURL( const char *url );
};