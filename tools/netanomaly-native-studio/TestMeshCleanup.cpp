#include <algorithm>
#include <cassert>
#include <cstdint>
#include <map>
#include <vector>

using u32 = uint32_t;
template<class T> using xr_vector = std::vector<T>;
struct st_Face { int Id; };
struct Fvector { int Corner; };

#include "../../src/Editors/xrECore/Editor/MeshCleanup.inl"

int main()
{
	st_Face Faces[] = {{0}, {1}, {2}, {3}, {4}, {5}, {6}};
	u32 Groups[] = {7, 8, 9, 10, 11, 12, 13};
	Fvector Normals[21];
	for (int I = 0; I < 21; ++I)
	{
		Normals[I].Corner = I;
	}
	std::map<int, std::vector<int>> Materials{{1, {0, 1, 3, 5}}, {2, {2, 4, 6}}};
	const std::vector<bool> Skip = {false, true, true, false, true, false, false};
	const auto Count = MeshCleanup::Compact(Faces, 7, Groups, Normals, Materials, Skip);
	assert(Count == 4);
	assert(Materials[1] == std::vector<int>({0, 1, 2}));
	assert(Materials[2] == std::vector<int>({3}));
	const int Original[] = {0, 3, 5, 6};
	for (u32 I = 0; I < Count; ++I)
	{
		assert(Faces[I].Id == Original[I]);
		assert(Groups[I] == u32(Original[I] + 7));
		for (int K = 0; K < 3; ++K)
		{
			assert(Normals[I * 3 + K].Corner == Original[I] * 3 + K);
		}
	}
	const std::vector<unsigned char> Next = {1, 0, 1, 0};
	assert(MeshCleanup::Compact(Faces, Count, Groups, nullptr, Materials, Next) == 2);
	assert(Materials[1] == std::vector<int>({0}));
	assert(Materials[2] == std::vector<int>({1}));
	assert(Faces[0].Id == 3 && Faces[1].Id == 6);
}
