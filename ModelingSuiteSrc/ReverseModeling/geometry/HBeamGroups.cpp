/*
 * 文件描述：俯视投影分离有间隙的焊件，供 H 型钢和逐件自判断复用。
 * 仅多件成立时分配工件编号。原点云不裁剪，未解释的点仍交给全局障碍物识别。
 */
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/PlateIds.h"
#include "geometry/PlateRecognition.h"

namespace reverse
{
namespace
{
void check(std::stop_token stop)
{
    if (stop.stop_requested()) throw GeometryError("cancelled", "焊件分件已取消。");
}

struct Cell
{
    std::size_t points{};
    std::size_t group{};
};

struct Group
{
    std::size_t support{};
    double minX{std::numeric_limits<double>::infinity()};
    double minY{std::numeric_limits<double>::infinity()};
    CloudSelection indices;
};

using Key = std::pair<int, int>;
struct KeyHash
{
    std::size_t operator()(const Key &p) const noexcept
    {
        return std::hash<int>{}(p.first) ^ (std::hash<int>{}(p.second) * 0x9e3779b9U);
    }
};

// 每侧翼板的分段测宽至少需要 28 个截面各 20 点，另需腹板支持。
// 投影包含筋板和翼板的顶边，腹板上的孔和筋板遮挡不会直接成为切分线。
constexpr std::size_t minimumSupport =
    2 * detail::minimumStripSections(detail::flangeSections) * detail::minimumSectionPoints + detail::minimumWebPoints;

std::vector<Group> connectedGroups(const CloudData &cloud, double step, std::size_t minimumPoints, std::stop_token stop,
                                   std::span<const std::size_t> selection = {})
{
    const auto size = selection.empty() ? cloud.points.size() : selection.size();
    const auto sourceIndex = [&](std::size_t i) { return selection.empty() ? i : selection[i]; };
    const auto keyOf = [step](const Vec3 &p)
    {
        return Key{static_cast<int>(std::floor(p.x / step)), static_cast<int>(std::floor(p.y / step))};
    };
    std::unordered_map<Key, Cell, KeyHash> grid;
    for (std::size_t i = 0; i < size; ++i)
    {
        if (i % 8192 == 0) check(stop);
        const auto &p = cloud.points[sourceIndex(i)].position;
        constexpr double limit = std::numeric_limits<int>::max() - 2;
        if (!(std::abs(p.x) < limit * step && std::abs(p.y) < limit * step)) return {};
        ++grid[keyOf(p)].points;
    }

    std::vector<Group> groups;
    std::vector<Key> queue;
    for (auto &[seed, cell] : grid)
    {
        check(stop);
        if (cell.group || cell.points < 2) continue;
        groups.emplace_back();
        cell.group = groups.size();
        queue.assign(1, seed);
        for (std::size_t i = 0; i < queue.size(); ++i)
        {
            if (i % 4096 == 0) check(stop);
            const auto [x, y] = queue[i];
            groups.back().support += grid.at(queue[i]).points;
            for (int dx = -1; dx <= 1; ++dx)
                for (int dy = -1; dy <= 1; ++dy)
                {
                    const auto found = grid.find({x + dx, y + dy});
                    if (found == grid.end() || found->second.group || found->second.points < 2) continue;
                    found->second.group = cell.group;
                    queue.push_back(found->first);
                }
        }
    }
    const auto enough = [minimumPoints](const Group &group) { return group.support >= minimumPoints; };
    if (std::none_of(groups.begin(), groups.end(), enough)) return {};

    for (auto &group : groups)
        if (enough(group)) group.indices.reserve(group.support);
    for (std::size_t i = 0; i < size; ++i)
    {
        if (i % 8192 == 0) check(stop);
        const auto &p = cloud.points[sourceIndex(i)].position;
        const Key key = keyOf(p);
        auto label = grid.at(key).group;
        // 稀疏边缘点只回填到相邻工件，不用单个噪点连接两件。
        if (!label)
        {
            double best = std::numeric_limits<double>::infinity();
            for (int dx = -1; dx <= 1; ++dx)
                for (int dy = -1; dy <= 1; ++dy)
                {
                    const auto found = grid.find({key.first + dx, key.second + dy});
                    if (found == grid.end() || !found->second.group || !enough(groups[found->second.group - 1]))
                        continue;
                    const double distance = std::hypot(p.x / step - found->first.first - 0.5,
                                                       p.y / step - found->first.second - 0.5);
                    if (distance < best)
                    {
                        best = distance;
                        label = found->second.group;
                    }
                }
        }
        if (!label || !enough(groups[label - 1])) continue;
        auto &group = groups[label - 1];
        group.indices.push_back(sourceIndex(i));
        group.minX = std::min(group.minX, p.x);
        group.minY = std::min(group.minY, p.y);
    }
    std::erase_if(groups, [&](const Group &group) { return !enough(group); });
    return groups;
}

// 台架横梁可能在俯视图中连接多个工件。只在主体高度以下存在连续空层时
// 分开上下两层，避免在腹板与可见翼板顶边之间切断同一件。两层均保留作候选。
std::optional<double> lowerGap(const CloudData &cloud, const Group &group, double step, std::stop_token stop)
{
    if (group.indices.size() < 2 * minimumSupport) return {};
    // 只统计高度层，避免为数百万点复制、排序整份高度数组。
    std::map<double, std::size_t> levels;
    for (std::size_t i = 0; i < group.indices.size(); ++i)
    {
        if (i % 8192 == 0) check(stop);
        const double z = cloud.points[group.indices[i]].position.z;
        if (!std::isfinite(z)) return {};
        ++levels[std::floor(z / step)];
    }
    std::size_t below = 0;
    double previous = 0;
    std::optional<double> gap;
    for (const auto &[level, count] : levels)
    {
        if (below > group.indices.size() / 2) break;
        if (below >= minimumSupport && level - previous >= 3) gap = (level - 0.5) * step;
        previous = level;
        below += count;
    }
    return gap;
}

} // namespace

std::vector<CloudSelection> detail::projectedGroups(const CloudData &cloud, const BeamEstimate &estimate,
                                                   std::size_t minimumPoints, std::stop_token stop)
{
    if (cloud.points.size() < 2 * minimumPoints) return {};
    // 每格覆盖约三个点距，限制范围，避免远处的物体放大估计间距而跨过件间空隙。
    const double pitch = std::sqrt(estimate.length * estimate.width / cloud.points.size());
    const double step = std::isfinite(pitch) ? std::clamp(3 * pitch, 5.0, 10.0) : 5.0;
    std::vector<Group> candidates;
    for (auto &group : connectedGroups(cloud, step, minimumPoints, stop))
    {
        const auto gap = lowerGap(cloud, group, step, stop);
        if (!gap)
        {
            candidates.push_back(std::move(group));
            continue;
        }
        auto &indices = group.indices;
        const auto split = std::stable_partition(indices.begin(), indices.end(),
            [&](auto i) { return cloud.points[i].position.z < *gap; });
        const std::span<const std::size_t> layers[]{{indices.begin(), split}, {split, indices.end()}};
        for (auto layer : layers)
            for (auto &part : connectedGroups(cloud, step, minimumPoints, stop, layer))
                candidates.push_back(std::move(part));
    }
    if (candidates.size() < 2) return {};
    std::sort(candidates.begin(), candidates.end(), [](const auto &a, const auto &b)
              { return std::tie(a.minX, a.minY) < std::tie(b.minX, b.minY); });
    std::vector<CloudSelection> result;
    for (auto &group : candidates) result.push_back(std::move(group.indices));
    return result;
}

CloudData detail::groupCloud(const CloudData &cloud, const CloudSelection &indices, std::stop_token stop)
{
    CloudData part;
    part.originMm = cloud.originMm;
    part.points.reserve(indices.size());
    for (const auto index : indices)
    {
        if (part.points.size() % 8192 == 0) check(stop);
        part.points.push_back(cloud.points[index]);
    }
    return part;
}

PlateRecognition detail::combineWeldments(std::vector<PlateRecognition> &pieces)
{
    PlateRecognition result;
    result.frame = pieces.front().frame;
    result.type = pieces.front().type;
    std::map<std::string, std::size_t> counts;
    result.hasHBeamEvidence = std::ranges::all_of(pieces, &PlateRecognition::hasHBeamEvidence);
    for (auto &piece : pieces)
    {
        if (piece.type != result.type) result.type = "mixed";
        result.scanSpacingMm = std::max(result.scanSpacingMm, piece.scanSpacingMm);
        result.surfaceNoiseMm = std::max(result.surfaceNoiseMm, piece.surfaceNoiseMm);
        result.contourToleranceMm = std::max(result.contourToleranceMm, piece.contourToleranceMm);
        // 同一台架的投影组里可能有多个 T 排。保持底板和立板配对，并在改名之前取出每块板自己的坐标系。
        std::map<std::string, std::string> prefixes;
        for (auto &plate : piece.plates)
        {
            const auto frame = std::find_if(piece.plateFrames.begin(), piece.plateFrames.end(),
                                            [&](const auto &entry) { return entry.first == plate.id; });
            auto oldPrefix = workpiecePrefix(plate.id);
            if (piece.type == "other") oldPrefix = "other-";
            auto &prefix = prefixes[std::string(oldPrefix)];
            if (prefix.empty()) prefix = piece.type + "-" + std::to_string(++counts[piece.type]) + "-";
            plate.id = prefix + plate.id.substr(oldPrefix.size());
            result.plateFrames.emplace_back(plate.id, frame == piece.plateFrames.end() ? piece.frame : frame->second);
            result.plates.push_back(std::move(plate));
        }
        for (auto &warning : piece.warnings)
        {
            const auto prefix = workpiecePrefix(warning);
            if (!prefix.empty() || warning.starts_with("rib-"))
            {
                if (const auto found = prefixes.find(std::string(prefix)); found != prefixes.end())
                    warning.replace(0, prefix.size(), found->second);
            }
            if (std::find(result.warnings.begin(), result.warnings.end(), warning) == result.warnings.end())
                result.warnings.push_back(std::move(warning));
        }
    }
    if (result.type == "hbeam")
        result.warnings.insert(result.warnings.begin(),
            "已按独立腹板和两侧翼板识别 " + std::to_string(pieces.size()) + " 件 H 型钢。");
    return result;
}

namespace
{
bool lacksEvidence(const GeometryError &error)
{
    return error.code() == "degenerate_cloud" || error.code() == "insufficient_evidence" ||
           error.code() == "invalid_recognition";
}

PlateRecognition recognizeFlangedWeldments(const CloudData &cloud, const BeamEstimate &estimate,
    bool other, std::stop_token stop, const ProgressCallback &progress)
{
    check(stop);
    if (progress) progress(0, "检查俯视点云中的独立焊件");
    const auto groups = detail::projectedGroups(cloud, estimate, minimumSupport, stop);
    std::vector<PlateRecognition> pieces;
    for (std::size_t i = 0; i < groups.size(); ++i)
    {
        check(stop);
        if (progress) progress(0.9 * i / groups.size(), "逐件拟合 H 型钢腹板和翼板");
        const auto part = detail::groupCloud(cloud, groups[i], stop);
        try
        {
            const auto local = estimateBeam(part, stop);
            const auto fit = other ? detail::FlangeFit::OtherWeldment : detail::FlangeFit::BeamGroup;
            auto candidate = detail::recognizeSingleHBeam(part, local, fit, stop, [&](double value, auto message)
            {
                if (progress) progress(0.9 * (i + value) / groups.size(), message);
            });
            // 单件识别只有在两翼板均测厚成功时才会补出腹板厚度。
            if (candidate.plates.front().thicknessMm)
                pieces.push_back(std::move(candidate));
        }
        catch (const GeometryError &error)
        {
            // 平面背景、细线或零散物体没有完整 H 型钢证据，仍保留在原始扫描内。
            if (!lacksEvidence(error)) throw;
        }
    }
    if (pieces.size() >= 2)
    {
        check(stop);
        if (progress) progress(1, "多件 H 型钢识别完成");
        return detail::combineWeldments(pieces);
    }
    // 单件仍使用完整点云和调用者提供的初始框架，避免改变已有命令中的板件 ID。
    const double offset = groups.empty() ? 0.0 : 0.9;
    const auto fit = other ? detail::FlangeFit::OtherWeldment : detail::FlangeFit::SingleBeam;
    return detail::recognizeSingleHBeam(cloud, estimate, fit, stop, [&](double value, auto message)
                                       { if (progress) progress(offset + (1 - offset) * value, message); });
}
} // namespace

PlateRecognition recognizePlates(const CloudData &cloud, const BeamEstimate &estimate, std::stop_token stop,
                                 const ProgressCallback &progress)
{
    return recognizeFlangedWeldments(cloud, estimate, false, stop, progress);
}

std::optional<PlateRecognition> detail::tryFlangedWeldments(const CloudData &cloud, std::stop_token stop)
{
    if (cloud.points.size() < minimumSupport) return {};
    try
    {
        auto result = recognizeFlangedWeldments(cloud, estimateBeam(cloud, stop), true, stop, {});
        if (!result.plates.front().thicknessMm) return {};
        result.type = "other";
        result.warnings.insert(result.warnings.begin(),
            "其他模型：已识别腹板和两侧边缘翼板，按翼板最大厚度估算腹板厚度。");
        return result;
    }
    catch (const GeometryError &error)
    {
        if (!lacksEvidence(error)) throw;
        return {};
    }
}
} // namespace reverse
