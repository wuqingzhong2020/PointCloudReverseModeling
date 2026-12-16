# 日志测试在独立子进程中验证异常退出，探针不作为 Qt Creator 运行入口。
set(reverse_source "${CMAKE_CURRENT_SOURCE_DIR}/../../ReverseModeling")
add_executable(ApplicationLogProbe application_log_probe.cpp
    "${reverse_source}/commands/ApplicationLog.cpp")
rm_apply_compiler_options(ApplicationLogProbe)
target_include_directories(ApplicationLogProbe PRIVATE "${reverse_source}")
target_compile_definitions(ApplicationLogProbe PRIVATE QT_MESSAGELOGCONTEXT)
target_link_libraries(ApplicationLogProbe PRIVATE Qt6::Core)
if(WIN32)
    target_link_libraries(ApplicationLogProbe PRIVATE dbghelp)
endif()

# 服务、几何和工作台测试共用一个程序，按 Google Test 用例注册到 CTest。
set(RM_SOURCES)
set(RM_HEARDERS)
include(ReverseModelingTests.cmake)
add_executable(ReverseModelingTests ${RM_SOURCES} ${RM_HEARDERS})
rm_apply_compiler_options(ReverseModelingTests)
add_dependencies(ReverseModelingTests ApplicationLogProbe)
target_link_libraries(ReverseModelingTests PRIVATE
    ReverseModelingServices GTest::gtest_main Qt6::Widgets ads::qtadvanceddocking-qt6
    TKService TKV3d TKOpenGl)
set_target_properties(ReverseModelingTests PROPERTIES FOLDER "qtc_runnable" AUTOMOC ON AUTORCC ON)
rm_deploy_runtime(ReverseModelingTests)

include(GoogleTest)
set(_rm_test_properties LABELS ReverseModelingTests TIMEOUT 120)
if(TARGET Qt6::QOffscreenIntegrationPlugin)
    # GTest 发现脚本会再次展开列表，两个环境变量分开传递。
    list(APPEND _rm_test_properties
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION
            "QT_QPA_PLATFORM_PLUGIN_PATH=set:$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>")
endif()
gtest_discover_tests(ReverseModelingTests DISCOVERY_MODE PRE_TEST
    PROPERTIES ${_rm_test_properties})
