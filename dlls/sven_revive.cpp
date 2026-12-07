#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include "gamerules.h"
#include <cmath>

extern DLL_GLOBAL BOOL g_fGameOver;

BOOL CBasePlayer::RevivalStateValid()
{
	return !g_fGameOver && !m_fNotRevivable && g_pGameRules && g_pGameRules->IsCoOp() && !IsObserver() &&
		(pev->flags & FL_CLIENT) &&
		!(m_afPhysicsFlags & PFLAG_OBSERVER) && m_pfnThink &&
		pev->deadflag >= DEAD_DYING && pev->deadflag <= DEAD_RESPAWNABLE &&
		std::isfinite( pev->health ) && pev->health <= 0 &&
		std::isfinite( pev->max_health ) && pev->max_health > 0 &&
		std::isfinite( pev->origin.x ) && std::isfinite( pev->origin.y ) && std::isfinite( pev->origin.z ) &&
		pev->modelindex > 0 && !(pev->effects & EF_NODRAW) &&
		!(pev->flags & (FL_KILLME | FL_SPECTATOR));
}

BOOL CBasePlayer::CanBeRevived()
{
	return !m_fRevivePending && RevivalStateValid();
}

BOOL CBasePlayer::BeginRevival()
{
	if( !CanBeRevived() || !std::isfinite( gpGlobals->time ) )
		return FALSE;
	m_fRevivePending = TRUE;
	m_flReviveStarted = gpGlobals->time;
	m_flNextReviveAttempt = gpGlobals->time + 0.5f;
	return TRUE;
}

BOOL CBasePlayer::ProcessRevival()
{
	if( !m_fRevivePending )
		return FALSE;
	const float elapsed = gpGlobals->time - m_flReviveStarted;
	if( !RevivalStateValid() || !std::isfinite( elapsed ) || elapsed < 0 || elapsed > 4 )
	{
		m_fRevivePending = FALSE;
		return FALSE;
	}
	if( elapsed >= 0.5f && gpGlobals->time >= m_flNextReviveAttempt )
	{
		m_flNextReviveAttempt = gpGlobals->time + 0.1f;
		CompleteRevival();
	}
	return TRUE;
}

BOOL CBasePlayer::CompleteRevival()
{
	if( !m_fRevivePending || !RevivalStateValid() )
		return FALSE;
	EHANDLE self;
	self = this;
	const float deathTime = m_flTimeOfLastDeath;
	auto valid = [&]()
	{
		return UTIL_IsValidEntity( self.Get() ) && (CBaseEntity *)self == this &&
			m_fRevivePending && RevivalStateValid() && m_flTimeOfLastDeath == deathTime;
	};
	TraceResult trace;
	UTIL_TraceHull( pev->origin, pev->origin, dont_ignore_monsters, human_hull, edict(), &trace );
	if( !valid() )
		return FALSE;
	BOOL duck = trace.fStartSolid || trace.fAllSolid;
	if( duck )
	{
		UTIL_TraceHull( pev->origin, pev->origin, dont_ignore_monsters, head_hull, edict(), &trace );
		if( !valid() || trace.fStartSolid || trace.fAllSolid )
			return FALSE;
	}
	m_fRevivePending = FALSE;
	m_fDeathInventoryProcessed = FALSE;
	SetThink( NULL );
	pev->nextthink = -1;
	pev->health = Q_min( pev->max_health, Q_max( 1.0f, pev->max_health * 0.5f ) );
	pev->deadflag = DEAD_NO;
	pev->takedamage = DAMAGE_AIM;
	pev->solid = SOLID_SLIDEBOX;
	pev->movetype = MOVETYPE_WALK;
	pev->flags = (pev->flags & FL_PROXY) | FL_CLIENT | (duck ? FL_DUCKING : 0);
	pev->effects &= ~(EF_NODRAW | EF_NOINTERP);
	pev->velocity = pev->basevelocity = pev->avelocity = g_vecZero;
	pev->punchangle = g_vecZero;
	pev->view_ofs = duck ? VEC_DUCK_VIEW : VEC_VIEW;
	pev->angles.x = pev->angles.z = 0;
	pev->fixangle = 1;
	pev->air_finished = gpGlobals->time + 12;
	pev->dmg = 2;
	pev->dmg_take = pev->dmg_save = 0;
	pev->friction = 1;
	pev->framerate = 1;
	pev->frame = 0;
	pev->fov = m_iFOV = 0;
	pev->iuser1 = pev->iuser2 = pev->iuser3 = pev->iuser4 = 0;
	m_afPhysicsFlags = duck ? PFLAG_DUCKING : 0;
	m_hObserverTarget = 0;
	m_pTank = 0;
	m_iHideHUD = 0;
	m_iTrain = TRAIN_NEW | TRAIN_OFF;
	m_bitsDamageType = 0;
	memset( m_rgbTimeBasedDamage, 0, sizeof( m_rgbTimeBasedDamage ) );
	m_flFallVelocity = 0;
	m_flRespawnTimer = 0;
	m_fDeadTime = 0;
	m_fRespawnReadyMessage = FALSE;
	m_flNextAttack = UTIL_WeaponTimeBase();
	m_Activity = m_IdealActivity = ACT_IDLE;
	pev->sequence = LookupActivity( ACT_IDLE );
	ResetSequenceInfo();
	m_fInitHUD = TRUE;
	m_iClientHealth = m_iClientBattery = m_iClientFOV = m_iClientHideHUD = -1;
	m_fWeapon = FALSE;
	m_pClientActiveItem = NULL;
	auto alive = [&]()
	{
		return UTIL_IsValidEntity( self.Get() ) && (CBaseEntity *)self == this &&
			(pev->flags & FL_CLIENT) && pev->deadflag == DEAD_NO && pev->health > 0 &&
			m_flTimeOfLastDeath == deathTime;
	};
	UTIL_SetSize( pev, duck ? VEC_DUCK_HULL_MIN : VEC_HULL_MIN,
		duck ? VEC_DUCK_HULL_MAX : VEC_HULL_MAX );
	if( !alive() )
		return TRUE;
	UTIL_SetOrigin( pev, pev->origin );
	if( !alive() )
		return TRUE;
	SET_VIEW( edict(), edict() );
	if( !alive() )
		return TRUE;
	if( m_pActiveItem )
		m_pActiveItem->Deploy();
	return TRUE;
}
