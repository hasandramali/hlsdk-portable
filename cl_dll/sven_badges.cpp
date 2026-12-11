#include "hud.h"
#include "cl_util.h"
#include "sven_badges.h"
#include "../common/sven_badges.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#if USE_VGUI
#include "vgui_TeamFortressViewport.h"
#endif

static struct
{
	char name[128];
	char unique[16];
	bool hasUnique;
	bool valid;
} s_BadgePlayers[MAX_PLAYERS + 1];
static unsigned int s_ServerByte, s_ServerLong;
static char s_ServerString[44];
static char s_ServerName[128];

void SvenBadges_Reset( void )
{
	memset( s_BadgePlayers, 0, sizeof( s_BadgePlayers ) );
	for( int player = 1; player <= MAX_PLAYERS; ++player )
		g_PlayerExtraInfo[player].privilege = 0;
}

void SvenBadges_ServerInfo( const void *message, int length )
{
	const unsigned char *bytes = (const unsigned char *)message;
	if( !bytes || length < 6 || length > 49 || bytes[length - 1] != 0 ||
		memchr( bytes + 5, 0, length - 6 ) )
		return;
	const unsigned int serverLong = (uint32_t)bytes[1] | (uint32_t)bytes[2] << 8 |
		(uint32_t)bytes[3] << 16 | (uint32_t)bytes[4] << 24;
	if( s_ServerByte == bytes[0] && s_ServerLong == serverLong &&
		!strcmp( s_ServerString, (const char *)bytes + 5 ) )
		return;
	SvenBadges_Reset();
	s_ServerByte = bytes[0];
	s_ServerLong = serverLong;
	memcpy( s_ServerString, bytes + 5, length - 5 );
}

void SvenBadges_ServerName( const void *message, int length )
{
	if( !message || length <= 0 || length > SVEN_BADGE_MAX_MESSAGE )
		return;
	const char *name = (const char *)message;
	const char *end = (const char *)memchr( name, 0, length );
	if( !end || end != name + length - 1 )
		return;
	char bounded[sizeof( s_ServerName )];
	size_t count = (size_t)(end - name);
	if( count >= sizeof( bounded ) ) count = sizeof( bounded ) - 1;
	memcpy( bounded, name, count );
	bounded[count] = 0;
	if( strcmp( s_ServerName, bounded ) )
	{
		SvenBadges_Reset();
		memcpy( s_ServerName, bounded, count + 1 );
	}
}

void SvenBadges_Validate( int player )
{
	if( player < 1 || player > MAX_PLAYERS || !s_BadgePlayers[player].valid )
		return;
	hud_player_info_t info = {};
	char unique[16] = {};
	GetPlayerInfo( player, &info );
	const bool hasUnique = gEngfuncs.GetPlayerUniqueID && gEngfuncs.GetPlayerUniqueID( player, unique );
	if( !info.name || strcmp( info.name, s_BadgePlayers[player].name ) ||
		hasUnique != s_BadgePlayers[player].hasUnique ||
		(hasUnique && memcmp( unique, s_BadgePlayers[player].unique, sizeof( unique ) )) )
	{
		g_PlayerExtraInfo[player].privilege = 0;
		s_BadgePlayers[player].valid = false;
	}
}

void SvenBadges_Receive( const void *message, int length )
{
#if USE_VGUI
	if( !gViewPort || !s_ServerByte || !s_ServerLong ||
		!s_ServerString[0] || !gMobileEngfuncs || !gMobileEngfuncs->pfnGetNativeObject ||
		!message || length <= 0 || length > SVEN_BADGE_MAX_MESSAGE )
		return;
	const char *serverName = s_ServerName[0] ? s_ServerName : gViewPort->m_szServerName;
	if( !serverName[0] )
		return;
	const sven_badge_api_t *api = (const sven_badge_api_t *)
		gMobileEngfuncs->pfnGetNativeObject( SVEN_BADGE_API_NAME );
	if( !api || api->size != sizeof( *api ) || api->version != 1 || !api->decode )
		return;
	const char *level = gEngfuncs.pfnGetLevelName();
	char map[42], context[SVEN_BADGE_MAX_CONTEXT];
	if( !level || !*level )
		return;
	snprintf( map, sizeof( map ), "%s", level );
	char *extension = strchr( map, '.' );
	if( extension ) *extension = 0;
	const char *basename = strrchr( map, '/' );
	basename = basename ? basename + 1 : map;
	const int written = snprintf( context, sizeof( context ), "%u\n%s\n%u\n%s\n%s",
		s_ServerByte, serverName, s_ServerLong, basename, s_ServerString );
	if( written <= 0 || written >= (int)sizeof( context ) )
		return;
	sven_badge_record_t record = {};
	if( !api->decode( context, message, length, &record ) || record.player < 1 ||
		record.player > MAX_PLAYERS || record.role < -1 || record.role > 6 )
		return;
	hud_player_info_t info = {};
	GetPlayerInfo( record.player, &info );
	if( !info.name || !*info.name || strlen( info.name ) >= sizeof( s_BadgePlayers[0].name ) )
		return;
	auto &cache = s_BadgePlayers[record.player];
	snprintf( cache.name, sizeof( cache.name ), "%s", info.name );
	cache.hasUnique = gEngfuncs.GetPlayerUniqueID && gEngfuncs.GetPlayerUniqueID( record.player, cache.unique );
	cache.valid = true;
	g_PlayerExtraInfo[record.player].privilege = record.role >= 1 ? record.role : 0;
	gViewPort->UpdateOnPlayerInfo();
#else
	(void)message;
	(void)length;
#endif
}
