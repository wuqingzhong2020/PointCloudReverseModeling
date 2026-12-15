/* 文件描述：等厚板外轮廓的平面外扩，保持板厚和封闭内孔。 */
#pragma once

#include <TopoDS_Shape.hxx>
#include <gp_Dir.hxx>
#include <optional>

namespace reverse::detail
{
TopoDS_Shape expandPlateContour(const TopoDS_Shape &source, double distanceMm,
                               std::optional<gp_Dir> axis = std::nullopt);
}
