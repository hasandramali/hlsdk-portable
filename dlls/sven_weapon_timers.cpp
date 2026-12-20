#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"
#include <cmath>

void CBasePlayerWeapon::DecrementPredictionTimers( float elapsed )
{
	if( !std::isfinite( elapsed ) || elapsed < 0 || pev->fuser1 == 1000.0f )
		return;
	pev->fuser1 = std::isfinite( pev->fuser1 ) ? Q_max( pev->fuser1 - elapsed, -0.001f ) : -0.001f;
}

void SvenAdvanceWeaponTimers( CBasePlayer *owner, float elapsed )
{
#if CLIENT_WEAPONS
	if( !owner || !std::isfinite( elapsed ) || elapsed < 0 )
		return;
	EHANDLE playerHandle;
	playerHandle = owner;
	const auto playerValid = [&]() {
		return UTIL_IsValidEntity( playerHandle.Get() ) && CBaseEntity::Instance( playerHandle.Get() ) == owner;
	};
	if( !playerValid() || owner->m_fWeaponTimerUpdateInProgress )
		return;
	struct TimerScope
	{
		EHANDLE handle;
		CBasePlayer *identity;
		TimerScope( CBasePlayer *player ) : identity( player )
		{
			handle = player;
			player->m_fWeaponTimerUpdateInProgress = TRUE;
		}
		~TimerScope()
		{
			if( UTIL_IsValidEntity( handle.Get() ) && CBaseEntity::Instance( handle.Get() ) == identity )
				identity->m_fWeaponTimerUpdateInProgress = FALSE;
		}
	} scope( owner );
	const auto decay = [&]( float value, float minimum ) {
		return std::isfinite( value ) ? Q_max( value - elapsed, minimum ) : minimum;
	};
	CBasePlayerItem *seen[MAX_WEAPONS] = {};
	int count = 0;
	int remaining = Q_min( gpGlobals->maxEntities, MAX_WEAPONS );
	if( remaining <= 0 )
		return;
	for( int slot = 0; slot < MAX_ITEM_TYPES; ++slot )
	{
		CBasePlayerItem *current = owner->m_rgpPlayerItems[slot];
		while( current )
		{
			if( remaining-- <= 0 )
				return;
			for( int index = 0; index < count; ++index )
				if( seen[index] == current )
					return;
			seen[count++] = current;
			EHANDLE handle;
			handle = current;
			const auto currentValid = [&]() {
				return playerValid() && UTIL_IsValidEntity( handle.Get() ) &&
					CBaseEntity::Instance( handle.Get() ) == current && current->m_pPlayer == owner;
			};
			if( !currentValid() )
				return;
			CBasePlayerItem *next = current->m_pNext;
			EHANDLE nextHandle;
			nextHandle = next;
			CBasePlayerWeapon *weapon = static_cast<CBasePlayerWeapon *>( current->GetWeaponPtr() );
			if( !currentValid() || ( weapon && weapon != current ) )
				return;
			const BOOL predicted = weapon && weapon->UseDecrement();
			if( !currentValid() )
				return;
			if( predicted )
			{
				weapon->m_flNextPrimaryAttack = decay( weapon->m_flNextPrimaryAttack, -1.0f );
				weapon->m_flNextSecondaryAttack = decay( weapon->m_flNextSecondaryAttack, -0.001f );
				weapon->m_flNextTertiaryAttack = decay( weapon->m_flNextTertiaryAttack, -0.001f );
				if( weapon->m_flTimeWeaponIdle != 1000.0f )
					weapon->m_flTimeWeaponIdle = decay( weapon->m_flTimeWeaponIdle, -0.001f );
				weapon->DecrementPredictionTimers( elapsed );
				if( !currentValid() )
					return;
			}
			if( current->m_pNext != next || ( next && ( !UTIL_IsValidEntity( nextHandle.Get() ) ||
				CBaseEntity::Instance( nextHandle.Get() ) != next ) ) )
				return;
			current = next;
		}
	}
#endif
}
