/*
 * 文件描述：在腹板局部 XZ 平面分别检查纵向两端。两翼板齐头、两侧肩部和
 * 突出段的侧边均有连续观测时，按横截面前沿验证直端或相切圆头，保留孔区。
 * 全宽伸出、遮挡缺测或孤立点不生成局部轮廓。输入点为已归属腹板的可见面点。
 */
#include "geometry/ObservedWebEnds.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

#include "geometry/PlateRecognition.h"

namespace reverse::detail
{
namespace
{
using Support = std::span<const Eigen::Vector3d>;

struct End
{
    double root, tip, low, high;
    bool round;
};

double percentile(std::vector<double> &samples, double fraction)
{
    const auto offset = static_cast<std::size_t>((samples.size() - 1) * fraction);
    auto nth = samples.begin() + offset;
    std::nth_element(samples.begin(), nth, samples.end());
    return *nth;
}

// 检查整段边缘的支持分布，防止把空隙另一侧的板件或几处离群点连成突出端。
bool supportedEdge(Support points, int along, double first, double last, double across,
                   double tolerance, std::stop_token stop)
{
    if (last - first < 2 * tolerance) return false;
    std::array<bool, 8> coverage{};
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        if (i % 8192 == 0 && stop.stop_requested()) throw GeometryError("cancelled", "腹板轮廓识别已取消。");
        const auto &p = points[i];
        if (p[along] < first || p[along] > last || std::abs(p[2 - along] - across) > tolerance) continue;
        const auto index = static_cast<std::size_t>((p[along] - first) / (last - first) * coverage.size());
        coverage[std::min(index, coverage.size() - 1)] = true;
    }
    // 可容忍零散缺测，但不能跨过连续两段空白。
    for (std::size_t i = 1; i < coverage.size(); ++i)
        if (!coverage[i - 1] && !coverage[i]) return false;
    return std::count(coverage.begin(), coverage.end(), true) >= 6;
}

std::optional<End> observeEnd(PlateRecognition &result, Support points, int sign, std::stop_token stop)
{
    // 将两端都投到朝外为正的纵向坐标，不要求工件沿工程 X 轴摆放。
    const auto edge = [sign](const RecognizedPlate &plate)
    {
        return sign > 0 ? plate.maximumMm.x : -plate.minimumMm.x;
    };
    auto &web = result.plates.front();
    const double first = edge(result.plates[1]), second = edge(result.plates[2]);
    const double tolerance = std::max({0.5, 1.5 * result.scanSpacingMm, 2.5 * result.surfaceNoiseMm});
    const double root = (first + second) / 2;
    if (std::abs(first - second) > 4 * tolerance || edge(web) - root < 4 * tolerance) return {};

    std::vector<double> x, z;
    const double outside = std::max(first, second) + 2 * tolerance;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        if (i % 8192 == 0 && stop.stop_requested()) throw GeometryError("cancelled", "腹板轮廓识别已取消。");
        if (sign * points[i].x() <= outside) continue;
        x.push_back(sign * points[i].x());
        z.push_back(points[i].z());
    }
    if (x.size() < minimumWebPoints) return {};
    const double low = percentile(z, .005), high = percentile(z, .995);
    const double radius = (high - low) / 2;
    const double tip = percentile(x, .999);
    if (radius < 3 * tolerance || tip - outside < 2 * tolerance ||
        low - web.minimumMm.z < 3 * tolerance || web.maximumMm.z - high < 3 * tolerance) return {};

    if (!supportedEdge(points, 2, web.minimumMm.z, low, sign * root, tolerance, stop) ||
        !supportedEdge(points, 2, high, web.maximumMm.z, sign * root, tolerance, stop)) return {};

    // 翼板端线有完整的腹板边缘，但与外侧点片之间整段无点。保留本件端线，
    // 不能在拒绝局部轮廓后仍把整块矩形和外侧点片上的孔延伸到空隙另一边。
    if (*std::min_element(x.begin(), x.end()) > outside + 3 * tolerance &&
        supportedEdge(points, 2, low, high, sign * root, tolerance, stop))
    {
        (sign > 0 ? web.maximumMm.x : web.minimumMm.x) = sign * root;
        std::erase_if(web.holes, [=](const ObservedWebHole &hole)
        {
            const double half = std::abs(hole.direction.x) * hole.straightLengthMm / 2 + hole.radiusMm;
            return sign * hole.centerMm.x + half >= root;
        });
        result.warnings.emplace_back("腹板端线外的点片与板面之间有连续空隙，已按可见端线保留腹板。");
        return {};
    }

    // 每个横向分段独立测量最外侧边缘。圆头的半径来自两条侧边的间距，
    // 只有观测前沿与相切圆弧吻合时才使用圆弧，直端优先。
    const int count = static_cast<int>(std::clamp(radius / result.scanSpacingMm, 8.0, 32.0));
    const double step = (high - low) / count;
    std::vector<std::vector<double>> sections(count);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        if (i % 8192 == 0 && stop.stop_requested()) throw GeometryError("cancelled", "腹板轮廓识别已取消。");
        const auto &p = points[i];
        if (sign * p.x() <= outside || p.z() < low || p.z() > high) continue;
        const int slice = std::min(count - 1, static_cast<int>((p.z() - low) / step));
        sections[slice].push_back(sign * p.x());
    }
    bool flat = true, round = true;
    for (int i = 0; i < count; ++i)
    {
        if (sections[i].size() < 3) return {};
        const double front = percentile(sections[i], .99);
        const double dz = (i + .5) * step - radius;
        const double dx = front - (tip - radius);
        flat &= std::abs(tip - front) <= tolerance;
        round &= dx > 0 && std::abs(std::hypot(dx, dz) - radius) <= tolerance + step / 2;
    }
    if (!flat && !round) return {};
    const double tangent = flat ? tip : tip - radius;
    if (tangent - root < 2 * tolerance ||
        !supportedEdge(points, 0, std::min(sign * root, sign * tangent), std::max(sign * root, sign * tangent),
                       low, tolerance, stop) ||
        !supportedEdge(points, 0, std::min(sign * root, sign * tangent), std::max(sign * root, sign * tangent),
                       high, tolerance, stop)) return {};
    return End{sign * root, sign * tip, low, high, !flat};
}
} // namespace

void recognizeWebEnds(PlateRecognition &recognition, Support support, std::stop_token stop)
{
    const auto left = observeEnd(recognition, support, -1, stop);
    const auto right = observeEnd(recognition, support, 1, stop);
    if (!left && !right) return;

    auto &web = recognition.plates.front();
    const double y = web.minimumMm.y, z0 = web.minimumMm.z, z1 = web.maximumMm.z;
    const double x0 = left ? left->root : web.minimumMm.x;
    const double x1 = right ? right->root : web.maximumMm.x;
    if (x0 >= x1) return;
    // 顺序闭合两条纵边和两端，所有轮廓点都在腹板下表面，随后沿局部 Y 拉伸。
    const auto append = [&](const std::optional<End> &end, double root, int sign)
    {
        const double start = sign > 0 ? z0 : z1, finish = sign > 0 ? z1 : z0;
        if (!end)
        {
            web.outline.push_back({{root, y, start}, {root, y, finish}, {}});
            return;
        }
        const double a = sign > 0 ? end->low : end->high, b = sign > 0 ? end->high : end->low;
        const double x = end->round ? end->tip - sign * (end->high - end->low) / 2 : end->tip;
        web.outline.push_back({{root, y, start}, {root, y, a}, {}});
        web.outline.push_back({{root, y, a}, {x, y, a}, {}});
        web.outline.push_back({{x, y, a}, {x, y, b}, {}});
        if (end->round) web.outline.back().arcMiddleMm = Vec3{end->tip, y, (a + b) / 2};
        web.outline.push_back({{x, y, b}, {root, y, b}, {}});
        web.outline.push_back({{root, y, b}, {root, y, finish}, {}});
    };
    web.outline.push_back({{x0, y, z0}, {x1, y, z0}, {}});
    append(right, x1, 1);
    web.outline.push_back({{x1, y, z1}, {x0, y, z1}, {}});
    append(left, x0, -1);
    if (left) web.minimumMm.x = left->tip;
    if (right) web.maximumMm.x = right->tip;
    recognition.warnings.emplace_back("腹板端部已按可见肩部和突出段边缘恢复局部轮廓，端部突出容差仅对全宽直端生效。");
}
} // namespace reverse::detail
