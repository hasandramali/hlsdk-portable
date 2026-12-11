#ifndef SVEN_MAPCONFIG_H
#define SVEN_MAPCONFIG_H

#include <vector>
#include <memory>

class CBasePlayer;

struct SvenMapConfigRecord
{
	char fields[6][64];
};

class CSvenMapConfig
{
public:
	void Clear() { m_Records.reset(); }
	void Initialize( const char *mapName );
	static void InitializeSkillSettings( const char *mapName );
	bool LoadMap( const char *mapName );
	void Precache() const;
	void Apply( CBasePlayer *player ) const;

private:
	bool LoadFile( const char *path );
	void ApplyServerSettings() const;
	void ApplySkillSettings() const;
	std::shared_ptr<const std::vector<SvenMapConfigRecord> > m_Records;
};

#endif
