#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "sven_mapconfig.h"
#include <cmath>
#include <float.h>
#include <errno.h>
#include <ctype.h>

enum { MAX_MAP_CONFIG_BYTES = 1024 * 1024, MAX_MAP_CONFIG_RECORDS = 1024 };

static bool ParseMapConfigRecord( const char *line, size_t length, SvenMapConfigRecord &record )
{
	memset( &record, 0, sizeof( record ) );
	int field = 0;
	size_t offset = 0;
	bool quoted = false;
	bool started = false;
	for( size_t index = 0; index < length; ++index )
	{
		const unsigned char value = (unsigned char)line[index];
		if( !value || value == '\r' || value == '\n' || value == '#' ||
			( value == '/' && index + 1 < length && line[index + 1] == '/' ) )
			break;
		if( ( value == ' ' || value == '\t' ) && !quoted )
		{
			if( started )
			{
				++field;
				offset = 0;
				started = false;
			}
			continue;
		}
		if( field >= (int)ARRAYSIZE( record.fields ) || ( value < ' ' && value != '\t' ) || value == 127 )
			return false;
		started = true;
		if( value == '"' )
		{
			quoted = !quoted;
			continue;
		}
		if( offset >= sizeof( record.fields[0] ) - 1 )
			return false;
		record.fields[field][offset++] = (char)value;
	}
	return !quoted;
}

static bool MapConfigPath( char *path, size_t capacity, const char *mapName, const char *suffix )
{
	if( !mapName || !*mapName || strstr( mapName, ".." ) )
		return false;
	for( const unsigned char *cursor = (const unsigned char *)mapName; *cursor; ++cursor )
		if( *cursor < ' ' || *cursor == 127 || *cursor == '/' || *cursor == '\\' || *cursor == ':' )
			return false;
	const int written = snprintf( path, capacity, "maps/%s%s", mapName, suffix );
	return written >= 0 && (size_t)written < capacity;
}

bool CSvenMapConfig::LoadMap( const char *mapName )
{
	Clear();
	char path[256];
	return MapConfigPath( path, sizeof( path ), mapName, ".cfg" ) && LoadFile( path );
}

bool CSvenMapConfig::LoadFile( const char *path )
{
	Clear();
	if( !path || !*path || *path == '/' || strlen( path ) >= 256 || strstr( path, ".." ) )
		return false;
	for( const unsigned char *cursor = (const unsigned char *)path; *cursor; ++cursor )
		if( *cursor < ' ' || *cursor == 127 || *cursor == '\\' || *cursor == ':' )
			return false;
	if( g_engfuncs.pfnGetFileSize && g_engfuncs.pfnGetFileSize( path ) > MAX_MAP_CONFIG_BYTES )
	{
		ALERT( at_aiconsole, "Sven map config too large: %s\n", path );
		return false;
	}
	int size = 0;
	byte *data = LOAD_FILE_FOR_ME( path, &size );
	if( !data )
		return false;
	if( size < 0 || size > MAX_MAP_CONFIG_BYTES || memchr( data, 0, size ) )
	{
		FREE_FILE( data );
		ALERT( at_aiconsole, "Sven map config rejected: %s\n", path );
		return false;
	}
	size_t start = 0;
	std::vector<SvenMapConfigRecord> records;
	int rejected = 0;
	bool overflow = false;
	while( start < (size_t)size )
	{
		size_t end = start;
		while( end < (size_t)size && data[end] != '\n' )
			++end;
		SvenMapConfigRecord record;
		if( end - start >= 512 || !ParseMapConfigRecord( (const char *)data + start, end - start, record ) )
			++rejected;
		else if( record.fields[0][0] )
		{
			if( records.size() >= MAX_MAP_CONFIG_RECORDS )
			{
				overflow = true;
				break;
			}
			records.push_back( record );
		}
		start = end + 1;
	}
	FREE_FILE( data );
	if( rejected || overflow )
		ALERT( at_aiconsole, "Sven map config %s: %d malformed line(s), capacity exceeded=%d\n", path, rejected, overflow );
	if( !overflow )
		m_Records = std::make_shared<const std::vector<SvenMapConfigRecord> >( std::move( records ) );
	return !overflow;
}

static bool MapConfigFloat( const char *text, float &value )
{
	if( !*text )
	{
		value = 0;
		return true;
	}
	errno = 0;
	char *end;
	const double parsed = strtod( text, &end );
	if( end == text || errno == ERANGE || !std::isfinite( parsed ) || parsed < -FLT_MAX || parsed > FLT_MAX )
		return false;
	while( isspace( (unsigned char)*end ) )
		++end;
	if( *end )
		return false;
	value = (float)parsed;
	return true;
}

static bool MapConfigSetFloat( const char *name, float value )
{
	if( !CVAR_GET_POINTER( name ) )
	{
		ALERT( at_aiconsole, "Sven map config: cvar not available: %s\n", name );
		return false;
	}
	CVAR_SET_FLOAT( name, value );
	return true;
}

static const char *MapConfigServerName( const char *name )
{
	static const char *integerSettings[] =
	{
		"mp_monsterpoints", "mp_timelimit", "mp_fraglimit", "mp_telefrag",
		"mp_flashlight", "mp_suitpower", "mp_falldamage", "mp_weaponstay",
		"npc_dropweapons", "sv_accelerate", "sv_airaccelerate", "sv_airmove",
		"sv_friction", "sv_maxspeed", "sv_maxvelocity", "sv_wateraccelerate",
		"sv_wateramp", "sv_waterfriction", "mp_barnacle_paralyze", "mp_respawndelay",
		"mp_multiplespawn", "mp_no_akimbo_uzis", "mp_grapple_mode",
		"mp_disable_autoclimb", "mp_disable_pcbalancing", "mp_disable_medkit_points",
		"mp_disable_player_rappel"
	};
	if( !stricmp( name, "sv_gravity" ) )
		return "sv_gravity";
	for( size_t candidate = 0; candidate < ARRAYSIZE( integerSettings ); ++candidate )
		if( !stricmp( name, integerSettings[candidate] ) )
			return integerSettings[candidate];
	return NULL;
}

void CSvenMapConfig::ApplyServerSettings() const
{
	const std::shared_ptr<const std::vector<SvenMapConfigRecord> > records = m_Records;
	if( !records )
		return;
	MapConfigSetFloat( "sv_allowdownload", 1 );
	MapConfigSetFloat( "sv_send_resources", 1 );
	for( size_t index = 0; index < records->size(); ++index )
	{
		const SvenMapConfigRecord &record = ( *records )[index];
		const char *name = record.fields[0];
		const bool gravity = !stricmp( name, "sv_gravity" );
		const char *setting = MapConfigServerName( name );
		if( !setting )
			continue;
		int value = 0;
		if( record.fields[1][0] && !UTIL_ParseInteger( record.fields[1], &value ) )
		{
			ALERT( at_aiconsole, "Sven map config: invalid integer for %s\n", name );
			continue;
		}
		if( gravity )
			value = Q_max( 1, Q_min( 32767, value ) );
		MapConfigSetFloat( setting, (float)value );
	}
}

void CSvenMapConfig::ApplySkillSettings() const
{
	const std::shared_ptr<const std::vector<SvenMapConfigRecord> > records = m_Records;
	if( !records )
		return;
	MapConfigSetFloat( "skill", 2 );
	for( size_t index = 0; index < records->size(); ++index )
	{
		const SvenMapConfigRecord &record = ( *records )[index];
		const char *name = record.fields[0];
		if( strnicmp( name, "sk_", 3 ) )
			continue;
		float value;
		if( !MapConfigFloat( record.fields[1], value ) )
		{
			ALERT( at_aiconsole, "Sven skill config: invalid number for %s\n", name );
			continue;
		}
		char target[66];
		const size_t length = strlen( name );
		const char last = name[length - 1];
		if( last >= '0' && last <= '9' )
		{
			memcpy( target, name, length - 1 );
			target[length - 1] = 0;
			if( last == '2' && !CVAR_GET_POINTER( name ) && CVAR_GET_POINTER( target ) )
			{
				MapConfigSetFloat( target, value );
				continue;
			}
			target[length - 1] = '2';
			target[length] = 0;
			if( last != '2' && !CVAR_GET_POINTER( name ) )
				continue;
			if( last != '2' && CVAR_GET_POINTER( target ) )
				continue;
			if( last == '2' && !CVAR_GET_POINTER( name ) )
			{
				ALERT( at_aiconsole, "Sven skill config: cvar not available: %s\n", name );
				continue;
			}
		}
		if( CVAR_GET_POINTER( name ) )
			MapConfigSetFloat( name, value );
		else
		{
			snprintf( target, sizeof( target ), "%s2", name );
			MapConfigSetFloat( target, value );
		}
	}
}

void CSvenMapConfig::Initialize( const char *mapName )
{
	CSvenMapConfig temporary;
	if( temporary.LoadFile( "default_map_settings.cfg" ) )
		temporary.ApplyServerSettings();
	if( LoadMap( mapName ) )
		ApplyServerSettings();
	InitializeSkillSettings( mapName );
}

void CSvenMapConfig::InitializeSkillSettings( const char *mapName )
{
	CSvenMapConfig temporary;
	const char *skillFile = CVAR_GET_STRING( "skillcfgfile" );
	if( skillFile && *skillFile && temporary.LoadFile( skillFile ) )
		temporary.ApplySkillSettings();
	char path[256];
	if( MapConfigPath( path, sizeof( path ), mapName, "_skl.cfg" ) && temporary.LoadFile( path ) )
		temporary.ApplySkillSettings();
}

static bool MapConfigPlayerValid( EHANDLE &handle, CBasePlayer *player )
{
	return UTIL_IsValidEntity( handle.Get() ) && (CBaseEntity *)handle == player;
}

struct MapConfigAmmo
{
	const char *command;
	const char *name;
	int amount;
	int maximum;
};

static const MapConfigAmmo g_MapConfigAmmo[] =
{
	{ "ammo_9mm", "9mm", 17, 250 },
	{ "ammo_9mmar", "9mm", 30, 250 },
	{ "ammo_9mmbox", "9mm", 200, 250 },
	{ "ammo_357", "357", 6, 36 },
	{ "ammo_buckshot", "buckshot", 12, 125 },
	{ "ammo_crossbow", "bolts", 5, 50 },
	{ "ammo_556", "556", 200, 600 },
	{ "ammo_argrenades", "ARgrenades", 2, 10 },
	{ "ammo_rpgclip", "rockets", 1, 5 },
	{ "ammo_gaussclip", "uranium", 20, 100 },
	{ "ammo_762", "m40a1", 5, 15 },
	{ "ammo_sporeclip", "sporeclip", 1, 30 },
};

static const char *MapConfigItemClass( const char *name, int &copies )
{
	copies = 1;
	if( !stricmp( name, "weapon_glock" ) )
		return "weapon_9mmhandgun";
	if( !stricmp( name, "weapon_mp5" ) || !stricmp( name, "weapon_9mmar" ) )
		return "weapon_9mmAR";
	if( !stricmp( name, "weapon_desert_eagle" ) )
		return "weapon_eagle";
	if( !stricmp( name, "weapon_uziakimbo" ) )
	{
		copies = 2;
		return "weapon_uzi";
	}
	return name;
}

void CSvenMapConfig::Precache() const
{
	const std::shared_ptr<const std::vector<SvenMapConfigRecord> > records = m_Records;
	if( !records )
		return;
	std::vector<const char *> cached;
	for( size_t index = 0; index < records->size(); ++index )
	{
		const char *name = ( *records )[index].fields[0];
		if( strnicmp( name, "weapon_", 7 ) && strnicmp( name, "item_", 5 ) && strnicmp( name, "ammo_", 5 ) )
			continue;
		bool skip = !stricmp( name, "ammo_9mmar" );
		for( size_t ammoIndex = 0; ammoIndex < ARRAYSIZE( g_MapConfigAmmo ); ++ammoIndex )
			if( !stricmp( name, g_MapConfigAmmo[ammoIndex].command ) )
				skip = true;
		int copies;
		const char *classname = MapConfigItemClass( name, copies );
		for( size_t previous = 0; previous < cached.size(); ++previous )
			if( !strcmp( classname, cached[previous] ) )
				skip = true;
		if( !skip )
		{
			cached.push_back( classname );
			if( !strnicmp( classname, "weapon_", 7 ) )
				UTIL_PrecacheOtherWeapon( classname );
			else
				UTIL_PrecacheOther( classname );
		}
	}
}

void CSvenMapConfig::Apply( CBasePlayer *player ) const
{
	if( !player )
		return;
	EHANDLE playerHandle;
	playerHandle = player;
	if( !MapConfigPlayerValid( playerHandle, player ) )
		return;
	const std::shared_ptr<const std::vector<SvenMapConfigRecord> > records = m_Records;
	if( !records || records->empty() )
	{
		player->GiveNamedItem( "weapon_crowbar" );
		if( MapConfigPlayerValid( playerHandle, player ) )
			player->GiveNamedItem( "weapon_9mmhandgun" );
		return;
	}
	for( size_t index = 0; index < records->size(); ++index )
	{
		const SvenMapConfigRecord &record = ( *records )[index];
		const char *name = record.fields[0];
		int value = 0;
		const bool numeric = UTIL_ParseInteger( record.fields[1], &value ) != FALSE;
		if( !stricmp( name, "starthealth" ) || !stricmp( name, "maxhealth" ) )
		{
			if( numeric && value > 0 )
			{
				if( !stricmp( name, "starthealth" ) )
					player->pev->health = (float)value;
				if( !stricmp( name, "maxhealth" ) || value > 100 )
					player->pev->max_health = (float)value;
			}
		}
		else if( !stricmp( name, "startarmor" ) )
		{
			if( numeric && value > 0 && value <= 32767 )
			{
				player->pev->armorvalue = (float)value;
				if( value > 100 )
					player->pev->armortype = (float)value;
			}
			else if( numeric && value > 32767 )
				ALERT( at_aiconsole, "Sven map config: startarmor exceeds signed SHORT HUD range\n" );
		}
		else if( !stricmp( name, "maxarmor" ) )
		{
			if( numeric && value > 0 && value <= 32767 )
				player->pev->armortype = (float)value;
			else if( numeric && value > 32767 )
				ALERT( at_aiconsole, "Sven map config: maxarmor exceeds signed SHORT HUD range\n" );
		}
		else if( !stricmp( name, "nosuit" ) )
			player->pev->weapons &= ~( 1u << WEAPON_SUIT );
		else if( !stricmp( name, "item_longjump" ) )
		{
			player->m_fLongJump = TRUE;
			g_engfuncs.pfnSetPhysicsKeyValue( player->edict(), "slj", "1" );
		}
		else
		{
			bool handled = false;
			for( size_t ammoIndex = 0; ammoIndex < ARRAYSIZE( g_MapConfigAmmo ); ++ammoIndex )
			{
				const MapConfigAmmo &ammo = g_MapConfigAmmo[ammoIndex];
				if( stricmp( name, ammo.command ) )
					continue;
				handled = true;
				if( record.fields[1][0] && !numeric )
					break;
				const int count = Q_max( 1, value );
				const cvar_t *classic = CVAR_GET_POINTER( "mp_classic_mode" );
				const int amount = !stricmp( name, "ammo_9mmar" ) && classic && classic->value == 1 ? 50 : ammo.amount;
				const int slot = player->GetAmmoIndex( ammo.name );
				if( slot < 0 || slot >= MAX_AMMO_SLOTS )
				{
					ALERT( at_aiconsole, "Sven map config: ammo not registered: %s\n", name );
					break;
				}
				for( int repeat = 0; repeat < count; ++repeat )
				{
					const int previous = player->m_rgAmmo[slot];
					if( previous < 0 || previous >= ammo.maximum )
						break;
					player->GiveAmmo( amount, ammo.name, ammo.maximum );
					if( !MapConfigPlayerValid( playerHandle, player ) )
						return;
					if( player->m_rgAmmo[slot] <= previous || player->m_rgAmmo[slot] >= ammo.maximum )
						break;
				}
				break;
			}
			if( !handled )
			{
				if( !strnicmp( name, "weapon_", 7 ) || !strnicmp( name, "ammo_", 5 ) || !strnicmp( name, "item_", 5 ) )
				{
					int copies;
					const char *classname = MapConfigItemClass( name, copies );
					for( int copy = 0; copy < copies; ++copy )
					{
						player->GiveNamedItem( classname );
						if( !MapConfigPlayerValid( playerHandle, player ) )
							return;
					}
				}
				else if( !MapConfigServerName( name ) && strnicmp( name, "sk_", 3 ) )
					ALERT( at_aiconsole, "Sven map config: unsupported config entry: %s\n", name );
			}
		}
		if( !MapConfigPlayerValid( playerHandle, player ) )
			return;
	}
}
