// Profiled two-sided surfaces with a folded midrib, tapered tip and continuous UVs.
void Ribbon(Part& Mesh, Fvector Base, Fvector Tip, float Angle, float Width, float Curl, int Segments, int Shape, float Twist)
{
	float Phase = Angle * 3.1f;
	const u32 Start = u32(Mesh.Points.size());
	for (int I = 0; I <= Segments; ++I)
	{
		float T = float(I) / Segments;
		float SideAngle = Angle + 1.5707963f + T * Twist;
		auto Side = Radial(SideAngle);
		auto C = Fvector().lerp(Base, Tip, T);
		float Profile = 1.f;
		if (Shape == 0)
		{
			Profile = powf(1.f - T, .68f) * (.7f + .35f * sinf(T * 3.1415926f));
			C.mad(Radial(Angle), -Curl * T * (1.f - T));
			C.y += Curl * sinf(T * 3.1415926f) * .38f;
		}
		else if (Shape == 1)
		{
			Profile = powf(std::max(.0f, sinf(T * 3.1415926f)), .44f) * (.36f + T);
			C.y += Curl * T * T + Width * .16f * sinf(T * 6.28f + Phase);
		}
		else
		{
			Profile = powf(std::max(.0f, sinf(T * 3.1415926f)), .82f);
			C.y += Curl * sinf(T * 3.1415926f);
		}
		float W = Width * std::max(.018f, Profile);
		for (int J = -1; J <= 1; ++J)
		{
			auto V = Along(C, Side, J * W);
			V.y += (J ? W * (Shape == 1 ? .29f : -.22f) : 0.f) + J * W * .15f * sinf(9 * T + Phase);
			Mesh.Vertex(V, .5f + J * .5f, 1.f - T);
		}
		if (I)
		{
			auto A = Start + 3 * (I - 1);
			for (u32 J = A; J < A + 2; ++J)
			{
				Mesh.Triangle(J, J + 1, J + 3);
				Mesh.Triangle(J + 3, J + 1, J + 4);
			}
		}
	}
}

void Meadow(Part& Leaf, Part& Stem, Part& Ear, const Plant& P, Random& Dice, Fvector Root, float Angle)
{
	const float H = P.Height * (.62f + .5f * Dice.Next());
	const auto Up = Point(0, 1, 0);
	for (int J = 0; J < P.Leaves; ++J)
	{
		float A = Angle + J * 2.39996f + Dice.Signed() * .4f;
		float T = float(J) / P.Leaves;
		float Height = H * (1.f - .56f * T) * (.72f + .42f * Dice.Next());
		auto Base = Along(Root, Radial(A), H * .019f * Dice.Next());
		auto Tip = Along(Base, Radial(A), H * (T * .46f + .08f)).mad(Up, Height).mad(Radial(.52f), H * P.Bend);
		float Curl = H * (.25f + T * .8f);
		Ribbon(Leaf, Base, Tip, A, H * P.LeafSize * (.13f + .2f * Dice.Next()), Curl, P.Segments, 0, Dice.Signed());
	}
	if (Dice.Next() < P.Heads)
	{
		const auto Axis = Point(P.Bend * .6f, 1, P.Bend * .3f).normalize_safe();
		const auto Tip = Along(Root, Axis, H * 1.31f);
		Tube(Stem, Root, Tip, H * .0045f, H * .0015f, 4);
		for (int J = 0; J < 12; ++J)
		{
			float T = J / 12.f;
			float A = Angle + 2.4f * J;
			auto P0 = Along(Tip, Axis, -H * .22f * (1.f - T));
			auto P1 = Along(P0, Radial(A), H * .042f * (1.f - T)).mad(Axis, H * .09f);
			Ribbon(Ear, P0, P1, A, H * .009f, H * .013f, 3, 2, 0);
		}
	}
}

void Bloom(Part& Petals, Part& Heart, Part& Calyx, const Plant& P, Random& Dice, Fvector Center, float Angle, float L)
{
	const auto Up = Point(0, 1, 0);
	const auto Tilt = Radial(Angle);
	const float Lean = Dice.Signed() * .43f;
	const auto Axis = Along(Up, Tilt, Lean).normalize_safe();
	auto Plane = [&](float A)
	{
		auto R = Radial(A);
		return R.mad(Axis, -R.dotproduct(Axis)).normalize_safe();
	};
	for (int Layer = 0; Layer < P.Rows; ++Layer)
	{
		for (int J = 0; J < P.Twigs; ++J)
		{
			float A = Angle + 6.2831853f * (J + .45f * Layer) / P.Twigs + Dice.Signed() * .038f;
			float Span = L * (1.65f - .22f * Layer) * (.93f + Dice.Next() * .16f);
			float Cup = L * (P.Cup + .34f * Layer + Dice.Signed() * .13f);
			auto Tip = Along(Center, Plane(A), Span).mad(Axis, Cup);
			Ribbon(Petals, Center, Tip, A, Span * std::min(.6f, 3.8f / P.Twigs), L * .14f, P.Segments, 1, Dice.Signed() * .46f);
		}
	}
	for (int J = 0; J < 6; ++J)
	{
		float A = Angle + J * 1.04719755f;
		auto Base = Along(Center, Axis, -L * .2f);
		Ribbon(Calyx, Base, Along(Base, Plane(A), L * .8f).mad(Axis, -L * .14f), A, L * .18f, L * .1f, 4, 2, 0);
	}
	Tube(Heart, Center, Along(Center, Axis, L * .32f), L * .36f, L * .28f, 12);
	for (int K = 0; K < 38; ++K)
	{
		float R = sqrtf((K + .5f) / 38);
		auto Base = Along(Center, Plane(2.399963f * K), L * .32f * R).mad(Axis, L * .21f);
		auto End = Along(Base, Axis, L * (.29f - .11f * R * R + Dice.Next() * .06f));
		Tube(Heart, Base, End, L * .021f, L * .049f, 4);
	}
}
