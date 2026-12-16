# 文件描述：独立 C++20 命令输入与帮助库；沿用父工程输出目录。
cmake_minimum_required(VERSION 3.25)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RmCommandManager VERSION 1.0 LANGUAGES CXX)
    include("${CMAKE_CURRENT_LIST_DIR}/../cmake/common.cmake")
endif()
include(commandManager.cmake)
add_library(RmCommandManager STATIC ${RM_COMMAND_SOURCES} ${RM_COMMAND_HEADERS})
add_library(RmCommandManager::RmCommandManager ALIAS RmCommandManager)
target_compile_features(RmCommandManager PUBLIC cxx_std_20)
target_include_directories(RmCommandManager PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
rm_apply_compiler_options(RmCommandManager)
# 套件只交付运行文件。独立构建或显式安装 development 组件时仍可导出命令库。
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(_rm_dev_install EXCLUDE_FROM_ALL)
endif()
install(TARGETS RmCommandManager EXPORT RmCommandManagerTargets ARCHIVE DESTINATION lib COMPONENT development ${_rm_dev_install})
install(DIRECTORY include/ DESTINATION include COMPONENT development ${_rm_dev_install})
install(EXPORT RmCommandManagerTargets NAMESPACE RmCommandManager::
    DESTINATION lib/cmake/RmCommandManager COMPONENT development ${_rm_dev_install})
install(FILES RmCommandManagerConfig.cmake DESTINATION lib/cmake/RmCommandManager COMPONENT development ${_rm_dev_install})
