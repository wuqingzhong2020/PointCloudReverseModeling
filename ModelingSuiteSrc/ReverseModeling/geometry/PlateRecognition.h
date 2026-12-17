/* 文件描述：对单个候选焊件精修坐标系并识别板件，分组和编号在调用方完成。 */
#pragma once

#include <cstddef>
#include <optional>

#include "geometry/Geometry.h"

namespace reverse::detail
{
// 分组初筛与单件测厚共用相同的最低观测要求。
inline constexpr int flangeSections = 48;
inline constexpr std::size_t minimumSectionPoints = 20;
inline constexpr std::size_t minimumWebPoints = 100;
constexpr std::size_t minimumStripSections(int sections)
{
    return static_cast<std::size_t>(sections * 0.6);
}

enum class FlangeFit { SingleBeam, BeamGroup, OtherWeldment };

std::optional<PlateRecognition> tryFlangedWeldments(const CloudData &cloud, std::stop_token stop);

PlateRecognition recognizeSingleHBeam(const CloudData &cloud, const BeamEstimate &estimate,
                                      FlangeFit fit, std::stop_token stop, const ProgressCallback &progress);
} // namespace reverse::detail
