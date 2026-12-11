#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"
#include "sven_weapon_grant.h"
#include <cmath>

static CBasePlayer *weaponGrantPlayers[8];
static unsigned weaponGrantGeneration;

void SvenResetWeaponGrants()
{
	for( unsigned index = 0; index < ARRAYSIZE( weaponGrantPlayers ); ++index )
		weaponGrantPlayers[index] = NULL;
	++weaponGrantGeneration;
}

class WeaponGrantScope
{
public:
	explicit WeaponGrantScope( CBasePlayer *player ) :
		m_Slot( ARRAYSIZE( weaponGrantPlayers ) ), m_Generation( weaponGrantGeneration )
	{
		for( unsigned index = 0; index < ARRAYSIZE( weaponGrantPlayers ); ++index )
			if( weaponGrantPlayers[index] == player )
				return;
		for( unsigned index = 0; index < ARRAYSIZE( weaponGrantPlayers ); ++index )
		{
			if( !weaponGrantPlayers[index] )
			{
				weaponGrantPlayers[index] = player;
				m_Slot = index;
				return;
			}
		}
	}
	~WeaponGrantScope()
	{
		if( Valid() )
			weaponGrantPlayers[m_Slot] = NULL;
	}
	BOOL Valid() const
	{
		return m_Generation == weaponGrantGeneration && m_Slot < ARRAYSIZE( weaponGrantPlayers );
	}

private:
	WeaponGrantScope( const WeaponGrantScope & );
	WeaponGrantScope &operator=( const WeaponGrantScope & );
	unsigned m_Slot;
	unsigned m_Generation;
};

static BOOL WeaponGrantInventory( CBasePlayer *player, const char *className,
	CBaseEntity *candidate, BOOL &present, BOOL &attached )
{
	present = FALSE;
	attached = FALSE;
	int remaining = gpGlobals->maxEntities;
	for( int slot = 0; slot < MAX_ITEM_TYPES; ++slot )
	{
		for( CBasePlayerItem *item = player->m_rgpPlayerItems[slot]; item; item = item->m_pNext )
		{
			if( remaining-- <= 0 )
				return FALSE;
			EHANDLE handle;
			handle = item;
			if( !UTIL_IsValidEntity( handle.Get() ) || CBaseEntity::Instance( handle.Get() ) != item ||
				item->m_pPlayer != player )
				return FALSE;
			if( FClassnameIs( item->pev, className ) )
				present = TRUE;
			if( item == candidate )
				attached = TRUE;
		}
	}
	return TRUE;
}

BOOL SvenTryGiveNewWeapon( CBasePlayer *player, const char *className )
{
	if( !player || !className || !*className || !gpGlobals || gpGlobals->maxEntities <= 0 )
		return FALSE;
	BOOL registered = FALSE;
	for( int index = 1; index < MAX_WEAPONS; ++index )
	{
		const ItemInfo &info = CBasePlayerItem::ItemInfoArray[index];
		if( info.iId == index && info.pszName && !strcmp( info.pszName, className ) )
		{
			registered = TRUE;
			break;
		}
	}
	if( !registered )
		return FALSE;
	WeaponGrantScope scope( player );
	if( !scope.Valid() )
		return FALSE;
	EHANDLE owner;
	owner = player;
	const auto ownerValid = [&]() -> BOOL
	{
		return scope.Valid() && UTIL_IsValidEntity( owner.Get() ) &&
			CBaseEntity::Instance( owner.Get() ) == player;
	};
	if( !ownerValid() || player->pev->deadflag != DEAD_NO || player->pev->health <= 0 ||
		!std::isfinite( player->pev->health ) || !std::isfinite( player->pev->origin.x ) ||
		!std::isfinite( player->pev->origin.y ) || !std::isfinite( player->pev->origin.z ) )
		return FALSE;
	BOOL present, attached;
	if( !WeaponGrantInventory( player, className, NULL, present, attached ) || present )
		return FALSE;
	const Vector origin = player->pev->origin;
	edict_t *created = CREATE_NAMED_ENTITY( MAKE_STRING( className ) );
	if( !scope.Valid() || FNullEnt( created ) || created->free )
		return FALSE;
	EHANDLE gift;
	gift.Set( created );
	void *const identity = GET_PRIVATE( created );
	const auto giftValid = [&]() -> BOOL
	{
		return scope.Valid() && UTIL_IsValidEntity( gift.Get() ) && GET_PRIVATE( gift.Get() ) == identity;
	};
	const auto discard = [&]()
	{
		if( !giftValid() )
			return;
		edict_t *entry = gift.Get();
		if( !FNullEnt( VARS( entry )->owner ) || !FNullEnt( VARS( entry )->aiment ) )
			return;
		BOOL linked = FALSE;
		BOOL found = FALSE;
		if( ownerValid() && ( !WeaponGrantInventory( player, className,
			CBaseEntity::Instance( entry ), found, linked ) || linked ) )
			return;
		REMOVE_ENTITY( entry );
	};
	if( !ownerValid() || !giftValid() || !identity )
	{
		discard();
		return FALSE;
	}
	VARS( created )->origin = origin;
	VARS( created )->spawnflags |= SF_NORESPAWN;
	const int result = DispatchSpawn( created );
	if( result < 0 || !ownerValid() || !giftValid() || !GET_PRIVATE( gift.Get() ) ||
		!FClassnameIs( VARS( gift.Get() ), className ) )
	{
		discard();
		return FALSE;
	}
	CBaseEntity *item = CBaseEntity::Instance( gift.Get() );
	DispatchTouch( gift.Get(), owner.Get() );
	if( !ownerValid() || !giftValid() || CBaseEntity::Instance( gift.Get() ) != item ||
		!FClassnameIs( VARS( gift.Get() ), className ) ||
		!WeaponGrantInventory( player, className, item, present, attached ) || !attached ||
		VARS( gift.Get() )->owner != owner.Get() || VARS( gift.Get() )->aiment != owner.Get() )
	{
		discard();
		return FALSE;
	}
	return TRUE;
}
