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

#include <catch2/catch_test_macros.hpp>

#include "ctroll/database.h"
#include "ctroll/process.h"
#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

namespace data = ctroll::data;

namespace {
    namespace fs = std::filesystem;

    /// A set of data directories that is created for a single test and removed afterwards
    struct DataDirectory {
        DataDirectory() {
            path = fs::temp_directory_path() / std::format(
                "ctroll-database-test-{}", std::random_device()()
            );
            fs::remove_all(path);
            fs::create_directories(path / "applications");
            fs::create_directories(path / "clusters");
            fs::create_directories(path / "nodes");
        }

        ~DataDirectory() {
            std::error_code ec;
            fs::remove_all(path, ec);
        }

        void write(const fs::path& file, std::string_view content) const {
            const fs::path p = path / file;
            fs::create_directories(p.parent_path());
            std::ofstream f = std::ofstream(p, std::ios::binary | std::ios::trunc);
            f << content;
        }

        void remove(const fs::path& file) const {
            fs::remove(path / file);
        }

        void writeNode(std::string_view name, int port) const {
            write(
                std::format("nodes/{}.json", name),
                std::format(
                    R"({{ "name": "{}", "ip": "127.0.0.1", "port": {} }})", name, port
                )
            );
        }

        void writeCluster(std::string_view name, std::string_view node) const {
            write(
                std::format("clusters/{}.json", name),
                std::format(R"({{ "name": "{}", "nodes": [ "{}" ] }})", name, node)
            );
        }

        void writeProgram(std::string_view name, std::string_view cluster,
                          std::string_view configurations) const
        {
            write(
                std::format("applications/{}.json", name),
                std::format(
                    R"({{
                        "name": "{}",
                        "executable": "program.exe",
                        "clusters": [ {{ "name": "{}" }} ],
                        "configurations": [ {} ]
                    }})",
                    name, cluster, configurations
                )
            );
        }

        bool load() const {
            return data::loadData(
                (path / "applications").string(),
                (path / "clusters").string(),
                (path / "nodes").string()
            );
        }

        void reload() const {
            data::reloadData(
                (path / "applications").string(),
                (path / "clusters").string(),
                (path / "nodes").string()
            );
        }

        fs::path path;
    };

    // The identifiers are kept for the entire lifetime of the application, so every test
    // uses names that are not used by any other test
    std::string uniqueName(std::string_view name) {
        static int counter = 0;
        counter++;
        return std::format("{}-{}", name, counter);
    }

    Program::Configuration::ID configurationId(const Program& program,
                                               std::string_view name)
    {
        const Program::Configuration* c =
            data::findConfigurationForProgram(program, name);
        REQUIRE(c);
        return c->id;
    }
} // namespace

TEST_CASE("Database: Identifiers stay the same when reloading", "[Database]") {
    const std::string node = uniqueName("Node");
    const std::string cluster = uniqueName("Cluster");
    const std::string program = uniqueName("Program");

    DataDirectory dir;
    dir.writeNode(node, 1000);
    dir.writeCluster(cluster, node);
    dir.writeProgram(program, cluster, R"({ "name": "A" }, { "name": "B" })");
    REQUIRE(dir.load());

    const Node::ID nodeId = data::findNode(node)->id;
    const Cluster::ID clusterId = data::findCluster(cluster)->id;
    const Program::ID programId = data::findProgram(program)->id;
    const Program::Configuration::ID confA =
        configurationId(*data::findProgram(program), "A");
    const Program::Configuration::ID confB =
        configurationId(*data::findProgram(program), "B");

    // New objects are added in front of the existing ones, and the configuration A is
    // removed while a new configuration is added before B
    const std::string newNode = "0-" + uniqueName("Node");
    const std::string newCluster = "0-" + uniqueName("Cluster");
    const std::string newProgram = "0-" + uniqueName("Program");
    dir.writeNode(newNode, 1001);
    dir.writeCluster(newCluster, newNode);
    dir.writeProgram(newProgram, newCluster, R"({ "name": "A" })");
    dir.writeProgram(program, cluster, R"({ "name": "C" }, { "name": "B" })");
    REQUIRE_NOTHROW(dir.reload());

    CHECK(data::findNode(node)->id == nodeId);
    CHECK(data::findCluster(cluster)->id == clusterId);
    const Program* p = data::findProgram(program);
    REQUIRE(p);
    CHECK(p->id == programId);
    CHECK(configurationId(*p, "B") == confB);
    CHECK_FALSE(configurationId(*p, "C") == confA);
    CHECK_FALSE(configurationId(*p, "C") == confB);

    CHECK_FALSE(data::findNode(newNode)->id == nodeId);
    CHECK_FALSE(data::findCluster(newCluster)->id == clusterId);
    CHECK_FALSE(data::findProgram(newProgram)->id == programId);

    // A configuration that comes back gets its previous identifier again
    dir.writeProgram(program, cluster, R"({ "name": "B" }, { "name": "A" })");
    REQUIRE_NOTHROW(dir.reload());
    p = data::findProgram(program);
    REQUIRE(p);
    CHECK(configurationId(*p, "A") == confA);
    CHECK(configurationId(*p, "B") == confB);
}

TEST_CASE("Database: Processes refer to the same objects after reloading", "[Database]") {
    const std::string node = uniqueName("Node");
    const std::string cluster = uniqueName("Cluster");
    const std::string program = uniqueName("Program");
    const std::string other = "0-" + uniqueName("Program");

    DataDirectory dir;
    dir.writeNode(node, 1000);
    dir.writeCluster(cluster, node);
    dir.writeProgram(program, cluster, R"({ "name": "Default" })");
    REQUIRE(dir.load());

    const Program* p = data::findProgram(program);
    auto process = std::make_unique<ctroll::Process>(
        p->id,
        configurationId(*p, "Default"),
        data::findCluster(cluster)->id,
        data::findNode(node)->id
    );
    const ctroll::Process::ID processId = process->id;
    data::addProcess(std::move(process));

    dir.writeProgram(other, cluster, R"({ "name": "Default" })");
    REQUIRE_NOTHROW(dir.reload());

    const ctroll::Process* proc = data::findProcess(processId);
    REQUIRE(proc);
    const Program* procProgram = data::findProgram(proc->programId);
    REQUIRE(procProgram);
    CHECK(procProgram->name == program);
    const Program::Configuration* conf =
        data::findConfigurationForProgram(*procProgram, proc->configurationId);
    REQUIRE(conf);
    CHECK(conf->name == "Default");
    CHECK(data::findCluster(proc->clusterId)->name == cluster);
    CHECK(data::findNode(proc->nodeId)->name == node);
}

TEST_CASE("Database: Failed reload keeps the previous data", "[Database]") {
    const std::string node = uniqueName("Node");
    const std::string cluster = uniqueName("Cluster");
    const std::string program = uniqueName("Program");

    DataDirectory dir;
    dir.writeNode(node, 1000);
    dir.writeCluster(cluster, node);
    dir.writeProgram(program, cluster, R"({ "name": "Default" })");
    REQUIRE(dir.load());
    const Program::ID programId = data::findProgram(program)->id;
    const std::size_t hash = data::dataHash();

    SECTION("Invalid JSON") {
        dir.write(std::format("applications/{}.json", program), R"({ "name": )");
    }

    SECTION("Unknown cluster") {
        dir.writeProgram(program, "does-not-exist", R"({ "name": "Default" })");
    }

    SECTION("Unknown node") {
        dir.writeCluster(cluster, "does-not-exist");
    }

    CHECK_THROWS_AS(dir.reload(), std::runtime_error);

    const Program* p = data::findProgram(program);
    REQUIRE(p);
    CHECK(p->id == programId);
    CHECK(data::findCluster(cluster));
    CHECK(data::findNode(node));
    CHECK(data::dataHash() == hash);
}

TEST_CASE("Database: Reloading keeps the connection status", "[Database]") {
    const std::string same = uniqueName("Node");
    const std::string moved = uniqueName("Node");
    const std::string cluster = uniqueName("Cluster");

    DataDirectory dir;
    dir.writeNode(same, 1000);
    dir.writeNode(moved, 1001);
    dir.writeCluster(cluster, same);
    REQUIRE(dir.load());

    data::setNodeConnected(data::findNode(same)->id, true);
    data::setNodeConnected(data::findNode(moved)->id, true);

    // A node whose address changes has to be connected again
    dir.writeNode(moved, 2001);
    REQUIRE_NOTHROW(dir.reload());

    CHECK(data::findNode(same)->isConnected);
    CHECK_FALSE(data::findNode(moved)->isConnected);
}

TEST_CASE("Database: Data hash after reloading", "[Database]") {
    const std::string node = uniqueName("Node");
    const std::string cluster = uniqueName("Cluster");
    const std::string program = uniqueName("Program");

    DataDirectory dir;
    dir.writeNode(node, 1000);
    dir.writeCluster(cluster, node);
    dir.writeProgram(program, cluster, R"({ "name": "Default" })");
    REQUIRE(dir.load());
    const std::size_t hash = data::dataHash();

    // The connection status is not part of the data files
    data::setNodeConnected(data::findNode(node)->id, true);
    REQUIRE_NOTHROW(dir.reload());
    CHECK(data::dataHash() == hash);

    dir.writeProgram(program, cluster, R"({ "name": "Default", "parameters": "-a" })");
    REQUIRE_NOTHROW(dir.reload());
    CHECK_FALSE(data::dataHash() == hash);
}

TEST_CASE("Database: Templates in the start command", "[Database]") {
    const std::string node = uniqueName("Node");
    const std::string cluster = uniqueName("Cluster");
    const std::string program = uniqueName("Program");

    DataDirectory dir;
    dir.writeNode(node, 1000);
    dir.writeCluster(cluster, node);
    dir.write(
        std::format("applications/{}.json", program),
        std::format(
            R"({{
                "name": "{}",
                "executable": "program.exe",
                "commandlineParameters": "-p <profile> -u <unknown>",
                "clusters": [ {{ "name": "{}", "parameters": "-s \"<scene>\"" }} ],
                "configurations": [ {{ "name": "Default" }} ],
                "templates": {{
                    "profile": {{ "path": "C:/profiles", "default": "default" }},
                    "scene": {{ "path": "C:/scenes", "default": "earth" }}
                }}
            }})",
            program, cluster
        )
    );
    REQUIRE(dir.load());
    const Program* p = data::findProgram(program);
    REQUIRE(p);

    auto command = [&](Program::TemplateValues values) {
        const ctroll::Process process = ctroll::Process(
            p->id,
            configurationId(*p, "Default"),
            data::findCluster(cluster)->id,
            data::findNode(node)->id,
            std::move(values)
        );
        std::optional<common::StartCommandMessage> res =
            ctroll::startProcessCommand(process);
        REQUIRE(res.has_value());
        return *res;
    };

    SECTION("Defaults") {
        const common::StartCommandMessage c = command({});
        // The configuration's parameters are empty, hence the two spaces
        CHECK(c.commandlineParameters == "-p default -u <unknown>  -s \"earth\"");
        CHECK(
            c.templateValues ==
            Program::TemplateValues{ { "profile", "default" }, { "scene", "earth" } }
        );
    }

    SECTION("Chosen values") {
        const common::StartCommandMessage c = command({
            { "profile", "missions/mars" },
            { "removed", "dropped" }
        });
        CHECK(c.commandlineParameters == "-p missions/mars -u <unknown>  -s \"earth\"");
        CHECK(
            c.templateValues == Program::TemplateValues{
                { "profile", "missions/mars" },
                { "scene", "earth" }
            }
        );
    }
}

TEST_CASE("Database: Favorites refer to existing templates", "[Database]") {
    const std::string node = uniqueName("Node");
    const std::string cluster = uniqueName("Cluster");
    const std::string program = uniqueName("Program");

    DataDirectory dir;
    dir.writeNode(node, 1000);
    dir.writeCluster(cluster, node);
    auto writeProgram = [&](std::string_view favoriteTemplate) {
        dir.write(
            std::format("applications/{}.json", program),
            std::format(
                R"({{
                    "name": "{}",
                    "executable": "program.exe",
                    "clusters": [ {{ "name": "{}" }} ],
                    "configurations": [ {{ "name": "Default" }} ],
                    "templates": {{ "profile": {{ "path": "C:/profiles" }} }},
                    "favorites": [ {{
                        "cluster": "{}",
                        "configuration": "Default",
                        "templates": {{ "{}": "mars" }}
                    }} ]
                }})",
                program, cluster, cluster, favoriteTemplate
            )
        );
    };

    writeProgram("profile");
    REQUIRE(dir.load());

    writeProgram("does_not_exist");
    CHECK_THROWS_AS(dir.reload(), std::runtime_error);
}

TEST_CASE("Database: Removed objects disappear when reloading", "[Database]") {
    const std::string node = uniqueName("Node");
    const std::string cluster = uniqueName("Cluster");
    const std::string program = uniqueName("Program");
    const std::string removed = uniqueName("Program");

    DataDirectory dir;
    dir.writeNode(node, 1000);
    dir.writeCluster(cluster, node);
    dir.writeProgram(program, cluster, R"({ "name": "Default" })");
    dir.writeProgram(removed, cluster, R"({ "name": "Default" })");
    REQUIRE(dir.load());
    const Program::ID removedId = data::findProgram(removed)->id;

    dir.remove(std::format("applications/{}.json", removed));
    REQUIRE_NOTHROW(dir.reload());
    CHECK_FALSE(data::findProgram(removed));
    CHECK_FALSE(data::findProgram(removedId));
    CHECK(data::findProgram(program));

    // When it comes back, it gets the same identifier as before
    dir.writeProgram(removed, cluster, R"({ "name": "Default" })");
    REQUIRE_NOTHROW(dir.reload());
    REQUIRE(data::findProgram(removed));
    CHECK(data::findProgram(removed)->id == removedId);
}
