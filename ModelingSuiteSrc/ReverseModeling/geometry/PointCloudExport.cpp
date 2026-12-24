/*
 * 文件描述：
 * 工程点云按毫米导出，独立 PCD 精度转换保留原始布局和非目标属性。
 * 两条路径都先在同目录写入、回读核对，再提交新文件。
 */
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <locale>
#include <sstream>

#include <pcl/common/io.h>

#include "geometry/PcdIO.h"
#include "geometry/StagedFile.h"

namespace reverse
{
namespace
{
static_assert(std::endian::native == std::endian::little, "PCD binary output requires little endian");

float singleValue(double value)
{
    if (std::isfinite(value) && std::abs(value) > std::numeric_limits<float>::max())
        throw GeometryError("precision_overflow", "点云数值超出单精度范围，请使用双精度。");
    return static_cast<float>(value);
}

std::filesystem::path outputPath(const std::filesystem::path &path)
{
    if (path.empty())
        throw GeometryError("invalid_output", "必须指定 PCD 输出路径");
    const auto target = std::filesystem::absolute(path);
    if (std::filesystem::exists(target))
        throw GeometryError("output_exists", "输出文件已存在，请选择新文件名");
    if (!std::filesystem::is_directory(target.parent_path()))
        throw GeometryError("output_not_writable", "PCD 输出目录不存在");
    return target;
}

// 按目标精度生成记录，直接比对回读的原始字节，避免局部坐标还原和单精度舍入引起误报。
template<class FillPoint>
CloudExportResult writeBinaryPcd(const std::filesystem::path &target, const std::string &header,
                                 std::size_t stride, CloudExportResult result, const FillPoint &fillPoint,
                                 std::stop_token stop, const ProgressCallback &progress)
{
    const auto checkpoint = [&](double p, std::string_view message)
    {
        if (stop.stop_requested())
            throw GeometryError("cancelled", "操作已取消");
        if (progress)
            progress(p, message);
    };
    checkpoint(0, "准备写入 PCD");
    if (!stride || stride > detail::maximumPcdStride || result.pointCount > detail::maximumPcdPoints ||
        result.pointCount > detail::maximumPcdDataBytes / stride)
        throw GeometryError("resource_limit", "目标 PCD 超出可回读的数据大小限制");
    detail::StagedFile staged(target.parent_path());
    std::ofstream output(staged.file, std::ios::binary | std::ios::trunc);
    output << header;
    std::vector<std::uint8_t> row(stride);
    for (std::size_t i = 0; i < result.pointCount; ++i)
    {
        if (i % 4096 == 0)
            checkpoint(0.6 * i / result.pointCount, "写出点云");
        fillPoint(i, row.data());
        output.write(reinterpret_cast<const char *>(row.data()), static_cast<std::streamsize>(stride));
    }
    output.close();
    if (!output)
        throw GeometryError("pcd_write_failed", "PCD 文件写出失败");

    detail::PcdData restored;
    detail::readPcd(staged.file, restored, stop, [&](double p, auto m) { checkpoint(0.6 + 0.3 * p, m); });
    if (restored.header != header || restored.points.point_step != stride ||
        restored.points.data.size() != result.pointCount * stride)
        throw GeometryError("pcd_validation_failed", "PCD 回读点数或属性不一致");
    for (std::size_t i = 0; i < result.pointCount; ++i)
    {
        if (i % 4096 == 0)
            checkpoint(0.9 + 0.09 * i / result.pointCount, "核对点云坐标及属性");
        fillPoint(i, row.data());
        if (std::memcmp(row.data(), restored.points.data.data() + i * stride, stride) != 0)
            throw GeometryError("pcd_validation_failed", "PCD 回读坐标或属性不一致");
    }
    result.fileBytes = std::filesystem::file_size(staged.file);
    checkpoint(0.99, "提交 PCD 文件");
    detail::commitWithoutOverwrite(staged.file, target, stop);
    return result;
}
} // namespace

CloudExportResult exportPointCloud(const CloudData &cloud, const std::filesystem::path &requestedPath,
                                   std::stop_token stop, const ProgressCallback &progress, CloudPrecision precision)
{
    if (cloud.points.empty())
        throw GeometryError("empty_cloud", "没有可导出的有效点云");
    const auto target = outputPath(requestedPath);
    const bool single = precision == CloudPrecision::Single;
    const auto size = single ? sizeof(float) : sizeof(double);
    const std::size_t fields = cloud.hasIntensity ? 4 : 3;
    const auto stride = fields * size;
    std::ostringstream header;
    header.imbue(std::locale::classic());
    header << "# .PCD v0.7 - coordinates in millimeters\nVERSION 0.7\nFIELDS x y z"
           << (cloud.hasIntensity ? " intensity" : "") << "\nSIZE";
    for (std::size_t i = 0; i < fields; ++i)
        header << ' ' << size;
    header << (cloud.hasIntensity ? "\nTYPE F F F F\nCOUNT 1 1 1 1\n" : "\nTYPE F F F\nCOUNT 1 1 1\n")
           << "WIDTH " << cloud.points.size() << "\nHEIGHT 1\nVIEWPOINT 0 0 0 1 0 0 0\nPOINTS " << cloud.points.size()
           << "\nDATA binary\n";
    const auto encode = [&](std::size_t index, std::uint8_t *out)
    {
        const auto &point = cloud.points[index];
        const std::array values{point.position.x + cloud.originMm.x, point.position.y + cloud.originMm.y,
                                point.position.z + cloud.originMm.z, point.intensity};
        if (!std::isfinite(values[0]) || !std::isfinite(values[1]) || !std::isfinite(values[2]))
            throw GeometryError("invalid_cloud", "点云包含非有限坐标");
        if (single)
        {
            std::array<float, 4> rounded{};
            for (std::size_t i = 0; i < fields; ++i)
                rounded[i] = singleValue(values[i]);
            std::memcpy(out, rounded.data(), stride);
        }
        else
            std::memcpy(out, values.data(), stride);
    };
    return writeBinaryPcd(target, header.str(), stride, {cloud.points.size(), 0, cloud.hasIntensity, precision},
                          encode, stop, progress);
}

CloudExportResult convertPointCloudPrecision(const std::filesystem::path &input, const std::filesystem::path &output,
                                             std::optional<CloudPrecision> precision, std::stop_token stop,
                                             const ProgressCallback &progress)
{
    for (const auto &path : {input, output})
    {
        auto suffix = path.extension().string();
        for (auto &c : suffix)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (suffix != ".pcd")
            throw GeometryError("unsupported_format", "精度切换的输入和输出必须是 .pcd 文件。");
    }
    const auto target = outputPath(output);
    detail::PcdData source;
    detail::readPcd(input, source, stop, [&](double p, auto m) { if (progress) progress(0.35 * p, m); });
    const auto &data = source.points;
    using Field = pcl::PCLPointField;
    const auto coordinate = [](const Field &f) { return f.name == "x" || f.name == "y" || f.name == "z"; };
    const auto floating = [](const Field &f) { return f.datatype == Field::FLOAT32 || f.datatype == Field::FLOAT64; };
    const bool toggle = !precision;
    bool hasIntensity = false;
    for (const auto &field : data.fields)
    {
        if (field.name == "intensity") hasIntensity = true;
        if (!coordinate(field)) continue;
        if (!floating(field))
            throw GeometryError("unsupported_field", "精度切换要求 XYZ 为浮点数。");
        if (toggle)
        {
            const auto opposite = field.datatype == Field::FLOAT32 ? CloudPrecision::Double : CloudPrecision::Single;
            if (precision && *precision != opposite)
                throw GeometryError("mixed_precision", "XYZ 精度不同，请明确指定目标精度。");
            precision = opposite;
        }
    }

    // 直接处理解码后的记录，不经过会丢弃无效点和附加属性的工程点云。
    struct FieldCopy
    {
        std::size_t inputOffset, outputOffset, inputBytes, outputBytes;
    };
    std::vector<FieldCopy> layout;
    std::string sizes = "SIZE";
    std::size_t stride = 0, consumed = 0;
    const auto targetSize = *precision == CloudPrecision::Single ? sizeof(float) : sizeof(double);
    for (const auto &field : data.fields)
    {
        const auto size = static_cast<std::size_t>(pcl::getFieldSize(field.datatype));
        const auto bytes = size * field.count;
        if (!size || !field.count || field.offset != consumed || consumed + bytes > data.point_step)
            throw GeometryError("invalid_pcd", "PCD 字段布局无效。");
        const bool convert = coordinate(field) || (field.name == "intensity" && floating(field));
        const auto newSize = convert ? targetSize : size;
        sizes += " " + std::to_string(newSize);
        layout.push_back({field.offset, stride, bytes, newSize * field.count});
        consumed += bytes;
        stride += newSize * field.count;
    }
    if (consumed != data.point_step)
        throw GeometryError("invalid_pcd", "PCD 字段大小与记录长度不一致。");

    std::istringstream lines(source.header);
    std::string header, line;
    while (std::getline(lines, line))
    {
        std::string key;
        std::istringstream(line) >> key;
        if (key == "SIZE") line = sizes;
        if (key == "DATA") line = "DATA binary";
        header += line + '\n';
    }
    const auto encode = [&](std::size_t index, std::uint8_t *out)
    {
        const auto *point = data.data.data() + index * data.point_step;
        for (const auto &field : layout)
        {
            const auto *src = point + field.inputOffset;
            auto *dst = out + field.outputOffset;
            if (field.inputBytes == field.outputBytes)
                std::memcpy(dst, src, field.inputBytes);
            else if (field.outputBytes == sizeof(float))
            {
                double value;
                std::memcpy(&value, src, sizeof(value));
                const float converted = singleValue(value);
                std::memcpy(dst, &converted, sizeof(converted));
            }
            else
            {
                float value;
                std::memcpy(&value, src, sizeof(value));
                const double converted = value;
                std::memcpy(dst, &converted, sizeof(converted));
            }
        }
    };
    const auto count = static_cast<std::uint64_t>(data.width) * data.height;
    return writeBinaryPcd(target, header, stride, {count, 0, hasIntensity, *precision}, encode, stop,
                          [&](double p, auto m) { if (progress) progress(0.35 + 0.65 * p, m); });
}
} // namespace reverse
