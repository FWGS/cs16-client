#include "csw_utils.h"

// Helpers functions for CSweb

bool CUtlWeb::IsAllowedURLScheme( const CUtlString &url )
{
    static const char *s_pSchemes[] =
    {
        "http://",
        "https://",
        "file://", // relative path doesn’t work, so it should be safe
        "about:",
        "data:",
        "blob:"
    };

    for( const char *pszScheme : s_pSchemes )
    {
        if( url.BStartsWithCaseless( pszScheme ) )
            return true;
    }

    return false;
}

bool CUtlWeb::IsBlockedURLScheme( const CUtlString &url )
{
    static const char *s_pSchemes[] =
    {
        "javascript:",
        "filesystem:",
        "ws://",
        "wss://",
        "mailto:",
        "tel:",
        "sms:",
        "geo:",
        "chrome:",
        "resource:",
        "view-source:",
        "intent:"
    };

    for( const char *pszScheme : s_pSchemes )
    {
        if( url.BStartsWithCaseless( pszScheme ) )
            return true;
    }

    return false;
}

CUtlString CUtlWeb::CreateHTMLDataURL( const CUtlString &html )
{
    CUtlString result( "data:text/html;charset=utf-8;base64," );

    result.AppendBase64(
        (const uint8_t *)html.String(),
        html.Length()
    );

    return result;
}

CUtlString CUtlWeb::GetBlockedURLPage()
{
    CUtlString html =
        "<!DOCTYPE html>"
        "<html>"
        "<head>"
        "<meta charset=\"utf-8\">"
        "<title>403 Forbidden</title>"
        "</head>"
        "<body style=\""
        "margin:0;"
        "padding:40px;"
        "background:#111;"
        "color:#ffb400;"
        "font:14px monospace;"
        "\">"
        "<h1>403 Forbidden</h1>"
        "<p>Navigation to this URL scheme is blocked.</p>"
        "</body>"
        "</html>";

    return CreateHTMLDataURL( html );
}

CUtlString CUtlWeb::GetSteamProfileURL( const CUtlString &url )
{
    static const char *s_pPrefix = "steam://";

    if( !url.BStartsWithCaseless( s_pPrefix ) )
        return "";

    const char *pszID = url.String() + strlen( s_pPrefix );

    // steamid64 must contains equal 17 digitals
    if( strlen( pszID ) != 17 )
        return "";

    for( int i = 0; i < 17; i++ )
    {
        if( pszID[i] < '0' || pszID[i] > '9' )
            return "";
    }
    
    CUtlString result( "https://steamcommunity.com/profiles/" );
    result.Append( pszID );
    
    return result;
}

CUtlString CUtlWeb::GetSafeURL( const char *url )
{
    if( !url )
        url = "";

    CUtlString head( url );
    head.TrimWhitespace();
    
    CUtlString steamURL = GetSteamProfileURL( head );
    if( !steamURL.IsEmpty() )
        return steamURL;

    if( IsAllowedURLScheme( head ) )
        return head;

    if( IsBlockedURLScheme( head ) )
        return GetBlockedURLPage();

    CUtlString html;

    if( head.Length() > 0 && head.String()[0] == '<' )
    {
        html = url;
    }
    else
    {
        CUtlString text( url );

        text.Replace( "&", "&amp;" );
        text.Replace( "<", "&lt;" );
        text.Replace( ">", "&gt;" );

        html =
            "<!DOCTYPE html>"
            "<html>"
            "<head><meta charset=\"utf-8\"></head>"
            "<body style=\""
            "margin:8px;"
            "background:#111;"
            "color:#ffb400;"
            "font:14px monospace;"
            "\">"
            "<pre style=\"white-space:pre-wrap;margin:0\">";

        html += text;
        html += "</pre></body></html>";
    }

    return CreateHTMLDataURL( html );
}