# 文件描述：
# 统一语言标准、工具链约束、输出目录和公共编译选项。
# 在 ModelingSuiteSrc/CMakeLists.txt 的 project() 之后引用，各产品、共享库与测试继承这些设置。
include_guard(DIRECTORY)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_FIND_USE_PACKAGE_REGISTRY OFF)
set(CMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY OFF)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    if(NOT MSVC_TOOLSET_VERSION EQUAL 143)
        message(FATAL_ERROR "The Windows build requires MSVC v143. Select Visual Studio 2022 / -T v143.")
    endif()
endif()
if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The Windows build requires x64. Select the x64 generator architecture.")
endif()

# 产物按实际编译器和 C++ 标准归档，构建中间文件仍保留在 CMAKE_BINARY_DIR。
if(MSVC)
    set(RM_COMPILER_TAG "vc${MSVC_TOOLSET_VERSION}")
else()
    string(REGEX MATCH "^[0-9]+" RM_COMPILER_MAJOR "${CMAKE_CXX_COMPILER_VERSION}")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set(RM_COMPILER_TAG "gcc${RM_COMPILER_MAJOR}")
    else()
        string(TOLOWER "${CMAKE_CXX_COMPILER_ID}" RM_COMPILER_NAME)
        set(RM_COMPILER_TAG "${RM_COMPILER_NAME}${RM_COMPILER_MAJOR}")
    endif()
endif()
# 完整工程和独立命令库共用仓库级构建工具及输出目录。
get_filename_component(RM_REPOSITORY_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
# 按工具链与配置共享输出，产品开关只决定构建哪些目标。
set(RM_OUTPUT_ROOT "${RM_REPOSITORY_ROOT}/output")
set(RM_OUTPUT_DIRECTORY "${RM_OUTPUT_ROOT}/${RM_COMPILER_TAG}-cpp${CMAKE_CXX_STANDARD}/$<LOWER_CASE:$<CONFIG>>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${RM_OUTPUT_DIRECTORY}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${RM_OUTPUT_DIRECTORY}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${RM_OUTPUT_DIRECTORY}")

include("${CMAKE_CURRENT_LIST_DIR}/CompilerOptions.cmake")

add_compile_definitions(EIGEN_MPL2_ONLY)
if(MSVC)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# 统一登记开发部署和发布清单。辅助程序随宿主一起部署，不增加独立的运行入口。
function(rm_deploy_runtime target)
    cmake_parse_arguments(PARSE_ARGV 1 DEPLOY "QT;OCCT" "" "HELPERS")
    if(DEPLOY_UNPARSED_ARGUMENTS OR DEPLOY_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "Invalid deployment options for ${target}")
    endif()
    if(DEPLOY_HELPERS)
        add_dependencies(${target} ${DEPLOY_HELPERS})
    endif()
    set_target_properties(${target} PROPERTIES
        RM_QT "${DEPLOY_QT}" RM_OCCT "${DEPLOY_OCCT}" RM_HELPERS "${DEPLOY_HELPERS}")
    set_property(GLOBAL APPEND PROPERTY RM_RUNTIME_TARGETS "${target}")
    set_property(GLOBAL APPEND PROPERTY RM_SUITE_TARGETS "${target}" ${DEPLOY_HELPERS})
    if(NOT WIN32)
        return()
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_BINARY_DIR}/envbuild/$<CONFIG>/deploy-${target}.cmake"
        COMMENT "Deploying ${target} runtime" VERBATIM)
endfunction()
