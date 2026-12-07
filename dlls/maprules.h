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
#if !defined(MAPRULES_H)
#define MAPRULES_H

class CBasePlayer;

#define SF_PLAYEREQUIP_USEONLY 0x0001
#define SF_PLAYEREQUIP_TARGETCHECK 0x0002
#define SF_PLAYEREQUIP_REPLACE 0x0004
#define SF_PLAYEREQUIP_ALLOWDEFAULT 0x0008

BOOL UTIL_ApplySpawnEquipment( CBasePlayer *pPlayer );

#endif //MAPRULES_H

