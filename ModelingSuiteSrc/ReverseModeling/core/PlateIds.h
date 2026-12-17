/* 文件描述：按工件前缀解析多件 H 型钢的板件 ID，兼容原有单件命名。 */
#pragma once

#include <string_view>

namespace reverse
{
// 返回值包含末尾分隔符。单件 H 型钢和其他类型保留原 ID。
inline std::string_view hBeamPrefix(std::string_view id)
{
    constexpr std::string_view prefix = "hbeam-";
    if (!id.starts_with(prefix)) return {};
    const auto end = id.find_first_not_of("0123456789", prefix.size());
    if (end == prefix.size() || end == id.npos || id[end] != '-' || end + 1 == id.size()) return {};
    return id.substr(0, end + 1);
}

inline std::string_view hBeamLocalId(std::string_view id)
{
    return id.substr(hBeamPrefix(id).size());
}

inline bool isBasePlateId(std::string_view id)
{
    return hBeamLocalId(id) == "web" || id == "other-base" || (id.starts_with("tbar-") && id.ends_with("-base"));
}
} // namespace reverse
