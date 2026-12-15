# 文件描述：供两个产品链接的脚本运行时，命令定义和业务回调由宿主注册。
set(RM_SOURCES)
set(RM_HEARDERS)
include(commandRuntime/commandRuntime.cmake)
add_library(RmCommandRuntime STATIC ${RM_SOURCES} ${RM_HEARDERS})
rm_apply_compiler_options(RmCommandRuntime)
target_include_directories(RmCommandRuntime PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(RmCommandRuntime
    PUBLIC RmCommandManager nlohmann_json::nlohmann_json
    PRIVATE CPython::Python pybind11::headers Threads::Threads)
if(MSVC)
    # 保留从主程序移出的命令执行栈的源码位置。
    target_compile_options(RmCommandRuntime PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/Zi>")
endif()
