project(ReverseModeling VERSION 0.1.0 LANGUAGES C CXX)

rm_add_command_definitions(RmCommandDefinitions
    MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/commandDefinitions/modules.json"
    OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/execCommonds"
    DOCS "${CMAKE_CURRENT_SOURCE_DIR}/docs/commands"
    CODEGEN_TARGET rm_command_codegen)

# 桌面程序和逆向测试共用同一份逆向建模服务。
set(RM_SOURCES)
set(RM_HEARDERS)
include("${CMAKE_CURRENT_LIST_DIR}/ReverseModeling.cmake")

add_library(ReverseModelingServices STATIC ${RM_SOURCES} ${RM_HEARDERS})
rm_apply_compiler_options(ReverseModelingServices)
target_compile_definitions(ReverseModelingServices PRIVATE QT_MESSAGELOGCONTEXT)
target_include_directories(ReverseModelingServices PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(ReverseModelingServices PUBLIC
    RmCommandRuntime RmCommandDefinitions Qt6::Core
    Eigen3::Eigen pcl_common pcl_io Threads::Threads OpenSSL::Crypto Qhull::qhullcpp Qhull::qhull_r
    TKernel TKMath TKG2d TKG3d TKGeomBase TKBRep TKTopAlgo TKPrim TKMesh TKFillet TKOffset TKBO TKBool
    TKDESTEP TKXCAF TKLCAF TKCAF TKXSBase)
if(WIN32)
    target_link_libraries(ReverseModelingServices PRIVATE dbghelp)
endif()

# 主程序专用的入口、工作台源码和头文件。
set(RM_SOURCES)
set(RM_HEARDERS)
list(APPEND RM_SOURCES "${CMAKE_CURRENT_LIST_DIR}/main.cpp")
include("${CMAKE_CURRENT_LIST_DIR}/workbench/workbench.cmake")
if(WIN32)
    enable_language(RC)
    set(RM_APPLICATION_ICON "${CMAKE_CURRENT_LIST_DIR}/workbench/resources/app/ReverseModeler.ico")
    configure_file(workbench/resources/app/ReverseModeler.rc.in ReverseModeler.rc @ONLY)
    list(APPEND RM_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/ReverseModeler.rc")
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/ReverseModeler.rc"
        PROPERTIES OBJECT_DEPENDS "${RM_APPLICATION_ICON}")
endif()
add_executable(ReverseModeler WIN32 ${RM_SOURCES} ${RM_HEARDERS})
rm_apply_compiler_options(ReverseModeler)
target_compile_definitions(ReverseModeler PRIVATE RM_APP_VERSION="${CMAKE_PROJECT_VERSION}")
target_compile_definitions(ReverseModeler PRIVATE QT_MESSAGELOGCONTEXT)
if(MSVC)
    # Release 也保留可匹配崩溃转储的符号，仍使用优化代码。
    target_compile_options(ReverseModelingServices PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/Zi>")
    target_compile_options(ReverseModeler PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/Zi>")
    target_link_options(ReverseModeler PRIVATE /DEBUG /OPT:REF /OPT:ICF)
endif()
target_link_libraries(ReverseModeler PRIVATE ReverseModelingServices)

# 主程序专用的 Qt Widgets 和 OCCT 显示库。
target_link_libraries(ReverseModeler PRIVATE
    Qt6::Widgets TKService TKV3d TKOpenGl
    SARibbonBar::SARibbonBar ads::qtadvanceddocking-qt6)
set_target_properties(ReverseModeler PROPERTIES AUTOMOC ON AUTORCC ON)
set_target_properties(ReverseModeler PROPERTIES FOLDER "qtc_runnable")

install(TARGETS ReverseModeler RUNTIME DESTINATION bin)
if(WIN32)
    target_link_libraries(ReverseModeler PRIVATE shell32)
endif()
rm_deploy_runtime(ReverseModeler)

message(STATUS "Application: ReverseModeler (Qt desktop); C++20; dependencies provided by find_package")
