/*
 * 文件描述：
 * 验证显示网格按真实部件分组、板厚来自已生成模型，以及旋转框架和显示原点下的标注位置。
 * 覆盖部件排序变化和错误归属输入，避免着色或数值标注错配到其他板件。
 */
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <set>
#include <stdexcept>

#include <QTableWidget>
#include <QTreeWidget>
#include <gtest/gtest.h>

#include "TestApplication.h"
#include "geometry/Geometry.h"
#include "workbench/ModelDisplayData.h"
#include "workbench/ModelInspector.h"
#include "workbench/ModelLabelVisibility.h"
#include "workbench/PointCloudDisplayData.h"

TEST(ModelDisplay, EditedScanUsesCurrentThicknessWithoutStaleRecognitionRecords)
{
    const auto model = reverse::buildBeam({}, {1000, 200, 300, 20, 18, 13, {6.5, 993.5}, false, true});
    auto summary = model->summary();
    summary.fromPointCloud = true;
    summary.plates.clear(); // 与封板/交叉板优化失效支持点后的快照一致。
    summary.thicknessOverrides = reverse::inspectModelThickness(*model, summary.partIds);
    const auto display = reverse::workbench::makeModelDisplayParts(model->mesh(), summary, {});
    ASSERT_EQ(display.size(), summary.partIds.size());
    for (const auto &part : display)
    {
        EXPECT_EQ(part.thicknessMm, summary.thicknessOverrides.at(part.id).thicknessMm);
        EXPECT_FALSE(part.thicknessUnresolved);
    }
    auto invalid = summary;
    invalid.thicknessOverrides.erase(summary.partIds.front());
    EXPECT_THROW((void)reverse::workbench::makeModelDisplayParts(model->mesh(), invalid, {}), std::invalid_argument);
    invalid = summary;
    invalid.thicknessOverrides.begin()->second.thicknessMm = std::numeric_limits<double>::quiet_NaN();
    EXPECT_THROW((void)reverse::workbench::makeModelDisplayParts(model->mesh(), invalid, {}), std::invalid_argument);
}

namespace
{
using namespace reverse;
using namespace reverse::workbench;

TEST(ModelDisplay, PreservesPartMembershipAndModelMeasurements)
{
    const double axis = std::sqrt(0.5);
    const BeamFrame frame{{1000, -400, 200}, {axis, axis, 0}, {-axis, axis, 0}, {0, 0, 1}};
    const BeamParameters parameters{100, 40, 60, 4, 5, 3, {25, 75}, true, true};
    const Vec3 displayOrigin{970, -420, 180};
    const auto model = buildBeam(frame, parameters);
    const auto &mesh = model->mesh();
    const auto parts = makeModelDisplayParts(mesh, model->summary(), displayOrigin);
    ASSERT_EQ(parts.size(), 7u);
    std::vector<std::size_t> offsets(parts.size());
    std::set<std::array<double, 3>> colors;
    for (std::size_t triangle = 0; triangle < mesh.triangles.size(); ++triangle)
    {
        const auto owner = mesh.trianglePartIndices[triangle];
        const auto &part = parts.at(owner);
        ASSERT_EQ(part.id, mesh.partIds.at(owner));
        const auto &localTriangle = part.triangles.at(offsets[owner]++);
        for (std::size_t corner = 0; corner < 3; ++corner)
        {
            const auto &source = mesh.vertices.at(mesh.triangles[triangle][corner]);
            const auto &actual = part.vertices.at(localTriangle[corner]);
            EXPECT_DOUBLE_EQ(actual.x, source.x - displayOrigin.x);
            EXPECT_DOUBLE_EQ(actual.y, source.y - displayOrigin.y);
            EXPECT_DOUBLE_EQ(actual.z, source.z - displayOrigin.z);
        }
    }
    const auto &modelFrame = model->summary().frame; // 已包含截面方向交换，不能再次交换。
    for (std::size_t index = 0; index < parts.size(); ++index)
    {
        const auto &part = parts[index];
        EXPECT_EQ(offsets[index], part.triangles.size());
        EXPECT_EQ(part.keyPoints.size(), 8u);
        EXPECT_EQ(part.edges.size(), 12u);
        EXPECT_EQ(part.triangleFaceIndices.size(), part.triangles.size());
        EXPECT_EQ(std::set<std::uint32_t>(part.triangleFaceIndices.begin(), part.triangleFaceIndices.end()).size(), 6u);
        for (const auto &edge : part.edges)
        {
            ASSERT_GE(edge.size(), 2u);
            for (const auto &endpoint : {edge.front(), edge.back()})
                EXPECT_TRUE(std::any_of(part.keyPoints.begin(), part.keyPoints.end(), [&](const auto &vertex)
                { return std::hypot(vertex.x - endpoint.x, vertex.y - endpoint.y, vertex.z - endpoint.z) < 1e-8; }));
        }
        ASSERT_TRUE(part.thicknessMm);
        EXPECT_FALSE(part.thicknessEstimated);
        EXPECT_DOUBLE_EQ(*part.thicknessMm, part.id == "web" ? 4 : part.id.starts_with("flange-") ? 5 : 3);
        colors.insert(part.colorSrgb);
        for (const auto &direction : {modelFrame.xAxis, modelFrame.yAxis, modelFrame.zAxis})
        {
            const auto project = [direction](const Vec3 &point)
            {
                return point.x * direction.x + point.y * direction.y + point.z * direction.z;
            };
            double minimum = std::numeric_limits<double>::max();
            double maximum = std::numeric_limits<double>::lowest();
            for (const auto &point : part.vertices)
            {
                minimum = std::min(minimum, project(point));
                maximum = std::max(maximum, project(point));
            }
            for (const auto &face : part.labelFaces)
            {
                EXPECT_GE(project(face.position), minimum - 1e-8);
                EXPECT_LE(project(face.position), maximum + 1e-8);
            }
        }
    }
    EXPECT_EQ(colors.size(), 1u); // 未选中的各部件统一灰色，由真实拓扑轮廓区分。
    EXPECT_EQ(*colors.begin(), ModelColors::surface);
}

TEST(ModelDisplay, MultiBeamLabelsKeepLocalFrameAndStaggeredAnchorPositions)
{
    const BeamFrame frame{{1000, -400, 200}, {0, 1, 0}, {-1, 0, 0}, {0, 0, 1}};
    const auto beam = buildBeam(frame, BeamParameters{100, 40, 60, 4.25, 5.5, 3.75, {25}, false, false});
    auto mesh = beam->mesh();
    auto summary = beam->summary();
    const auto original = makeModelDisplayParts(mesh, summary, frame.originMm);
    summary.fromPointCloud = true;
    summary.frame = {};
    for (std::size_t i = 0; i < original.size(); ++i)
    {
        auto &plate = summary.plates.emplace_back();
        plate.id = "hbeam-2-" + original[i].id;
        plate.normalAxis = original[i].id == "web" ? 1 : original[i].id.starts_with("flange-") ? 2 : 0;
        plate.thicknessMm = original[i].thicknessMm;
        summary.recognizedPartFrames[plate.id] = frame;
        mesh.partIds[i] = summary.partIds[i] = plate.id;
    }
    const auto grouped = makeModelDisplayParts(mesh, summary, frame.originMm);
    ASSERT_EQ(grouped.size(), original.size());
    for (std::size_t i = 0; i < original.size(); ++i)
    {
        EXPECT_EQ(grouped[i].id, "hbeam-2-" + original[i].id);
        EXPECT_EQ(grouped[i].thicknessMm, original[i].thicknessMm);
        for (std::size_t side = 0; side < 2; ++side)
        {
            const auto &actual = grouped[i].labelFaces[side];
            const auto &expected = original[i].labelFaces[side];
            EXPECT_DOUBLE_EQ(actual.position.x, expected.position.x);
            EXPECT_DOUBLE_EQ(actual.position.y, expected.position.y);
            EXPECT_DOUBLE_EQ(actual.position.z, expected.position.z);
            EXPECT_DOUBLE_EQ(actual.normal.x, expected.normal.x);
            EXPECT_DOUBLE_EQ(actual.normal.y, expected.normal.y);
            EXPECT_DOUBLE_EQ(actual.normal.z, expected.normal.z);
        }
    }
}

TEST(ModelDisplay, InspectorKeepsDifferentWeldmentTypesInSeparateSelectableGroups)
{
    reverse::tests::ensureTestApplication();
    QWidget parent;
    ModelInspector inspector(&parent);
    ProjectSnapshot project;
    auto model = std::make_shared<ModelSummary>();
    auto mesh = std::make_shared<MeshData>();
    project.model = model;
    project.mesh = mesh;
    model->partIds = {"tbar-1-base", "hbeam-1-web", "other-1-base", "tbar-1-web", "other-1-wall-2"};
    mesh->partIds = model->partIds;
    mesh->vertices = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    for (std::uint32_t i = 0; i < mesh->partIds.size(); ++i)
    {
        mesh->triangles.push_back({0, 1, 2});
        mesh->trianglePartIndices.push_back(i);
    }
    inspector.setProject(project);
    auto *tree = inspector.tree();
    auto *root = tree->topLevelItem(0)->child(0);
    ASSERT_EQ(root->childCount(), 3);
    EXPECT_EQ(root->child(0)->text(0), QStringLiteral("T 排焊件 1"));
    EXPECT_EQ(root->child(1)->text(0), QStringLiteral("H 型钢焊件 1"));
    EXPECT_EQ(root->child(2)->text(0), QStringLiteral("其他焊件 1"));
    std::vector<std::string> selected;
    inspector.onPartsSelected = [&](const auto &ids) { selected = ids; };
    tree->setCurrentItem(root->child(0), 0, QItemSelectionModel::ClearAndSelect);
    EXPECT_EQ(selected, (std::vector<std::string>{"tbar-1-base", "tbar-1-web"}));
    tree->setCurrentItem(root->child(2), 0, QItemSelectionModel::ClearAndSelect);
    EXPECT_EQ(selected, (std::vector<std::string>{"other-1-base", "other-1-wall-2"}));
}

TEST(ModelDisplay, InspectorGroupsFourBeamsAndSelectsOnlyTheirParts)
{
    reverse::tests::ensureTestApplication();
    QWidget parent;
    ModelInspector inspector(&parent);
    ProjectSnapshot project;
    auto model = std::make_shared<ModelSummary>();
    auto mesh = std::make_shared<MeshData>();
    project.model = model;
    project.mesh = mesh;
    model->fromPointCloud = true;
    // 交错的部件顺序不能改变工件归属，障碍物保持独立。
    model->partIds = {"hbeam-1-web", "hbeam-2-web", "hbeam-3-web", "hbeam-4-web",
                      "hbeam-2-flange-top", "hbeam-1-flange-bottom", "hbeam-3-flange-bottom",
                      "hbeam-4-rib-1-right-mirror", "obstacle-1"};
    mesh->partIds = model->partIds;
    model->obstacleParts["obstacle-1"] = {};
    mesh->vertices = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    for (std::uint32_t i = 0; i < mesh->partIds.size(); ++i)
    {
        mesh->triangles.push_back({0, 1, 2});
        mesh->trianglePartIndices.push_back(i);
        if (model->obstacleParts.contains(mesh->partIds[i])) continue;
        auto &plate = model->plates.emplace_back();
        plate.id = mesh->partIds[i];
        plate.thicknessMm = 8;
    }
    inspector.setProject(project);
    auto *tree = inspector.tree();
    auto *root = tree->topLevelItem(0)->child(0);
    ASSERT_EQ(root->childCount(), 5);
    EXPECT_TRUE(root->text(0).contains(QStringLiteral("4 件")));
    EXPECT_EQ(root->child(4)->text(0), QStringLiteral("障碍物 1"));
    for (int i = 0; i < 4; ++i)
    {
        auto *beam = root->child(i);
        ASSERT_EQ(beam->childCount(), 2);
        EXPECT_EQ(beam->text(0), QStringLiteral("H 型钢焊件 %1").arg(i + 1));
        EXPECT_EQ(beam->child(0)->text(0), QStringLiteral("底板 / 腹板"));
    }
    EXPECT_EQ(root->child(3)->child(1)->text(0), QStringLiteral("肋板 1 / 筋板（右侧）（镜像）"));

    std::vector<std::string> selected;
    inspector.onPartsSelected = [&](const auto &ids) { selected = ids; };
    tree->setCurrentItem(root->child(1), 0, QItemSelectionModel::ClearAndSelect);
    EXPECT_EQ(selected, (std::vector<std::string>{"hbeam-2-web", "hbeam-2-flange-top"}));
    root->child(1)->child(0)->setSelected(true);
    EXPECT_EQ(selected.size(), 2u);
    root->child(0)->child(0)->setSelected(true);
    EXPECT_EQ(selected.size(), 3u);
    EXPECT_NE(std::find(selected.begin(), selected.end(), "hbeam-1-web"), selected.end());

    root->child(2)->setExpanded(false);
    inspector.selectPart("hbeam-3-web");
    EXPECT_TRUE(root->child(2)->isExpanded());
    EXPECT_EQ(tree->currentItem(), root->child(2)->child(0));
    EXPECT_EQ(tree->selectedItems().size(), 1);
    EXPECT_EQ(inspector.properties()->findItems(QStringLiteral("hbeam-3-web"), Qt::MatchExactly).size(), 1);
    EXPECT_EQ(inspector.properties()->findItems(QStringLiteral("H 型钢焊件 3"), Qt::MatchExactly).size(), 1);

    const auto single = buildBeam({}, BeamParameters{100, 40, 60, 4, 5, 0, {}, false});
    project.model = std::make_shared<ModelSummary>(single->summary());
    project.mesh = std::make_shared<MeshData>(single->mesh());
    inspector.setProject(project);
    root = tree->topLevelItem(0)->child(0);
    EXPECT_EQ(root->childCount(), 3);
    inspector.selectPart("web");
    EXPECT_EQ(tree->currentItem()->parent(), root);
    EXPECT_EQ(tree->currentItem()->text(0), QStringLiteral("底板 / 腹板"));
}

TEST(ModelDisplay, KeepsColorsAndLabelsWhenPartOrderingChanges)
{
    const auto model = buildBeam({}, BeamParameters{100, 40, 60, 4.25, 5.5, 3.75, {25, 75}, false, true});
    auto mesh = model->mesh();
    auto summary = model->summary();
    const auto original = makeModelDisplayParts(mesh, summary, {});
    const Vec3 shiftedOrigin{1e6, -2e6, 3e6};
    const auto shifted = makeModelDisplayParts(mesh, summary, shiftedOrigin);
    for (std::size_t index = 0; index < original.size(); ++index)
    {
        const auto &part = original[index];
        EXPECT_DOUBLE_EQ(shifted[index].boundsMinMm.x, part.boundsMinMm.x);
        EXPECT_DOUBLE_EQ(shifted[index].boundsMinMm.y, part.boundsMinMm.y);
        EXPECT_DOUBLE_EQ(shifted[index].boundsMinMm.z, part.boundsMinMm.z);
        EXPECT_DOUBLE_EQ(shifted[index].boundsMaxMm.x, part.boundsMaxMm.x);
        EXPECT_DOUBLE_EQ(shifted[index].boundsMaxMm.y, part.boundsMaxMm.y);
        EXPECT_DOUBLE_EQ(shifted[index].boundsMaxMm.z, part.boundsMaxMm.z);
        EXPECT_DOUBLE_EQ(part.boundsMinMm.x, std::min_element(part.vertices.begin(), part.vertices.end(),
            [](const auto &a, const auto &b) { return a.x < b.x; })->x);
        EXPECT_DOUBLE_EQ(part.boundsMaxMm.x, std::max_element(part.vertices.begin(), part.vertices.end(),
            [](const auto &a, const auto &b) { return a.x < b.x; })->x);
    }
    std::reverse(mesh.partIds.begin(), mesh.partIds.end());
    std::reverse(summary.partIds.begin(), summary.partIds.end());
    for (auto &owner : mesh.trianglePartIndices)
    {
        owner = static_cast<std::uint32_t>(mesh.partIds.size() - 1 - owner);
    }
    for (auto &vertex : mesh.keyPoints) vertex.partIndex = static_cast<std::uint32_t>(mesh.partIds.size() - 1 - vertex.partIndex);
    for (auto &edge : mesh.edges) edge.partIndex = static_cast<std::uint32_t>(mesh.partIds.size() - 1 - edge.partIndex);
    const auto reordered = makeModelDisplayParts(mesh, summary, {});
    for (std::size_t index = 0; index < original.size(); ++index)
    {
        const auto &actual = reordered[original.size() - 1 - index];
        EXPECT_EQ(actual.id, original[index].id);
        EXPECT_EQ(actual.colorSrgb, original[index].colorSrgb);
        EXPECT_EQ(actual.thicknessMm, original[index].thicknessMm);
        for (std::size_t side = 0; side < actual.labelFaces.size(); ++side)
        {
            EXPECT_DOUBLE_EQ(actual.labelFaces[side].position.x, original[index].labelFaces[side].position.x);
            EXPECT_DOUBLE_EQ(actual.labelFaces[side].normal.x, original[index].labelFaces[side].normal.x);
        }
    }
}

TEST(ModelDisplay, RejectsInconsistentSnapshots)
{
    const auto model = buildBeam({}, BeamParameters{100, 40, 60, 4, 5, 0, {}, false});
    auto mesh = model->mesh();
    mesh.trianglePartIndices.pop_back();
    EXPECT_THROW((void)makeModelDisplayParts(mesh, model->summary(), {}), std::invalid_argument);
    mesh = model->mesh();
    mesh.trianglePartIndices[0] = static_cast<std::uint32_t>(mesh.partIds.size());
    EXPECT_THROW((void)makeModelDisplayParts(mesh, model->summary(), {}), std::invalid_argument);
    mesh = model->mesh();
    mesh.triangles[0][0] = static_cast<std::uint32_t>(mesh.vertices.size());
    EXPECT_THROW((void)makeModelDisplayParts(mesh, model->summary(), {}), std::invalid_argument);
    mesh = model->mesh();
    mesh.partIds[0] = "wrong-part";
    EXPECT_THROW((void)makeModelDisplayParts(mesh, model->summary(), {}), std::invalid_argument);
}

TEST(ModelDisplay, HidesOccludedRibsAndSwitchesSidesWithCamera)
{
    const auto model = buildBeam({}, BeamParameters{100, 40, 60, 4, 5, 3, {35}, false, true});
    const auto parts = makeModelDisplayParts(model->mesh(), model->summary(), {});
    const ModelLabelVisibility visibility(parts);
    const auto visibleFaces = [&](std::string_view id, const Vec3 &toEye)
    {
        const auto part = std::find_if(parts.begin(), parts.end(), [id](const auto &value) { return value.id == id; });
        return std::count_if(part->labelFaces.begin(), part->labelFaces.end(),
            [&](const auto &face) { return visibility.isVisible(face, toEye); });
    };
    // 从腹板左侧斜看：左肋板只有朝向相机的一面标注，右肋板被腹板遮住。
    EXPECT_EQ(visibleFaces("rib-1-left", {0.2, -1, 0.1}), 1);
    EXPECT_EQ(visibleFaces("rib-1-right", {0.2, -1, 0.1}), 0);
    EXPECT_EQ(visibleFaces("web", {0.2, -1, 0.1}), 1);
    EXPECT_EQ(visibleFaces("rib-1-left", {-0.2, 1, 0.1}), 0);
    EXPECT_EQ(visibleFaces("rib-1-right", {-0.2, 1, 0.1}), 1);
    EXPECT_EQ(visibleFaces("rib-1-left", {0, -1, 0}), 0); // 掠视主表面不挂标注。
    EXPECT_EQ(visibleFaces("flange-top", {0, 0, 1}), 1);
    EXPECT_EQ(visibleFaces("flange-bottom", {0, 0, 1}), 0);
}

TEST(ModelDisplay, OcclusionUsesDisplayCoordinatesAndFiniteEyeDistance)
{
    const double axis = std::sqrt(0.5);
    const BeamFrame frame{{1e6, 2e6, -3e6}, {axis, axis, 0}, {-axis, axis, 0}, {0, 0, 1}};
    const auto model = buildBeam(frame, BeamParameters{100, 40, 60, 4, 5, 3, {50}, false, true});
    const auto parts = makeModelDisplayParts(model->mesh(), model->summary(), frame.originMm);
    const ModelLabelVisibility visibility(parts);
    const auto &farRibFace = parts.at(4).labelFaces[1];
    const Vec3 toEye{axis * 1.2, -axis * 0.8, 0.1}; // 局部 (0.2, -1, 0.1)。
    EXPECT_FALSE(visibility.isVisible(farRibFace, toEye));
    // 相机处于右侧腔体内，腹板在眼睛之后，不得用无限射线误判遮挡。
    EXPECT_TRUE(visibility.isVisible(farRibFace, toEye, 1.0));
    EXPECT_FALSE(visibility.isVisible(farRibFace, {}));
}

TEST(PointCloudDisplay, ColorsByHeightWithoutChangingPointsOrFollowingView)
{
    CloudData cloud;
    cloud.originMm = {1e9, -1e9, 2e9};
    for (int index = 0; index <= 100; ++index)
    {
        cloud.points.push_back({{static_cast<double>(index), 0, static_cast<double>(index)}, 0, 0});
    }
    const auto points = makeCloudDisplayPoints(cloud, {0, 0, 1});
    const auto reversedAxis = makeCloudDisplayPoints(cloud, {0, 0, -1});
    ASSERT_EQ(points.size(), cloud.points.size());
    EXPECT_NE(points.front().colorSrgb, points.back().colorSrgb);
    EXPECT_GT(points.front().colorSrgb[2], points.front().colorSrgb[1]); // 紫色低层。
    EXPECT_GT(points.back().colorSrgb[1], points.back().colorSrgb[0]); // 青色高层。
    for (std::size_t index = 0; index < points.size(); ++index)
    {
        EXPECT_EQ(points[index].position.x, cloud.points[index].position.x);
        EXPECT_EQ(points[index].position.z, cloud.points[index].position.z);
        EXPECT_EQ(points[index].colorSrgb, reversedAxis[index].colorSrgb);
    }
    const auto sampled = makeCloudDisplayPoints(cloud, {0, 0, 1}, 10);
    EXPECT_LE(sampled.size(), 10u);
    EXPECT_EQ(sampled.at(1).position.x, 11);
}

TEST(PointCloudDisplay, HandlesEmptyFlatAndOutlierClouds)
{
    CloudData cloud;
    EXPECT_TRUE(makeCloudDisplayPoints(cloud, {0, 0, 1}).empty());
    cloud.points.resize(100);
    cloud.points.back().position.z = 1e9;
    const auto points = makeCloudDisplayPoints(cloud, {0, 0, 1});
    EXPECT_EQ(points.front().colorSrgb, points.back().colorSrgb); // 单个离群点不拉伸退化色域。
    for (const double channel : points.front().colorSrgb)
    {
        EXPECT_TRUE(std::isfinite(channel));
        EXPECT_GE(channel, 0.0);
        EXPECT_LE(channel, 1.0);
    }
    EXPECT_THROW((void)makeCloudDisplayPoints(cloud, {}), std::invalid_argument);
    EXPECT_THROW((void)makeCloudDisplayPoints(cloud, {0, 0, 1}, 0), std::invalid_argument);
}
}
