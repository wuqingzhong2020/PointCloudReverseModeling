/*
 * 文件描述：
 * 用独立构造的顶边/底面采样验证逐板识别、底板最大值估算、证据不足、默认单侧及显式镜像。
 * 检查底板夹持、翼板底面对齐、有界端部收齐及显示、STEP 数据一致性。
 */
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <random>
#include <thread>

#include <gtest/gtest.h>

#include "commands/CommandService.h"
#include "commands/Json.h"
#include "geometry/Geometry.h"
#include "geometry/ModelTransform.h"
#include "workbench/ModelDisplayData.h"

namespace
{
using namespace reverse;

CloudData observedTray(double firstThickness = 8, double secondThickness = 12)
{
    CloudData cloud;
    std::mt19937 generator(201);
    std::uniform_real_distribution<double> noise(-0.02, 0.02);
    const auto add = [&](double x, double y, double z)
    { cloud.points.push_back({{x + noise(generator), y + noise(generator), z + noise(generator)}, 0, 0}); };
    for (int x = -500; x <= 500; x += 5)
    {
        for (int y = -100; y <= 100; y += 5)
        {
            add(x, y, 0);
        }
        for (int across = 0; across <= 10; ++across)
        {
            add(x, -100 + across * firstThickness / 10, 100);
            add(x, 100 - secondThickness + across * secondThickness / 10, 100);
        }
    }
    for (int y = -90; y <= 88; y += 2)
    {
        for (int across = 0; across <= 10; ++across)
        {
            add(-250 - 3 + across * 0.6, y, 100); // 6 mm 肋板。
            add(180 - 5 + across, y, 100);        // 10 mm 肋板。
        }
    }
    return cloud;
}

struct TrayPlacement
{
    Vec3 center;
    double angle;
    double thickness;
};

void appendTray(CloudData &cloud, const TrayPlacement &tray)
{
    const double c = std::cos(tray.angle), s = std::sin(tray.angle);
    const auto samples = observedTray(tray.thickness, tray.thickness);
    for (const auto &point : samples.points)
    {
        const auto &p = point.position;
        const Vec3 q{tray.center.x + c * p.x - s * p.y, tray.center.y + s * p.x + c * p.y, tray.center.z + p.z};
        cloud.points.push_back({q, 0, cloud.points.size()});
    }
    cloud.sourcePointCount = cloud.points.size();
}

TEST(PlateRecognition, FourSeparatedHBeamsKeepTheirWorldPositionsAndIndependentThicknesses)
{
    const std::array<TrayPlacement, 4> trays{{
        {{-840, -350, 0}, 0.12, 8}, {{-660, 350, 140}, -0.25, 10},
        {{540, -350, -70}, -0.17, 12}, {{720, 350, 35}, 0.32, 14},
    }};
    CloudData cloud;
    cloud.originMm = {1e6, -2e6, 3e6};
    // 反向输入，避免用文件中的点序代替工件的空间次序。
    for (auto it = trays.rbegin(); it != trays.rend(); ++it)
        appendTray(cloud, *it);
    const auto recognition = recognizePlates(cloud, estimateBeam(cloud));
    ASSERT_EQ(recognition.plates.size(), 20u);
    ASSERT_EQ(recognition.plateFrames.size(), 20u);
    const auto model = buildRecognizedPlates(recognition);
    const auto &mesh = model->mesh();
    ASSERT_EQ(model->summary().solidCount, 20u);
    ASSERT_EQ(model->summary().recognizedPartFrames.size(), 20u);
    EXPECT_EQ(mesh.partIds, model->summary().partIds);
    for (std::size_t i = 0; i < trays.size(); ++i)
    {
        const auto &tray = trays[i];
        const auto prefix = "hbeam-" + std::to_string(i + 1) + "-";
        SCOPED_TRACE(prefix);
        for (const auto *role : {"web", "flange-bottom", "flange-top", "rib-1-right", "rib-2-right"})
            EXPECT_EQ(std::count(mesh.partIds.begin(), mesh.partIds.end(), prefix + role), 1);
        const auto web = std::ranges::find(recognition.plates, prefix + "web", &RecognizedPlate::id);
        ASSERT_NE(web, recognition.plates.end());
        ASSERT_TRUE(web->thicknessMm);
        EXPECT_NEAR(*web->thicknessMm, tray.thickness, 0.2);
        const auto frame = std::find_if(recognition.plateFrames.begin(), recognition.plateFrames.end(),
                                        [&](const auto &item) { return item.first == web->id; });
        ASSERT_NE(frame, recognition.plateFrames.end());
        const auto top = transformPoint(frame->second, {(web->minimumMm.x + web->maximumMm.x) / 2,
                                                       web->maximumMm.y, (web->minimumMm.z + web->maximumMm.z) / 2});
        const Vec3 expected{cloud.originMm.x + tray.center.x, cloud.originMm.y + tray.center.y,
                            cloud.originMm.z + tray.center.z};
        EXPECT_NEAR(top.x, expected.x, 1);
        EXPECT_NEAR(top.y, expected.y, 1);
        EXPECT_NEAR(top.z, expected.z, 0.1);

        // 用输入的已知姿态反算实际几何顶点，避免仅验证识别摘要、遗漏装配时的错位。
        const double c = std::cos(tray.angle), s = std::sin(tray.angle);
        std::size_t corners = 0;
        for (const auto &key : mesh.keyPoints)
        {
            if (mesh.partIds.at(key.partIndex) != web->id) continue;
            const double dx = key.positionMm.x - expected.x, dy = key.positionMm.y - expected.y;
            EXPECT_NEAR(std::abs(c * dx + s * dy), 500, 1);
            EXPECT_NEAR(std::abs(c * dy - s * dx), 100 - tray.thickness, 1);
            EXPECT_NEAR(std::abs(key.positionMm.z - expected.z + tray.thickness / 2), tray.thickness / 2, 0.2);
            ++corners;
        }
        EXPECT_EQ(corners, 8u);
    }
    const auto changed = changeModelThickness(*model, {{"hbeam-3-web"}, 18});
    const auto thicknesses = inspectModelThickness(*changed, {"hbeam-1-web", "hbeam-3-web"});
    EXPECT_NEAR(thicknesses.at("hbeam-1-web").thicknessMm, 8, 0.2);
    EXPECT_NEAR(thicknesses.at("hbeam-3-web").thicknessMm, 18, 1e-6);
    EXPECT_TRUE(model->summary().thicknessOverrides.empty());
}

TEST(PlateRecognition, AutoDetectsSeparatedBeamsAndHonorsExplicitTemplates)
{
    CloudData cloud;
    appendTray(cloud, {{-600, 0, 0}, .12, 8});
    appendTray(cloud, {{600, 0, 25}, -.17, 12});
    const auto estimate = estimateBeam(cloud);
    PlateBuildOptions options;
    options.type = "auto";
    const auto automatic = recognizeWorkpiece(cloud, estimate, options);
    EXPECT_EQ(automatic.type, "hbeam");
    EXPECT_EQ(automatic.plates.size(), 10u);
    EXPECT_EQ(automatic.plateFrames.size(), 10u);
    options.type = "other";
    const auto explicitOther = recognizeWorkpiece(cloud, estimate, options, automatic);
    EXPECT_EQ(explicitOther.type, "other");
    options.type = "hbeam";
    EXPECT_EQ(recognizeWorkpiece(cloud, estimate, options, explicitOther).type, "hbeam");
    options.type = "tbar";
    options.maximumBaseWidthMm = 30;
    EXPECT_THROW((void)recognizeWorkpiece(cloud, estimate, options, automatic), GeometryError);
}

TEST(PlateRecognition, AutoRejectsAnIsolatedSurfaceAndHonorsCancellation)
{
    auto cloud = observedTray();
    std::erase_if(cloud.points, [](const auto &p) { return p.position.z > 1; });
    const auto estimate = estimateBeam(cloud);
    PlateBuildOptions options;
    const auto surface = recognizeWorkpiece(cloud, estimate, options);
    ASSERT_EQ(surface.plates.size(), 1u);
    options.type = "auto";
    try
    {
        (void)recognizeWorkpiece(cloud, estimate, options, surface);
        FAIL() << "A single surface is not enough to identify the workpiece";
    }
    catch (const GeometryError &error)
    {
        EXPECT_EQ(error.code(), "unrecognized_workpiece");
    }
    std::stop_source stop;
    stop.request_stop();
    try
    {
        (void)recognizeWorkpiece(cloud, estimate, options, surface, stop.get_token());
        FAIL() << "Cancellation must not trigger another matching attempt";
    }
    catch (const GeometryError &error)
    {
        EXPECT_EQ(error.code(), "cancelled");
    }
    options.mirrorSymmetry = true;
    EXPECT_THROW((void)recognizeWorkpiece(cloud, estimate, options), GeometryError);
}

TEST(PlateRecognition, LocallyRaisedFlangeKeepsItsFullLengthAndProfile)
{
    auto cloud = observedTray();
    for (auto &sample : cloud.points)
    {
        auto &p = sample.position;
        if (p.z > 80 && p.y > 87 && std::abs(p.x) < 100) p.z += 90;
    }
    const auto recognition = recognizePlates(cloud, estimateBeam(cloud));
    ASSERT_EQ(recognition.plates.size(), 5u);
    for (const auto &plate : recognition.plates)
        if (plate.id.starts_with("flange-"))
            EXPECT_NEAR(plate.maximumMm.x - plate.minimumMm.x, 1000, 1);
    const auto raised = std::ranges::find_if(recognition.plates, [](const auto &plate)
    {
        return plate.id.starts_with("flange-") && plate.maximumMm.y - plate.minimumMm.y > 180;
    });
    ASSERT_NE(raised, recognition.plates.end());
    EXPECT_FALSE(raised->outline.empty());
}

TEST(PlateRecognition, WebOcclusionAndSeparateFlatObstacleDoNotSplitAnHBeam)
{
    auto cloud = observedTray();
    // 腹板上横贯宽度的缺测带，但两侧翼板顶边连续。
    std::erase_if(cloud.points, [](const auto &p) { return p.position.z < 1 && std::abs(p.position.x) < 25; });
    const auto original = cloud.points.size();
    // 点数足以成为分件候选的独立小平面，没有翼板依据。
    for (int x = -16; x <= 16; ++x)
        for (int y = 210; y < 250; ++y)
            cloud.points.push_back({{static_cast<double>(x), static_cast<double>(y), 45}, 0, cloud.points.size()});
    const auto recognition = recognizePlates(cloud, estimateBeam(cloud));
    ASSERT_EQ(recognition.plates.size(), 5u);
    const auto &web = recognition.plates.front();
    EXPECT_EQ(web.id, "web");
    EXPECT_NEAR(web.maximumMm.x - web.minimumMm.x, 1000, 1);
    const auto model = buildRecognizedPlates(recognition);
    const auto complete = reconstructModelObstacles(*model, cloud, recognition);
    ASSERT_EQ(complete->summary().obstacleParts.size(), 1u);
    EXPECT_EQ(complete->summary().obstacleParts.begin()->second.supportPoints, cloud.points.size() - original);
}

TEST(PlateRecognition, LowSupportAcrossTheGapDoesNotJoinTwoHBeams)
{
    CloudData cloud;
    appendTray(cloud, {{0, -240, 0}, 0, 8});
    appendTray(cloud, {{0, 240, 0}, 0, 12});
    // 台架横梁在 XY 投影中一直连到两件的翼板下方，Z 方向有明确空层。
    for (int x = -25; x <= 25; ++x)
        for (int y = -145; y <= 145; ++y)
            cloud.points.push_back({{double(x), double(y), -65}, 0, cloud.points.size()});
    const auto recognition = recognizePlates(cloud, estimateBeam(cloud));
    ASSERT_EQ(recognition.plates.size(), 10u);
    EXPECT_EQ(recognition.plateFrames.size(), 10u);
    EXPECT_EQ(buildRecognizedPlates(recognition)->summary().solidCount, 10u);
}

TEST(PlateRecognition, ParallelRailsWithoutAFullWebAreNotAnAdditionalHBeam)
{
    CloudData cloud;
    appendTray(cloud, {{-1200, 0, 0}, 0, 8});
    appendTray(cloud, {{0, 0, 0}, 0, 12});
    const auto start = cloud.points.size();
    appendTray(cloud, {{1200, 0, 0}, 0, 10});
    // 第三区域有两条清晰的纵向条带和窄横撑，腹板高度只有中间一条窄带有支持。
    for (std::size_t i = start; i < cloud.points.size(); ++i)
    {
        auto &p = cloud.points[i].position;
        if (p.z < 1 && std::abs(p.x - 1200) > 8) p.y *= .2;
    }
    const auto recognition = recognizePlates(cloud, estimateBeam(cloud));
    ASSERT_EQ(recognition.plates.size(), 10u);
    EXPECT_EQ(recognition.plateFrames.size(), 10u);
    for (const auto &[id, frame] : recognition.plateFrames) EXPECT_LT(frame.originMm.x, 500);
}

TEST(PlateRecognition, TwoCloseHBeamsAndAnIndependentObstacleStaySeparate)
{
    CloudData cloud;
    appendTray(cloud, {{-525, 0, 0}, 0, 8});
    appendTray(cloud, {{525, 0, 0}, 0, 12});
    // 两件端部间隔 50 mm。单个散点不能把工件连起来，旁边的独立面仍应生成障碍物。
    cloud.points.push_back({{0, 0, 0}, 0, cloud.points.size()});
    const auto start = cloud.points.size();
    for (int x = -20; x <= 20; ++x)
        for (int y = 210; y < 250; ++y)
            cloud.points.push_back({{double(x), double(y), 45}, 0, cloud.points.size()});
    const auto recognition = recognizePlates(cloud, estimateBeam(cloud));
    ASSERT_EQ(recognition.plates.size(), 10u);
    const auto model = buildRecognizedPlates(recognition);
    const auto complete = reconstructModelObstacles(*model, cloud, recognition);
    ASSERT_EQ(complete->summary().obstacleParts.size(), 1u);
    EXPECT_EQ(complete->summary().obstacleParts.begin()->second.supportPoints, cloud.points.size() - start);
    EXPECT_EQ(complete->summary().solidCount, 11u);
}

TEST(PlateRecognition, EachHBeamSnapsItsOwnEndsAndMirrorsAboutItsOwnWeb)
{
    CloudData cloud;
    appendTray(cloud, {{-650, 0, 0}, 0, 8});
    appendTray(cloud, {{650, 0, 160}, 0.2, 12});
    auto recognition = recognizePlates(cloud, estimateBeam(cloud));
    ASSERT_EQ(recognition.plates.size(), 10u);
    for (const std::string prefix : {"hbeam-1-", "hbeam-2-"})
    {
        const bool first = prefix == "hbeam-1-";
        auto &plates = recognition.plates;
        const auto web = std::ranges::find(plates, prefix + "web", &RecognizedPlate::id);
        const auto wing = std::ranges::find(plates, prefix + "flange-bottom", &RecognizedPlate::id);
        const auto other = std::ranges::find(plates, prefix + "flange-top", &RecognizedPlate::id);
        ASSERT_NE(web, plates.end());
        ASSERT_NE(wing, plates.end());
        ASSERT_NE(other, plates.end());
        wing->minimumMm.x = other->minimumMm.x = web->minimumMm.x + (first ? 10 : 40);
        wing->maximumMm.x = other->maximumMm.x = web->maximumMm.x - (first ? 40 : 10);
    }
    const auto model = buildRecognizedPlates(recognition, PlateBuildOptions{true, 12});
    const auto &summary = model->summary();
    EXPECT_EQ(summary.solidCount, 18u);
    ASSERT_EQ(summary.recognizedPartFrames.size(), 18u);
    for (const std::string prefix : {"hbeam-1-", "hbeam-2-"})
    {
        SCOPED_TRACE(prefix);
        const bool first = prefix == "hbeam-1-";
        const auto &plates = summary.plates;
        const auto web = std::ranges::find(plates, prefix + "web", &RecognizedPlate::id);
        const auto source = std::ranges::find(recognition.plates, prefix + "web", &RecognizedPlate::id);
        const auto mirror = std::ranges::find(plates, prefix + "flange-bottom-mirror", &RecognizedPlate::id);
        ASSERT_NE(web, plates.end());
        ASSERT_NE(source, recognition.plates.end());
        ASSERT_NE(mirror, plates.end());
        EXPECT_DOUBLE_EQ(web->minimumMm.x, source->minimumMm.x + (first ? 10 : 0));
        EXPECT_DOUBLE_EQ(web->maximumMm.x, source->maximumMm.x - (first ? 0 : 10));
        EXPECT_DOUBLE_EQ(mirror->maximumMm.y, (web->minimumMm.y + web->maximumMm.y) / 2);
        const auto &frame = summary.recognizedPartFrames.at(mirror->id);
        const auto mirroredEnd = transformPoint(frame, {0, mirror->minimumMm.y, 0});
        EXPECT_NEAR(mirroredEnd.x, first ? -650 : 650, 1);
        EXPECT_NEAR(mirroredEnd.z, first ? -108 : 48, 0.25);
    }
}

TEST(PlateRecognition, MeasuresDifferentPlateWidthsAndActualStations)
{
    const auto cloud = observedTray();
    const auto recognition = recognizePlates(cloud, BeamEstimate{});
    ASSERT_EQ(recognition.plates.size(), 5u);
    const auto &bottom = recognition.plates.front();
    ASSERT_TRUE(bottom.thicknessMm);
    EXPECT_DOUBLE_EQ(*bottom.thicknessMm,
                     std::max(*recognition.plates[1].thicknessMm, *recognition.plates[2].thicknessMm));
    EXPECT_NEAR(*bottom.thicknessMm, 12, 0.15);
    EXPECT_EQ(bottom.method, "inferred_side_plate_max");
    EXPECT_NEAR(bottom.maximumMm.y, 0, 0.1);
    EXPECT_DOUBLE_EQ(bottom.minimumMm.y, bottom.maximumMm.y - *bottom.thicknessMm);
    EXPECT_DOUBLE_EQ(bottom.minimumMm.z, recognition.plates[1].maximumMm.z);
    EXPECT_DOUBLE_EQ(bottom.maximumMm.z, recognition.plates[2].minimumMm.z);
    EXPECT_NEAR(*recognition.plates[1].thicknessMm, 12, 0.15); // 框架 z 轴为项目 -Y。
    EXPECT_NEAR(*recognition.plates[2].thicknessMm, 8, 0.15);
    EXPECT_NEAR(*recognition.plates[3].thicknessMm, 6, 0.15);
    EXPECT_NEAR(*recognition.plates[4].thicknessMm, 10, 0.15);
    EXPECT_NEAR((recognition.plates[3].minimumMm.x + recognition.plates[3].maximumMm.x) / 2, -250, 0.1);
    EXPECT_NEAR((recognition.plates[4].minimumMm.x + recognition.plates[4].maximumMm.x) / 2, 180, 0.1);
    const auto model = buildRecognizedPlates(recognition);
    EXPECT_EQ(model->summary().solidCount, 5u);
    EXPECT_EQ(model->summary().surfaceCount, 0u);
    EXPECT_FALSE(model->summary().parameters.mirrorSymmetry);
    const auto display = workbench::makeModelDisplayParts(model->mesh(), model->summary(), {});
    ASSERT_EQ(display.size(), 5u);
    EXPECT_FALSE(display.front().thicknessUnresolved);
    EXPECT_TRUE(display.front().thicknessEstimated);
    EXPECT_EQ(display.front().thicknessMm, bottom.thicknessMm);
    for (std::size_t index = 1; index < display.size(); ++index)
    {
        EXPECT_EQ(display[index].thicknessMm, recognition.plates[index].thicknessMm);
        EXPECT_FALSE(display[index].thicknessEstimated);
        EXPECT_DOUBLE_EQ(recognition.plates[index].minimumMm.y,
                         index <= 2 ? bottom.minimumMm.y : bottom.maximumMm.y);
    }
}

TEST(PlateRecognition, TakesThickerSideRegardlessOfSideOrder)
{
    for (const bool swapSides : {false, true})
    {
        const auto cloud = observedTray(swapSides ? 16 : 10, swapSides ? 10 : 16);
        const auto recognition = recognizePlates(cloud, BeamEstimate{});
        ASSERT_GE(recognition.plates.size(), 3u);
        ASSERT_TRUE(recognition.plates.front().thicknessMm);
        ASSERT_TRUE(recognition.plates[1].thicknessMm);
        ASSERT_TRUE(recognition.plates[2].thicknessMm);
        EXPECT_NEAR(*recognition.plates[1].thicknessMm, swapSides ? 10 : 16, 0.15);
        EXPECT_NEAR(*recognition.plates[2].thicknessMm, swapSides ? 16 : 10, 0.15);
        EXPECT_NEAR(*recognition.plates.front().thicknessMm, 16, 0.15);
        EXPECT_DOUBLE_EQ(*recognition.plates.front().thicknessMm,
                         std::max(*recognition.plates[1].thicknessMm, *recognition.plates[2].thicknessMm));
    }
}

TEST(PlateRecognition, MirrorsAboutBottomMidplaneAndExportsEstimatedSolid)
{
    const auto recognition = recognizePlates(observedTray(), BeamEstimate{});
    const auto model = buildRecognizedPlates(recognition, PlateBuildOptions{true});
    EXPECT_EQ(model->summary().solidCount, 9u);
    EXPECT_EQ(model->summary().surfaceCount, 0u);
    EXPECT_EQ(model->summary().plates.size(), 9u);
    const auto &bottom = recognition.plates.front();
    const double plane = (bottom.minimumMm.y + bottom.maximumMm.y) / 2;
    for (std::size_t index = 1; index < recognition.plates.size(); ++index)
    {
        const auto &mirror = model->summary().plates[recognition.plates.size() + index - 1];
        EXPECT_DOUBLE_EQ(mirror.minimumMm.y, 2 * plane - recognition.plates[index].maximumMm.y);
        EXPECT_NEAR(mirror.maximumMm.y, index <= 2 ? plane : bottom.minimumMm.y, 1e-9);
        if (index <= 2)
        {
            EXPECT_DOUBLE_EQ(model->summary().plates[index].minimumMm.y, plane);
        }
        EXPECT_TRUE(mirror.method.starts_with("explicit_mirror_"));
    }
    const auto &plates = model->summary().plates;
    for (std::size_t i = 0; i < plates.size(); ++i)
    {
        for (std::size_t j = i + 1; j < plates.size(); ++j)
        {
            const auto &a = plates[i];
            const auto &b = plates[j];
            const double overlapX = std::min(a.maximumMm.x, b.maximumMm.x) - std::max(a.minimumMm.x, b.minimumMm.x);
            const double overlapY = std::min(a.maximumMm.y, b.maximumMm.y) - std::max(a.minimumMm.y, b.minimumMm.y);
            const double overlapZ = std::min(a.maximumMm.z, b.maximumMm.z) - std::max(a.minimumMm.z, b.minimumMm.z);
            EXPECT_TRUE(overlapX <= 1e-8 || overlapY <= 1e-8 || overlapZ <= 1e-8) << a.id << " / " << b.id;
        }
    }
    const auto file =
        std::filesystem::temp_directory_path() /
        ("recognized-plates-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".step");
    const auto result = exportStep(*model, file);
    EXPECT_TRUE(result.valid);
    EXPECT_EQ(result.solidCount, 9u);
    EXPECT_EQ(result.surfaceCount, 0u);
    std::filesystem::remove(file);
}

TEST(PlateRecognition, SnapsOnlyEndOverhangsWithinConfiguredTolerance)
{
    auto recognition = recognizePlates(observedTray(), BeamEstimate{});
    recognition.plates[0].minimumMm.x = -510;
    recognition.plates[0].maximumMm.x = 540;
    recognition.plates[1].minimumMm.x = -500;
    recognition.plates[1].maximumMm.x = 500;
    recognition.plates[2].minimumMm.x = -498;
    recognition.plates[2].maximumMm.x = 498;
    const auto aligned = buildRecognizedPlates(recognition, PlateBuildOptions{false, 12});
    EXPECT_DOUBLE_EQ(aligned->summary().plates[0].minimumMm.x, -498); // 等于容差，也应收齐。
    EXPECT_DOUBLE_EQ(aligned->summary().plates[0].maximumMm.x, 540);  // 42 mm 突出，保留。
    EXPECT_FALSE(aligned->summary().warnings.empty());
    EXPECT_DOUBLE_EQ(aligned->summary().recognitionOptions.endOverhangToleranceMm, 12);
    EXPECT_DOUBLE_EQ(recognition.plates[0].minimumMm.x, -510); // 原始识别结果不能被改写。
    for (const double tolerance : {0.0, 11.9})
    {
        const auto retained = buildRecognizedPlates(recognition, PlateBuildOptions{false, tolerance});
        EXPECT_DOUBLE_EQ(retained->summary().plates[0].minimumMm.x, -510);
        EXPECT_DOUBLE_EQ(retained->summary().plates[0].maximumMm.x, 540);
    }
    const auto bothAligned = buildRecognizedPlates(recognition, PlateBuildOptions{false, 42});
    EXPECT_DOUBLE_EQ(bothAligned->summary().plates[0].minimumMm.x, -498);
    EXPECT_DOUBLE_EQ(bothAligned->summary().plates[0].maximumMm.x, 498);
    for (const double tolerance : {-1.0, 1001.0, std::numeric_limits<double>::quiet_NaN()})
    {
        EXPECT_THROW((void)buildRecognizedPlates(recognition, PlateBuildOptions{false, tolerance}), GeometryError);
    }
}

TEST(PlateRecognition, KeepsIndependentFlangeEndsWhenCloudBottomProtrudes)
{
    for (const int overhang : {20, 40})
    {
        auto cloud = observedTray();
        for (int x = 505; x <= 500 + overhang; x += 5)
        {
            for (int y = -100; y <= 100; y += 5)
            {
                cloud.points.push_back({{static_cast<double>(x), static_cast<double>(y), 0}, 0, 0});
                cloud.points.push_back({{-static_cast<double>(x), static_cast<double>(y), 0}, 0, 0});
            }
        }
        const auto recognition = recognizePlates(cloud, BeamEstimate{});
        ASSERT_GE(recognition.plates.size(), 3u);
        EXPECT_NEAR(recognition.plates[0].maximumMm.x, 500 + overhang, 0.1);
        EXPECT_NEAR(recognition.plates[1].maximumMm.x, 500, 0.1);
        EXPECT_NEAR(recognition.plates[2].maximumMm.x, 500, 0.1);
        const auto model = buildRecognizedPlates(recognition);
        EXPECT_NEAR(model->summary().plates[0].minimumMm.x, overhang <= 30 ? -500 : -540, 0.1);
        EXPECT_NEAR(model->summary().plates[0].maximumMm.x, overhang <= 30 ? 500 : 540, 0.1);
    }
}

TEST(PlateRecognition, DoesNotEstimateBottomWhenOneSideIsMissing)
{
    auto cloud = observedTray();
    std::erase_if(cloud.points,
                  [](const auto &point) { return point.position.z > 1 && point.position.y < -80; });
    const auto recognition = recognizePlates(cloud, BeamEstimate{});
    ASSERT_EQ(recognition.plates.size(), 1u);
    EXPECT_FALSE(recognition.plates.front().thicknessMm);
    EXPECT_EQ(recognition.plates.front().method, "observed_surface_thickness_unresolved");
    EXPECT_EQ(recognition.plates.front().minimumMm.y, recognition.plates.front().maximumMm.y);
}

TEST(PlateRecognition, DoesNotInventRibsForFlatCloudAndHonorsCancellation)
{
    auto cloud = observedTray();
    std::erase_if(cloud.points, [](const auto &point) { return point.position.z > 1; });
    const auto recognition = recognizePlates(cloud, BeamEstimate{});
    ASSERT_EQ(recognition.plates.size(), 1u);
    EXPECT_FALSE(recognition.plates.front().thicknessMm);
    const auto model = buildRecognizedPlates(recognition);
    EXPECT_EQ(model->summary().solidCount, 0u);
    EXPECT_EQ(model->summary().surfaceCount, 1u);
    const auto display = workbench::makeModelDisplayParts(model->mesh(), model->summary(), {});
    ASSERT_EQ(display.size(), 1u);
    EXPECT_TRUE(display.front().thicknessUnresolved);
    EXPECT_FALSE(display.front().thicknessEstimated);
    const auto file =
        std::filesystem::temp_directory_path() /
        ("unresolved-bottom-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".step");
    const auto exported = exportStep(*model, file);
    EXPECT_TRUE(exported.valid);
    EXPECT_EQ(exported.solidCount, 0u);
    EXPECT_EQ(exported.surfaceCount, 1u);
    std::filesystem::remove(file);
    std::stop_source cancelled;
    cancelled.request_stop();
    EXPECT_THROW((void)recognizePlates(cloud, BeamEstimate{}, cancelled.get_token()), GeometryError);
}

TEST(PlateRecognition, RejectsInconsistentThicknessBeforeBuilding)
{
    auto recognition = recognizePlates(observedTray(), BeamEstimate{});
    recognition.plates[1].thicknessMm = 99;
    EXPECT_THROW((void)buildRecognizedPlates(recognition), GeometryError);
    recognition.plates[1].thicknessMm = std::numeric_limits<double>::quiet_NaN();
    EXPECT_THROW((void)buildRecognizedPlates(recognition), GeometryError);
}

TEST(CommandService, ImportsRecognitionAndBuildsWithoutPresetParameters)
{
    const auto file =
        std::filesystem::temp_directory_path() /
        ("recognized-cloud-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".pcd");
    const auto cloud = observedTray();
    {
        std::ofstream output(file);
        output << "VERSION 0.7\nFIELDS x y z\nSIZE 4 4 4\nTYPE F F F\nCOUNT 1 1 1\nWIDTH " << cloud.points.size()
               << "\nHEIGHT 1\nPOINTS " << cloud.points.size() << "\nDATA ascii\n";
        for (const auto &point : cloud.points)
        {
            output << point.position.x << ' ' << point.position.y << ' ' << point.position.z << '\n';
        }
    }
    CommandService service;
    const auto wait = [&](const std::string &task, TaskState expected = TaskState::Succeeded)
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        while (!service.task(task).finished() && std::chrono::steady_clock::now() < deadline)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        EXPECT_EQ(service.task(task).state, expected) << service.task(task).message;
    };
    wait(service.submitImport(file));
    std::filesystem::remove(file);
    const auto imported = service.project();
    ASSERT_TRUE(imported.recognition);
    EXPECT_FALSE(toJson(imported).contains("suggestedParameters"));
    wait(service.submitRecognizedReconstruct(false, imported.revision, 12.5));
    const auto built = service.project();
    ASSERT_TRUE(built.model);
    EXPECT_TRUE(built.model->fromPointCloud);
    EXPECT_EQ(built.model->solidCount, 5u);
    EXPECT_EQ(built.model->surfaceCount, 0u);
    const auto bottom = toJson(built)["model"]["plates"][0];
    EXPECT_NEAR(bottom["thicknessMm"].get<double>(), 12, 0.15);
    EXPECT_EQ(bottom["method"], "inferred_side_plate_max");
    EXPECT_EQ(bottom["thicknessMm"], toJson(imported)["recognition"]["plates"][0]["thicknessMm"]);
    EXPECT_DOUBLE_EQ(toJson(built)["model"]["recognitionOptions"]["endOverhangToleranceMm"].get<double>(), 12.5);
    const auto stale = service.submitRecognizedReconstruct(true, imported.revision);
    wait(stale, TaskState::Failed);
    EXPECT_EQ(service.task(stale).errorCode, "stale_revision");
    wait(service.submitRecognizedReconstruct(true, built.revision));
    EXPECT_EQ(service.project().model->solidCount, 9u);
    EXPECT_EQ(service.project().model->surfaceCount, 0u);
}
} // namespace
