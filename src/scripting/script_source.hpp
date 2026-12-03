#pragma once

#include <cstddef>
#include <string_view>

namespace scripting::sandbox::detail
{
inline constexpr std::size_t max_script_bytes = 8u << 20;

[[nodiscard]] inline std::string_view lua_text_chunk(std::string_view source) noexcept
{
    if (source.starts_with("\xEF\xBB\xBF"))
        source.remove_prefix(3);
    if (source.starts_with('#'))
    {
        const auto newline = source.find('\n');
        if (newline == std::string_view::npos)
            return {};
        source.remove_prefix(newline);
    }
    return source;
}
}
