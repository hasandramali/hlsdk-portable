#ifndef SVEN_WEAPON_GRANT_H
#define SVEN_WEAPON_GRANT_H

class CBasePlayer;

void SvenResetWeaponGrants();
BOOL SvenTryGiveNewWeapon( CBasePlayer *player, const char *className );

#endif
