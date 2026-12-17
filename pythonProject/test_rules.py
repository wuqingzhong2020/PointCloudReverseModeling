"""相关测试规则。左侧为源码根相对路径（构建工具相对仓库根），右侧为 CTest 套件名。"""

FILE_RULES: dict[str, str] = {
    # 构建工具、两款产品及其共享库
    "envBuild.py envBuild.example.ini pythonProject/* tests/python/*": "EnvBuildUnitTests",
    "tests/commandManager/test_generator.py": "CommandGeneratorUnitTests",
    "tests/ParametricModelingTests/* ParametricModeling/*": "ParametricModelingTests",
    "tests/ReverseModelingTests/application_log_probe.cpp": "ApplicationLog",
    "tests/ReverseModelingTests/TestApplication.*":
        "DockWorkspaceTest ReconstructionPanelTest PointModelingUi ThicknessLabelEditor",
    "Shared/*": "PythonCommands MixedScripts CommandScripts CommandFeedback CommandMacros ParametricModelingTests",
    "commandManager/generator/* commandManager/templates/* cmake/CommandGeneration.cmake":
        "CommandGeneratorUnitTests CommandGeneration CommandHelp ParametricModelingTests",
    "commandManager/include/* commandManager/src/* commandManager/*.cmake commandManager/CMakeLists.txt":
        "CommandParsing CommandValidation CommandHelp CommandRegistration CommandExecution ParametricModelingTests",
    "CMakeLists.txt CMakePresets.json cmake/* tests/CMakeLists.txt tests/tests.cmake":
        "EnvBuildUnitTests CommandGeneratorUnitTests CommandService Geometry DockWorkspaceTest "
        "ReconstructionPanelTest ParametricModelingTests",
    "ReverseModeling/main.cpp": "StartupExecution StartupArguments",
    "ReverseModeling/*.cmake ReverseModeling/CMakeLists.txt "
    "tests/ReverseModelingTests/*.cmake tests/ReverseModelingTests/CMakeLists.txt":
        "CommandService Geometry DockWorkspaceTest ReconstructionPanelTest",
    "ReverseModeling/examples/*tbar*": "TBarRecognition",
    "ReverseModeling/examples/*structural_steel*": "StructuralSteel",
    "ReverseModeling/examples/*other_weldment*": "OtherModelRecognition",
    "ReverseModeling/examples/beam-parameters.json": "Geometry CommandService",
    "ReverseModeling/commandDefinitions/*": "CommandGeneratorUnitTests CommandGeneration CommandHelp",
    "ReverseModeling/execCommonds/*": "CommandGeneration CommandHelp",

    # 公共数据、命令与工程状态
    "ReverseModeling/core/PlateIds.h": "PlateRecognition ModelDisplay PointModeling SectionPlane",
    "ReverseModeling/core/Types.h": "Geometry CommandService ProjectHistoryTest ModelDisplay",
    "ReverseModeling/core/ReferencePlane.h": "ReferencePlane SectionPlane ReferencePlaneCommands",
    "ReverseModeling/core/PlateEditing.h": "PlateEditing CrossPlate EndCapPlate PlateGeneration",
    "ReverseModeling/commands/ApplicationLog.*": "ApplicationLog ProjectDiagnostics",
    "ReverseModeling/commands/StartupArguments.*": "StartupArguments StartupExecution ScriptArguments",
    "ReverseModeling/commands/CommandDetails.*": "CommandTranscript CommandFeedback",
    "ReverseModeling/commands/CommandBindings.*": "CommandService CommandFeedback CommandTranscript PythonCommands",
    "ReverseModeling/commands/CommandSubmission.*": "UiCommandEcho UiOperationFeedback CommandTranscript",
    "ReverseModeling/commands/CommandService.*": "CommandService CommandQueue CommandScripts PythonCommands CommandMacros MixedScripts ScriptEcho",
    "ReverseModeling/commands/Json.*": "CommandService UiCommandEcho CommandFeedback",
    "ReverseModeling/commands/ProjectOperations.*":
        "ProjectEditTransactions ProjectCommitTransactions CloudTransactions CloudCancellation ProjectDiagnostics",
    "ReverseModeling/commands/ProjectHistory.*": "ProjectHistoryTest ProjectReplayPolicy ProjectCommitTransactions",
    "ReverseModeling/commands/ReplayJournal.*": "ProjectReplayPolicy ProjectHistoryTest CommandMacros",
    "ReverseModeling/commands/SectionPlane.*": "SectionPlane ReferencePlaneCommands",
    "ReverseModeling/commands/TaskOutput.*": "TaskOutputTest CommandTranscript",
    "ReverseModeling/commands/PlateEditCommands.*": "PlateEditing CrossPlate EndCapPlate PlateHoleCommands",
    "ReverseModeling/commands/PointModelingCommands.*": "PointModeling PointModelingUi",
    # 点云、识别、建模及文件交换
    "ReverseModeling/geometry/PointCloud.*": "PointCloud CloudImportCommands CloudTransactions CloudCancellation",
    "ReverseModeling/geometry/CloudEditing.*": "CloudEditing CloudCommands CloudEditCommands CloudTransactions CloudCancellation",
    "ReverseModeling/geometry/BeamModel.*": "Geometry PlateRecognition OverheadScan ObservedWebHoles TBarRecognition OtherModelRecognition",
    "ReverseModeling/geometry/PlateRecognition.* ReverseModeling/geometry/HBeamGroups.*":
        "PlateRecognition OverheadScan ObservedWebHoles ObstacleReconstruction OtherModelRecognition",
    "ReverseModeling/geometry/ObservedWebHoles.* ReverseModeling/geometry/ObservedWebEnds.*":
        "ObservedWebHoles PlateRecognition OverheadScan OtherModelRecognition ObstacleReconstruction",
    "ReverseModeling/geometry/ScanProfile.*": "ScanProfile OverheadScan PlateRecognition ObservedWebHoles OtherModelRecognition",
    "ReverseModeling/geometry/RecognizedShape.*": "PlateRecognition ObservedWebHoles OtherModelRecognition TBarRecognition",
    "ReverseModeling/geometry/TBarRecognition.*": "TBarRecognition",
    "ReverseModeling/geometry/OtherModelRecognition.*": "OtherModelRecognition ObservedWebHoles ObstacleReconstruction",
    "ReverseModeling/geometry/EnclosureThickness.*": "OtherModelRecognition",
    "ReverseModeling/geometry/ObstacleReconstruction.*": "ObstacleReconstruction OtherModelRecognition TBarRecognition",
    "ReverseModeling/geometry/ModelReconstruction.*": "LocalReconstruction ObstacleReconstruction PointModeling",
    "ReverseModeling/geometry/LocalReconstruction.* ReverseModeling/workbench/LocalReconstructionTool.*": "LocalReconstruction",
    "ReverseModeling/geometry/PointModeling.* ReverseModeling/workbench/PointModelingTool.*": "PointModeling PointModelingUi",
    "ReverseModeling/geometry/ModelImport.*": "FileExchange CloudTransactions",
    "ReverseModeling/geometry/ModelEx* ReverseModeling/geometry/PointCloudExport.* ReverseModeling/geometry/StagedFile.*":
        "FileExchange ExportTransactions",
    "ReverseModeling/geometry/ModelDeviation.*": "Geometry CloudTransactions CloudCancellation",
    "ReverseModeling/geometry/Geometry.h": "Geometry CommandService ModelEditing PlateRecognition FileExchange",
    "ReverseModeling/geometry/ModelState.*": "ModelPresentation ModelEditing ModelDisplay PlateThickness",
    "ReverseModeling/geometry/ModelAssembly.*": "MirrorCompletion StructuralSteel PlateGeneration PlateEditing CrossPlate EndCapPlate",
    "ReverseModeling/geometry/ModelEditing.*": "ModelEditing ModelDeleteCommands ModelTransform EdgeTreatment PlateThickness PlateContour PlateHoles",
    "ReverseModeling/geometry/ModelTransform.* ReverseModeling/workbench/*Transform*": "ModelTransform ModelEditing",
    "ReverseModeling/geometry/ReferencePlane.* ReverseModeling/workbench/*ReferencePlane*": "ReferencePlane ReferencePlaneCommands",
    "ReverseModeling/geometry/MirrorCompletion.*": "MirrorCompletion",
    "ReverseModeling/geometry/CrossPlate.* ReverseModeling/workbench/CrossPlateTool.*": "CrossPlate",
    "ReverseModeling/geometry/EndCapPlate.* ReverseModeling/workbench/EndCapTool.*": "EndCapPlate",
    "ReverseModeling/geometry/StructuralSteel.* ReverseModeling/workbench/StructuralSteelTool.*": "StructuralSteel",
    "ReverseModeling/geometry/PlateGeneration.* ReverseModeling/workbench/PlateGeneration*": "PlateGeneration",
    "ReverseModeling/geometry/PlateHoles.* ReverseModeling/workbench/HoleTool.*": "PlateHoles PlateHoleCommands",
    "ReverseModeling/geometry/PlateContour.*": "PlateContour PlateContourCommands",
    "ReverseModeling/geometry/PlateThickness.*": "PlateThickness PlateThicknessCommands ThicknessLabel ModelDisplay",
    "ReverseModeling/geometry/PlateOutlineTreatment.*": "EdgeTreatment EdgeTreatmentCommands PlateThickness PlateContour PlateHoles",
    "ReverseModeling/geometry/PlateEditing.* ReverseModeling/geometry/PlateCutting.* ReverseModeling/geometry/PlateRelation.* "
    "ReverseModeling/geometry/PlateRepair.* ReverseModeling/geometry/assembly/*.cpp ReverseModeling/geometry/assembly/*.h":
        "PlateEditing PlateEditingSamples",
    # 工作台、视口与交互
    "ReverseModeling/workbench/DockWorkspace.*": "DockWorkspaceTest",
    "ReverseModeling/workbench/WorkbenchAction* ReverseModeling/workbench/WorkbenchTheme.* "
    "ReverseModeling/workbench/resources/*": "DockWorkspaceTest ReconstructionPanelTest",
    "ReverseModeling/workbench/WorkbenchPanels.*":
        "ReconstructionPanelTest PlateRecognition TBarRecognition OtherModelRecognition ObstacleReconstruction",
    "ReverseModeling/workbench/RibbonBuilder.* ReverseModeling/workbench/EditorActionPolicy.*":
        "EditorActionPolicy DockWorkspaceTest",
    "ReverseModeling/workbench/MainWindow*":
        "EditorActionPolicy DockWorkspaceTest ReconstructionPanelTest UiCommandEcho UiOperationFeedback",
    "ReverseModeling/workbench/RecentFilesMenu.*": "CloudImportCommands StartupExecution",
    "ReverseModeling/workbench/UiConversions.h": "ModelDisplay PointCloudDisplay UiCommandEcho",
    "ReverseModeling/workbench/*Console*": "UnifiedConsole PythonConsole CommandTranscript CommandFeedback",
    "ReverseModeling/workbench/ModelDisplayData.* ReverseModeling/workbench/ModelInspector.*": "ModelDisplay ModelPartSelection ModelObjectSelection ThicknessLabel",
    "ReverseModeling/workbench/ModelLabelVisibility.* ReverseModeling/workbench/ThicknessLabel*": "ModelDisplay ThicknessLabel ThicknessLabelEditor",
    "ReverseModeling/workbench/ModelFocus.*": "ModelFocus",
    "ReverseModeling/workbench/PointCloudDisplayData.*": "PointCloudDisplay",
    "ReverseModeling/workbench/SelectionRectangle.*": "SelectionRectangle CloudEditCommands",
    "ReverseModeling/workbench/SectionTool.*": "SectionPlane ReferencePlaneCommands",
    "ReverseModeling/workbench/*Measurement*": "PointMeasurement MeasurementSnap ViewportPicking",
    "ReverseModeling/workbench/OccViewport*": "ViewportPicking ModelFocus ModelObjectSelection PointModelingUi",
    "ReverseModeling/workbench/OccPicking.* ReverseModeling/workbench/OccSelectionBand.*": "ViewportPicking SelectionRectangle",
    "ReverseModeling/workbench/OccModelPresentation.* ReverseModeling/workbench/OccPartMesh.*": "ViewportPicking ModelPresentation ModelDisplay",
    "ReverseModeling/workbench/PlateAdjustmentTool.*": "PlateThicknessCommands PlateContourCommands ThicknessLabelEditor",
    "ReverseModeling/workbench/PlateEdit*": "PlateEditing PlateEditingSamples",
    "ReverseModeling/workbench/EdgeTreatmentTool.*": "EdgeTreatment EdgeTreatmentCommands ModelObjectSelection",
}

# 同一命令入口可能服务多个功能，按改动行或生成的命令类名补充业务套件。
COMMAND_RULES = {
    r"obstacle(?!frompoints)|障碍物": "ObstacleReconstruction OtherModelRecognition TBarRecognition",
    r"reconstructlocal|localreconstruct": "LocalReconstruction",
    r"model\.reconstruct\b|platebuildoptions":
        "PlateRecognition TBarRecognition OtherModelRecognition ObstacleReconstruction",
    r"thickness|板厚": "PlateThickness PlateThicknessCommands ThicknessLabel",
    r"expandcontour|platecontour": "PlateContour PlateContourCommands",
    r"addholes?|plateholes?": "PlateHoles PlateHoleCommands",
    r"fillet|chamfer|edgetreatment": "EdgeTreatment EdgeTreatmentCommands",
    r"crossplate": "CrossPlate",
    r"endcap": "EndCapPlate",
    r"anglesteel|channelsteel|structuralsteel": "StructuralSteel",
    r"mirrorcomplete": "MirrorCompletion",
    r"generate(base|cover)plate": "PlateGeneration",
    r"buildbypoints|obstaclefrompoints|pointmodeling": "PointModeling PointModelingUi",
    r"editplate|toplate|repairholes|cropparts": "PlateEditing PlateEditingSamples",
    r"model\.(move|rotate)\b|modeltransform": "ModelTransform ProjectHistoryTest",
    r"model\.delete\b|deletemodel": "ModelDeleteCommands ProjectHistoryTest",
    r"model\.parametric\b": "Geometry ProjectHistoryTest CommandService",
    r"model\.deviation\b": "Geometry CloudCancellation",
    r"cloud\.(delete|crop|select|reset)": "CloudCommands CloudEditCommands",
    r"cloud\.import": "CloudImportCommands CloudTransactions",
    r"referenceplane|project\.section": "ReferencePlane SectionPlane ReferencePlaneCommands",
    r"export": "FileExchange ExportTransactions",
    r"undo|redo": "ProjectHistoryTest ProjectReplayPolicy",
}
