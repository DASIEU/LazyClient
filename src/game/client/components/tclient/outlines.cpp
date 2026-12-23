#include "outlines.h"

#include <algorithm>
#include <cmath>

#include <base/dbg.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/mapitems.h>

// The order of this is the order of priority for outlines
enum
{
	OUTLINE_NONE = 0,
	OUTLINE_UNFREEZE,
	OUTLINE_FREEZE,
	OUTLINE_TELE,
	OUTLINE_KILL,
	OUTLINE_SOLID,
};

enum class OutlineLayer
{
	GAME,
	FRONT,
	TELE
};

class COutLineLayer
{
private:
	CMapItemLayerTilemap *GetLayer(CGameClient *pThis) const
	{
		if(m_Type == OutlineLayer::GAME)
			return pThis->Layers()->GameLayer();
		if(m_Type == OutlineLayer::FRONT)
			return pThis->Layers()->FrontLayer();
		if(m_Type == OutlineLayer::TELE)
			return pThis->Layers()->TeleLayer();
		dbg_assert(false, "Invalid value for m_Type");
	}
	int GetLayerData(CGameClient *pThis) const
	{
		if(m_Type == OutlineLayer::GAME)
			return pThis->Layers()->GameLayer()->m_Data;
		if(m_Type == OutlineLayer::FRONT)
			return pThis->Layers()->FrontLayer()->m_Front;
		if(m_Type == OutlineLayer::TELE)
			return pThis->Layers()->TeleLayer()->m_Tele;
		dbg_assert(false, "Invalid value for m_Type");
	}

public:
	const OutlineLayer m_Type;
	void GetMeta(CGameClient *pThis, ivec2 &Size) const
	{
		Size = {0, 0};
		const auto *pLayer = GetLayer(pThis);
		if(!pLayer)
			return;
		const size_t TileSize = m_Type == OutlineLayer::TELE ? sizeof(CTeleTile) : sizeof(CTile);
		const int DataSize = pThis->Layers()->Map()->GetDataSize(GetLayerData(pThis));
		if(DataSize <= 0 || (size_t)DataSize < (size_t)pLayer->m_Width * (size_t)pLayer->m_Height * TileSize)
			return;
		Size = {pLayer->m_Width, pLayer->m_Height};
	}
	void SetData(CGameClient *pThis, int *pData, const ivec2 &Size) const
	{
		const auto *pLayer = GetLayer(pThis);
		const auto *pTiles = (CTile *)pThis->Layers()->Map()->GetData(GetLayerData(pThis));
		for(int y = 0; y < pLayer->m_Height; ++y)
		{
			for(int x = 0; x < pLayer->m_Width; ++x)
			{
				const int Index = y * pLayer->m_Width + x;
				const int IndexOut = y * Size.x + x;
				if(m_Type == OutlineLayer::TELE)
				{
					const auto &Tile = ((CTeleTile *)pTiles)[Index];
					if(Tile.m_Number != 0 && Tile.m_Type != 0)
						pData[IndexOut] = OUTLINE_TELE;
				}
				else
				{
					const auto Tile = pTiles[Index].m_Index;
					if(Tile == TILE_SOLID || Tile == TILE_NOHOOK)
						pData[IndexOut] = OUTLINE_SOLID;
					else if(Tile == TILE_FREEZE || Tile == TILE_DFREEZE || Tile == TILE_LFREEZE)
						pData[IndexOut] = OUTLINE_FREEZE;
					else if(Tile == TILE_UNFREEZE || Tile == TILE_DUNFREEZE || Tile == TILE_LUNFREEZE)
						pData[IndexOut] = OUTLINE_UNFREEZE;
					else if(Tile == TILE_DEATH)
						pData[IndexOut] = OUTLINE_KILL;
				}
			}
		}
	}
};

// The order of this determines order of priority into the one map (tele + freeze = tele)
static constexpr COutLineLayer OUTLINE_LAYERS[] = {{OutlineLayer::TELE}, {OutlineLayer::GAME}, {OutlineLayer::FRONT}};

void COutlines::InvalidateCache()
{
	m_CacheValid = false;
	m_vTileQuadOffset.clear();
	m_vQuads.clear();
	for(auto &Batch : m_aBatch)
		Batch.clear();
}

void COutlines::BuildCache()
{
	m_CachedConfig = {};
	m_CachedConfig.m_Enable[OUTLINE_SOLID] = g_Config.m_TcOutlineSolid;
	m_CachedConfig.m_Enable[OUTLINE_FREEZE] = g_Config.m_TcOutlineFreeze;
	m_CachedConfig.m_Enable[OUTLINE_UNFREEZE] = g_Config.m_TcOutlineUnfreeze;
	m_CachedConfig.m_Enable[OUTLINE_KILL] = g_Config.m_TcOutlineKill;
	m_CachedConfig.m_Enable[OUTLINE_TELE] = g_Config.m_TcOutlineTele;
	m_CachedConfig.m_Width[OUTLINE_SOLID] = g_Config.m_TcOutlineWidthSolid;
	m_CachedConfig.m_Width[OUTLINE_FREEZE] = g_Config.m_TcOutlineWidthFreeze;
	m_CachedConfig.m_Width[OUTLINE_UNFREEZE] = g_Config.m_TcOutlineWidthUnfreeze;
	m_CachedConfig.m_Width[OUTLINE_KILL] = g_Config.m_TcOutlineWidthKill;
	m_CachedConfig.m_Width[OUTLINE_TELE] = g_Config.m_TcOutlineWidthTele;
	m_CachedConfig.m_Color[OUTLINE_SOLID] = g_Config.m_TcOutlineColorSolid;
	m_CachedConfig.m_Color[OUTLINE_FREEZE] = g_Config.m_TcOutlineColorFreeze;
	m_CachedConfig.m_Color[OUTLINE_UNFREEZE] = g_Config.m_TcOutlineColorUnfreeze;
	m_CachedConfig.m_Color[OUTLINE_KILL] = g_Config.m_TcOutlineColorKill;
	m_CachedConfig.m_Color[OUTLINE_TELE] = g_Config.m_TcOutlineColorTele;
	for(int Type = 0; Type < OUTLINE_COUNT; Type++)
		m_aColors[Type] = color_cast<ColorRGBA>(ColorHSLA(m_CachedConfig.m_Color[Type], true));

	m_vQuads.clear();
	m_vTileQuadOffset.clear();
	m_CacheValid = true;

	if(!m_pMapData || m_MapDataSize.x <= 0 || m_MapDataSize.y <= 0)
		return;

	const float Scale = 32.0f;
	const int Width = m_MapDataSize.x;
	const int Height = m_MapDataSize.y;
	const size_t NumTiles = (size_t)Width * Height;
	m_vTileQuadOffset.assign(NumTiles + 1, 0);

	auto GetTile = [&](int x, int y) {
		x = std::clamp(x, 0, Width - 1);
		y = std::clamp(y, 0, Height - 1);
		return m_pMapData[y * Width + x];
	};

	for(int y = 0; y < Height; y++)
	{
		for(int x = 0; x < Width; x++)
		{
			const int Index = y * Width + x;
			m_vTileQuadOffset[Index] = (uint32_t)m_vQuads.size();

			const int Type = m_pMapData[Index];
			if(Type == OUTLINE_NONE || Type < 0 || Type >= OUTLINE_COUNT)
				continue;
			if(!m_CachedConfig.m_Enable[Type] || m_CachedConfig.m_Width[Type] <= 0)
				continue;
			const int OutlineWidth = m_CachedConfig.m_Width[Type];

			// Find neighbours
			const bool aNeighbors[8] = {
				GetTile(x - 1, y - 1) >= Type,
				GetTile(x - 0, y - 1) >= Type,
				GetTile(x + 1, y - 1) >= Type,
				GetTile(x - 1, y + 0) >= Type,
				GetTile(x + 1, y + 0) >= Type,
				GetTile(x - 1, y + 1) >= Type,
				GetTile(x + 0, y + 1) >= Type,
				GetTile(x + 1, y + 1) >= Type,
			};
			// Figure out edges
			IGraphics::CQuadItem aQuads[8];
			int NumQuads = 0;
			// Lone corners first
			if(!aNeighbors[0] && aNeighbors[1] && aNeighbors[3])
				aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale, OutlineWidth, OutlineWidth);
			if(!aNeighbors[2] && aNeighbors[1] && aNeighbors[4])
				aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - OutlineWidth, y * Scale, OutlineWidth, OutlineWidth);
			if(!aNeighbors[5] && aNeighbors[3] && aNeighbors[6])
				aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale + Scale - OutlineWidth, OutlineWidth, OutlineWidth);
			if(!aNeighbors[7] && aNeighbors[6] && aNeighbors[4])
				aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - OutlineWidth, y * Scale + Scale - OutlineWidth, OutlineWidth, OutlineWidth);
			// Top
			if(!aNeighbors[1])
				aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale, Scale, OutlineWidth);
			// Bottom
			if(!aNeighbors[6])
				aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale + Scale - OutlineWidth, Scale, OutlineWidth);
			// Left
			if(!aNeighbors[3])
			{
				if(aNeighbors[1] && aNeighbors[6])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale, OutlineWidth, Scale);
				else if(aNeighbors[6])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale + OutlineWidth, OutlineWidth, Scale - OutlineWidth);
				else if(aNeighbors[1])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale, OutlineWidth, Scale - OutlineWidth);
				else
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale + OutlineWidth, OutlineWidth, Scale - OutlineWidth * 2.0f);
			}
			// Right
			if(!aNeighbors[4])
			{
				if(aNeighbors[1] && aNeighbors[6])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - OutlineWidth, y * Scale, OutlineWidth, Scale);
				else if(aNeighbors[6])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - OutlineWidth, y * Scale + OutlineWidth, OutlineWidth, Scale - OutlineWidth);
				else if(aNeighbors[1])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - OutlineWidth, y * Scale, OutlineWidth, Scale - OutlineWidth);
				else
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - OutlineWidth, y * Scale + OutlineWidth, OutlineWidth, Scale - OutlineWidth * 2.0f);
			}
			if(NumQuads <= 0)
				continue;
			m_vQuads.insert(m_vQuads.end(), aQuads, aQuads + NumQuads);
		}
	}
	m_vTileQuadOffset[NumTiles] = (uint32_t)m_vQuads.size();
}

void COutlines::EnsureCache()
{
	SOutlineConfig Current = {};
	Current.m_Enable[OUTLINE_SOLID] = g_Config.m_TcOutlineSolid;
	Current.m_Enable[OUTLINE_FREEZE] = g_Config.m_TcOutlineFreeze;
	Current.m_Enable[OUTLINE_UNFREEZE] = g_Config.m_TcOutlineUnfreeze;
	Current.m_Enable[OUTLINE_KILL] = g_Config.m_TcOutlineKill;
	Current.m_Enable[OUTLINE_TELE] = g_Config.m_TcOutlineTele;
	Current.m_Width[OUTLINE_SOLID] = g_Config.m_TcOutlineWidthSolid;
	Current.m_Width[OUTLINE_FREEZE] = g_Config.m_TcOutlineWidthFreeze;
	Current.m_Width[OUTLINE_UNFREEZE] = g_Config.m_TcOutlineWidthUnfreeze;
	Current.m_Width[OUTLINE_KILL] = g_Config.m_TcOutlineWidthKill;
	Current.m_Width[OUTLINE_TELE] = g_Config.m_TcOutlineWidthTele;
	Current.m_Color[OUTLINE_SOLID] = g_Config.m_TcOutlineColorSolid;
	Current.m_Color[OUTLINE_FREEZE] = g_Config.m_TcOutlineColorFreeze;
	Current.m_Color[OUTLINE_UNFREEZE] = g_Config.m_TcOutlineColorUnfreeze;
	Current.m_Color[OUTLINE_KILL] = g_Config.m_TcOutlineColorKill;
	Current.m_Color[OUTLINE_TELE] = g_Config.m_TcOutlineColorTele;

	if(m_CacheValid && Current == m_CachedConfig)
		return;
	BuildCache();
}

void COutlines::OnMapLoad()
{
	if(m_pMapData)
	{
		delete[] m_pMapData;
		m_pMapData = nullptr;
	}
	InvalidateCache();
	m_MapDataSize = {0, 0};

	// Find valid layers and size
	std::vector<const COutLineLayer *> vValidOutlineLayers;
	for(const auto &Layer : OUTLINE_LAYERS)
	{
		ivec2 LayerSize;
		Layer.GetMeta(GameClient(), LayerSize);
		if(LayerSize.x <= 0 || LayerSize.y <= 0)
			continue;
		m_MapDataSize.x = std::max(m_MapDataSize.x, LayerSize.x);
		m_MapDataSize.y = std::max(m_MapDataSize.y, LayerSize.y);
		vValidOutlineLayers.push_back(&Layer);
	}
	if(m_MapDataSize.x <= 0 || m_MapDataSize.y <= 0)
		return;
	m_pMapData = new int[m_MapDataSize.x * m_MapDataSize.y](OUTLINE_NONE);

	// Do it
	for(const auto *pLayer : vValidOutlineLayers)
	{
		pLayer->SetData(GameClient(), m_pMapData, m_MapDataSize);
	}
}

void COutlines::OnRender()
{
	if(!m_pMapData)
		return;
	if(GameClient()->m_MapLayersBackground.m_OnlineOnly && Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(!g_Config.m_ClOverlayEntities && g_Config.m_TcOutlineEntities)
		return;
	if(!g_Config.m_TcOutline)
		return;

	EnsureCache();
	if(m_vQuads.empty())
		return;

	const float Scale = 32.0f;

	const CScreenRect ScreenRect = Graphics()->GetScreen();
	int StartX = (int)(ScreenRect.m_TopLeft.x / Scale) - 1;
	int StartY = (int)(ScreenRect.m_TopLeft.y / Scale) - 1;
	int EndX = (int)(ScreenRect.m_BottomRight.x / Scale) + 1;
	int EndY = (int)(ScreenRect.m_BottomRight.y / Scale) + 1;
	int MaxScale = 12;
	if(EndX - StartX > Graphics()->ScreenWidth() / MaxScale || EndY - StartY > Graphics()->ScreenHeight() / MaxScale)
	{
		int EdgeX = (EndX - StartX) - (Graphics()->ScreenWidth() / MaxScale);
		StartX += EdgeX / 2;
		EndX -= EdgeX / 2;
		int EdgeY = (EndY - StartY) - (Graphics()->ScreenHeight() / MaxScale);
		StartY += EdgeY / 2;
		EndY -= EdgeY / 2;
	}

	for(auto &Batch : m_aBatch)
		Batch.clear();

	const int Width = m_MapDataSize.x;
	const int Height = m_MapDataSize.y;
	for(int y = StartY; y < EndY; y++)
	{
		const int ClampedY = std::clamp(y, 0, Height - 1);
		const int RowBase = ClampedY * Width;
		for(int x = StartX; x < EndX; x++)
		{
			const int ClampedX = std::clamp(x, 0, Width - 1);
			const int Index = RowBase + ClampedX;
			const int Type = m_pMapData[Index];
			if(Type <= OUTLINE_NONE || Type >= OUTLINE_COUNT)
				continue;
			if(!m_CachedConfig.m_Enable[Type] || m_CachedConfig.m_Width[Type] <= 0)
				continue;
			std::vector<IGraphics::CQuadItem> &Batch = m_aBatch[Type];
			if(ClampedX == x && ClampedY == y)
			{
				const uint32_t Begin = m_vTileQuadOffset[Index];
				const uint32_t End = m_vTileQuadOffset[Index + 1];
				if(Begin != End)
					Batch.insert(Batch.end(), m_vQuads.begin() + Begin, m_vQuads.begin() + End);
				continue;
			}
			// The original code repeats border tiles outside the map with
			// clamped neighbor lookups, so out-of-bounds cells need the
			// dynamic path to stay pixel-identical.
			auto GetTile = [&](int tx, int ty) {
				tx = std::clamp(tx, 0, Width - 1);
				ty = std::clamp(ty, 0, Height - 1);
				return m_pMapData[ty * Width + tx];
			};
			const int OutlineWidth = m_CachedConfig.m_Width[Type];
			const bool aNeighbors[8] = {
				GetTile(x - 1, y - 1) >= Type,
				GetTile(x - 0, y - 1) >= Type,
				GetTile(x + 1, y - 1) >= Type,
				GetTile(x - 1, y + 0) >= Type,
				GetTile(x + 1, y + 0) >= Type,
				GetTile(x - 1, y + 1) >= Type,
				GetTile(x + 0, y + 1) >= Type,
				GetTile(x + 1, y + 1) >= Type,
			};
			if(!aNeighbors[0] && aNeighbors[1] && aNeighbors[3])
				Batch.emplace_back(x * Scale, y * Scale, OutlineWidth, OutlineWidth);
			if(!aNeighbors[2] && aNeighbors[1] && aNeighbors[4])
				Batch.emplace_back(x * Scale + Scale - OutlineWidth, y * Scale, OutlineWidth, OutlineWidth);
			if(!aNeighbors[5] && aNeighbors[3] && aNeighbors[6])
				Batch.emplace_back(x * Scale, y * Scale + Scale - OutlineWidth, OutlineWidth, OutlineWidth);
			if(!aNeighbors[7] && aNeighbors[6] && aNeighbors[4])
				Batch.emplace_back(x * Scale + Scale - OutlineWidth, y * Scale + Scale - OutlineWidth, OutlineWidth, OutlineWidth);
			if(!aNeighbors[1])
				Batch.emplace_back(x * Scale, y * Scale, Scale, OutlineWidth);
			if(!aNeighbors[6])
				Batch.emplace_back(x * Scale, y * Scale + Scale - OutlineWidth, Scale, OutlineWidth);
			if(!aNeighbors[3])
			{
				if(aNeighbors[1] && aNeighbors[6])
					Batch.emplace_back(x * Scale, y * Scale, OutlineWidth, Scale);
				else if(aNeighbors[6])
					Batch.emplace_back(x * Scale, y * Scale + OutlineWidth, OutlineWidth, Scale - OutlineWidth);
				else if(aNeighbors[1])
					Batch.emplace_back(x * Scale, y * Scale, OutlineWidth, Scale - OutlineWidth);
				else
					Batch.emplace_back(x * Scale, y * Scale + OutlineWidth, OutlineWidth, Scale - OutlineWidth * 2.0f);
			}
			if(!aNeighbors[4])
			{
				if(aNeighbors[1] && aNeighbors[6])
					Batch.emplace_back(x * Scale + Scale - OutlineWidth, y * Scale, OutlineWidth, Scale);
				else if(aNeighbors[6])
					Batch.emplace_back(x * Scale + Scale - OutlineWidth, y * Scale + OutlineWidth, OutlineWidth, Scale - OutlineWidth);
				else if(aNeighbors[1])
					Batch.emplace_back(x * Scale + Scale - OutlineWidth, y * Scale, OutlineWidth, Scale - OutlineWidth);
				else
					Batch.emplace_back(x * Scale + Scale - OutlineWidth, y * Scale + OutlineWidth, OutlineWidth, Scale - OutlineWidth * 2.0f);
			}
		}
	}

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	constexpr size_t MAX_QUADS_PER_DRAW = 2048;
	for(int Type = 1; Type < OUTLINE_COUNT; Type++)
	{
		const std::vector<IGraphics::CQuadItem> &Batch = m_aBatch[Type];
		if(Batch.empty())
			continue;
		Graphics()->SetColor(m_aColors[Type]);
		for(size_t Offset = 0; Offset < Batch.size(); Offset += MAX_QUADS_PER_DRAW)
		{
			const int Num = (int)std::min<size_t>(MAX_QUADS_PER_DRAW, Batch.size() - Offset);
			Graphics()->FlushVertices();
			Graphics()->QuadsDrawTL(Batch.data() + Offset, Num);
		}
	}
	Graphics()->QuadsEnd();
}
