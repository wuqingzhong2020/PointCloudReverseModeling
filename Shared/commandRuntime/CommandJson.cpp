/* 文件描述：递归转换命令值与 JSON，保留有符号和无符号 64 位整数。 */
#include "commandRuntime/CommandJson.h"

namespace rm
{
rm::Value commandValue(const nlohmann::json &value)
{
    if (value.is_null())
    {
        return {};
    }
    if (value.is_boolean())
    {
        return value.get<bool>();
    }
    if (value.is_number_unsigned())
    {
        return value.get<std::uint64_t>();
    }
    if (value.is_number_integer())
    {
        return value.get<std::int64_t>();
    }
    if (value.is_number_float())
    {
        return value.get<double>();
    }
    if (value.is_string())
    {
        return value.get<std::string>();
    }
    if (value.is_array())
    {
        rm::Array result;
        for (const auto &item : value)
        {
            result.push_back(commandValue(item));
        }
        return result;
    }
    rm::Arguments result;
    for (auto it = value.begin(); it != value.end(); ++it)
    {
        result.emplace(it.key(), commandValue(it.value()));
    }
    return result;
}
nlohmann::json commandJson(const rm::Value &value)
{
    return nlohmann::json::parse(rm::formatValue(value));
}
} // namespace rm
