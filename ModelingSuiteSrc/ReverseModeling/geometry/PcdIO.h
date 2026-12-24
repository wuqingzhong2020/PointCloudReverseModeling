/* 文件描述：共享 PCD 解码与校验，保留原始字段布局供精度转换和回读使用。 */
#pragma once

#include <pcl/PCLPointCloud2.h>

#include "geometry/Geometry.h"

namespace reverse::detail
{
inline constexpr std::uint64_t maximumPcdPoints = 100000000;
inline constexpr std::uint64_t maximumPcdStride = 65536;
inline constexpr std::uint64_t maximumPcdDataBytes = 2ULL * 1024 * 1024 * 1024;

struct PcdData
{
    pcl::PCLPointCloud2 points;
    std::string header;
};

void readPcd(const std::filesystem::path &path, PcdData &result, std::stop_token stop,
             const ProgressCallback &progress);
} // namespace reverse::detail
