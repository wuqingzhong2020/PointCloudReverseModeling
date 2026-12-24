list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/service_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/project_history_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/project_operation_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/application_log_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/commandManager/command_manager_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/commandManager/command_service_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/model_display_tests.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/ModelInspector.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/model_editing_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/plate_recognition_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/scan_profile_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/observed_web_holes_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/cloud_editing_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/selection_rectangle_tests.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/SelectionRectangle.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/SelectionRectangle.h")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/viewport_picking_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/point_measurement_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/measurement_snap_tests.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/MeasurementSnap.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/MeasurementSnap.h")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/OccMeasurementPicking.h")
list(APPEND RM_SOURCES "${reverse_source}/workbench/PointMeasurement.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/PointMeasurement.h")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/OccPicking.h")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/OccPartMesh.h")
# 仅测试中立显示数据的分组与标注，不引入 Qt / AIS / Dock 依赖。
list(APPEND RM_SOURCES "${reverse_source}/workbench/ModelDisplayData.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/ModelDisplayData.h")
list(APPEND RM_SOURCES "${reverse_source}/workbench/ModelLabelVisibility.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/ModelFocus.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/ModelFocus.h")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/model_focus_tests.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/ModelLabelVisibility.h")
list(APPEND RM_SOURCES "${reverse_source}/workbench/PointCloudDisplayData.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/PointCloudDisplayData.h")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/file_exchange_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/parameter_settings_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/commandManager/startup_arguments_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/task_output_tests.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/OccPartMesh.cpp")

list(APPEND RM_SOURCES "${reverse_source}/workbench/ReferencePlanePicking.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/reference_plane_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/model_transform_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/edge_treatment_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/plate_hole_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/plate_thickness_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/plate_contour_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/thickness_label_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/thickness_label_editor_tests.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/ThicknessLabelEditor.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/ThicknessLabel.cpp")

list(APPEND RM_SOURCES ${CMAKE_CURRENT_LIST_DIR}/plate_generation_tests.cpp)
list(APPEND RM_SOURCES ${CMAKE_CURRENT_LIST_DIR}/structural_steel_tests.cpp)
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/cross_plate_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/mirror_completion_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/local_reconstruction_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/plate_editing_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/tbar_recognition_tests.cpp")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/other_model_recognition_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/obstacle_reconstruction_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/end_cap_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/point_modeling_tests.cpp")

# 所有控件测试按需初始化同一套 Qt 环境，停靠窗口和重建面板使用实际工作台资源。
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/TestApplication.cpp")
list(APPEND RM_HEARDERS "${CMAKE_CURRENT_LIST_DIR}/TestApplication.h")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/dock_workspace_tests.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/WorkbenchPanels.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/WorkbenchPanels.h")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/WorkbenchActions.h")
list(APPEND RM_SOURCES "${reverse_source}/workbench/resources/workbench.qrc")

# 障碍物向导使用实际 Qt 控件与服务验证选面、框选、预览及错误状态。
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/point_modeling_ui_tests.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/PointModelingTool.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/OccViewport.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/OccViewportTools.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/OccViewportInput.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/OccViewportNavigation.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/OccViewportState.h")
list(APPEND RM_SOURCES "${reverse_source}/workbench/OccModelPresentation.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/OccReferencePlanePresentation.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/OccMeasurementPresentation.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/OccTransformPreview.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/DockWorkspace.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/WorkbenchTheme.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/WorkbenchActions.cpp")
list(APPEND RM_SOURCES "${reverse_source}/workbench/ParameterSettingsDialog.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/ParameterSettingsDialog.h")
list(APPEND RM_SOURCES "${reverse_source}/workbench/WorkbenchActionHelp.cpp")

list(APPEND RM_SOURCES "${reverse_source}/workbench/EditorActionPolicy.cpp")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/EditorActionPolicy.h")
list(APPEND RM_HEARDERS "${reverse_source}/workbench/WorkbenchActionId.h")
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/editor_action_policy_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/model_presentation_tests.cpp")

list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/export_transaction_tests.cpp")
