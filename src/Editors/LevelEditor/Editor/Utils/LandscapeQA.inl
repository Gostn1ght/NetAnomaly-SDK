#pragma once

// Called only for a new, empty scene with the isolated-fixture marker.
// The manifest pairs a map name with a copied library object or "-" for a new grid.
static void ReleaseFixture(CSceneObject* Item)
{
	Scene->RemoveObject(Item, false, true);
	xr_delete(Item);
}

static bool VerifyStrip(const Frontier::Strip& Strip, int Edge, float Width)
{
	if (!Strip.Rows || Strip.Vertices.size() > Frontier::VertexLimit || Strip.Faces.empty())
	{
		return false;
	}
	const u32 Axis = Edge < 2 ? 0 : 2;
	const float Offset = Edge % 2 ? Width : -Width;
	for (u32 I = 0; I < Strip.Vertices.size(); I += Strip.Rows + 1)
	{
		Fvector End = Strip.Vertices[I];
		End[Axis] += Offset;
		if (!End.similar(Strip.Vertices[I + Strip.Rows], .0005f))
		{
			return false;
		}
	}
	for (const auto& Face : Strip.Faces)
	{
		const auto& P = Strip.Vertices[Face.pv[0].pindex];
		Fvector A, B, Normal;
		A.sub(Strip.Vertices[Face.pv[1].pindex], P);
		B.sub(Strip.Vertices[Face.pv[2].pindex], P);
		Normal.crossproduct(A, B);
		if (!(Normal.y > 0.f && std::isfinite(Normal.square_magnitude())))
		{
			return false;
		}
	}
	return true;
}

static bool TestBorders(const char* Map, CSceneObject* Item)
{
	if (!Ground(Item) || !Aligned(Item))
	{
		Msg("! [Border] %s cannot select", Map);
		return false;
	}
	auto* Original = Item->GetReference();
	const Fvector Scale = Item->GetScale();
	const Fvector Position = Item->GetPosition();
	u32 Count = 0;
	for (auto* Mesh : Item->GetReference()->Meshes())
	{
		Count += Mesh->GetFCount();
	}
	bool Valid = true;
	for (int Edge = 0; Edge < 4; ++Edge)
	{
		Frontier::Strip Data;
		const auto Start = GetTickCount64();
		const auto Result = Frontier::Build(Item, Edge, 10.f, 2.f, Data);
		const auto Millis = u32(GetTickCount64() - Start);
		bool Ok = Result == Frontier::Status::Ok && VerifyStrip(Data, Edge, 10.f);
		if (Ok)
		{
			auto* Added = Publish(Position, Data.Vertices, Data.Faces, "landStrip");
			Ok = Added && Ground(Added) && Item->RefCompare(Original) &&
				Item->GetPosition().similar(Position) && Item->GetScale().similar(Scale);
			if (Added)
			{
				auto* Mesh = Added->GetReference()->Meshes()[0];
				// OptimizeMesh renumbers vertices on load. Verify positions by face corner.
				Ok = Ok && Mesh->GetFCount() == Data.Faces.size();
				for (u32 F = 0; Ok && F < Data.Faces.size(); ++F)
				{
					for (u32 K = 0; K < 3; ++K)
					{
						const auto& Before = Data.Vertices[Data.Faces[F].pv[K].pindex];
						const auto& After = Mesh->GetVertices()[Mesh->GetFaces()[F].pv[K].pindex];
						if (!Before.similar(After, EPS))
						{
							Msg("! [BorderCheck] %s face %u corner %u position changed", Map, F, K);
							Ok = false;
							break;
						}
					}
				}
				ReleaseFixture(Added);
			}
		}
		Msg("* [Border] %s %d %d %u %u %u %u %s", Map, Edge, Count, u32(Data.Vertices.size()), u32(Data.Faces.size()), Data.Runs, Millis, Ok ? "PASS" : "FAIL");
		Valid &= Ok;
	}
	StaticDent::Brush Brush;
	Brush.Terrain = true;
	Brush.radius = 6.f;
	Brush.depth = -.025f;
	auto* Mesh = Item->GetReference()->Meshes()[0];
	const u32 Index = Mesh->GetVCount() / 2;
	Brush.point = Mesh->GetVertices()[Index];
	Brush.Stroke.push_back(Brush.point);
	const bool Raised = Commit(Item, Brush) && Item->GetReference()->Meshes()[0]->GetVertices()[Index].y > Brush.point.y;
	Msg("* [Sculpt] %s %s", Map, Raised ? "PASS" : "FAIL");
	return Valid && Raised;
}

bool BorderSmoke()
{
	if (!Ready() || Scene->ObjCount(OBJCLASS_SCENEOBJECT))
	{
		return false;
	}
	std::ifstream Input("checks/frontiers.txt");
	std::string Map, Ref;
	u32 Total = 0;
	bool Valid = true;
	while (Input >> Map >> Ref)
	{
		CSceneObject* Item = nullptr;
		if (Ref == "-")
		{
			Fvector Center;
			Center.set(0, 0, 0);
			Item = Add(Center, 16, 16, 16);
		}
		else if (Ref.starts_with("qa_borders\\") && Ref.find("..") == std::string::npos)
		{
			Item = new CSceneObject(nullptr, "qa_source");
			if (!Item->SetReference(Ref.c_str()) || !Item->Valid())
			{
				xr_delete(Item);
				return false;
			}
			Scene->AppendObject(Item);
		}
		if (!Item)
		{
			return false;
		}
		Valid &= TestBorders(Map.c_str(), Item);
		ReleaseFixture(Item);
		Lib.CleanLibrary();
		++Total;
		xrLogger::FlushLog();
	}
	Msg("* [Border] total %u", Total);
	return Valid && Total > 0;
}
