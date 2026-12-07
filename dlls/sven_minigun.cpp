#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include <cmath>
#include <climits>

class CSvenMinigun : public CBasePlayerWeapon
{
public:
	void Spawn();
	void Precache();
	int GetItemInfo( ItemInfo *info );
	int AddToPlayer( CBasePlayer *player );
	BOOL Deploy();
	void Holster( int skiplocal = 0 );
	void PrimaryAttack();
	void SecondaryAttack();
	void TertiaryAttack() { SecondaryAttack(); }
	void Reload() {}
	void WeaponIdle();
	int iItemSlot() { return 4; }
	BOOL UseDecrement() { return FALSE; }
	BOOL ShouldWeaponIdle() { return FALSE; }
	float GetMovementSpeedReduction() const;
	BOOL BlocksJump() const { return m_iMovementState >= 1 && m_iMovementState <= 3; }
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];

private:
	CBasePlayer *Owner();
	BOOL Movement( int mode );
	BOOL SpinEvent( int mode, int flags );
	BOOL SpinModel( BOOL spinning );
	void StartSpin( float delay, int flags );
	void HoldSpin( float delay, BOOL bothAttacks );
	void DryFire( BOOL secondary );
	EHANDLE m_hOwner;
	BOOL m_fSpinning;
	int m_iMovementState;
	float m_flDamageOverride;
	unsigned short m_usFire, m_usSpin;
};

LINK_ENTITY_TO_CLASS( weapon_minigun, CSvenMinigun )

TYPEDESCRIPTION CSvenMinigun::m_SaveData[] =
{
	DEFINE_FIELD( CSvenMinigun, m_hOwner, FIELD_EHANDLE ),
	DEFINE_FIELD( CSvenMinigun, m_fSpinning, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenMinigun, m_iMovementState, FIELD_INTEGER ),
	DEFINE_FIELD( CSvenMinigun, m_flDamageOverride, FIELD_FLOAT ),
	DEFINE_FIELD( CSvenMinigun, m_flNextPrimaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenMinigun, m_flNextSecondaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenMinigun, m_flNextTertiaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenMinigun, m_flTimeWeaponIdle, FIELD_TIME ),
};

int CSvenMinigun::Save( CSave &save )
{
	return CBasePlayerWeapon::Save( save ) && save.WriteFields( "CSvenMinigun", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

int CSvenMinigun::Restore( CRestore &restore )
{
	if( !CBasePlayerWeapon::Restore( restore ) ||
		!restore.ReadFields( "CSvenMinigun", this, m_SaveData, ARRAYSIZE( m_SaveData ) ) )
		return 0;
	m_fInReload = FALSE;
	return m_iMovementState >= 0 && m_iMovementState <= 3 &&
		std::isfinite( m_flNextPrimaryAttack ) && std::isfinite( m_flNextSecondaryAttack ) && std::isfinite( m_flTimeWeaponIdle );
}

void CSvenMinigun::Precache()
{
	const char *models[] = { "models/w_minigun.mdl", "models/v_minigun.mdl", "models/p_minigunidle.mdl",
		"models/p_minigunspin.mdl", "models/w_saw_clip.mdl", "models/saw_shell.mdl", "models/shell.mdl" };
	for( unsigned index = 0; index < ARRAYSIZE( models ); ++index )
		PRECACHE_MODEL( models[index] );
	const char *sounds[] = { "minigun/hw_shoot1.wav", "hassault/hw_spinup.wav", "hassault/hw_spindown.wav",
		"hassault/hw_spin.wav", "weapons/357_cock1.wav" };
	for( unsigned index = 0; index < ARRAYSIZE( sounds ); ++index )
		PRECACHE_SOUND( sounds[index] );
	m_usFire = PRECACHE_EVENT( 1, "events/minigun.sc" );
	m_usSpin = PRECACHE_EVENT( 1, "events/minigun_spin.sc" );
}

void CSvenMinigun::Spawn()
{
	Precache();
	pev->classname = MAKE_STRING( "weapon_minigun" );
	m_iId = 21;
	m_iClip = WEAPON_NOCLIP;
	m_iDefaultAmmo = 400;
	m_hOwner = NULL;
	m_fSpinning = FALSE;
	m_iMovementState = 0;
	m_flDamageOverride = pev->dmg;
	SET_MODEL( edict(), "models/w_minigun.mdl" );
	FallInit();
}

int CSvenMinigun::GetItemInfo( ItemInfo *info )
{
	info->pszName = "weapon_minigun";
	info->pszAmmo1 = "556";
	info->iMaxAmmo1 = 600;
	info->pszAmmo2 = NULL;
	info->iMaxAmmo2 = -1;
	info->iMaxClip = WEAPON_NOCLIP;
	info->iSlot = 9;
	info->iPosition = 1;
	info->iId = m_iId = 21;
	info->iFlags = 0x46;
	info->iWeight = 25;
	return 1;
}

int CSvenMinigun::AddToPlayer( CBasePlayer *player )
{
	if( !CBasePlayerWeapon::AddToPlayer( player ) )
		return FALSE;
	m_hOwner = player;
	MESSAGE_BEGIN( MSG_ONE, gmsgWeapPickup, NULL, player->pev );
		WRITE_SHORT( m_iId );
	MESSAGE_END();
	return TRUE;
}

CBasePlayer *CSvenMinigun::Owner()
{
	if( !m_pPlayer || !UTIL_IsValidEntity( m_hOwner.Get() ) || (CBaseEntity *)m_hOwner != m_pPlayer )
		return NULL;
	return m_pPlayer->IsAlive() && m_pPlayer->m_pActiveItem == this ? m_pPlayer : NULL;
}

static BOOL MinigunStillOwned( EHANDLE &weaponHandle, EHANDLE &ownerHandle, CSvenMinigun *weapon, CBasePlayer *owner )
{
	return UTIL_IsValidEntity( weaponHandle.Get() ) && (CBaseEntity *)weaponHandle == weapon &&
		UTIL_IsValidEntity( ownerHandle.Get() ) && (CBaseEntity *)ownerHandle == owner &&
		weapon->m_pPlayer == owner && owner->m_pActiveItem == weapon && owner->IsAlive();
}

BOOL CSvenMinigun::Deploy()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return FALSE;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	m_fSpinning = FALSE;
	const BOOL deployed = DefaultDeploy( "models/v_minigun.mdl", "models/p_minigunidle.mdl", 4, "minigun" );
	if( !MinigunStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return FALSE;
	if( deployed )
	{
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = m_flTimeWeaponIdle = gpGlobals->time + 2.0f;
		return Movement( 2 );
	}
	return deployed;
}

float CSvenMinigun::GetMovementSpeedReduction() const
{
	switch( m_iMovementState )
	{
	case 1: return 0.99f;
	case 2: return 0.33f;
	case 3: return 0.67f;
	default: return 0;
	}
}

BOOL CSvenMinigun::Movement( int mode )
{
	m_iMovementState = mode;
	if( !UTIL_IsValidEntity( m_hOwner.Get() ) || (CBaseEntity *)m_hOwner != m_pPlayer ||
		m_pPlayer->m_pActiveItem != this )
		return FALSE;
	CBasePlayer *owner = m_pPlayer;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	owner->UpdateWeaponMovement();
	return UTIL_IsValidEntity( weaponHandle.Get() ) && (CBaseEntity *)weaponHandle == this &&
		UTIL_IsValidEntity( ownerHandle.Get() ) && (CBaseEntity *)ownerHandle == owner &&
		m_pPlayer == owner && owner->m_pActiveItem == this;
}

void CSvenMinigun::Holster( int skiplocal )
{
	m_fSpinning = FALSE;
	if( !Movement( 0 ) )
		return;
	CBasePlayer *owner = Owner();
	if( owner )
	{
		owner->m_flNextAttack = UTIL_WeaponTimeBase() + 0.5f;
		owner->pev->viewmodel = 0;
	}
}

BOOL CSvenMinigun::SpinModel( BOOL spinning )
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return FALSE;
	owner->pev->weaponmodel = MAKE_STRING( spinning ? "models/p_minigunspin.mdl" : "models/p_minigunidle.mdl" );
	return TRUE;
}

BOOL CSvenMinigun::SpinEvent( int mode, int flags )
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return FALSE;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	PLAYBACK_EVENT_FULL( flags, owner->edict(), m_usSpin, 0, (float *)&g_vecZero, (float *)&g_vecZero, 0, 0, mode, 0, 0, 0 );
	return MinigunStillOwned( weaponHandle, ownerHandle, this, owner );
}

void CSvenMinigun::StartSpin( float delay, int flags )
{
	m_fSpinning = TRUE;
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = m_flTimeWeaponIdle = gpGlobals->time + delay;
	if( !Movement( 3 ) )
		return;
	if( SpinModel( TRUE ) && SpinEvent( 1, flags ) && m_fSpinning )
		SendWeaponAnim( 6, 0 );
}

void CSvenMinigun::HoldSpin( float delay, BOOL bothAttacks )
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return;
	m_flNextPrimaryAttack = m_flTimeWeaponIdle = gpGlobals->time + delay;
	if( bothAttacks )
		m_flNextSecondaryAttack = m_flNextPrimaryAttack;
	if( SpinModel( TRUE ) && SpinEvent( 0, FEV_RELIABLE ) && m_fSpinning && owner->pev->weaponanim != 8 )
		SendWeaponAnim( 8, 0 );
}

void CSvenMinigun::DryFire( BOOL secondary )
{
	m_fSpinning = FALSE;
	SpinModel( FALSE );
	if( secondary ) m_flNextSecondaryAttack = gpGlobals->time + 0.15f;
	else m_flNextPrimaryAttack = gpGlobals->time + 0.15f;
	PlayEmptySound();
}

void CSvenMinigun::PrimaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_flNextPrimaryAttack > gpGlobals->time || m_iPrimaryAmmoType <= 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS )
		return;
	if( owner->pev->waterlevel == 3 || ( owner->pev->movetype == MOVETYPE_FLY &&
		!( owner->m_afPhysicsFlags & PFLAG_ONBARNACLE ) ) )
	{
		DryFire( FALSE );
		return;
	}
	if( !m_fSpinning )
	{
		StartSpin( 1.0f, FEV_RELIABLE | FEV_UPDATE );
		return;
	}
	if( !Movement( 1 ) )
		return;
	if( owner->m_rgAmmo[m_iPrimaryAmmoType] <= 0 )
	{
		HoldSpin( 0.06f, FALSE );
		return;
	}
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	--owner->m_rgAmmo[m_iPrimaryAmmoType];
	m_flNextPrimaryAttack += 0.06f;
	if( m_flNextPrimaryAttack < gpGlobals->time )
		m_flNextPrimaryAttack = gpGlobals->time + 0.06f;
	owner->m_iWeaponVolume = 1536;
	owner->SetAnimation( PLAYER_ATTACK1 );
	if( !MinigunStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	const Vector source = owner->GetGunPosition();
	if( !MinigunStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	const Vector aim = owner->GetAutoaimVector( AUTOAIM_5DEGREES );
	if( !MinigunStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	const float cone = owner->pev->velocity.Length() != 0 ? 0.08716f :
		FBitSet( owner->pev->flags, FL_DUCKING ) ? 0.04362f : 0.06105f;
	int damage = 0;
	if( std::isfinite( m_flDamageOverride ) && m_flDamageOverride > 0 && m_flDamageOverride < (float)INT_MAX )
		damage = (int)m_flDamageOverride;
	owner->FireBulletsPlayer( 2, source, aim, Vector( cone, cone, cone ), 4096, BULLET_PLAYER_556, 0, damage, owner->pev, owner->random_seed );
	if( !MinigunStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	PLAYBACK_EVENT_FULL( 0, owner->edict(), m_usFire, 0, (float *)&g_vecZero, (float *)&g_vecZero, 0, 0, 0, 0, 0, 0 );
	if( MinigunStillOwned( weaponHandle, ownerHandle, this, owner ) && owner->pev->weaponanim != 9 )
		SendWeaponAnim( 9, 0 );
}

void CSvenMinigun::SecondaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return;
	if( owner->pev->waterlevel == 3 || ( owner->pev->movetype == MOVETYPE_FLY &&
		!( owner->m_afPhysicsFlags & PFLAG_ONBARNACLE ) ) )
	{
		if( m_flNextSecondaryAttack <= gpGlobals->time ) DryFire( TRUE );
		return;
	}
	if( owner->pev->button & IN_ATTACK )
	{
		PrimaryAttack();
		return;
	}
	if( m_flNextSecondaryAttack > gpGlobals->time )
		return;
	if( m_fSpinning ) HoldSpin( 0.4f, TRUE );
	else StartSpin( 0.9f, FEV_RELIABLE );
}

void CSvenMinigun::WeaponIdle()
{
	ResetEmptySound();
	CBasePlayer *owner = Owner();
	if( !owner || m_flTimeWeaponIdle > gpGlobals->time )
		return;
	if( !Movement( 2 ) )
		return;
	if( m_fSpinning )
	{
		m_fSpinning = FALSE;
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->time + 0.5f;
		m_flTimeWeaponIdle = gpGlobals->time + 2.0f;
		SpinEvent( 2, FEV_RELIABLE | FEV_UPDATE );
		return;
	}
	SpinModel( FALSE );
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( owner->random_seed, 10, 15 );
	SendWeaponAnim( 0, 0 );
}
