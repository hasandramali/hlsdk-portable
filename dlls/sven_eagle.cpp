#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include <cmath>
#include <climits>

LINK_ENTITY_TO_CLASS( desert_eagle_spot, CSvenEagleSpot )

CSvenEagleSpot *CSvenEagleSpot::CreateSpot( void )
{
	CSvenEagleSpot *spot = GetClassPtr( (CSvenEagleSpot *)NULL );
	if( !spot )
		return NULL;
	spot->pev->classname = MAKE_STRING( "desert_eagle_spot" );
	spot->Spawn();
	return spot;
}

void CSvenEagleSpot::Precache( void )
{
	PRECACHE_MODEL( "sprites/laserdot.spr" );
}

void CSvenEagleSpot::Spawn( void )
{
	Precache();
	pev->movetype = MOVETYPE_NONE;
	pev->solid = SOLID_NOT;
	pev->scale = 0.35f;
	pev->rendermode = kRenderGlow;
	pev->renderfx = kRenderFxNoDissipation;
	pev->renderamt = 255;
	SetThink( NULL );
	pev->nextthink = 0;
	SET_MODEL( ENT( pev ), "sprites/laserdot.spr" );
	UTIL_SetOrigin( pev, pev->origin );
}

void CSvenEagleSpot::Suspend( float duration )
{
	if( !std::isfinite( duration ) || duration < 0 )
		duration = 0;
	const float deadline = gpGlobals->time + duration;
	pev->effects |= EF_NODRAW;
	SetThink( &CSvenEagleSpot::Revive );
	pev->nextthink = std::isfinite( deadline ) ? deadline : gpGlobals->time;
}

void CSvenEagleSpot::Revive( void )
{
	pev->effects &= ~EF_NODRAW;
	SetThink( NULL );
	pev->nextthink = 0;
}

class CSvenEagle : public CBasePlayerWeapon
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
	void UpdateOnRemove();
	int iItemSlot() { return 2; }
	BOOL UseDecrement() { return FALSE; }
	BOOL ShouldWeaponIdle() { return TRUE; }
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];

private:
	CBasePlayer *Owner();
	BOOL UpdateSpot();
	void RemoveSpot();
	EHANDLE m_hOwner;
	EHANDLE m_hSpot;
	BOOL m_fLaserInstalled;
	BOOL m_fLaserActive;
	BOOL m_fFastMode;
	float m_flDamageOverride;
	unsigned short m_usFire;
	unsigned short m_usClCheck;
};

LINK_ENTITY_TO_CLASS( weapon_eagle, CSvenEagle )

TYPEDESCRIPTION CSvenEagle::m_SaveData[] =
{
	DEFINE_FIELD( CSvenEagle, m_hOwner, FIELD_EHANDLE ),
	DEFINE_FIELD( CSvenEagle, m_fLaserInstalled, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenEagle, m_fLaserActive, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenEagle, m_fFastMode, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenEagle, m_flDamageOverride, FIELD_FLOAT ),
	DEFINE_FIELD( CSvenEagle, m_flNextPrimaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenEagle, m_flNextSecondaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenEagle, m_flTimeWeaponIdle, FIELD_TIME ),
};

int CSvenEagle::Save( CSave &save )
{
	if( !CBasePlayerWeapon::Save( save ) )
		return 0;
	return save.WriteFields( "CSvenEagle", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

int CSvenEagle::Restore( CRestore &restore )
{
	m_hSpot = NULL;
	if( !CBasePlayerWeapon::Restore( restore ) )
		return 0;
	return restore.ReadFields( "CSvenEagle", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

static BOOL EagleStillOwned( EHANDLE &weaponHandle, EHANDLE &ownerHandle,
	CBasePlayerWeapon *weapon, CBasePlayer *owner )
{
	return UTIL_IsValidEntity( weaponHandle.Get() ) && (CBaseEntity *)weaponHandle == weapon &&
		UTIL_IsValidEntity( ownerHandle.Get() ) && (CBaseEntity *)ownerHandle == owner &&
		weapon->m_pPlayer == owner && owner->m_pActiveItem == weapon;
}

void CSvenEagle::Precache()
{
	PRECACHE_MODEL( "models/v_desert_eagle.mdl" );
	PRECACHE_MODEL( "models/w_desert_eagle.mdl" );
	PRECACHE_MODEL( "models/p_desert_eagle.mdl" );
	PRECACHE_MODEL( "sprites/laserdot.spr" );
	PRECACHE_SOUND( "weapons/357_cock1.wav" );
	PRECACHE_SOUND( "weapons/de_shot1.wav" );
	PRECACHE_SOUND( "weapons/desert_eagle_sight.wav" );
	PRECACHE_SOUND( "weapons/desert_eagle_sight2.wav" );
	PRECACHE_SOUND( "weapons/desert_eagle_reload.wav" );
	PRECACHE_SOUND( "weapons/desert_eagle_slidepush.wav" );
	m_usFire = PRECACHE_EVENT( 1, "events/deagle.sc" );
	m_usClCheck = PRECACHE_EVENT( 1, "events/clcheck.sc" );
}

void CSvenEagle::Spawn()
{
	Precache();
	pev->classname = MAKE_STRING( "weapon_eagle" );
	m_iId = 27;
	m_iDefaultAmmo = 7;
	m_fFastMode = FALSE;
	m_flDamageOverride = pev->dmg;
	m_fLaserInstalled = FALSE;
	m_fLaserActive = TRUE;
	m_hOwner = NULL;
	m_hSpot = NULL;
	SET_MODEL( ENT( pev ), "models/w_desert_eagle.mdl" );
	FallInit();
}

int CSvenEagle::GetItemInfo( ItemInfo *info )
{
	info->pszName = STRING( pev->classname );
	info->pszAmmo1 = "357";
	info->iMaxAmmo1 = 36;
	info->pszAmmo2 = NULL;
	info->iMaxAmmo2 = -1;
	info->iMaxClip = 7;
	info->iSlot = 1;
	info->iPosition = 2;
	info->iId = m_iId = 27;
	info->iFlags = 0;
	info->iWeight = 15;
	return 1;
}

int CSvenEagle::AddToPlayer( CBasePlayer *player )
{
	if( !CBasePlayerWeapon::AddToPlayer( player ) )
		return FALSE;
	m_hOwner = player;
	MESSAGE_BEGIN( MSG_ONE, gmsgWeapPickup, NULL, player->pev );
		WRITE_SHORT( m_iId );
	MESSAGE_END();
	return TRUE;
}

CBasePlayer *CSvenEagle::Owner()
{
	if( !m_pPlayer || !UTIL_IsValidEntity( m_hOwner.Get() ) || !GET_PRIVATE( m_hOwner.Get() ) ||
		(CBaseEntity *)m_hOwner != m_pPlayer )
		return NULL;
	if( !m_pPlayer->IsAlive() || m_pPlayer->m_pActiveItem != this )
		return NULL;
	return m_pPlayer;
}

BOOL CSvenEagle::Deploy()
{
	if( !Owner() )
		return FALSE;
	cvar_t *mode = CVAR_GET_POINTER( "weaponmode_eagle" );
	m_fLaserInstalled = !mode || mode->value != 1;
	pev->body = m_fLaserInstalled ? 0 : 1;
	if( !m_fLaserInstalled )
	{
		m_fLaserActive = FALSE;
		m_fFastMode = TRUE;
		RemoveSpot();
	}
	const BOOL deployed = DefaultDeploy( "models/v_desert_eagle.mdl", "models/p_desert_eagle.mdl", 9, "onehanded" );
	if( deployed )
		m_flTimeWeaponIdle = gpGlobals->time + 1;
	return deployed;
}

void CSvenEagle::RemoveSpot()
{
	edict_t *spot = m_hSpot.Get();
	if( UTIL_IsValidEntity( spot ) && GET_PRIVATE( spot ) )
		UTIL_Remove( (CBaseEntity *)m_hSpot );
	m_hSpot = NULL;
}

void CSvenEagle::UpdateOnRemove()
{
	RemoveSpot();
	CBasePlayerWeapon::UpdateOnRemove();
}

void CSvenEagle::Holster( int skiplocal )
{
	m_fInReload = FALSE;
	RemoveSpot();
	if( m_pPlayer && UTIL_IsValidEntity( m_hOwner.Get() ) && (CBaseEntity *)m_hOwner == m_pPlayer )
	{
		if( m_pPlayer->m_pActiveItem == this && m_pPlayer->m_Activity == ACT_RELOAD )
			m_pPlayer->m_fSequenceFinished = TRUE;
		m_pPlayer->m_flNextAttack = UTIL_WeaponTimeBase() + 1;
		m_pPlayer->pev->viewmodel = 0;
	}
}

BOOL CSvenEagle::UpdateSpot()
{
	CBasePlayer *owner = Owner();
	if( !m_fLaserInstalled || !m_fLaserActive || !owner )
	{
		RemoveSpot();
		return owner != NULL;
	}
	if( !UTIL_IsValidEntity( m_hSpot.Get() ) || !GET_PRIVATE( m_hSpot.Get() ) )
	{
		CSvenEagleSpot *spot = CSvenEagleSpot::CreateSpot();
		if( !spot )
			return TRUE;
		m_hSpot = spot;
		spot->pev->owner = owner->edict();
	}
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	UTIL_MakeVectors( owner->pev->v_angle );
	const Vector source = owner->GetGunPosition();
	TraceResult trace;
	UTIL_TraceLine( source, source + gpGlobals->v_forward * 8192, dont_ignore_monsters, owner->edict(), &trace );
	if( !EagleStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return FALSE;
	if( UTIL_IsValidEntity( m_hSpot.Get() ) && GET_PRIVATE( m_hSpot.Get() ) )
	{
		CBaseEntity *spot = (CBaseEntity *)m_hSpot;
		UTIL_SetOrigin( spot->pev, trace.vecEndPos );
	}
	return TRUE;
}

void CSvenEagle::PrimaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return;
	if( owner->pev->waterlevel == 3 || m_iClip <= 0 )
	{
		PlayEmptySound();
		m_flNextPrimaryAttack = gpGlobals->time + 0.3f;
		return;
	}
	if( m_fLaserActive && UTIL_IsValidEntity( m_hSpot.Get() ) && GET_PRIVATE( m_hSpot.Get() ) )
		((CBaseEntity *)m_hSpot)->pev->nextthink = gpGlobals->time;
	--m_iClip;
	owner->m_iWeaponVolume = 1536;
	owner->m_iWeaponFlash = 512;
	owner->pev->effects |= EF_MUZZLEFLASH;
	owner->SetAnimation( PLAYER_ATTACK1 );
	const Vector source = owner->GetGunPosition();
	PLAYBACK_EVENT_FULL( 0, owner->edict(), m_usFire, 0, g_vecZero, g_vecZero, 0, 0, 0, 0, m_iClip == 0, 1 );
	const BOOL moving = owner->pev->velocity.Length() != 0;
	const BOOL crouched = FBitSet( owner->pev->flags, FL_DUCKING );
	float cone = m_fFastMode ? 0.04362f : 0.02618f;
	if( !moving )
		cone = m_fFastMode ? (crouched ? 0.02618f : 0.0349f) : (crouched ? 0.00873f : 0.01745f);
	const Vector aim = owner->GetAutoaimVector( m_fFastMode ? AUTOAIM_8DEGREES : AUTOAIM_5DEGREES );
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	int overrideDamage = 0;
	if( std::isfinite( m_flDamageOverride ) && m_flDamageOverride >= 1 && (double)m_flDamageOverride <= INT_MAX )
		overrideDamage = (int)m_flDamageOverride;
	owner->FireBulletsPlayer( 1, source, aim, Vector( cone, cone, cone ), 8192,
		BULLET_PLAYER_EAGLE, 0, overrideDamage, owner->pev, owner->random_seed );
	if( !EagleStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	m_flNextPrimaryAttack = gpGlobals->time + (m_fFastMode ? 0.3f : 0.6f);
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( owner->random_seed, 10, 15 );
	if( !m_iClip && m_iPrimaryAmmoType >= 0 && m_iPrimaryAmmoType < MAX_AMMO_SLOTS && owner->m_rgAmmo[m_iPrimaryAmmoType] <= 0 )
		owner->SetSuitUpdate( "!HEV_AMO0", FALSE, 0 );
	UpdateSpot();
}

void CSvenEagle::SecondaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return;
	if( !m_fLaserInstalled )
	{
		RemoveSpot();
		m_fLaserActive = FALSE;
		m_fFastMode = TRUE;
		m_flNextSecondaryAttack = gpGlobals->time + 1;
	}
	else
	{
		m_fLaserActive = !m_fLaserActive;
		m_fFastMode = !m_fLaserActive;
		if( !m_fLaserActive )
			RemoveSpot();
		PLAYBACK_EVENT_FULL( 0, owner->edict(), m_usClCheck, 0, g_vecZero, g_vecZero,
			m_fFastMode ? 22 : 21, 1, 2, CHAN_WEAPON, 0, 0 );
		m_flNextSecondaryAttack = gpGlobals->time + 0.6f;
	}
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( owner->random_seed, 6, 12 );
}

void CSvenEagle::Reload()
{
	if( !UpdateSpot() || m_iClip == 7 || m_fInReload ||
		m_iPrimaryAmmoType < 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS )
		return;
	if( !DefaultReload( 7, m_iClip ? 8 : 7, 1.5f ) )
		return;
	if( m_fLaserActive )
	{
		if( UTIL_IsValidEntity( m_hSpot.Get() ) && GET_PRIVATE( m_hSpot.Get() ) )
			((CSvenEagleSpot *)(CBaseEntity *)m_hSpot)->Suspend( 1.6f );
		m_flNextSecondaryAttack = gpGlobals->time + 1.6f;
	}
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( m_pPlayer->random_seed, 8, 14 );
	m_pPlayer->SetAnimation( PLAYER_RELOAD );
}

void CSvenEagle::WeaponIdle()
{
	if( !UpdateSpot() )
		return;
	ResetEmptySound();
	m_pPlayer->GetAutoaimVector( AUTOAIM_10DEGREES );
	if( m_flTimeWeaponIdle > gpGlobals->time )
		return;
	const double roll = UTIL_SharedRandomFloat( m_pPlayer->random_seed, 0, 1 );
	int animation;
	double delay;
	if( roll <= 0.2 ) { animation = 0; delay = 76.0 / 30 + roll * 60; }
	else if( roll <= 0.3 ) { animation = 1; delay = 77.5 / 30 + (roll - 0.2) * 70; }
	else if( roll <= 0.6 ) { animation = 2; delay = 52.0 / 30 + (roll - 0.3) * 25; }
	else if( roll <= 0.8 ) { animation = 3; delay = 76.0 / 30 + (roll - 0.6) * 60; }
	else { animation = 4; delay = 61.0 / 30 + (roll - 0.8) * 60; }
	m_flTimeWeaponIdle = gpGlobals->time + delay;
	if( animation <= 1 && m_fLaserActive && UTIL_IsValidEntity( m_hSpot.Get() ) && GET_PRIVATE( m_hSpot.Get() ) )
		((CSvenEagleSpot *)(CBaseEntity *)m_hSpot)->Suspend( animation ? 2.4166667f : 2.4f );
	SendWeaponAnim( animation, 0, pev->body );
}
