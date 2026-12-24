/* 文件描述：将逆向建模的工程快照格式化为本次命令的业务详情。 */
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>

#include "commands/CommandDetails.h"
#include "commands/CommandService.h"
#include "core/PlateIds.h"

namespace reverse
{
std::string detectedWorkpieces(const ProjectSnapshot &project)
{
    if (!project.model || !project.committedRecognitionOptions || project.committedRecognitionOptions->type != "auto")
        return {};
    // 统计仍在模型中的焊件，删除单块板后同组的其余板件仍归属于原焊件。
    std::set<std::string_view> beams, bars, others;
    for (const auto &plate : project.model->plates)
    {
        const auto prefix = workpiecePrefix(plate.id);
        if (prefix.starts_with("hbeam-") || (prefix.empty() && project.model->recognitionOptions.type == "hbeam"))
            beams.insert(prefix);
        else if (prefix.starts_with("tbar-")) bars.insert(prefix);
        else if (plate.id.starts_with("other-")) others.insert(prefix);
    }
    std::string text;
    const auto append = [&](const char *name, std::size_t count)
    {
        if (count == 0) return;
        if (!text.empty()) text += "、";
        text += name + std::to_string(count) + " 件";
    };
    append("H 型钢 ", beams.size());
    append("T 排 ", bars.size());
    append("其他焊件 ", others.size());
    return text;
}

std::string commandDetails(const std::string &name, const ProjectSnapshot &project)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(8);
    const bool cloudChanged = name == "cloud.import" || name == "cloud.crop" || name == "cloud.delete" ||
                              name == "cloud.undo" || name == "cloud.redo" || name == "cloud.reset";
    const auto warnings = [&out](const auto &values, const std::string &prefix) {
        for (const auto &warning : values) out << prefix << warning << '\n';
    };
    if (cloudChanged)
    {
        if (name == "cloud.import") out << "源文件：" << project.sourcePathUtf8 << '\n';
        if (project.cloud)
        {
            const auto &cloud = *project.cloud;
            out << "原始点 " << cloud.sourcePointCount << "；无效点 " << cloud.invalidPointCount
                << "；当前点 " << cloud.points.size() << "；1 单位 = " << cloud.sourceScaleToMm << " mm。\n";
            if (project.estimate) warnings(project.estimate->warnings, "初值：");
            if (name != "cloud.import") out << "源文件未修改，可使用撤销、重做或重置恢复点云。\n";
        }
        else if (project.model)
        {
            out << "模型格式 " << project.model->importedFormat << "；显示及导出单位 mm。\n";
        }
        warnings(project.warnings, "");
    }
    if ((name == "model.reconstruct_local" || name == "model.reconstruct" || name == "model.parametric") && project.model)
    {
        out << "模型版本 " << project.revision << "；" << project.model->solidCount << " 个板件实体，"
            << project.model->surfaceCount << " 个观测面。\n";
        out << (project.model->fromPointCloud ? "双击板厚标签可修改，厚度来源可在属性中查看。"
                                                            : "手动参数模型，标签不是点云识别厚度。") << '\n';
        warnings(project.model->warnings, "");
    }
    if ((name == "model.export_step" || name == "model.export_cwrm") && project.lastExport)
    {
        const auto &result = *project.lastExport;
        out << (name == "model.export_cwrm" ? "CWRM 回读：" : "STEP 回读：") << result.solidCount << " 个实体，" << result.surfaceCount << " 个观测面，"
            << result.fileBytes << " 字节；文件：" << project.exportedPathUtf8 << '\n';
    }
    if ((name == "cloud.export" || name == "model.export_pcd") && project.lastCloudExport)
    {
        const auto &result = *project.lastCloudExport;
        out << "PCD 导出：" << result.pointCount << " 点，" << result.fileBytes << " 字节，"
            << (result.precision == CloudPrecision::Single ? "单精度" : "双精度")
            << "，文件 " << project.exportedCloudPathUtf8 << '\n';
    }
    if (name == "model.deviation" && project.deviation)
    {
        const auto &result = *project.deviation;
        out << "偏差（mm）：均值 " << result.meanMm << "，RMS " << result.rmsMm << "，P95 " << result.p95Mm
            << "，最大 " << result.maximumMm << "；" << result.pointCount << " 点。仅当前矩形板件表面。\n";
    }
    return out.str();
}
} // namespace reverse
