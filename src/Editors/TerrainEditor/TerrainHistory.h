#pragma once

// A stroke captures each touched block once. Undo and redo exchange the
// saved pixels with the live grid, so no inverse copy of the map is needed.
class TerrainHistory
{
	static constexpr u32 Side = 32;
	static constexpr u32 Limit = 24;
	static constexpr size_t Budget = 256 * 1024 * 1024;

	struct Block
	{
		u32 X, Z, Width, Height;
		xr_vector<float> Heights;
		xr_vector<u8> Weights, Grass, Coverage;

		u32 Offset(u32 XPos, u32 ZPos) const
		{
			return (ZPos - Z) * Width + XPos - X;
		}

		size_t Cost() const
		{
			return sizeof(Block) + Heights.size() * sizeof(float) + Weights.size() + Grass.size();
		}

		void Capture(const CTerrainData& Data, u32 XPos, u32 ZPos)
		{
			X = XPos / Side * Side;
			Z = ZPos / Side * Side;
			Width = std::min(Side, Data.Resolution - X);
			Height = std::min(Side, Data.Resolution - Z);
			Heights.resize(Width * Height);
			Weights.resize(Width * Height * 4);
			Grass.resize(Width * Height);
			for (u32 Row = 0; Row < Height; ++Row)
			{
				const u32 Src = (Z + Row) * Data.Resolution + X;
				const u32 Dst = Row * Width;
				std::copy_n(Data.Heights.data() + Src, Width, Heights.data() + Dst);
				std::copy_n(Data.Weights.data() + Src * 4, Width * 4, Weights.data() + Dst * 4);
				std::copy_n(Data.Grass.data() + Src, Width, Grass.data() + Dst);
			}
		}

		void Exchange(CTerrainData& Data)
		{
			for (u32 Row = 0; Row < Height; ++Row)
			{
				const u32 Src = Row * Width;
				const u32 Dst = (Z + Row) * Data.Resolution + X;
				std::swap_ranges(Heights.data() + Src, Heights.data() + Src + Width, Data.Heights.data() + Dst);
				std::swap_ranges(Weights.data() + Src * 4, Weights.data() + (Src + Width) * 4, Data.Weights.data() + Dst * 4);
				std::swap_ranges(Grass.data() + Src, Grass.data() + Src + Width, Data.Grass.data() + Dst);
			}
		}
	};

	struct Stroke
	{
		xr_vector<Block> Blocks;
		size_t Bytes = 0;
	};

	xr_vector<Stroke> Past, Future;
	Stroke Pending;
	xr_vector<u32> Index;
	u32 Columns = 0;
	size_t Used = 0;

	u32 Slot(u32 X, u32 Z) const
	{
		return (Z / Side) * Columns + X / Side;
	}

	template<class F>
	void Transfer(CTerrainData& Data, xr_vector<Stroke>& From, xr_vector<Stroke>& To, F Invalidate)
	{
		if (From.empty())
		{
			return;
		}
		for (auto& Tile : From.back().Blocks)
		{
			Tile.Exchange(Data);
			Invalidate(Tile.X, Tile.Z, Tile.X + Tile.Width - 1, Tile.Z + Tile.Height - 1);
		}
		To.push_back(std::move(From.back()));
		From.pop_back();
	}

public:
	bool CanUndo() const { return !Past.empty() || !Pending.Blocks.empty(); }
	bool CanRedo() const { return !Future.empty() && Pending.Blocks.empty(); }
	size_t Bytes() const { return Used + Pending.Bytes; }

	void Reset()
	{
		Past.clear();
		Future.clear();
		Pending = Stroke{};
		Used = 0;
		Index.clear();
		Columns = 0;
	}

	void Begin(const CTerrainData& Data)
	{
		Finish();
		Columns = (Data.Resolution + Side - 1) / Side;
		Index.assign(Columns * Columns, 0);
	}

	void Touch(const CTerrainData& Data, u32 X, u32 Z)
	{
		auto& Id = Index[Slot(X, Z)];
		if (!Id)
		{
			Pending.Blocks.emplace_back();
			auto& Tile = Pending.Blocks.back();
			Tile.Capture(Data, X, Z);
			Pending.Bytes += Tile.Cost();
			Id = u32(Pending.Blocks.size());
		}
	}

	const u8* Original(const CTerrainData& Data, u32 X, u32 Z) const
	{
		const auto Id = Index[Slot(X, Z)];
		if (!Id)
		{
			return Data.W(X, Z);
		}
		const auto& Tile = Pending.Blocks[Id - 1];
		return Tile.Weights.data() + Tile.Offset(X, Z) * 4;
	}

	bool Cover(const CTerrainData& Data, u32 X, u32 Z, u8 Value)
	{
		if (!Value)
		{
			return false;
		}
		Touch(Data, X, Z);
		auto& Tile = Pending.Blocks[Index[Slot(X, Z)] - 1];
		if (Tile.Coverage.empty())
		{
			Tile.Coverage.resize(Tile.Width * Tile.Height, 0);
		}
		auto& Previous = Tile.Coverage[Tile.Offset(X, Z)];
		if (Value <= Previous)
		{
			return false;
		}
		Previous = Value;
		return true;
	}

	void Finish()
	{
		if (Pending.Blocks.empty())
		{
			return;
		}
		for (auto& Tile : Pending.Blocks)
		{
			xr_vector<u8>().swap(Tile.Coverage);
		}
		for (const auto& Entry : Future)
		{
			Used -= Entry.Bytes;
		}
		Future.clear();
		Used += Pending.Bytes;
		Past.push_back(std::move(Pending));
		Pending = Stroke{};
		while (Past.size() > Limit || (Used > Budget && Past.size() > 1))
		{
			Used -= Past.front().Bytes;
			Past.erase(Past.begin());
		}
	}

	template<class F>
	void Move(CTerrainData& Data, bool Redo, F Invalidate)
	{
		Finish();
		Transfer(Data, Redo ? Future : Past, Redo ? Past : Future, Invalidate);
	}
};
