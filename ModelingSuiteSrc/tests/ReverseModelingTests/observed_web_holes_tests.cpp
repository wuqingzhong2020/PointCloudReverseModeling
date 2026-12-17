/*
 * 文件描述：以独立构造的圆孔、旋转长圆孔、随机缺点、遮挡和外边缺口验证腹板孔识别。
 * 核对半径过滤、开关、精确圆弧 STEP、命令记录与撤销回放；不启动界面。
 */
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <thread>

#include <gtest/gtest.h>

#include "commands/CommandService.h"
#include "commands/Json.h"
#include "geometry/Geometry.h"
#include "geometry/ObservedWebHoles.h"
#include "geometry/OtherModelRecognition.h"

namespace
{
using namespace reverse;
CloudData perforatedScan(bool occlusion = false)
{
    CloudData cloud;
    const auto add=[&](double x,double y,double z){cloud.points.push_back({{x,y,z},0,cloud.points.size()});};
    for(int x=-400;x<=400;x+=2)
    {
        for(int y=-150;y<=150;y+=2)
        {
            const double u=(x-150)*std::cos(0.4)+y*std::sin(0.4);
            const double v=-(x-150)*std::sin(0.4)+y*std::cos(0.4);
            const bool hole=std::hypot(x+250,y+70)<15 || std::hypot(x+250,y-70)<8 ||
                std::hypot(std::max(std::abs(u)-40,0.0),v)<20;
            if(occlusion && std::hypot(x+30,y+70)<20) {add(x,y,80);continue;}
            if(std::hypot(x-395,y-70)<14) continue; // 与外边界相连，不能当作内孔。
            if((x*17+y*29)%997==0) continue; // 零散缺点。
            add(x,y,hole?-40:0); // 孔下背景点不能把孔填掉。
        }
        for(int w=0;w<=10;++w) {add(x,-150+w,100);add(x,140+w,100);}
    }
    return cloud;
}
const RecognizedPlate &web(const PlateRecognition &r) {return r.plates.front();}

TEST(ObservedWebHoles, DetectsRoundAndRotatedSlotWithoutTreatingOcclusionAsHole)
{
    for(bool occluded:{false,true})
    {
        const auto r=recognizePlates(perforatedScan(occluded),BeamEstimate{});
        ASSERT_EQ(web(r).holes.size(),3u);
        std::vector<double> radii;
        std::size_t slots=0;
        for(const auto &h:web(r).holes)
        {
            radii.push_back(h.radiusMm);
            if(h.straightLengthMm>0)
            {
                ++slots;EXPECT_NEAR(h.straightLengthMm,80,5);
                EXPECT_NEAR(std::abs(h.direction.x),std::cos(0.4),0.04);
            }
        }
        std::sort(radii.begin(),radii.end());
        EXPECT_NEAR(radii[0],8,2);EXPECT_NEAR(radii[1],15,2);EXPECT_NEAR(radii[2],20,2);
        EXPECT_EQ(slots,1u);
    }
}

TEST(ObservedWebHoles, OnlySparseMarginalReturnsWithSurfaceSupportAreAllowed)
{
    const auto count = [](double height, bool surface, bool ring)
    {
        CloudData cloud;
        // 每格中心放一个板面点，挖去圆盘。右边缘的一格或整圈叠加高点。
        for (int i = 0; i < 80; ++i)
            for (int j = 0; j < 80; ++j)
            {
                const double x = (i + .5) * 1.5, z = (j + .5) * 1.5;
                const double r = std::hypot(x - 60, z - 60);
                if (r < 18) continue;
                const bool test = ring ? r < 21 : i == 52 && j == 40;
                if (!test || surface) cloud.points.push_back({{x, 0, z}});
                if (test) cloud.points.push_back({{x, height, z}});
            }
        PlateRecognition recognition;
        recognition.surfaceNoiseMm = 1;
        recognition.plates.push_back({"web", {0, -10, 0}, {120, 0, 120}, 1, 10, 0, 14400});
        detail::recognizeWebHoles(cloud, recognition, {});
        return recognition.plates.front().holes.size();
    };
    EXPECT_EQ(count(5.4, true, false), 1u);
    EXPECT_EQ(count(5.4, false, false), 0u);
    EXPECT_EQ(count(5.4, true, true), 0u);
    EXPECT_EQ(count(60, true, false), 0u);
}

CloudData bracketScan(int sign, bool round)
{
    CloudData cloud;
    const auto add = [&](double x, double y, double z)
    {
        cloud.points.push_back({{sign * x, y, z}, 0, cloud.points.size()});
    };
    for (int x = -305; x <= 400; ++x)
    {
        for (int y = -110; y <= 110; ++y)
        {
            if (x > 300 && (std::abs(y) > 40 || (round && std::hypot(std::max(0, x - 360), y) > 40)))
                continue;
            if (std::hypot(x - 360, y) >= 16) add(x, y, 0);
        }
        if (x < -300 || x > 300) continue;
        for (int i = 0; i <= 10; ++i)
        {
            add(x, -120 + i, 100);
            add(x, 120 - i, 100);
        }
    }
    cloud.sourcePointCount = cloud.points.size();
    return cloud;
}

TEST(ObservedWebHoles, BothTemplatesKeepEndShapeAndBoreWhenTrimmingTheOppositeEnd)
{
    for (int sign : {-1, 1})
        for (bool round : {false, true})
        {
            SCOPED_TRACE(sign);
            SCOPED_TRACE(round);
            const auto cloud = bracketScan(sign, round);
            for (const std::string type : {"hbeam", "other"})
            {
                SCOPED_TRACE(type);
                const auto r = type == "other" ? recognizeOtherModel(cloud) : recognizePlates(cloud, estimateBeam(cloud));
                ASSERT_EQ(r.type, type);
                ASSERT_EQ(r.plates.size(), 3u);
                const auto &base = web(r);
                ASSERT_EQ(base.holes.size(), 1u);
                ASSERT_FALSE(base.outline.empty());
                EXPECT_EQ(std::count_if(base.outline.begin(), base.outline.end(),
                    [](const auto &edge) { return edge.arcMiddleMm.has_value(); }), round ? 1 : 0);
                PlateBuildOptions options;
                options.type = type;
                options.endOverhangToleranceMm = 150; // 大于突出长度，仍须保留局部突出。
                const auto model = buildRecognizedPlates(r, options);
                const auto &plate = model->summary().plates.front();
                ASSERT_TRUE(plate.thicknessMm);
                ASSERT_EQ(plate.holes.size(), 1u);
                EXPECT_NEAR(plate.maximumMm.x - plate.minimumMm.x, 700, 3);
                EXPECT_NEAR((sign > 0 ? plate.maximumMm.x : plate.minimumMm.x) - plate.holes.front().centerMm.x,
                            sign * 40, 2);
                options.recognizeWebHoles = false;
                const auto solid = buildRecognizedPlates(r, options);
                const double boreRadius = base.holes.front().radiusMm;
                EXPECT_NEAR(solid->summary().volumeMm3 - model->summary().volumeMm3,
                            std::numbers::pi * boreRadius * boreRadius * *plate.thicknessMm, 1e-4);
                const double extension = round ? 60 * 80 + 800 * std::numbers::pi : 100 * 80;
                // 已知两块 600×100 的翼板向下补齐 10 mm。检查实际实体体积，防止仅更新摘要。
                const double expected = (600 * 220 + extension + 2 * 600 * 110) * 10;
                EXPECT_NEAR(solid->summary().volumeMm3, expected, expected * .012);
            }
        }
}

TEST(ObservedWebHoles, BothTemplatesReconstructTwoIndependentBracketEnds)
{
    auto cloud = bracketScan(-1, true);
    for (auto p : bracketScan(1, true).points)
    {
        p.position.x += 1100;
        p.sourceIndex = cloud.points.size();
        cloud.points.push_back(p);
    }
    cloud.sourcePointCount = cloud.points.size();
    for (const std::string type : {"hbeam", "other"})
    {
        SCOPED_TRACE(type);
        const auto r = type == "other" ? recognizeOtherModel(cloud) : recognizePlates(cloud, estimateBeam(cloud));
        ASSERT_EQ(r.type, type);
        ASSERT_EQ(r.plateFrames.size(), 6u);
        PlateBuildOptions options;
        options.type = type;
        const auto model = buildRecognizedPlates(r, options);
        const auto &summary = model->summary();
        ASSERT_EQ(summary.solidCount, 6u);
        for (const auto id : {"hbeam-1-web", "hbeam-2-web"})
        {
            const auto it = std::find_if(summary.plates.begin(), summary.plates.end(),
                                        [&](const auto &p) { return p.id == id; });
            ASSERT_NE(it, summary.plates.end());
            ASSERT_EQ(it->holes.size(), 1u);
            EXPECT_NEAR(it->holes.front().radiusMm, 16, 1);
            EXPECT_EQ(std::count_if(it->outline.begin(), it->outline.end(),
                [](const auto &edge) { return edge.arcMiddleMm.has_value(); }), 1);
        }
    }
}

TEST(ObservedWebHoles, SeparatedPatchBeyondTheFlangesDoesNotMakeAWebExtension)
{
    auto cloud = bracketScan(1, false);
    std::erase_if(cloud.points, [](const auto &p) { return p.position.x > 300 && p.position.x < 345; });
    const auto r = recognizePlates(cloud, estimateBeam(cloud));
    ASSERT_TRUE(web(r).thicknessMm);
    EXPECT_TRUE(web(r).outline.empty());
    EXPECT_TRUE(web(r).holes.empty());
    EXPECT_NEAR(web(r).maximumMm.x - web(r).minimumMm.x, 605, 3);
}

TEST(ObservedWebHoles, RadiusThresholdAndSwitchChangeGeometryAndPreserveSourceCandidates)
{
    const auto r=recognizePlates(perforatedScan(),BeamEstimate{});
    ASSERT_EQ(web(r).holes.size(),3u);
    const auto all=buildRecognizedPlates(r,{false,0,true,0});
    const auto filtered=buildRecognizedPlates(r,{false,0,true,12});
    const auto disabled=buildRecognizedPlates(r,{false,0,false,0});
    EXPECT_EQ(all->summary().plates.front().holes.size(),3u);
    EXPECT_EQ(filtered->summary().plates.front().holes.size(),2u);
    EXPECT_TRUE(disabled->summary().plates.front().holes.empty());
    EXPECT_EQ(web(r).holes.size(),3u);
    EXPECT_EQ(all->summary().solidCount,3u);
    EXPECT_LT(all->summary().volumeMm3,filtered->summary().volumeMm3);
    EXPECT_LT(filtered->summary().volumeMm3,disabled->summary().volumeMm3);
    const auto file=std::filesystem::temp_directory_path()/
        ("observed-web-hole-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".step");
    const auto exported=exportStep(*all,file);
    EXPECT_TRUE(exported.valid);EXPECT_EQ(exported.solidCount,3u);
    std::filesystem::remove(file);
    EXPECT_THROW((void)buildRecognizedPlates(r,{false,0,true,-1}),GeometryError);
    std::stop_source stop;stop.request_stop();
    EXPECT_THROW((void)recognizePlates(perforatedScan(),BeamEstimate{},stop.get_token()),GeometryError);
}

TEST(ObservedWebHoles, OptionsSurviveUiCommandRecordingUndoAndReplay)
{
    const auto prefix=std::filesystem::temp_directory_path()/
        ("web-hole-command-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    auto pcd=prefix;pcd+=".pcd";auto script=prefix;script+=".py";
    const auto cloud=perforatedScan();
    {
        std::ofstream out(pcd);
        out<<"VERSION 0.7\nFIELDS x y z\nSIZE 4 4 4\nTYPE F F F\nCOUNT 1 1 1\nWIDTH "<<cloud.points.size()
           <<"\nHEIGHT 1\nPOINTS "<<cloud.points.size()<<"\nDATA ascii\n";
        for(const auto &p:cloud.points) out<<p.position.x<<' '<<p.position.y<<' '<<p.position.z<<'\n';
    }
    const auto wait=[](CommandService &s,const std::string &id)
    {
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(20);
        while(!s.task(id).finished() && std::chrono::steady_clock::now()<deadline) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        EXPECT_EQ(s.task(id).state,TaskState::Succeeded)<<s.task(id).message;
    };
    {
        CommandService service;
        wait(service,service.submitImport(pcd));
        wait(service,service.submitRecognizedReconstruct(false,service.project().revision,0,true,12));
        ASSERT_TRUE(service.project().model);
        EXPECT_EQ(service.project().model->plates.front().holes.size(),2u);
        wait(service,service.submitStartRecording(script));
        wait(service,service.submitRecognizedReconstruct(false,service.project().revision,0,false,12));
        EXPECT_TRUE(service.project().model->plates.front().holes.empty());
        wait(service,service.submitLine("project.undo"));
        EXPECT_TRUE(service.project().committedRecognitionOptions->recognizeWebHoles);
        EXPECT_DOUBLE_EQ(service.project().committedRecognitionOptions->minimumHoleRadiusMm,12);
        wait(service,service.submitStopRecording());
    }
    {
        CommandService replay;wait(replay,replay.submitScriptFile(script));
        ASSERT_TRUE(replay.project().model);
        EXPECT_EQ(replay.project().model->plates.front().holes.size(),2u);
        EXPECT_EQ(toJson(replay.project())["model"]["recognitionOptions"]["minimumHoleRadiusMm"],12);
    }
    std::filesystem::remove(pcd);std::filesystem::remove(script);
}
}
