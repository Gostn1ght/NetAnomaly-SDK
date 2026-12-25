int Mode = 0;
void PickMesh(int Index, bool All)
{
	MeshIndex = Index;
	Selected.clear();
	if (All && Index >= 0)
	{
		for (u32 I = 0; I < Batches[Index].Base.size(); ++I)
		{
			Selected.push_back(I);
		}
	}
}

void Pick(ImVec2 Cursor, bool Add)
{
	Fvector Ray = Forward;
	Ray.mad(Right, (Cursor.x - At.x - Size.x * .5f) / Focus).mad(Up, (At.y + Size.y * .5f - Cursor.y) / Focus);
	float Depth = FLT_MAX;
	int Hit = -1;
	size_t Face = 0;
	for (int M = 0; M < int(Batches.size()); ++M)
	{
		auto& B = Batches[M];
		for (size_t I = 0; I < B.Indices.size(); I += 3)
		{
			const auto& A = B.Base[B.Indices[I]];
			auto E = Fvector().sub(B.Base[B.Indices[I + 1]], A);
			auto F = Fvector().sub(B.Base[B.Indices[I + 2]], A);
			auto P = Fvector().crossproduct(Ray, F);
			float Det = E.dotproduct(P);
			if (fabsf(Det) < 1.e-12f)
			{
				continue;
			}
			auto T = Fvector().sub(Eye, A);
			float U = T.dotproduct(P) / Det;
			if (U < 0 || U > 1)
			{
				continue;
			}
			auto Q = Fvector().crossproduct(T, E);
			float V = Ray.dotproduct(Q) / Det;
			if (V < 0 || U + V > 1)
			{
				continue;
			}
			float Z = F.dotproduct(Q) / Det;
			if (Z > 0 && Z < Depth)
			{
				Depth = Z;
				Hit = M;
				Face = I;
			}
		}
	}
	if (Hit < 0)
	{
		if (!Add)
		{
			Selected.clear();
		}
		return;
	}
	if (Mode == 2)
	{
		PickMesh(Hit, true);
		return;
	}
	if (!Add || MeshIndex != Hit)
	{
		PickMesh(Hit, false);
	}
	auto& B = Batches[Hit];
	float Closest = FLT_MAX;
	u32 Nearest = 0;
	float EdgeDistance = FLT_MAX;
	int Edge = 0;
	for (int J = 0; J < 3; ++J)
	{
		auto Id = B.Indices[Face + J];
		auto P = Project(B.Base[Id]);
		auto Q = Project(B.Base[B.Indices[Face + (J + 1) % 3]]);
		float X = Cursor.x - P.x, Y = Cursor.y - P.y, U = Q.x - P.x, V = Q.y - P.y;
		float T = std::clamp((X * U + Y * V) / std::max(.0001f, U * U + V * V), 0.f, 1.f);
		float D = hypotf(X - U * T, Y - V * T);
		if (D < EdgeDistance)
		{
			Edge = J;
			EdgeDistance = D;
		}
		if (hypotf(X, Y) < Closest)
		{
			Nearest = Id;
			Closest = hypotf(X, Y);
		}
	}
	u32 Ids[] = {Nearest, 0, 0};
	int Count = Mode == 0 ? 1 : Mode == 1 ? 3
										  : 2;
	if (Count > 1)
	{
		for (int I = 0; I < Count; ++I)
		{
			Ids[I] = B.Indices[Face + (Edge + I) % 3];
		}
	}
	bool Remove = Add;
	for (int I = 0; I < Count; ++I)
	{
		Remove &= std::find(Selected.begin(), Selected.end(), Ids[I]) != Selected.end();
	}
	for (int I = 0; I < Count; ++I)
	{
		auto It = std::find(Selected.begin(), Selected.end(), Ids[I]);
		if (It == Selected.end())
		{
			Selected.push_back(Ids[I]);
		}
		else if (Remove)
		{
			Selected.erase(It);
		}
	}
}
void StartEdit(int Kind)
{
	if (Selected.empty() || Action || !Source)
	{
		return;
	}
	Action = Kind;
	Axis = -1;
	Anchor = ImGui::GetMousePos();
	auto& B = Batches[MeshIndex];
	Pivot.set(0, 0, 0);
	Weights.assign(B.Base.size(), 0);
	for (auto Id : Selected)
	{
		Pivot.add(B.Base[Id]);
		Weights[Id] = 1;
	}
	Pivot.mul(1.f / Selected.size());
	if (Soft && Selected.size() != B.Base.size())
	{
		for (size_t I = 0; I < B.Base.size(); ++I)
		{
			if (Weights[I])
			{
				continue;
			}
			float Distance = B.Base[I].distance_to(Pivot);
			if (Selected.size() <= 16)
			{
				Distance = FLT_MAX;
				for (auto Id : Selected)
				{
					Distance = std::min(Distance, B.Base[I].distance_to(B.Base[Id]));
				}
			}
			float T = std::max(0.f, 1.f - Distance / Radius);
			Weights[I] = T * T * (3 - 2 * T);
		}
	}
}
void PreviewEdit()
{
	auto& B = Batches[MeshIndex];
	Fmatrix R;
	R.setXYZi(deg2rad(Rotation[0]), deg2rad(Rotation[1]), deg2rad(Rotation[2]));
	for (size_t I = 0; I < B.Base.size(); ++I)
	{
		if (!Weights[I])
		{
			continue;
		}
		auto D = Fvector().sub(B.Base[I], Pivot);
		D.mul(Point(Stretch[0], Stretch[1], Stretch[2]));
		R.transform_dir(D);
		D.add(Pivot).add(Point(Shift[0], Shift[1], Shift[2]));
		B.Vertices[I].Position.lerp(B.Base[I], D, Weights[I]);
	}
}
void EndEdit(bool Commit)
{
	if (!Action)
	{
		return;
	}
	auto& B = Batches[MeshIndex];
	if (Commit && Source && Source == ATools->CurrentObject() && MeshIndex < int(Source->MeshCount()))
	{
		auto* Mesh = Source->Meshes()[MeshIndex];
		bool Changed = false;
		if (Mesh->GetVCount() == B.Base.size())
		{
			for (u32 I = 0; I < Mesh->GetVCount(); ++I)
			{
				if (!Weights[I])
				{
					continue;
				}
				auto V = B.Vertices[I].Position;
				if (!B.Base[I].similar(V, 1.e-7f))
				{
					Mesh->Vertices()[I] = B.Base[I] = V;
					Changed = true;
				}
			}
		}
		if (Changed)
		{
			Source->EvictObject();
			Mesh->UnloadRenderBuffers();
			Mesh->UnloadSVertices(true);
			Mesh->UnloadVNormals(true);
			Mesh->UnloadFNormals(true);
			xr_free(Mesh->m_Normals);
			Mesh->RecomputeBBox();
			Source->UpdateBox();
			ATools->OnGeometryModified();
			Fit(false);
		}
	}
	Shade(B);
	ResetDelta();
}
void ResetDelta()
{
	Action = 0;
	for (int I = 0; I < 3; ++I)
	{
		Shift[I] = Rotation[I] = 0;
		Stretch[I] = 1;
	}
}
void Tools3D(bool Hover, ImDrawList* Canvas)
{
	auto& IO = ImGui::GetIO();
	if (Hover && !Action && !IO.WantTextInput && !IO.KeyCtrl && !IO.KeyAlt)
	{
		if (ImGui::IsKeyPressed(ImGuiKey_1))
		{
			Mode = 0;
		}
		if (ImGui::IsKeyPressed(ImGuiKey_2))
		{
			Mode = 3;
		}
		if (ImGui::IsKeyPressed(ImGuiKey_3))
		{
			Mode = 1;
		}
		if (ImGui::IsKeyPressed(ImGuiKey_Tab))
		{
			Mode = Mode == 2 ? 0 : 2;
		}
		if (ImGui::IsKeyPressed(ImGuiKey_A) && !Batches.empty())
		{
			PickMesh(std::max(0, MeshIndex), true);
		}
		if (ImGui::IsMouseClicked(0))
		{
			Pick(IO.MousePos, IO.KeyShift);
		}
		if (ImGui::IsKeyPressed(ImGuiKey_G))
		{
			StartEdit(1);
		}
		if (ImGui::IsKeyPressed(ImGuiKey_R))
		{
			StartEdit(2);
		}
		if (ImGui::IsKeyPressed(ImGuiKey_S))
		{
			StartEdit(3);
		}
	}
	if (Action > 0 && Action <= 3)
	{
		if (ImGui::IsKeyPressed(ImGuiKey_X, false))
		{
			Axis = Axis == 0 ? -1 : 0;
		}
		if (ImGui::IsKeyPressed(ImGuiKey_Y, false))
		{
			Axis = Axis == 1 ? -1 : 1;
		}
		if (ImGui::IsKeyPressed(ImGuiKey_Z, false))
		{
			Axis = Axis == 2 ? -1 : 2;
		}
		float X = IO.MousePos.x - Anchor.x, Y = Anchor.y - IO.MousePos.y;
		float Gain = IO.KeyShift ? .1f : 1.f;
		auto D = Fvector().mul(Right, X).mad(Up, Y).mul(Gain * Range / Focus);
		for (int I = 0; I < 3; ++I)
		{
			bool Active = Axis < 0 || Axis == I;
			Shift[I] = Action == 1 && Active ? D[I] : 0;
			Rotation[I] = Action == 2 && (Axis < 0 ? I == 1 : Active) ? (X + Y) * Gain * .6f : 0;
			Stretch[I] = Action == 3 && Active ? std::clamp(expf(.008f * (X + Y) * Gain), .01f, 100.f) : 1;
		}
		PreviewEdit();
		if (ImGui::IsMouseClicked(1) || ImGui::IsKeyPressed(ImGuiKey_Escape))
		{
			EndEdit(false);
		}
		else if (ImGui::IsMouseClicked(0) || ImGui::IsKeyPressed(ImGuiKey_Enter))
		{
			EndEdit(true);
		}
	}
	if (!Selected.empty())
	{
		auto& B = Batches[MeshIndex];
		for (size_t I = 0; I < Selected.size(); I += 1 + Selected.size() / 5000)
		{
			auto P = Project(B.Vertices[Selected[I]].Position);
			Canvas->AddCircleFilled(P, Selected.size() > 200 ? 1.4f : 4.f, IM_COL32(255, 176, 49, 255), 8);
		}
	}
}

void SelectionOp(int Op)
{
	if (Action || MeshIndex < 0)
	{
		return;
	}
	auto& B = Batches[MeshIndex];
	xr_vector<u8> Mask(B.Base.size(), 0);
	for (auto Id : Selected)
	{
		Mask[Id] = 1;
	}
	if (Op == 1)
	{
		for (size_t I = 0; I < B.Indices.size(); I += 3)
		{
			auto* Tri = B.Indices.data() + I;
			if ((Mask[Tri[0]] | Mask[Tri[1]] | Mask[Tri[2]]) & 1)
			{
				for (int J = 0; J < 3; ++J)
				{
					Mask[Tri[J]] |= 2;
				}
			}
		}
	}
	Selected.clear();
	for (u32 I = 0; I < Mask.size(); ++I)
	{
		if (bool(Mask[I]) == (Op == 1))
		{
			Selected.push_back(I);
		}
	}
}
void SmoothOrFlatten(int Plane)
{
	if (Action || Selected.empty())
	{
		return;
	}
	StartEdit(5);
	if (!Action)
	{
		return;
	}
	auto& B = Batches[MeshIndex];
	if (Plane < 0)
	{
		xr_vector<Fvector> Sum(B.Base.size(), Point(0, 0, 0));
		xr_vector<u32> Count(B.Base.size(), 0);
		for (size_t I = 0; I < B.Indices.size(); I += 3)
		{
			auto* Tri = B.Indices.data() + I;
			for (int J = 0; J < 3; ++J)
			{
				Sum[Tri[J]].add(B.Base[Tri[(J + 1) % 3]]).add(B.Base[Tri[(J + 2) % 3]]);
				Count[Tri[J]] += 2;
			}
		}
		for (size_t I = 0; I < Count.size(); ++I)
		{
			if (Weights[I] && Count[I])
			{
				B.Vertices[I].Position.lerp(B.Base[I], Sum[I].mul(1.f / Count[I]), .35f * Weights[I]);
			}
		}
	}
	else
	{
		for (size_t I = 0; I < B.Base.size(); ++I)
		{
			B.Vertices[I].Position[Plane] += (Pivot[Plane] - B.Base[I][Plane]) * Weights[I];
		}
	}
	EndEdit(true);
}
