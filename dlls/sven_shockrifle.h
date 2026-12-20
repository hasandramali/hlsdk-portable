#ifndef SVEN_SHOCKRIFLE_H
#define SVEN_SHOCKRIFLE_H

class CSvenShockRoach;

class CSvenShockRifle : public CBasePlayerWeapon
{
public:
	void Spawn();
	void Precache();
	int GetItemInfo( ItemInfo *info );
	int ObjectCaps() { return FCAP_IMPULSE_USE; }
	int iItemSlot() { return 4; }
	BOOL UseDecrement() { return FALSE; }
	int AddToPlayer( CBasePlayer *player );
	BOOL Deploy();
	void PrimaryAttack();
	void SecondaryAttack();
	void ItemPostFrame();
	void WeaponIdle();
	void Holster( int skiplocal = 0 );
	void UpdateOnRemove();
	StandaloneDropResult DropStandalone();
	int Save( CSave &save );
	int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];
	BOOL SpendCharges( int amount );
	BOOL DecayCharge();
	int Charges();

private:
	CBasePlayer *Owner();
	static BOOL Valid( EHANDLE &self, unsigned generation, const CSvenShockRifle *expected );
	void StopBeam();
	void PrimedOff();
	void Deplete();
	void FirePrimary();
	void RunSecondary();
	void FireSecondary();
	void FireBeam( const Vector &source );
	void TraceBeams( const Vector &source );
	CSvenShockRoach *CreateLivingDrop();
	CSvenShockRoach *BuildLivingDrop();
	enum { DROP_IDLE, DROP_CREATING, DROP_CANCELLED, DROP_COMMITTING, DROP_FINISHED };
	int m_iDropState;
	EHANDLE m_hOwner;
	EHANDLE m_hMuzzles[4];
	BOOL m_fPrimed;
	BOOL m_fDepleted;
	BOOL m_fPrimaryActive;
	BOOL m_fSecondaryActive;
	BOOL m_fSecondaryCancelled;
	BOOL m_fBeamActive;
	int m_iBeamState;
	int m_iArcSprite;
	float m_flDamageOverride;
	float m_flArmorRecharge;
	float m_flNextDecay;
	float m_flNextConsume;
	unsigned short m_usFire, m_usBeam;
};

#endif
