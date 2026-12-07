#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "effects.h"
#include "decals.h"
#include "customentity.h"
#include <cmath>

extern int gmsgShkFlash;

class CSvenShockBeam : public CBaseEntity
{
public:
	void Spawn();
	void Precache();
	void Touch( CBaseEntity *other );
	void UpdateOnRemove();
	void EXPORT CreateBeams();
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];

private:
	void RemoveBeams();
	EHANDLE m_hBeams[2];
	BOOL m_fImpacted;
};

LINK_ENTITY_TO_CLASS( shock_beam, CSvenShockBeam )

TYPEDESCRIPTION CSvenShockBeam::m_SaveData[] =
{
	DEFINE_ARRAY( CSvenShockBeam, m_hBeams, FIELD_EHANDLE, 2 ),
	DEFINE_FIELD( CSvenShockBeam, m_fImpacted, FIELD_BOOLEAN ),
};

IMPLEMENT_SAVERESTORE( CSvenShockBeam, CBaseEntity )

void CSvenShockBeam::Precache()
{
	PRECACHE_MODEL( "models/shock_effect.mdl" );
	PRECACHE_MODEL( "sprites/redflare2.spr" );
	PRECACHE_MODEL( "sprites/lgtning.spr" );
	PRECACHE_SOUND( "weapons/shock_impact.wav" );
}

void CSvenShockBeam::Spawn()
{
	Precache();
	pev->classname = MAKE_STRING( "shock_beam" );
	pev->movetype = MOVETYPE_BOUNCEMISSILE;
	pev->solid = SOLID_BBOX;
	m_fImpacted = FALSE;
	m_hBeams[0] = m_hBeams[1] = NULL;
	SET_MODEL( edict(), "models/shock_effect.mdl" );
	UTIL_SetSize( pev, g_vecZero, g_vecZero );
	UTIL_SetOrigin( pev, pev->origin );
	SetThink( &CSvenShockBeam::CreateBeams );
	pev->nextthink = gpGlobals->time;
}

void CSvenShockBeam::RemoveBeams()
{
	EHANDLE beams[2] = { m_hBeams[0], m_hBeams[1] };
	m_hBeams[0] = m_hBeams[1] = NULL;
	for( unsigned index = 0; index < ARRAYSIZE( beams ); ++index )
		if( UTIL_IsValidEntity( beams[index].Get() ) )
		{
			CBaseEntity *beam = beams[index];
			beam->pev->skin &= 0xfff;
			beam->pev->sequence &= 0xfff;
			UTIL_Remove( beam );
		}
}

void CSvenShockBeam::UpdateOnRemove()
{
	EHANDLE self;
	self = this;
	m_fImpacted = TRUE;
	SetTouch( NULL );
	SetThink( NULL );
	RemoveBeams();
	if( (CBaseEntity *)self == this )
		CBaseEntity::UpdateOnRemove();
}

void CSvenShockBeam::CreateBeams()
{
	EHANDLE self;
	self = this;
	SetThink( NULL );
	if( m_fImpacted )
		return;
	for( unsigned index = 0; index < ARRAYSIZE( m_hBeams ); ++index )
	{
		if( UTIL_IsValidEntity( m_hBeams[index].Get() ) )
			continue;
		CBeam *beam = CBeam::BeamCreate( "sprites/lgtning.spr", index ? 80 : 40 );
		if( !UTIL_IsValidEntity( self.Get() ) || m_fImpacted )
		{
			if( beam )
				UTIL_Remove( beam );
			return;
		}
		if( !beam )
			continue;
		m_hBeams[index] = beam;
		EHANDLE beamHandle;
		beamHandle = beam;
		beam->EntsInit( entindex(), entindex() );
		if( !UTIL_IsValidEntity( self.Get() ) || m_fImpacted )
			return;
		if( !UTIL_IsValidEntity( beamHandle.Get() ) )
			continue;
		beam->SetStartAttachment( 1 );
		beam->SetEndAttachment( 0 );
		beam->SetColor( index ? 85 : 180, index ? 200 : 255, index ? 255 : 96 );
		beam->SetBrightness( index ? 200 : 100 );
		beam->SetNoise( index ? 0 : 40 );
		beam->SetFlags( BEAM_FSHADEOUT );
	}
}

void CSvenShockBeam::Touch( CBaseEntity *other )
{
	if( m_fImpacted || !other )
		return;
	EHANDLE self, target, owner;
	self = this;
	target = other;
	owner = CBaseEntity::Instance( pev->owner );
	m_fImpacted = TRUE;
	SetTouch( NULL );
	SetThink( NULL );
	RemoveBeams();
	if( !UTIL_IsValidEntity( self.Get() ) )
		return;
	pev->velocity = g_vecZero;
	const Vector origin = pev->origin;
	if( UTIL_IsValidEntity( target.Get() ) && other->pev->takedamage != DAMAGE_NO )
	{
		CBaseEntity *attacker = UTIL_IsValidEntity( owner.Get() ) ? (CBaseEntity *)owner : NULL;
		if( other->pev->health <= 10 && ( other->pev->flags & FL_CLIENT ) && RANDOM_LONG( 0, 5 ) == 5 )
			other->Killed( pev, GIB_ALWAYS );
		else
		{
			const char *skill = attacker && ( attacker->pev->flags & FL_CLIENT ) ?
				"sk_plr_shockrifle" : "sk_shocktrooper_maxcharge";
			const float damage = CVAR_GET_FLOAT( skill );
			if( std::isfinite( damage ) && damage > 0 )
				other->TakeDamage( pev, attacker ? attacker->pev : NULL, damage, DMG_SHOCK | ( 1 << 27 ) );
		}
		if( !UTIL_IsValidEntity( self.Get() ) )
			return;
		if( UTIL_IsValidEntity( target.Get() ) )
		{
			const int color = other->BloodColor();
			if( !UTIL_IsValidEntity( self.Get() ) )
				return;
			UTIL_BloodDrips( origin, g_vecZero, color, 15 );
		}
	}
	else
	{
		UTIL_Sparks( origin );
		TraceResult trace = UTIL_GetGlobalTrace();
		UTIL_DecalTrace( &trace, DECAL_OFSCORCH1 + RANDOM_LONG( 0, 2 ) );
	}
	if( !UTIL_IsValidEntity( self.Get() ) )
		return;
	if( gmsgShkFlash )
	{
		MESSAGE_BEGIN( MSG_PVS, gmsgShkFlash, origin );
		for( unsigned axis = 0; axis < 3; ++axis )
		{
			int bits;
			const float coordinate = origin[axis];
			memcpy( &bits, &coordinate, sizeof( bits ) );
			WRITE_LONG( bits );
		}
		WRITE_BYTE( 1 );
		MESSAGE_END();
	}
	SetThink( &CBaseEntity::SUB_Remove );
	pev->nextthink = gpGlobals->time;
}
