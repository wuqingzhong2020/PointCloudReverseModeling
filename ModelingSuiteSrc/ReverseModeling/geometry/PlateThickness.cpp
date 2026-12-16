/*
 * 文件描述：从板件两个平行主面读取真实板厚；直棱柱重新拉伸，样条/斜切板沿主面法线伸缩。
 * 固定中面，仅沿厚度方向改变尺寸；复制拓扑，保留平面轮廓及贯穿孔，不修改输入实体。
 */
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_GTransform.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <BRepLib.hxx>
#include <BRepTools.hxx>
#include <BRepTools_ReShape.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GeomLib_IsPlanarSurface.hxx>
#include <Geom_BSplineSurface.hxx>
#include <Geom_BezierSurface.hxx>
#include <GProp_GProps.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Iterator.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Ax2.hxx>
#include <gp_Ax3.hxx>
#include <gp_GTrsf.hxx>
#include <gp_Trsf.hxx>

#include "geometry/Geometry.h"
#include "geometry/PlateOutlineTreatment.h"
#include "geometry/PlateThickness.h"
#include "geometry/StructuralSteel.h"

namespace reverse::detail
{
namespace
{
gp_Vec thicknessVector(const PlateProfile &profile)
{
    const gp_Vec normal(profile.plane.Axis().Direction());
    const gp_Pnt back = BRepAdaptor_Surface(profile.back).Plane().Location();
    return normal * gp_Vec(profile.plane.Location(), back).Dot(normal);
}

// 检查样条控制点的共面性，避免大坐标下解析平面转样条后被误判为曲面。
template <class Surface>
std::optional<gp_Pln> splinePlane(const Surface &surface, double tolerance)
{
    std::vector<gp_Pnt> points;
    for (int u = 1; u <= surface->NbUPoles(); ++u)
        for (int v = 1; v <= surface->NbVPoles(); ++v) points.push_back(surface->Pole(u, v));
    const auto origin = points.front();
    const auto farthest = *std::max_element(points.begin(), points.end(), [&](const auto &a, const auto &b) {
        return origin.SquareDistance(a) < origin.SquareDistance(b);
    });
    const gp_Vec axis(origin, farthest);
    gp_Vec normal;
    for (const auto &point : points)
    {
        const gp_Vec candidate = axis.Crossed(gp_Vec(origin, point));
        if (candidate.SquareMagnitude() > normal.SquareMagnitude()) normal = candidate;
    }
    if (normal.SquareMagnitude() <= 1e-20) return std::nullopt;
    const gp_Pln plane(origin, gp_Dir(normal));
    for (const auto &point : points) if (plane.Distance(point) > tolerance) return std::nullopt;
    return plane;
}

std::optional<PlateProfile> straightProfile(const TopoDS_Shape &shape, std::optional<gp_Dir> axis)
{
    try
    {
        return plateProfile(shape, axis);
    }
    catch (const GeometryError &error)
    {
        if (error.code() != "unsupported_plate_outline") throw;
        return std::nullopt;
    }
}

// 只沿给定法向测量实体，不引入显示网格或拓扑容差对包围盒的扩张。
std::pair<double, double> thicknessLimits(const TopoDS_Shape &shape, const gp_Pnt &origin, const gp_Dir &normal)
{
    gp_Trsf toPlane;
    toPlane.SetTransformation(gp_Ax3(origin, normal));
    Bnd_Box bounds;
    BRepBndLib::AddOptimal(BRepBuilderAPI_Transform(shape, toPlane, false).Shape(), bounds, false, false);
    if (bounds.IsVoid() || bounds.IsOpen())
        throw GeometryError("thickness_failed", "无法测量板件沿厚度方向的范围。");
    double x0, y0, z0, x1, y1, z1;
    bounds.Get(x0, y0, z0, x1, y1, z1);
    return {z0, z1};
}

PlateThicknessInfo thicknessInfo(const GProp_GProps &front, const GProp_GProps &back, const gp_Vec &direction,
                                 std::optional<gp_Dir> axis)
{
    const gp_Pnt center((front.CentreOfMass().XYZ() + back.CentreOfMass().XYZ()) * 0.5);
    const gp_Dir normal = axis.value_or(gp_Dir(direction));
    return {direction.Magnitude(), {center.X(), center.Y(), center.Z()}, {normal.X(), normal.Y(), normal.Z()}};
}

// 斜切板和扫描轮廓的侧面不一定垂直。按共面片的总面积和质心寻找包住整个实体的平行主面。
struct PlaneGroup
{
    gp_Pln plane;
    GProp_GProps area;
    double tolerance;
};

std::vector<PlaneGroup> planeGroups(const TopoDS_Shape &shape, std::optional<gp_Dir> axis)
{
    std::vector<PlaneGroup> groups;
    for (TopExp_Explorer it(shape, TopAbs_FACE); it.More(); it.Next())
    {
        const auto face = TopoDS::Face(it.Current());
        const BRepAdaptor_Surface surface(face);
        const double tolerance = std::max(1e-7, BRep_Tool::Tolerance(face));
        std::optional<gp_Pln> plane;
        if (surface.GetType() == GeomAbs_Plane) plane = surface.Plane();
        else
        {
            if (surface.GetType() == GeomAbs_BSplineSurface) plane = splinePlane(surface.BSpline(), tolerance);
            else if (surface.GetType() == GeomAbs_BezierSurface) plane = splinePlane(surface.Bezier(), tolerance);
            else
            {
                const GeomLib_IsPlanarSurface planar(BRep_Tool::Surface(face), tolerance);
                if (planar.IsPlanar()) plane = planar.Plan();
            }
        }
        if (!plane || (axis && !axis->IsParallel(plane->Axis().Direction(), 1e-6))) continue;
        GProp_GProps area;
        BRepGProp::SurfaceProperties(face, area, 1e-9);
        if (area.Mass() <= 1e-8) continue;
        const auto group = std::find_if(groups.begin(), groups.end(), [&](const PlaneGroup &candidate) {
            return candidate.plane.Axis().Direction().IsParallel(plane->Axis().Direction(), 1e-8) &&
                   candidate.plane.Distance(area.CentreOfMass()) <= 1e-6;
        });
        if (group == groups.end())
            groups.push_back({*plane, area, tolerance});
        else
        {
            group->area.Add(area);
            group->tolerance = std::max(group->tolerance, tolerance);
        }
    }
    std::stable_sort(groups.begin(), groups.end(), [](const auto &a, const auto &b) {
        return a.area.Mass() > b.area.Mass();
    });
    return groups;
}

// GTransform 会将解析平面转为样条。仅还原控制点共面的面，保留原内外环和拓扑方向，
// 让改厚后的斜切板仍能用于平面拾取。对退化面保留原来的样条表示。
TopoDS_Shape restorePlanarFaces(const TopoDS_Shape &shape)
{
    BRepTools_ReShape replacements;
    for (TopExp_Explorer it(shape, TopAbs_FACE); it.More(); it.Next())
    {
        const auto face = TopoDS::Face(it.Current());
        const BRepAdaptor_Surface surface(face);
        if (surface.GetType() != GeomAbs_BSplineSurface || !splinePlane(surface.BSpline(), 1e-7)) continue;
        gp_Pnt point;
        gp_Vec du, dv;
        surface.D1((surface.FirstUParameter() + surface.LastUParameter()) / 2,
                   (surface.FirstVParameter() + surface.LastVParameter()) / 2, point, du, dv);
        const gp_Vec normal = du.Crossed(dv);
        if (normal.SquareMagnitude() <= 1e-20) continue;
        const auto forward = TopoDS::Face(face.Oriented(TopAbs_FORWARD));
        const auto outer = BRepTools::OuterWire(forward);
        if (outer.IsNull()) continue;
        BRepBuilderAPI_MakeFace build(gp_Pln(point, gp_Dir(normal)), outer, true);
        if (!build.IsDone()) continue;
        for (TopoDS_Iterator wire(forward); wire.More(); wire.Next())
            if (wire.Value().ShapeType() == TopAbs_WIRE && !wire.Value().IsSame(outer))
                build.Add(TopoDS::Wire(wire.Value()));
        if (build.IsDone()) replacements.Replace(face, build.Face().Oriented(face.Orientation()));
    }
    const auto result = replacements.Apply(shape);
    if (result.IsSame(shape)) return shape;
    BRepLib::SameParameter(result, 1e-7, false);
    return BRepCheck_Analyzer(result).IsValid() ? result : shape;
}
} // namespace

PlateThicknessInfo inspectPlateThickness(const TopoDS_Shape &shape, std::optional<gp_Dir> axis)
{
    if (shape.ShapeType() != TopAbs_SOLID)
    {
        throw GeometryError("not_solid", "修改板厚需要等厚实体板件，不能修改观测面或开放曲面。");
    }
    if (!axis)
    {
        if (const auto steel = inspectSteelSection(shape)) return steelThickness(*steel);
    }
    if (const auto plate = straightProfile(shape, axis))
    {
        GProp_GProps front, back;
        BRepGProp::SurfaceProperties(plate->front, front, 1e-9);
        BRepGProp::SurfaceProperties(plate->back, back, 1e-9);
        return thicknessInfo(front, back, thicknessVector(*plate), axis);
    }
    const auto faces = planeGroups(shape, axis);
    for (std::size_t i = 0; i < faces.size(); ++i)
    {
        // 窄端面不应成为板厚主面；允许短板的侧面略大于主面。
        if (faces[i].area.Mass() < faces.front().area.Mass() * 0.5) break;
        const gp_Dir normal = faces[i].plane.Axis().Direction();
        for (std::size_t j = i + 1; j < faces.size(); ++j)
        {
            if (faces[j].area.Mass() < faces.front().area.Mass() * 0.5) break;
            if (std::abs(normal.Dot(faces[j].plane.Axis().Direction())) < 1 - 1e-10) continue;
            const double first = faces[i].plane.Location().XYZ().Dot(normal.XYZ());
            const double second = faces[j].plane.Location().XYZ().Dot(normal.XYZ());
            const double thickness = std::abs(second - first);
            if (thickness <= 1e-5) continue;
            const auto [z0, z1] = thicknessLimits(shape, gp_Pnt(), normal);
            const double tolerance = std::max({1e-5, faces[i].tolerance, faces[j].tolerance, thickness * 1e-6});
            if (std::abs(z0 - std::min(first, second)) > tolerance ||
                std::abs(z1 - std::max(first, second)) > tolerance) continue;
            return thicknessInfo(faces[i].area, faces[j].area, gp_Vec(normal) * (second - first), axis);
        }
    }
    throw GeometryError("unsupported_plate_outline", "未能确定包住实体的两个平行主面，无法计算或修改板厚。");
}

TopoDS_Shape resizePlateThickness(const TopoDS_Shape &source, const PlateThicknessInfo &original, double thicknessMm)
{
    if (!std::isfinite(thicknessMm) || thicknessMm < 0.001 || thicknessMm > 1e6)
    {
        throw GeometryError("invalid_thickness", "参数 --thickness 必须为 0.001 到 1000000 之间的有限毫米值。");
    }
    if (auto steel = inspectSteelSection(source))
    {
        steel->thickness = thicknessMm;
        return buildSteelSection(*steel);
    }
    const gp_Pnt center(original.centerMm.x, original.centerMm.y, original.centerMm.z);
    const gp_Dir axis(original.normal.x, original.normal.y, original.normal.z);
    const TopoDS_Shape copy = BRepBuilderAPI_Copy(source, true, false).Shape();
    TopoDS_Shape result;
    if (thicknessMm == original.thicknessMm)
        result = copy;
    else if (const auto profile = straightProfile(copy, axis))
    {
        const gp_Vec normal = thicknessVector(*profile).Normalized();
        gp_Trsf shift;
        shift.SetTranslation(normal * ((original.thicknessMm - thicknessMm) * 0.5));
        const TopoDS_Shape face = BRepBuilderAPI_Transform(profile->front, shift, true).Shape();
        BRepPrimAPI_MakePrism prism(face, normal * thicknessMm, true);
        if (prism.IsDone()) result = prism.Shape();
    }
    else
    {
        // 保留扫描样条、斜切边和孔，仅沿最初两主面的法线相对中面伸缩。
        gp_GTrsf scale;
        scale.SetAffinity(gp_Ax2(center, axis), thicknessMm / original.thicknessMm);
        BRepBuilderAPI_GTransform transformed(copy, scale, true);
        if (transformed.IsDone()) result = restorePlanarFaces(transformed.Shape());
    }
    if (result.IsNull() || result.ShapeType() != TopAbs_SOLID || !BRepCheck_Analyzer(result).IsValid())
    {
        throw GeometryError("thickness_failed", "板厚修改未生成有效实体，整批未应用。");
    }
    // 体积正确仍可能改错轴。核对两侧到原中面的实际距离后才发布厚度。
    const auto [low, high] = thicknessLimits(result, center, axis);
    const double tolerance = std::max(1e-5, thicknessMm * 1e-6);
    if (!std::isfinite(low) || !std::isfinite(high) || std::abs(low + thicknessMm / 2) > tolerance ||
        std::abs(high - thicknessMm / 2) > tolerance)
    {
        throw GeometryError("thickness_failed", "修改后实测板厚或中面位置与目标不一致，整批未应用。");
    }
    // 体积应仅随板厚成比例变化；可同时检出内孔或轮廓意外丢失。
    GProp_GProps before, after;
    BRepGProp::VolumeProperties(source, before, 1e-9);
    BRepGProp::VolumeProperties(result, after, 1e-9);
    const double expected = before.Mass() * thicknessMm / original.thicknessMm;
    if (after.Mass() <= 0 || std::abs(after.Mass() - expected) > std::max(1e-4, expected * 1e-6))
    {
        throw GeometryError("thickness_failed", "修改板厚后的体积与轮廓不一致，整批未应用。");
    }
    return result;
}
} // namespace reverse::detail
