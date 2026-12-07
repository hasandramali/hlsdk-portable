#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"
#include "effects.h"
#include "sven_shockrifle_effects.h"
#include <cmath>

static CBasePlayerWeapon *shockAreaWeapons[8];
static unsigned shockAreaGeneration;

class ShockAreaScope
{
public:
	explicit ShockAreaScope( CBasePlayerWeapon *weapon ) :
		m_Slot( ARRAYSIZE( shockAreaWeapons ) ), m_Generation( shockAreaGeneration )
	{
		for( unsigned index = 0; index < ARRAYSIZE( shockAreaWeapons ); ++index )
		{
			if( shockAreaWeapons[index] == weapon )
				return;
			if( !shockAreaWeapons[index] )
			{
				shockAreaWeapons[index] = weapon;
				m_Slot = index;
				return;
			}
		}
	}
	~ShockAreaScope()
	{
		if( Entered() )
			shockAreaWeapons[m_Slot] = NULL;
	}
	BOOL Entered() const
	{
		return m_Generation == shockAreaGeneration && m_Slot < ARRAYSIZE( shockAreaWeapons );
	}

private:
	ShockAreaScope( const ShockAreaScope & );
	ShockAreaScope &operator=( const ShockAreaScope & );
	unsigned m_Slot;
	unsigned m_Generation;
};

void SvenResetShockRifleEffects()
{
	for( unsigned index = 0; index < ARRAYSIZE( shockAreaWeapons ); ++index )
		shockAreaWeapons[index] = NULL;
	++shockAreaGeneration;
}

static BOOL ShockAreaFiniteVector( const Vector &value )
{
	return std::isfinite( value.x ) && std::isfinite( value.y ) && std::isfinite( value.z );
}

void SvenShockRifleAreaHit( CBasePlayerWeapon *weapon, const Vector &impactOrigin,
	edict_t *ignoredEntity, float strength, int spriteIndex )
{
	const Vector origin = impactOrigin;
	if( !weapon || !weapon->m_pPlayer || !ShockAreaFiniteVector( origin ) ||
		!std::isfinite( strength ) || strength <= 0 )
		return;
	ShockAreaScope scope( weapon );
	if( !scope.Entered() )
		return;
	CBasePlayer *owner = weapon->m_pPlayer;
	EHANDLE self, ownerHandle, ignored;
	self = weapon;
	ownerHandle = owner;
	ignored.Set( UTIL_IsValidEntity( ignoredEntity ) ? ignoredEntity : NULL );
	const auto contextValid = [&]() -> BOOL
	{
		return scope.Entered() && UTIL_IsValidEntity( self.Get() ) && UTIL_IsValidEntity( ownerHandle.Get() ) &&
			CBaseEntity::Instance( self.Get() ) == weapon && CBaseEntity::Instance( ownerHandle.Get() ) == owner &&
			weapon->m_pPlayer == owner && owner->m_pActiveItem == weapon;
	};
	if( !contextValid() )
		return;
	const float damage = strength / 1.5f;
	EHANDLE pending;
	pending.Set( FIND_ENTITY_IN_SPHERE( NULL, origin, 256 ) );
	int previousIndex = 0;
	int remaining = gpGlobals->maxEntities;
	while( remaining-- > 0 )
	{
		if( !contextValid() )
			return;
		edict_t *cursor = pending.Get();
		if( FNullEnt( cursor ) )
			break;
		const int index = ENTINDEX( cursor );
		if( index <= previousIndex || index >= gpGlobals->maxEntities )
			break;
		previousIndex = index;
		EHANDLE targetHandle;
		targetHandle.Set( cursor );
		pending.Set( FIND_ENTITY_IN_SPHERE( cursor, origin, 256 ) );
		if( !contextValid() )
			return;
		if( !UTIL_IsValidEntity( targetHandle.Get() ) )
			continue;
		CBaseEntity *target = CBaseEntity::Instance( cursor );
		if( !target || target == owner || target->pev->takedamage == DAMAGE_NO ||
			target->pev->deadflag == DEAD_DEAD )
			continue;
		const Vector destination = target->BodyTarget( origin );
		if( !contextValid() )
			return;
		if( !UTIL_IsValidEntity( targetHandle.Get() ) ||
			CBaseEntity::Instance( targetHandle.Get() ) != target || !ShockAreaFiniteVector( destination ) )
			continue;
		TraceResult trace = {};
		UTIL_TraceLine( origin, destination, dont_ignore_monsters,
			UTIL_IsValidEntity( ignored.Get() ) ? ignored.Get() : NULL, &trace );
		if( !contextValid() )
			return;
		if( !UTIL_IsValidEntity( targetHandle.Get() ) ||
			CBaseEntity::Instance( targetHandle.Get() ) != target || !std::isfinite( trace.flFraction ) ||
			trace.flFraction < 0 || trace.flFraction > 1 ||
			( trace.flFraction != 1 && trace.pHit != targetHandle.Get() ) )
			continue;
		if( trace.fStartSolid )
		{
			trace.vecEndPos = origin;
			trace.flFraction = 0;
		}
		const Vector endpoint = trace.vecEndPos;
		if( !ShockAreaFiniteVector( endpoint ) )
			continue;
		if( trace.flFraction == 1 )
			target->TakeDamage( owner->pev, owner->pev, damage, DMG_SHOCK | ( 1 << 27 ) );
		else
		{
			const Vector delta = endpoint - origin;
			if( !ShockAreaFiniteVector( delta ) || !std::isfinite( delta.Length() ) )
				continue;
			ClearMultiDamage();
			target->TraceAttack( owner->pev, damage, delta.Normalize(), &trace, DMG_SHOCK | ( 1 << 27 ) );
			if( !contextValid() || !UTIL_IsValidEntity( targetHandle.Get() ) ||
				CBaseEntity::Instance( targetHandle.Get() ) != target )
			{
				ClearMultiDamage();
				if( !contextValid() )
					return;
				continue;
			}
			ApplyMultiDamage( owner->pev, owner->pev );
		}
		if( !contextValid() )
			return;
		if( spriteIndex > 0 && spriteIndex <= 0x7fff )
		{
			MESSAGE_BEGIN( MSG_BROADCAST, SVC_TEMPENTITY );
				WRITE_BYTE( TE_BEAMPOINTS );
				WRITE_COORD( origin.x );
				WRITE_COORD( origin.y );
				WRITE_COORD( origin.z );
				WRITE_COORD( endpoint.x );
				WRITE_COORD( endpoint.y );
				WRITE_COORD( endpoint.z );
				WRITE_SHORT( spriteIndex );
				WRITE_BYTE( 0 );
				WRITE_BYTE( 0 );
				WRITE_BYTE( 1 );
				WRITE_BYTE( 20 );
				WRITE_BYTE( 100 );
				WRITE_BYTE( 96 );
				WRITE_BYTE( 180 );
				WRITE_BYTE( 255 );
				WRITE_BYTE( 255 );
				WRITE_BYTE( 50 );
			MESSAGE_END();
		}
	}
}

CSprite *SvenCreateShockRifleMuzzleSprite( CBasePlayerWeapon *weapon, int attachment )
{
	if( !weapon || !weapon->m_pPlayer || attachment < 1 || attachment > 4 )
		return NULL;
	ShockAreaScope scope( weapon );
	if( !scope.Entered() )
		return NULL;
	CBasePlayer *owner = weapon->m_pPlayer;
	EHANDLE self, ownerHandle;
	self = weapon;
	ownerHandle = owner;
	const auto contextValid = [&]() -> BOOL
	{
		return scope.Entered() && UTIL_IsValidEntity( self.Get() ) && UTIL_IsValidEntity( ownerHandle.Get() ) &&
			CBaseEntity::Instance( self.Get() ) == weapon && CBaseEntity::Instance( ownerHandle.Get() ) == owner &&
			weapon->m_pPlayer == owner && owner->m_pActiveItem == weapon;
	};
	if( !contextValid() )
		return NULL;
	const int ownerIndex = ENTINDEX( ownerHandle.Get() );
	if( !contextValid() || ownerIndex <= 0 || ownerIndex >= gpGlobals->maxEntities )
		return NULL;
	CSprite *sprite = CSprite::SpriteCreate( "sprites/blueflare1.spr", g_vecZero, FALSE );
	if( !sprite )
		return NULL;
	EHANDLE spriteHandle;
	spriteHandle = sprite;
	if( !UTIL_IsValidEntity( spriteHandle.Get() ) ||
		CBaseEntity::Instance( spriteHandle.Get() ) != sprite )
		return NULL;
	if( !contextValid() )
	{
		UTIL_Remove( sprite );
		return NULL;
	}
	sprite->SetScale( 0.5f );
	sprite->SetTransparency( kRenderGlow, 96, 180, 255, 255, kRenderFxNoDissipation );
	sprite->pev->framerate = 0;
	sprite->pev->effects |= 0x8000;
	sprite->pev->skin = ownerIndex;
	sprite->pev->body = attachment;
	sprite->pev->aiment = ownerHandle.Get();
	sprite->pev->movetype = MOVETYPE_FOLLOW;
	return sprite;
}
