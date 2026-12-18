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

#include "catch2/catch_test_macros.hpp"
#include "catch2/matchers/catch_matchers_string.hpp"

#include "jsonvalidation.h"
#include "luaload.h"
#include "program.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <string>
#include <string_view>

namespace {
    using Catch::Matchers::ContainsSubstring;
    namespace fs = std::filesystem;

    /// A directory that is created for a single test and removed afterwards
    struct TemporaryDirectory {
        TemporaryDirectory() {
            path = fs::temp_directory_path() / std::format(
                "ctroll-test-{}", std::random_device()()
            );
            fs::remove_all(path);
            fs::create_directories(path);
        }

        ~TemporaryDirectory() {
            std::error_code ec;
            fs::remove_all(path, ec);
        }

        fs::path write(const fs::path& file, std::string_view content) const {
            const fs::path p = path / file;
            fs::create_directories(p.parent_path());
            std::ofstream f = std::ofstream(p, std::ios::binary);
            f << content;
            return p;
        }

        fs::path path;
    };

    nlohmann::json_schema::json_validator programValidator() {
        return validation::loadValidator(":/schema/config/program.schema.json");
    }

    constexpr std::string_view CalibratorJson = R"(
{
  "name": "Calibrator",
  "executable": "A:/Calibrator/calibrator.exe",
  "workingDirectory": "A:/Calibrator",
  "tags": [ "test" ],
  "delay": 250,
  "configurations": [
    {
      "name": "Default",
      "parameters": ""
    },
    {
      "name": "Fancy",
      "parameters": "-foo bar",
      "description": "A more fancy configuration"
    }
  ],
  "clusters": [
    { "name": "Local" },
    { "name": "Local+Office" },
    { "name": "Local+Home", "parameters": "--bar baz" }
  ],
  "favorites": [
    { "cluster": "Local", "configuration": "Fancy" }
  ]
}
)";

    constexpr std::string_view CalibratorLua = R"(
return {
  name = "Calibrator",
  executable = "A:/Calibrator/calibrator.exe",
  workingDirectory = "A:/Calibrator",
  tags = { "test" },
  delay = 250,
  configurations = {
    {
      name = "Default",
      parameters = ""
    },
    {
      name = "Fancy",
      parameters = "-foo bar",
      description = "A more fancy configuration"
    }
  },
  clusters = {
    { name = "Local" },
    { name = "Local+Office" },
    { name = "Local+Home", parameters = "--bar baz" }
  },
  favorites = {
    { cluster = "Local", configuration = "Fancy" }
  }
}
)";
} // namespace

TEST_CASE("Lua: Value conversion", "[Lua]") {
    const nlohmann::json res = common::runLuaSource(R"(
return {
  str = "foo",
  int = 42,
  negative = -3,
  float = 1.5,
  yes = true,
  no = false,
  list = { "a", "b", "c" },
  empty = {},
  nested = { inner = { 1, 2, { deep = "x" } } }
}
)", "test");

    const nlohmann::json expected = R"(
{
  "str": "foo",
  "int": 42,
  "negative": -3,
  "float": 1.5,
  "yes": true,
  "no": false,
  "list": [ "a", "b", "c" ],
  "empty": [],
  "nested": { "inner": [ 1, 2, { "deep": "x" } ] }
}
)"_json;
    CHECK(res == expected);
    CHECK(res["int"].is_number_integer());
    CHECK(res["float"].is_number_float());
}

TEST_CASE("Lua: Returned list", "[Lua]") {
    const nlohmann::json res = common::runLuaSource(
        "return { { name = 'a' }, { name = 'b' } }", "test"
    );
    REQUIRE(res.is_array());
    REQUIRE(res.size() == 2);
    CHECK(res[0]["name"] == "a");
    CHECK(res[1]["name"] == "b");
}

TEST_CASE("Lua: Standard library is available", "[Lua]") {
    const nlohmann::json res = common::runLuaSource(R"(
local list = {}
for i = 1, 3 do
  table.insert(list, string.format("%s-%d", string.upper("x"), i))
end
return {
  list = list,
  floor = math.floor(2.7),
  hasOs = os ~= nil and os.getenv ~= nil,
  hasIo = io ~= nil and io.open ~= nil
}
)", "test");

    CHECK(res["list"] == nlohmann::json({ "X-1", "X-2", "X-3" }));
    CHECK(res["floor"] == 2);
    CHECK(res["hasOs"] == true);
    CHECK(res["hasIo"] == true);
}

TEST_CASE("Lua: Errors", "[Lua]") {
    SECTION("Syntax error") {
        CHECK_THROWS_WITH(
            common::runLuaSource("return {", "broken.lua"),
            ContainsSubstring("broken.lua:1:")
        );
    }

    SECTION("Runtime error") {
        CHECK_THROWS_WITH(
            common::runLuaSource("\nerror('custom failure')", "failing.lua"),
            ContainsSubstring("failing.lua:2: custom failure")
        );
    }

    SECTION("Non-string error object") {
        CHECK_THROWS_WITH(
            common::runLuaSource("error({})", "test"),
            ContainsSubstring("error object is a table value")
        );
    }

    SECTION("No return value") {
        CHECK_THROWS_WITH(
            common::runLuaSource("local a = 1", "test"),
            ContainsSubstring("did not return anything")
        );
    }

    SECTION("Multiple return values") {
        CHECK_THROWS_WITH(
            common::runLuaSource("return {}, {}", "test"),
            ContainsSubstring("returned 2 values")
        );
    }

    SECTION("Returning a non-table") {
        CHECK_THROWS_WITH(
            common::runLuaSource("return 'foo'", "test"),
            ContainsSubstring("type 'string'")
        );
    }

    SECTION("Unsupported value type") {
        CHECK_THROWS_WITH(
            common::runLuaSource("return { list = { { f = print } } }", "test"),
            ContainsSubstring("list[1].f: Values of type 'function'")
        );
    }

    SECTION("Mixed keys") {
        CHECK_THROWS_WITH(
            common::runLuaSource("return { 1, 2, key = 'value' }", "test"),
            ContainsSubstring("not a mix of both")
        );
    }

    SECTION("List with holes") {
        CHECK_THROWS_WITH(
            common::runLuaSource("return { [1] = 'a', [3] = 'c' }", "test"),
            ContainsSubstring("The list has holes")
        );
    }

    SECTION("Precompiled chunks are rejected") {
        // Binary chunks start with the escape character followed by "Lua"
        CHECK_THROWS_WITH(
            common::runLuaSource("\x1bLua", "test"),
            ContainsSubstring("binary chunk")
        );
    }
}

TEST_CASE("Lua: ctroll functions", "[Lua]") {
    TemporaryDirectory dir;
    fs::create_directories(dir.path / "b-folder");
    fs::create_directories(dir.path / "a-folder");
    fs::create_directories(dir.path / u8"Öl-folder");
    dir.write("file.txt", "");
    dir.write("a-folder/nested.txt", "");

    // Pass the path in a long string, which doesn't interpret backslashes
    const std::u8string root = dir.path.generic_u8string();
    const std::string source = std::format(R"(
local root = [[{}]]
local missing, err = ctroll.directories(root .. "/missing")
return {{
  directories = ctroll.directories(root),
  files = ctroll.files(root),
  nestedFiles = ctroll.files(root .. "/a-folder"),
  missingIsNil = missing == nil,
  hasError = type(err) == "string",
  existsFile = ctroll.exists(root .. "/file.txt"),
  existsFolder = ctroll.exists(root .. "/a-folder"),
  existsMissing = ctroll.exists(root .. "/missing")
}}
)", std::string(reinterpret_cast<const char*>(root.data()), root.size()));

    const nlohmann::json res = common::runLuaSource(source, "test");
    // Names are returned as UTF-8 and sorted by their bytes
    const nlohmann::json directories = { "a-folder", "b-folder", "\xC3\x96l-folder" };
    CHECK(res["directories"] == directories);
    CHECK(res["files"] == nlohmann::json({ "file.txt" }));
    CHECK(res["nestedFiles"] == nlohmann::json({ "nested.txt" }));
    CHECK(res["missingIsNil"] == true);
    CHECK(res["hasError"] == true);
    CHECK(res["existsFile"] == true);
    CHECK(res["existsFolder"] == true);
    CHECK(res["existsMissing"] == false);
}

TEST_CASE("Lua: ctroll functions check their arguments", "[Lua]") {
    CHECK_THROWS_WITH(
        common::runLuaSource("return ctroll.directories()", "test"),
        ContainsSubstring("bad argument #1 to 'directories'")
    );
}

TEST_CASE("Lua: Script file", "[Lua]") {
    TemporaryDirectory dir;

    SECTION("Byte order mark is ignored") {
        const fs::path p = dir.write("bom.lua", "\xEF\xBB\xBFreturn { a = 1 }");
        CHECK(common::runLuaScript(p) == R"({ "a": 1 })"_json);
    }

    SECTION("Missing file") {
        CHECK_THROWS_WITH(
            common::runLuaScript(dir.path / "missing.lua"),
            ContainsSubstring("Could not open")
        );
    }

    SECTION("Errors mention the file") {
        const fs::path p = dir.write("broken.lua", "error('boom')");
        CHECK_THROWS_WITH(
            common::runLuaScript(p),
            ContainsSubstring("broken.lua:1: boom")
        );
    }
}

TEST_CASE("Lua Program: Identical to JSON", "[Lua][Program]") {
    TemporaryDirectory dir;
    const fs::path json = dir.write("calibrator.json", CalibratorJson);
    const fs::path lua = dir.write("calibrator.lua", CalibratorLua);

    const std::vector<Program> fromJson = loadProgramsFromFile(json, programValidator());
    const std::vector<Program> fromLua = loadProgramsFromFile(lua, programValidator());
    REQUIRE(fromJson.size() == 1);
    REQUIRE(fromLua.size() == 1);
    CHECK(fromJson[0] == fromLua[0]);

    // Make sure that the comparison above is not trivially true
    CHECK(fromLua[0].name == "Calibrator");
    CHECK(fromLua[0].delay == std::chrono::milliseconds(250));
    REQUIRE(fromLua[0].clusters.size() == 3);
    CHECK(fromLua[0].clusters[2].parameters == "--bar baz");
    REQUIRE(fromLua[0].favorites.size() == 1);
    CHECK(fromLua[0].favorites[0].configuration == "Fancy");
}

TEST_CASE("Lua Program: Templates identical to JSON", "[Lua][Program]") {
    constexpr std::string_view Json = R"(
{
  "name": "OpenSpace",
  "executable": "OpenSpace.exe",
  "commandlineParameters": "--profile <profile>",
  "clusters": [ { "name": "Local" } ],
  "templates": {
    "profile": {
      "path": "C:/profiles",
      "displayName": "Profile",
      "default": "default",
      "useRelative": true,
      "useExtension": false,
      "filter": "*.profile"
    }
  },
  "favorites": [
    { "cluster": "Local", "configuration": "Default", "templates": { "profile": "mars" } }
  ]
}
)";
    constexpr std::string_view Lua = R"(
return {
  name = "OpenSpace",
  executable = "OpenSpace.exe",
  commandlineParameters = "--profile <profile>",
  clusters = { { name = "Local" } },
  templates = {
    profile = {
      path = "C:/profiles",
      displayName = "Profile",
      default = "default",
      useRelative = true,
      useExtension = false,
      filter = "*.profile"
    }
  },
  favorites = {
    { cluster = "Local", configuration = "Default", templates = { profile = "mars" } }
  }
}
)";

    TemporaryDirectory dir;
    const fs::path json = dir.write("openspace.json", Json);
    const fs::path lua = dir.write("openspace.lua", Lua);

    const std::vector<Program> fromJson = loadProgramsFromFile(json, programValidator());
    const std::vector<Program> fromLua = loadProgramsFromFile(lua, programValidator());
    REQUIRE(fromJson.size() == 1);
    REQUIRE(fromLua.size() == 1);
    CHECK(fromJson[0] == fromLua[0]);

    // Make sure that the comparison above is not trivially true
    REQUIRE(fromLua[0].templates.contains("profile"));
    CHECK(fromLua[0].templates.at("profile").filter == "*.profile");
    CHECK(fromLua[0].templates.at("profile").displayName == "Profile");
    CHECK(fromLua[0].templates.at("profile").useExtension == false);
    REQUIRE(fromLua[0].favorites.size() == 1);
    CHECK(fromLua[0].favorites[0].templateValues.at("profile") == "mars");
}

TEST_CASE("Program: Templates are validated by the schema", "[Program]") {
    TemporaryDirectory dir;
    auto load = [&dir](std::string_view templates) {
        const fs::path file = dir.write(
            "program.json",
            std::format(
                R"({{
                    "name": "Program",
                    "executable": "program.exe",
                    "clusters": [ {{ "name": "Local" }} ],
                    "templates": {}
                }})",
                templates
            )
        );
        return loadProgramsFromFile(file, programValidator());
    };

    CHECK_NOTHROW(load(R"({ "profile": { "path": "C:/profiles" } })"));
    CHECK_THROWS(load(R"({ "profile": { "default": "x" } })"));
    CHECK_THROWS(load(R"({ "profile": { "path": "" } })"));
    CHECK_THROWS(load(R"({ "profile-path": { "path": "C:/profiles" } })"));
    CHECK_THROWS(load(R"({ "2profile": { "path": "C:/profiles" } })"));
    CHECK_THROWS(load(R"({ "profile": { "path": "C:/x", "useRelative": "yes" } })"));
    CHECK_THROWS(load(R"({ "profile": "C:/profiles" })"));
    CHECK_NOTHROW(load(R"({ "profile": { "path": "C:/x", "displayName": "Profile" } })"));
    CHECK_THROWS(load(R"({ "profile": { "path": "C:/x", "displayName": 1 } })"));
}

TEST_CASE("Lua Program: List of programs", "[Lua][Program]") {
    TemporaryDirectory dir;
    const fs::path lua = dir.write("list.lua", R"(
local programs = {}
for i = 1, 3 do
  programs[#programs + 1] = {
    name = "Program " .. i,
    executable = "program" .. i .. ".exe",
    clusters = { { name = "Local" } }
  }
end
return programs
)");

    const std::vector<Program> programs = loadProgramsFromFile(lua, programValidator());
    REQUIRE(programs.size() == 3);
    CHECK(programs[0].name == "Program 1");
    CHECK(programs[1].name == "Program 2");
    CHECK(programs[2].name == "Program 3");
    CHECK(programs[2].executable == "program3.exe");

    // Programs without configurations get a default one, same as in JSON files
    REQUIRE(programs[0].configurations.size() == 1);
    CHECK(programs[0].configurations[0].name == "Default");
}

TEST_CASE("Lua Program: Empty list", "[Lua][Program]") {
    TemporaryDirectory dir;
    const fs::path lua = dir.write("empty.lua", "return {}");
    CHECK(loadProgramsFromFile(lua, programValidator()).empty());
}

TEST_CASE("Lua Program: Invalid program in list", "[Lua][Program]") {
    TemporaryDirectory dir;
    const fs::path lua = dir.write("invalid.lua", R"(
return {
  { name = "A", executable = "a.exe", clusters = { { name = "Local" } } },
  { name = "B", clusters = { { name = "Local" } } }
}
)");

    CHECK_THROWS_WITH(
        loadProgramsFromFile(lua, programValidator()),
        ContainsSubstring("Program #2 ('B')") && ContainsSubstring("executable")
    );
}

TEST_CASE("Lua Program: Invalid single program", "[Lua][Program]") {
    TemporaryDirectory dir;
    const fs::path lua = dir.write("invalid.lua", R"(
return { name = "A", executable = "a.exe", clusters = { { name = "Local" } }, delay = -1 }
)");
    CHECK_THROWS_AS(
        loadProgramsFromFile(lua, programValidator()),
        validation::JsonError
    );
}

TEST_CASE("Lua Program: Unsupported file type", "[Lua][Program]") {
    CHECK_FALSE(isProgramFile("foo.txt"));
    CHECK(isProgramFile("foo.json"));
    CHECK(isProgramFile("foo.lua"));
    CHECK_THROWS_WITH(
        loadProgramsFromFile("foo.txt"),
        ContainsSubstring("Unsupported file type")
    );
}

TEST_CASE("Lua Program: Directory with JSON files and Lua scripts", "[Lua][Program]") {
    TemporaryDirectory dir;
    dir.write("calibrator.json", CalibratorJson);
    dir.write("sub/single.lua", R"(
return { name = "Single", executable = "single.exe", clusters = { { name = "Local" } } }
)");
    dir.write("list.lua", R"(
return {
  { name = "First", executable = "first.exe", clusters = { { name = "Local" } } },
  { name = "Second", executable = "second.exe", clusters = { { name = "Local" } } }
}
)");
    dir.write("readme.txt", "This file is ignored");

    auto [programs, success] = loadProgramsFromDirectory(dir.path.string());
    CHECK(success);
    REQUIRE(programs.size() == 4);

    std::vector<std::string> names;
    for (const Program& p : programs) {
        names.push_back(p.name);
    }
    std::ranges::sort(names);
    CHECK(names == std::vector<std::string>{ "Calibrator", "First", "Second", "Single" });

    // Every program gets its own identifier regardless of the file it came from
    for (size_t i = 0; i < programs.size(); i++) {
        CHECK(programs[i].id == Program::ID(static_cast<int>(i)));
    }
}

TEST_CASE("Lua Program: Example applications", "[Lua][Program]") {
    auto [programs, success] = loadProgramsFromDirectory(EXAMPLE_DIR "/applications");
    CHECK(success);

    const auto it = std::ranges::find(programs, "Example 2.0", &Program::name);
    REQUIRE(it != programs.end());
    CHECK(it->executable == "C:/Example/2.0/bin/example.exe");
    REQUIRE(it->configurations.size() == 2);
    CHECK(it->configurations[1].parameters == "--windowed");
}

TEST_CASE("Lua Program: Failing script in directory", "[Lua][Program]") {
    TemporaryDirectory dir;
    dir.write("calibrator.json", CalibratorJson);
    dir.write("broken.lua", "error('boom')");

    auto [programs, success] = loadProgramsFromDirectory(dir.path.string());
    CHECK_FALSE(success);
    REQUIRE(programs.size() == 1);
    CHECK(programs[0].name == "Calibrator");
}
