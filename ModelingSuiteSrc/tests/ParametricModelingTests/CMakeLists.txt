# 参数化建模的独立测试程序，只依赖本产品及其公共命令库。
set(RM_SOURCES)
set(RM_HEARDERS)
include(ParametricModelingTests.cmake)
add_executable(ParametricModelingTests ${RM_SOURCES} ${RM_HEARDERS})
rm_apply_compiler_options(ParametricModelingTests)
target_link_libraries(ParametricModelingTests PRIVATE ParametricCommands GTest::gtest_main)
set_target_properties(ParametricModelingTests PROPERTIES FOLDER "qtc_runnable")
rm_deploy_runtime(ParametricModelingTests)

add_test(NAME ParametricModelingTests COMMAND ParametricModelingTests)
set_tests_properties(ParametricModelingTests PROPERTIES LABELS ParametricModelingTests TIMEOUT 60)
