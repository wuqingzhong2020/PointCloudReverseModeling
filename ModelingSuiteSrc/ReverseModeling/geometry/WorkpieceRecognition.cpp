/*
 * 文件描述：
 * 自判断先按俯视投影分件，逐件检查翼板、腹板、T 排和一般俯视焊件特征。
 * 只在证据不足时继续匹配，取消和几何错误直接上报。手动模板始终独立执行。
 */
#include "geometry/Geometry.h"
#include "geometry/OtherModelRecognition.h"
#include "geometry/PlateRecognition.h"
#include "geometry/TBarRecognition.h"

namespace reverse
{
namespace
{
std::optional<PlateRecognition> identify(const CloudData &cloud, const BeamEstimate &estimate,
                                         const PlateBuildOptions &options, const PlateRecognition *cached,
                                         std::stop_token stop, const ProgressCallback &progress)
{
    const auto stage = [&progress](double start, double weight)
    {
        return [&progress, start, weight](double value, std::string_view message)
        {
            if (progress) progress(start + weight * value, message);
        };
    };
    if (progress) progress(0, "自判断：检查连续腹板与两侧边缘翼板");
    if (cached)
    {
        if (cached->hasHBeamEvidence) return *cached;
    }
    else
    {
        try
        {
            auto beam = detail::recognizeSingleHBeam(cloud, estimate, detail::FlangeFit::SingleBeam,
                                                     stop, stage(0, 0.4));
            if (beam.hasHBeamEvidence) return beam;
        }
        catch (const GeometryError &error)
        {
            if (error.code() != "insufficient_evidence" && error.code() != "invalid_recognition" &&
                error.code() != "degenerate_cloud") throw;
        }
    }
    if (progress) progress(0.4, "自判断：检查 T 排窄底板与纵向立板");
    try
    {
        return recognizeTBar(cloud, estimate, options, stop, stage(0.4, 0.3));
    }
    catch (const GeometryError &error)
    {
        if (error.code() != "no_tbar" && error.code() != "insufficient_evidence" && error.code() != "tbar_scan_gap")
            throw;
    }
    if (progress) progress(0.7, "自判断：检查俯视焊件的主底板、筋板和围板");
    try
    {
        return detail::recognizeUprightWeldment(cloud, stop, stage(0.7, 0.3));
    }
    catch (const GeometryError &error)
    {
        if (error.code() != "no_base_plane" && error.code() != "no_other_walls" &&
            error.code() != "insufficient_evidence") throw;
        return {};
    }
}
} // namespace

PlateRecognition recognizeWorkpiece(const CloudData &cloud, const BeamEstimate &estimate, const PlateBuildOptions &options,
                                    const std::optional<PlateRecognition> &cached, std::stop_token stop,
                                    const ProgressCallback &progress)
{
    validateTBarOptions(options);
    if (stop.stop_requested()) throw GeometryError("cancelled", "点云板件识别已取消。");
    const auto *beam = cached && cached->type == "hbeam" ? &*cached : nullptr;
    if (options.type == "hbeam") return beam ? *beam : recognizePlates(cloud, estimate, stop, progress);
    if (options.type == "tbar") return recognizeTBar(cloud, estimate, options, stop, progress);
    if (options.type == "other") return recognizeOtherModel(cloud, stop, progress);

    // 导入时的 H 型钢分件会忽略非 H 型工件，不可据此提前结束整云判断。
    if (progress) progress(0, "自判断：分离独立焊件");
    constexpr std::size_t minimumPoints = 200; // T 排和一般俯视焊件的最低要求。
    const auto groups = detail::projectedGroups(cloud, estimate, minimumPoints, stop);
    if (groups.empty())
    {
        if (auto single = identify(cloud, estimate, options, beam, stop, progress)) return std::move(*single);
    }
    std::vector<PlateRecognition> pieces;
    for (std::size_t i = 0; i < groups.size(); ++i)
    {
        const auto part = detail::groupCloud(cloud, groups[i], stop);
        BeamEstimate local;
        try
        {
            local = estimateBeam(part, stop);
        }
        catch (const GeometryError &error)
        {
            if (error.code() != "degenerate_cloud") throw;
            continue;
        }
        auto piece = identify(part, local, options, nullptr, stop, [&](double value, std::string_view message)
        {
            if (progress) progress((i + value) / groups.size(), message);
        });
        if (piece) pieces.push_back(std::move(*piece));
    }
    if (stop.stop_requested()) throw GeometryError("cancelled", "点云板件识别已取消。");
    if (pieces.empty())
        throw GeometryError("unrecognized_workpiece",
                            "自判断未能确认 H 型钢、T 排或其他俯视焊件。请检查点云范围或手动指定重建类型。");
    auto result = pieces.size() == 1 ? std::move(pieces.front()) : detail::combineWeldments(pieces);
    if (pieces.size() < groups.size())
        result.warnings.push_back("有 " + std::to_string(groups.size() - pieces.size()) +
                                  " 个独立点群缺少焊件特征，未作为工件重建。");
    if (progress) progress(1, "自判断：逐件识别完成");
    return result;
}
} // namespace reverse
