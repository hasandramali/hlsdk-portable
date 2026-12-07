#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "weapons.h"
#include "player.h"

class CSvenUziAmmo : public CBasePlayerAmmo
{
public:
	const char *Model() const
	{
		return pev->model ? STRING( pev->model ) : "models/w_uzi_clip.mdl";
	}
	void Precache()
	{
		PRECACHE_MODEL( Model() );
		PRECACHE_SOUND( "items/9mmclip1.wav" );
	}
	void Spawn()
	{
		Precache();
		SET_MODEL( ENT( pev ), Model() );
		CBasePlayerAmmo::Spawn();
	}
	BOOL AddAmmo( CBaseEntity *other );
};

LINK_ENTITY_TO_CLASS( ammo_uziclip, CSvenUziAmmo )

BOOL CSvenUziAmmo::AddAmmo( CBaseEntity *other )
{
	if( !other || !other->IsPlayer() )
		return FALSE;
	EHANDLE pickup;
	pickup = this;
	if( ((CBasePlayer *)other)->GiveAmmo( 32, "9mm", _9MM_MAX_CARRY ) == -1 )
		return FALSE;
	if( UTIL_IsValidEntity( pickup.Get() ) && (CBaseEntity *)pickup == this )
		EMIT_SOUND( edict(), CHAN_ITEM, "items/9mmclip1.wav", 1, ATTN_NORM );
	return TRUE;
}
