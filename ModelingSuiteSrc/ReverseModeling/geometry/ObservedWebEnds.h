/* 文件描述：从腹板支持点和两侧翼板端部恢复有观测依据的局部突出。 */
#pragma once

#include <span>
#include <stop_token>

#include <Eigen/Core>

#include "core/Types.h"

namespace reverse::detail
{
void recognizeWebEnds(PlateRecognition &recognition, std::span<const Eigen::Vector3d> support, std::stop_token stop);
} // namespace reverse::detail
