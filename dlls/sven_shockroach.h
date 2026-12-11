#ifndef SVEN_SHOCKROACH_H
#define SVEN_SHOCKROACH_H

class CSvenShockRoach : public CBaseMonster
{
public:
	void Spawn();
	void Precache();
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];
	int ObjectCaps();
	int Classify();
	Vector Center();
	Vector BodyTarget( const Vector &source );
	void SetYawSpeed();
	BOOL CheckRangeAttack1( float dot, float distance );
	BOOL CheckRangeAttack2( float dot, float distance );
	void HandleAnimEvent( MonsterEvent_t *event );
	void IdleSound();
	void AlertSound();
	void PainSound();
	void DeathSound();
	void PrescheduleThink();
	void RunTask( Task_t *task );
	void StartTask( Task_t *task );
	void EXPORT LeapTouch( CBaseEntity *other );
	void EXPORT DetonateTouch( CBaseEntity *other );
	void EXPORT PickupUse( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE type, float value );
	void Killed( entvars_t *attacker, int gib );
	void Prime();
	BOOL IsPrimed() const;
	void ChangeSchedule( Schedule_t *schedule );
	Schedule_t *GetScheduleOfType( int type );
	CUSTOM_SCHEDULES;

private:
	float m_flScheduleDeadline;
	BOOL m_fPrimed;
	BOOL m_fDetonated;
	BOOL m_fPickupInProgress;
	void Detonate( entvars_t *attacker, CBaseEntity *other );
};

#endif
