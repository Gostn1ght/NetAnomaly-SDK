struct Blueprint
{
	int Kind = 0, Count = 4, Sides = 36;
	float Height = 2.6f, Radius = .85f, Rim = .045f, Feet = .35f;
	int Paint = 0;
	bool Handles = true;
	bool operator==(const Blueprint&) const = default;
};

void Block(Part& Mesh, Fvector Center, Fvector Half)
{
	for (int D = 0; D < 3; ++D)
	{
		for (float Sign : {-1.f, 1.f})
		{
			const int A = (D + 1) % 3, B = (D + 2) % 3;
			u32 Begin = u32(Mesh.Points.size());
			for (int J = 0; J < 4; ++J)
			{
				auto P = Center;
				P[D] += Half[D] * Sign;
				P[A] += Half[A] * ((J == 1 || J == 2) ? 1 : -1) * Sign;
				P[B] += Half[B] * (J >= 2 ? 1 : -1);
				Mesh.Vertex(P, J == 1 || J == 2 ? 1.f : 0.f, J >= 2 ? 1.f : 0.f);
			}
			Mesh.Triangle(Begin, Begin + 1, Begin + 2);
			Mesh.Triangle(Begin, Begin + 2, Begin + 3);
		}
	}
}

void Lathe(Part& Mesh, const xr_vector<Fvector2>& Profile, int Sides, Fvector Offset)
{
	for (size_t J = 0; J < Profile.size(); ++J)
	{
		for (int I = 0; I <= Sides; ++I)
		{
			float A = 6.283185f * (I % Sides) / Sides;
			auto V = Along(Offset, Radial(A), Profile[J].x);
			V.y += Profile[J].y;
			u32 K = Mesh.Vertex(V, float(I) / Sides, float(J) / (Profile.size() - 1));
			if (I && J)
			{
				u32 B = K - Sides - 1;
				if (Profile[J - 1].x > 0)
				{
					Mesh.Triangle(B - 1, K - 1, B);
				}
				if (Profile[J].x > 0)
				{
					Mesh.Triangle(B, K - 1, K);
				}
			}
		}
	}
}

void Fabricate(const Blueprint& P, Growth& Result)
{
	Part& Shell = Result.Layers[0];
	Part& Edge = Result.Layers[1];
	Part& Hardware = Result.Layers[2];
	Part& Mark = Result.Layers[3];
	const u32 Palette[] = {0x548383, 0xb45636, 0x84945a, 0xd39844, 0x9caec0};
	Result.Colors[0] = Palette[P.Paint];
	Result.Colors[1] = 0x424b51;
	Result.Colors[2] = 0xb8ad97;
	Result.Colors[3] = 0xf1ba4f;
	const float H = P.Height, R = P.Radius, D = R * P.Rim;
	auto Origin = Point(0, 0, 0);
	const auto Y = Point(0, 1, 0);
	if (P.Kind == 1 || P.Kind == 2)
	{
		Block(Shell, Point(0, H * .5f, 0), Point(R, H * .5f, R));
		if (P.Kind == 2)
		{
			return;
		}
		for (float A : {1.f, -1.f})
		{
			for (float B : {1.f, -1.f})
			{
				const float Upper = B > 0 ? H - D : D;
				Block(Edge, Point(A * R, H * .5f, B * R), Point(D, H * .5f, D));
				Block(Edge, Point(A * R, Upper, 0), Point(D, 1.3f * D, R));
				Block(Edge, Point(0, Upper, A * R), Point(R, 1.3f * D, D));
				if (P.Handles)
				{
					Block(Hardware, Point(A * R * .46f, H * .5f, B * (R + D * .38f)), Point(D * 1.35f, H * .5f, D * .55f));
					Block(Mark, Point(A * R * .46f, H * .78f, B * (R + D)), Point(1.7f * D, 1.6f * D, D * .45f));
				}
			}
			for (int I = 1; I <= P.Count; ++I)
			{
				Block(Edge, Point(0, H * I / (P.Count + 1), A * R), Point(.89f * R, D * .25f, D * .28f));
			}
		}
		return;
	}
	if (P.Kind == 3)
	{
		xr_vector<Fvector2> Profile;
		for (int I = 0; I <= P.Sides / 2; ++I)
		{
			float A = 3.14159265f * I / (P.Sides / 2);
			Profile.push_back(Fvector2().set(I == P.Sides / 2 ? 0.f : R * sinf(A), .5f * H * (1 - cosf(A))));
		}
		Lathe(Shell, Profile, P.Sides, Origin);
		return;
	}
	if (P.Kind == 4)
	{
		Tube(Shell, Origin, Point(0, H, 0), R, R, P.Sides);
		return;
	}
	const float Start = H * P.Feet;
	auto Ring = [&](Part& Layer, float W, float V, float Thickness)
	{
		Tube(Layer, Point(0, V, 0), Point(0, V + Thickness, 0), W, W, P.Sides);
	};
	xr_vector<Fvector2> Profile;
	for (int I = 0; I < 7; ++I)
	{
		float A = I * .26179939f;
		Profile.push_back(Fvector2().set(I ? R * sinf(A) : 0.f, Start + (H - Start) * .19f * (1 - cosf(A))));
	}
	for (int I = 6; I >= 0; --I)
	{
		float A = I * .26179939f;
		Profile.push_back(Fvector2().set(I ? R * sinf(A) : 0.f, H - (H - Start) * .19f * (1 - cosf(A))));
	}
	Lathe(Shell, Profile, P.Sides, Origin);
	for (int I = 0; I < P.Count; ++I)
	{
		float V = Start + (H - Start) * (.21f + .56f * I / (P.Count - 1));
		Ring(Edge, R + D * .43f, V, D);
		Ring(Hardware, R + D * .53f, V + D * .35f, D * .28f);
	}
	for (int I = 0; I < 4; ++I)
	{
		auto B = Fvector().mul(Radial(I * 1.5707963f + .785f), R * .75f);
		if (Start > 0)
		{
			Tube(Edge, B, Along(B, Y, Start + (H - Start) * .24f), R * .084f, R * .072f, 10);
			Block(Hardware, Along(B, Y, D * .32f), Point(.14f * R, D * .32f, .14f * R));
		}
	}
	Ring(Edge, R * .27f, H - .025f * H, D + .025f * H);
	Ring(Mark, R * .32f, H + D, D * .6f);
	for (int I = 0; I < 10; ++I)
	{
		auto B = Along(Point(0, H + D * 1.6f, 0), Radial(.62831853f * I), R * .268f);
		Tube(Hardware, B, Along(B, Y, D * .4f), R * .021f, R * .021f, 6);
	}
	if (P.Handles)
	{
		for (float Side : {-1.f, 1.f})
		{
			auto B = Point(R * .78f * Side, H - .08f * (H - Start), 0);
			Sweep(Hardware, {B, Along(B, Y, H * .08f), Point(R * 1.14f * Side, H, 0), Point(R * 1.18f * Side, H - .14f * (H - Start), 0), Point(R * 1.18f * Side, Start + .22f * (H - Start), 0), Point(R * .92f * Side, Start + .22f * (H - Start), 0)}, R * .036f, 1, 10, 0);
		}
	}
}
