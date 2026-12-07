#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include <cmath>
#include <climits>

class CSvenSniperRifle : public CBasePlayerWeapon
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
	void EXPORT FinishEmptyReload();
	int iItemSlot() { return 3; }
	BOOL UseDecrement() { return FALSE; }
	BOOL ShouldWeaponIdle() { return TRUE; }
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];

private:
	CBasePlayer *Owner();
	void SetZoom( CBasePlayer *owner, BOOL zoomed );
	EHANDLE m_hOwner;
	BOOL m_fZoomed;
	int m_iReloadStage;
	float m_flDamageOverride;
	unsigned short m_usFire;
	unsigned short m_usClCheck;
};

LINK_ENTITY_TO_CLASS( weapon_sniperrifle, CSvenSniperRifle )

TYPEDESCRIPTION CSvenSniperRifle::m_SaveData[] =
{
	DEFINE_FIELD( CSvenSniperRifle, m_hOwner, FIELD_EHANDLE ),
	DEFINE_FIELD( CSvenSniperRifle, m_fZoomed, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenSniperRifle, m_iReloadStage, FIELD_INTEGER ),
	DEFINE_FIELD( CSvenSniperRifle, m_flDamageOverride, FIELD_FLOAT ),
	DEFINE_FIELD( CSvenSniperRifle, m_flNextPrimaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenSniperRifle, m_flNextSecondaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenSniperRifle, m_flTimeWeaponIdle, FIELD_TIME ),
};

int CSvenSniperRifle::Save( CSave &save )
{
	if( !CBasePlayerWeapon::Save( save ) )
		return 0;
	return save.WriteFields( "CSvenSniperRifle", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

int CSvenSniperRifle::Restore( CRestore &restore )
{
	if( !CBasePlayerWeapon::Restore( restore ) )
		return 0;
	return restore.ReadFields( "CSvenSniperRifle", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

void CSvenSniperRifle::Precache()
{
	PRECACHE_MODEL( "models/v_m40a1.mdl" );
	PRECACHE_MODEL( "models/w_m40a1.mdl" );
	PRECACHE_MODEL( "models/p_m40a1.mdl" );
	PRECACHE_MODEL( "models/w_m40a1clip.mdl" );
	PRECACHE_MODEL( "models/shell.mdl" );
	PRECACHE_SOUND( "weapons/sniper_bolt1.wav" );
	PRECACHE_SOUND( "weapons/sniper_fire.wav" );
	PRECACHE_SOUND( "weapons/sniper_reload_first_seq.wav" );
	PRECACHE_SOUND( "weapons/sniper_zoom.wav" );
	PRECACHE_SOUND( "weapons/357_cock1.wav" );
	m_usFire = PRECACHE_EVENT( 1, "events/sniperrifle.sc" );
	m_usClCheck = PRECACHE_EVENT( 1, "events/clcheck.sc" );
}

void CSvenSniperRifle::Spawn()
{
	Precache();
	pev->classname = MAKE_STRING( "weapon_sniperrifle" );
	m_iId = 23;
	m_iDefaultAmmo = 5;
	m_fZoomed = FALSE;
	m_iReloadStage = 0;
	m_hOwner = NULL;
	m_flDamageOverride = pev->dmg;
	SET_MODEL( ENT( pev ), "models/w_m40a1.mdl" );
	FallInit();
}

int CSvenSniperRifle::GetItemInfo( ItemInfo *info )
{
	info->pszName = STRING( pev->classname );
	info->pszAmmo1 = "m40a1";
	info->iMaxAmmo1 = 15;
	info->pszAmmo2 = NULL;
	info->iMaxAmmo2 = -1;
	info->iMaxClip = 5;
	info->iSlot = 5;
	info->iPosition = 0;
	info->iId = m_iId = 23;
	info->iFlags = 0;
	info->iWeight = 10;
	return 1;
}

int CSvenSniperRifle::AddToPlayer( CBasePlayer *player )
{
	if( !CBasePlayerWeapon::AddToPlayer( player ) )
		return FALSE;
	m_hOwner = player;
	MESSAGE_BEGIN( MSG_ONE, gmsgWeapPickup, NULL, player->pev );
		WRITE_SHORT( m_iId );
	MESSAGE_END();
	return TRUE;
}

CBasePlayer *CSvenSniperRifle::Owner()
{
	if( !m_pPlayer || !UTIL_IsValidEntity( m_hOwner.Get() ) ||
		(CBaseEntity *)m_hOwner != m_pPlayer )
		return NULL;
	return m_pPlayer->IsAlive() && m_pPlayer->m_pActiveItem == this ? m_pPlayer : NULL;
}

BOOL CSvenSniperRifle::Deploy()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return FALSE;
	SetZoom( owner, FALSE );
	const BOOL deployed = DefaultDeploy( "models/v_m40a1.mdl", "models/p_m40a1.mdl", 0, "sniper" );
	if( deployed )
		m_flTimeWeaponIdle = gpGlobals->time + 1;
	return deployed;
}

void CSvenSniperRifle::SetZoom( CBasePlayer *owner, BOOL zoomed )
{
	m_fZoomed = zoomed;
	owner->m_iFOV = owner->pev->fov = zoomed ? 20 : 0;
	strcpy( owner->m_szAnimExtention, zoomed ? "sniperscope" : "sniper" );
}

void CSvenSniperRifle::SecondaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload )
		return;
	SetZoom( owner, !m_fZoomed );
	m_flNextSecondaryAttack = gpGlobals->time + 0.6f;
	PLAYBACK_EVENT_FULL( 0, owner->edict(), m_usClCheck, 0, g_vecZero, g_vecZero,
		20, 1, 2, CHAN_ITEM, 0, 0 );
}

void CSvenSniperRifle::Holster( int skiplocal )
{
	m_fInReload = FALSE;
	m_iReloadStage = 0;
	SetThink( NULL );
	pev->nextthink = 0;
	CBasePlayer *owner = m_pPlayer;
	if( !owner || !UTIL_IsValidEntity( m_hOwner.Get() ) ||
		(CBaseEntity *)m_hOwner != owner || owner->m_pActiveItem != this )
	{
		m_fZoomed = FALSE;
		return;
	}
	if( m_fZoomed )
		SetZoom( owner, FALSE );
	if( owner->m_Activity == ACT_RELOAD )
		owner->m_fSequenceFinished = TRUE;
	owner->m_flNextAttack = UTIL_WeaponTimeBase() + 0.5f;
	owner->pev->viewmodel = 0;
}

void CSvenSniperRifle::PrimaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return;
	if( m_iReloadStage )
	{
		WeaponIdle();
		return;
	}
	if( m_fInReload )
		return;
	if( owner->pev->waterlevel == 3 || m_iClip <= 0 )
	{
		PlayEmptySound();
		m_flNextPrimaryAttack = gpGlobals->time + 0.15f;
		return;
	}
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	const BOOL lastRound = m_iClip == 1;
	--m_iClip;
	owner->m_iWeaponVolume = 1024;
	owner->m_iWeaponFlash = 256;
	owner->SetAnimation( PLAYER_ATTACK1 );
	const Vector source = owner->GetGunPosition();
	const Vector aim = owner->GetAutoaimVector( AUTOAIM_5DEGREES );
	const BOOL moving = owner->pev->velocity.Length() != 0;
	float cone = m_fZoomed ? (moving ? 0.00873f : 0) :
		(moving ? 0.07846f : FBitSet( owner->pev->flags, FL_DUCKING ) ? 0.02618f : 0.05234f);
	int damage = 0;
	if( std::isfinite( m_flDamageOverride ) && m_flDamageOverride >= 1 && (double)m_flDamageOverride <= INT_MAX )
		damage = (int)m_flDamageOverride;
	m_flNextPrimaryAttack = gpGlobals->time + 1.8f;
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( owner->random_seed, 10, 15 );
	PLAYBACK_EVENT_FULL( 0, owner->edict(), m_usFire, 0, g_vecZero, g_vecZero,
		0, 0, lastRound, 0, m_fZoomed, 0 );
	if( !UTIL_IsValidEntity( weaponHandle.Get() ) || (CBaseEntity *)weaponHandle != this ||
		!UTIL_IsValidEntity( ownerHandle.Get() ) || (CBaseEntity *)ownerHandle != owner || Owner() != owner )
		return;
	owner->FireBulletsPlayer( 1, source, aim, Vector( cone, cone, cone ), 8192,
		BULLET_PLAYER_SNIPER, 2, damage, owner->pev, owner->random_seed );
}

void CSvenSniperRifle::Reload()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload || m_iClip >= 5 || m_flNextPrimaryAttack > gpGlobals->time ||
		m_iPrimaryAmmoType < 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS ||
		owner->m_rgAmmo[m_iPrimaryAmmoType] <= 0 )
		return;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	if( m_fZoomed )
		SecondaryAttack();
	if( !UTIL_IsValidEntity( weaponHandle.Get() ) || (CBaseEntity *)weaponHandle != this ||
		!UTIL_IsValidEntity( ownerHandle.Get() ) || (CBaseEntity *)ownerHandle != owner || Owner() != owner )
		return;
	const BOOL empty = m_iClip == 0;
	if( !DefaultReload( 5, empty ? 4 : 6, empty ? 2.5f : 2.6f ) )
		return;
	owner->SetAnimation( PLAYER_RELOAD );
	m_iReloadStage = empty ? 5 : 0;
	m_flTimeWeaponIdle = gpGlobals->time + (empty ? 2.2f : 3.0f);
	if( empty )
	{
		m_flNextPrimaryAttack = gpGlobals->time + 3.5f;
		SetThink( &CSvenSniperRifle::FinishEmptyReload );
		pev->nextthink = m_flTimeWeaponIdle;
	}
}

void CSvenSniperRifle::FinishEmptyReload()
{
	SetThink( NULL );
	pev->nextthink = 0;
	if( !Owner() )
	{
		m_iReloadStage = 0;
		m_fInReload = FALSE;
		return;
	}
	if( m_iReloadStage != 5 )
		return;
	m_iReloadStage = 0;
	m_flTimeWeaponIdle = gpGlobals->time + 1.5f;
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = m_flTimeWeaponIdle - 0.2f;
	SendWeaponAnim( 5 );
}

void CSvenSniperRifle::WeaponIdle()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return;
	ResetEmptySound();
	if( m_flTimeWeaponIdle > gpGlobals->time )
		return;
	if( m_iReloadStage )
	{
		FinishEmptyReload();
		return;
	}
	if( m_fInReload )
		return;
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( owner->random_seed, 10, 15 );
	SendWeaponAnim( 1 );
}

class CSvenSniperAmmo : public CBasePlayerAmmo
{
public:
	void Spawn();
	void Precache();
	BOOL AddAmmo( CBaseEntity *other );
};

LINK_ENTITY_TO_CLASS( ammo_762, CSvenSniperAmmo )

void CSvenSniperAmmo::Precache()
{
	PRECACHE_MODEL( "models/w_m40a1clip.mdl" );
	PRECACHE_SOUND( "items/9mmclip1.wav" );
}

void CSvenSniperAmmo::Spawn()
{
	Precache();
	SET_MODEL( ENT( pev ), "models/w_m40a1clip.mdl" );
	CBasePlayerAmmo::Spawn();
}

BOOL CSvenSniperAmmo::AddAmmo( CBaseEntity *other )
{
	if( !other || !other->IsPlayer() )
		return FALSE;
	EHANDLE recipient;
	recipient = other;
	const int added = ((CBasePlayer *)other)->GiveAmmo( 5, "m40a1", 15 );
	if( added == -1 )
		return FALSE;
	if( UTIL_IsValidEntity( recipient.Get() ) && (CBaseEntity *)recipient == other )
		EMIT_SOUND( other->edict(), CHAN_ITEM, "items/9mmclip1.wav", 1, ATTN_NORM );
	return TRUE;
}
