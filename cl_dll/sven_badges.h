#ifndef SVEN_CLIENT_BADGES_H
#define SVEN_CLIENT_BADGES_H

void SvenBadges_Reset( void );
void SvenBadges_ServerInfo( const void *message, int length );
void SvenBadges_ServerName( const void *message, int length );
void SvenBadges_Receive( const void *message, int length );
void SvenBadges_Validate( int player );

#endif
