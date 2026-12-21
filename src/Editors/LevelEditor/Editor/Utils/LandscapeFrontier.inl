#pragma once

// Project the outside contour along the growth axis. Keep the winning edge's
// original endpoints so repeated clipping never accumulates interpolation error.
namespace Frontier
{
	struct Span
	{
		Fvector A, B; // x runs along the border, z is outward distance.
		float Begin, End;

		double At(float T) const
		{
			return double(A.z) + (double(B.z) - A.z) * ((double(T) - A.x) / (double(B.x) - A.x));
		}

		Fvector Point(float T) const
		{
			if (T == A.x || T == B.x)
			{
				return T == A.x ? A : B;
			}
			Fvector P;
			P.lerp(A, B, (T - A.x) / (B.x - A.x));
			P.x = T;
			P.z = float(At(T));
			return P;
		}
	};

	using Outline = xr_vector<Span>;

	static void Emit(Outline& Out, const Span& S, float Begin, float End)
	{
		if (Begin >= End)
		{
			return;
		}
		if (!Out.empty() && Out.back().End == Begin &&
			Out.back().A.similar(S.A, .00001f) && Out.back().B.similar(S.B, .00001f))
		{
			Out.back().End = End;
			return;
		}
		Out.push_back({S.A, S.B, Begin, End});
	}

	// Merge two ordered, non-overlapping envelopes. Internal edges and holes
	// disappear. At a crossing each edge owns only its visible subinterval.
	static void Merge(Outline& Out, const Outline& Left, const Outline& Right)
	{
		Out.clear();
		u32 I = 0, J = 0;
		float T = -FLT_MAX;
		while (I < Left.size() || J < Right.size())
		{
			const Span* A = I < Left.size() ? &Left[I] : nullptr;
			const Span* B = J < Right.size() ? &Right[J] : nullptr;
			T = std::max(T, std::min(A ? A->Begin : FLT_MAX, B ? B->Begin : FLT_MAX));
			const bool HasA = A && A->Begin <= T;
			const bool HasB = B && B->Begin <= T;
			const float End = std::min(A ? (HasA ? A->End : A->Begin) : FLT_MAX,
				B ? (HasB ? B->End : B->Begin) : FLT_MAX);
			if (HasA && HasB)
			{
				const double D0 = A->At(T) - B->At(T);
				const double D1 = A->At(End) - B->At(End);
				if (D0 * D1 < 0)
				{
					const float Split = float(T + (double(End) - T) * D0 / (D0 - D1));
					Emit(Out, D0 > 0 ? *A : *B, T, Split);
					Emit(Out, D1 > 0 ? *A : *B, Split, End);
				}
				else
				{
					const bool Higher = D0 + D1 > 0 || (D0 + D1 == 0 &&
						A->Point(T).y + A->Point(End).y >= B->Point(T).y + B->Point(End).y);
					Emit(Out, Higher ? *A : *B, T, End);
				}
			}
			else
			{
				Emit(Out, HasA ? *A : *B, T, End);
			}
			T = End;
			I += A && A->End == T;
			J += B && B->End == T;
		}
	}

	class Contour
	{
		// Binary reduction reuses scratch storage even on large decompiled maps.
		Outline Levels[32];
		Outline Current, Scratch;

		void Combine(Outline& Level)
		{
			Merge(Scratch, Current, Level);
			Scratch.swap(Current);
			Level.clear();
		}

	public:
		void Insert(Fvector A, Fvector B)
		{
			if (A.x == B.x)
			{
				return;
			}
			if (A.x > B.x)
			{
				std::swap(A, B);
			}
			Current.clear();
			Current.push_back({A, B, A.x, B.x});
			for (auto& Level : Levels)
			{
				if (Level.empty())
				{
					Level.swap(Current);
					break;
				}
				Combine(Level);
			}
		}

		const Outline& Finish()
		{
			Current.clear();
			for (auto& Level : Levels)
			{
				if (!Level.empty())
				{
					Combine(Level);
				}
			}
			return Current;
		}
	};

	enum class Status { Ok, Invalid, Budget, Empty };
	constexpr u32 VertexLimit = 60000;

	struct Strip
	{
		xr_vector<Fvector> Vertices;
		xr_vector<st_Face> Faces;
		u32 Runs = 0;
		u32 Rows = 0;

		void Triangle(u32 A, u32 B, u32 C)
		{
			st_Face Face{};
			Face.pv[0].pindex = Face.pv[0].vmref = A;
			Face.pv[1].pindex = Face.pv[1].vmref = B;
			Face.pv[2].pindex = Face.pv[2].vmref = C;
			Faces.push_back(Face);
		}
	};

	static Status Build(CSceneObject* Source, int Edge, float Distance, float Spacing, Strip& Out)
	{
		if (Edge < 0 || Edge > 3 || !(Distance >= .1f && Distance <= 500.f && Spacing >= .25f && Spacing <= 16.f))
		{
			return Status::Invalid;
		}
		const int Axis = Edge < 2 ? 0 : 2;
		const int Along = 2 - Axis;
		const float Sign = Edge % 2 ? 1.f : -1.f;
		Contour Border;
		for (auto* Mesh : Source->GetReference()->Meshes())
		{
			xr_vector<Fvector> Points(Mesh->GetVCount());
			for (u32 I = 0; I < Points.size(); ++I)
			{
				Fvector P;
				P.mul(Mesh->GetVertices()[I], Source->GetScale());
				if (!(fabsf(P.x) < 100000.f && fabsf(P.y) < 100000.f && fabsf(P.z) < 100000.f))
				{
					return Status::Invalid;
				}
				Points[I].set(P[Along], P.y, Sign * P[Axis]);
			}
			for (u32 I = 0; I < Mesh->GetFCount(); ++I)
			{
				const auto& Face = Mesh->GetFaces()[I];
				for (int K = 0; K < 3; ++K)
				{
					const auto& A = Points[Face.pv[K].pindex];
					const auto& B = Points[Face.pv[(K + 1) % 3].pindex];
					const auto& C = Points[Face.pv[(K + 2) % 3].pindex];
					const double Cross = (double(B.x) - A.x) * (double(C.z) - A.z) - (double(B.z) - A.z) * (double(C.x) - A.x);
					if ((B.x > A.x && Cross <= 0) || (B.x < A.x && Cross >= 0))
					{
						Border.Insert(A, B);
					}
				}
			}
		}

		const auto& Parts = Border.Finish();
		const u32 Rows = u32(ceilf(Distance / Spacing));
		const u32 Stride = Rows + 1;
		Out.Rows = Rows;
		const bool Reverse = (Axis == 0) == (Sign > 0);
		Fvector Last{};
		for (const Span& Part : Parts)
		{
			const Fvector A = Part.Point(Part.Begin);
			const Fvector B = Part.Point(Part.End);
			const float Length = hypotf(B.x - A.x, B.z - A.z);
			const u32 Steps = std::max(1u, u32(ceilf(Length / Spacing)));
			const bool Joined = !Out.Vertices.empty() && Last.x == A.x && Last.similar(A, .0001f);
			if (Out.Vertices.size() + u64(Steps + !Joined) * Stride > VertexLimit)
			{
				return Status::Budget;
			}
			Out.Runs += !Joined;
			for (u32 Column = Joined ? 1 : 0; Column <= Steps; ++Column)
			{
				Fvector P;
				P.lerp(A, B, float(Column) / Steps);
				if (Column == Steps)
				{
					P = B;
				}
				if (Column && P.x <= Last.x)
				{
					continue;
				}
				for (u32 Row = 0; Row <= Rows; ++Row)
				{
					Fvector V;
					V[Along] = P.x;
					V.y = P.y;
					V[Axis] = Sign * (P.z + Distance * (float(Row) / Rows));
					const u32 N = u32(Out.Vertices.size());
					Out.Vertices.push_back(V);
					if (Column && Row)
					{
						const u32 Base = N - Stride - 1;
						const u32 First = Reverse ? N - 1 : N - Stride;
						const u32 Second = Reverse ? N - Stride : N - 1;
						Out.Triangle(Base, First, Second);
						Out.Triangle(Second, First, N);
					}
				}
				Last = P;
			}
		}
		return Out.Faces.empty() ? Status::Empty : Status::Ok;
	}
}
