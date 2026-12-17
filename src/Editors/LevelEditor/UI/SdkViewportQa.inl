#pragma once
#include "../xrECore/Editor/SdkViewportQuality.h"
#include "Editor/Utils/SdkGrass.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <vector>

// Explicit opt-in, only in a fixture with the marker, never save a scene.
namespace SdkViewportQa
{
using Clock = std::chrono::steady_clock;
static unsigned frame = 0;
static bool active = false;
static unsigned groundFrame = 0;
static bool oldTerrain = false;
static bool capture = false;
static Fvector start, orientation;
static Clock::time_point begin;
static std::vector<double> legacy, current, layers, quality;

static void Start()
{
    if ((strstr(Core.Params, "-qa_terrain_before112") || strstr(Core.Params, "-qa_terrain_after112")) &&
        std::filesystem::is_regular_file("checks/lz112-terrain-fidelity.flag") &&
        strstr(Core.Params, "-scene l01_escape.level"))
    {
        if (SdkGrass::AimTerrainQa())
        {
            SdkSetTerrainPreview(true);
            groundFrame = 1;
        }
        else { Msg("! [SDK terrain QA] fixture aim failed"); xrLogger::FlushLog(); }
        return;
    }
    if (!strstr(Core.Params, "-qa_viewperf112") ||
        !std::filesystem::is_regular_file("checks/lz111-viewport-test.flag") ||
        !strstr(Core.Params, "-scene l01_escape.level"))
        return;
    auto& camera = UI->CurrentView().m_Camera;
    start.set(camera.GetPosition());
    orientation.set(camera.GetHPB());
    oldTerrain = SdkTerrainPreview();
    capture = !std::filesystem::exists("checks/sdk-terrain-fast.bmp") &&
              !std::filesystem::exists("checks/sdk-terrain-relief.bmp");
    legacy.reserve(144); current.reserve(144); layers.reserve(72); quality.reserve(72);
    active = true;
    frame = 0;
    Msg("* [SDK viewport QA] controlled native yaw: full warmup + legacy/optimized/optimized/legacy + two terrain modes");
}
static void BeforeFrame()
{
    if (!active) return;
    constexpr unsigned phase = 96;
    const unsigned mode = frame / phase;
    const unsigned angle = frame % phase;
    SdkSetLegacyMeshPass(mode == 1 || mode == 4);
    SdkSetTerrainBaseline(mode < 5);
    SdkSetTerrainPreview(mode == 6);
    // All three passes traverse the same deterministic camera arc after warm-up.
    auto& camera = UI->CurrentView().m_Camera;
    camera.Set(orientation.x + 0.75f * sinf(float(angle) * 0.068f),
               orientation.y, 0.f, start.x, start.y, start.z);
    UI->RedrawScene();
    begin = Clock::now();
}
static void AfterFrame()
{
    if (groundFrame && ++groundFrame == 42)
    {
        const char* path = SdkUseLegacyTerrainQa() ? "checks/sdk-ground-before.bmp" : "checks/sdk-ground-after.bmp";
        const bool captured = !std::filesystem::exists(path) && SdkSaveViewportFrame(path);
        groundFrame = 0;
        Msg("* [SDK terrain QA] fixed-camera %s=%s", path, captured ? "PASS" : "FAIL");
        xrLogger::FlushLog();
    }
    if (!active) return;
    constexpr unsigned phase = 96;
    const unsigned mode = frame / phase;
    const unsigned angle = frame % phase;
    const double ms = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
    if (mode > 0 && angle >= 24)
        (mode == 1 || mode == 4 ? legacy : mode == 2 || mode == 3 ? current : mode == 5 ? layers : quality).push_back(ms);
    if (capture && angle == 48 && (mode == 2 || mode == 6))
    {
        const char* path = mode == 2 ? "checks/sdk-terrain-fast.bmp" : "checks/sdk-terrain-relief.bmp";
        Msg("* [SDK viewport QA] viewport capture %s=%s", path, SdkSaveViewportFrame(path) ? "PASS" : "FAIL");
    }
    if (++frame != phase * 7) return;
    auto report = [](const char* label, std::vector<double>& ms) {
        std::sort(ms.begin(), ms.end());
        Msg("* [SDK viewport QA] %s frame_ms n=%zu median=%.3f p95=%.3f max=%.3f",
            label, ms.size(), ms[ms.size() / 2], ms[(ms.size() - 1) * 95 / 100], ms.back());
    };
    report("legacy mesh", legacy);
    report("optimized mesh", current);
    report("four layers and normal maps", layers);
    report("relief preview", quality);
    SdkSetLegacyMeshPass(false);
    SdkSetTerrainBaseline(false);
    SdkSetTerrainPreview(oldTerrain);
    UI->CurrentView().m_Camera.Set(orientation, start);
    UI->RedrawScene();
    active = false;
    Msg("* [SDK viewport QA] DONE");
    xrLogger::FlushLog();
}
}
