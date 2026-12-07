/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
/*

===== items.cpp ========================================================

  functions governing the selection/use of weapons for players

*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"
#include "skill.h"
#include "items.h"
#include "gamerules.h"
#include "saverestore.h"

extern int gmsgItemPickup;

TYPEDESCRIPTION CItemVital::m_SaveData[] =
{
	DEFINE_FIELD( CItemVital, m_iHealthCap, FIELD_INTEGER ),
};

IMPLEMENT_SAVERESTORE( CItemVital, CItem )

int CItem::Restore( CRestore &restore )
{
	m_fPickupInProgress = FALSE;
	return CBaseEntity::Restore( restore );
}

void CItemVital::KeyValue( KeyValueData *pkvd )
{
	if( !pkvd )
		return;
	if( !pkvd->szKeyName || !pkvd->szValue )
	{
		pkvd->fHandled = FALSE;
		return;
	}
	if( FStrEq( pkvd->szKeyName, "healthcap" ) )
	{
		int value;
		if( UTIL_ParseInteger( pkvd->szValue, &value ) )
			m_iHealthCap = value;
		else
			ALERT( at_aiconsole, "Invalid item healthcap: %s\n", pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		CItem::KeyValue( pkvd );
}

const char *CItemVital::PickupModel( const char *standard, const char *classic ) const
{
	if( pev->model && *STRING( pev->model ) )
		return STRING( pev->model );
	const cvar_t *mode = CVAR_GET_POINTER( "mp_classic_mode" );
	return mode && mode->value == 1 ? classic : standard;
}

class CWorldItem : public CBaseEntity
{
public:
	void KeyValue( KeyValueData *pkvd ); 
	void Spawn( void );
	int m_iType;
};

LINK_ENTITY_TO_CLASS( world_items, CWorldItem )

void CWorldItem::KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "type" ) )
	{
		m_iType = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		CBaseEntity::KeyValue( pkvd );
}

void CWorldItem::Spawn( void )
{
	CBaseEntity *pEntity = NULL;

	switch( m_iType ) 
	{
	case 44: // ITEM_BATTERY:
		pEntity = CBaseEntity::Create( "item_battery", pev->origin, pev->angles );
		break;
	case 42: // ITEM_ANTIDOTE:
		pEntity = CBaseEntity::Create( "item_antidote", pev->origin, pev->angles );
		break;
	case 43: // ITEM_SECURITY:
		pEntity = CBaseEntity::Create( "item_security", pev->origin, pev->angles );
		break;
	case 45: // ITEM_SUIT:
		pEntity = CBaseEntity::Create( "item_suit", pev->origin, pev->angles );
		break;
	}

	if( !pEntity )
	{
		ALERT( at_console, "unable to create world_item %d\n", m_iType );
	}
	else
	{
		pEntity->pev->target = pev->target;
		pEntity->pev->targetname = pev->targetname;
		pEntity->pev->spawnflags = pev->spawnflags;
	}

	REMOVE_ENTITY( edict() );
}

void CItem::Spawn( void )
{
	pev->movetype = MOVETYPE_TOSS;
	pev->solid = SOLID_TRIGGER;
	UTIL_SetOrigin( pev, pev->origin );
	UTIL_SetSize( pev, Vector( -16, -16, 0 ), Vector( 16, 16, 16 ) );
	SetTouch( &CItem::ItemTouch );

	if( DROP_TO_FLOOR(ENT( pev ) ) == 0 )
	{
		ALERT(at_error, "Item %s fell out of level at %f,%f,%f\n", STRING( pev->classname ), (double)pev->origin.x, (double)pev->origin.y, (double)pev->origin.z);
		UTIL_Remove( this );
		return;
	}
}

extern int gEvilImpulse101;

void CItem::ItemTouch( CBaseEntity *pOther )
{
	if( m_fPickupInProgress || !pOther )
		return;
	EHANDLE itemHandle, playerHandle;
	itemHandle = this;
	playerHandle = pOther;
	BOOL consumed = FALSE;
	auto valid = [&]() {
		if( !UTIL_IsValidEntity( itemHandle.Get() ) || (CBaseEntity *)itemHandle != this )
			return false;
		if( !UTIL_IsValidEntity( playerHandle.Get() ) || (CBaseEntity *)playerHandle != pOther )
		{
			m_fPickupInProgress = FALSE;
			if( consumed )
				UTIL_Remove( this );
			return false;
		}
		return true;
	};
	if( !valid() )
		return;
	m_fPickupInProgress = TRUE;
	const BOOL player = pOther->IsPlayer();
	if( !valid() )
		return;
	if( !player )
	{
		m_fPickupInProgress = FALSE;
		return;
	}
	CBasePlayer *pPlayer = (CBasePlayer *)pOther;
	const BOOL allowed = g_pGameRules->CanHaveItem( pPlayer, this );
	if( !valid() )
		return;
	if( !allowed )
	{
		m_fPickupInProgress = FALSE;
		return;
	}
	const BOOL picked = MyTouch( pPlayer );
	consumed = picked;
	if( !valid() )
	{
		if( UTIL_IsValidEntity( itemHandle.Get() ) && (CBaseEntity *)itemHandle == this )
			m_fPickupInProgress = FALSE;
		return;
	}
	if( picked )
	{
		SetTouch( NULL );
		SUB_UseTargets( pOther, USE_TOGGLE, 0 );
		if( !valid() )
			return;
		g_pGameRules->PlayerGotItem( pPlayer, this );
		if( !valid() )
			return;
		const int respawn = g_pGameRules->ItemShouldRespawn( this );
		if( !valid() )
			return;
		if( respawn == GR_ITEM_RESPAWN_YES )
			Respawn();
		else
			UTIL_Remove( this );
	}
	else
	{
		m_fPickupInProgress = FALSE;
		if( gEvilImpulse101 )
			UTIL_Remove( this );
	}
}

CBaseEntity* CItem::Respawn( void )
{
	EHANDLE itemHandle;
	itemHandle = this;
	auto valid = [&]() {
		return UTIL_IsValidEntity( itemHandle.Get() ) && (CBaseEntity *)itemHandle == this;
	};
	SetTouch( NULL );
	pev->effects |= EF_NODRAW;
	const Vector spot = g_pGameRules->VecItemRespawnSpot( this );
	if( !valid() )
		return NULL;
	UTIL_SetOrigin( pev, spot );
	if( !valid() )
		return NULL;
	const float deadline = g_pGameRules->FlItemRespawnTime( this );
	if( !valid() )
		return NULL;
	SetThink( &CItem::Materialize );
	pev->nextthink = deadline;
	return this;
}

void CItem::Materialize( void )
{
	m_fPickupInProgress = TRUE;
	EHANDLE itemHandle;
	itemHandle = this;
	if( pev->effects & EF_NODRAW )
	{
		// changing from invisible state to visible.
		EMIT_SOUND_DYN( ENT( pev ), CHAN_WEAPON, "items/suitchargeok1.wav", 1, ATTN_NORM, 0, 150 );
		if( !UTIL_IsValidEntity( itemHandle.Get() ) || (CBaseEntity *)itemHandle != this )
			return;
		pev->effects &= ~EF_NODRAW;
		pev->effects |= EF_MUZZLEFLASH;
	}

	SetTouch( &CItem::ItemTouch );
	SetThink( NULL );
	m_fPickupInProgress = FALSE;
}

#define SF_SUIT_SHORTLOGON		0x0001

class CItemSuit : public CItem
{
	void Spawn( void )
	{ 
		Precache();
		SET_MODEL( ENT( pev ), "models/w_suit.mdl" );
		CItem::Spawn();
	}
	void Precache( void )
	{
		PRECACHE_MODEL( "models/w_suit.mdl" );
	}
	BOOL MyTouch( CBasePlayer *pPlayer )
	{
		if( pPlayer->pev->weapons & ( 1<<WEAPON_SUIT ) )
			return FALSE;

		if( pev->spawnflags & SF_SUIT_SHORTLOGON )
			EMIT_SOUND_SUIT( pPlayer->edict(), "!HEV_A0" );		// short version of suit logon,
		else
			EMIT_SOUND_SUIT( pPlayer->edict(), "!HEV_AAx" );	// long version of suit logon

		pPlayer->pev->weapons |= ( 1 << WEAPON_SUIT );
		return TRUE;
	}
};

LINK_ENTITY_TO_CLASS( item_suit, CItemSuit )

class CItemBattery : public CItemVital
{
	void Spawn( void )
	{ 
		if( m_iHealthCap > 32767 )
			ALERT( at_aiconsole, "Item armor healthcap exceeds signed SHORT HUD range\n" );
		Precache();
		SET_MODEL( ENT( pev ), PickupModel( "models/w_battery.mdl", "models/hlclassic/w_battery.mdl" ) );
		CItem::Spawn();
	}
	void Precache( void )
	{
		PRECACHE_MODEL( PickupModel( "models/w_battery.mdl", "models/hlclassic/w_battery.mdl" ) );
		PRECACHE_SOUND( "items/gunpickup2.wav" );
	}
	BOOL MyTouch( CBasePlayer *pPlayer )
	{
		if( pPlayer->pev->deadflag != DEAD_NO )
		{
			return FALSE;
		}

		const float amount = pev->health > 0 ? pev->health : gSkillData.batteryCapacity;
		if( pPlayer->GiveArmor( amount, m_iHealthCap ) )
		{
			int pct;
			char szcharge[64];

			EMIT_SOUND( pPlayer->edict(), CHAN_ITEM, "items/gunpickup2.wav", 1, ATTN_NORM );

			MESSAGE_BEGIN( MSG_ONE, gmsgItemPickup, NULL, pPlayer->pev );
				WRITE_STRING( STRING( pev->classname ) );
			MESSAGE_END();

			// Suit reports new power level
			// For some reason this wasn't working in release build -- round it.
			pct = (int)( (float)( pPlayer->pev->armorvalue * 100.0f ) * ( 1.0f / MAX_NORMAL_BATTERY ) + 0.5f );
			pct = ( pct / 5 );
			if( pct > 0 )
				pct--;

			sprintf( szcharge,"!HEV_%1dP", pct );

			//EMIT_SOUND_SUIT( ENT( pev ), szcharge );
			pPlayer->SetSuitUpdate( szcharge, FALSE, SUIT_NEXT_IN_30SEC);
			return TRUE;
		}
		return FALSE;
	}
};

LINK_ENTITY_TO_CLASS( item_battery, CItemBattery )

class CItemAntidote : public CItem
{
	void Spawn( void )
	{ 
		Precache();
		SET_MODEL( ENT( pev ), "models/w_antidote.mdl" );
		CItem::Spawn();
	}
	void Precache( void )
	{
		PRECACHE_MODEL( "models/w_antidote.mdl" );
	}
	BOOL MyTouch( CBasePlayer *pPlayer )
	{
		pPlayer->SetSuitUpdate( "!HEV_DET4", FALSE, SUIT_NEXT_IN_1MIN );

		pPlayer->m_rgItems[ITEM_ANTIDOTE] += 1;
		return TRUE;
	}
};

LINK_ENTITY_TO_CLASS( item_antidote, CItemAntidote )

class CItemSecurity : public CItem
{
	void Spawn( void )
	{ 
		Precache();
		SET_MODEL( ENT( pev ), "models/w_security.mdl" );
		CItem::Spawn();
	}
	void Precache( void )
	{
		PRECACHE_MODEL( "models/w_security.mdl" );
	}
	BOOL MyTouch( CBasePlayer *pPlayer )
	{
		pPlayer->m_rgItems[ITEM_SECURITY] += 1;
		return TRUE;
	}
};

LINK_ENTITY_TO_CLASS( item_security, CItemSecurity )

class CItemLongJump : public CItem
{
	void Spawn( void )
	{ 
		Precache();
		SET_MODEL( ENT( pev ), "models/w_longjump.mdl" );
		CItem::Spawn();
	}
	void Precache( void )
	{
		PRECACHE_MODEL( "models/w_longjump.mdl" );
	}
	BOOL MyTouch( CBasePlayer *pPlayer )
	{
		if( pPlayer->m_fLongJump )
		{
			return FALSE;
		}

		if( ( pPlayer->pev->weapons & ( 1 << WEAPON_SUIT ) ) )
		{
			pPlayer->m_fLongJump = TRUE;// player now has longjump module

			g_engfuncs.pfnSetPhysicsKeyValue( pPlayer->edict(), "slj", "1" );

			MESSAGE_BEGIN( MSG_ONE, gmsgItemPickup, NULL, pPlayer->pev );
				WRITE_STRING( STRING( pev->classname ) );
			MESSAGE_END();

			EMIT_SOUND_SUIT( pPlayer->edict(), "!HEV_A1" );	// Play the longjump sound UNDONE: Kelly? correct sound?
			return TRUE;		
		}
		return FALSE;
	}
};

LINK_ENTITY_TO_CLASS( item_longjump, CItemLongJump )
