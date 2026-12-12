#pragma once

#define CSWEB_VERSION "0.0.1"

bool CSW_Init();
bool CSW_Create( int w, int h, const char *url );
void CSW_Shutdown();
void CSW_Destroy();
void CSW_SetVisible( bool visible );
bool CSW_Active();
void CSW_Reload();
void CSW_LoadURL( const char *url );
void CSW_GoBack();
void CSW_GoForward();
void CSW_Frame();
void CSW_Draw( float w, float h, float posX, float posY );
void CSW_Resize( int w, int h );
bool CSW_Key( int down, int keynum );
void CSW_MouseMove( int sx, int sy );
void CSW_MouseButton( int button, bool down );
void CSW_Scroll( float dy );