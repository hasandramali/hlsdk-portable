#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"
#include "event_flags.h"
#include "sven_shockrifle.h"
#include "sven_shockrifle_effects.h"
#include <cmath>

static BOOL ShockBeamFinite( const Vector &value )
{
	return std::isfinite( value.x ) && std::isfinite( value.y ) && std::isfinite( value.z );
}

void CSvenShockRifle::SecondaryAttack()
{
	if( !m_fPrimaryActive )
		RunSecondary();
}

void CSvenShockRifle::RunSecondary()
{
	CBasePlayer *player = Owner();
	if( !player || m_fDepleted || m_iDropState != DROP_IDLE || m_fSecondaryActive || m_fBeamActive || !player->IsAlive() ||
		player->m_pActiveItem != this || !std::isfinite( gpGlobals->time ) ||
		!std::isfinite( pev->dmgtime ) || !std::isfinite( m_flNextConsume ) || Charges() < 0 ||
		m_iBeamState < 0 || m_iBeamState > 1 || !m_usBeam )
		return;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	m_fSecondaryActive = TRUE;
	m_fSecondaryCancelled = FALSE;
	FireSecondary();
	if( Valid( self, generation, this ) )
		m_fSecondaryActive = FALSE;
}

void CSvenShockRifle::FireSecondary()
{
	CBasePlayer *player = Owner();
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	const auto owned = [&]() {
		return Valid( self, generation, this ) && !m_fDepleted && !m_fSecondaryCancelled && Owner() == player &&
			player && player->IsAlive() && player->m_pActiveItem == this && std::isfinite( gpGlobals->time );
	};
	const Vector source = player->GetGunPosition();
	if( !owned() || !ShockBeamFinite( source ) )
		return;
	const Vector angles = player->pev->v_angle + player->pev->punchangle;
	if( !ShockBeamFinite( angles ) )
		return;
	UTIL_MakeVectors( angles );
	if( !owned() )
		return;
	if( ( player->pev->flags & FL_INWATER ) && SpendCharges( 5 ) )
		Deplete();
	if( !owned() )
		return;
	if( m_iBeamState == 1 )
	{
		FireBeam( source );
		if( !owned() || m_iBeamState != 1 )
			return;
		player->m_iWeaponVolume = 450;
		if( Charges() <= 0 )
			StopBeam();
		return;
	}
	if( m_iBeamState != 0 )
		return;
	if( Charges() <= 0 )
	{
		PlayEmptySound();
		return;
	}
	m_flNextConsume = gpGlobals->time;
	player->m_iWeaponVolume = 450;
	EMIT_SOUND_DYN( player->edict(), CHAN_WEAPON, "debris/beamstart15.wav", 1, ATTN_NORM, 0, 100 );
	if( !owned() || m_iBeamState != 0 )
		return;
	EMIT_SOUND_DYN( player->edict(), CHAN_STATIC, "weapons/lhit.wav", 1, ATTN_NORM, 0, 100 );
	if( !owned() || m_iBeamState != 0 )
		return;
	pev->dmgtime = static_cast<float>( static_cast<double>( gpGlobals->time ) + 0.2 );
	m_iBeamState = 1;
	SvenEnsureShockRifleMuzzleSprites( this, m_hMuzzles );
}

void CSvenShockRifle::FireBeam( const Vector &source )
{
	CBasePlayer *player = Owner();
	if( !player || m_fDepleted || ( m_fPrimaryActive && !m_fSecondaryActive ) ||
		( m_fSecondaryActive && m_fSecondaryCancelled ) || m_fBeamActive ||
		m_iBeamState != 1 || !player->IsAlive() ||
		player->m_pActiveItem != this || !std::isfinite( gpGlobals->time ) ||
		!std::isfinite( pev->dmgtime ) || !std::isfinite( m_flNextConsume ) || Charges() < 0 ||
		!m_usBeam || !ShockBeamFinite( source ) )
		return;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	m_fBeamActive = TRUE;
	TraceBeams( source );
	if( Valid( self, generation, this ) )
		m_fBeamActive = FALSE;
}

void CSvenShockRifle::TraceBeams( const Vector &source )
{
	CBasePlayer *player = Owner();
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	const auto owned = [&]() {
		return Valid( self, generation, this ) && !m_fDepleted &&
			!( m_fSecondaryActive && m_fSecondaryCancelled ) && m_iBeamState == 1 && Owner() == player &&
			player && player->IsAlive() && player->m_pActiveItem == this && std::isfinite( gpGlobals->time );
	};
	const Vector forward = gpGlobals->v_forward, right = gpGlobals->v_right, up = gpGlobals->v_up;
	if( !ShockBeamFinite( forward ) || !ShockBeamFinite( right ) || !ShockBeamFinite( up ) )
		return;
	const float coefficients[4][3] = { { 1, 0, 0 }, { 0.995f, -0.0995f, 0 },
		{ 0.995f, 0.0995f, 0 }, { 0.995f, 0, 0.0995f } };
	TraceResult traces[4] = {};
	Vector directions[4];
	EHANDLE hits[4];
	CBaseEntity *identities[4] = {};
	int weights[4] = {};
	BOOL mobile[4] = {}, areaDone[4] = {};
	int selected = -1;
	float nearest = 1024;
	for( unsigned index = 0; index < ARRAYSIZE( traces ); ++index )
	{
		directions[index] = forward * coefficients[index][0] + right * coefficients[index][1] + up * coefficients[index][2];
		const Vector end = source + directions[index] * 1024;
		if( !ShockBeamFinite( end ) )
			return;
		UTIL_TraceLine( source, end, dont_ignore_monsters, player->edict(), &traces[index] );
		if( !owned() )
			return;
		const TraceResult &trace = traces[index];
		if( !std::isfinite( trace.flFraction ) || trace.flFraction < 0 || trace.flFraction > 1 ||
			!ShockBeamFinite( trace.vecEndPos ) )
			continue;
		edict_t *hit = trace.pHit ? trace.pHit : INDEXENT( 0 );
		if( !UTIL_IsValidEntity( hit ) )
			continue;
		CBaseEntity *entity = CBaseEntity::Instance( hit );
		if( !entity )
			continue;
		hits[index].Set( hit );
		identities[index] = entity;
		if( trace.fAllSolid || trace.flFraction == 1 )
			continue;
		weights[index] = 1;
		mobile[index] = entity->pev->movetype == MOVETYPE_STEP || entity->pev->movetype == MOVETYPE_FLY;
		const float distance = 1024 - ( 1 - trace.flFraction ) * 1024;
		if( selected >= 0 && mobile[selected] && !mobile[index] )
			continue;
		if( ( mobile[index] && ( selected < 0 || !mobile[selected] ) ) || distance < nearest )
		{
			selected = index;
			nearest = distance;
		}
	}
	if( selected >= 0 && gpGlobals->time > pev->dmgtime )
	{
		for( unsigned index = 0; index < ARRAYSIZE( traces ); ++index )
			if( !mobile[index] )
			{
				weights[index] = 0;
				++weights[selected];
			}
		const float baseDamage = m_flDamageOverride > 0 ? m_flDamageOverride / 10 : CVAR_GET_FLOAT( "sk_plr_shockrifle_beam" );
		if( !owned() )
			return;
		for( unsigned index = 0; index < ARRAYSIZE( traces ); ++index )
		{
			const auto targetValid = [&]() {
				return UTIL_IsValidEntity( hits[index].Get() ) &&
					CBaseEntity::Instance( hits[index].Get() ) == identities[index];
			};
			if( !weights[index] || !targetValid() )
				continue;
			CBaseEntity *target = identities[index];
			const float damage = baseDamage * weights[index];
			if( target->pev->takedamage == DAMAGE_NO || !std::isfinite( damage ) || damage < 0 )
				continue;
			ClearMultiDamage();
			const BOOL isPlayer = target->IsPlayer();
			if( !owned() )
				return;
			if( !targetValid() )
				continue;
			BOOL friendly = FALSE;
			if( isPlayer )
			{
				const BOOL alive = target->IsAlive();
				if( !owned() )
					return;
				if( !targetValid() )
					continue;
				if( alive )
				{
					friendly = player->IRelationship( target ) < 0;
					if( !owned() )
						return;
					if( !targetValid() )
						continue;
				}
			}
			if( friendly )
			{
				const float armor = target->pev->armorvalue, capacity = target->pev->armortype;
				if( std::isfinite( armor ) && std::isfinite( capacity ) && armor < capacity &&
					std::isfinite( m_flArmorRecharge ) && m_flArmorRecharge > 0 )
					target->pev->armorvalue = static_cast<float>( Q_min( static_cast<double>( armor ) + m_flArmorRecharge, capacity ) );
			}
			else
			{
				target->TraceAttack( player->pev, damage, directions[index], &traces[index], DMG_SHOCK | ( 1 << 27 ) );
				if( !owned() || !targetValid() )
				{
					ClearMultiDamage();
					if( !owned() )
						return;
					continue;
				}
				if( gMultiDamage.pEntity == target )
					ApplyMultiDamage( player->pev, player->pev );
				if( !owned() )
					return;
				if( !targetValid() )
					continue;
			}
			if( !areaDone[index] )
			{
				int count = 0;
				for( unsigned other = 0; other < ARRAYSIZE( traces ); ++other )
					if( traces[other].pHit == traces[index].pHit &&
						hits[other].Get() == hits[index].Get() && identities[other] == target )
					{
						areaDone[other] = TRUE;
						++count;
					}
				const Vector center = target->Center();
				if( !owned() )
					return;
				if( targetValid() && ShockBeamFinite( center ) && std::isfinite( damage * count ) )
					SvenShockRifleAreaHit( this, center, hits[index].Get(), damage * count, m_iArcSprite );
				if( !owned() )
					return;
			}
		}
		pev->dmgtime = gpGlobals->time + 0.2f;
	}
	if( gpGlobals->time >= m_flNextConsume )
	{
		if( SpendCharges( 1 ) )
			Deplete();
		if( !owned() )
			return;
		m_flNextConsume = gpGlobals->time + 0.08f;
	}
	PLAYBACK_EVENT_FULL( FEV_NOTHOST, player->edict(), m_usBeam, 0, g_vecZero, g_vecZero, 0, 0, 0, 0, 0, 0 );
}
