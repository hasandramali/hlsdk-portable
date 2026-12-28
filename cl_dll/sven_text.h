#ifndef SVEN_CLIENT_TEXT_H
#define SVEN_CLIENT_TEXT_H

#include "cl_dll.h"
#include "sven_text_api.h"

static inline bool SvenNativeText( const char *text, int xpos, int ypos, int height,
	const unsigned char *color, const int *clip, int mode, int *width, int *tall )
{
	if( !gMobileEngfuncs || !gMobileEngfuncs->pfnGetNativeObject ) return false;
	const sven_text_api_t *api = (const sven_text_api_t *)
		gMobileEngfuncs->pfnGetNativeObject( SVEN_TEXT_INTERFACE );
	return api && api->version == 1 && api->size >= sizeof( *api ) && api->text &&
		api->text( text, xpos, ypos, height, color, clip, mode, width, tall );
}

#endif
