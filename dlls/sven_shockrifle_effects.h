#ifndef SVEN_SHOCKRIFLE_EFFECTS_H
#define SVEN_SHOCKRIFLE_EFFECTS_H

class CBasePlayerWeapon;
class CSprite;

void SvenResetShockRifleEffects();
void SvenShockRifleAreaHit( CBasePlayerWeapon *weapon, const Vector &impactOrigin,
	edict_t *ignoredEntity, float strength, int spriteIndex );
CSprite *SvenCreateShockRifleMuzzleSprite( CBasePlayerWeapon *weapon, int attachment );

#endif
