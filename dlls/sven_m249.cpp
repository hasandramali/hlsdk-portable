#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include "studio.h"
#include <cmath>
#include <climits>
#include <cstddef>
#include <cstdint>

struct M249ModelMode
{
	char name[128];
	BOOL legacy;
};

static M249ModelMode m249Models[8];
static unsigned m249NextModel;

void SvenM249ResetModelCache()
{
	memset( m249Models, 0, sizeof( m249Models ) );
	m249NextModel = 0;
}

static uint32_t M249StudioInteger( const byte *data )
{
	return (uint32_t)data[0] | ((uint32_t)data[1] << 8) |
		((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}

static BOOL M249LegacyModelData( const byte *data, int size )
{
	if( !data || size < (int)sizeof( studiohdr_t ) ||
		M249StudioInteger( data ) != IDSTUDIOHEADER ||
		M249StudioInteger( data + offsetof( studiohdr_t, version ) ) != STUDIO_VERSION )
		return TRUE;
	const uint32_t length = M249StudioInteger( data + offsetof( studiohdr_t, length ) );
	const uint32_t count = M249StudioInteger( data + offsetof( studiohdr_t, numbodyparts ) );
	const uint32_t offset = M249StudioInteger( data + offsetof( studiohdr_t, bodypartindex ) );
	if( length < sizeof( studiohdr_t ) || length > (uint32_t)size ||
		offset > length || (count && offset < sizeof( studiohdr_t )) ||
		count > (length - offset) / sizeof( mstudiobodyparts_t ) )
		return TRUE;
	for( uint32_t index = 0; index < count; ++index )
	{
		const char *name = (const char *)(data + offset + index * sizeof( mstudiobodyparts_t ));
		if( !memchr( name, 0, sizeof( ((mstudiobodyparts_t *)0)->name ) ) )
			return TRUE;
		if( !stricmp( name, "deploy" ) )
			return FALSE;
	}
	return TRUE;
}

static BOOL M249LegacyModel( const char *name )
{
	if( !name || !*name || strlen( name ) >= sizeof( m249Models[0].name ) )
		return TRUE;
	for( unsigned index = 0; index < ARRAYSIZE( m249Models ); ++index )
		if( !strcmp( m249Models[index].name, name ) )
			return m249Models[index].legacy;
	int size = 0;
	byte *data = LOAD_FILE_FOR_ME( name, &size );
	const BOOL legacy = M249LegacyModelData( data, size );
	if( data )
		FREE_FILE( data );
	M249ModelMode &entry = m249Models[m249NextModel++ % ARRAYSIZE( m249Models )];
	strcpy( entry.name, name );
	entry.legacy = legacy;
	return legacy;
}

class CSvenM249 : public CBasePlayerWeapon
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
	void EXPORT FinishReload();
	int iItemSlot() { return 3; }
	BOOL UseDecrement() { return FALSE; }
	BOOL ShouldWeaponIdle() { return TRUE; }
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];

private:
	CBasePlayer *Owner();
	int Body() const;
	EHANDLE m_hOwner;
	BOOL m_fLegacyModel;
	int m_iReloadStage;
	float m_flDamageOverride;
	unsigned short m_usLegacy;
	unsigned short m_usFire;
};

LINK_ENTITY_TO_CLASS( weapon_m249, CSvenM249 )
LINK_ENTITY_TO_CLASS( weapon_saw, CSvenM249 )

TYPEDESCRIPTION CSvenM249::m_SaveData[] =
{
	DEFINE_FIELD( CSvenM249, m_hOwner, FIELD_EHANDLE ),
	DEFINE_FIELD( CSvenM249, m_fLegacyModel, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenM249, m_iReloadStage, FIELD_INTEGER ),
	DEFINE_FIELD( CSvenM249, m_flDamageOverride, FIELD_FLOAT ),
	DEFINE_FIELD( CSvenM249, m_flNextPrimaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenM249, m_flNextSecondaryAttack, FIELD_TIME ),
	DEFINE_FIELD( CSvenM249, m_flTimeWeaponIdle, FIELD_TIME ),
};

int CSvenM249::Save( CSave &save )
{
	if( !CBasePlayerWeapon::Save( save ) )
		return 0;
	return save.WriteFields( "CSvenM249", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

int CSvenM249::Restore( CRestore &restore )
{
	if( !CBasePlayerWeapon::Restore( restore ) )
		return 0;
	return restore.ReadFields( "CSvenM249", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

void CSvenM249::Precache()
{
	PRECACHE_MODEL( "models/v_saw.mdl" );
	PRECACHE_MODEL( "models/w_saw.mdl" );
	PRECACHE_MODEL( "models/p_saw.mdl" );
	PRECACHE_MODEL( "models/saw_shell.mdl" );
	const char *sounds[] = { "weapons/saw_fire1.wav", "weapons/saw_fire2.wav", "weapons/saw_fire3.wav",
		"weapons/saw_reload.wav", "weapons/saw_reload2.wav", "weapons/357_cock1.wav", "weapons/saw_coveropen.wav",
		"weapons/saw_boxout.wav", "weapons/saw_boxin.wav", "weapons/saw_beltin.wav", "weapons/saw_coverdown.wav", "weapons/saw_bolt.wav" };
	for( unsigned index = 0; index < ARRAYSIZE( sounds ); ++index )
		PRECACHE_SOUND( sounds[index] );
	m_usLegacy = PRECACHE_EVENT( 1, "events/m249_LEGACY.sc" );
	m_usFire = PRECACHE_EVENT( 1, "events/m249.sc" );
}

void CSvenM249::Spawn()
{
	Precache();
	pev->classname = MAKE_STRING( "weapon_m249" );
	m_iId = 24;
	m_iDefaultAmmo = 200;
	m_fLegacyModel = FALSE;
	m_iReloadStage = 0;
	m_hOwner = NULL;
	m_flDamageOverride = pev->dmg;
	SET_MODEL( ENT( pev ), "models/w_saw.mdl" );
	FallInit();
}

int CSvenM249::GetItemInfo( ItemInfo *info )
{
	info->pszName = STRING( pev->classname );
	info->pszAmmo1 = "556";
	info->iMaxAmmo1 = 600;
	info->pszAmmo2 = NULL;
	info->iMaxAmmo2 = -1;
	info->iMaxClip = 200;
	info->iSlot = 5;
	info->iPosition = 1;
	info->iId = m_iId = 24;
	info->iFlags = 0;
	info->iWeight = 20;
	return 1;
}

int CSvenM249::AddToPlayer( CBasePlayer *player )
{
	if( !CBasePlayerWeapon::AddToPlayer( player ) )
		return FALSE;
	m_hOwner = player;
	MESSAGE_BEGIN( MSG_ONE, gmsgWeapPickup, NULL, player->pev );
		WRITE_SHORT( m_iId );
	MESSAGE_END();
	return TRUE;
}

CBasePlayer *CSvenM249::Owner()
{
	if( !m_pPlayer || !UTIL_IsValidEntity( m_hOwner.Get() ) || (CBaseEntity *)m_hOwner != m_pPlayer )
		return NULL;
	return m_pPlayer->IsAlive() && m_pPlayer->m_pActiveItem == this ? m_pPlayer : NULL;
}

int CSvenM249::Body() const
{
	const int visible = m_fLegacyModel ? 8 : 15;
	return m_iClip < 0 || m_iClip >= visible ? 0 : visible - m_iClip;
}

BOOL CSvenM249::Deploy()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return FALSE;
	const BOOL deployed = DefaultDeploy( "models/v_saw.mdl", "models/p_saw.mdl", 5, "saw", 0, Body() );
	if( deployed )
	{
		m_fLegacyModel = M249LegacyModel( STRING( owner->pev->viewmodel ) );
		m_flTimeWeaponIdle = gpGlobals->time + 1;
	}
	return deployed;
}

void CSvenM249::Holster( int skiplocal )
{
	m_fInReload = FALSE;
	m_iReloadStage = 0;
	SetThink( NULL );
	pev->nextthink = 0;
	if( !m_pPlayer || !UTIL_IsValidEntity( m_hOwner.Get() ) || (CBaseEntity *)m_hOwner != m_pPlayer ||
		m_pPlayer->m_pActiveItem != this )
		return;
	if( m_pPlayer->m_Activity == ACT_RELOAD )
		m_pPlayer->m_fSequenceFinished = TRUE;
	m_pPlayer->m_flNextAttack = UTIL_WeaponTimeBase() + 0.5f;
	m_pPlayer->pev->viewmodel = 0;
}

static BOOL M249StillOwned( EHANDLE &weaponHandle, EHANDLE &ownerHandle, CSvenM249 *weapon, CBasePlayer *owner )
{
	return UTIL_IsValidEntity( weaponHandle.Get() ) && (CBaseEntity *)weaponHandle == weapon &&
		UTIL_IsValidEntity( ownerHandle.Get() ) && (CBaseEntity *)ownerHandle == owner &&
		weapon->m_pPlayer == owner && owner->m_pActiveItem == weapon && owner->IsAlive();
}

void CSvenM249::PrimaryAttack()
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
	--m_iClip;
	owner->pev->effects |= EF_MUZZLEFLASH;
	owner->m_iWeaponVolume = 1536;
	owner->m_iWeaponFlash = 512;
	owner->SetAnimation( PLAYER_ATTACK1 );
	const Vector source = owner->GetGunPosition();
	const Vector aim = owner->GetAutoaimVector( AUTOAIM_5DEGREES );
	const float cone = owner->pev->velocity.Length() != 0 ? 0.06105f :
		FBitSet( owner->pev->flags, FL_DUCKING ) ? 0.02618f : 0.0349f;
	int damage = 0;
	if( std::isfinite( m_flDamageOverride ) && m_flDamageOverride >= 1 && (double)m_flDamageOverride <= INT_MAX )
		damage = (int)m_flDamageOverride;
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->time + 0.08f;
	m_flTimeWeaponIdle = gpGlobals->time + UTIL_SharedRandomFloat( owner->random_seed, 10, 15 );
	PLAYBACK_EVENT_FULL( 0, owner->edict(), m_fLegacyModel ? m_usLegacy : m_usFire, 0,
		g_vecZero, g_vecZero, 0, 0, m_iClip, 0, 0, 0 );
	if( !M249StillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	owner->FireBulletsPlayer( 1, source, aim, Vector( cone, cone, cone ), 2048,
		BULLET_PLAYER_556, 2, damage, owner->pev, owner->random_seed );
	if( !M249StillOwned( weaponHandle, ownerHandle, this, owner ) )
		return;
	owner->pev->punchangle.x -= UTIL_SharedRandomFloat( owner->random_seed, 0, 2 );
	owner->pev->punchangle.y += UTIL_SharedRandomFloat( owner->random_seed, -0.5f, 0.5f );
	if( m_iClip == 0 && m_iPrimaryAmmoType >= 0 && m_iPrimaryAmmoType < MAX_AMMO_SLOTS && owner->m_rgAmmo[m_iPrimaryAmmoType] <= 0 )
		owner->SetSuitUpdate( "!HEV_AMO0", FALSE, 0 );
}

void CSvenM249::SecondaryAttack()
{
	if( Owner() && !m_fInReload && !m_iReloadStage )
		m_flNextSecondaryAttack = gpGlobals->time + 1;
}

void CSvenM249::Reload()
{
	CBasePlayer *owner = Owner();
	if( !owner || m_fInReload || m_iReloadStage || m_iClip >= 200 ||
		m_flNextPrimaryAttack > gpGlobals->time || m_iPrimaryAmmoType < 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS )
		return;
	if( !DefaultReload( 200, 2, m_fLegacyModel ? 1.5f : 3.5f, Body() ) )
		return;
	owner->SetAnimation( PLAYER_RELOAD );
	m_iReloadStage = 3;
	m_flTimeWeaponIdle = gpGlobals->time + (m_fLegacyModel ? 1.5f : 2.5f);
	SetThink( &CSvenM249::FinishReload );
	pev->nextthink = m_flTimeWeaponIdle;
}

void CSvenM249::FinishReload()
{
	SetThink( NULL );
	pev->nextthink = 0;
	if( !Owner() )
	{
		m_iReloadStage = 0;
		m_fInReload = FALSE;
		return;
	}
	if( m_iReloadStage != 3 )
		return;
	m_iReloadStage = 0;
	m_flTimeWeaponIdle = gpGlobals->time + (m_fLegacyModel ? 2.5f : 3.0f);
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = m_flTimeWeaponIdle + 0.1f;
	SendWeaponAnim( 3, 0, 0 );
}

void CSvenM249::ItemPostFrame()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return;
	EHANDLE weaponHandle, ownerHandle;
	weaponHandle = this;
	ownerHandle = owner;
	if( m_iReloadStage && m_flTimeWeaponIdle <= gpGlobals->time )
		FinishReload();
	if( M249StillOwned( weaponHandle, ownerHandle, this, owner ) )
		CBasePlayerWeapon::ItemPostFrame();
}

void CSvenM249::WeaponIdle()
{
	CBasePlayer *owner = Owner();
	if( !owner )
		return;
	ResetEmptySound();
	if( m_flTimeWeaponIdle > gpGlobals->time )
		return;
	if( m_iReloadStage )
	{
		FinishReload();
		return;
	}
	if( m_fInReload )
		return;
	const int animation = UTIL_SharedRandomLong( owner->random_seed, 0, 4 ) == 1 ? 0 : 1;
	m_flTimeWeaponIdle = gpGlobals->time + (animation ? 13 : 9);
	SendWeaponAnim( animation, 0, Body() );
}

class CSven556Ammo : public CBasePlayerAmmo
{
public:
	virtual int Amount() const { return 100; }
	virtual const char *Model() const { return "models/w_saw_clip.mdl"; }
	void Precache() { PRECACHE_MODEL( Model() ); PRECACHE_SOUND( "items/9mmclip1.wav" ); }
	void Spawn() { Precache(); SET_MODEL( ENT( pev ), Model() ); CBasePlayerAmmo::Spawn(); }
	BOOL AddAmmo( CBaseEntity *other );
};

class CSven556Clip : public CSven556Ammo
{
public:
	int Amount() const { return 30; }
	const char *Model() const { return "models/w_9mmARclip.mdl"; }
};

LINK_ENTITY_TO_CLASS( ammo_556, CSven556Ammo )
LINK_ENTITY_TO_CLASS( ammo_556clip, CSven556Clip )

BOOL CSven556Ammo::AddAmmo( CBaseEntity *other )
{
	if( !other || !other->IsPlayer() )
		return FALSE;
	EHANDLE recipient;
	recipient = other;
	if( ((CBasePlayer *)other)->GiveAmmo( Amount(), "556", 600 ) == -1 )
		return FALSE;
	if( UTIL_IsValidEntity( recipient.Get() ) && (CBaseEntity *)recipient == other )
		EMIT_SOUND( other->edict(), CHAN_ITEM, "items/9mmclip1.wav", 1, ATTN_NORM );
	return TRUE;
}
