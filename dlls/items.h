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
#pragma once
#if !defined(ITEMS_H)
#define ITEMS_H

class CItem : public CBaseEntity
{
public:
	CItem() : m_fPickupInProgress( FALSE ) {}
	void Spawn( void );
	virtual int Restore( CRestore &restore );
	CBaseEntity *Respawn( void );
	void EXPORT ItemTouch( CBaseEntity *pOther );
	void EXPORT Materialize( void );
	virtual BOOL MyTouch( CBasePlayer *pPlayer )
	{
		return FALSE;
	};

private:
	BOOL m_fPickupInProgress;
};

class CItemVital : public CItem
{
public:
	CItemVital() : m_iHealthCap( 0 ) {}
	void KeyValue( KeyValueData *pkvd );
	virtual int Save( CSave &save );
	virtual int Restore( CRestore &restore );
	static TYPEDESCRIPTION m_SaveData[];

protected:
	const char *PickupModel( const char *standard, const char *classic ) const;
	int m_iHealthCap;
};
#endif // ITEMS_H
