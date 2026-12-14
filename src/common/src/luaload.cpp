/*****************************************************************************************
 *                                                                                       *
 * Copyright (c) 2016-2026                                                               *
 * Alexander Bock                                                                        *
 *                                                                                       *
 * All rights reserved.                                                                  *
 *                                                                                       *
 * Redistribution and use in source and binary forms, with or without modification, are  *
 * permitted provided that the following conditions are met:                             *
 *                                                                                       *
 * 1. Redistributions of source code must retain the above copyright notice, this list   *
 *    of conditions and the following disclaimer.                                        *
 *                                                                                       *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this     *
 *    list of conditions and the following disclaimer in the documentation and/or other  *
 *    materials provided with the distribution.                                          *
 *                                                                                       *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be  *
 *    used to endorse or promote products derived from this software without specific    *
 *    prior written permission.                                                          *
 *                                                                                       *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY   *
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES  *
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT   *
 * SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,        *
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED  *
 * TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR    *
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN      *
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN    *
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH   *
 * DAMAGE.                                                                               *
 *                                                                                       *
 ****************************************************************************************/

#include "luaload.h"

#include <lua.hpp>
#include <algorithm>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

// Lua is compiled as C and reports errors with longjmp, which would skip the destructors
// of any C++ object that is alive at that point. Therefore, the conversion functions in
// this file only use those parts of the Lua API that never raise a Lua error (raw table
// access, type queries, and reading strings that already are strings), and all code that
// can raise an error is run in protected mode through lua_pcall

namespace {
    struct LuaStateDeleter {
        void operator()(lua_State* state) const noexcept {
            lua_close(state);
        }
    };
    using LuaState = std::unique_ptr<lua_State, LuaStateDeleter>;

    std::string location(const std::string& path) {
        return path.empty() ? "Returned value" : path;
    }

    std::string childPath(const std::string& path, std::string_view key) {
        return path.empty() ? std::string(key) : std::format("{}.{}", path, key);
    }

    std::string childPath(const std::string& path, lua_Integer index) {
        return std::format("{}[{}]", path, index);
    }

    nlohmann::json toJson(lua_State* state, int index, const std::string& path);

    // Tables are converted recursively, which assumes that no table contains itself
    nlohmann::json tableToJson(lua_State* state, int index, const std::string& path) {
        //
        // First pass: Find out whether the table is a list or a dictionary
        //
        std::size_t nKeys = 0;
        std::size_t nStringKeys = 0;
        std::size_t nIntegerKeys = 0;
        lua_Integer maxIntegerKey = 0;
        lua_pushnil(state);
        while (lua_next(state, index) != 0) {
            // The key is at -2 and the value is at -1
            nKeys++;
            if (lua_type(state, -2) == LUA_TSTRING) {
                nStringKeys++;
            }
            else if (lua_isinteger(state, -2)) {
                const lua_Integer key = lua_tointeger(state, -2);
                if (key >= 1) {
                    nIntegerKeys++;
                    maxIntegerKey = std::max(maxIntegerKey, key);
                }
            }
            lua_pop(state, 1);
        }

        if (nKeys == 0) {
            // We can't distinguish between an empty list and an empty dictionary, but all
            // of the collections in the configuration files are lists
            return nlohmann::json::array();
        }

        if (nIntegerKeys == nKeys) {
            // Since the keys are unique, `n` integer keys with a largest key of `n` have
            // to be the keys `1..n`, otherwise the list has holes
            if (static_cast<std::size_t>(maxIntegerKey) != nKeys) {
                throw std::runtime_error(std::format(
                    "{}: The list has holes. A list must use all of the indices 1 to {} "
                    "but only {} of them are used",
                    location(path), maxIntegerKey, nKeys
                ));
            }

            nlohmann::json res = nlohmann::json::array();
            for (lua_Integer i = 1; i <= maxIntegerKey; i++) {
                lua_rawgeti(state, index, i);
                res.push_back(toJson(state, lua_gettop(state), childPath(path, i)));
                lua_pop(state, 1);
            }
            return res;
        }

        if (nStringKeys == nKeys) {
            nlohmann::json res = nlohmann::json::object();
            lua_pushnil(state);
            while (lua_next(state, index) != 0) {
                // The key is known to be a string, so lua_tolstring will not convert the
                // key in place, which would otherwise confuse lua_next
                std::size_t length = 0;
                const char* k = lua_tolstring(state, -2, &length);
                const std::string key = std::string(k, length);
                res[key] = toJson(state, lua_gettop(state), childPath(path, key));
                lua_pop(state, 1);
            }
            return res;
        }

        throw std::runtime_error(std::format(
            "{}: A table must either be a list (using the keys 1 to n) or only use "
            "names as keys, but not a mix of both", location(path)
        ));
    }

    nlohmann::json toJson(lua_State* state, int index, const std::string& path) {
        const int type = lua_type(state, index);
        switch (type) {
            case LUA_TBOOLEAN:
                return lua_toboolean(state, index) != 0;
            case LUA_TNUMBER:
                if (lua_isinteger(state, index)) {
                    return static_cast<std::int64_t>(lua_tointeger(state, index));
                }
                else {
                    return static_cast<double>(lua_tonumber(state, index));
                }
            case LUA_TSTRING:
            {
                std::size_t length = 0;
                const char* str = lua_tolstring(state, index, &length);
                return std::string(str, length);
            }
            case LUA_TTABLE:
                return tableToJson(state, index, path);
            default:
                throw std::runtime_error(std::format(
                    "{}: Values of type '{}' are not supported",
                    location(path), lua_typename(state, type)
                ));
        }
    }

    /// Returns the error object at the top of the stack as a string
    std::string errorMessage(lua_State* state) {
        if (lua_type(state, -1) == LUA_TSTRING) {
            return lua_tostring(state, -1);
        }
        else {
            return std::format(
                "(error object is a {} value)",
                lua_typename(state, lua_type(state, -1))
            );
        }
    }

    //
    // Functions in the `ctroll` table that are available to the scripts. Lua's standard
    // library can't list the contents of a folder, and the `io.popen` workaround is not
    // available in all Lua builds and would flash a console window. Paths and names are
    // exchanged as UTF-8 strings. As these functions are called from Lua, no exception
    // must escape them
    //

    /// Converts a UTF-8 encoded path that was passed from a script into a path
    std::filesystem::path pathFromLua(const char* str, std::size_t length) {
        return std::filesystem::path(
            std::u8string(reinterpret_cast<const char8_t*>(str), length)
        );
    }

    enum class EntryType { Directory, File };

    /// Returns a sorted list of the names of all entries of the requested \p type in the
    /// folder that is passed as the first argument, or `nil` and an error message
    int listEntries(lua_State* state, EntryType type) {
        // Check the argument before any C++ object exists, as this can raise a Lua error
        std::size_t length = 0;
        const char* str = luaL_checklstring(state, 1, &length);

        std::vector<std::string> names;
        std::string error;
        try {
            const std::filesystem::path folder = pathFromLua(str, length);
            for (const auto& entry : std::filesystem::directory_iterator(folder)) {
                const bool matches = (type == EntryType::Directory) ?
                    entry.is_directory() :
                    entry.is_regular_file();
                if (matches) {
                    const std::u8string name = entry.path().filename().u8string();
                    names.emplace_back(
                        reinterpret_cast<const char*>(name.data()),
                        name.size()
                    );
                }
            }
            std::sort(names.begin(), names.end());
        }
        catch (const std::exception& e) {
            error = e.what();
        }

        if (!error.empty()) {
            lua_pushnil(state);
            lua_pushlstring(state, error.data(), error.size());
            return 2;
        }

        lua_createtable(state, static_cast<int>(names.size()), 0);
        for (std::size_t i = 0; i < names.size(); i++) {
            lua_pushlstring(state, names[i].data(), names[i].size());
            lua_rawseti(state, -2, static_cast<lua_Integer>(i + 1));
        }
        return 1;
    }

    /// `ctroll.directories(path)`: The names of all subfolders of `path`
    int luaDirectories(lua_State* state) {
        return listEntries(state, EntryType::Directory);
    }

    /// `ctroll.files(path)`: The names of all files in `path`
    int luaFiles(lua_State* state) {
        return listEntries(state, EntryType::File);
    }

    /// `ctroll.exists(path)`: Whether a file or folder exists at `path`
    int luaExists(lua_State* state) {
        std::size_t length = 0;
        const char* str = luaL_checklstring(state, 1, &length);

        bool exists = false;
        try {
            std::error_code ec;
            exists = std::filesystem::exists(pathFromLua(str, length), ec);
        }
        catch (const std::exception&) {
            // The path is not valid UTF-8, so it can't exist either
        }

        lua_pushboolean(state, exists ? 1 : 0);
        return 1;
    }

    /// Opens the standard libraries and adds the `ctroll` table. This function is called
    /// in protected mode as both can raise an error if Lua runs out of memory
    int openLibraries(lua_State* state) {
        luaL_openlibs(state);

        constexpr luaL_Reg Functions[] = {
            { "directories", luaDirectories },
            { "files", luaFiles },
            { "exists", luaExists },
            { nullptr, nullptr }
        };
        luaL_newlib(state, Functions);
        lua_setglobal(state, "ctroll");

        return 0;
    }
} // namespace

namespace common {

nlohmann::json runLuaSource(std::string_view source, std::string_view chunkName) {
    const LuaState luaState = LuaState(luaL_newstate());
    if (!luaState) {
        throw std::runtime_error("Could not create the Lua state");
    }
    lua_State* state = luaState.get();

    lua_pushcfunction(state, openLibraries);
    if (lua_pcall(state, 0, 0, 0) != LUA_OK) {
        throw std::runtime_error(std::format(
            "Could not open the Lua libraries: {}", errorMessage(state)
        ));
    }

    // The '@' prefix tells Lua that the chunk name is a file name, which then shows up as
    // `file:line:` in the error messages. The "t" mode rejects precompiled binary chunks
    const std::string name = std::format("@{}", chunkName);
    const int loadResult = luaL_loadbufferx(
        state,
        source.data(),
        source.size(),
        name.c_str(),
        "t"
    );
    if (loadResult != LUA_OK) {
        throw std::runtime_error(errorMessage(state));
    }

    if (lua_pcall(state, 0, LUA_MULTRET, 0) != LUA_OK) {
        throw std::runtime_error(errorMessage(state));
    }

    const int nResults = lua_gettop(state);
    if (nResults == 0) {
        throw std::runtime_error(
            "The script did not return anything. It has to return a table"
        );
    }
    if (nResults > 1) {
        throw std::runtime_error(std::format(
            "The script returned {} values, but it has to return exactly one table",
            nResults
        ));
    }
    if (lua_type(state, 1) != LUA_TTABLE) {
        throw std::runtime_error(std::format(
            "The script returned a value of type '{}', but it has to return a table",
            lua_typename(state, lua_type(state, 1))
        ));
    }

    return toJson(state, 1, "");
}

nlohmann::json runLuaScript(const std::filesystem::path& file) {
    std::ifstream f = std::ifstream(file, std::ios::binary);
    if (!f) {
        throw std::runtime_error("Could not open the file");
    }
    std::string source = std::string(
        std::istreambuf_iterator<char>(f),
        std::istreambuf_iterator<char>()
    );

    // Many editors on Windows start UTF-8 files with a byte order mark, which Lua would
    // otherwise report as a syntax error
    constexpr std::string_view ByteOrderMark = "\xEF\xBB\xBF";
    if (source.starts_with(ByteOrderMark)) {
        source.erase(0, ByteOrderMark.size());
    }

    // The chunk name is only used in error messages. Lua shortens long chunk names to
    // about 60 characters, which would cut off most paths, so we only use the file name.
    // The UTF-8 representation works for all file names, unlike the narrow one
    const std::u8string chunkName = file.filename().u8string();
    return runLuaSource(
        source,
        std::string_view(
            reinterpret_cast<const char*>(chunkName.data()), chunkName.size()
        )
    );
}

} // namespace common
