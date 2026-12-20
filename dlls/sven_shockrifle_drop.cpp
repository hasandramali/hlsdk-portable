#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include "gamerules.h"
#include "sven_shockrifle.h"
#include "sven_shockroach.h"
#include "sven_shockrifle_effects.h"
#include <cmath>

static BOOL ShockDropFinite( const Vector &value )
{
	return std::isfinite( value.x ) && std::isfinite( value.y ) && std::isfinite( value.z );
}

struct PendingShockRoach
{
	EHANDLE handle;
	CBaseEntity *identity;
	unsigned generation;
	BOOL published;
	PendingShockRoach( edict_t *entry, unsigned epoch ) : identity( NULL ), generation( epoch ), published( FALSE )
	{
		handle.Set( entry );
	}
	~PendingShockRoach()
	{
		if( published || generation != SvenShockRifleEffectsGeneration() || !UTIL_IsValidEntity( handle.Get() ) )
			return;
		if( identity && CBaseEntity::Instance( handle.Get() ) == identity )
			UTIL_Remove( identity );
		else if( !GET_PRIVATE( handle.Get() ) )
			REMOVE_ENTITY( handle.Get() );
	}
};

CBasePlayerItem::StandaloneDropResult CSvenShockRifle::DropStandalone()
{
	CBasePlayer *player = Owner();
	if( !player || m_iId != 28 || m_fDepleted || m_iDropState != DROP_IDLE )
		return DROP_FAILED;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	CSvenShockRoach *roach = CreateLivingDrop();
	if( !roach )
		return DROP_FAILED;
	PendingShockRoach pending( roach->edict(), generation );
	pending.identity = roach;
	if( !Valid( self, generation, this ) || Owner() != player || m_iId != 28 || m_fDepleted )
		return DROP_FAILED;
	m_iDropState = DROP_COMMITTING;
	struct DropStateScope
	{
		EHANDLE handle;
		CSvenShockRifle *identity;
		unsigned generation;
		DropStateScope( CSvenShockRifle *weapon, unsigned epoch ) : identity( weapon ), generation( epoch )
		{
			handle = weapon;
		}
		~DropStateScope()
		{
			if( CSvenShockRifle::Valid( handle, generation, identity ) && identity->m_iDropState == DROP_COMMITTING )
				identity->m_iDropState = DROP_IDLE;
		}
	} scope( this, generation );
	const auto owned = [&]() {
		return Valid( self, generation, this ) && Owner() == player && m_iId == 28 &&
			!m_fDepleted && m_iDropState == DROP_COMMITTING && std::isfinite( gpGlobals->time );
	};
	const auto childValid = [&]() {
		return generation == SvenShockRifleEffectsGeneration() && UTIL_IsValidEntity( pending.handle.Get() ) &&
			CBaseEntity::Instance( pending.handle.Get() ) == roach;
	};
	if( m_iBeamState )
		StopBeam();
	if( !owned() || !childValid() )
		return DROP_FAILED;
	if( g_pGameRules )
		g_pGameRules->GetNextBestWeapon( player, this );
	if( !owned() || !childValid() )
		return DROP_FAILED;
	const BOOL detached = player->RemovePlayerItem( this, true );
	if( !owned() || !detached )
		return DROP_FAILED;
	BOOL replacement = FALSE, complete = TRUE;
	int budget = gpGlobals->maxEntities;
	for( int slot = 0; slot < MAX_ITEM_TYPES && complete; ++slot )
		for( CBasePlayerItem *item = player->m_rgpPlayerItems[slot]; item; item = item->m_pNext )
		{
			EHANDLE handle;
			handle = item;
			if( budget-- <= 0 || !UTIL_IsValidEntity( handle.Get() ) || CBaseEntity::Instance( handle.Get() ) != item )
			{
				complete = FALSE;
				break;
			}
			if( item == this )
				return DROP_FAILED;
			if( item->m_iId == 28 )
				replacement = TRUE;
		}
	if( complete && !replacement )
		player->pev->weapons &= ~( 1u << 28 );
	m_pNext = NULL;
	m_fDepleted = TRUE;
	m_iDropState = DROP_FINISHED;
	SetThink( &CBaseEntity::SUB_Remove );
	pev->nextthink = gpGlobals->time + 0.1f;
	PrimedOff();
	if( !Valid( self, generation, this ) || Owner() != player )
		return DROP_FAILED;
	m_fPrimed = FALSE;
	m_pPlayer = NULL;
	m_hOwner = NULL;
	pending.published = childValid();
	return pending.published ? DROP_SUCCEEDED : DROP_FAILED;
}

CSvenShockRoach *CSvenShockRifle::CreateLivingDrop()
{
	if( !Owner() || m_fDepleted || m_iDropState != DROP_IDLE ||
		m_fPrimaryActive || m_fSecondaryActive || m_fBeamActive || !std::isfinite( gpGlobals->time ) )
		return NULL;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	if( !Valid( self, generation, this ) )
		return NULL;
	m_iDropState = DROP_CREATING;
	CSvenShockRoach *roach = BuildLivingDrop();
	if( Valid( self, generation, this ) )
		m_iDropState = DROP_IDLE;
	return roach;
}

CSvenShockRoach *CSvenShockRifle::BuildLivingDrop()
{
	CBasePlayer *player = Owner();
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	const auto owned = [&]() {
		return Valid( self, generation, this ) && m_iDropState == DROP_CREATING &&
			!m_fDepleted && Owner() == player && std::isfinite( gpGlobals->time );
	};
	const Vector origin = player->pev->origin, angles = player->pev->v_angle;
	if( !ShockDropFinite( origin ) || !ShockDropFinite( angles ) )
		return NULL;
	edict_t *created = CREATE_ENTITY();
	if( generation != SvenShockRifleEffectsGeneration() || FNullEnt( created ) || created->free )
		return NULL;
	PendingShockRoach pending( created, generation );
	if( !owned() || GET_PRIVATE( created ) )
		return NULL;
	CSvenShockRoach *roach = GetClassPtr( reinterpret_cast<CSvenShockRoach *>( &created->v ) );
	if( generation != SvenShockRifleEffectsGeneration() || !UTIL_IsValidEntity( pending.handle.Get() ) ||
		CBaseEntity::Instance( pending.handle.Get() ) != roach || !roach )
		return NULL;
	pending.identity = roach;
	const auto childValid = [&]() {
		return generation == SvenShockRifleEffectsGeneration() && UTIL_IsValidEntity( pending.handle.Get() ) &&
			CBaseEntity::Instance( pending.handle.Get() ) == roach;
	};
	if( !owned() )
		return NULL;
	roach->pev->classname = MAKE_STRING( "monster_shockroach" );
	roach->pev->origin = origin;
	roach->pev->owner = player->edict();
	roach->pev->angles.y = angles.y;
	roach->pev->spawnflags |= static_cast<int>( 0x80000000u );
	roach->Spawn();
	if( !owned() || !childValid() )
		return NULL;
	const Vector aim = player->pev->v_angle;
	if( !ShockDropFinite( aim ) )
		return NULL;
	Vector direction;
	UTIL_MakeVectorsPrivate( aim, direction, NULL, NULL );
	if( !owned() || !childValid() || !ShockDropFinite( direction ) || !ShockDropFinite( direction * 400 ) )
		return NULL;
	roach->pev->velocity = direction * 400;
	roach->SetTouch( NULL );
	roach->SetActivity( ACT_LEAP );
	if( !owned() || !childValid() )
		return NULL;
	if( m_fPrimed )
		roach->Prime();
	pending.published = TRUE;
	return roach;
}
