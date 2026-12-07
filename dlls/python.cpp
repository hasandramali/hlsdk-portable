/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
#if !OEM_BUILD && !HLDEMO_BUILD

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "monsters.h"
#include "player.h"
#include "gamerules.h"
#if !CLIENT_DLL
#include <cmath>
#include <climits>
#endif

enum python_e
{
	PYTHON_IDLE1 = 0,
	PYTHON_FIDGET,
	PYTHON_FIRE1,
	PYTHON_RELOAD,
	PYTHON_HOLSTER,
	PYTHON_DRAW,
	PYTHON_IDLE2,
	PYTHON_IDLE3
};

LINK_ENTITY_TO_CLASS( weapon_python, CPython )
LINK_ENTITY_TO_CLASS( weapon_357, CPython )

#if !CLIENT_DLL
static BOOL PythonClassicModels()
{
	cvar_t *classic = CVAR_GET_POINTER( "mp_classic_mode" );
	return classic && classic->value == 1;
}

TYPEDESCRIPTION CPython::m_SaveData[] =
{
	DEFINE_FIELD( CPython, m_flDamageOverride, FIELD_FLOAT ),
};

int CPython::Save( CSave &save )
{
	if( !CBasePlayerWeapon::Save( save ) )
		return 0;
	return save.WriteFields( "CPython", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}

int CPython::Restore( CRestore &restore )
{
	if( !CBasePlayerWeapon::Restore( restore ) )
		return 0;
	return restore.ReadFields( "CPython", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
}
#endif

int CPython::GetItemInfo( ItemInfo *p )
{
	p->pszName = STRING( pev->classname );
	p->pszAmmo1 = "357";
	p->iMaxAmmo1 = _357_MAX_CARRY;
	p->pszAmmo2 = NULL;
	p->iMaxAmmo2 = -1;
	p->iMaxClip = PYTHON_MAX_CLIP;
	p->iFlags = 0;
	p->iSlot = 1;
	p->iPosition = 1;
	p->iId = m_iId = WEAPON_PYTHON;
	p->iWeight = PYTHON_WEIGHT;

	return 1;
}

int CPython::AddToPlayer( CBasePlayer *pPlayer )
{
	if( CBasePlayerWeapon::AddToPlayer( pPlayer ) )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgWeapPickup, NULL, pPlayer->pev );
			WRITE_SHORT( m_iId );
		MESSAGE_END();
		return TRUE;
	}
	return FALSE;
}

void CPython::Spawn()
{
#if !CLIENT_DLL
	m_fInZoom = FALSE;
	m_flSoundDelay = 0;
	pev->body = 0;
#endif
	pev->classname = MAKE_STRING( "weapon_357" ); // hack to allow for old names
	Precache();
	m_iId = WEAPON_PYTHON;
#if CLIENT_DLL
	SET_MODEL( ENT( pev ), "models/w_357.mdl" );
#else
	SET_MODEL( ENT( pev ), PythonClassicModels() ? "models/hlclassic/w_357.mdl" : "models/w_357.mdl" );
#endif

	m_iDefaultAmmo = PYTHON_DEFAULT_GIVE;
#if !CLIENT_DLL
	m_flDamageOverride = pev->dmg;
#endif

	FallInit();// get ready to fall down.
}

void CPython::Precache( void )
{
	PRECACHE_MODEL( "models/v_357.mdl" );
	PRECACHE_MODEL( "models/w_357.mdl" );
	PRECACHE_MODEL( "models/p_357.mdl" );
#if !CLIENT_DLL
	PRECACHE_MODEL( "models/hlclassic/v_357.mdl" );
	PRECACHE_MODEL( "models/hlclassic/w_357.mdl" );
	PRECACHE_MODEL( "models/hlclassic/p_357.mdl" );
	PRECACHE_SOUND( "hlclassic/weapons/357_reload1.wav" );
#endif

	PRECACHE_MODEL( "models/w_357ammobox.mdl" );
	PRECACHE_SOUND( "items/9mmclip1.wav" );

	PRECACHE_SOUND( "weapons/357_reload1.wav" );
	PRECACHE_SOUND( "weapons/357_cock1.wav" );
	PRECACHE_SOUND( "weapons/357_shot1.wav" );
	PRECACHE_SOUND( "weapons/357_shot2.wav" );

	m_usFirePython = PRECACHE_EVENT( 1, "events/python.sc" );
#if !CLIENT_DLL
	m_usClCheck = PRECACHE_EVENT( 1, "events/clcheck.sc" );
#endif
}

BOOL CPython::Deploy()
{
#if CLIENT_DLL
	if( bIsMultiplayer() )
	{
		// enable laser sight geometry.
		pev->body = 1;
	}
	else
	{
		pev->body = 0;
	}
#else
	pev->body = 0;
#endif

#if CLIENT_DLL
	return DefaultDeploy( "models/v_357.mdl", "models/p_357.mdl", PYTHON_DRAW, "python", UseDecrement(), pev->body );
#else
	const BOOL classic = PythonClassicModels();
	return DefaultDeploy( classic ? "models/hlclassic/v_357.mdl" : "models/v_357.mdl",
		classic ? "models/hlclassic/p_357.mdl" : "models/p_357.mdl", PYTHON_DRAW, "python", UseDecrement(), pev->body );
#endif
}

void CPython::Holster( int skiplocal /* = 0 */ )
{
	m_fInReload = FALSE;// cancel any reload in progress.

#if CLIENT_DLL
	if( m_fInZoom )
	{
		SecondaryAttack();
	}

	m_pPlayer->m_flNextAttack = UTIL_WeaponTimeBase() + 1.0f;
	m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + UTIL_SharedRandomFloat( m_pPlayer->random_seed, 10.0f, 15.0f );
	SendWeaponAnim( PYTHON_HOLSTER );
#else
	m_fInZoom = FALSE;
	m_flSoundDelay = 0;
	if( m_pPlayer->m_pActiveItem == this && m_pPlayer->m_Activity == ACT_RELOAD )
		m_pPlayer->m_fSequenceFinished = TRUE;
	m_pPlayer->m_flNextAttack = UTIL_WeaponTimeBase() + 1.0f;
	m_pPlayer->pev->viewmodel = 0;
#endif
}

void CPython::SecondaryAttack( void )
{
#if CLIENT_DLL
	// client.dll 0x10092af0: Sven's revolver has no scope.
	if( g_bSvenLocalWeapons )
	{
		m_flNextSecondaryAttack = UTIL_WeaponTimeBase() + 0.6f;
		return;
	}
	if( !bIsMultiplayer() )
	{
		return;
	}

	if( m_pPlayer->pev->fov != 0 )
	{
		m_fInZoom = FALSE;
		m_pPlayer->pev->fov = m_pPlayer->m_iFOV = 0;  // 0 means reset to default fov
	}
	else if( m_pPlayer->pev->fov != 40 )
	{
		m_fInZoom = TRUE;
		m_pPlayer->pev->fov = m_pPlayer->m_iFOV = 40;
	}

	m_flNextSecondaryAttack = UTIL_WeaponTimeBase() + 0.5f;
#else
	m_flNextSecondaryAttack = UTIL_WeaponTimeBase() + 0.6f;
#endif
}

void CPython::PrimaryAttack()
{
#if CLIENT_DLL
	// don't fire underwater
	if( m_pPlayer->pev->waterlevel == 3 )
	{
		PlayEmptySound();
		m_flNextPrimaryAttack = UTIL_WeaponTimeBase() + 0.15f;
		return;
	}

	if( m_iClip <= 0 )
	{
		if( !m_fFireOnEmpty )
			Reload();
		else
		{
			PlayEmptySound();
			m_flNextPrimaryAttack = UTIL_WeaponTimeBase() + 0.15f;
		}

		return;
	}
#else
	if( m_pPlayer->pev->waterlevel == 3 || m_iClip <= 0 )
	{
		PlayEmptySound();
		m_flNextPrimaryAttack = UTIL_WeaponTimeBase() + 0.75f;
		return;
	}
#endif

#if CLIENT_DLL
	m_pPlayer->m_iWeaponVolume = LOUD_GUN_VOLUME;
#else
	m_pPlayer->m_iWeaponVolume = 1536;
#endif
	m_pPlayer->m_iWeaponFlash = BRIGHT_GUN_FLASH;

	m_iClip--;

	m_pPlayer->pev->effects = (int)( m_pPlayer->pev->effects ) | EF_MUZZLEFLASH;

	// player "shoot" animation
	m_pPlayer->SetAnimation( PLAYER_ATTACK1 );

	UTIL_MakeVectors( m_pPlayer->pev->v_angle + m_pPlayer->pev->punchangle );

	Vector vecSrc = m_pPlayer->GetGunPosition();
	Vector vecAiming = m_pPlayer->GetAutoaimVector( AUTOAIM_10DEGREES );

	int flags;
#if CLIENT_WEAPONS
	flags = FEV_NOTHOST;
#else
	flags = 0;
#endif

#if CLIENT_DLL
	Vector spread = VECTOR_CONE_1DEGREES;
#else
	EHANDLE weaponHandle, playerHandle;
	weaponHandle = this;
	playerHandle = m_pPlayer;
	CBasePlayer *player = m_pPlayer;
	float cone = 0.0349f;
	if( player->pev->velocity.Length() == 0 )
		cone = FBitSet( player->pev->flags, FL_DUCKING ) ? 0.01745f : 0.02618f;
	Vector spread( cone, cone, cone );
	PLAYBACK_EVENT_FULL( flags, player->edict(), m_usFirePython, 0.0, g_vecZero, g_vecZero, 0, 0, 0, 0, m_iClip == 0, 0 );
#endif
#if CLIENT_DLL
	Vector vecDir = m_pPlayer->FireBulletsPlayer( 1, vecSrc, vecAiming, spread, 8192, BULLET_PLAYER_357, 0, 0, m_pPlayer->pev, m_pPlayer->random_seed );
	PLAYBACK_EVENT_FULL( flags, m_pPlayer->edict(), m_usFirePython, 0.0, g_vecZero, g_vecZero, EVENT_SPREAD( vecDir.x ), EVENT_SPREAD( vecDir.y ), 0, 0, 0, 0 );
#else
	int overrideDamage = 0;
	if( std::isfinite( m_flDamageOverride ) && m_flDamageOverride >= 1 && (double)m_flDamageOverride <= INT_MAX )
		overrideDamage = (int)m_flDamageOverride;
	m_pPlayer->FireBulletsPlayer( 1, vecSrc, vecAiming, spread, 8192, BULLET_PLAYER_357, 0, overrideDamage, m_pPlayer->pev, m_pPlayer->random_seed );
	if( !UTIL_IsValidEntity( weaponHandle.Get() ) || (CBaseEntity *)weaponHandle != this ||
		!UTIL_IsValidEntity( playerHandle.Get() ) || (CBaseEntity *)playerHandle != player ||
		m_pPlayer != player )
		return;
#endif

	if( !m_iClip && m_pPlayer->m_rgAmmo[m_iPrimaryAmmoType] <= 0 )
		// HEV suit - indicate out of ammo condition
		m_pPlayer->SetSuitUpdate( "!HEV_AMO0", FALSE, 0 );

#if CLIENT_DLL
	m_flNextPrimaryAttack = 0.75f;
#else
	m_flNextPrimaryAttack = UTIL_WeaponTimeBase() + 0.75f;
#endif
	m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + UTIL_SharedRandomFloat( m_pPlayer->random_seed, 10.0f, 15.0f );
}

void CPython::Reload( void )
{
#if !CLIENT_DLL
	if( !m_pPlayer || m_fInReload || m_iPrimaryAmmoType < 0 || m_iPrimaryAmmoType >= MAX_AMMO_SLOTS ||
		m_iClip < 0 || m_iClip > PYTHON_MAX_CLIP )
		return;
#endif
	if( m_pPlayer->m_rgAmmo[m_iPrimaryAmmoType] <= 0 || m_iClip == PYTHON_MAX_CLIP )
		return;

#if CLIENT_DLL
	if( m_pPlayer->pev->fov != 0 )
	{
		m_fInZoom = FALSE;
		m_pPlayer->pev->fov = m_pPlayer->m_iFOV = 0;  // 0 means reset to default fov
	}
#endif

	int bUseScope = FALSE;
#if CLIENT_DLL
	bUseScope = bIsMultiplayer();
#endif
#if CLIENT_DLL
	const float reloadTime = g_bSvenLocalWeapons ? 2.5f : 2.0f;
#else
	const float reloadTime = 2.5f;
#endif
	if( DefaultReload( PYTHON_MAX_CLIP, PYTHON_RELOAD, reloadTime, bUseScope ) )
	{
#if CLIENT_DLL
		SvenPredictedSound( m_pPlayer, 4, 0.8f, CHAN_WEAPON, 1.5f );
		m_flSoundDelay = 1.5f;
#else
		m_flSoundDelay = 0;
		PLAYBACK_EVENT_FULL( 0, m_pPlayer->edict(), m_usClCheck, 1.5f, g_vecZero, g_vecZero,
			4, RANDOM_FLOAT( 0.8f, 0.9f ), 2, CHAN_WEAPON, 0, 0 );
		m_pPlayer->SetAnimation( PLAYER_RELOAD );
#endif
	}
}

void CPython::WeaponIdle( void )
{
	ResetEmptySound();

	m_pPlayer->GetAutoaimVector( AUTOAIM_10DEGREES );

	// ALERT( at_console, "%.2f\n", gpGlobals->time - m_flSoundDelay );
#if CLIENT_DLL
	if( m_flSoundDelay != 0 && m_flSoundDelay <= UTIL_WeaponTimeBase() )
	{
		EMIT_SOUND( ENT( m_pPlayer->pev ), CHAN_WEAPON, "weapons/357_reload1.wav", RANDOM_FLOAT( 0.8f, 0.9f ), ATTN_NORM );
		m_flSoundDelay = 0.0f;
	}
#endif

	if( m_flTimeWeaponIdle > UTIL_WeaponTimeBase() )
		return;

	int iAnim;
	float flRand = UTIL_SharedRandomFloat( m_pPlayer->random_seed, 0.0f, 1.0f );
#if CLIENT_DLL
	if( flRand <= 0.5f )
	{
		iAnim = PYTHON_IDLE1;
		m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + ( 70.0f / 30.0f );
	}
	else if( flRand <= 0.7f )
	{
		iAnim = PYTHON_IDLE2;
		m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + ( 60.0f / 30.0f );
	}
	else if( flRand <= 0.9f )
	{
		iAnim = PYTHON_IDLE3;
		m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + ( 88.0f / 30.0f );
	}
	else
	{
		iAnim = PYTHON_FIDGET;
		m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + ( 170.0f / 30.0f );
	}
#else
	const double roll = flRand;
	const float base = (float)( (double)UTIL_WeaponTimeBase() + ( roll > 0.9 ? 170.0 / 30.0 : 71.0 / 30.0 ) );
	if( roll <= 0.4 )
	{
		iAnim = PYTHON_IDLE1;
		m_flTimeWeaponIdle = base + flRand * 10.0f;
	}
	else if( roll <= 0.75 )
	{
		iAnim = PYTHON_IDLE2;
		m_flTimeWeaponIdle = (float)( (double)base + ( roll - 0.4 ) * 20.0 );
	}
	else if( roll <= 0.9 )
	{
		iAnim = PYTHON_IDLE3;
		m_flTimeWeaponIdle = (float)( (double)base + ( roll - 0.75 ) * 60.0 );
	}
	else
	{
		iAnim = PYTHON_FIDGET;
		m_flTimeWeaponIdle = (float)( (double)base + ( roll - 0.9 ) * 70.0 );
	}
#endif
	
	int bUseScope = FALSE;
#if CLIENT_DLL
	bUseScope = bIsMultiplayer();
#endif
	SendWeaponAnim( iAnim, UseDecrement() ? 1 : 0, bUseScope );
}

class CPythonAmmo : public CBasePlayerAmmo
{
	void Spawn( void )
	{ 
		Precache();
		SET_MODEL( ENT(pev), "models/w_357ammobox.mdl" );
		CBasePlayerAmmo::Spawn();
	}
	void Precache( void )
	{
		PRECACHE_MODEL( "models/w_357ammobox.mdl" );
		PRECACHE_SOUND( "items/9mmclip1.wav" );
	}
	BOOL AddAmmo( CBaseEntity *pOther )
	{ 
		if( pOther->GiveAmmo( AMMO_357BOX_GIVE, "357", _357_MAX_CARRY ) != -1 )
		{
			EMIT_SOUND( ENT( pev ), CHAN_ITEM, "items/9mmclip1.wav", 1, ATTN_NORM );
			return TRUE;
		}
		return FALSE;
	}
};

LINK_ENTITY_TO_CLASS( ammo_357, CPythonAmmo )
#endif
