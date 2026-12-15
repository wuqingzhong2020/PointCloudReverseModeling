/* 文件描述：命令值与 JSON 的双向转换接口。 */
#pragma once

#include <nlohmann/json.hpp>

#include "commandManager/CommandValue.h"

namespace rm
{
rm::Value commandValue(const nlohmann::json &value);
nlohmann::json commandJson(const rm::Value &value);
} // namespace rm
