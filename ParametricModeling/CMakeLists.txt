# 文件描述：参数化建模的命令定义和业务绑定，界面与进程入口由后续产品代码提供。
rm_add_command_definitions(PmCommandDefinitions
    MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/commandDefinitions/modules.json"
    OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/generated/commands"
    DOCS "${CMAKE_CURRENT_SOURCE_DIR}/docs/commands"
    CODEGEN_TARGET pm_command_codegen)

set(RM_SOURCES)
set(RM_HEARDERS)
include(commands/commands.cmake)
add_library(ParametricCommands STATIC ${RM_SOURCES} ${RM_HEARDERS})
rm_apply_compiler_options(ParametricCommands)
target_include_directories(ParametricCommands PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(ParametricCommands PUBLIC RmCommandRuntime PRIVATE PmCommandDefinitions)
