#pragma once

#include <filesystem>

struct lua_State;

namespace scripting::sandbox
{
void open_restricted(lua_State* state, const std::filesystem::path& script_folder,
                     const std::filesystem::path& modules_folder);
}
