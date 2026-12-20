#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"
#include "gamerules.h"
#include "event_flags.h"
#include "sven_shockrifle.h"
#include "sven_shockrifle_effects.h"
#include <cmath>

extern int gmsgSRPrimed;
extern int gmsgSRPrimedOff;
extern int gmsgSRDetonate;

TYPEDESCRIPTION CSvenShockRifle::m_SaveData[] =
{
	DEFINE_FIELD( CSvenShockRifle, m_hOwner, FIELD_EHANDLE ),
	DEFINE_ARRAY( CSvenShockRifle, m_hMuzzles, FIELD_EHANDLE, 4 ),
	DEFINE_FIELD( CSvenShockRifle, m_fPrimed, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenShockRifle, m_fDepleted, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenShockRifle, m_iBeamState, FIELD_INTEGER ),
	DEFINE_FIELD( CSvenShockRifle, m_flDamageOverride, FIELD_FLOAT ),
	DEFINE_FIELD( CSvenShockRifle, m_flArmorRecharge, FIELD_FLOAT ),
	DEFINE_FIELD( CSvenShockRifle, m_flNextDecay, FIELD_TIME ),
	DEFINE_FIELD( CSvenShockRifle, m_flNextConsume, FIELD_TIME ),
	DEFINE_FIELD( CSvenShockRifle, m_flNextPrimaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenShockRifle, m_flNextSecondaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenShockRifle, m_flTimeWeaponIdle, FIELD_TIME ),
};

BOOL CSvenShockRifle::Valid( EHANDLE &self, unsigned generation, const CSvenShockRifle *expected )
{
	return generation == SvenShockRifleEffectsGeneration() && UTIL_IsValidEntity( self.Get() ) &&
		CBaseEntity::Instance( self.Get() ) == expected;
}

int CSvenShockRifle::Save( CSave &save )
{
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	if( !CBasePlayerWeapon::Save( save ) || !Valid( self, generation, this ) )
		return 0;
	const int result = save.WriteFields( "CSvenShockRifle", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
	return Valid( self, generation, this ) ? result : 0;
}

int CSvenShockRifle::Restore( CRestore &restore )
{
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	if( !CBasePlayerWeapon::Restore( restore ) || !Valid( self, generation, this ) )
		return 0;
	if( !restore.ReadFields( "CSvenShockRifle", this, m_SaveData, ARRAYSIZE( m_SaveData ) ) ||
		!Valid( self, generation, this ) )
		return 0;
	m_fInReload = FALSE;
	m_fPrimaryActive = FALSE;
	m_fSecondaryActive = FALSE;
	m_fSecondaryCancelled = FALSE;
	m_fBeamActive = FALSE;
	m_iDropState = DROP_IDLE;
	return m_iBeamState >= 0 && m_iBeamState <= 1 && std::isfinite( m_flDamageOverride ) &&
		std::isfinite( m_flArmorRecharge ) && m_flArmorRecharge >= 0 && m_flArmorRecharge <= 20 &&
		std::isfinite( m_flNextDecay ) && std::isfinite( m_flNextConsume ) &&
		std::isfinite( m_flNextPrimaryAttack ) && std::isfinite( m_flNextSecondaryAttack ) &&
		std::isfinite( m_flTimeWeaponIdle );
}

void CSvenShockRifle::Precache()
{
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	const char *models[] = { "models/v_shock.mdl", "models/w_shock_rifle.mdl", "models/p_shock.mdl" };
	for( unsigned index = 0; index < ARRAYSIZE( models ); ++index )
	{
		PRECACHE_MODEL( models[index] );
		if( !Valid( self, generation, this ) )
			return;
	}
	if( pev->model && strcmp( STRING( pev->model ), "models/w_shock_rifle.mdl" ) )
	{
		PRECACHE_MODEL( STRING( pev->model ) );
		if( !Valid( self, generation, this ) )
			return;
	}
	const char *sounds[] = { "weapons/shock_discharge.wav", "weapons/shock_discharge2.wav",
		"weapons/shock_draw.wav", "weapons/shock_fire.wav", "weapons/shock_impact.wav",
		"weapons/shock_recharge.wav", "debris/beamstart15.wav", "weapons/lhit.wav", "weapons/lhit_end.wav" };
	for( unsigned index = 0; index < ARRAYSIZE( sounds ); ++index )
	{
		PRECACHE_SOUND( sounds[index] );
		if( !Valid( self, generation, this ) )
			return;
	}
	const int arcSprite = SvenPrecacheShockRifleEffects();
	if( !Valid( self, generation, this ) )
		return;
	m_iArcSprite = arcSprite;
	UTIL_PrecacheOther( "monster_shockroach" );
	if( !Valid( self, generation, this ) )
		return;
	UTIL_PrecacheOther( "shock_beam" );
	if( !Valid( self, generation, this ) )
		return;
	const unsigned short fire = PRECACHE_EVENT( 1, "events/shockrifle.sc" );
	if( !Valid( self, generation, this ) )
		return;
	const unsigned short beam = PRECACHE_EVENT( 1, "events/shockriflebeam.sc" );
	if( !Valid( self, generation, this ) )
		return;
	m_usFire = fire;
	m_usBeam = beam;
}

void CSvenShockRifle::Spawn()
{
	pev->classname = MAKE_STRING( "weapon_shockrifle" );
	m_iId = 28;
	m_bExclusiveHold = TRUE;
	m_hOwner = NULL;
	for( unsigned index = 0; index < ARRAYSIZE( m_hMuzzles ); ++index )
		m_hMuzzles[index] = NULL;
	m_fPrimed = FALSE;
	m_fDepleted = FALSE;
	m_fPrimaryActive = FALSE;
	m_fSecondaryActive = FALSE;
	m_fSecondaryCancelled = FALSE;
	m_fBeamActive = FALSE;
	m_iDropState = DROP_IDLE;
	m_iBeamState = 0;
	m_iClip = WEAPON_NOCLIP;
	m_iDefaultAmmo = 100;
	m_flNextDecay = m_flNextConsume = 0;
	m_flDamageOverride = std::isfinite( pev->dmg ) ? pev->dmg : 0;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	Precache();
	if( !Valid( self, generation, this ) )
		return;
	const float armor = CVAR_GET_FLOAT( "sk_plr_shockrifle_recharge" );
	if( !Valid( self, generation, this ) )
		return;
	m_flArmorRecharge = std::isfinite( armor ) ? Q_min( Q_max( armor, 0.0f ), 20.0f ) : 0;
	if( !pev->model )
		pev->model = MAKE_STRING( "models/w_shock_rifle.mdl" );
	SET_MODEL( edict(), STRING( pev->model ) );
	if( Valid( self, generation, this ) )
		FallInit();
}

int CSvenShockRifle::GetItemInfo( ItemInfo *info )
{
	if( !info )
		return 0;
	memset( info, 0, sizeof( *info ) );
	info->pszName = "weapon_shockrifle";
	info->pszAmmo1 = "shock charges";
	info->iMaxAmmo1 = 100;
	info->iMaxAmmo2 = -1;
	info->iMaxClip = WEAPON_NOCLIP;
	info->iSlot = 9;
	info->iPosition = 0;
	info->iId = m_iId = 28;
	info->iFlags = ITEM_FLAG_NOAUTORELOAD | ITEM_FLAG_NOAUTOSWITCHEMPTY;
	info->iWeight = 25;
	return 1;
}

int CSvenShockRifle::AddToPlayer( CBasePlayer *player )
{
	if( m_fDepleted )
		return 0;
	EHANDLE self, owner;
	self = this;
	owner = player;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	if( !UTIL_IsValidEntity( owner.Get() ) || CBaseEntity::Instance( owner.Get() ) != player )
		return 0;
	const int result = CBasePlayerWeapon::AddToPlayer( player );
	if( !Valid( self, generation, this ) || !UTIL_IsValidEntity( owner.Get() ) ||
		CBaseEntity::Instance( owner.Get() ) != player || m_pPlayer != player )
		return 0;
	if( result )
		m_hOwner = player;
	return result;
}

CBasePlayer *CSvenShockRifle::Owner()
{
	return UTIL_IsValidEntity( m_hOwner.Get() ) && CBaseEntity::Instance( m_hOwner.Get() ) == m_pPlayer ?
		m_pPlayer : NULL;
}

int CSvenShockRifle::Charges()
{
	CBasePlayer *player = Owner();
	if( !player || m_iPrimaryAmmoType < 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS )
		return -1;
	return player->m_rgAmmo[m_iPrimaryAmmoType];
}

BOOL CSvenShockRifle::SpendCharges( int amount )
{
	CBasePlayer *player = Owner();
	const int remaining = Charges();
	if( !player || amount <= 0 || remaining <= 0 )
		return FALSE;
	player->m_rgAmmo[m_iPrimaryAmmoType] = amount >= remaining ? 0 : remaining - amount;
	return player->m_rgAmmo[m_iPrimaryAmmoType] == 0;
}

BOOL CSvenShockRifle::DecayCharge()
{
	const int remaining = Charges();
	const float now = gpGlobals->time;
	if( remaining <= 0 || remaining > 30 || !std::isfinite( now ) ||
		!std::isfinite( m_flNextDecay ) || now <= m_flNextDecay )
		return FALSE;
	const BOOL depleted = SpendCharges( 1 );
	m_flNextDecay = static_cast<float>( static_cast<double>( now ) + 0.05 +
		static_cast<float>( remaining - 1 ) / 60.0f );
	return depleted;
}

BOOL CSvenShockRifle::Deploy()
{
	CBasePlayer *player = Owner();
	if( !player || m_fDepleted )
		return FALSE;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	if( Charges() <= 0 && gmsgSRPrimed )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgSRPrimed, NULL, player->pev );
			WRITE_BYTE( player->entindex() );
			WRITE_LONG( 0 );
		MESSAGE_END();
		if( !Valid( self, generation, this ) || Owner() != player )
			return FALSE;
	}
	return DefaultDeploy( "models/v_shock.mdl", "models/p_shock.mdl", 2, "bow" );
}

void CSvenShockRifle::PrimaryAttack()
{
	CBasePlayer *player = Owner();
	if( !player || m_fDepleted || m_iDropState != DROP_IDLE || m_fPrimaryActive || m_fSecondaryActive || m_fBeamActive || !player->IsAlive() ||
		player->m_pActiveItem != this || !std::isfinite( gpGlobals->time ) || Charges() < 0 )
		return;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	m_fPrimaryActive = TRUE;
	FirePrimary();
	if( Valid( self, generation, this ) )
		m_fPrimaryActive = FALSE;
}

void CSvenShockRifle::FirePrimary()
{
	CBasePlayer *player = Owner();
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	const auto owned = [&]() {
		return Valid( self, generation, this ) && !m_fDepleted && Owner() == player &&
			player && player->IsAlive() && player->m_pActiveItem == this;
	};
	if( m_iBeamState )
		StopBeam();
	if( !owned() )
		return;
	if( player->pev->waterlevel == 3 )
	{
		if( SpendCharges( 20 ) )
			Deplete();
		if( !owned() )
			return;
		RunSecondary();
		if( owned() )
			m_flNextPrimaryAttack = gpGlobals->time + 0.5f;
		return;
	}
	if( Charges() <= 0 || !m_usFire )
		return;
	const Vector angles = player->pev->v_angle;
	if( !std::isfinite( angles.x ) || !std::isfinite( angles.y ) || !std::isfinite( angles.z ) )
		return;
	UTIL_MakeVectors( angles );
	if( !owned() )
		return;
	const Vector forward = gpGlobals->v_forward;
	const Vector offset = forward * 16 - gpGlobals->v_up * 12 + gpGlobals->v_right * 8;
	const Vector source = player->GetGunPosition() + offset;
	if( !owned() || !std::isfinite( source.x ) || !std::isfinite( source.y ) || !std::isfinite( source.z ) ||
		!std::isfinite( forward.x ) || !std::isfinite( forward.y ) || !std::isfinite( forward.z ) )
		return;
	player->m_iWeaponVolume = 200;
	player->m_iWeaponFlash = 512;
	PLAYBACK_EVENT_FULL( FEV_NOTHOST, player->edict(), m_usFire, 0, source, g_vecZero, 0, 0, 0, 0, 0, 0 );
	if( !owned() )
		return;
	Vector projectileAngles = player->pev->v_angle + player->pev->punchangle;
	projectileAngles.x = -projectileAngles.x;
	if( !std::isfinite( projectileAngles.x ) || !std::isfinite( projectileAngles.y ) || !std::isfinite( projectileAngles.z ) )
		return;
	edict_t *created = CREATE_NAMED_ENTITY( MAKE_STRING( "shock_beam" ) );
	if( generation != SvenShockRifleEffectsGeneration() )
		return;
	if( !FNullEnt( created ) && !created->free )
	{
		EHANDLE projectile;
		projectile.Set( created );
		void *const identity = GET_PRIVATE( created );
		if( !owned() || !identity )
		{
			if( identity )
				UTIL_Remove( CBaseEntity::Instance( created ) );
			else
				REMOVE_ENTITY( created );
			return;
		}
		entvars_t *variables = &created->v;
		variables->owner = player->edict();
		variables->origin = source;
		variables->angles = projectileAngles;
		const int result = DispatchSpawn( created );
		if( generation != SvenShockRifleEffectsGeneration() )
			return;
		if( UTIL_IsValidEntity( projectile.Get() ) && GET_PRIVATE( projectile.Get() ) == identity )
		{
			CBaseEntity *entity = CBaseEntity::Instance( projectile.Get() );
			if( result < 0 )
				UTIL_Remove( entity );
			else
				entity->pev->velocity = forward * 2000;
		}
	}
	if( !owned() )
		return;
	player->SetAnimation( PLAYER_ATTACK1 );
	if( !owned() )
		return;
	const float now = gpGlobals->time;
	const float idle = UTIL_SharedRandomFloat( player->random_seed, 10, 15 );
	if( !owned() || !std::isfinite( now ) || !std::isfinite( idle ) )
		return;
	m_flNextPrimaryAttack = now + 0.2f;
	m_flTimeWeaponIdle = now + idle;
	if( SpendCharges( 2 ) )
		Deplete();
}

void CSvenShockRifle::ItemPostFrame()
{
	CBasePlayer *player = Owner();
	if( !player || m_fDepleted || !player->IsAlive() || player->m_pActiveItem != this ||
		!std::isfinite( gpGlobals->time ) )
		return;
	const int remaining = Charges();
	if( remaining < 0 )
		return;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	if( remaining <= 30 )
	{
		if( !m_fPrimed )
		{
			m_fPrimed = TRUE;
			if( gmsgSRPrimed )
			{
				int bits;
				const float now = gpGlobals->time;
				memcpy( &bits, &now, sizeof( bits ) );
				MESSAGE_BEGIN( MSG_ONE, gmsgSRPrimed, NULL, player->pev );
					WRITE_BYTE( player->entindex() );
					WRITE_LONG( bits );
				MESSAGE_END();
			}
		}
		if( !Valid( self, generation, this ) || Owner() != player || m_fDepleted ||
			!player->IsAlive() || player->m_pActiveItem != this )
			return;
		if( Charges() == 0 )
		{
			Deplete();
			return;
		}
	}
	if( m_fPrimed )
		SvenShockRifleLowChargeEffects( this );
	if( Valid( self, generation, this ) && Owner() == player && !m_fDepleted &&
		player->IsAlive() && player->m_pActiveItem == this )
		CBasePlayerWeapon::ItemPostFrame();
}

void CSvenShockRifle::WeaponIdle()
{
	CBasePlayer *player = Owner();
	if( !player || m_fDepleted || !std::isfinite( gpGlobals->time ) )
		return;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	if( m_iBeamState )
		StopBeam();
	if( !Valid( self, generation, this ) || Owner() != player || m_fDepleted )
		return;
	if( DecayCharge() )
	{
		Deplete();
		return;
	}
	if( m_flTimeWeaponIdle > gpGlobals->time )
		return;
	const BOOL longIdle = UTIL_SharedRandomFloat( player->random_seed, 0, 1 ) > 0.75f;
	m_flTimeWeaponIdle = gpGlobals->time + ( longIdle ? 3.75f : 2.5f );
	SendWeaponAnim( longIdle ? 0 : 4 );
}

void CSvenShockRifle::Deplete()
{
	CBasePlayer *player = Owner();
	if( !player || m_fDepleted || Charges() != 0 || !std::isfinite( gpGlobals->time ) )
		return;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	m_fDepleted = TRUE;
	const Vector forward = gpGlobals->v_forward;
	const Vector up = gpGlobals->v_up;
	const Vector right = gpGlobals->v_right;
	const Vector center = pev->origin;
	const Vector gun = player->GetGunPosition();
	if( !Valid( self, generation, this ) || Owner() != player )
		return;
	const Vector visual = gun + forward * 16 - up * 12 + right * 8;
	if( gmsgSRDetonate && std::isfinite( visual.x ) && std::isfinite( visual.y ) && std::isfinite( visual.z ) )
	{
		MESSAGE_BEGIN( MSG_PVS, gmsgSRDetonate, visual );
		for( unsigned axis = 0; axis < 3; ++axis )
		{
			int bits;
			const float coordinate = visual[axis];
			memcpy( &bits, &coordinate, sizeof( bits ) );
			WRITE_LONG( bits );
		}
		WRITE_BYTE( 64 );
		MESSAGE_END();
	}
	if( !Valid( self, generation, this ) || Owner() != player )
		return;
	const float direct = CVAR_GET_FLOAT( "sk_shockroach_dmg_xpl_touch" );
	const float splash = CVAR_GET_FLOAT( "sk_shockroach_dmg_xpl_splash" );
	if( !Valid( self, generation, this ) || Owner() != player )
		return;
	const int damageFlags = ( 1 << 27 ) | DMG_SHOCK | DMG_NEVERGIB;
	if( player->pev->takedamage != DAMAGE_NO && std::isfinite( direct ) && direct > 0 )
		player->TakeDamage( pev, player->pev, direct, damageFlags );
	if( !Valid( self, generation, this ) || Owner() != player )
		return;
	if( std::isfinite( splash ) && splash > 0 && std::isfinite( splash * 2.5f ) &&
		std::isfinite( center.x ) && std::isfinite( center.y ) && std::isfinite( center.z ) )
		::RadiusDamage( center, pev, player->pev, splash, splash * 2.5f, CLASS_NONE, damageFlags );
	if( !Valid( self, generation, this ) || Owner() != player )
		return;
	if( g_pGameRules )
		g_pGameRules->GetNextBestWeapon( player, this );
	if( !Valid( self, generation, this ) || Owner() != player )
		return;
	const BOOL detached = player->RemovePlayerItem( this, true );
	if( !Valid( self, generation, this ) || Owner() != player || !detached )
		return;
	m_pNext = NULL;
	BOOL hasReplacement = FALSE;
	int budget = gpGlobals->maxEntities;
	for( int slot = 0; slot < MAX_ITEM_TYPES && !hasReplacement; ++slot )
		for( CBasePlayerItem *item = player->m_rgpPlayerItems[slot]; item; item = item->m_pNext )
			if( budget-- <= 0 || item->m_iId == 28 )
			{
				hasReplacement = TRUE;
				break;
			}
	if( !hasReplacement )
		player->pev->weapons &= ~( 1u << 28 );
	SetThink( &CBaseEntity::SUB_Remove );
	pev->nextthink = gpGlobals->time;
	PrimedOff();
	if( Valid( self, generation, this ) && Owner() == player )
	{
		m_pPlayer = NULL;
		m_hOwner = NULL;
	}
}

void CSvenShockRifle::StopBeam()
{
	CBasePlayer *player = Owner();
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	m_iBeamState = 0;
	if( player )
		EMIT_SOUND_DYN( player->edict(), CHAN_STATIC, "weapons/lhit_end.wav", 1, ATTN_NORM, 0, 100 );
	if( !Valid( self, generation, this ) )
		return;
	SvenRemoveShockRifleMuzzleSprites( m_hMuzzles );
	if( !Valid( self, generation, this ) )
		return;
	const float now = gpGlobals->time;
	if( std::isfinite( now ) )
	{
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = now + 0.5f;
		m_flTimeWeaponIdle = now + 2;
	}
}

void CSvenShockRifle::PrimedOff()
{
	CBasePlayer *player = Owner();
	if( !player || !gmsgSRPrimedOff )
		return;
	MESSAGE_BEGIN( MSG_ONE, gmsgSRPrimedOff, NULL, player->pev );
		WRITE_BYTE( player->entindex() );
	MESSAGE_END();
}

void CSvenShockRifle::Holster( int skiplocal )
{
	if( m_iDropState == DROP_CREATING )
		m_iDropState = DROP_CANCELLED;
	if( m_fSecondaryActive )
		m_fSecondaryCancelled = TRUE;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	if( m_iBeamState )
		StopBeam();
	if( !Valid( self, generation, this ) )
		return;
	CBasePlayer *player = Owner();
	const float attackBase = UTIL_WeaponTimeBase();
	if( player && std::isfinite( attackBase ) )
		player->m_flNextAttack = attackBase + 0.5f;
	PrimedOff();
	if( Valid( self, generation, this ) && Owner() == player && player )
		player->pev->viewmodel = 0;
}

void CSvenShockRifle::UpdateOnRemove()
{
	if( m_iDropState == DROP_CREATING || m_iDropState == DROP_COMMITTING )
		m_iDropState = DROP_CANCELLED;
	if( m_fSecondaryActive )
		m_fSecondaryCancelled = TRUE;
	EHANDLE self;
	self = this;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	SvenRemoveShockRifleMuzzleSprites( m_hMuzzles );
	if( !Valid( self, generation, this ) )
		return;
	PrimedOff();
	if( Valid( self, generation, this ) )
		CBasePlayerWeapon::UpdateOnRemove();
}
