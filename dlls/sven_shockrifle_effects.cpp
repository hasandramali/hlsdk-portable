#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"
#include "effects.h"
#include "customentity.h"
#include "sven_shockrifle_effects.h"
#include <cmath>

static CBasePlayerWeapon *shockAreaWeapons[8];
static unsigned shockAreaGeneration;
static const char *const shockSparkSounds[] =
{
	"buttons/spark1.wav", "buttons/spark2.wav", "buttons/spark3.wav",
	"buttons/spark4.wav", "buttons/spark5.wav", "buttons/spark6.wav"
};

int SvenPrecacheShockRifleEffects()
{
	PRECACHE_MODEL( "sprites/blueflare1.spr" );
	const int sprite = PRECACHE_MODEL( "sprites/lgtning.spr" );
	for( unsigned index = 0; index < ARRAYSIZE( shockSparkSounds ); ++index )
		PRECACHE_SOUND( shockSparkSounds[index] );
	return sprite;
}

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

unsigned SvenShockRifleEffectsGeneration()
{
	return shockAreaGeneration;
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
	if( !scope.Entered() || !sprite )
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
	sprite->pev->spawnflags |= SF_SPRITE_TEMPORARY;
	sprite->pev->skin = ownerIndex;
	sprite->pev->body = attachment;
	sprite->pev->aiment = ownerHandle.Get();
	sprite->pev->movetype = MOVETYPE_FOLLOW;
	return sprite;
}

void SvenRemoveShockRifleMuzzleSprites( EHANDLE ( &sprites )[4] )
{
	const unsigned generation = shockAreaGeneration;
	EHANDLE removed[4] = { sprites[0], sprites[1], sprites[2], sprites[3] };
	for( unsigned index = 0; index < ARRAYSIZE( removed ); ++index )
		sprites[index] = NULL;
	for( unsigned index = 0; index < ARRAYSIZE( removed ); ++index )
	{
		if( generation != shockAreaGeneration )
			return;
		if( UTIL_IsValidEntity( removed[index].Get() ) )
		{
			CBaseEntity *sprite = CBaseEntity::Instance( removed[index].Get() );
			if( sprite )
				UTIL_Remove( sprite );
		}
	}
}

BOOL SvenEnsureShockRifleMuzzleSprites( CBasePlayerWeapon *weapon, EHANDLE ( &sprites )[4] )
{
	if( !weapon || !weapon->m_pPlayer )
		return FALSE;
	const unsigned generation = shockAreaGeneration;
	CBasePlayer *owner = weapon->m_pPlayer;
	EHANDLE self, ownerHandle, created[4] = {};
	self = weapon;
	ownerHandle = owner;
	const auto weaponExists = [&]() -> BOOL
	{
		return generation == shockAreaGeneration && UTIL_IsValidEntity( self.Get() ) &&
			CBaseEntity::Instance( self.Get() ) == weapon;
	};
	const auto contextValid = [&]() -> BOOL
	{
		return weaponExists() && UTIL_IsValidEntity( ownerHandle.Get() ) &&
			CBaseEntity::Instance( ownerHandle.Get() ) == owner &&
			weapon->m_pPlayer == owner && owner->m_pActiveItem == weapon;
	};
	const auto discardCreated = [&]()
	{
		if( generation != shockAreaGeneration )
			return;
		if( weaponExists() )
			for( unsigned index = 0; index < ARRAYSIZE( created ); ++index )
				if( created[index].Get() && sprites[index].Get() == created[index].Get() )
					sprites[index] = NULL;
		SvenRemoveShockRifleMuzzleSprites( created );
	};
	if( !contextValid() )
		return FALSE;
	BOOL complete = TRUE;
	for( unsigned index = 0; index < ARRAYSIZE( created ); ++index )
	{
		if( !contextValid() )
		{
			discardCreated();
			return FALSE;
		}
		if( UTIL_IsValidEntity( sprites[index].Get() ) && CBaseEntity::Instance( sprites[index].Get() ) )
			continue;
		sprites[index] = NULL;
		CSprite *sprite = SvenCreateShockRifleMuzzleSprite( weapon, index + 1 );
		if( !contextValid() )
		{
			discardCreated();
			return FALSE;
		}
		if( !sprite )
		{
			complete = FALSE;
			continue;
		}
		EHANDLE pending[4] = {};
		pending[0] = sprite;
		if( UTIL_IsValidEntity( sprites[index].Get() ) && CBaseEntity::Instance( sprites[index].Get() ) &&
			CBaseEntity::Instance( sprites[index].Get() ) != sprite )
		{
			SvenRemoveShockRifleMuzzleSprites( pending );
			complete = FALSE;
			continue;
		}
		sprites[index] = sprite;
		created[index] = sprite;
	}
	if( !contextValid() )
	{
		discardCreated();
		return FALSE;
	}
	return complete;
}

void SvenShockRifleLowChargeEffects( CBasePlayerWeapon *weapon )
{
	if( !weapon || !weapon->m_pPlayer )
		return;
	ShockAreaScope scope( weapon );
	if( !scope.Entered() )
		return;
	CBasePlayer *owner = weapon->m_pPlayer;
	EHANDLE self, ownerHandle;
	self = weapon;
	ownerHandle = owner;
	const int ammo = weapon->m_iPrimaryAmmoType;
	if( ammo < 0 || ammo >= MAX_AMMO_SLOTS )
		return;
	const int charge = owner->m_rgAmmo[ammo];
	if( charge < 0 || charge >= 30 )
		return;
	const unsigned seed = owner->random_seed;
	const auto contextValid = [&]() -> BOOL
	{
		return scope.Entered() && UTIL_IsValidEntity( self.Get() ) && UTIL_IsValidEntity( ownerHandle.Get() ) &&
			CBaseEntity::Instance( self.Get() ) == weapon && CBaseEntity::Instance( ownerHandle.Get() ) == owner &&
			weapon->m_pPlayer == owner && owner->m_pActiveItem == weapon &&
			weapon->m_iPrimaryAmmoType == ammo && owner->m_rgAmmo[ammo] == charge && owner->random_seed == seed &&
			owner->pev->deadflag == DEAD_NO && std::isfinite( owner->pev->health ) && owner->pev->health > 0 &&
			std::isfinite( gpGlobals->time ) && std::isfinite( gpGlobals->time + 0.05f );
	};
	if( !contextValid() )
		return;
	const float fraction = Q_min( ( 30 - charge ) / 5.0f, 1.0f );
	const float gate = UTIL_SharedRandomFloat( seed, 0, 1 );
	if( !contextValid() || !std::isfinite( gate ) || gate < 0 || gate >= fraction )
		return;
	const int attachment = RANDOM_LONG( 1, 4 );
	if( !contextValid() || attachment < 1 || attachment > 4 )
		return;
	const int baseWidth = (int)( 5 + 20 * fraction );
	const float width = UTIL_SharedRandomFloat( seed, baseWidth, baseWidth + 30 * fraction );
	if( !contextValid() || !std::isfinite( width ) || width < baseWidth || width > baseWidth + 30 * fraction )
		return;
	Vector angles = owner->pev->v_angle;
	angles.x *= 9;
	if( !ShockAreaFiniteVector( angles ) )
		return;
	UTIL_MakeVectors( angles );
	if( !contextValid() )
		return;
	const Vector forward = gpGlobals->v_forward, right = gpGlobals->v_right;
	const Vector source = owner->GetGunPosition();
	if( !contextValid() || !ShockAreaFiniteVector( source ) ||
		!ShockAreaFiniteVector( forward ) || !ShockAreaFiniteVector( right ) )
		return;
	const float jitter = 8 + 16 * fraction;
	Vector offset;
	for( int axis = 0; axis < 3; ++axis )
	{
		offset[axis] = UTIL_SharedRandomFloat( seed, -jitter, jitter );
		if( !contextValid() || !std::isfinite( offset[axis] ) || offset[axis] < -jitter || offset[axis] > jitter )
			return;
	}
	const Vector point = source + forward * 24 + right * 4 + offset;
	const float now = gpGlobals->time;
	if( !ShockAreaFiniteVector( point ) || !std::isfinite( now ) || !std::isfinite( now + 0.05f ) )
		return;
	const int ownerIndex = ENTINDEX( ownerHandle.Get() );
	if( !contextValid() || ownerIndex <= 0 || ownerIndex > 0x0fff || ownerIndex >= gpGlobals->maxEntities )
		return;
	CBeam *beam = CBeam::BeamCreate( "sprites/lgtning.spr", (int)width );
	if( !scope.Entered() )
		return;
	EHANDLE beamHandle;
	beamHandle = beam;
	const auto beamValid = [&]() -> BOOL
	{
		return scope.Entered() && UTIL_IsValidEntity( beamHandle.Get() ) &&
			CBaseEntity::Instance( beamHandle.Get() ) == beam;
	};
	if( !contextValid() )
	{
		if( beamValid() )
			UTIL_Remove( beam );
		return;
	}
	if( beam && beamValid() )
	{
		beam->SetType( BEAM_ENTPOINT );
		beam->SetStartPos( point );
		beam->SetEndEntity( ownerIndex );
		if( !contextValid() || !beamValid() )
		{
			if( beamValid() )
				UTIL_Remove( beam );
			return;
		}
		beam->SetStartAttachment( 0 );
		beam->SetEndAttachment( attachment );
		beam->RelinkBeam();
		if( !contextValid() || !beamValid() )
		{
			if( beamValid() )
				UTIL_Remove( beam );
			return;
		}
		beam->pev->spawnflags |= SF_BEAM_TEMPORARY;
		beam->SetFlags( BEAM_FSHADEIN );
		beam->SetScrollRate( 50 );
		beam->SetNoise( 100 );
		beam->SetColor( 96, 180, 255 );
		beam->LiveForTime( 0.05f );
	}
	const float soundGate = UTIL_SharedRandomFloat( seed, 0, 1 );
	if( !contextValid() || !std::isfinite( soundGate ) || soundGate <= 0.7 || soundGate > 1 )
		return;
	const int sound = RANDOM_LONG( 0, ARRAYSIZE( shockSparkSounds ) - 1 );
	if( !contextValid() || sound < 0 || sound >= (int)ARRAYSIZE( shockSparkSounds ) )
		return;
	EMIT_SOUND_DYN( ownerHandle.Get(), CHAN_AUTO, shockSparkSounds[sound], 1, ATTN_NORM, 0,
		(int)( 100 + 20 * fraction ) );
}
