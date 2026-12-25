#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <vector>

// The undo storage is independent of the renderer and platform allocator.
using u8 = uint8_t;
using u32 = uint32_t;
template<class T> using xr_vector = std::vector<T>;

struct CTerrainData
{
	u32 Resolution;
	xr_vector<float> Heights;
	xr_vector<u8> Weights, Grass;

	explicit CTerrainData(u32 N) : Resolution(N), Heights(N * N), Weights(N * N * 4), Grass(N * N) {}
	const u8* W(u32 X, u32 Z) const { return &Weights[(Z * Resolution + X) * 4]; }
};
#include "../../src/Editors/TerrainEditor/TerrainHistory.h"

int main()
{
	CTerrainData Grid(2049);
	TerrainHistory History;
	u32 Dirty = 0;
	auto Mark = [&](u32 X, u32 Z, u32 Right, u32 Bottom)
	{
		assert(X <= Right && Z <= Bottom && Right < Grid.Resolution && Bottom < Grid.Resolution);
		++Dirty;
	};
	const u32 Id = 1024 * Grid.Resolution + 1024;
	const size_t Full = Grid.Heights.size() * sizeof(float) + Grid.Weights.size() + Grid.Grass.size();
	using Clock = std::chrono::steady_clock;
	const auto Start = Clock::now();
	{
		auto Snapshot = Grid;
		assert(Snapshot.Grass[Id] == 0);
		std::printf("Full grid copy: %zu bytes, %lld us\n", Full,
			(long long)std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - Start).count());
	}
	const auto Begin = Clock::now();
	History.Begin(Grid);
	for (u32 Z = 1018; Z <= 1030; ++Z)
	{
		for (u32 X = 1018; X <= 1030; ++X)
		{
			History.Touch(Grid, X, Z);
			Grid.Heights[Z * Grid.Resolution + X] = 4;
		}
	}
	History.Finish();
	std::printf("13x13 stamp: %zu bytes of blocks, %lld us including edits\n", History.Bytes(),
		(long long)std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - Begin).count());
	assert(History.Bytes() < Full / 500);
	History.Move(Grid, false, Mark);
	assert(Dirty == 4 && !Grid.Heights[Id] && History.CanRedo());
	History.Move(Grid, true, Mark);
	assert(Dirty == 8 && Grid.Heights[Id] == 4);

	History.Begin(Grid);
	assert(History.Cover(Grid, 1024, 1024, 102));
	Grid.Weights[4 * Id] = 102;
	assert(!History.Cover(Grid, 1024, 1024, 102));
	assert(History.Cover(Grid, 1024, 1024, 160));
	assert(!History.Original(Grid, 1024, 1024)[0]);
	assert(!History.Original(Grid, 1023, 1024)[0]);
	History.Touch(Grid, 2048, 2048);
	Grid.Grass.back() = 204;
	History.Finish();
	History.Move(Grid, false, Mark);
	assert(!Grid.Grass.back() && !Grid.Weights[4 * Id] && Grid.Heights[Id] == 4);
	History.Move(Grid, true, Mark);
	assert(Grid.Grass.back() == 204 && Grid.Weights[4 * Id] == 102);
	History.Move(Grid, false, Mark);
	for (int I = 0; I < 30; ++I)
	{
		History.Begin(Grid);
		History.Touch(Grid, 0, 0);
		Grid.Heights.front() += 1;
		History.Finish();
	}
	assert(!History.CanRedo());
	int Steps = 0;
	while (History.CanUndo())
	{
		History.Move(Grid, false, Mark);
		++Steps;
	}
	assert(Steps == 24 && Grid.Heights.front() == 6);
	History.Reset();
	assert(!History.Bytes() && !History.CanRedo());
	std::puts("Terrain history PASS");
}
