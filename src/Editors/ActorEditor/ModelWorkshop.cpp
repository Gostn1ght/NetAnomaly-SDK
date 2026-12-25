#include "stdafx.h"
#include "../Studio/Language.h"
#include "ActorWorkspaceLayout.h"
#include "../Studio/CommandSearch.h"
#include "../xrECore/Editor/EditMesh.h"
#include "../xrECore/Editor/EditObject.h"
#include "IconsFontAwesome6.h"
#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <filesystem>
#include <fstream>
#include "../../xrEngine/Envelope.h"
#include "../Layers/xrRender/ResourceManager.h"
#include "../Layers/xrRender/dxRenderDeviceRender.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <commdlg.h>

namespace Workshop
{
namespace Path = std::filesystem;
using Microsoft::WRL::ComPtr;
using NetAnomaly::Label;

class Assimp
{
	HMODULE Module = nullptr;

public:
	decltype(&aiImportFile) Read = nullptr;
	decltype(&aiReleaseImport) Release = nullptr;
	decltype(&aiGetMaterialTexture) Texture = nullptr;
	decltype(&aiGetMaterialColor) Color = nullptr;
	decltype(&aiGetErrorString) Error = nullptr;

	Assimp()
	{
		wchar_t Host[MAX_PATH] = {};
		if (!GetModuleFileNameW(nullptr, Host, MAX_PATH))
		{
			return;
		}
		const auto Dll = Path::path(Host).parent_path() / "assimp-vc145-mt.dll";
		Module = LoadLibraryExW(Dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
		if (Module)
		{
			Read = reinterpret_cast<decltype(Read)>(GetProcAddress(Module, "aiImportFile"));
			Release = reinterpret_cast<decltype(Release)>(GetProcAddress(Module, "aiReleaseImport"));
			Texture = reinterpret_cast<decltype(Texture)>(GetProcAddress(Module, "aiGetMaterialTexture"));
			Color = reinterpret_cast<decltype(Color)>(GetProcAddress(Module, "aiGetMaterialColor"));
			Error = reinterpret_cast<decltype(Error)>(GetProcAddress(Module, "aiGetErrorString"));
		}
	}
	~Assimp()
	{
		if (Module)
		{
			FreeLibrary(Module);
		}
	}
};

struct Part
{
	xr_vector<Fvector> Points;
	xr_vector<Fvector2> UV;
	xr_vector<st_Face> Faces;
	xr_vector<Fvector> Normals;

	u32 Vertex(Fvector V, float U, float W)
	{
		Points.push_back(V);
		UV.push_back(Fvector2().set(U, W));
		return u32(Points.size() - 1);
	}

	void Triangle(u32 A, u32 B, u32 C)
	{
		st_Face F = {};
		F.pv[0].vmref = F.pv[0].pindex = A;
		F.pv[1].vmref = F.pv[1].pindex = B;
		F.pv[2].vmref = F.pv[2].pindex = C;
		Faces.push_back(F);
	}

	void Attach(CEditableObject& Object, const char* Texture, bool TwoSides = false)
	{
		if (Faces.empty())
		{
			return;
		}
		string64 Name;
		xr_sprintf(Name, "part_%03d", Object.MeshCount());
		auto* Mesh = new CEditableMesh(&Object);
		Object.AppendMesh(Mesh);
		Mesh->SetName(Name);
		Mesh->Create(Faces.data(), u32(Faces.size()), Points.data(), u32(Points.size()), Normals.data(), u32(Normals.size()));
		auto* Map = new st_VMap("Texture", vmtUV, false);
		Mesh->m_VMaps.push_back(Map);
		Mesh->m_VMRefs.resize(Points.size());
		for (u32 I = 0; I < Points.size(); ++I)
		{
			Map->appendUV(UV[I].x, UV[I].y);
			Map->appendVI(I);
			auto& Ref = Mesh->m_VMRefs[I];
			Ref.count = 1;
			Ref.pts = xr_alloc<st_VMapPt>(1);
			Ref.pts->vmap_index = 0;
			Ref.pts->index = I;
		}
		auto* Surface = Mesh->GetSurfaceByFaceID(0);
		Surface->SetName(Name);
		Surface->SetShader("default");
		Surface->SetShaderXRLC("default");
		Surface->SetGameMtl("default");
		Surface->SetTexture(Texture);
		Surface->SetVMap("Texture");
		Surface->SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1);
		Surface->m_Flags.set(CSurface::sf2Sided, TwoSides);
	}
};

struct Pixels
{
	UINT Width = 4;
	UINT Height = 4;
	xr_vector<u32> Data;

	bool Decode(const aiTexture* Image, const Path::path& File)
	{
		ComPtr<IWICImagingFactory> Factory;
		ComPtr<IWICBitmapDecoder> Decoder;
		ComPtr<IWICBitmapFrameDecode> Frame;
		ComPtr<IWICFormatConverter> Convert;
		ComPtr<IWICStream> Stream;
		if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Factory))))
		{
			return false;
		}
		if (Image)
		{
			if (Image->mHeight)
			{
				if (!Image->mWidth || Image->mWidth > 8192 || Image->mHeight > 8192)
				{
					return false;
				}
				Width = Image->mWidth;
				Height = Image->mHeight;
				Data.resize(Width * Height);
				memcpy(Data.data(), Image->pcData, Data.size() * 4);
				return true;
			}
			if (FAILED(Factory->CreateStream(&Stream)) ||
				FAILED(Stream->InitializeFromMemory(reinterpret_cast<BYTE*>(Image->pcData), Image->mWidth)) ||
				FAILED(Factory->CreateDecoderFromStream(Stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &Decoder)))
			{
				return false;
			}
		}
		else if (FAILED(Factory->CreateDecoderFromFilename(File.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &Decoder)))
		{
			return false;
		}
		if (FAILED(Decoder->GetFrame(0, &Frame)) || FAILED(Frame->GetSize(&Width, &Height)) ||
			!Width || !Height || Width > 8192 || Height > 8192 || FAILED(Factory->CreateFormatConverter(&Convert)) ||
			FAILED(Convert->Initialize(Frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
		{
			return false;
		}
		Data.resize(Width * Height);
		return SUCCEEDED(Convert->CopyPixels(nullptr, Width * 4, UINT(Data.size() * 4), reinterpret_cast<BYTE*>(Data.data())));
	}

	bool Write(const xr_string& Name)
	{
		const auto File = "gamedata\\textures\\" + Name + ".dds";
		if (Path::exists(File.c_str()))
		{
			return false;
		}
		auto* Out = FS.w_open(File.c_str());
		if (!Out)
		{
			return false;
		}
		u32 Levels = 1;
		for (u32 Side = std::max(Width, Height); Side > 1; Side /= 2)
		{
			++Levels;
		}
		const u32 Header[32] = {0x20534444, 124, 0x2100f, Height, Width, Width * 4, 0, Levels, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0x41, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000, 0x401008, 0, 0, 0, 0};
		Out->w(Header, sizeof(Header));
		for (;;)
		{
			Out->w(Data.data(), Width * Height * 4);
			if (Width == 1 && Height == 1)
			{
				break;
			}
			u32 W = std::max(1u, Width / 2), H = std::max(1u, Height / 2);
			for (u32 Y = 0; Y < H; ++Y)
			{
				for (u32 X = 0; X < W; ++X)
				{
					const u32 A = 2 * Y * Width + 2 * X, B = A + (Width > 1), C = A + (Height > 1 ? Width : 0), D = C + (Width > 1);
					auto Average = [&](u32 Mask)
					{
						return (((Data[A] & Mask) + (Data[B] & Mask) + (Data[C] & Mask) + (Data[D] & Mask)) >> 2) & Mask;
					};
					const u32 Alpha = ((Data[A] >> 24) + (Data[B] >> 24) + (Data[C] >> 24) + (Data[D] >> 24)) >> 2;
					Data[Y * W + X] = Average(0xff00ff) | Average(0xff00) | (Alpha << 24);
				}
			}
			Width = W;
			Height = H;
		}
		FS.w_close(Out);
		return Path::exists(File.c_str());
	}
};

xr_string Destination(const xr_string& Name)
{
	return "rawdata\\objects\\studio_models\\" + Name + ".object";
}

xr_string Unique(const xr_string& Base)
{
	xr_string Name = Base;
	for (int I = 1; Path::exists(Destination(Name).c_str()) || Path::exists(("gamedata\\textures\\studio_models\\" + Name).c_str()); ++I)
	{
		string32 Suffix;
		xr_sprintf(Suffix, "_%03d", I);
		Name = Base + Suffix;
	}
	return Name;
}

bool Save(CEditableObject& Object, const xr_string& Name)
{
	const auto File = Destination(Name);
	if (!Object.MeshCount() || Path::exists(File.c_str()))
	{
		return false;
	}
	Object.UpdateBox();
	return Object.Save(File.c_str());
}

struct Apartment
{
	HRESULT Result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	~Apartment()
	{
		if (SUCCEEDED(Result))
		{
			CoUninitialize();
		}
	}
};

bool Import(const Path::path& File, const xr_string& Name, float Scale, int& Missing)
{
	Apartment Com;
	Assimp Api;
	if (!Api.Read || !Api.Release || !Api.Texture || !Api.Color || !Api.Error)
	{
		Msg("! [Workshop] Assimp 6 runtime unavailable");
		return false;
	}
	const auto Utf8 = File.u8string();
	const auto* Scene = Api.Read(reinterpret_cast<const char*>(Utf8.c_str()), aiProcess_Triangulate | aiProcess_PreTransformVertices | aiProcess_ConvertToLeftHanded | aiProcess_SortByPType | aiProcess_ValidateDataStructure);
	if (!Scene)
	{
		Msg("! [Workshop] %s", Api.Error());
		return false;
	}
	struct Owner
	{
		const aiScene* Scene;
		Assimp& Api;
		~Owner() { Api.Release(Scene); }
	} Guard{Scene, Api};
	CEditableObject Object(Name.c_str());
	xr_vector<xr_string> Maps(Scene->mNumMaterials);
	u32 Count = 0;
	for (u32 M = 0; M < Scene->mNumMeshes; ++M)
	{
		const auto& Mesh = *Scene->mMeshes[M];
		if (!(Mesh.mPrimitiveTypes & aiPrimitiveType_TRIANGLE) || !Mesh.mNumFaces)
		{
			continue;
		}
		if (Mesh.mNumVertices > 3000000 || Mesh.mNumFaces > 3000000 - Count || Mesh.mMaterialIndex >= Maps.size())
		{
			return false;
		}
		Msg("* [Workshop] part %d / %d v=%u f=%u mat=%u", M, Scene->mNumMeshes, Mesh.mNumVertices, Mesh.mNumFaces, Mesh.mMaterialIndex);
		Part P;
		for (u32 I = 0; I < Mesh.mNumVertices; ++I)
		{
			const auto& V = Mesh.mVertices[I];
			const auto T = Mesh.mTextureCoords[0] ? Mesh.mTextureCoords[0][I] : aiVector3D();
			const auto Point = Fvector().set(V.x * Scale, V.y * Scale, V.z * Scale);
			if (!std::isfinite(Point.x) || !std::isfinite(Point.y) || !std::isfinite(Point.z))
			{
				return false;
			}
			P.Vertex(Point, std::isfinite(T.x) ? T.x : 0.f, std::isfinite(T.y) ? T.y : 0.f);
		}
		for (u32 F = 0; F < Mesh.mNumFaces; ++F)
		{
			const auto& Face = Mesh.mFaces[F];
			const auto* J = Face.mIndices;
			if (Face.mNumIndices != 3 || J[0] == J[1] || J[1] == J[2] || J[0] == J[2])
			{
				continue;
			}
			P.Triangle(J[0], J[1], J[2]);
			if (Mesh.mNormals)
			{
				for (u32 K = 0; K < 3; ++K)
				{
					const auto& N = Mesh.mNormals[J[K]];
					P.Normals.push_back(Fvector().set(N.x, N.y, N.z).normalize_safe());
				}
			}
		}
		Count += u32(P.Faces.size());
		auto& Map = Maps[Mesh.mMaterialIndex];
		if (Map.empty())
		{
			const auto* Material = Scene->mMaterials[Mesh.mMaterialIndex];
			string64 Leaf;
			xr_sprintf(Leaf, "\\base_%03u", Mesh.mMaterialIndex);
			Map = "studio_models\\" + Name + Leaf;
			aiString Ref;
			Pixels Bitmap;
			bool Loaded = false;
			if (Api.Texture(Material, aiTextureType_BASE_COLOR, 0, &Ref, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == aiReturn_SUCCESS ||
				Api.Texture(Material, aiTextureType_DIFFUSE, 0, &Ref, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == aiReturn_SUCCESS)
			{
				const auto* Embedded = Scene->GetEmbeddedTexture(Ref.C_Str());
				const auto Local = Path::u8path(Ref.C_Str()).lexically_normal();
				if (Embedded || (!Local.has_root_path() && !Local.empty() && *Local.begin() != ".."))
				{
					Loaded = Bitmap.Decode(Embedded, File.parent_path() / Local);
				}
				Missing += !Loaded;
			}
			if (!Loaded)
			{
				aiColor4D Color(.65f, .65f, .65f, 1.f);
				Api.Color(Material, AI_MATKEY_COLOR_DIFFUSE, &Color);
				auto Byte = [](float X)
				{ return u32(255 * sqrtf(std::clamp(X, 0.f, 1.f))); };
				Bitmap.Width = Bitmap.Height = 4;
				Bitmap.Data.assign(16, 0xff000000 | (Byte(Color.r) << 16) | (Byte(Color.g) << 8) | Byte(Color.b));
			}
			if (!Bitmap.Write(Map))
			{
				Msg("! [Workshop] failed to write %s", Map.c_str());
				return false;
			}
		}
		P.Attach(Object, Map.c_str(), true);
	}
	Msg("* [Workshop] %s meshes=%d triangles=%u missing=%d", Name.c_str(), Object.MeshCount(), Count, Missing);
	return Save(Object, Name);
}

struct Random
{
	u32 State;
	float Next()
	{
		State = 1664525u * State + 1013904223u;
		return float(State >> 8) / 16777216.f;
	}
	float Signed()
	{
		return Next() * 2.f - 1.f;
	}
};

struct Plant
{
	int Kind = 0, Branches = 23, Twigs = 8, Leaves = 14, Sides = 14;
	int Forks = 3, Roots = 7;
	float Clearance = .32f, Angle = .58f, Sag = .18f, Crook = .038f;
	bool operator==(const Plant&) const = default;
	float Height = 8.f, Spread = .39f, Thickness = .028f, Bend = .043f, LeafSize = .040f;
	bool Autumn = false;
	int Segments = 8, Rows = 2, Palette = 0;
	float Cup = .24f, Heads = .23f;

	void Preset(int Index)
	{
		*this = Plant();
		Kind = Index;
		switch (Index)
		{
			case 4:
				Height = 12;
				Thickness = .017f;
				Sag = .09f;
				Spread = .26f;
				Angle = .05f;
				Clearance = .14f;
				Branches = 40;
				Twigs = 9;
				Leaves = 16;
				LeafSize = .025f;
				break;
			case 5:
				Height = 7;
				Spread = .41f;
				Angle = .63f;
				Clearance = .22f;
				Forks = 4;
				Leaves = 16;
				LeafSize = .026f;
				break;
			case 6:
				Height = 10;
				Spread = .24f;
				Thickness = .013f;
				Clearance = .31f;
				Crook = .023f;
				Angle = .29f;
				Leaves = 13;
				LeafSize = .025f;
				break;
			case 7:
				Height = 7;
				Spread = .39f;
				Clearance = .26f;
				Angle = .66f;
				Twigs = 9;
				LeafSize = .034f;
				break;
			case 8:
				Height = .62f;
				Thickness = .006f;
				Spread = .74f;
				Branches = 15;
				Leaves = 20;
				LeafSize = .26f;
				break;
			case 9:
				Height = 1.6f;
				Thickness = .004f;
				Spread = .52f;
				Branches = 24;
				Leaves = 5;
				LeafSize = .017f;
				break;
			case 1:
				Height = 1.35f;
				Branches = 12;
				Thickness = .012f;
				Spread = .7f;
				Twigs = 5;
				LeafSize = .09f;
				break;
			case 2:
				Height = .42f;
				Branches = 36;
				Spread = .58f;
				LeafSize = .05f;
				Bend = .25f;
				break;
			case 3:
				Height = .72f;
				Branches = 7;
				Thickness = .004f;
				Spread = .74f;
				Twigs = 10;
				LeafSize = .058f;
				break;
		}
	}
};

Fvector Point(float X, float Y, float Z)
{
	return Fvector().set(X, Y, Z);
}

Fvector Along(Fvector P, const Fvector& Axis, float Distance)
{
	return P.mad(Axis, Distance);
}

Fvector Radial(float Angle)
{
	return Point(cosf(Angle), 0, sinf(Angle));
}

void Tube(Part& Mesh, Fvector Base, Fvector End, float R, float Tip, int N)
{
	const auto Axis = Fvector().sub(End, Base).normalize_safe();
	const auto U = Fvector().crossproduct(Axis, fabsf(Axis.y) > .9f ? Point(1, 0, 0) : Point(0, 1, 0)).normalize_safe();
	const auto V = Fvector().crossproduct(Axis, U);
	const u32 Start = u32(Mesh.Points.size());
	for (int I = 0; I <= N; ++I)
	{
		const float T = float(I) / N, A = 6.2831853f * T;
		const auto D = Fvector().mul(U, cosf(A)).mad(V, sinf(A));
		const u32 J = Mesh.Vertex(Along(Base, D, R), T, 0);
		Mesh.Vertex(Along(End, D, Tip), T, 1);
		if (I)
		{
			Mesh.Triangle(J - 2, J, J + 1);
			Mesh.Triangle(J - 2, J + 1, J - 1);
		}
		if (I > 1 && I < N)
		{
			Mesh.Triangle(Start, J, J - 2);
			Mesh.Triangle(Start + 1, J - 1, J + 1);
		}
	}
}

void Blade(Part& Mesh, Fvector Base, Fvector Tip, float Angle, float Width, float Arch)
{
	auto Mid = Fvector().lerp(Base, Tip, .48f);
	Mid.y += Arch;
	auto Side = Radial(Angle + 1.5707963f);
	const u32 I = Mesh.Vertex(Base, .5f, 1);
	Mesh.Vertex(Along(Mid, Side, Width), 1, .55f);
	Mesh.Vertex(Tip, .5f, 0);
	Mesh.Vertex(Along(Mid, Side, -Width), 0, .55f);
	Mid.y += Width * .3f;
	Mesh.Vertex(Mid, .5f, .5f);
	for (u32 J = 0; J < 4; ++J)
	{
		Mesh.Triangle(I + J, I + ((J + 1) % 4), I + 4);
	}
}

#include "Botany.inl"

#include "TreeGrowth.inl"
#include "Fabricator.inl"

void GeneratePlant(const Plant& P, int Seed, Growth& Result)
{
	Random Dice{u32(Seed)};
	if (P.Kind >= 8)
	{
		Understory(P, Dice, Result);
		return;
	}
	if (!P.Kind || P.Kind >= 4)
	{
		Crown(P, Dice, Result);
		return;
	}
	auto& Wood = Result.Layers[0];
	auto& Foliage = Result.Layers[1];
	auto& Petals = Result.Layers[2];
	auto& Pollen = Result.Layers[3];
	const u32 Flowers[] = {0xffe6ec, 0xef4830, 0x9278f1, 0xffbb29, 0xff91b5};
	Result.Colors[0] = P.Kind >= 2 ? 0x6a913b : 0x886141;
	Result.Colors[1] = P.Autumn ? 0xdb842d : 0x87ae4c;
	Result.Colors[2] = Flowers[P.Palette];
	Result.Colors[3] = P.Kind == 2 ? 0xd9bf84 : 0xffbd20;
	const float H = P.Height, R = P.Thickness * H, L = P.LeafSize * H;
	const auto Up = Point(0, 1, 0);
	const auto Lean = Radial(Dice.Next() * 6.28f);
	for (int I = 0; I < P.Branches; ++I)
	{
		const float T = (I + Dice.Next()) / P.Branches;
		const float A = I * 2.399963f + Dice.Signed() * .34f;
		const auto Dir = Radial(A);
		const float Reach = P.Spread * H;
		const auto Start = Fvector().mul(Dir, Reach * sqrtf(T) * .65f);
		const float Length = .35f * Reach * Dice.Next();
		auto End = Along(Start, Dir, Length);
		End.y += H * (.65f + .35f * Dice.Next());
		End.mad(Lean, H * P.Bend * Dice.Next());
		if (P.Kind == 2)
		{
			Meadow(Foliage, Wood, Pollen, P, Dice, Start, A);
			continue;
		}
		auto Mid = Fvector().lerp(Start, End, .52f).mad(Dir, Length * .12f);
		Mid.y -= Length * .15f;
		float Radius = R;
		Tube(Wood, Start, Mid, Radius, Radius * .62f, P.Sides);
		Tube(Wood, Mid, End, Radius * .62f, Radius * .13f, P.Sides);
		if (P.Kind == 3)
		{
			Bloom(Petals, Pollen, Foliage, P, Dice, End, A, L * (.82f + .36f * Dice.Next()));
			for (int J = 0; J < P.Leaves; ++J)
			{
				float B = A + J * 2.4f;
				auto Root = Fvector().lerp(Start, Mid, Dice.Next());
				Ribbon(Foliage, Root, Along(Root, Radial(B), L * 2.7f).mad(Up, L), B, L * .37f, L * .45f, 6, 2, Dice.Signed() * .6f);
			}
			continue;
		}
		for (int J = 0; J < P.Twigs; ++J)
		{
			const float B = A + Dice.Signed() * 1.9f;
			auto Root = Fvector().lerp(Mid, End, (J + Dice.Next()) / P.Twigs);
			const float Span = Reach * (.13f + .27f * Dice.Next());
			const auto Tip = Along(Root, Radial(B), Span).mad(Up, Span * (.3f + Dice.Next()));
			Tube(Wood, Root, Tip, Radius * .35f, Radius * .055f, 4);
			for (int K = 0; K < P.Leaves; ++K)
			{
				const auto Base = Fvector().lerp(Root, Tip, .26f + .74f * Dice.Next());
				const float C = B + K * 2.4f + Dice.Next();
				Blade(Foliage, Base, Along(Base, Radial(C), L * (1 + Dice.Next())).mad(Up, L * Dice.Signed()), C, L * .48f, L * .24f);
			}
		}
	}
}

bool StoreModel(Growth& Result, const xr_string& Name, bool PlantMode)
{
	Random Dice{131};
	CEditableObject Object(Name.c_str());
	auto Layer = [&](Part& Source, const char* Key, u32 RGB, bool Double)
	{
		if (Source.Faces.empty())
		{
			return true;
		}
		const xr_string Texture = "studio_models\\" + Name + "\\" + Key;
		Pixels Map;
		Map.Width = Map.Height = 64;
		for (int Y = 0; Y < 64; ++Y)
		{
			for (int X = 0; X < 64; ++X)
			{
				float Strand = fabsf(X - 31.5f);
				const float Shade = .96f - .44f * Y / 64.f + .08f * Dice.Next() + (Double ? .13f * expf(-.58f * Strand) + .06f * cosf(Strand * 1.2f + Y * .64f) : .08f * sinf(.6f * X + .12f * Y));
				auto Channel = [&](int Bits)
				{ return u32(std::min(255.f, ((RGB >> Bits) & 255) * Shade)) << Bits; };
				Map.Data.push_back(0xff000000 | Channel(16) | Channel(8) | Channel(0));
			}
		}
		Source.Attach(Object, Texture.c_str(), Double);
		return Map.Write(Texture);
	};
	const char* Names[] = {"body", "detail", "trim", "accent"};
	for (int I = 0; I < 4; ++I)
	{
		auto& Mesh = Result.Layers[I];
		if (Mesh.Faces.empty())
		{
			continue;
		}
		if (!Result.Maps[I].empty() && Path::exists(("gamedata\\textures\\" + Result.Maps[I] + ".dds").c_str()))
		{
			Mesh.Attach(Object, Result.Maps[I].c_str(), I == 1);
			auto* Surface = Object.Surfaces().back();
			Surface->SetShader(I ? "flora\\leaf_wave" : "flora\\trunk_wave");
			Surface->SetShaderXRLC(I ? "def_shaders\\def_vertex_ghost" : "def_shaders\\def_vertex");
		}
		else if (!Layer(Mesh, Names[I], Result.Colors[I], PlantMode && I != 0))
		{
			return false;
		}
	}
	return Save(Object, Name);
}

bool Grow(const Plant& P, int Seed, const xr_string& Name)
{
	Growth Result;
	GeneratePlant(P, Seed, Result);
	return StoreModel(Result, Name, true);
}

struct Deformation
{
	Fbox Box;
	Fvector Center;
	float Height, Width, Depth, Stretch, Shift, Twist, Taper;
	bool Rigged;
	Deformation(CEditableObject& Object, int Seed, float Amount)
	{
		Rigged = Object.BoneCount() != 0;
		Random Dice{u32(Seed)};
		Box = Object.GetBox();
		Center.lerp(Box.min, Box.max, .5f);
		Height = std::max(.0001f, Box.max.y - Box.min.y);
		Width = 1 + Dice.Signed() * Amount;
		Depth = 1 + Dice.Signed() * Amount;
		Stretch = 1 + Dice.Signed() * Amount;
		Shift = Dice.Signed() * Amount * .24f;
		Twist = Dice.Signed() * Amount;
		Taper = Dice.Signed() * Amount * .4f;
	}
	void Transform(Fvector& V) const
	{
		const float T = (V.y - Box.min.y) / Height, A = T * Twist, S = 1.f + Taper * T;
		if (Rigged)
		{
			const float Falloff = std::clamp(T * 6.f, 0.f, 1.f) * std::clamp((1.f - T) * 9.f, 0.f, 1.f);
			const float Profile = expf(-15.f * (T - .65f) * (T - .65f)) * Falloff;
			V.x += (V.x - Center.x) * (Width - 1) * Profile * .22f;
			V.z += (V.z - Center.z) * (Depth - 1) * Profile * .22f;
			return;
		}
		const float X = (V.x - Center.x) * Width * S, Z = (V.z - Center.z) * Depth * S;
		V.set(Center.x + X * cosf(A) - Z * sinf(A) + Shift * Height * T * T, Box.min.y + T * Height * Stretch, Center.z + X * sinf(A) + Z * cosf(A));
	}
};
bool Variation(CEditableObject& Source, int Seed, float Amount, const xr_string& Name)
{
	if (!Source.MeshCount() || (!Source.BoneCount() && Source.IsDynamic()))
	{
		return false;
	}
	CMemoryWriter Buffer;
	Source.Save(Buffer);
	IReader Reader(Buffer.pointer(), Buffer.size());
	CEditableObject Object(Name.c_str());
	if (!Object.Load(Reader))
	{
		return false;
	}
	Deformation Shape(Source, Seed, Amount);
	for (auto* Mesh : Object.Meshes())
	{
		for (u32 I = 0; I < Mesh->GetVCount(); ++I)
		{
			auto& V = Mesh->Vertices()[I];
			Shape.Transform(V);
		}
		xr_free(Mesh->m_Normals);
		Mesh->UnloadVNormals(true);
		Mesh->UnloadFNormals(true);
		Mesh->RecomputeBBox();
	}
	return Save(Object, Name);
}

#include "RigFit.inl"
#include "ModelCatalog.inl"

bool Open(const xr_string& Name)
{
	return ExecCommand(COMMAND_LOAD, Destination(Name));
}

int Check()
{
	int Errors = 0;
	for (const auto& Item : Path::directory_iterator("import/workshop"))
	{
		if (!Item.is_regular_file())
		{
			continue;
		}
		auto Stem = Item.path().stem().string();
		if (Stem.empty() || Stem.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789") != std::string::npos)
		{
			return 71;
		}
		xr_string Name = ("metro\\" + Stem).c_str();
		if (Path::exists(Destination(Name).c_str()))
		{
			continue;
		}
		Name = Unique(Name);
		int Missing = 0;
		Msg("* [Workshop] importing %s", Name.c_str());
		xrLogger::FlushLog();
		if (!Import(Item.path(), Name, 1, Missing))
		{
			Msg("! [Workshop] import failed %s", Name.c_str());
			++Errors;
			continue;
		}
		CEditableObject Object("check");
		if (!Object.Load(Destination(Name).c_str()) || !Object.MeshCount())
		{
			return 73;
		}
		Msg("* [Workshop] reopened %s", Name.c_str());
	}
	for (int I = 0; I < 5; ++I)
	{
		Blueprint Design;
		Design.Kind = I;
		Growth Result;
		Fabricate(Design, Result);
		auto Name = Unique("props\\fixture");
		if (!StoreModel(Result, Name, false) || !Open(Name))
		{
			return 98;
		}
		if (I == 2)
		{
			Stage Test;
			Test.Load(*ATools->CurrentObject(), false);
			Test.At = {0, 0};
			Test.Size = {900, 600};
			Test.Camera();
			Test.Pick({450, 300}, false);
			if (Test.Selected.size() != 1)
			{
				return 101;
			}
			const auto Picked = Test.Selected.front();
			auto* Mesh = Test.Source->Meshes()[Test.MeshIndex];
			auto Before = Mesh->Vertices()[Picked];
			Test.StartEdit(1);
			Test.Shift[1] = .045f;
			Test.PreviewEdit();
			if (!Before.similar(Mesh->Vertices()[Picked]))
			{
				return 102;
			}
			Test.EndEdit(false);
			if (!Before.similar(Test.Batches[Test.MeshIndex].Vertices[Picked].Position))
			{
				return 103;
			}
			Test.StartEdit(1);
			Test.Shift[1] = .045f;
			Test.PreviewEdit();
			Test.EndEdit(true);
			if (fabsf(Mesh->Vertices()[Picked].y - Before.y - .045f) > .00001f)
			{
				return 104;
			}
			auto Copy = Unique("props\\edited");
			if (!Save(*Test.Source, Copy))
			{
				return 105;
			}
			if (!ATools->Undo())
			{
				return 106;
			}
			if (!ATools->CurrentObject()->Meshes()[0]->Vertices()[Picked].similar(Before))
			{
				return 107;
			}
			if (!ATools->Redo())
			{
				return 108;
			}
			if (fabsf(ATools->CurrentObject()->Meshes()[0]->Vertices()[Picked].y - Before.y - .045f) > .00001f)
			{
				return 109;
			}
			ATools->Clear();
			if (!Open(Copy) || fabsf(ATools->CurrentObject()->Meshes()[0]->Vertices()[Picked].y - Before.y - .045f) > .00001f)
			{
				return 110;
			}
			Msg("* [Workshop] mesh pick, drag, cancel, commit, save, undo, redo and reopen verified");
		}
		Msg("* [Workshop] prop %d reopened meshes=%u", I, ATools->CurrentObject()->MeshCount());
	}
	for (int I = 0; I < 10; ++I)
	{
		Plant P;
		P.Preset(I);
		string32 Key;
		xr_sprintf(Key, "plants\\sample_%d", I);
		auto Name = Unique(Key);
		if (!Grow(P, 123, Name) || !Open(Name))
		{
			return 74;
		}
		Msg("* [Workshop] plant %d meshes=%u", I, ATools->CurrentObject()->MeshCount());
		if (I == 0)
		{
			Growth CrownTest;
			GeneratePlant(P, 123, CrownTest);
			Stage Preview;
			Preview.Populate(CrownTest, true, true);
			Preview.Wind = true;
			Preview.WindFrame(.15f);
			bool Moved = false, Root = false;
			for (auto& B : Preview.Batches)
			{
				for (size_t J = 0; J < B.Base.size(); ++J)
				{
					float Distance = B.Vertices[J].Position.distance_to(B.Base[J]);
					if (B.Base[J].y == Preview.Ground)
					{
						Root = true;
						if (Distance > .000001f)
						{
							return 111;
						}
					}
					Moved |= Distance > .01f;
				}
			}
			Preview.Wind = false;
			Preview.WindFrame(.2f);
			for (auto& B : Preview.Batches)
			{
				for (size_t J = 0; J < B.Base.size(); ++J)
				{
					if (!B.Vertices[J].Position.similar(B.Base[J]))
					{
						return 112;
					}
				}
			}
			if (!Root || !Moved)
			{
				return 113;
			}
			Msg("* [Workshop] wind: moving canopy, anchored base and rest positions verified");
			auto Variant = Unique("variants\\seed_213");
			auto* Source = ATools->CurrentObject();
			const auto Before = Source->GetBox();
			if (!Variation(*Source, 213, .34f, Variant) || !Open(Variant) || ATools->CurrentObject()->GetBox().max.similar(Before.max))
			{
				return 75;
			}
			Msg("* [Workshop] variation reopened");
		}
	}

	if (Path::exists("import/rigs"))
	{
		for (const auto& Entry : Path::directory_iterator("import/rigs"))
		{
			if (Entry.path().extension() != ".object")
			{
				continue;
			}
			const xr_string Key = Entry.path().stem().string().c_str();
			Msg("* [Workshop] rig fixture %s", Key.c_str());
			xrLogger::FlushLog();
			auto Input = Unique("work\\test_" + Key);
			std::error_code Error;
			Path::create_directories("rawdata/objects/studio_models/work", Error);
			if (!Path::copy_file(Entry.path(), Destination(Input).c_str(), Path::copy_options::none, Error) || !Open(Input))
			{
				return 76;
			}
			auto* Object = ATools->CurrentObject();
			if (!Object || !Object->BoneCount())
			{
				return 77;
			}
			const int Bones = Object->BoneCount();
			auto Variant = Unique("variants\\rig_" + Key);
			if (!Variation(*Object, 321, .28f, Variant) || !Open(Variant) || ATools->CurrentObject()->BoneCount() != Bones)
			{
				return 78;
			}
			Object = ATools->CurrentObject();
			const int Clips = Object->SMotionCount();
			for (int Mode = 0; Mode < 2; ++Mode)
			{
				RigFit Fit;
				if (!Fit.Create(*Object, Mode, -1, 1, 1, nullptr, 0))
				{
					Msg("! [Workshop] rejected %s head=%d neck=%d chest=%d support=%d drift=%.7f", Fit.Reason.c_str(), Fit.Head, Fit.Neck, Fit.Chest, Fit.Supports, Fit.Drift);
					return 79;
				}
			}
			auto Result = Unique("variants\\cycle_" + Key);
			if (!ATools->Save(Destination(Result).c_str()) || !Open(Result))
			{
				return 80;
			}
			Object = ATools->CurrentObject();
			if (Object->SMotionCount() != Clips + 2 || Object->BoneCount() != Bones)
			{
				return 81;
			}
			for (int I = Clips; I < Clips + 2; ++I)
			{
				auto* Motion = Object->SMotions()[I];
				RigFit Fit;
				Fit.Frames = Motion->FrameEnd();
				if (!Fit.Prepare(*Object, -1, nullptr, 0) || !Fit.Verify(*Object, *Motion))
				{
					return 82;
				}
			}
			Msg("* [Workshop] %s rig variation and two saved cycles reopened and rechecked", Key.c_str());
		}
	}
	if (Path::exists("import/tree.object"))
	{
		auto Input = Unique("work\\test_oak");
		std::error_code Error;
		if (!Path::copy_file("import/tree.object", Destination(Input).c_str(), Path::copy_options::none, Error) || !Open(Input))
		{
			return 83;
		}
		auto* Tree = ATools->CurrentObject();
		auto Variant = Unique("variants\\forest");
		if (!Tree || !Variation(*Tree, 42, .14f, Variant) || !Open(Variant))
		{
			return 84;
		}
		Msg("* [Workshop] forest source and variant reopened");
	}

	return Errors ? 72 : 0;
}
} // namespace Workshop

int CheckWorkshop()
{
	return Workshop::Check();
}

bool DrawModelWorkshop()
{
	if (!Workshop::Browser)
	{
		Workshop::Browser = new Workshop::Panel();
	}
	return Workshop::Browser->Draw();
}

void ShowModelImport()
{
	if (!Workshop::Browser)
	{
		Workshop::Browser = new Workshop::Panel();
	}
	Workshop::Browser->ShowImport();
}

void CloseModelWorkshop()
{
	xr_delete(Workshop::Browser);
}

bool DrawWorkshopViewport()
{
	return Workshop::Browser && Workshop::Browser->Viewport();
}

void InvalidateWorkshopMesh()
{
	if (Workshop::Browser)
	{
		Workshop::Browser->OnLoad();
	}
}
