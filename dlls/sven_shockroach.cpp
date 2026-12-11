#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "schedule.h"
#include "sven_shockroach.h"
#include "sven_shockrifle_effects.h"
#include "player.h"
#include "sven_weapon_grant.h"
#include <cmath>

extern int gmsgSRDetonate;

enum
{
	TASK_SHOCKROACH_DETONATE = LAST_COMMON_TASK + 1,
	TASK_SHOCKROACH_WAIT_FOR_LANDING,
};

static const char *shockRoachIdleSounds[] =
{
	"shockroach/shock_idle1.wav",
	"shockroach/shock_idle2.wav",
	"shockroach/shock_idle3.wav",
};

static const char *shockRoachJumpSounds[] =
{
	"shockroach/shock_jump1.wav",
	"shockroach/shock_jump2.wav",
};

static Task_t shockRoachAttackTasks[] =
{
	{ TASK_STOP_MOVING, 0 },
	{ TASK_FACE_IDEAL, 0 },
	{ TASK_RANGE_ATTACK1, 0 },
	{ TASK_SET_ACTIVITY, ACT_IDLE },
	{ TASK_FACE_IDEAL, 0 },
	{ TASK_WAIT_RANDOM, 0.5f },
};

static Schedule_t shockRoachAttackSchedule[] =
{
	{ shockRoachAttackTasks, ARRAYSIZE( shockRoachAttackTasks ),
		bits_COND_ENEMY_OCCLUDED | bits_COND_NO_AMMO_LOADED, 0, "SRRangeAttack1" },
};

static Task_t shockRoachThrowDieTasks[] =
{
	{ TASK_STOP_MOVING, 0 },
	{ TASK_WAIT, 0.1f },
	{ TASK_DIE, 0 },
};

static Task_t shockRoachDetonateTasks[] =
{
	{ TASK_STOP_MOVING, 0 },
	{ TASK_WAIT, 0.6f },
	{ TASK_SHOCKROACH_DETONATE, 0 },
};

static Schedule_t shockRoachThrowDieSchedule[] =
{
	{ shockRoachThrowDieTasks, ARRAYSIZE( shockRoachThrowDieTasks ), 0, 0, "SRThrowDie" },
};

static Schedule_t shockRoachDetonateSchedule[] =
{
	{ shockRoachDetonateTasks, ARRAYSIZE( shockRoachDetonateTasks ), 0, 0, "SRDetonate" },
};

DEFINE_CUSTOM_SCHEDULES( CSvenShockRoach )
{
	shockRoachAttackSchedule,
	shockRoachThrowDieSchedule,
	shockRoachDetonateSchedule,
};

IMPLEMENT_CUSTOM_SCHEDULES( CSvenShockRoach, CBaseMonster )

TYPEDESCRIPTION CSvenShockRoach::m_SaveData[] =
{
	DEFINE_FIELD( CSvenShockRoach, m_flScheduleDeadline, FIELD_TIME ),
	DEFINE_FIELD( CSvenShockRoach, m_fPrimed, FIELD_BOOLEAN ),
	DEFINE_FIELD( CSvenShockRoach, m_fDetonated, FIELD_BOOLEAN ),
};

int CSvenShockRoach::Save( CSave &save )
{
	const unsigned generation = SvenShockRifleEffectsGeneration();
	EHANDLE self;
	self = this;
	const auto exists = [&]() -> BOOL
	{
		return generation == SvenShockRifleEffectsGeneration() && UTIL_IsValidEntity( self.Get() ) &&
			CBaseEntity::Instance( self.Get() ) == this;
	};
	if( !CBaseMonster::Save( save ) || !exists() )
		return 0;
	const int result = save.WriteFields( "CSvenShockRoach", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
	return exists() ? result : 0;
}

int CSvenShockRoach::Restore( CRestore &restore )
{
	const unsigned generation = SvenShockRifleEffectsGeneration();
	EHANDLE self;
	self = this;
	const auto exists = [&]() -> BOOL
	{
		return generation == SvenShockRifleEffectsGeneration() && UTIL_IsValidEntity( self.Get() ) &&
			CBaseEntity::Instance( self.Get() ) == this;
	};
	if( !CBaseMonster::Restore( restore ) || !exists() )
		return 0;
	const int result = restore.ReadFields( "CSvenShockRoach", this, m_SaveData, ARRAYSIZE( m_SaveData ) );
	if( !exists() )
		return 0;
	m_fPickupInProgress = FALSE;
	return std::isfinite( m_flScheduleDeadline ) ? result : 0;
}

static BOOL ShockRoachFiniteVector( const Vector &value )
{
	return std::isfinite( value.x ) && std::isfinite( value.y ) && std::isfinite( value.z );
}

void CSvenShockRoach::Precache()
{
	if( !pev->model )
		pev->model = MAKE_STRING( "models/w_shock_rifle.mdl" );
	PRECACHE_MODEL( STRING( pev->model ) );
	for( unsigned index = 0; index < ARRAYSIZE( shockRoachIdleSounds ); ++index )
		PRECACHE_SOUND( const_cast<char *>( shockRoachIdleSounds[index] ) );
	for( unsigned index = 0; index < ARRAYSIZE( shockRoachJumpSounds ); ++index )
		PRECACHE_SOUND( const_cast<char *>( shockRoachJumpSounds[index] ) );
	PRECACHE_SOUND( "shockroach/shock_bite.wav" );
	PRECACHE_SOUND( "shockroach/shock_die.wav" );
	PRECACHE_SOUND( "shockroach/shock_flinch.wav" );
	PRECACHE_SOUND( "shockroach/shock_walk.wav" );
	PRECACHE_SOUND( "weapons/shock_discharge.wav" );
	PRECACHE_SOUND( "weapons/shock_discharge2.wav" );
	PRECACHE_MODEL( "sprites/blueflare1.spr" );
	PRECACHE_MODEL( "sprites/lgtning.spr" );
}

void CSvenShockRoach::Spawn()
{
	Precache();
	SET_MODEL( edict(), STRING( pev->model ) );
	UTIL_SetSize( pev, Vector( -12, -12, 0 ), Vector( 12, 12, 24 ) );
	if( pev->health == 0 )
		pev->health = gSkillData.headcrabHealth;
	pev->solid = SOLID_SLIDEBOX;
	pev->movetype = MOVETYPE_STEP;
	m_bloodColor = BLOOD_COLOR_YELLOW;
	pev->effects = 0;
	pev->view_ofs = Vector( 0, 0, 20 );
	m_flFieldOfView = 0.5f;
	m_MonsterState = MONSTERSTATE_NONE;
	m_flScheduleDeadline = gpGlobals->time + 20;
	m_fPrimed = FALSE;
	m_fDetonated = FALSE;
	m_fPickupInProgress = FALSE;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	EHANDLE self;
	self = this;
	MonsterInit();
	if( generation == SvenShockRifleEffectsGeneration() && UTIL_IsValidEntity( self.Get() ) &&
		CBaseEntity::Instance( self.Get() ) == this )
		SetUse( &CSvenShockRoach::PickupUse );
}

void CSvenShockRoach::PickupUse( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE type, float value )
{
	if( !activator || m_fPickupInProgress || m_fDetonated || pev->deadflag != DEAD_NO ||
		!( pev->flags & FL_ONGROUND ) )
		return;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	EHANDLE self, user;
	self = this;
	user = activator;
	const auto selfValid = [&]() -> BOOL
	{
		return generation == SvenShockRifleEffectsGeneration() &&
			UTIL_IsValidEntity( self.Get() ) && CBaseEntity::Instance( self.Get() ) == this;
	};
	const auto contextValid = [&]() -> BOOL
	{
		return selfValid() && UTIL_IsValidEntity( user.Get() ) &&
			CBaseEntity::Instance( user.Get() ) == activator;
	};
	if( !contextValid() || !activator->IsPlayer() || !contextValid() )
		return;
	CBasePlayer *player = static_cast<CBasePlayer *>( activator );
	if( player->m_pActiveItem )
	{
		EHANDLE active;
		active = player->m_pActiveItem;
		if( UTIL_IsValidEntity( active.Get() ) &&
			CBaseEntity::Instance( active.Get() ) == player->m_pActiveItem &&
			player->m_pActiveItem->m_bExclusiveHold )
			return;
	}
	m_fPickupInProgress = TRUE;
	const BOOL granted = SvenTryGiveNewWeapon( player, "weapon_shockrifle" );
	if( !selfValid() )
		return;
	m_fPickupInProgress = FALSE;
	if( granted && contextValid() )
	{
		m_fPickupInProgress = TRUE;
		SetUse( NULL );
		UTIL_Remove( this );
	}
}

int CSvenShockRoach::ObjectCaps()
{
	return FCAP_IMPULSE_USE | FCAP_ACROSS_TRANSITION;
}

int CSvenShockRoach::Classify()
{
	return CLASS_ALIEN_PREY;
}

Vector CSvenShockRoach::Center()
{
	return pev->origin + Vector( 0, 0, 6 );
}

Vector CSvenShockRoach::BodyTarget( const Vector &source )
{
	return Center();
}

void CSvenShockRoach::SetYawSpeed()
{
	pev->yaw_speed = 270;
}

BOOL CSvenShockRoach::CheckRangeAttack1( float dot, float distance )
{
	return (pev->flags & FL_ONGROUND) && std::isfinite( dot ) &&
		std::isfinite( distance ) && distance <= 256 && static_cast<double>( dot ) >= 0.65;
}

BOOL CSvenShockRoach::CheckRangeAttack2( float dot, float distance )
{
	return FALSE;
}

void CSvenShockRoach::HandleAnimEvent( MonsterEvent_t *event )
{
	if( event->event != 2 )
	{
		CBaseMonster::HandleAnimEvent( event );
		return;
	}
	const float now = gpGlobals->time;
	if( !ShockRoachFiniteVector( pev->origin ) || !ShockRoachFiniteVector( pev->angles ) ||
		!std::isfinite( now ) || !std::isfinite( now + 2 ) )
		return;
	Vector origin = pev->origin + Vector( 0, 0, 1 );
	if( !ShockRoachFiniteVector( origin ) )
		return;
	EHANDLE self;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	self = this;
	const auto exists = [&]() -> BOOL
	{
		return generation == SvenShockRifleEffectsGeneration() &&
			UTIL_IsValidEntity( self.Get() ) && CBaseEntity::Instance( self.Get() ) == this;
	};
	pev->flags &= ~FL_ONGROUND;
	UTIL_SetOrigin( pev, origin );
	if( !exists() )
		return;
	UTIL_MakeVectors( pev->angles );
	if( !exists() )
		return;
	Vector velocity;
	CBaseEntity *enemy = m_hEnemy;
	if( enemy && UTIL_IsValidEntity( enemy->edict() ) )
	{
		const Vector target = enemy->pev->origin + enemy->pev->view_ofs;
		const float configuredGravity = CVAR_GET_FLOAT( "sv_gravity" );
		if( !exists() || !ShockRoachFiniteVector( target ) || !std::isfinite( configuredGravity ) )
			return;
		const float gravity = Q_max( configuredGravity, 1.0f );
		const float height = Q_max( target.z - origin.z, 16.0f );
		const double vertical = std::sqrt( 2.0 * gravity * height );
		const double inverseTime = gravity / vertical;
		velocity = Vector( static_cast<float>( (target.x - origin.x) * inverseTime ),
			static_cast<float>( (target.y - origin.y) * inverseTime ), static_cast<float>( vertical ) );
		const double speed = std::sqrt( static_cast<double>( velocity.x ) * velocity.x +
			static_cast<double>( velocity.y ) * velocity.y + static_cast<double>( velocity.z ) * velocity.z );
		if( speed > 650 )
			velocity = velocity * static_cast<float>( 650 / speed );
	}
	else
	{
		velocity = Vector( gpGlobals->v_forward.x, gpGlobals->v_forward.y, gpGlobals->v_up.z ) * 350;
	}
	if( !ShockRoachFiniteVector( velocity ) || !exists() )
		return;
	const int sound = RANDOM_LONG( 0, 1 );
	if( !exists() )
		return;
	EMIT_SOUND_DYN( edict(), CHAN_VOICE, shockRoachJumpSounds[sound == 1 ? 1 : 0], 1, 2, 0, 100 );
	if( !exists() )
		return;
	pev->velocity = velocity;
	m_flNextAttack = now + 2;
}

void CSvenShockRoach::IdleSound()
{
	const unsigned generation = SvenShockRifleEffectsGeneration();
	EHANDLE self;
	self = this;
	const int selected = RANDOM_LONG( 0, ARRAYSIZE( shockRoachIdleSounds ) - 1 );
	if( generation != SvenShockRifleEffectsGeneration() || !UTIL_IsValidEntity( self.Get() ) ||
		CBaseEntity::Instance( self.Get() ) != this || selected < 0 ||
		static_cast<unsigned>( selected ) >= ARRAYSIZE( shockRoachIdleSounds ) )
		return;
	EMIT_SOUND_DYN( edict(), CHAN_VOICE, shockRoachIdleSounds[selected], 1, 1.5f, 0, 100 );
}

void CSvenShockRoach::PainSound()
{
	EMIT_SOUND_DYN( edict(), CHAN_VOICE, "shockroach/shock_flinch.wav", 1, 1.5f, 0, 100 );
}

void CSvenShockRoach::AlertSound()
{
	EMIT_SOUND_DYN( edict(), CHAN_VOICE, "shockroach/shock_walk.wav", 1, 1.5f, 0, 100 );
}

void CSvenShockRoach::DeathSound()
{
	EMIT_SOUND_DYN( edict(), CHAN_VOICE, "shockroach/shock_die.wav", 1, 1.5f, 0, 100 );
}

void CSvenShockRoach::PrescheduleThink()
{
	if( m_MonsterState != MONSTERSTATE_COMBAT )
		return;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	EHANDLE self;
	self = this;
	const float roll = RANDOM_FLOAT( 0, 5 );
	if( generation == SvenShockRifleEffectsGeneration() && UTIL_IsValidEntity( self.Get() ) &&
		CBaseEntity::Instance( self.Get() ) == this && std::isfinite( roll ) && roll < 0.1 )
		IdleSound();
}

void CSvenShockRoach::ChangeSchedule( Schedule_t *schedule )
{
	if( !schedule )
		return;
	if( schedule == shockRoachDetonateSchedule )
		Prime();
	CBaseMonster::ChangeSchedule( schedule );
}

void CSvenShockRoach::StartTask( Task_t *task )
{
	if( task->iTask == TASK_SHOCKROACH_WAIT_FOR_LANDING )
		return;
	if( task->iTask == TASK_RANGE_ATTACK1 || task->iTask == TASK_SHOCKROACH_DETONATE )
	{
		m_IdealActivity = ACT_RANGE_ATTACK1;
		if( task->iTask == TASK_SHOCKROACH_DETONATE )
		{
			Prime();
			SetTouch( &CSvenShockRoach::DetonateTouch );
		}
		else
			SetTouch( &CSvenShockRoach::LeapTouch );
		EMIT_SOUND_DYN( edict(), CHAN_WEAPON, shockRoachJumpSounds[0], 1, 2, 0, 100 );
		return;
	}
	CBaseMonster::StartTask( task );
}

void CSvenShockRoach::RunTask( Task_t *task )
{
	if( task->iTask == TASK_SHOCKROACH_WAIT_FOR_LANDING )
	{
		if( !FNullEnt( pev->groundentity ) || ( pev->flags & FL_ONGROUND ) )
			TaskComplete();
		return;
	}
	if( task->iTask == TASK_SHOCKROACH_DETONATE )
	{
		if( pev->velocity.z < 0 )
			Killed( NULL, GIB_NEVER );
		return;
	}
	if( task->iTask == TASK_RANGE_ATTACK1 || task->iTask == TASK_RANGE_ATTACK2 )
	{
		if( m_fSequenceFinished )
		{
			TaskComplete();
			SetTouch( NULL );
			m_IdealActivity = ACT_IDLE;
		}
		return;
	}
	CBaseMonster::RunTask( task );
}

void CSvenShockRoach::LeapTouch( CBaseEntity *other )
{
	if( !other || !other->pev->takedamage )
		return;
	EHANDLE self, target;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	self = this;
	target = other;
	const auto exists = [&]() -> BOOL
	{
		return generation == SvenShockRifleEffectsGeneration() &&
			UTIL_IsValidEntity( self.Get() ) && CBaseEntity::Instance( self.Get() ) == this &&
			UTIL_IsValidEntity( target.Get() ) && CBaseEntity::Instance( target.Get() ) == other;
	};
	if( !exists() )
		return;
	const int classification = other->Classify();
	if( !exists() || classification == Classify() )
		return;
	SetTouch( NULL );
	if( pev->flags & FL_ONGROUND )
		return;
	EMIT_SOUND_DYN( edict(), CHAN_WEAPON, "shockroach/shock_bite.wav", 1, 2, 0, 100 );
	if( !exists() )
		return;
	const float damage = gSkillData.headcrabDmgBite;
	if( std::isfinite( damage ) && damage > 0 )
		other->TakeDamage( pev, pev, damage, DMG_SLASH );
}

Schedule_t *CSvenShockRoach::GetScheduleOfType( int type )
{
	if( type == SCHED_RANGE_ATTACK1 )
		return shockRoachAttackSchedule;
	if( type == SCHED_DIE )
	{
		if( m_fPrimed )
			return shockRoachDetonateSchedule;
		if( FNullEnt( pev->groundentity ) && !(pev->flags & FL_ONGROUND) )
			return shockRoachThrowDieSchedule;
	}
	if( std::isfinite( gpGlobals->time ) && std::isfinite( m_flScheduleDeadline ) &&
		gpGlobals->time >= m_flScheduleDeadline )
		return CBaseMonster::GetScheduleOfType( SCHED_DIE );
	return CBaseMonster::GetScheduleOfType( type );
}

void CSvenShockRoach::Prime()
{
	if( !m_fDetonated )
		m_fPrimed = TRUE;
}

BOOL CSvenShockRoach::IsPrimed() const
{
	return m_fPrimed;
}

void CSvenShockRoach::Killed( entvars_t *attacker, int gib )
{
	if( m_fDetonated )
		return;
	if( m_fPrimed )
		Detonate( attacker, NULL );
	else
		CBaseMonster::Killed( attacker, gib );
}

void CSvenShockRoach::DetonateTouch( CBaseEntity *other )
{
	Detonate( NULL, other );
}

void CSvenShockRoach::Detonate( entvars_t *attacker, CBaseEntity *other )
{
	if( m_fDetonated || !ShockRoachFiniteVector( pev->origin ) || !std::isfinite( gpGlobals->time ) )
		return;
	EHANDLE self, target, owner, killer;
	const unsigned generation = SvenShockRifleEffectsGeneration();
	self = this;
	target = other;
	owner.Set( UTIL_IsValidEntity( pev->owner ) ? pev->owner : NULL );
	killer.Set( attacker ? ENT( attacker ) : NULL );
	const Vector origin = pev->origin;
	const auto exists = [&]() -> BOOL
	{
		return generation == SvenShockRifleEffectsGeneration() &&
			UTIL_IsValidEntity( self.Get() ) && CBaseEntity::Instance( self.Get() ) == this;
	};
	if( !exists() )
		return;
	m_fDetonated = TRUE;
	pev->modelindex = 0;
	pev->takedamage = DAMAGE_NO;
	SetTouch( NULL );
	SetUse( NULL );
	SetThink( &CBaseEntity::SUB_Remove );
	pev->nextthink = gpGlobals->time + 0.1f;
	const float directDamage = CVAR_GET_FLOAT( "sk_shockroach_dmg_xpl_touch" );
	const float splashDamage = CVAR_GET_FLOAT( "sk_shockroach_dmg_xpl_splash" );
	if( !exists() )
		return;
	if( UTIL_IsValidEntity( target.Get() ) && CBaseEntity::Instance( target.Get() ) == other &&
		other->pev->takedamage != DAMAGE_NO && std::isfinite( directDamage ) && directDamage > 0 )
	{
		const int classification = other->Classify();
		if( !exists() )
			return;
		if( UTIL_IsValidEntity( target.Get() ) && CBaseEntity::Instance( target.Get() ) == other &&
			classification != Classify() )
		{
			entvars_t *source = UTIL_IsValidEntity( owner.Get() ) ? VARS( owner.Get() ) : NULL;
			other->TakeDamage( pev, source, directDamage, DMG_NEVERGIB | DMG_SHOCK );
		}
	}
	if( !exists() )
		return;
	if( std::isfinite( splashDamage ) && splashDamage > 0 && std::isfinite( splashDamage * 2.5f ) )
	{
		entvars_t *source = UTIL_IsValidEntity( owner.Get() ) ? VARS( owner.Get() ) : NULL;
		::RadiusDamage( origin, pev, source, splashDamage, splashDamage * 2.5f,
			CLASS_NONE, DMG_NEVERGIB | DMG_SHOCK );
	}
	if( !exists() )
		return;
	if( gmsgSRDetonate )
	{
		MESSAGE_BEGIN( MSG_PVS, gmsgSRDetonate, origin );
		for( unsigned axis = 0; axis < 3; ++axis )
		{
			int bits;
			const float coordinate = origin[axis];
			memcpy( &bits, &coordinate, sizeof( bits ) );
			WRITE_LONG( bits );
		}
		WRITE_BYTE( 64 );
		MESSAGE_END();
	}
	if( !exists() )
		return;
	entvars_t *source = UTIL_IsValidEntity( killer.Get() ) ? VARS( killer.Get() ) : NULL;
	CBaseMonster::Killed( source, GIB_NEVER );
}
