// Paths are swept through a transported frame, with continuous bark UVs and tapered ends.
struct Growth
{
	Part Layers[4];
	u32 Colors[4] = {0x896445, 0x93ba58, 0xffdbdd, 0xffbb29};
	xr_string Maps[4];
};

void Sweep(Part& Mesh, const xr_vector<Fvector>& PathPoints, float Radius, float Taper, int Sides, float Furrow)
{
	Fvector U = Point(1, 0, 0);
	float Length = 0;
	for (size_t I = 0; I < PathPoints.size(); ++I)
	{
		float T = float(I) / (PathPoints.size() - 1);
		Fvector Axis = Fvector().sub(PathPoints[std::min(I + 1, PathPoints.size() - 1)], PathPoints[I ? I - 1 : 0]).normalize_safe();
		if (fabsf(U.dotproduct(Axis)) > .97f)
		{
			U = fabsf(Axis.y) < .8f ? Point(0, 1, 0) : Point(0, 0, 1);
		}
		auto V = Fvector().crossproduct(Axis, U).normalize_safe();
		U.crossproduct(V, Axis).normalize_safe();
		if (I)
		{
			Length += PathPoints[I].distance_to(PathPoints[I - 1]);
		}
		const float Base = Radius * (Taper + (1.f - Taper) * powf(1.f - T, 1.15f));
		for (int J = 0; J <= Sides; ++J)
		{
			float Angle = 6.283185f * (J % Sides) / Sides;
			float R = Base * (1.f + Furrow * (.54f * cosf(5 * Angle + T * 3) + .46f * sinf(9 * Angle - T * 4))) * (1.f + Furrow * 4 * expf(-21 * T));
			auto P = PathPoints[I];
			P.mad(U, cosf(Angle) * R).mad(V, sinf(Angle) * R);
			auto K = Mesh.Vertex(P, float(J) / Sides, Length / std::max(.03f, Radius * 6));
			if (J && I)
			{
				u32 Previous = K - Sides - 1;
				Mesh.Triangle(Previous - 1, Previous, K);
				Mesh.Triangle(Previous - 1, K, K - 1);
			}
			if ((!I || I == PathPoints.size() - 1) && J > 1 && J < Sides)
			{
				if (!I)
				{
					Mesh.Triangle(K - J, K, K - 1);
				}
				else
				{
					Mesh.Triangle(K - J, K - 1, K);
				}
			}
		}
	}
}

void Crown(const Plant& P, Random& Dice, Growth& Tree)
{
	Part& Wood = Tree.Layers[0];
	Part& Leaves = Tree.Layers[1];
	const float H = P.Height, Radius = P.Thickness * H;
	const bool Pine = P.Kind == 4, Willow = P.Kind == 5, Birch = P.Kind == 6;
	const char* Species = Pine ? "pine" : Willow	? "willow"
									  : Birch		? "birch"
									  : P.Kind == 7 ? "maple"
													: "oak";
	Tree.Maps[0] = xr_string("trees_lz\\") + Species + "_bark";
	Tree.Maps[1] = xr_string("trees_lz\\") + Species + (Pine ? "_needle" : "_leaf");
	if (P.Autumn)
	{
		Tree.Maps[1].clear();
	}
	Tree.Colors[0] = Birch ? 0xd4cbb6 : 0x82644b;
	Tree.Colors[1] = P.Autumn ? 0xd98928 : Pine ? 0x558568
									   : Willow ? 0x95b866
												: 0x597458;
	const auto Vertical = Point(0, 1, 0);
	const auto Lean = Radial(6.28f * Dice.Next());
	const float Phase = Dice.Next() * 6.f;
	const int Rings = 22;
	xr_vector<Fvector> Spine;
	for (int I = 0; I <= Rings; ++I)
	{
		const float T = float(I) / Rings;
		auto B = Along(Point(0, H * T, 0), Lean, H * P.Bend * T * T);
		B.mad(Radial(Phase + T * 10), H * T * P.Crook * (Pine ? .25f : 1.f));
		Spine.push_back(B);
	}
	Sweep(Wood, Spine, Radius, .025f, P.Sides, .18f);
	for (int I = 0; I < P.Roots; ++I)
	{
		auto Axis = Radial(I * 2.39996f + Dice.Signed() * .21f);
		float Span = Radius * (2.5f + 3 * Dice.Next());
		Sweep(Wood, {Along(Spine[0], Vertical, Radius * 1.52f), Along(Point(0, Radius * .32f, 0), Axis, Span * .44f), Along(Point(0, -Radius * .16f, 0), Axis, Span)}, Radius * .58f, .08f, 7, .1f);
	}
	auto Branch = [&](Fvector Base, Fvector Dir, float Span, float Lift, float Sag, float Noise)
	{
		xr_vector<Fvector> Line;
		for (int I = 0; I <= 6; ++I)
		{
			float T = I / 6.f;
			auto V = Along(Base, Dir, Span * T);
			V.y += Span * (T * Lift - Sag * T * T);
			V.mad(Radial(Dice.Next() * 6.28f), T * Span * Noise);
			Line.push_back(V);
		}
		return Line;
	};
	for (int I = 0; I < P.Branches; ++I)
	{
		const float Q = (I + .5f) / P.Branches;
		const float T = P.Clearance + Q * (1 - P.Clearance);
		const float Ring = T * Rings;
		int J = std::min(int(Ring), Rings - 1);
		auto Base = Fvector().lerp(Spine[J], Spine[J + 1], Ring - J);
		const float Angle = I * 2.39996f + Phase + Dice.Signed() * .32f;
		float Envelope = Pine ? 1 - Q * .91f : powf(1 - Q, .46f) * (.72f + .47f * sinf(Q * 3.14f));
		const float Span = H * P.Spread * Envelope * (.78f + Dice.Next() * .37f);
		auto Main = Branch(Base, Radial(Angle), Span, (P.Angle + Q * .45f + Dice.Signed() * .18f) * std::min(1.f, .48f / P.Spread), P.Sag, .085f);
		float Thick = Radius * (.13f + .27f * (1.f - Q));
		Sweep(Wood, Main, Thick, .065f, 8, .06f);
		for (int K = 0; K < P.Twigs; ++K)
		{
			const int Slot = 2 + int(K * 5.f / P.Twigs);
			const float Side = K % 2 ? 1.f : -1.f;
			float B = Angle + Side * (.47f + Dice.Next() * .94f);
			auto Secondary = Branch(Main[Slot], Radial(B), Span * (.29f + Dice.Next() * .32f), Pine ? .15f : .52f + Dice.Next() * .85f, P.Sag * .65f, .14f);
			Sweep(Wood, Secondary, Thick * .37f, .09f, 5, 0);
			for (int Fork = 0; Fork < P.Forks; ++Fork)
			{
				float C = B + Dice.Signed() * 1.94f;
				float Reach = H * P.Spread * (.12f + .23f * Dice.Next()) * (1.f - .5f * Q);
				auto Tip = Branch(Secondary[3 + (Fork % 4)], Radial(C), Reach, Pine ? .1f : Willow ? -.3f
																								   : .63f + Dice.Next(),
								  Willow ? 2.45f : P.Sag,
								  .11f);
				Sweep(Wood, Tip, Thick * .12f, .09f, 3, 0);
				Random LeafDice{u32(Dice.Next() * 4294967295.f)};
				for (int N = 0; N < P.Leaves; ++N)
				{
					float U = 1.5f + 4.49f * (N + LeafDice.Next()) / P.Leaves;
					auto Start = Fvector().lerp(Tip[int(U)], Tip[int(U) + 1], U - int(U));
					float A = C + N * 2.39996f + LeafDice.Signed() * .51f;
					float L = H * P.LeafSize * (.78f + .73f * LeafDice.Next()) * sqrtf(std::max(1.f, P.Spread / .32f));
					auto End = Along(Start, Radial(A), L);
					End.y += (LeafDice.Signed() * .65f + (Willow ? -1.6f : .26f)) * L;
					Ribbon(Leaves, Start, End, A, L * (Pine ? .116f : Willow ? .18f
																			 : .46f),
						   L * .17f,
						   Pine ? 2 : 3,
						   2,
						   LeafDice.Signed());
				}
			}
		}
	}
}

void Understory(const Plant& P, Random& Dice, Growth& Result)
{
	Part& Stem = Result.Layers[0];
	Part& Leaves = Result.Layers[1];
	const float H = P.Height;
	Result.Colors[0] = 0x899752;
	Result.Colors[1] = P.Autumn ? 0xc99c4a : 0x739c45;
	Result.Colors[3] = 0x96643e;
	for (int I = 0; I < P.Branches; ++I)
	{
		float A = I * 2.39996f + .2f * Dice.Signed();
		float T = float(I) / P.Branches;
		const auto Axis = Radial(A);
		const auto Side = Radial(A + 1.57f);
		auto Center = Fvector().mul(Axis, H * P.Spread * (P.Kind == 8 ? .12f : .68f) * sqrtf(T));
		const float L = H * (.74f + .3f * Dice.Next());
		auto Curve = [&](float U)
		{
			auto V = Along(Center, Axis, L * P.Spread * U * U * (P.Kind == 8 ? 1.45f : .21f));
			V.y += L * (U - (P.Kind == 8 ? .7f * T : .1f) * U * U);
			return V.mad(Side, P.Bend * L * U * U);
		};
		xr_vector<Fvector> Spine;
		for (int J = 0; J <= 12; ++J)
		{
			Spine.push_back(Curve(J / 12.f));
		}
		Sweep(Stem, Spine, L * P.Thickness, .16f, 5, 0);
		if (P.Kind == 8)
		{
			for (int K = 0; K < P.Leaves; ++K)
			{
				float U = .13f + .86f * K / P.Leaves;
				for (float Sign : {-1.f, 1.f})
				{
					float Reach = P.LeafSize * L * (1 - U * .84f);
					auto End = Along(Curve(std::min(1.f, U + .091f)), Side, Sign * Reach);
					Ribbon(Leaves, Curve(U), End, A + Sign * 1.57f, Reach * .17f, Reach * .2f, 4, 2, .34f * Sign);
				}
			}
		}
		else
		{
			for (int K = 0; K < P.Leaves; ++K)
			{
				float U = .08f + .55f * Dice.Next();
				float B = A + K * 2.4f;
				Ribbon(Leaves, Curve(U), Along(Curve(U), Radial(B), L * .27f).mad(Point(0, 1, 0), L * .36f), B, P.LeafSize * L, L * .25f, 8, 0, .4f);
			}
			Tube(Result.Layers[3], Curve(.83f), Curve(1), L * .021f, L * .018f, 9);
		}
	}
}
