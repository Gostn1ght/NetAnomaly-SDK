#pragma once
#include "Editor/Utils/SdkGrass.h"
#include "../xrECore/Editor/EditMesh.h"
#include <algorithm>
#include <cmath>

namespace StudioWalk
{
	class Controller
	{
		bool Running = false;
		bool Captured = false;
		bool WasClean = false;
		bool HadGrid = false;
		bool HadEdges = false;
		Fvector Eye, Angles, SavedEye, SavedAngles;
		float Velocity = 0;
		bool Grounded = true;
		u64 LastTick = 0;
		ObjectList Nearby;

		void Collect(float Depth)
		{
			Nearby.clear();
			for (auto* Object : Scene->ListObj(OBJCLASS_SCENEOBJECT))
			{
				Fbox Box;
				if (Object->Visible() && Object->GetBox(Box) &&
					Box.min.x <= Eye.x + 2 && Box.max.x >= Eye.x - 2 &&
					Box.min.z <= Eye.z + 2 && Box.max.z >= Eye.z - 2 &&
					Box.min.y <= Eye.y + 3 && Box.max.y >= Eye.y - Depth)
				{
					Nearby.push_back(Object);
				}
			}
		}

		bool Trace(const Fvector& From, const Fvector& Direction, float Range, SRayPickInfo& Hit)
		{
			Hit.inf.range = Range;
			return Scene->RayPickObject(Range, From, Direction, OBJCLASS_SCENEOBJECT, &Hit, &Nearby) &&
				std::isfinite(Hit.inf.range) && Hit.inf.range >= 0 && Hit.inf.range <= Range;
		}

		bool Floor(Fvector From, float Range, float& Height)
		{
			SRayPickInfo Hit;
			if (!Trace(From, Fvector().set(0,-1,0), Range, Hit) || !Hit.e_mesh || !Hit.e_obj || !Hit.s_obj ||
				u32(Hit.inf.id) >= Hit.e_mesh->GetFCount())
			{
				return false;
			}
			Fvector Points[3], Normal;
			Hit.e_obj->GetFaceWorld(Hit.s_obj->_Transform(), Hit.e_mesh, Hit.inf.id, Points);
			Normal.mknormal(Points[0], Points[1], Points[2]);
			Height = From.y - Hit.inf.range;
			return Normal.y > 0.61f;
		}

		void Move(float X, float Z)
		{
			const float Length = sqrtf(X * X + Z * Z);
			if (Length < 0.00001f)
			{
				return;
			}
			Fvector Dir;
			Dir.set(X / Length, 0, Z / Length);
			SRayPickInfo Hit;
			for (float Offset : {-1.22f, -0.71f, 0.f})
			{
				Fvector Start = Eye;
				Start.y += Offset;
				if (Trace(Start, Dir, Length + 0.26f, Hit))
				{
					return;
				}
			}
			Fvector Next = Eye;
			Next.x += X;
			Next.z += Z;
			Fvector Probe = Next;
			Probe.y -= 1.24f;
			float Y;
			if (!Floor(Probe, 12.f, Y))
			{
				return;
			}
			const float Rise = Y + 1.65f - Eye.y;
			if (Rise > 0.38f || (Rise > 0.f && Trace(Next, Fvector().set(0,1,0), Rise + 0.18f, Hit)))
			{
				return;
			}
			if (Grounded && Rise >= -0.42f)
			{
				Next.y = Y + 1.65f;
			}
			else
			{
				Grounded = false;
			}
			Eye = Next;
		}

		void Advance(float Dt, float Forward, float Side, bool Sprint, bool Jump)
		{
			if (Jump && Grounded)
			{
				Velocity = 4.5f;
				Grounded = false;
			}
			if (Forward || Side || !Grounded)
			{
				Collect(16.f);
			}
			const float Distance = Dt * (Sprint ? 6.3f : 3.1f) / std::max(1.f, sqrtf(Forward * Forward + Side * Side));
			const float X = Distance * (Side * cosf(Angles.x) - Forward * sinf(Angles.x));
			const float Z = Distance * (Side * sinf(Angles.x) + Forward * cosf(Angles.x));
			const int Steps = std::max(1, int(ceilf(Distance / 0.14f)));
			for (int Step = 0; Step < Steps; ++Step)
			{
				Move(X / Steps, 0);
				Move(0, Z / Steps);
			}
			if (!Grounded)
			{
				Velocity -= 12.f * Dt;
				SRayPickInfo Hit;
				if (Velocity > 0 && Trace(Eye, Fvector().set(0,1,0), Velocity * Dt + 0.18f, Hit))
				{
					Velocity = 0;
				}
				float Y;
				if (!Floor(Eye, 16.f, Y))
				{
					Stop();
					return;
				}
				Eye.y += Velocity * Dt;
				if (Eye.y <= Y + 1.65f)
				{
					Eye.y = Y + 1.65f;
					Velocity = 0;
					Grounded = true;
				}
			}
			UI->Views[0].m_Camera.Set(Angles, Eye);
			UI->RedrawScene();
		}

	public:
		bool Active() const { return Running; }

		bool Start(bool Test)
		{
			auto& Camera = UI->Views[0].m_Camera;
			if (Running || UI->IsLoading || Camera.IsMoving() || Scene->IsPlayInEditor() || UI->ViewID != 0 || !Scene->valid())
			{
				return false;
			}
			Eye = SavedEye = Camera.GetPosition();
			Angles = SavedAngles = Camera.GetHPB();
			Angles.z = 0;
			Collect(500.f);
			float Y;
			if (!Floor(Eye, 500.f, Y))
			{
				Nearby.clear();
				return false;
			}
			Eye.y = Y + 1.65f;
			SRayPickInfo Hit;
			if (Trace(Fvector().set(Eye.x,Y + 0.1f,Eye.z), Fvector().set(0,1,0), 1.73f, Hit))
			{
				return false;
			}
			if (!Test && (SDL_GetKeyboardFocus() != g_AppInfo.Window || !SDL_SetWindowRelativeMouseMode(g_AppInfo.Window, true)))
			{
				return false;
			}
			Captured = !Test;
			WasClean = SdkGrass::CleanView();
			HadGrid = psDeviceFlags.test(rsDrawGrid);
			HadEdges = psDeviceFlags.test(rsEdgedFaces);
			SdkGrass::SetCleanView(true);
			psDeviceFlags.set(rsDrawGrid | rsEdgedFaces, false);
			Running = Grounded = true;
			Velocity = 0;
			LastTick = SDL_GetTicks();
			Camera.Set(Angles, Eye);
			UI->RedrawScene();
			return true;
		}

		void Stop()
		{
			if (!Running)
			{
				return;
			}
			if (Captured)
			{
				SDL_SetWindowRelativeMouseMode(g_AppInfo.Window, false);
			}
			Running = Captured = false;
			SdkGrass::SetCleanView(WasClean);
			psDeviceFlags.set(rsDrawGrid, HadGrid);
			psDeviceFlags.set(rsEdgedFaces, HadEdges);
			Nearby.clear();
			UI->Views[0].m_Camera.Set(SavedAngles, SavedEye);
			UI->RedrawScene();
		}

		bool Event(const SDL_Event& Event)
		{
			if (!Running)
			{
				return false;
			}
			switch (Event.type)
			{
			case SDL_EVENT_QUIT:
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			case SDL_EVENT_WINDOW_FOCUS_LOST:
				Stop();
				return false;
			case SDL_EVENT_MOUSE_MOTION:
				Angles.x -= Event.motion.xrel * 0.0025f;
				Angles.y = std::clamp(Angles.y - Event.motion.yrel * 0.0025f, -1.52f, 1.52f);
				return true;
			case SDL_EVENT_KEY_DOWN:
				if (Event.key.scancode == SDL_SCANCODE_ESCAPE)
				{
					Stop();
				}
				return true;
			case SDL_EVENT_KEY_UP:
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
			case SDL_EVENT_MOUSE_WHEEL:
			case SDL_EVENT_TEXT_INPUT:
				return true;
			}
			return false;
		}

		void Tick()
		{
			if (!Running)
			{
				return;
			}
			if (UI->ViewID != 0 || NetAnomaly::Requested >= 0 || SDL_GetKeyboardFocus() != g_AppInfo.Window)
			{
				Stop();
				return;
			}
			const auto Now = SDL_GetTicks();
			const bool* Keys = SDL_GetKeyboardState(nullptr);
			Advance(std::min(0.06f, float(Now - LastTick) * 0.001f), Keys[SDL_SCANCODE_W] - Keys[SDL_SCANCODE_S],
				Keys[SDL_SCANCODE_D] - Keys[SDL_SCANCODE_A], Keys[SDL_SCANCODE_LSHIFT] || Keys[SDL_SCANCODE_RSHIFT], Keys[SDL_SCANCODE_SPACE]);
			LastTick = Now;
		}

		void Check()
		{
			if (!Start(true))
			{
				Msg("! [Walk QA] no floor");
				return;
			}
			const Fvector Origin = Eye;
			float Apex = 0.f;
			for (int I = 0; I < 72 && Running; ++I)
			{
				Advance(1.f/60, 1, 0, true, I == 10);
				Apex = std::max(Apex, Eye.y - Origin.y);
			}
			const float Travel = Origin.distance_to(Eye);
			const bool Landed = Grounded && Running;
			Stop();
			Msg("* [Walk QA] travel=%.2f rise=%.2f landed=%d restored=%d", Travel, Apex, int(Landed), int(SavedEye.similar(UI->Views[0].m_Camera.GetPosition())));
		}
	};

	Controller Walk;
	bool IsActive() { return Walk.Active(); }
	bool Begin() { return Walk.Start(false); }
	void End() { Walk.Stop(); }
}
