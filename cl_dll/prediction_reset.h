#ifndef SVEN_PREDICTION_RESET_H
#define SVEN_PREDICTION_RESET_H

#include <cstring>
#include <new>

template<class Entity>
void HUD_ResetPredictionEntity( Entity &entity )
{
	entity.~Entity();
	std::memset( static_cast<void *>( &entity ), 0, sizeof( entity ) );
	::new ( static_cast<void *>( &entity ) ) Entity;
}

#endif
