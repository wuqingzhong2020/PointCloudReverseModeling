# 文件描述：每个产品按自己的模块清单生成命令描述和帮助，共享生成器与定义校验。
include_guard(GLOBAL)

if(NOT RM_CODEGEN_PYTHON)
    if(EXISTS "${RM_REPOSITORY_ROOT}/build/codegen-python/Scripts/python.exe")
        set(RM_CODEGEN_PYTHON "${RM_REPOSITORY_ROOT}/build/codegen-python/Scripts/python.exe" CACHE FILEPATH "Python with Jinja2 (build tool only)")
    elseif(EXISTS "${RM_REPOSITORY_ROOT}/build/codegen-python/bin/python")
        set(RM_CODEGEN_PYTHON "${RM_REPOSITORY_ROOT}/build/codegen-python/bin/python" CACHE FILEPATH "Python with Jinja2 (build tool only)")
    else()
        find_program(RM_CODEGEN_PYTHON NAMES python3 python REQUIRED)
    endif()
endif()

# 生成清单中的 list(APPEND) 只在本次调用内生效，构建中间文件按目标隔离。
function(rm_add_command_definitions target)
    cmake_parse_arguments(PARSE_ARGV 1 CMD "" "MANIFEST;OUTPUT;DOCS;CODEGEN_TARGET" "")
    if(CMD_UNPARSED_ARGUMENTS OR NOT CMD_MANIFEST OR NOT CMD_OUTPUT OR NOT CMD_DOCS OR NOT CMD_CODEGEN_TARGET)
        message(FATAL_ERROR "${target} requires MANIFEST, OUTPUT, DOCS and CODEGEN_TARGET")
    endif()
    set(generator_root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../commandManager")
    get_filename_component(definitions_dir "${CMD_MANIFEST}" DIRECTORY)
    set(work "${CMAKE_CURRENT_BINARY_DIR}/${target}/generator")
    set(RM_COMMAND_OUTPUT "${CMD_OUTPUT}")
    set(RM_COMMAND_DOCS "${CMD_DOCS}")
    set(codegen "${RM_CODEGEN_PYTHON}" -B "${generator_root}/generator/rm_command_gen.py"
        --manifest "${CMD_MANIFEST}" --output "${CMD_OUTPUT}" --docs "${CMD_DOCS}" --work-dir "${work}")
    execute_process(COMMAND ${codegen} RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${target} generation failed. Check ${CMD_MANIFEST} and Jinja2 in RM_CODEGEN_PYTHON.")
    endif()

    file(GLOB_RECURSE definitions CONFIGURE_DEPENDS "${definitions_dir}/*.rmdef")
    file(GLOB templates CONFIGURE_DEPENDS "${generator_root}/templates/*.j2")
    file(GLOB scripts CONFIGURE_DEPENDS "${generator_root}/generator/*.py")
    set(inputs "${CMD_MANIFEST}" ${definitions} ${templates} ${scripts})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${inputs})

    set(RM_GENERATED_SOURCES "")
    set(RM_GENERATED_HEADERS "")
    set(RM_GENERATED_DOCS "")
    include("${work}/sources.cmake")
    set(stamp "${work}/$<CONFIG>/complete.stamp")
    add_custom_command(OUTPUT "${stamp}"
        COMMAND ${codegen}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${work}/$<CONFIG>"
        COMMAND "${CMAKE_COMMAND}" -E touch "${stamp}"
        DEPENDS ${inputs}
        BYPRODUCTS ${RM_GENERATED_SOURCES} ${RM_GENERATED_HEADERS} ${RM_GENERATED_DOCS}
        COMMENT "Generating ${target} descriptors and help" VERBATIM)
    add_custom_target(${CMD_CODEGEN_TARGET} DEPENDS "${stamp}")
    add_library(${target} STATIC ${RM_GENERATED_SOURCES} ${RM_GENERATED_HEADERS})
    rm_apply_compiler_options(${target})
    add_dependencies(${target} ${CMD_CODEGEN_TARGET})
    target_include_directories(${target} PUBLIC "${CMD_OUTPUT}")
    target_link_libraries(${target} PUBLIC RmCommandManager)
endfunction()
