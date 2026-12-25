#pragma once

// Face indices in surface lists refer to the original mesh. Remap once after
// compaction, keeping corner normals and smoothing groups in the same order.
namespace MeshCleanup
{
	template<class Removed, class Surfaces>
	u32 Compact(st_Face* Faces, u32 Count, u32* Groups, Fvector* Normals, Surfaces& Materials, const Removed& Skip)
	{
		xr_vector<int> NewIndex(Count, -1);
		u32 Kept = 0;
		for (u32 I = 0; I < Count; ++I)
		{
			if (Skip[I])
			{
				continue;
			}
			NewIndex[I] = int(Kept);
			if (I != Kept)
			{
				Faces[Kept] = Faces[I];
				Groups[Kept] = Groups[I];
				if (Normals)
				{
					std::copy_n(Normals + I * 3, 3, Normals + Kept * 3);
				}
			}
			++Kept;
		}
		for (auto& Pair : Materials)
		{
			auto& Indices = Pair.second;
			size_t Written = 0;
			for (int Old : Indices)
			{
				if (Old >= 0 && u32(Old) < Count && NewIndex[Old] >= 0)
				{
					Indices[Written++] = NewIndex[Old];
				}
			}
			Indices.resize(Written);
		}
		return Kept;
	}
}
