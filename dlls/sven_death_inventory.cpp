#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include "gamerules.h"
#include "game.h"
#include <cmath>

int SvenDeathDropMode()
{
	const float enabled = CVAR_GET_FLOAT( "mp_dropweapons" );
	const float policy = CVAR_GET_FLOAT( "mp_weapon_droprules" );
	if( !std::isfinite( enabled ) || enabled < 1 || !std::isfinite( policy ) || policy < 1 || policy >= 3 )
		return 0;
	return (int)policy;
}

void CBasePlayer::PackCoopDeathItems()
{
	if( m_fDeathInventoryProcessed || pev->deadflag == DEAD_NO || !g_pGameRules->IsCoOp() )
		return;
	m_fDeathInventoryProcessed = TRUE;
	const int policy = SvenDeathDropMode();
	if( !policy )
		return;
	const BOOL activeOnly = policy < 2;
	EHANDLE self;
	self = this;
	const float deathTime = m_flTimeOfLastDeath;
	auto valid = [&]()
	{
		return UTIL_IsValidEntity( self.Get() ) && (CBaseEntity *)self == this &&
			pev->deadflag != DEAD_NO && m_flTimeOfLastDeath == deathTime;
	};
	EHANDLE selected[MAX_WEAPONS];
	int selectedCount = 0;
	int remaining = gpGlobals->maxEntities;
	for( int slot = 0; slot < MAX_ITEM_TYPES; ++slot )
	{
		CBasePlayerItem *item = m_rgpPlayerItems[slot];
		while( item && remaining-- > 0 )
		{
			EHANDLE itemHandle;
			itemHandle = item;
			if( !UTIL_IsValidEntity( itemHandle.Get() ) || (CBaseEntity *)itemHandle != item )
				return;
			CBasePlayerItem *next = item->m_pNext;
			if( (!activeOnly || item == m_pActiveItem) && item->m_iId > 0 &&
				item->m_iId < MAX_WEAPONS && item->m_iId != WEAPON_SUIT &&
				item->m_pPlayer == this && (!activeOnly || !(item->iFlags() & 0x80)) )
			{
				if( selectedCount >= MAX_WEAPONS )
				{
					ALERT( at_aiconsole, "Co-op death inventory exceeds weapon capacity\n" );
					return;
				}
				selected[selectedCount++] = item;
			}
			item = next;
		}
		if( item )
		{
			ALERT( at_aiconsole, "Co-op death inventory has an invalid chain\n" );
			return;
		}
	}
	if( activeOnly && !selectedCount )
		return;
	BOOL ammoSelected[MAX_AMMO_SLOTS] = {};
	if( !activeOnly )
	{
		for( int index = 1; index < MAX_AMMO_SLOTS; ++index )
			ammoSelected[index] = m_rgAmmo[index] > 0;
	}
	edict_t *container = CREATE_NAMED_ENTITY( MAKE_STRING( "weaponbox" ) );
	if( FNullEnt( container ) || container->free )
		return;
	EHANDLE boxHandle;
	boxHandle.Set( container );
	if( !valid() )
	{
		REMOVE_ENTITY( container );
		return;
	}
	container->v.origin = pev->origin;
	container->v.angles = pev->angles;
	container->v.owner = edict();
	const int spawnResult = DispatchSpawn( container );
	container = boxHandle.Get();
	if( !container || container->free )
		return;
	if( spawnResult < 0 || !UTIL_IsValidEntity( container ) || !GET_PRIVATE( container ) || !valid() )
	{
		REMOVE_ENTITY( container );
		return;
	}
	CWeaponBox *box = (CWeaponBox *)CBaseEntity::Instance( container );
	auto boxValid = [&]()
	{
		return UTIL_IsValidEntity( boxHandle.Get() ) && (CBaseEntity *)boxHandle == box;
	};
	if( !boxValid() )
		return;
	box->pev->angles.x = box->pev->angles.z = 0;
	box->pev->velocity = pev->velocity;
	box->SetThink( &CWeaponBox::Kill );
	box->pev->nextthink = gpGlobals->time + 120;
	BOOL packed = FALSE;
	for( int index = 0; index < selectedCount; ++index )
	{
		if( !UTIL_IsValidEntity( selected[index].Get() ) )
			continue;
		CBasePlayerItem *item = (CBasePlayerItem *)(CBaseEntity *)selected[index];
		if( !item || item->m_pPlayer != this )
			continue;
		CBasePlayerWeapon *weapon = (CBasePlayerWeapon *)item->GetWeaponPtr();
		if( !valid() || !boxValid() )
			return;
		if( !UTIL_IsValidEntity( selected[index].Get() ) || (CBaseEntity *)selected[index] != item ||
			!weapon || weapon != item || item->m_pPlayer != this )
			continue;
		const int identifier = item->m_iId;
		const int primary = weapon->PrimaryAmmoIndex();
		const int secondary = weapon->SecondaryAmmoIndex();
		if( !valid() || !boxValid() || !UTIL_IsValidEntity( selected[index].Get() ) ||
			(CBaseEntity *)selected[index] != item || item->m_pPlayer != this || item->m_iId != identifier )
			return;
		if( !box->PackWeapon( item ) )
		{
			if( !valid() || !boxValid() )
				return;
			continue;
		}
		if( !valid() || !boxValid() )
			return;
		packed = TRUE;
		if( identifier > 0 && identifier < 32 && identifier != WEAPON_SUIT )
			pev->weapons &= ~(1u << identifier);
		if( activeOnly )
		{
			if( primary > 0 && primary < MAX_AMMO_SLOTS ) ammoSelected[primary] = TRUE;
			if( secondary > 0 && secondary < MAX_AMMO_SLOTS ) ammoSelected[secondary] = TRUE;
		}
	}
	for( int index = 1; index < MAX_AMMO_SLOTS; ++index )
	{
		if( !ammoSelected[index] || m_rgAmmo[index] <= 0 )
			continue;
		const char *name = CBasePlayerItem::AmmoInfoArray[index].pszName;
		if( !name || !*name )
			continue;
		const int count = m_rgAmmo[index];
		const int transferred = box->PackAmmoCount( MAKE_STRING( name ), count );
		if( !valid() || !boxValid() )
			return;
		if( transferred <= 0 )
			continue;
		m_rgAmmo[index] = Q_max( 0, m_rgAmmo[index] - transferred );
		packed = TRUE;
	}
	if( !packed && boxValid() )
		UTIL_Remove( box );
}
