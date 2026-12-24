/* 文件描述：按类型和工件序号解析多件焊件的板件 ID，兼容原有单件命名。 */
#pragma once

#include <string_view>

namespace reverse
{
// 返回值包含末尾分隔符，如 hbeam-2-、tbar-1-、other-3-。
inline std::string_view workpiecePrefix(std::string_view id)
{
    if (!id.starts_with("hbeam-") && !id.starts_with("tbar-") && !id.starts_with("other-")) return {};
    const auto start = id.find('-') + 1;
    const auto end = id.find_first_not_of("0123456789", start);
    if (end == start || end == id.npos || id[end] != '-' || end + 1 == id.size()) return {};
    return id.substr(0, end + 1);
}

inline std::string_view hBeamPrefix(std::string_view id)
{
    return id.starts_with("hbeam-") ? workpiecePrefix(id) : std::string_view{};
}

inline std::string_view hBeamLocalId(std::string_view id)
{
    return id.substr(hBeamPrefix(id).size());
}

inline bool isOtherBaseId(std::string_view id)
{
    return id == "other-base" || (id.starts_with("other-") && id.ends_with("-base") && !workpiecePrefix(id).empty());
}

inline bool isBasePlateId(std::string_view id)
{
    return hBeamLocalId(id) == "web" || isOtherBaseId(id) || (id.starts_with("tbar-") && id.ends_with("-base"));
}
} // namespace reverse
