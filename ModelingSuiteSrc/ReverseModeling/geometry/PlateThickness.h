/* 文件描述：等厚板实体的厚度检测与保持中面不动的重新拉伸。 */
#pragma once

#include <optional>

#include <TopoDS_Shape.hxx>
#include <gp_Dir.hxx>

#include "core/Types.h"

namespace reverse::detail
{
PlateThicknessInfo inspectPlateThickness(const TopoDS_Shape &shape, std::optional<gp_Dir> axis = std::nullopt);
TopoDS_Shape resizePlateThickness(const TopoDS_Shape &source, const PlateThicknessInfo &original, double thicknessMm);
} // namespace reverse::detail
