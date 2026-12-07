#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "gamerules.h"
#include <cmath>

extern DLL_GLOBAL BOOL g_fGameOver;

static BOOL MonsterReviveVectorValid( const Vector &value )
{
	return std::isfinite( value.x ) && std::isfinite( value.y ) && std::isfinite( value.z );
}

void CBaseMonster::ResetMonsterRevival()
{
	m_fMonsterReviveSnapshot = FALSE;
	m_fMonsterRevivePending = FALSE;
	m_pfnMonsterCorpseThink = NULL;
	m_flMonsterCorpseNextThink = 0;
	m_flMonsterReviveStarted = 0;
}

void CBaseMonster::CaptureMonsterRevivalState()
{
	ResetMonsterRevival();
	if( IsPlayer() || !g_pGameRules || !g_pGameRules->IsCoOp() ||
		!(pev->flags & FL_MONSTER) || !std::isfinite( pev->max_health ) || pev->max_health <= 0 ||
		!MonsterReviveVectorValid( pev->mins ) || !MonsterReviveVectorValid( pev->maxs ) ||
		!MonsterReviveVectorValid( pev->rendercolor ) || !std::isfinite( pev->renderamt ) ||
		pev->mins.x >= pev->maxs.x || pev->mins.y >= pev->maxs.y || pev->mins.z >= pev->maxs.z )
		return;
	m_flMonsterReviveHealth = pev->max_health;
	m_iMonsterReviveRenderMode = pev->rendermode;
	m_iMonsterReviveRenderFx = pev->renderfx;
	m_flMonsterReviveRenderAmount = pev->renderamt;
	m_vecMonsterReviveRenderColor = pev->rendercolor;
	m_vecMonsterReviveMins = pev->mins;
	m_vecMonsterReviveMaxs = pev->maxs;
	m_fMonsterReviveSnapshot = TRUE;
}

BOOL CBaseMonster::MonsterRevivalStateValid()
{
	return !g_fGameOver && g_pGameRules && g_pGameRules->IsCoOp() && !IsPlayer() &&
		m_fMonsterReviveSnapshot && !m_fNotRevivable && HasMemory( bits_MEMORY_KILLED ) &&
		pev->deadflag == DEAD_DEAD && (pev->flags & FL_MONSTER) &&
		!(pev->flags & FL_KILLME) && !(pev->effects & EF_NODRAW) && pev->modelindex > 0 &&
		!m_pCine && m_bloodColor != DONT_BLEED &&
		!(pev->spawnflags & SF_MONSTER_FADECORPSE) && FNullEnt( pev->owner ) &&
		std::isfinite( pev->health ) && pev->health > 0 &&
		std::isfinite( m_flMonsterReviveHealth ) && m_flMonsterReviveHealth > 0 &&
		std::isfinite( m_flMonsterReviveRenderAmount ) &&
		MonsterReviveVectorValid( pev->origin ) && MonsterReviveVectorValid( m_vecMonsterReviveRenderColor ) &&
		MonsterReviveVectorValid( m_vecMonsterReviveMins ) && MonsterReviveVectorValid( m_vecMonsterReviveMaxs ) &&
		m_vecMonsterReviveMins.x < m_vecMonsterReviveMaxs.x &&
		m_vecMonsterReviveMins.y < m_vecMonsterReviveMaxs.y &&
		m_vecMonsterReviveMins.z < m_vecMonsterReviveMaxs.z;
}

BOOL CBaseMonster::CanBeginMonsterRevival()
{
	return !m_fMonsterRevivePending && MonsterRevivalStateValid();
}

BOOL CBaseMonster::BeginMonsterRevival()
{
	if( !CanBeginMonsterRevival() || !std::isfinite( gpGlobals->time ) )
		return FALSE;
	m_pfnMonsterCorpseThink = m_pfnThink;
	m_flMonsterCorpseNextThink = std::isfinite( pev->nextthink ) ? pev->nextthink : 0;
	m_flMonsterReviveStarted = gpGlobals->time;
	m_fMonsterRevivePending = TRUE;
	SetThink( &CBaseMonster::MonsterReviveThink );
	pev->nextthink = gpGlobals->time + 0.5f;
	return TRUE;
}

void CBaseMonster::CancelMonsterRevival()
{
	m_fMonsterRevivePending = FALSE;
	if( m_pfnThink == static_cast<BASEPTR>( &CBaseMonster::MonsterReviveThink ) )
	{
		m_pfnThink = m_pfnMonsterCorpseThink;
		const float next = std::isfinite( gpGlobals->time ) ? gpGlobals->time + 0.1f : 0;
		const float previous = std::isfinite( m_flMonsterCorpseNextThink ) ? m_flMonsterCorpseNextThink : 0;
		pev->nextthink = m_pfnThink ? Q_max( next, previous ) : 0;
	}
	m_pfnMonsterCorpseThink = NULL;
}

void CBaseMonster::MonsterReviveThink()
{
	const float elapsed = gpGlobals->time - m_flMonsterReviveStarted;
	if( !m_fMonsterRevivePending || !MonsterRevivalStateValid() ||
		m_pfnThink != static_cast<BASEPTR>( &CBaseMonster::MonsterReviveThink ) ||
		!std::isfinite( elapsed ) || elapsed < 0 || elapsed > 4 )
	{
		CancelMonsterRevival();
		return;
	}
	if( elapsed < 0.5f )
	{
		pev->nextthink = m_flMonsterReviveStarted + 0.5f;
		return;
	}
	EHANDLE self;
	self = this;
	auto valid = [&]()
	{
		return UTIL_IsValidEntity( self.Get() ) && (CBaseEntity *)self == this &&
			m_fMonsterRevivePending && MonsterRevivalStateValid();
	};
	const Vector corpseMins = pev->mins;
	const Vector corpseMaxs = pev->maxs;
	UTIL_SetSize( pev, m_vecMonsterReviveMins, m_vecMonsterReviveMaxs );
	if( !valid() )
		return;
	TraceResult trace;
	TRACE_MONSTER_HULL( edict(), pev->origin, pev->origin, dont_ignore_monsters, edict(), &trace );
	if( !valid() )
		return;
	UTIL_SetSize( pev, corpseMins, corpseMaxs );
	if( !valid() )
		return;
	if( trace.fStartSolid || trace.fAllSolid )
	{
		pev->nextthink = gpGlobals->time + 0.1f;
		return;
	}
	const float maximum = m_flMonsterReviveHealth;
	const int renderMode = m_iMonsterReviveRenderMode;
	const int renderFx = m_iMonsterReviveRenderFx;
	const float renderAmount = m_flMonsterReviveRenderAmount;
	const Vector renderColor = m_vecMonsterReviveRenderColor;
	const Vector origin = pev->origin;
	m_fMonsterRevivePending = FALSE;
	m_fMonsterReviveSnapshot = FALSE;
	m_pfnMonsterCorpseThink = NULL;
	SetThink( NULL );
	pev->nextthink = 0;
	pev->rendermode = renderMode;
	pev->renderfx = renderFx;
	pev->renderamt = renderAmount;
	pev->rendercolor = renderColor;
	pev->health = maximum;
	pev->max_health = maximum;
	pev->deadflag = DEAD_NO;
	Forget( bits_MEMORY_KILLED );
	m_MonsterState = m_IdealMonsterState = MONSTERSTATE_NONE;
	Spawn();
	if( !UTIL_IsValidEntity( self.Get() ) || (CBaseEntity *)self != this ||
		(pev->flags & FL_KILLME) || pev->deadflag != DEAD_NO || HasMemory( bits_MEMORY_KILLED ) )
		return;
	pev->health = maximum * 0.5f;
	pev->max_health = maximum;
	pev->angles.x = pev->angles.z = 0;
	pev->flags &= ~FL_FROZEN;
	UTIL_SetOrigin( pev, origin );
}
