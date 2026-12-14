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

#ifndef __COMMON__LUALOAD_H__
#define __COMMON__LUALOAD_H__

#include <nlohmann/json.hpp>
#include <filesystem>
#include <string_view>

namespace common {

/**
 * Executes the Lua script stored in \p file with access to the full Lua standard library
 * and returns the single table that the script returns, converted into JSON. See
 * #runLuaSource for the rules of the conversion. Error messages refer to the script by
 * its file name.
 *
 * \param file The path to the Lua script that should be executed
 * \return The table returned by the script, converted into a JSON array or object
 *
 * \throw std::runtime_error If the file cannot be read, the script fails to compile or
 *        run, or the returned value cannot be converted into JSON
 */
nlohmann::json runLuaScript(const std::filesystem::path& file);

/**
 * Executes the Lua \p source with access to the full Lua standard library and returns the
 * single table that the script returns, converted into JSON. In addition to the standard
 * library, the script has access to these functions in the `ctroll` table:
 *   - `ctroll.directories(path)` returns a sorted list of the names of all subfolders of
 *     `path`, or `nil` and an error message if `path` can't be read
 *   - `ctroll.files(path)` returns a sorted list of the names of all files in `path`, or
 *     `nil` and an error message if `path` can't be read
 *   - `ctroll.exists(path)` returns whether a file or folder exists at `path`
 * All paths and names are UTF-8 strings. Relative paths are resolved against the current
 * working directory of the application.
 *
 * The returned table is converted into JSON with these rules:
 *   - A table whose keys are exactly `1..n` becomes a JSON array
 *   - A table whose keys are all strings becomes a JSON object
 *   - An empty table becomes an empty JSON array
 *   - Strings, booleans, integers, and floating point numbers keep their type
 * Any other value, such as a function, or a table that mixes keys, causes an error.
 *
 * \param source The Lua source code that should be executed
 * \param chunkName The name for the script that is used in error messages
 * \return The table returned by the script, converted into a JSON array or object
 *
 * \throw std::runtime_error If the script fails to compile or run, or the returned value
 *        cannot be converted into JSON
 */
nlohmann::json runLuaSource(std::string_view source, std::string_view chunkName);

} // namespace common

#endif // __COMMON__LUALOAD_H__
