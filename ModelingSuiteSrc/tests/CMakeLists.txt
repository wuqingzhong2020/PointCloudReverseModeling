add_test(NAME CommandGeneratorUnitTests
    COMMAND "${RM_CODEGEN_PYTHON}" -B "${CMAKE_CURRENT_LIST_DIR}/commandManager/test_generator.py")

# 构建、部署及打包脚本使用临时目录和模拟命令，不操作正式 SDK 或运行目录。
add_test(NAME EnvBuildUnitTests
    COMMAND "${RM_CODEGEN_PYTHON}" -B -m unittest discover
        -s "${CMAKE_CURRENT_SOURCE_DIR}/python" -p "test_*.py")
set_tests_properties(EnvBuildUnitTests PROPERTIES
    WORKING_DIRECTORY "${RM_REPOSITORY_ROOT}" LABELS "build" TIMEOUT 60)
set_tests_properties(CommandGeneratorUnitTests PROPERTIES LABELS "build" TIMEOUT 60)

# 各产品独立注册自己的测试，可单独配置，不引入另一款产品的依赖。
if(TARGET ReverseModelingServices)
    add_subdirectory(ReverseModelingTests)
endif()
if(TARGET ParametricCommands)
    add_subdirectory(ParametricModelingTests)
endif()
