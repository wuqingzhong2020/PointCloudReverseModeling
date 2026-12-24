/* 文件描述：逆向建模命令的工程详情。 */
#pragma once

#include <string>

namespace reverse
{
struct ProjectSnapshot;
std::string detectedWorkpieces(const ProjectSnapshot &project);
std::string commandDetails(const std::string &name, const ProjectSnapshot &project);
} // namespace reverse
