#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include "soundent.h"
#include <cmath>
#include <climits>

extern cvar_t sk_plr_9mmAR_grenade;

class CSvenM16 : public CBasePlayerWeapon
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
	void Reload();
	void WeaponIdle();
	void ItemPostFrame();
	BOOL CanDeploy();
	BOOL IsUseable();
	int iItemSlot() { return 3; }
	int SecondaryAmmoIndex() { return m_iSecondaryAmmoType; }
	int GetSecondaryClip() const { return m_iGrenadeLoaded; }
	BOOL UseDecrement() { return FALSE; }
	BOOL ShouldWeaponIdle() { return TRUE; }
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];

private:
	CBasePlayer *Owner();
	void FireBurstShot();
	EHANDLE m_hOwner;
	int m_iBurst;
	int m_iGrenadeLoaded;
	float m_flDamageOverride;
	unsigned short m_usFire;
	unsigned short m_usClCheck;
};

LINK_ENTITY_TO_CLASS( weapon_m16, CSvenM16 )

TYPEDESCRIPTION CSvenM16::m_SaveData[] =
{
	DEFINE_FIELD( CSvenM16, m_hOwner, FIELD_EHANDLE ),
	DEFINE_FIELD( CSvenM16, m_iBurst, FIELD_INTEGER ),
	DEFINE_FIELD( CSvenM16, m_iGrenadeLoaded, FIELD_INTEGER ),
	DEFINE_FIELD( CSvenM16, m_flDamageOverride, FIELD_FLOAT ),
	DEFINE_FIELD( CSvenM16, m_flNextPrimaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenM16, m_flNextSecondaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenM16, m_flTimeWeaponIdle, FIELD_TIME ),
};

int CSvenM16::Save( CSave &save )
{
	if( !CBasePlayerWeapon::Save( save ) )
		return 0;
	return save.WriteFields( "CSvenM16", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

int CSvenM16::Restore( CRestore &restore )
{
	if( !CBasePlayerWeapon::Restore( restore ) )
		return 0;
	return restore.ReadFields( "CSvenM16", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

void CSvenM16::Precache()
{
	const char *models[] = { "models/v_m16a2.mdl", "models/w_m16.mdl", "models/p_m16.mdl",
		"models/shell.mdl", "models/saw_shell.mdl", "models/w_9mmARclip.mdl" };
	for( unsigned index = 0; index < ARRAYSIZE( models ); ++index )
		PRECACHE_MODEL( models[index] );
	const char *sounds[] = { "items/9mmclip1.wav", "items/clipinsert1.wav", "items/cliprelease1.wav",
		"weapons/m16_single.wav", "weapons/m16_3round.wav", "weapons/glauncher.wav", "weapons/glauncher2.wav",
		"weapons/gl_reload.wav", "weapons/m16_charge.wav", "weapons/m16_magout_metallic.wav",
		"weapons/m16_magin_metallic.wav", "weapons/m16_draw.wav", "weapons/357_cock1.wav" };
	for( unsigned index = 0; index < ARRAYSIZE( sounds ); ++index )
		PRECACHE_SOUND( sounds[index] );
	m_usFire = PRECACHE_EVENT( 1, "events/m16a2.sc" );
	m_usClCheck = PRECACHE_EVENT( 1, "events/clcheck.sc" );
}

void CSvenM16::Spawn()
{
	Precache();
	pev->classname = MAKE_STRING( "weapon_m16" );
	m_iId = 25;
	m_iDefaultAmmo = 60;
	m_iBurst = 0;
	m_iGrenadeLoaded = 0;
	m_hOwner = NULL;
	m_flDamageOverride = pev->dmg;
	SET_MODEL( ENT( pev ), "models/w_m16.mdl" );
	FallInit();
}

int CSvenM16::GetItemInfo( ItemInfo *info )
{
	info->pszName = STRING( pev->classname );
	info->pszAmmo1 = "556";
	info->iMaxAmmo1 = 600;
	info->pszAmmo2 = "ARgrenades";
	info->iMaxAmmo2 = 10;
	info->iMaxClip = 30;
	info->iSlot = 2;
	info->iPosition = 3;
	info->iId = m_iId = 25;
	info->iFlags = 0;
	info->iWeight = 15;
	return 1;
}

int CSvenM16::AddToPlayer( CBasePlayer *player )
{
	if( !CBasePlayerWeapon::AddToPlayer( player ) )
		return FALSE;
	m_hOwner = player;
	m_iBurst = 0;
	MESSAGE_BEGIN( MSG_ONE, gmsgWeapPickup, NULL, player->pev );
		WRITE_SHORT( m_iId );
	MESSAGE_END();
	return TRUE;
}

CBasePlayer *CSvenM16::Owner()
{
	if( !m_pPlayer || !UTIL_IsValidEntity( m_hOwner.Get() ) || (CBaseEntity *)m_hOwner != m_pPlayer )
		return NULL;
	return m_pPlayer->IsAlive() && m_pPlayer->m_pActiveItem == this ? m_pPlayer : NULL;
}

BOOL CSvenM16::CanDeploy()
{
	return m_iGrenadeLoaded > 0 || CBasePlayerWeapon::CanDeploy();
}

BOOL CSvenM16::IsUseable()
{
	return m_iGrenadeLoaded > 0 || CBasePlayerWeapon::IsUseable();
}

BOOL CSvenM16::Deploy()
{
	if( !Owner() )
		return FALSE;
	m_iBurst = 0;
	const BOOL deployed = DefaultDeploy( "models/v_m16a2.mdl", "models/p_m16.mdl", 0, "m16" );
	if( deployed )
		m_flTimeWeaponIdle = gpGlobals->time + 1;
	return deployed;
}

void CSvenM16::Holster( int skiplocal )
{
	m_fInReload = FALSE;
	m_iBurst = 0;
	if( !m_pPlayer || !UTIL_IsValidEntity( m_hOwner.Get() ) || (CBaseEntity *)m_hOwner != m_pPlayer ||
		m_pPlayer->m_pActiveItem != this )
		return;
	m_pPlayer->m_flNextAttack = UTIL_WeaponTimeBase() + 0.5f;
	m_pPlayer->pev->viewmodel = 0;
}

static BOOL M16StillOwned( EHANDLE &weaponHandle, EHANDLE &ownerHandle, CSvenM16 *weapon, CBasePlayer *owner )
{
	return UTIL_IsValidEntity( weaponHandle.Get() ) && (CBaseEntity *)weaponHandle == weapon &&
		UTIL_IsValidEntity( ownerHandle.Get() ) && (CBaseEntity *)ownerHandle == owner &&
		weapon->m_pPlayer == owner && owner->m_pActiveItem == weapon && owner->IsAlive();
}

void CSvenM16::PrimaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload || m_iBurst || m_flNextPrimaryAttack > gpGlobals->time )
		return;
	if( owner->pev->waterlevel == 3 || m_iClip <= 0 )
	{
		m_flNextPrimaryAttack = gpGlobals->time + 0.15f;
		PlayEmptySound();
		return;
	}
	m_iBurst = 3;
	m_flNextPrimaryAttack = gpGlobals->time + 0.5f;
}

void CSvenM16::FireBurstShot()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload || m_iBurst <= 0 || m_iClip <= 0 || m_flNextSecondaryAttack > gpGlobals->time )
		return;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	const int clipBefore = m_iClip;
	const BOOL first = m_iBurst == 3;
	--m_iClip;
	--m_iBurst;
	m_flNextSecondaryAttack += 0.07f;
	if( m_flNextSecondaryAttack < gpGlobals->time )
		m_flNextSecondaryAttack = gpGlobals->time + 0.07f;
	owner->m_iWeaponVolume = 1024;
	owner->m_iWeaponFlash = 256;
	owner->SetAnimation( PLAYER_ATTACK1 );
	if( !M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	const Vector source = owner->GetGunPosition();
	const Vector aim = owner->GetAutoaimVector( AUTOAIM_5DEGREES );
	const float cone = owner->pev->velocity.Length() != 0 ? 0.05234f :
		FBitSet( owner->pev->flags, FL_DUCKING ) ? 0.02618f : 0.0349f;
	int damage = 0;
	if( std::isfinite( m_flDamageOverride ) && m_flDamageOverride >= 1 && (double)m_flDamageOverride <= INT_MAX )
		damage = (int)m_flDamageOverride;
	PLAYBACK_EVENT_FULL( 0, owner->edict(), m_usFire, 0, g_vecZero, g_vecZero, 0, 0, clipBefore, 0, first, 0 );
	if( !M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	owner->FireBulletsPlayer( 1, source, aim, Vector( cone, cone, cone ), 8192,
		BULLET_PLAYER_556, 2, damage, owner->pev, owner->random_seed );
	if( !M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	if( !m_iClip )
	{
		m_iBurst = 0;
		if( m_iPrimaryAmmoType >= 0 && m_iPrimaryAmmoType < MAX_AMMO_SLOTS && owner->m_rgAmmo[m_iPrimaryAmmoType] <= 0 )
			owner->SetSuitUpdate( "!HEV_AMO0", FALSE, 0 );
	}
}

void CSvenM16::SecondaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload || m_iBurst || m_flNextSecondaryAttack > gpGlobals->time ||
		m_iSecondaryAmmoType < 0 || m_iSecondaryAmmoType >= MAX_AMMO_SLOTS )
		return;
	if( owner->pev->waterlevel == 3 )
	{
		m_flNextPrimaryAttack = gpGlobals->time + 0.15f;
		PlayEmptySound();
		return;
	}
	if( m_iGrenadeLoaded <= 0 && owner->m_rgAmmo[m_iSecondaryAmmoType] <= 0 )
	{
		PlayEmptySound();
		return;
	}
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	if( !m_iGrenadeLoaded )
	{
		--owner->m_rgAmmo[m_iSecondaryAmmoType];
		m_iGrenadeLoaded = 1;
		owner->m_flNextAttack = UTIL_WeaponTimeBase() + 1.5f;
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = m_flTimeWeaponIdle = gpGlobals->time + 1.5f;
		EMIT_SOUND( owner->edict(), CHAN_WEAPON, "weapons/gl_reload.wav", 1, ATTN_NORM );
		if( !M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
			return;
		owner->SetAnimation( PLAYER_RELOAD );
		if( M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
			SendWeaponAnim( 8, 0 );
		return;
	}
	m_iGrenadeLoaded = 0;
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->time + 0.8f;
	m_flTimeWeaponIdle = gpGlobals->time + 5;
	owner->m_iWeaponVolume = 1024;
	owner->m_iWeaponFlash = 512;
	owner->m_iExtraSoundTypes = bits_SOUND_DANGER;
	owner->m_flStopExtraSoundTime = gpGlobals->time + 0.2f;
	SendWeaponAnim( 7, 0 );
	if( !M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	owner->SetAnimation( PLAYER_ATTACK1 );
	if( !M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	PLAYBACK_EVENT_FULL( 0, owner->edict(), m_usClCheck, 0, g_vecZero, g_vecZero,
		2 + UTIL_SharedRandomLong( owner->random_seed, 0, 1 ), 0.8f, 2, CHAN_WEAPON, 1, 0 );
	if( !M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	UTIL_MakeVectors( owner->pev->v_angle + owner->pev->punchangle );
	const Vector source = owner->pev->origin +
		(FBitSet( owner->pev->flags, FL_DUCKING ) ? g_vecZero : owner->pev->view_ofs * 0.5f) +
		gpGlobals->v_forward * 16 + gpGlobals->v_right * 6;
	CGrenade *grenade = CGrenade::ShootContact( owner->pev, source, gpGlobals->v_forward * 1000 );
	if( grenade && UTIL_IsValidEntity( grenade->edict() ) )
	{
		grenade->pev->gravity = 0.7f;
		grenade->pev->avelocity.x = 2000;
		grenade->pev->dmg = sk_plr_9mmAR_grenade.value;
		grenade->pev->nextthink = gpGlobals->time + 0.1f;
	}
	if( M16StillOwned( weaponHandle, ownerHandle, this, owner ) && owner->m_rgAmmo[m_iSecondaryAmmoType] <= 0 )
		owner->SetSuitUpdate( "!HEV_AMO0", FALSE, 0 );
}

void CSvenM16::Reload()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload || m_iBurst || m_iClip >= 30 || m_flNextPrimaryAttack > gpGlobals->time ||
		m_iPrimaryAmmoType < 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS )
		return;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	if( DefaultReload( 30, 6, 3 ) && M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
		owner->SetAnimation( PLAYER_RELOAD );
}

void CSvenM16::ItemPostFrame()
{
	CBasePlayer *owner = Owner();
	if( !owner )
	{
		m_iBurst = 0;
		return;
	}
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	if( m_iClip <= 0 )
		m_iBurst = 0;
	if( m_iBurst > 0 )
	{
		FireBurstShot();
		return;
	}
	if( M16StillOwned( weaponHandle, ownerHandle, this, owner ) )
		CBasePlayerWeapon::ItemPostFrame();
}

void CSvenM16::WeaponIdle()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload )
		return;
	if( m_iClip <= 0 )
		m_iBurst = 0;
	if( m_iBurst > 0 )
	{
		FireBurstShot();
		return;
	}
	ResetEmptySound();
	if( m_flTimeWeaponIdle > gpGlobals->time )
		return;
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( owner->random_seed, 10, 15 );
	SendWeaponAnim( UTIL_SharedRandomLong( owner->random_seed, 0, 1 ) ? 2 : 3, 0 );
}
