# 文件描述：生成按配置隔离的运行部署脚本、构建信息及自动/手动部署入口。
include_guard(GLOBAL)
get_property(runtime_targets GLOBAL PROPERTY RM_RUNTIME_TARGETS)
get_property(suite_targets GLOBAL PROPERTY RM_SUITE_TARGETS)
list(REMOVE_DUPLICATES suite_targets)
if(NOT WIN32)
    return()
endif()

set(RM_RUNTIME_RELEASE_DIRS "" CACHE STRING "Additional Release runtime DLL directories")
set(RM_RUNTIME_DEBUG_DIRS "" CACHE STRING "Additional Debug runtime DLL directories")
set(RM_OCCT_RESOURCE_DIR "${OpenCASCADE_RESOURCE_DIR}" CACHE PATH "OCCT runtime resources")
set(RM_BUILD_TAG "${RM_COMPILER_TAG}-cpp${CMAKE_CXX_STANDARD}")
set(RM_VERSION "${CMAKE_PROJECT_VERSION}")
set(RM_INFO_DIR "${CMAKE_BINARY_DIR}/envbuild")
get_filename_component(_rm_python_prefix "${cpython_DIR}/../.." ABSOLUTE)
set(RM_PYTHON_HOME "${_rm_python_prefix}/tools/python3" CACHE PATH "Matching CPython standard library and native extensions")
if(NOT EXISTS "${RM_PYTHON_HOME}/Lib/encodings/__init__.py")
    message(FATAL_ERROR "CPython standard library not found in RM_PYTHON_HOME")
endif()
file(MAKE_DIRECTORY "${RM_INFO_DIR}")

# 使用实际导入目标的目录及用户指定前缀，不从全局 PATH 选择其他 SDK。
set(RM_DLL_DIRS)
if(TARGET Qt6::Core)
    list(APPEND RM_DLL_DIRS "$<TARGET_FILE_DIR:Qt6::Core>")
endif()
# find_package 在根目录 include 中执行，其导入目标也属于根目录。
get_property(_rm_imported DIRECTORY "${CMAKE_SOURCE_DIR}" PROPERTY IMPORTED_TARGETS)
foreach(_rm_target IN LISTS _rm_imported)
    get_target_property(_rm_type "${_rm_target}" TYPE)
    if(_rm_type STREQUAL "SHARED_LIBRARY" OR _rm_type STREQUAL "MODULE_LIBRARY")
        list(APPEND RM_DLL_DIRS "$<TARGET_FILE_DIR:${_rm_target}>")
    endif()
endforeach()
foreach(_rm_prefix IN LISTS CMAKE_PREFIX_PATH)
    file(TO_CMAKE_PATH "${_rm_prefix}" _rm_prefix)
    list(APPEND RM_DLL_DIRS
        "$<IF:$<CONFIG:Debug>,${_rm_prefix}/debug/bin,${_rm_prefix}/bin>")
endforeach()
list(APPEND RM_DLL_DIRS
    "$<IF:$<CONFIG:Debug>,${RM_RUNTIME_DEBUG_DIRS},${RM_RUNTIME_RELEASE_DIRS}>")
list(REMOVE_DUPLICATES RM_DLL_DIRS)

set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
set(CMAKE_INSTALL_DEBUG_LIBRARIES TRUE)
include(InstallRequiredSystemLibraries)
set(RM_CRT_DLLS "")
foreach(_rm_crt IN LISTS CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
    get_filename_component(_rm_crt_name "${_rm_crt}" NAME)
    if(_rm_crt MATCHES "/Debug_NonRedist/" OR _rm_crt_name MATCHES "d\\.dll$")
        list(APPEND RM_CRT_DLLS "$<$<CONFIG:Debug>:${_rm_crt}>")
    else()
        list(APPEND RM_CRT_DLLS "$<$<NOT:$<CONFIG:Debug>>:${_rm_crt}>")
    endif()
endforeach()

# 开发时单个目标可独立部署，安装时一次扫描所有已登记的 EXE，共享 DLL 和插件。
function(rm_generate_deployment RM_DEPLOY_TARGET)
    set(RM_EXECUTABLES)
    set(RM_DEPLOY_QT FALSE)
    set(RM_DEPLOY_OCCT FALSE)
    set(RM_OFFSCREEN_PLUGIN "")
    set(qt_targets)
    foreach(target IN LISTS ARGN)
        list(APPEND RM_EXECUTABLES "$<TARGET_FILE:${target}>")
        get_target_property(use_qt "${target}" RM_QT)
        get_target_property(use_occt "${target}" RM_OCCT)
        if(use_qt)
            list(APPEND qt_targets "${target}")
        endif()
        if(use_occt)
            set(RM_DEPLOY_OCCT TRUE)
        endif()
    endforeach()

    if(qt_targets)
        set(RM_DEPLOY_QT TRUE)
        list(POP_FRONT qt_targets first_qt)
        set(additional "")
        foreach(target IN LISTS qt_targets)
            string(APPEND additional " \"\${RM_STAGE}/scan/$<TARGET_FILE_NAME:${target}>\"")
        endforeach()
        if(TARGET Qt6::QOffscreenIntegrationPlugin)
            set(RM_OFFSCREEN_PLUGIN "$<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin>")
        endif()
        # 所有 Qt 程序交给同一次 windeployqt，避免重复部署或遗漏另一程序所用的插件。
        qt6_generate_deploy_script(TARGET ${first_qt} OUTPUT_SCRIPT RM_QT_DEPLOY_SCRIPT
            CONTENT "
set(QT_DEPLOY_PREFIX \"\${RM_STAGE}\")
set(QT_DEPLOY_BIN_DIR .)
qt_deploy_runtime_dependencies(
    EXECUTABLE \"\${RM_STAGE}/scan/$<TARGET_FILE_NAME:${first_qt}>\"
    ADDITIONAL_EXECUTABLES ${additional}
    BIN_DIR . LIB_DIR . PLUGINS_DIR .
    GENERATE_QT_CONF NO_TRANSLATIONS NO_COMPILER_RUNTIME
    DEPLOY_TOOL_OPTIONS --$<LOWER_CASE:$<CONFIG>>
        --qtpaths \"$<TARGET_FILE:Qt6::qtpaths>\")
")
    endif()
    configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/DeployRuntime.cmake.in"
        "${RM_INFO_DIR}/${RM_DEPLOY_TARGET}.in" @ONLY)
    file(GENERATE OUTPUT "${RM_INFO_DIR}/$<CONFIG>/deploy-${RM_DEPLOY_TARGET}.cmake"
        INPUT "${RM_INFO_DIR}/${RM_DEPLOY_TARGET}.in")
endfunction()

set(RM_RUNTIME_EXES)
foreach(target IN LISTS runtime_targets)
    get_target_property(helpers "${target}" RM_HELPERS)
    rm_generate_deployment("${target}" "${target}" ${helpers})
    list(APPEND RM_RUNTIME_EXES "$<TARGET_FILE:${target}>")
endforeach()
rm_generate_deployment(ModelingSuite ${suite_targets})

find_package(Git QUIET)
set(RM_GIT_COMMIT unknown)
set(RM_GIT_DIRTY false)
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
        WORKING_DIRECTORY "${RM_REPOSITORY_ROOT}" OUTPUT_VARIABLE RM_GIT_COMMIT
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    execute_process(COMMAND "${GIT_EXECUTABLE}" status --porcelain
        WORKING_DIRECTORY "${RM_REPOSITORY_ROOT}" OUTPUT_VARIABLE _rm_status ERROR_QUIET)
    if(_rm_status)
        set(RM_GIT_DIRTY true)
    endif()
endif()
if(NOT RM_GIT_COMMIT)
    set(RM_GIT_COMMIT unknown)
endif()

# 默认构建检查所有目标。手动补部署只处理已编译的程序，不触发编译。
configure_file("${CMAKE_CURRENT_LIST_DIR}/PrepareRuntime.cmake.in"
    "${RM_INFO_DIR}/prepare.in" @ONLY)
set(_prepare_script "${RM_INFO_DIR}/$<CONFIG>/prepare.cmake")
file(GENERATE OUTPUT "${_prepare_script}" INPUT "${RM_INFO_DIR}/prepare.in")
add_custom_target(runtime_ready ALL
    COMMAND "${CMAKE_COMMAND}" -P "${_prepare_script}"
    DEPENDS ${runtime_targets} VERBATIM)
add_custom_target(prepare_runtime
    COMMAND "${CMAKE_COMMAND}" -DRM_FORCE=TRUE -P "${_prepare_script}" VERBATIM)
set_target_properties(runtime_ready prepare_runtime PROPERTIES FOLDER "deployment")

set(_default_exe "")
if(RM_DEFAULT_APP)
    set(_default_exe "$<TARGET_FILE:${RM_DEFAULT_APP}>")
endif()
set(_exe_json)
foreach(target IN LISTS suite_targets)
    list(APPEND _exe_json "\"$<TARGET_FILE:${target}>\"")
endforeach()
list(JOIN _exe_json ", " _exe_json)
set(_rm_prefix_json "")
foreach(_rm_prefix IN LISTS CMAKE_PREFIX_PATH)
    file(TO_CMAKE_PATH "${_rm_prefix}" _rm_prefix)
    if(_rm_prefix_json)
        string(APPEND _rm_prefix_json ", ")
    endif()
    string(APPEND _rm_prefix_json "\"${_rm_prefix}\"")
endforeach()
file(GENERATE OUTPUT "${RM_INFO_DIR}/$<CONFIG>/build-info.json" CONTENT
"{
  \"schema\": 2,
  \"source\": \"${CMAKE_SOURCE_DIR}\",
  \"build\": \"${CMAKE_BINARY_DIR}\",
  \"configuration\": \"$<CONFIG>\",
  \"executable\": \"${_default_exe}\",
  \"executables\": [${_exe_json}],
  \"version\": \"${RM_VERSION}\",
  \"tag\": \"${RM_BUILD_TAG}\",
  \"commit\": \"${RM_GIT_COMMIT}\",
  \"dirty\": ${RM_GIT_DIRTY},
  \"prefixes\": [${_rm_prefix_json}],
  \"deploy_script\": \"${_prepare_script}\"
}
")
