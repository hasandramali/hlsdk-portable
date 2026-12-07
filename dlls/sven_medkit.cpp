#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include <cmath>

extern int gmsgWeapPickup;

static BOOL MedkitClassicModel()
{
	cvar_t *classic = CVAR_GET_POINTER( "mp_classic_mode" );
	return classic && classic->value == 1;
}

static BOOL MedkitCanRevive( CBaseEntity *target )
{
	if( target->IsPlayer() )
		return ((CBasePlayer *)target)->CanBeRevived();
	CBaseMonster *monster = target->MyMonsterPointer();
	return monster && monster->CanBeginMonsterRevival();
}

static BOOL MedkitBeginRevival( CBaseEntity *target )
{
	if( target->IsPlayer() )
		return ((CBasePlayer *)target)->BeginRevival();
	CBaseMonster *monster = target->MyMonsterPointer();
	return monster && monster->BeginMonsterRevival();
}

static CBaseEntity *MedkitReviveTarget( CBasePlayer *medic )
{
	EHANDLE medicHandle;
	medicHandle = medic;
	UTIL_MakeVectors( medic->pev->v_angle );
	const Vector source = medic->GetGunPosition();
	const Vector destination = source + gpGlobals->v_forward * 16;
	TraceResult trace;
	UTIL_TraceLine( source, destination, dont_ignore_monsters, medic->edict(), &trace );
	if( !UTIL_IsValidEntity( medicHandle.Get() ) || (CBaseEntity *)medicHandle != medic )
		return NULL;
	if( trace.flFraction >= 1 )
		UTIL_TraceHull( source, destination, dont_ignore_monsters, head_hull, medic->edict(), &trace );
	if( !UTIL_IsValidEntity( medicHandle.Get() ) || (CBaseEntity *)medicHandle != medic )
		return NULL;
	const Vector center = trace.vecEndPos;
	CBaseEntity *target = NULL;
	int remaining = gpGlobals->maxEntities;
	while( remaining-- > 0 && (target = UTIL_FindEntityInSphere( target, center, 64 )) != NULL )
	{
		if( !UTIL_IsValidEntity( medicHandle.Get() ) || (CBaseEntity *)medicHandle != medic )
			return NULL;
		if( target == medic )
			continue;
		EHANDLE targetHandle;
		targetHandle = target;
		const float distance = (target->pev->origin - center).Length();
		if( !std::isfinite( distance ) || distance > 64 )
			continue;
		const BOOL eligible = MedkitCanRevive( target );
		if( !UTIL_IsValidEntity( medicHandle.Get() ) || (CBaseEntity *)medicHandle != medic ||
			!UTIL_IsValidEntity( targetHandle.Get() ) || (CBaseEntity *)targetHandle != target )
			return NULL;
		if( !eligible )
			continue;
		const int relationship = medic->IRelationship( target );
		if( !UTIL_IsValidEntity( medicHandle.Get() ) || (CBaseEntity *)medicHandle != medic ||
			!UTIL_IsValidEntity( targetHandle.Get() ) || (CBaseEntity *)targetHandle != target )
			return NULL;
		if( relationship > 0 )
			continue;
		UTIL_TraceLine( source, target->Center(), dont_ignore_monsters, medic->edict(), &trace );
		if( !UTIL_IsValidEntity( medicHandle.Get() ) || (CBaseEntity *)medicHandle != medic )
			return NULL;
		if( UTIL_IsValidEntity( targetHandle.Get() ) && (CBaseEntity *)targetHandle == target &&
			MedkitCanRevive( target ) && (trace.flFraction >= 1 || trace.pHit == target->edict()) )
			return target;
	}
	return NULL;
}

class CSvenMedkit : public CBasePlayerWeapon
{
public:
	void Spawn();
	void Precache();
	int GetItemInfo( ItemInfo *info );
	int AddToPlayer( CBasePlayer *player );
	void AttachToPlayer( CBasePlayer *player );
	BOOL Deploy();
	void Holster( int skiplocal = 0 );
	BOOL CanDeploy() { return TRUE; }
	BOOL IsUseable() { return TRUE; }
	BOOL UseDecrement() { return FALSE; }
	int iItemSlot() { return 1; }
	void PrimaryAttack();
	void SecondaryAttack();
	void WeaponIdle();
	void EXPORT Regenerate();
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];

private:
	CBasePlayer *Owner( BOOL requireAlive = TRUE );
	EHANDLE m_hMedic;
	float m_flRegeneration;
	float m_flLastRegeneration;
	BOOL m_fClassic;
	BOOL m_fCharging;
	float m_flChargeUntil;
};

LINK_ENTITY_TO_CLASS( weapon_medkit, CSvenMedkit )

TYPEDESCRIPTION CSvenMedkit::m_SaveData[] =
{
	DEFINE_FIELD( CSvenMedkit, m_hMedic, FIELD_EHANDLE ),
	DEFINE_FIELD( CSvenMedkit, m_flRegeneration, FIELD_FLOAT ),
	DEFINE_FIELD( CSvenMedkit, m_flLastRegeneration, FIELD_TIME ),
	DEFINE_FIELD( CSvenMedkit, m_fClassic, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenMedkit, m_fCharging, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenMedkit, m_flChargeUntil, FIELD_TIME ),
};

IMPLEMENT_SAVERESTORE( CSvenMedkit, CBasePlayerWeapon )

void CSvenMedkit::Precache()
{
	m_fClassic = MedkitClassicModel();
	PRECACHE_MODEL( "models/v_medkit.mdl" );
	PRECACHE_MODEL( "models/w_pmedkit.mdl" );
	PRECACHE_MODEL( "models/p_medkit.mdl" );
	if( m_fClassic )
	{
		PRECACHE_MODEL( "models/hlclassic/v_medkit.mdl" );
		PRECACHE_MODEL( "models/hlclassic/w_pmedkit.mdl" );
		PRECACHE_MODEL( "models/hlclassic/p_medkit.mdl" );
	}
	PRECACHE_SOUND( "items/medshot5.wav" );
	PRECACHE_SOUND( "items/medshotno1.wav" );
	PRECACHE_SOUND( "items/suitchargeok1.wav" );
	PRECACHE_SOUND( "items/suitchargeno1.wav" );
	PRECACHE_SOUND( "weapons/electro4.wav" );
}

void CSvenMedkit::Spawn()
{
	Precache();
	m_iId = WEAPON_MEDKIT;
	m_iClip = WEAPON_NOCLIP;
	m_iDefaultAmmo = 50;
	m_flRegeneration = 0;
	m_flLastRegeneration = gpGlobals->time;
	m_fCharging = FALSE;
	SET_MODEL( ENT( pev ), m_fClassic ? "models/hlclassic/w_pmedkit.mdl" : "models/w_pmedkit.mdl" );
	FallInit();
}

int CSvenMedkit::GetItemInfo( ItemInfo *info )
{
	info->pszName = STRING( pev->classname );
	info->pszAmmo1 = "health";
	info->iMaxAmmo1 = 100;
	info->pszAmmo2 = NULL;
	info->iMaxAmmo2 = -1;
	info->iMaxClip = WEAPON_NOCLIP;
	info->iSlot = 0;
	info->iPosition = 2;
	info->iId = WEAPON_MEDKIT;
	info->iFlags = 0x80;
	info->iWeight = -5;
	return 1;
}

int CSvenMedkit::AddToPlayer( CBasePlayer *player )
{
	if( !CBasePlayerWeapon::AddToPlayer( player ) )
		return FALSE;
	MESSAGE_BEGIN( MSG_ONE, gmsgWeapPickup, NULL, player->pev );
		WRITE_SHORT( m_iId );
	MESSAGE_END();
	return TRUE;
}

void CSvenMedkit::AttachToPlayer( CBasePlayer *player )
{
	CBasePlayerWeapon::AttachToPlayer( player );
	m_hMedic = player;
	m_flRegeneration = 0;
	m_fCharging = FALSE;
	m_flLastRegeneration = gpGlobals->time;
	SetThink( &CSvenMedkit::Regenerate );
	pev->nextthink = gpGlobals->time + 0.1f;
}

CBasePlayer *CSvenMedkit::Owner( BOOL requireAlive )
{
	if( !UTIL_IsValidEntity( m_hMedic.Get() ) || (CBaseEntity *)m_hMedic != m_pPlayer )
		return NULL;
	if( pev->owner != m_hMedic.Get() || (requireAlive && !m_pPlayer->IsAlive()) )
		return NULL;
	return m_pPlayer;
}

BOOL CSvenMedkit::Deploy()
{
	m_fCharging = FALSE;
	pev->frame = 0;
	const BOOL deployed = DefaultDeploy( m_fClassic ? "models/hlclassic/v_medkit.mdl" : "models/v_medkit.mdl",
		m_fClassic ? "models/hlclassic/p_medkit.mdl" : "models/p_medkit.mdl", 5, "trip" );
	if( deployed )
		m_flTimeWeaponIdle = gpGlobals->time + 1;
	return deployed;
}

void CSvenMedkit::Holster( int skiplocal )
{
	m_fCharging = FALSE;
	pev->frame = 0;
	CBasePlayer *player = Owner( FALSE );
	if( player )
	{
		CBasePlayerWeapon::Holster( skiplocal );
		player->m_flNextAttack = UTIL_WeaponTimeBase() + 0.5f;
		player->pev->weaponmodel = 0;
	}
}

void CSvenMedkit::Regenerate()
{
	CBasePlayer *player = Owner( FALSE );
	if( !player )
	{
		SetThink( NULL );
		pev->nextthink = 0;
		return;
	}
	const float elapsed = gpGlobals->time - m_flLastRegeneration;
	m_flLastRegeneration = gpGlobals->time;
	pev->nextthink = gpGlobals->time + 0.1f;
	if( !player->IsAlive() || !std::isfinite( elapsed ) || elapsed < 0 )
	{
		m_flRegeneration = 0;
		return;
	}
	m_flRegeneration += elapsed * (player->m_pActiveItem == this ? 0.5f : 0.2f);
	if( m_flRegeneration >= 1.5f )
	{
		m_flRegeneration = 0;
		player->GiveAmmo( 5, "health", 100 );
	}
}

void CSvenMedkit::PrimaryAttack()
{
	m_fCharging = FALSE;
	pev->frame = 0;
	CBasePlayer *player = Owner();
	const float skill = CVAR_GET_FLOAT( "sk_plr_HpMedic" );
	if( !player || !std::isfinite( skill ) || skill <= 0 )
		return;
	EHANDLE self;
	self = this;
	UTIL_MakeVectors( player->pev->v_angle );
	const Vector source = player->GetGunPosition();
	const Vector destination = source + gpGlobals->v_forward * 32;
	TraceResult trace;
	UTIL_TraceLine( source, destination, dont_ignore_monsters, player->edict(), &trace );
	if( !UTIL_IsValidEntity( self.Get() ) || (CBaseEntity *)self != this || Owner() != player )
		return;
	if( trace.flFraction >= 1 )
		UTIL_TraceHull( source, destination, dont_ignore_monsters, head_hull, player->edict(), &trace );
	if( !UTIL_IsValidEntity( self.Get() ) || (CBaseEntity *)self != this || Owner() != player )
		return;
	m_flNextPrimaryAttack = gpGlobals->time + 0.2f;
	if( trace.flFraction >= 1 )
	{
		if( m_flTimeWeaponIdle < gpGlobals->time )
		{
			m_flTimeWeaponIdle = gpGlobals->time + 2;
			SendWeaponAnim( 0 );
		}
		return;
	}
	CBaseEntity *target = trace.flFraction < 1 ? CBaseEntity::Instance( trace.pHit ) : NULL;
	if( !target || target == player || (!target->IsPlayer() && !target->MyMonsterPointer()) ||
		!target->IsAlive() )
		return;
	EHANDLE targetHandle;
	targetHandle = target;
	CBaseMonster *monster = target->MyMonsterPointer();
	if( !UTIL_IsValidEntity( self.Get() ) || (CBaseEntity *)self != this || Owner() != player ||
		!UTIL_IsValidEntity( targetHandle.Get() ) || (CBaseEntity *)targetHandle != target ||
		(monster && (CBaseEntity *)monster != target) )
		return;
	const BOOL forgive = monster && monster->HasMemory( bits_MEMORY_PROVOKED );
	if( (target->IsBSPModel() || player->IRelationship( target ) >= 1) && !forgive )
		return;
	if( !UTIL_IsValidEntity( self.Get() ) || (CBaseEntity *)self != this || Owner() != player ||
		!UTIL_IsValidEntity( targetHandle.Get() ) || (CBaseEntity *)targetHandle != target )
		return;
	if( !std::isfinite( target->pev->health ) || !std::isfinite( target->pev->max_health ) ||
		target->pev->max_health <= 0 || (target->pev->health >= target->pev->max_health && !forgive) ||
		m_iPrimaryAmmoType <= 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS )
		return;
	const int reserve = player->m_rgAmmo[m_iPrimaryAmmoType];
	if( reserve < 0 || (reserve == 0 && !forgive) )
		return;
	float amount = Q_max( 0.0f, target->pev->max_health - target->pev->health );
	if( amount > skill ) amount = skill;
	if( amount > 100 ) amount = 100;
	if( amount > reserve ) amount = reserve;
	const int consumed = (int)amount;
	player->m_rgAmmo[m_iPrimaryAmmoType] -= consumed;
	if( target->IsPlayer() )
		((CBasePlayer *)target)->TakeHealthWithLimit( amount );
	else
		target->TakeHealth( amount, 1 << 25 );
	if( !UTIL_IsValidEntity( self.Get() ) || (CBaseEntity *)self != this || Owner() != player )
		return;
	player->TakeHealthWithLimit( consumed * 0.25f );
	if( !UTIL_IsValidEntity( self.Get() ) || (CBaseEntity *)self != this || Owner() != player )
		return;
	if( CVAR_GET_FLOAT( "mp_disable_medkit_points" ) == 0 )
		player->pev->frags += amount * 0.1f;
	if( forgive && UTIL_IsValidEntity( targetHandle.Get() ) && (CBaseEntity *)targetHandle == target &&
		target->IsAlive() && target->MyMonsterPointer() == monster )
		monster->MedicForgetProvocation();
	m_flNextPrimaryAttack = gpGlobals->time + 0.5f;
	m_flTimeWeaponIdle = gpGlobals->time + 1;
	player->m_iWeaponVolume = 128;
	player->SetAnimation( PLAYER_ATTACK1 );
	SendWeaponAnim( 3 );
	EMIT_SOUND( player->edict(), CHAN_WEAPON, "items/medshot5.wav", 1, ATTN_NORM );
}

void CSvenMedkit::SecondaryAttack()
{
	CBasePlayer *player = Owner();
	if( !player )
	{
		m_fCharging = FALSE;
		pev->frame = 0;
		return;
	}
	if( m_iPrimaryAmmoType <= 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS ||
		player->m_rgAmmo[m_iPrimaryAmmoType] < 50 )
	{
		m_fCharging = FALSE;
		pev->frame = 0;
		m_flNextSecondaryAttack = gpGlobals->time + 1;
		EMIT_SOUND( player->edict(), CHAN_WEAPON, "items/suitchargeno1.wav", 1, ATTN_NORM );
		return;
	}
	if( m_fCharging && gpGlobals->time <= m_flChargeUntil )
		return;
	EHANDLE self;
	self = this;
	CBaseEntity *target = MedkitReviveTarget( player );
	if( !UTIL_IsValidEntity( self.Get() ) || (CBaseEntity *)self != this || Owner() != player )
		return;
	if( m_iPrimaryAmmoType <= 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS ||
		player->m_rgAmmo[m_iPrimaryAmmoType] < 50 )
	{
		m_fCharging = FALSE;
		pev->frame = 0;
		return;
	}
	if( !m_fCharging )
	{
		if( !target )
		{
			m_flNextSecondaryAttack = gpGlobals->time + 0.6f;
			EMIT_SOUND( player->edict(), CHAN_WEAPON, "items/medshotno1.wav", 1, ATTN_NORM );
			return;
		}
		m_fCharging = TRUE;
		m_flChargeUntil = gpGlobals->time + 2;
		m_flTimeWeaponIdle = m_flChargeUntil;
		pev->frame = 1;
		SendWeaponAnim( 2 );
		EMIT_SOUND( player->edict(), CHAN_WEAPON, "items/suitchargeok1.wav", 1, ATTN_NORM );
		return;
	}
	m_fCharging = FALSE;
	pev->frame = 0;
	m_flTimeWeaponIdle = gpGlobals->time + 1;
	m_flNextSecondaryAttack = gpGlobals->time + 0.5f;
	const BOOL playerTarget = target && target->IsPlayer();
	if( !target || !MedkitBeginRevival( target ) )
		return;
	if( !UTIL_IsValidEntity( self.Get() ) || (CBaseEntity *)self != this || Owner() != player )
		return;
	player->m_rgAmmo[m_iPrimaryAmmoType] -= 50;
	if( playerTarget && CVAR_GET_FLOAT( "mp_disable_medkit_points" ) == 0 )
		player->pev->frags += 5;
	m_flNextSecondaryAttack = gpGlobals->time + 2;
	player->m_iWeaponVolume = 128;
	player->SetAnimation( PLAYER_ATTACK1 );
	SendWeaponAnim( 3 );
	EMIT_SOUND( player->edict(), CHAN_WEAPON, "items/medshot5.wav", 1, ATTN_NORM );
	if( UTIL_IsValidEntity( self.Get() ) && (CBaseEntity *)self == this && Owner() == player )
		EMIT_SOUND( player->edict(), CHAN_VOICE, "weapons/electro4.wav", 1, ATTN_NORM );
}

void CSvenMedkit::WeaponIdle()
{
	m_fCharging = FALSE;
	pev->frame = 0;
	if( m_flTimeWeaponIdle > gpGlobals->time )
		return;
	m_flTimeWeaponIdle = gpGlobals->time + 2;
	SendWeaponAnim( RANDOM_FLOAT( 0, 1 ) > 0.9f ? 1 : 0 );
}

class CSvenMedkitAmmo : public CBasePlayerAmmo
{
public:
	void Precache()
	{
		PRECACHE_MODEL( MedkitClassicModel() ? "models/hlclassic/w_pmedkit.mdl" : "models/w_pmedkit.mdl" );
		PRECACHE_SOUND( "items/9mmclip1.wav" );
	}
	void Spawn()
	{
		Precache();
		SET_MODEL( ENT( pev ), MedkitClassicModel() ? "models/hlclassic/w_pmedkit.mdl" : "models/w_pmedkit.mdl" );
		CBasePlayerAmmo::Spawn();
	}
	BOOL AddAmmo( CBaseEntity *other )
	{
		if( other->GiveAmmo( 10, "health", 100 ) == -1 )
			return FALSE;
		EMIT_SOUND( ENT( pev ), CHAN_ITEM, "items/9mmclip1.wav", 1, ATTN_NORM );
		return TRUE;
	}
};

LINK_ENTITY_TO_CLASS( ammo_medkit, CSvenMedkitAmmo )
