#include "stdafx.h"
#include "ActorWorkspaceLayout.h"
#include "IconsFontAwesome6.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

constexpr u8 NotifyWidth = 2;

namespace detail
{
	float RoundToTwoDecimals(float value)
	{
		return std::round(value * 100.0f) / 100.0f;
	}

	bool compareFloat(float a, float b, int precision = 2)
	{
		float scale = std::pow(10, precision);
		return std::round(a * scale) == std::round(b * scale);
	}
}

UIKeyForm::UIKeyForm():m_AutoChange(true), m_TimeFactor(1), m_Position(0), m_currentEditMotion(nullptr), m_currentNotify(nullptr)
{
}

UIKeyForm::~UIKeyForm()
{
}

void UIKeyForm::Draw()
{
	auto PrevCurrentMotion = m_currentEditMotion;
	m_currentEditMotion = ATools->GetCurrentMotion();
	if (!m_currentEditMotion || PrevCurrentMotion != m_currentEditMotion)
	{
		m_currentNotify = nullptr;
	}

	bool bMarksPresent12 = (m_currentEditMotion && m_currentEditMotion->marks.size() >= 2);
	bool bMarksPresent34 = (m_currentEditMotion && m_currentEditMotion->marks.size() == 4);

	bool Mark1 = bMarksPresent12 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar12 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar34;
	bool Mark2 = bMarksPresent12 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar12 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar34;
	bool Mark3 = bMarksPresent34 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar34;
	bool Mark4 = bMarksPresent34 || ((CAEPreferences*)EPrefs)->bAlwaysShowKeyBar34;

	if (!ImGui::Begin(NetAnomaly::ActorWorkspace::Timeline))
	{
		ImGui::End();
		return;
	}
	{
		float a, b, c;
		ATools->GetStatTime(a, b, c);


        const bool validClip = std::isfinite(a) && std::isfinite(b) && b > a;
        if (PrevCurrentMotion != m_currentEditMotion)
        {
            m_AutoChange = true;
            m_Position = a;
        }

        ImGui::BeginDisabled(!validClip);
        if (ImGui::Button(ICON_FA_PLAY "##preview_play"))
        {
            m_AutoChange = true;
            ATools->PlayMotion();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Play motion");
        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_PAUSE "##preview_pause"))
            ATools->PauseMotion();
        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_STOP "##preview_stop"))
        {
            ATools->StopMotion();
            m_AutoChange = true;
        }
        ImGui::SameLine(0, 16.f);
        ImGui::Checkbox("Follow playback", &m_AutoChange);
        ImGui::EndDisabled();
        if (validClip)
        {
            ImGui::SameLine(0, 16.f);
            ImGui::TextDisabled("%.2f / %.2f s", m_AutoChange ? c - a : m_Position - a, b - a);
        }

        if (!validClip)
        {
            ImGui::Separator();
            ImGui::TextDisabled("Select a motion in Asset Outliner to preview it here.");
            ImGui::End();
            return;
        }

        if (m_AutoChange && std::isfinite(c))
            m_Position = c;
        m_Position = std::clamp(m_Position, a, b);

        ImVec2 size(1.f, ImGui::GetTextLineHeight());
        if (ImGui::BeginTable("ActorMotionLanes", 3, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg))
        {
            ImGui::TableSetupColumn("Track", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 6.f);
            ImGui::TableSetupColumn("Range", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Edit", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 7.5f);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Time (s)");
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderFloat("##actor_seek", &m_Position, a, b, "%.2f s", ImGuiSliderFlags_AlwaysClamp))
                m_AutoChange = false;
            const auto rulerStart = ImGui::GetItemRectMin();
            const auto rulerEnd = ImGui::GetItemRectMax();
            const float rulerWidth = rulerEnd.x - rulerStart.x;
            const int tickCount = std::clamp(int(rulerWidth / 10.f), 2, 60);
            auto* painter = ImGui::GetWindowDrawList();
            for (int tick = 1; tick < tickCount; ++tick)
            {
                const float x = rulerStart.x + rulerWidth * float(tick) / float(tickCount);
                painter->AddLine(ImVec2(x, rulerEnd.y - (tick % 5 == 0 ? 6.f : 3.f)),
                    ImVec2(x, rulerEnd.y - 1.f), ImGui::GetColorU32(ImGuiCol_TextDisabled));
            }

            const bool enabled[] = { Mark1, Mark2, Mark3, Mark4 };
            const char* labels[] = { "Left 1", "Right 1", "Left 2", "Right 2" };
            for (int id = 0; id < 4; ++id)
            {
                if (!enabled[id])
                    continue;
                ImGui::PushID(id);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(labels[id]);
                ImGui::TableNextColumn();
                const auto p = ImGui::GetCursorScreenPos();
                const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
                const float height = ImGui::GetTextLineHeight();
                painter->AddRectFilled(p, ImVec2(p.x + width, p.y + height), ImGui::GetColorU32(ImGuiCol_FrameBg), 2.f);

                if (m_currentEditMotion && size_t(id) < m_currentEditMotion->marks.size())
                    for (const auto& range : m_currentEditMotion->marks[id].intervals)
                    {
                        if (!std::isfinite(range.first) || !std::isfinite(range.second))
                            continue;
                        const float lo = std::clamp(range.first / (b - a), 0.f, 1.f);
                        const float hi = std::clamp(range.second / (b - a), lo, 1.f);
                        if (hi > lo)
                            painter->AddRectFilled(ImVec2(p.x + lo * width, p.y + 2.f),
                                ImVec2(p.x + hi * width, p.y + height - 2.f),
                                ImGui::GetColorU32(ImGuiCol_HeaderActive), 2.f);
                    }
                const float cursor = p.x + (m_Position - a) * width / (b - a);
                painter->AddLine(ImVec2(cursor, p.y), ImVec2(cursor, p.y + height),
                    ImGui::GetColorU32(ImGuiCol_SliderGrabActive), 1.5f);
                ImGui::Dummy(ImVec2(width, height));
                ImGui::TableNextColumn();
                ImGui::BeginDisabled(!m_currentEditMotion || size_t(id) >= m_currentEditMotion->marks.size());
                if (ImGui::SmallButton("In")) SetMark(id, 1);
                ImGui::SameLine();
                if (ImGui::SmallButton("Out")) SetMark(id, 2);
                ImGui::SameLine();
                if (ImGui::SmallButton("Del")) SetMark(id, 3);
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        if (ImGui::CollapsingHeader("Playback options"))
        {
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.f);
            ImGui::SliderFloat("Preview LOD", &ATools->m_RenderObject.m_fLOD, 0.f, 1.f);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.f);
            if (ImGui::SliderFloat("Time scale", &m_TimeFactor, 0.05f, 1.f))
                EDevice->time_factor(m_TimeFactor);
        }

        // Existing notify tools share a pixel-width lookup. Keep rows bounded in a narrow dock.
        size.x = std::max(1.f, ImGui::GetContentRegionAvail().x - ImGui::GetFontSize() * 18.f);
        m_TempForPlotHistogram.resize(std::clamp(int(size.x), 1, 8192));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2, 0));

		if (m_currentEditMotion){
		
			bool NotifiesOpened = ImGui::TreeNode("Notifies");
			ImGui::SameLine(146);
			DrawNotify();
			ImGui::PlotHistogram("##animnotify", m_TempForPlotHistogram.data(), m_TempForPlotHistogram.size(), 0, NULL, 0.0f, 1.0f, size);

			auto& NotifyData = m_currentEditMotion->notify;
		
			if (NotifyData.NotifyToRemove) {
				NotifyData.NotifyTracks[std::get<0>(*NotifyData.NotifyToRemove)][std::get<2>(*NotifyData.NotifyToRemove)].Notifies.erase(std::get<1>(*NotifyData.NotifyToRemove));
				NotifyData.NotifyToRemove = nullptr;
			}

			if (NotifiesOpened) {

				if (ImGui::Button("Add")) {
					ImGui::OpenPopup("add_notify_bone");
				}

				if (ImGui::BeginPopup("add_notify_bone")) {
					int id = 0;
					auto bones = ATools->CurrentObject()->Bones();
					for (auto& bone : bones) {
						ImGui::PushID(id);
						if (ImGui::Button(bone->name.c_str()) && !NotifyData.NotifyTracks.contains(bone->name)) {
							NotifyData.NotifyTracks[bone->name] = {};
							m_currentNotify = nullptr;
						}
						ImGui::PopID();
					}
					ImGui::EndPopup();
				}

				int id = 0;

				shared_str ToRemove = "";
				int ToRemove2 = -1;
				for (auto& Track : NotifyData.NotifyTracks) {
					ImGui::PushID(id++);
					bool NotifyBoneOpened = ImGui::TreeNode(Track.first.c_str());
					ImGui::SameLine(146);
					DrawNotify(Track);
					ImGui::PlotHistogram("##animnotifytrack", m_TempForPlotHistogram.data(), m_TempForPlotHistogram.size(), 0, NULL, 0.0f, 1.0f, size);
					if (NotifyBoneOpened) {
						if (ImGui::Button("Add")) {
							Track.second.push_back({});
							m_currentNotify = nullptr;
						}
						ImGui::SameLine(146);
						if (ImGui::Button("Remove Bone")) {
							ToRemove = Track.first;
							m_currentNotify = nullptr;
						}
						for (int i = 0; i < Track.second.size(); ++i) {
							ImGui::PushID(id++);
							ImGui::Text(std::to_string(i).c_str());
							ImGui::SameLine(116);
							if (ImGui::Button("Del")) {
								ToRemove = Track.first;
								ToRemove2 = i;
								m_currentNotify = nullptr;
							}
							ImGui::SameLine(146);
							DrawNotify(Track.second[i]);
							ImGui::PlotHistogram("##animnotifytrackkeys", m_TempForPlotHistogram.data(), m_TempForPlotHistogram.size(), 0, NULL, 0.0f, 1.0f, size);
							ImVec2 ItemSize = ImGui::GetItemRectSize();
							if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
							{
								float a, b, c; // motion start and end time 
								ATools->GetStatTime(a, b, c);
								float motion_length = b - a;

								ImVec2 MousePos = ImGui::GetMousePos();
								ImVec2 ItemPos = ImGui::GetItemRectMin();
								float LocalPos = (MousePos.x - ItemPos.x) / ItemSize.x;
								float LocalPosA = (MousePos.x - ItemPos.x - NotifyWidth) / ItemSize.x;
								float LocalPosB = (MousePos.x - ItemPos.x + NotifyWidth) / ItemSize.x;

								float TimeOffset = detail::RoundToTwoDecimals(LocalPos * motion_length);
								float TimeOffsetA = detail::RoundToTwoDecimals(LocalPosA * motion_length);
								float TimeOffsetB = detail::RoundToTwoDecimals(LocalPosB * motion_length);

								auto& data = Track.second[i].Notifies;

								m_currentNotify = nullptr;
								for (auto& elem : data) {
									if (elem.first >= TimeOffsetA && elem.first <= TimeOffsetB) {
										m_currentNotify = &data[elem.first];
									}
								}
								if (!m_currentNotify) {
									data[TimeOffset] = {};
									m_currentNotify = &data[TimeOffset];
								}
							}
							else if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
							{
								float a, b, c;
								ATools->GetStatTime(a, b, c);
								float motion_length = b - a;

								ImVec2 MousePos = ImGui::GetMousePos();
								ImVec2 ItemPos = ImGui::GetItemRectMin();
								float LocalPos = (MousePos.x - ItemPos.x) / ItemSize.x;

								float TimeOffset = detail::RoundToTwoDecimals(LocalPos * motion_length);
								float Step = detail::RoundToTwoDecimals(motion_length / 100);

								auto& data = Track.second[i].Notifies;

								float ToErase = -1.f;

								for (auto [Time, _] : data)
								{
									if (Time > TimeOffset - Step && Time < TimeOffset + Step)
									{
										ToErase = Time;
										break;
									}
								}
								if (ToErase >= 0.f)
									data.erase(ToErase);
								m_currentNotify = nullptr;
							}
							ImGui::SameLine();
							if (ImGui::Button("Current keyframe")) {
								const float clipTime = detail::RoundToTwoDecimals(std::clamp(m_Position - a, 0.f, b - a));
                                const float tolerance = (b - a) * NotifyWidth / std::max(ItemSize.x, 1.f);
                                auto& data = Track.second[i].Notifies;
                                auto related = data.end();
                                for (auto it = data.begin(); it != data.end(); ++it)
                                {
                                    if (std::abs(it->first - clipTime) <= tolerance &&
                                        (related == data.end() || std::abs(it->first - clipTime) < std::abs(related->first - clipTime)))
                                        related = it;
                                }
                                if (related != data.end() && related->first != clipTime)
                                {
                                    data[clipTime] = related->second;
                                    data.erase(related);
                                }
                                m_currentNotify = &data[clipTime];
							}
							ImGui::PopID();
						}
						ImGui::Separator();
						ImGui::TreePop();
					}
					ImGui::PopID();
				}
				if (NotifyData.NotifyTracks.contains(ToRemove)) {
					if (ToRemove2 < 0) {
						NotifyData.NotifyTracks.erase(ToRemove);
					}
					else {
						NotifyData.NotifyTracks[ToRemove].erase(NotifyData.NotifyTracks[ToRemove].begin() + ToRemove2);
					}
				}
				ImGui::TreePop();
			}
		}
		ImGui::PopStyleVar();
	
		if (m_currentNotify) {
			ImGui::Text("External ref");
			ImGui::SameLine(150);
			auto InputTextLambda = [&](const char* label, shared_str& str)
			{
				char buff[64] = {};
				if (str.size()) {
					std::snprintf(buff, sizeof(buff), "%s", str.c_str());
				}
				ImGui::InputText(label, buff, 64);
				str = buff;
			};
			InputTextLambda("ExternalRef", m_currentNotify->ExternalRef);
		}
	}
	ImGui::End();
}

inline bool interval_comparer(const motion_marks::interval& i1, const motion_marks::interval& i2)
{
	return (i1.first < i2.first);
}
void UIKeyForm::SetMark(int id, int action)
{
	if (!m_currentEditMotion)
		return;

	if (id < 0 || size_t(id) >= m_currentEditMotion->marks.size())
		return;

	motion_marks& M = m_currentEditMotion->marks[id];
	float a, b, c;
	ATools->GetStatTime(a, b, c);
	float cur_time = (m_AutoChange ? c : m_Position) - a;
	if (!std::isfinite(cur_time) || b <= a)
		return;
	cur_time = std::clamp(cur_time, 0.f, b - a);

	motion_marks::ITERATOR it = M.intervals.begin();
	motion_marks::ITERATOR it_e = M.intervals.end();

	if (action == 3)
	{ //del current

		for (; it != it_e; ++it)
		{
			motion_marks::interval& iv = *it;
			if (iv.first<cur_time && iv.second>cur_time)
			{
				M.intervals.erase(it);
				break;
			}
		}
	}
	else if (action == 2)
	{//up
		for (; it != it_e; ++it)
		{
			motion_marks::interval& iv = *it;
			if (iv.first<cur_time && iv.second>cur_time)
			{
				iv.second = cur_time;
				break;
			}
		}
	}
	else if (action == 1)
	{//down
		for (; it != it_e; ++it)
		{
			motion_marks::interval& iv = *it;
			if (iv.first<cur_time && iv.second>cur_time)
			{
				iv.first = cur_time;
				break;
			}
		}
		if (it == it_e)
		{//insert new
			M.intervals.push_back(motion_marks::interval(cur_time, b - a));
		}
	}

	std::sort(M.intervals.begin(), M.intervals.end(), interval_comparer);
}

void UIKeyForm::DrawNotify()
{
	std::memset(m_TempForPlotHistogram.data(), 0, sizeof(float) * m_TempForPlotHistogram.size());

	if (!m_currentEditMotion)
		return;

	float a, b, c;
	ATools->GetStatTime(a, b, c);
	float motion_length = b - a;

	if (motion_length == 0)
		return;

	float k_len = m_TempForPlotHistogram.size() / motion_length;
	for (auto& bone : m_currentEditMotion->notify.NotifyTracks)
	{
        for (auto& pair : bone.second)
        {
            for (auto [Time, Notify] : pair.Notifies)
            {
	            float Key = Time * k_len;

            	for (int KeyStart = std::max(int(Key) - NotifyWidth, 0);
            		KeyStart < std::min(int(Key) + NotifyWidth + 1, (int)m_TempForPlotHistogram.size());
            		KeyStart++)
            	{
            		if (KeyStart < 0)
            			continue;

            		m_TempForPlotHistogram[KeyStart] = 1;
            	}
            }
        }
	}
}

void UIKeyForm::DrawNotify(const NotifyTracksType::value_type& elem) {

	std::memset(m_TempForPlotHistogram.data(), 0, sizeof(float) * m_TempForPlotHistogram.size());

	float a, b, c;
	ATools->GetStatTime(a, b, c);
	float motion_length = b - a;

	if (motion_length == 0)
		return;

	float k_len = m_TempForPlotHistogram.size() / motion_length;
	for (auto& pair : elem.second) {
		for (auto [Time, Notify] : pair.Notifies)
		{
			float Key = Time * k_len;

			for (int i = std::max(int(Key) - NotifyWidth, 0);
				i < std::min(int(Key) + NotifyWidth + 1, (int)m_TempForPlotHistogram.size());
				++i) {
				m_TempForPlotHistogram[i] = 1;
			}

		}
	}
}

void UIKeyForm::DrawNotify(const NotifyTrack& elem) {
	std::memset(m_TempForPlotHistogram.data(), 0, sizeof(float) * m_TempForPlotHistogram.size());

	float a, b, c;
	ATools->GetStatTime(a, b, c);
	float motion_length = b - a;

	if (motion_length == 0)
		return;

	float k_len = m_TempForPlotHistogram.size() / motion_length;
	for (auto [Time, Notify] : elem.Notifies)
	{
		float Key = Time * k_len;

		for (int i = std::max(int(Key) - NotifyWidth, 0);
			i < std::min(int(Key) + NotifyWidth + 1, (int)m_TempForPlotHistogram.size());
			++i) {
			m_TempForPlotHistogram[i] = 1;
		}
	}
}

