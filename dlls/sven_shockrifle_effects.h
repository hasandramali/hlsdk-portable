#ifndef SVEN_SHOCKRIFLE_EFFECTS_H
#define SVEN_SHOCKRIFLE_EFFECTS_H

class CBasePlayerWeapon;
class CSprite;
class EHANDLE;

void SvenResetShockRifleEffects();
unsigned SvenShockRifleEffectsGeneration();
void SvenPrecacheShockRifleEffects();
void SvenShockRifleLowChargeEffects( CBasePlayerWeapon *weapon );
void SvenShockRifleAreaHit( CBasePlayerWeapon *weapon, const Vector &impactOrigin,
	edict_t *ignoredEntity, float strength, int spriteIndex );
CSprite *SvenCreateShockRifleMuzzleSprite( CBasePlayerWeapon *weapon, int attachment );
BOOL SvenEnsureShockRifleMuzzleSprites( CBasePlayerWeapon *weapon, EHANDLE ( &sprites )[4] );
void SvenRemoveShockRifleMuzzleSprites( EHANDLE ( &sprites )[4] );

#endif
