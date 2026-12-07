#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include <cmath>
#include <climits>

extern cvar_t sk_plr_uzi;

class CSvenUzi : public CBasePlayerWeapon
{
public:
	void Spawn();
	void Precache();
	int GetItemInfo( ItemInfo *info );
	int AddToPlayer( CBasePlayer *player );
	int AddDuplicate( CBasePlayerItem *original );
	CBaseEntity *Respawn();
	BOOL Deploy();
	BOOL HasExtraDrop() const { return m_fOwnsSecond; }
	BOOL PackDrop( CWeaponBox *box );
	void Holster( int skiplocal = 0 );
	void PrimaryAttack();
	void SecondaryAttack();
	void Reload();
	void WeaponIdle();
	void ItemPostFrame();
	BOOL CanDeploy();
	BOOL IsUseable();
	int iItemSlot() { return 2; }
	int GetSecondaryClip() const { return m_iLeftClip; }
	int GetWeaponHUDFlags() const { return m_fAkimbo ? 4 : 0; }
	BOOL UseDecrement() { return FALSE; }
	BOOL ShouldWeaponIdle() { return TRUE; }
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];

private:
	BOOL DeployMode( int animation );
	CBasePlayer *Owner( BOOL active = TRUE );
	void CancelReload();
	void SetMode( BOOL akimbo );
	void NormalizeClips();
	EHANDLE m_hOwner;
	BOOL m_fAkimbo;
	BOOL m_fOwnsSecond;
	int m_iLeftClip;
	int m_iReloadPhase;
	int m_iQueuedPhase;
	float m_flDamageOverride;
	unsigned short m_usFire;
	unsigned short m_usAkimbo;
};

LINK_ENTITY_TO_CLASS( weapon_uzi, CSvenUzi )
LINK_ENTITY_TO_CLASS( weapon_uziakimbo, CSvenUzi )

TYPEDESCRIPTION CSvenUzi::m_SaveData[] =
{
	DEFINE_FIELD( CSvenUzi, m_hOwner, FIELD_EHANDLE ),
	DEFINE_FIELD( CSvenUzi, m_fAkimbo, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenUzi, m_fOwnsSecond, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenUzi, m_iLeftClip, FIELD_INTEGER ),
	DEFINE_FIELD( CSvenUzi, m_iReloadPhase, FIELD_INTEGER ),
	DEFINE_FIELD( CSvenUzi, m_iQueuedPhase, FIELD_INTEGER ),
	DEFINE_FIELD( CSvenUzi, m_flDamageOverride, FIELD_FLOAT ),
	DEFINE_FIELD( CSvenUzi, m_flNextPrimaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenUzi, m_flNextSecondaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenUzi, m_flTimeWeaponIdle, FIELD_TIME ),
};

int CSvenUzi::Save( CSave &save )
{
	if( !CBasePlayerWeapon::Save( save ) )
		return 0;
	return save.WriteFields( "CSvenUzi", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

int CSvenUzi::Restore( CRestore &restore )
{
	if( !CBasePlayerWeapon::Restore( restore ) ||
		!restore.ReadFields( "CSvenUzi", this, m_SaveData, ARRAYSIZE( m_SaveData ) ) )
		return 0;
	if( m_iClip < -1 || m_iClip > 32 || m_iLeftClip < 0 || m_iLeftClip > 32 || (m_fAkimbo && !m_fOwnsSecond) ||
		(!m_fOwnsSecond && m_iLeftClip) ||
		(m_iReloadPhase && m_iReloadPhase != 10 && m_iReloadPhase != 11) ||
		(m_iQueuedPhase && m_iQueuedPhase != 10 && m_iQueuedPhase != 11) )
		return 0;
	return 1;
}

void CSvenUzi::Precache()
{
	const char *models[] = { "models/v_uzi.mdl", "models/w_uzi.mdl", "models/p_uzi.mdl",
		"models/p_uzi_gold.mdl", "models/w_2uzis.mdl", "models/p_2uzis.mdl", "models/p_2uzis_gold.mdl",
		"models/w_uzi_clip.mdl", "models/shell.mdl" };
	for( unsigned index = 0; index < ARRAYSIZE( models ); ++index )
		PRECACHE_MODEL( models[index] );
	const char *sounds[] = { "weapons/uzi/deploy.wav", "weapons/uzi/shoot1.wav", "weapons/uzi/shoot2.wav",
		"weapons/uzi/shoot3.wav", "weapons/uzi/fire_both1.wav", "weapons/uzi/fire_both2.wav",
		"weapons/uzi/deploy1.wav", "weapons/uzi/reload1.wav", "weapons/uzi/reload2.wav", "weapons/uzi/reload3.wav",
		"weapons/uzi/akimbo_deploy.wav", "weapons/uzi/akimbo_pull1.wav", "weapons/uzi/akimbo_pull2.wav",
		"weapons/uzi/reload_left1.wav", "weapons/uzi/reload_right1.wav", "weapons/uzi/reload_left2.wav", "weapons/uzi/reload_right2.wav",
		"weapons/357_cock1.wav", "items/9mmclip1.wav" };
	for( unsigned index = 0; index < ARRAYSIZE( sounds ); ++index )
		PRECACHE_SOUND( sounds[index] );
	m_usFire = PRECACHE_EVENT( 1, "events/uzi.sc" );
	m_usAkimbo = PRECACHE_EVENT( 1, "events/uziakimbo.sc" );
}

void CSvenUzi::Spawn()
{
	Precache();
	m_fOwnsSecond = m_fAkimbo = FClassnameIs( pev, "weapon_uziakimbo" );
	m_iLeftClip = m_fOwnsSecond ? 32 : 0;
	m_iId = 17;
	m_iDefaultAmmo = 32;
	m_hOwner = NULL;
	m_flDamageOverride = pev->dmg;
	CancelReload();
	pev->classname = MAKE_STRING( "weapon_uzi" );
	SET_MODEL( edict(), m_fAkimbo ? "models/w_2uzis.mdl" : "models/w_uzi.mdl" );
	FallInit();
}

int CSvenUzi::GetItemInfo( ItemInfo *info )
{
	info->pszName = "weapon_uzi";
	info->pszAmmo1 = "9mm";
	info->iMaxAmmo1 = _9MM_MAX_CARRY;
	info->pszAmmo2 = NULL;
	info->iMaxAmmo2 = -1;
	info->iMaxClip = 32;
	info->iSlot = 1;
	info->iPosition = 3;
	info->iId = m_iId = 17;
	info->iFlags = 32;
	info->iWeight = m_fAkimbo ? 20 : 15;
	return 1;
}

int CSvenUzi::AddToPlayer( CBasePlayer *player )
{
	if( !CBasePlayerWeapon::AddToPlayer( player ) )
		return FALSE;
	m_hOwner = player;
	MESSAGE_BEGIN( MSG_ONE, gmsgWeapPickup, NULL, player->pev );
		WRITE_SHORT( m_iId );
	MESSAGE_END();
	return TRUE;
}

CBasePlayer *CSvenUzi::Owner( BOOL active )
{
	if( !m_pPlayer || !UTIL_IsValidEntity( m_hOwner.Get() ) || (CBaseEntity *)m_hOwner != m_pPlayer )
		return NULL;
	return m_pPlayer->IsAlive() && (!active || m_pPlayer->m_pActiveItem == this) ? m_pPlayer : NULL;
}

CBaseEntity *CSvenUzi::Respawn()
{
	const BOOL dual = m_fAkimbo;
	CBaseEntity *created = CBasePlayerWeapon::Respawn();
	if( !created || !FClassnameIs( created->pev, "weapon_uzi" ) )
		return created;
	CBasePlayerWeapon *weapon = (CBasePlayerWeapon *)((CBasePlayerItem *)created)->GetWeaponPtr();
	if( !weapon || weapon->m_iId != 17 )
		return created;
	CSvenUzi *replacement = (CSvenUzi *)weapon;
	EHANDLE handle;
	handle = created;
	replacement->m_fOwnsSecond = dual;
	replacement->m_iLeftClip = dual ? 32 : 0;
	replacement->SetMode( dual );
	return UTIL_IsValidEntity( handle.Get() ) && (CBaseEntity *)handle == created ? created : NULL;
}

static BOOL UziStillOwned( EHANDLE &weaponHandle, EHANDLE &ownerHandle, CSvenUzi *weapon, CBasePlayer *owner, BOOL active = TRUE )
{
	return UTIL_IsValidEntity( weaponHandle.Get() ) && (CBaseEntity *)weaponHandle == weapon &&
		UTIL_IsValidEntity( ownerHandle.Get() ) && (CBaseEntity *)ownerHandle == owner &&
		weapon->m_pPlayer == owner && owner->IsAlive() && (!active || owner->m_pActiveItem == weapon);
}

void CSvenUzi::CancelReload()
{
	m_fInReload = FALSE;
	m_iReloadPhase = m_iQueuedPhase = 0;
}

void CSvenUzi::SetMode( BOOL akimbo )
{
	m_fAkimbo = akimbo && m_fOwnsSecond;
	m_iClientWeaponState = -1;
	SET_MODEL( edict(), m_fAkimbo ? "models/w_2uzis.mdl" : "models/w_uzi.mdl" );
}

BOOL CSvenUzi::CanDeploy()
{
	return (m_fOwnsSecond && m_iLeftClip > 0) || CBasePlayerWeapon::CanDeploy();
}

BOOL CSvenUzi::IsUseable()
{
	return CanDeploy();
}

BOOL CSvenUzi::Deploy()
{
	return DeployMode( m_fAkimbo ? 16 : 4 );
}

BOOL CSvenUzi::DeployMode( int animation )
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return FALSE;
	CancelReload();
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	const BOOL deployed = DefaultDeploy( "models/v_uzi.mdl", m_fAkimbo ? "models/p_2uzis.mdl" : "models/p_uzi.mdl",
		animation, m_fAkimbo ? "uzis" : "onehanded" );
	if( !UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return FALSE;
	if( deployed )
	{
		const float delay = m_fAkimbo ? 1.0f : 1.3f;
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = m_flTimeWeaponIdle = gpGlobals->time + delay;
		if( !m_fAkimbo )
			EMIT_SOUND( owner->edict(), CHAN_WEAPON, "weapons/uzi/deploy.wav", 0.7f, ATTN_NORM );
	}
	return deployed;
}

BOOL CSvenUzi::PackDrop( CWeaponBox *box )
{
	if( !m_fOwnsSecond )
		return CBasePlayerItem::PackDrop( box );
	CBasePlayer *owner = Owner( FALSE );
	if( !owner || !box || m_iClip < 0 || m_iClip > 32 || m_iLeftClip < 0 || m_iLeftClip > 32 ||
		m_iPrimaryAmmoType < 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS )
		return FALSE;
	EHANDLE weaponHandle, ownerHandle, boxHandle;
	weaponHandle = this;
	ownerHandle = owner;
	boxHandle = box;
	const int right = m_iClip, left = m_iLeftClip, ammoIndex = m_iPrimaryAmmoType;
	const int reserve = owner->m_rgAmmo[ammoIndex];
	const BOOL dual = m_fAkimbo;
	const BOOL normalize = !right && left > 0 && reserve <= 0;
	CBaseEntity *created = CreateWeaponDropEntity( "weapon_uzi", pev->origin, pev->angles, NULL );
	if( !created )
		return FALSE;
	EHANDLE createdHandle;
	createdHandle = created;
	auto valid = [&]() -> BOOL
	{
		if( !UziStillOwned( weaponHandle, ownerHandle, this, owner, FALSE ) ||
			!UTIL_IsValidEntity( boxHandle.Get() ) || (CBaseEntity *)boxHandle != box ||
			!UTIL_IsValidEntity( createdHandle.Get() ) || (CBaseEntity *)createdHandle != created ||
			!m_fOwnsSecond || m_fAkimbo != dual || m_iClip != right || m_iLeftClip != left ||
			m_iPrimaryAmmoType != ammoIndex || owner->m_rgAmmo[ammoIndex] != reserve )
			return FALSE;
		CBasePlayerItem *item = owner->m_rgpPlayerItems[iItemSlot()];
		int remaining = gpGlobals->maxEntities;
		while( item && remaining-- > 0 )
		{
			if( item == this )
				return TRUE;
			EHANDLE handle;
			handle = item;
			if( !UTIL_IsValidEntity( handle.Get() ) )
				return FALSE;
			item = item->m_pNext;
		}
		return FALSE;
	};
	if( !valid() || !FClassnameIs( created->pev, "weapon_uzi" ) )
	{
		UTIL_Remove( created );
		return FALSE;
	}
	CSvenUzi *dropped = (CSvenUzi *)((CBasePlayerItem *)created)->GetWeaponPtr();
	if( !dropped || dropped->m_iId != 17 )
	{
		UTIL_Remove( created );
		return FALSE;
	}
	dropped->m_iDefaultAmmo = 0;
	dropped->m_iClip = normalize ? 0 : left;
	if( !box->PackWeapon( dropped ) )
	{
		if( UTIL_IsValidEntity( createdHandle.Get() ) )
			UTIL_Remove( createdHandle );
		return FALSE;
	}
	if( !valid() )
		return FALSE;
	if( normalize )
		m_iClip = left;
	m_iLeftClip = 0;
	m_fOwnsSecond = FALSE;
	CancelReload();
	SetMode( FALSE );
	if( UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
	{
		Holster();
		DeployMode( 6 );
	}
	return TRUE;
}

void CSvenUzi::Holster( int skiplocal )
{
	CancelReload();
	CBasePlayer *owner = Owner();
	if( !owner )
		return;
	pev->skin = 0;
	owner->pev->viewmodel = owner->pev->weaponmodel = 0;
}

void CSvenUzi::NormalizeClips()
{
	CBasePlayer *owner = Owner();
	if( owner && !m_iClip && m_iLeftClip > 0 && m_iPrimaryAmmoType >= 0 && m_iPrimaryAmmoType < MAX_AMMO_SLOTS &&
		owner->m_rgAmmo[m_iPrimaryAmmoType] <= 0 )
	{
		m_iClip = m_iLeftClip;
		m_iLeftClip = 0;
	}
}

void CSvenUzi::SecondaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner || !m_fOwnsSecond || m_fInReload || m_flNextSecondaryAttack > gpGlobals->time )
		return;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	SetMode( !m_fAkimbo );
	if( !UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	NormalizeClips();
	owner->pev->weaponmodel = MAKE_STRING( m_fAkimbo ? "models/p_2uzis.mdl" : "models/p_uzi.mdl" );
	strcpy( owner->m_szAnimExtention, m_fAkimbo ? "uzis" : "onehanded" );
	const float delay = m_fAkimbo ? 1.8f : 1.3f;
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = m_flTimeWeaponIdle = gpGlobals->time + delay;
	SendWeaponAnim( m_fAkimbo ? 8 : 6, 0 );
}

void CSvenUzi::PrimaryAttack()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload || m_flNextPrimaryAttack > gpGlobals->time )
		return;
	if( m_fAkimbo && m_iClip <= 0 && m_iLeftClip <= 0 )
	{
		WeaponIdle();
		return;
	}
	if( owner->pev->waterlevel == 3 || (!m_fAkimbo && m_iClip <= 0) )
	{
		m_flNextPrimaryAttack = gpGlobals->time + 0.15f;
		PlayEmptySound();
		return;
	}
	const int mode = !m_fAkimbo ? 1 : m_iLeftClip > 0 ? (m_iClip > 0 ? 4 : 3) : 2;
	const int animation = mode == 1 ? 5 : mode == 2 ? 14 : mode == 3 ? 13 : 15;
	float cone = m_fAkimbo ? 0.06976f : 0.0349f;
	if( owner->pev->velocity.Length() > 0 )
		cone = m_fAkimbo ? 0.08716f : 0.05234f;
	else if( FBitSet( owner->pev->flags, FL_DUCKING ) )
		cone = m_fAkimbo ? 0.06105f : 0.02618f;
	double damage = std::isfinite( sk_plr_uzi.value ) && sk_plr_uzi.value > 0 ? std::floor( sk_plr_uzi.value ) : 0;
	if( std::isfinite( m_flDamageOverride ) && m_flDamageOverride > 0 )
		damage += m_flDamageOverride;
	if( damage > INT_MAX ) damage = INT_MAX;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	if( mode != 3 ) --m_iClip;
	if( mode == 3 || mode == 4 ) --m_iLeftClip;
	m_flNextPrimaryAttack = gpGlobals->time + 0.07f;
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( owner->random_seed, 10, 15 );
	owner->m_iWeaponVolume = NORMAL_GUN_VOLUME;
	owner->m_iWeaponFlash = NORMAL_GUN_FLASH;
	PLAYBACK_EVENT_FULL( 0, owner->edict(), m_fAkimbo ? m_usAkimbo : m_usFire, 0, g_vecZero, g_vecZero,
		0, 0, animation, 0, 0, 0 );
	if( !UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	owner->SetAnimation( PLAYER_ATTACK1 );
	if( !UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	const Vector source = owner->GetGunPosition();
	if( !UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	const Vector aim = owner->GetAutoaimVector( AUTOAIM_5DEGREES );
	if( !UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	owner->FireBulletsPlayer( mode == 4 ? 2 : 1, source, aim, Vector( cone, cone, cone ), 8192,
		BULLET_PLAYER_UZI, 0, (int)damage, owner->pev, owner->random_seed );
	if( !UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	if( m_iClip <= 0 && (!m_fAkimbo || m_iLeftClip <= 0) && m_iPrimaryAmmoType >= 0 &&
		m_iPrimaryAmmoType < MAX_AMMO_SLOTS && owner->m_rgAmmo[m_iPrimaryAmmoType] <= 0 )
		owner->SetSuitUpdate( "!HEV_AMO0", FALSE, 0 );
}

void CSvenUzi::Reload()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload || m_flNextPrimaryAttack > gpGlobals->time ||
		m_iPrimaryAmmoType < 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS || owner->m_rgAmmo[m_iPrimaryAmmoType] <= 0 )
		return;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	int phase = 3;
	m_iQueuedPhase = 0;
	if( m_fAkimbo )
	{
		if( m_iClip >= 32 && m_iLeftClip >= 32 )
			return;
		phase = m_iClip >= 32 ? 11 : m_iLeftClip >= 32 ? 10 :
			(UTIL_SharedRandomLong( owner->random_seed, 0, 1 ) ? 11 : 10);
		if( m_iClip < 32 && m_iLeftClip < 32 ) m_iQueuedPhase = 21 - phase;
	}
	const float delay = m_fAkimbo ? 1.8f : 2.5f;
	const int clip = phase == 11 ? m_iLeftClip : m_iClip;
	if( !StartReload( 32, phase, delay, 0, clip, m_iPrimaryAmmoType ) )
		return;
	if( !UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	m_iReloadPhase = m_fAkimbo ? phase : 0;
	if( m_fAkimbo )
	{
		m_flTimeWeaponIdle = gpGlobals->time + delay;
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->time + 0.07f;
	}
	owner->SetAnimation( PLAYER_RELOAD );
}

void CSvenUzi::ItemPostFrame()
{
	CBasePlayer *owner = Owner();
	if( !owner )
	{
		CancelReload();
		return;
	}
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	if( m_fInReload && m_iReloadPhase )
	{
		if( owner->m_flNextAttack > UTIL_WeaponTimeBase() )
			return;
		TransferReloadAmmo( 32, m_iReloadPhase == 10 ? m_iClip : m_iLeftClip, m_iPrimaryAmmoType );
		if( m_iQueuedPhase && !(owner->pev->button & (IN_ATTACK | IN_ATTACK2)) &&
			m_iPrimaryAmmoType >= 0 && m_iPrimaryAmmoType < MAX_AMMO_SLOTS && owner->m_rgAmmo[m_iPrimaryAmmoType] > 0 )
		{
			m_iReloadPhase = m_iQueuedPhase;
			m_iQueuedPhase = 0;
			owner->m_flNextAttack = UTIL_WeaponTimeBase() + 1.8f;
			m_flTimeWeaponIdle = gpGlobals->time + 1.8f;
			m_flNextPrimaryAttack = m_flNextSecondaryAttack = m_flTimeWeaponIdle + 0.1f;
			SendWeaponAnim( m_iReloadPhase, 1, 0 );
			if( UziStillOwned( weaponHandle, ownerHandle, this, owner ) ) owner->SetAnimation( PLAYER_RELOAD );
			return;
		}
		if( m_iQueuedPhase && m_iPrimaryAmmoType >= 0 && m_iPrimaryAmmoType < MAX_AMMO_SLOTS &&
			owner->m_rgAmmo[m_iPrimaryAmmoType] <= 0 && !(owner->pev->button & (IN_ATTACK | IN_ATTACK2)) )
		{
			m_iReloadPhase = m_iQueuedPhase;
			m_iQueuedPhase = 0;
			m_flNextPrimaryAttack = m_flNextSecondaryAttack = m_flTimeWeaponIdle = gpGlobals->time;
			return;
		}
		CancelReload();
		owner->TabulateAmmo();
		if( !UziStillOwned( weaponHandle, ownerHandle, this, owner ) )
			return;
	}
	CBasePlayerWeapon::ItemPostFrame();
}

void CSvenUzi::WeaponIdle()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload || m_flTimeWeaponIdle > gpGlobals->time )
		return;
	ResetEmptySound();
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( owner->random_seed, 10, 15 );
	SendWeaponAnim( m_fAkimbo ? 9 : UTIL_SharedRandomLong( owner->random_seed, 0, 1 ) ? 2 : 1, 0 );
}

int CSvenUzi::AddDuplicate( CBasePlayerItem *original )
{
	if( !original || original == this || original->m_iId != 17 )
		return FALSE;
	CSvenUzi *existing = (CSvenUzi *)original->GetWeaponPtr();
	if( !existing || !FClassnameIs( existing->pev, "weapon_uzi" ) )
		return FALSE;
	if( existing->m_fOwnsSecond )
		return CBasePlayerWeapon::AddDuplicate( original );
	CBasePlayer *owner = existing->Owner( FALSE );
	if( !owner )
		return FALSE;
	EHANDLE incomingHandle, weaponHandle, ownerHandle;
	incomingHandle = this;
	weaponHandle = existing;
	ownerHandle = owner;
	if( m_iClip < -1 || m_iClip > 32 || m_iLeftClip < -1 || m_iLeftClip > 32 ||
		m_iDefaultAmmo < 0 || m_iDefaultAmmo > INT_MAX - 64 )
		return FALSE;
	const int total = Q_max( m_iClip, 0 ) + Q_max( m_iLeftClip, 0 );
	existing->m_iLeftClip = total ? Q_min( total, 32 ) : 32;
	m_iDefaultAmmo += Q_max( total - 32, 0 );
	if( pev->spawnflags & 4096 )
	{
		int reserve = m_iDefaultAmmo;
		m_iDefaultAmmo = 0;
		if( !existing->m_iClip )
		{
			existing->m_iClip = Q_min( reserve, 32 );
			reserve -= existing->m_iClip;
		}
		owner->GiveAmmo( reserve, "9mm", _9MM_MAX_CARRY );
	}
	if( !UTIL_IsValidEntity( incomingHandle.Get() ) || (CBaseEntity *)incomingHandle != this ||
		!UziStillOwned( weaponHandle, ownerHandle, existing, owner, FALSE ) )
		return FALSE;
	existing->m_fOwnsSecond = TRUE;
	existing->CancelReload();
	existing->SetMode( TRUE );
	if( !UziStillOwned( weaponHandle, ownerHandle, existing, owner, FALSE ) )
		return TRUE;
	if( owner->m_pActiveItem == existing )
	{
		owner->pev->weaponmodel = MAKE_STRING( "models/p_2uzis.mdl" );
		strcpy( owner->m_szAnimExtention, "uzis" );
		existing->m_flNextPrimaryAttack = existing->m_flNextSecondaryAttack = existing->m_flTimeWeaponIdle = gpGlobals->time + 1.8f;
		owner->m_flNextAttack = UTIL_WeaponTimeBase() + 0.5f;
		existing->SendWeaponAnim( 8, 0 );
	}
	return TRUE;
}
