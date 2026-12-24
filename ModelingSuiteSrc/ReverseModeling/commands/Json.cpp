/*
 * 文件描述：
 * 实现版本化 JSON 摘要与辅助建模参数读取，避免将点云大数组和第三方对象传入命令消息。
 */
#include "commands/Json.h"
#include "core/PlateIds.h"
#include "geometry/Geometry.h"

#include <cmath>

namespace reverse {
namespace {
using nlohmann::json;
json vectorJson(const Vec3& v) { return json::array({v.x, v.y, v.z}); }
json frameJson(const BeamFrame& f) {
    return {{"originMm", vectorJson(f.originMm)}, {"xAxis", vectorJson(f.xAxis)},
            {"yAxis", vectorJson(f.yAxis)}, {"zAxis", vectorJson(f.zAxis)}};
}
json parametersJson(const BeamParameters& p) {
    return {{"length", p.length}, {"width", p.width}, {"height", p.height},
            {"webThickness", p.webThickness}, {"flangeThickness", p.flangeThickness},
            {"ribThickness", p.ribThickness}, {"ribStations", p.ribStations},
            {"swapCrossSection", p.swapCrossSection}, {"mirrorSymmetry", p.mirrorSymmetry}};
}
json platesJson(const std::vector<RecognizedPlate> &plates) {
    json result = json::array();
    for (const auto &plate : plates) {
        result.push_back({{"id", plate.id}, {"minimumMm", vectorJson(plate.minimumMm)},
            {"maximumMm", vectorJson(plate.maximumMm)}, {"normalAxis", plate.normalAxis},
            {"thicknessMm", plate.thicknessMm ? json(*plate.thicknessMm) : json(nullptr)},
            {"thicknessSpreadMm", plate.thicknessSpreadMm}, {"supportPoints", plate.supportPoints},
            {"method", plate.method}});
        if (const auto prefix = workpiecePrefix(plate.id); !prefix.empty())
        {
            result.back()["workpieceId"] = prefix.substr(0, prefix.size() - 1);
            result.back()["workpieceType"] = prefix.substr(0, prefix.find('-'));
        }
        auto &holes = result.back()["holes"] = json::array();
        for (const auto &hole : plate.holes)
            holes.push_back({{"kind", hole.straightLengthMm > 0 ? "slot" : "circle"},
                {"centerMm", vectorJson(hole.centerMm)}, {"direction", vectorJson(hole.direction)},
                {"radiusMm", hole.radiusMm}, {"straightLengthMm", hole.straightLengthMm},
                {"fitErrorMm", hole.fitErrorMm}, {"boundarySupport", hole.boundarySupport}});
        auto &outline = result.back()["outline"] = json::array();
        for (const auto &segment : plate.outline)
            outline.push_back({{"kind", segment.arcMiddleMm ? "arc" : "line"},
                {"firstMm", vectorJson(segment.firstMm)}, {"lastMm", vectorJson(segment.lastMm)},
                {"arcMiddleMm", segment.arcMiddleMm ? vectorJson(*segment.arcMiddleMm) : json(nullptr)}});
        auto &footprint = result.back()["uprightFootprint"] = json::array();
        for (const auto &loop : plate.uprightFootprint)
        {
            auto edges = json::array();
            for (const auto &segment : loop)
            {
                edges.push_back({{"kind", segment.arcMiddleMm ? "arc" : "line"},
                    {"firstMm", vectorJson(segment.firstMm)}, {"lastMm", vectorJson(segment.lastMm)},
                    {"arcMiddleMm", segment.arcMiddleMm ? vectorJson(*segment.arcMiddleMm) : json(nullptr)}});
            }
            footprint.push_back(std::move(edges));
        }
    }
    return result;
}
double number(const json& data, const char* name) {
    if (!data.contains(name) || !data.at(name).is_number())
        throw GeometryError("invalid_parameters", std::string("Expected numeric field: ") + name);
    const auto value = data.at(name).get<double>();
    if (!std::isfinite(value)) throw GeometryError("invalid_parameters", "Parameter must be finite.");
    return value;
}
Vec3 vectorValue(const json& value) {
    if (!value.is_array() || value.size() != 3)
        throw GeometryError("invalid_frame", "Frame vectors must contain three finite numbers.");
    Vec3 result{value.at(0).get<double>(), value.at(1).get<double>(), value.at(2).get<double>()};
    if (!std::isfinite(result.x) || !std::isfinite(result.y) || !std::isfinite(result.z))
        throw GeometryError("invalid_frame", "Frame vectors must be finite.");
    return result;
}
} // namespace

const char* taskStateName(TaskState state) noexcept {
    switch (state) {
    case TaskState::Queued: return "queued";
    case TaskState::Running: return "running";
    case TaskState::Succeeded: return "succeeded";
    case TaskState::Failed: return "failed";
    case TaskState::Cancelled: return "cancelled";
    }
    return "unknown";
}

LengthUnit parseLengthUnit(std::string_view value) {
    if (value == "mm") return LengthUnit::Millimeter;
    if (value == "cm") return LengthUnit::Centimeter;
    if (value == "m") return LengthUnit::Meter;
    throw GeometryError("invalid_unit", "Explicit input unit must be mm, cm or m.");
}

json toJson(const TaskSnapshot& task) {
    return {{"schemaVersion", 1}, {"taskId", task.id}, {"operation", task.operation},
            {"state", taskStateName(task.state)}, {"progress", task.progress},
            {"message", task.message}, {"errorCode", task.errorCode},
            {"cancellationRequested", task.cancellationRequested}};
}

json toJson(const ProjectSnapshot& project) {
    json result{{"schemaVersion", 1},
                {"revision", project.revision},
                {"lengthUnit", "mm"},
                {"cloudId", project.cloudId},
                {"modelId", project.modelId},
                {"sourcePath", project.sourcePathUtf8},
                {"warnings", project.warnings},
                {"selectedPointCount", project.selection ? project.selection->size() : 0},
                {"canUndoCloud", project.canUndoCloud},
                {"canUndo", project.canUndo},
                {"canRedo", project.canRedo},
                {"canReset", project.canReset},
                {"undoLabel", project.undoLabel},
                {"redoLabel", project.redoLabel},
                {"historySteps", project.historySteps},
                {"historyArrayBytes", project.historyArrayBytes},
                {"canRedoCloud", project.canRedoCloud},
                {"canResetCloud", project.canResetCloud}};
    result["referencePlane"] = nullptr;
    if (project.referencePlane)
    {
        const auto &plane = *project.referencePlane;
        result["referencePlane"] = {{"pointsMm", {vectorJson(plane.pointsMm[0]), vectorJson(plane.pointsMm[1]),
            vectorJson(plane.pointsMm[2])}}, {"normal", vectorJson(plane.normal)}, {"xAxis", vectorJson(plane.xAxis)}};
    }
    result["section"] = {{"enabled", project.section.enabled}, {"offsetMm", project.section.offsetMm},
                         {"reversed", project.section.reversed},
                         {"plane", project.section.source == SectionPlaneSource::Bottom ? "bottom" : "reference"}};
    if (project.cloud) {
        const auto& c = *project.cloud;
        result["cloud"] = {{"sourcePath", project.sourcePathUtf8}, {"sourcePointCount", c.sourcePointCount},
            {"validPointCount", c.points.size()}, {"invalidPointCount", c.invalidPointCount},
            {"fields", c.fields}, {"hasIntensity", c.hasIntensity}, {"sourceScaleToMm", c.sourceScaleToMm},
            {"originMm", vectorJson(c.originMm)}, {"boundsMinMm", vectorJson(c.boundsMinMm)},
            {"boundsMaxMm", vectorJson(c.boundsMaxMm)}};
    }
    if (project.estimate) {
        const auto& e = *project.estimate;
        result["estimate"] = {{"method", "pca_oriented_bounds_initial_guess"}, {"frame", frameJson(e.frame)},
            {"length", e.length}, {"width", e.width}, {"height", e.height}, {"warnings", e.warnings}};
    }
    if (project.model) {
        const auto& m = *project.model;
        result["model"] = {{"method", !m.importedFormat.empty() ? "imported_cad" : m.fromPointCloud ? "observed_plate_edges" : "manual_parametric_plates"}, {"frame", frameJson(m.frame)},
            {"parameters", parametersJson(m.parameters)}, {"solidCount", m.solidCount},
            {"surfaceCount", m.surfaceCount}, {"plates", platesJson(m.plates)},
            {"volumeMm3", m.volumeMm3}, {"partIds", m.partIds}};
        result["model"]["obstacles"] = json::object();
        for (const auto &[id, info] : m.obstacleParts)
            result["model"]["obstacles"][id] = {{"supportPoints", info.supportPoints}, {"resolutionMm", info.resolutionMm},
                {"paddingMm", info.paddingMm}, {"method", info.boundingBox ? "occupancy_bounding_box" : "point_cloud_convex_envelope"}};
        result["model"]["importedThicknesses"] = json::object();
        for (const auto &[id, info] : m.importedThicknesses)
        {
            result["model"]["importedThicknesses"][id] = {{"thicknessMm", info.thicknessMm},
                {"centerMm", vectorJson(info.centerMm)}, {"normal", vectorJson(info.normal)}, {"method", "cad_parallel_faces"}};
        }
        result["model"]["thicknessOverrides"] = json::object();
        for (const auto &[id, info] : m.thicknessOverrides)
        {
            result["model"]["thicknessOverrides"][id] = {{"thicknessMm", info.thicknessMm},
                {"centerMm", vectorJson(info.centerMm)}, {"normal", vectorJson(info.normal)}, {"method", "manual_edit"}};
        }
        result["model"]["edgeTreatedParts"] = m.edgeTreatedParts;
        result["model"]["holeEditedParts"] = m.holeEditedParts;
        result["model"]["mirroredParts"] = m.mirroredParts;
        result["model"]["mirrorCompletedParts"] = m.mirrorCompletedParts;
        result["model"]["reconstructableParts"] = m.reconstructableParts;
        result["model"]["editSources"] = m.editSources;
        result["model"]["localSourceUnavailable"] = m.localSourceUnavailable;
        result["model"]["locallyReconstructedParts"] = m.locallyReconstructedParts;
        result["model"]["contourExpandedParts"] = m.contourExpandedParts;
        result["model"]["generatedPlates"] = json::object();
        for (const auto &[id, info] : m.generatedPlates)
            result["model"]["generatedPlates"][id] = {{"kind", info.kind == PlateGenerationKind::Cover ? "cover" : "base"},
                {"sourcePartId", info.sourcePartId}, {"secondSourcePartId", info.secondSourcePartId},
                {"baseMode", info.baseMode == BasePlateMode::Horizontal ? "horizontal" : "vertical_pair"}};
        result["model"]["importedFormat"] = m.importedFormat;
        result["model"]["partTransforms"] = nlohmann::json::object();
        for (const auto &[id, transform] : m.partTransforms) result["model"]["partTransforms"][id] = frameJson(transform);
        if (m.fromPointCloud) {
            result["model"]["recognitionOptions"] = {
                {"mirrorSymmetry", m.recognitionOptions.mirrorSymmetry},
                {"endOverhangToleranceMm", m.recognitionOptions.endOverhangToleranceMm},
                {"recognizeWebHoles", m.recognitionOptions.recognizeWebHoles},
                {"minimumHoleRadiusMm", m.recognitionOptions.minimumHoleRadiusMm},
                {"type", m.recognitionOptions.type},
                {"onGround", m.recognitionOptions.onGround},
                {"regularUpperSurface", m.recognitionOptions.regularUpperSurface},
                {"projectionOntoBorder", m.recognitionOptions.projectionOntoBorder},
                {"perpendicularHypothesis", m.recognitionOptions.perpendicularHypothesis},
                {"maximumSlotWidthMm", m.recognitionOptions.maximumSlotWidthMm},
                {"maximumBaseWidthMm", m.recognitionOptions.maximumBaseWidthMm},
                {"generateObstacles", m.recognitionOptions.generateObstacles},
                {"obstacleExclusionDistanceMm", m.recognitionOptions.obstacleExclusionDistanceMm}};
            if (project.committedRecognitionOptions)
                result["model"]["recognitionOptions"]["requestedType"] = project.committedRecognitionOptions->type;
            for (const auto &[id, frame] : m.recognizedPartFrames)
                result["model"]["recognizedPartFrames"][id] = frameJson(frame);
            result["model"]["warnings"] = m.warnings;
        }
    }
    if (project.recognition) {
        result["recognition"] = {{"frame", frameJson(project.recognition->frame)},
                                 {"plates", platesJson(project.recognition->plates)},
                                 {"warnings", project.recognition->warnings},
                                 {"type", project.recognition->type},
                                 {"scanSpacingMm", project.recognition->scanSpacingMm},
                                 {"surfaceNoiseMm", project.recognition->surfaceNoiseMm},
                                 {"contourToleranceMm", project.recognition->contourToleranceMm}};
        for (const auto &[id, frame] : project.recognition->plateFrames)
            result["recognition"]["plateFrames"][id] = frameJson(frame);
    }
    if (project.lastExport) {
        const auto& e = *project.lastExport;
        result["step"] = {{"path", project.exportedPathUtf8}, {"valid", e.valid},
            {"solidCount", e.solidCount}, {"surfaceCount", e.surfaceCount},
            {"volumeMm3", e.volumeMm3}, {"fileBytes", e.fileBytes}};
    }
    if (project.lastCloudExport) {
        const auto& e = *project.lastCloudExport;
        result["pcd"] = {{"path", project.exportedCloudPathUtf8}, {"pointCount", e.pointCount},
            {"fileBytes", e.fileBytes}, {"hasIntensity", e.hasIntensity}, {"lengthUnit", "mm"},
            {"precision", cloudPrecisionName(e.precision)}};
    }
    if (project.deviation) {
        const auto& d = *project.deviation;
        result["deviation"] = {{"method", d.method}, {"pointCount", d.pointCount}, {"meanMm", d.meanMm},
            {"rmsMm", d.rmsMm}, {"p95Mm", d.p95Mm}, {"maximumMm", d.maximumMm},
            {"scope", "point_to_separate_rectangular_plate_surfaces; not a dimensional acceptance verdict"}};
    }
    return result;
}

BeamParameters parseBeamParameters(const json& value) {
    if (!value.is_object()) throw GeometryError("invalid_parameters", "Expected parameter JSON object.");
    if (value.value("schemaVersion", 1) != 1)
        throw GeometryError("unsupported_schema", "Only parameter schemaVersion 1 is supported.");
    if (value.value("lengthUnit", std::string("mm")) != "mm")
        throw GeometryError("invalid_unit", "Model parameter lengths must be in mm.");
    const auto& p = value.contains("parameters") ? value.at("parameters") : value;
    BeamParameters result;
    result.length = number(p, "length");
    result.width = number(p, "width");
    result.height = number(p, "height");
    result.webThickness = number(p, "webThickness");
    result.flangeThickness = number(p, "flangeThickness");
    result.ribThickness = p.contains("ribThickness") ? number(p, "ribThickness") : 0.0;
    result.ribStations = p.value("ribStations", std::vector<double>{});
    result.swapCrossSection = p.value("swapCrossSection", false);
    result.mirrorSymmetry = p.value("mirrorSymmetry", false);
    for (const auto station : result.ribStations)
        if (!std::isfinite(station)) throw GeometryError("invalid_parameters", "Rib stations must be finite.");
    return result;
}

std::optional<BeamFrame> parseFrameOverride(const json& value) {
    if (!value.contains("frame")) return {};
    const auto& f = value.at("frame");
    return BeamFrame{vectorValue(f.at("originMm")), vectorValue(f.at("xAxis")),
                     vectorValue(f.at("yAxis")), vectorValue(f.at("zAxis"))};
}
} // namespace reverse
