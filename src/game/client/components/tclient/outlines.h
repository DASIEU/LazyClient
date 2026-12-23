#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_OUTLINES_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_OUTLINES_H

#include <cstdint>
#include <vector>

#include <engine/graphics.h>

#include <game/client/component.h>

class CTile;
class CTeleTile;

class COutlines : public CComponent
{
public:
	enum
	{
		OUTLINE_COUNT = 6,
	};
	struct SOutlineConfig
	{
		int m_Enable[OUTLINE_COUNT] = {};
		int m_Width[OUTLINE_COUNT] = {};
		unsigned int m_Color[OUTLINE_COUNT] = {};

		bool operator==(const SOutlineConfig &Other) const = default;
	};

private:
	ivec2 m_MapDataSize;
	int *m_pMapData = nullptr;

	// Cached outline geometry. The quads are generated once per map/config
	// instead of evaluating neighbor lookups for every visible tile each frame.
	SOutlineConfig m_CachedConfig;
	bool m_CacheValid = false;
	ColorRGBA m_aColors[OUTLINE_COUNT] = {};
	std::vector<uint32_t> m_vTileQuadOffset;
	std::vector<IGraphics::CQuadItem> m_vQuads;
	std::vector<IGraphics::CQuadItem> m_aBatch[OUTLINE_COUNT];

	void InvalidateCache();
	void BuildCache();
	void EnsureCache();

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnMapLoad() override;
	void OnRender() override;
	~COutlines() override { delete[] m_pMapData; }
};

#endif
