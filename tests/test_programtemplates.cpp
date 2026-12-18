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

#include "program.h"
#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace {
    namespace fs = std::filesystem;

    // A directory of empty files that is removed at the end of the test
    struct TemporaryDirectory {
        TemporaryDirectory() {
            path = fs::temp_directory_path() / std::format(
                "ctroll-template-test-{}", std::random_device()()
            );
            fs::remove_all(path);
            fs::create_directories(path);
        }

        ~TemporaryDirectory() {
            std::error_code ec;
            fs::remove_all(path, ec);
        }

        void create(const fs::path& file) const {
            const fs::path p = path / file;
            fs::create_directories(p.parent_path());
            std::ofstream f = std::ofstream(p);
        }

        // The path in the form in which it is written in a configuration file
        std::string utf8() const {
            const std::u8string s = path.generic_u8string();
            return std::string(s.begin(), s.end());
        }

        fs::path path;
    };
} // namespace

TEST_CASE("Template: Valid names", "[Template]") {
    CHECK(isValidTemplateName("profile"));
    CHECK(isValidTemplateName("profile_path"));
    CHECK(isValidTemplateName("_x"));
    CHECK(isValidTemplateName("Profile2"));

    CHECK_FALSE(isValidTemplateName(""));
    CHECK_FALSE(isValidTemplateName("2profile"));
    CHECK_FALSE(isValidTemplateName("profile-path"));
    CHECK_FALSE(isValidTemplateName("profile.path"));
    CHECK_FALSE(isValidTemplateName("profile path"));
}

TEST_CASE("Template: Resolve", "[Template]") {
    const Program::TemplateValues values = {
        { "profile", "mars" },
        { "scene", "a/b c" }
    };

    SECTION("Single placeholder") {
        CHECK(resolveTemplates("--profile <profile>", values) == "--profile mars");
    }
    SECTION("Multiple placeholders") {
        CHECK(
            resolveTemplates("-p <profile> -s \"<scene>\"", values) ==
            "-p mars -s \"a/b c\""
        );
    }
    SECTION("Repeated placeholder") {
        CHECK(resolveTemplates("<profile><profile>", values) == "marsmars");
    }
    SECTION("Unknown placeholder is kept") {
        CHECK(resolveTemplates("-x <unknown> <profile>", values) == "-x <unknown> mars");
    }
    SECTION("Angle brackets that are not placeholders are kept") {
        CHECK(resolveTemplates("a < b", values) == "a < b");
        CHECK(resolveTemplates("<<profile>>", values) == "<mars>");
        CHECK(resolveTemplates("<pro file>", values) == "<pro file>");
        CHECK(resolveTemplates("<profile", values) == "<profile");
        CHECK(resolveTemplates("<>", values) == "<>");
        CHECK(resolveTemplates("<", values) == "<");
    }
    SECTION("No placeholders") {
        CHECK(resolveTemplates("", values).empty());
        CHECK(resolveTemplates("--flag", values) == "--flag");
        CHECK(resolveTemplates("<profile>", {}) == "<profile>");
    }
}

TEST_CASE("Template: Placeholders", "[Template]") {
    CHECK(templatePlaceholders("").empty());
    CHECK(templatePlaceholders("a < b > c").empty());
    CHECK(
        templatePlaceholders("<a> <b_1> <a> <c d> <<e>") ==
        std::vector<std::string>{ "a", "b_1", "a", "e" }
    );
}

TEST_CASE("Template: Display name", "[Template]") {
    Program p;
    p.templates["a"] = { .path = "x", .displayName = "Pretty A" };
    p.templates["b"] = { .path = "y" };

    CHECK(templateDisplayName(p, "a") == "Pretty A");
    CHECK(templateDisplayName(p, "b") == "b");
    CHECK(templateDisplayName(p, "unknown") == "unknown");
}

TEST_CASE("Template: Values", "[Template]") {
    Program p;
    p.templates["a"] = { .path = "x", .defaultValue = "defaultA" };
    p.templates["b"] = { .path = "y", .defaultValue = "defaultB" };

    SECTION("Defaults") {
        CHECK(
            templateValues(p) ==
            Program::TemplateValues{ { "a", "defaultA" }, { "b", "defaultB" } }
        );
    }
    SECTION("Chosen values replace the defaults") {
        CHECK(
            templateValues(p, { { "b", "chosen" } }) ==
            Program::TemplateValues{ { "a", "defaultA" }, { "b", "chosen" } }
        );
    }
    SECTION("Values for unknown templates are dropped") {
        CHECK(
            templateValues(p, { { "c", "chosen" } }) ==
            Program::TemplateValues{ { "a", "defaultA" }, { "b", "defaultB" } }
        );
    }
    SECTION("No templates") {
        CHECK(templateValues(Program(), { { "a", "chosen" } }).empty());
    }
}

TEST_CASE("Template: Options", "[Template]") {
    TemporaryDirectory dir;
    dir.create("default.profile");
    dir.create("mars.profile");
    dir.create("readme.txt");
    dir.create("missions/apollo.profile");
    dir.create("missions/deep/juno.profile");

    Program::Template t;
    t.path = dir.utf8();

    SECTION("Relative paths with extension") {
        CHECK(
            templateOptions(t) == std::vector<std::string>{
                "default.profile",
                "mars.profile",
                "missions/apollo.profile",
                "missions/deep/juno.profile",
                "readme.txt"
            }
        );
    }
    SECTION("Relative paths without extension") {
        t.useExtension = false;
        CHECK(
            templateOptions(t) == std::vector<std::string>{
                "default", "mars", "missions/apollo", "missions/deep/juno", "readme"
            }
        );
    }
    SECTION("Filter") {
        t.useExtension = false;
        t.filter = "*.profile";
        CHECK(
            templateOptions(t) == std::vector<std::string>{
                "default", "mars", "missions/apollo", "missions/deep/juno"
            }
        );

        // The filter only applies to the file name, not the directories
        t.filter = "m*";
        CHECK(templateOptions(t) == std::vector<std::string>{ "mars" });

        t.filter = "????.PROFILE";
        CHECK(
            templateOptions(t) == std::vector<std::string>{ "mars", "missions/deep/juno" }
        );

        t.filter = "*.none";
        CHECK(templateOptions(t).empty());
    }
    SECTION("Absolute paths only include the top-level files") {
        t.useRelative = false;
        CHECK(
            templateOptions(t) == std::vector<std::string>{
                dir.utf8() + "/default.profile",
                dir.utf8() + "/mars.profile",
                dir.utf8() + "/readme.txt"
            }
        );

        t.useExtension = false;
        CHECK(
            templateOptions(t) == std::vector<std::string>{
                dir.utf8() + "/default",
                dir.utf8() + "/mars",
                dir.utf8() + "/readme"
            }
        );
    }
    SECTION("Removing the extension removes duplicates") {
        dir.create("mars.txt");
        t.useExtension = false;
        t.filter = "mars.*";
        CHECK(templateOptions(t) == std::vector<std::string>{ "mars" });
    }
    SECTION("Non-ASCII file names are UTF-8") {
        dir.create(fs::path(u8"m\u00e5ne.profile"));
        t.useExtension = false;
        t.filter = "m*";
        CHECK(
            templateOptions(t) == std::vector<std::string>{ "mars", "m\xc3\xa5ne" }
        );
    }
    SECTION("Missing directory") {
        t.path = dir.utf8() + "/does-not-exist";
        CHECK(templateOptions(t).empty());
    }
}
