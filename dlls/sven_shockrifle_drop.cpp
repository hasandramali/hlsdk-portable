#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include "sven_shockrifle.h"
#include "sven_shockroach.h"
#include "sven_shockrifle_effects.h"
#include <cmath>

static BOOL ShockDropFinite( const Vector &value )
{
	return std::isfinite( value.x ) && std::isfinite( value.y ) && std::isfinite( value.z );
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
	struct PendingRoach
	{
		EHANDLE handle;
		CBaseEntity *identity;
		unsigned generation;
		BOOL published;
		PendingRoach( edict_t *entry, unsigned epoch ) : identity( NULL ), generation( epoch ), published( FALSE )
		{
			handle.Set( entry );
		}
		~PendingRoach()
		{
			if( published || generation != SvenShockRifleEffectsGeneration() || !handle.Get() )
				return;
			if( identity && CBaseEntity::Instance( handle.Get() ) == identity )
				UTIL_Remove( identity );
			else if( !GET_PRIVATE( handle.Get() ) )
				REMOVE_ENTITY( handle.Get() );
		}
	} pending( created, generation );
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
