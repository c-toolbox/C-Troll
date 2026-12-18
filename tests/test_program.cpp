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
#include "version.h"
#include <nlohmann/json.hpp>

TEST_CASE("Program Default Ctor", "[Program]") {
    Program msg;


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}


TEST_CASE("Program.executable", "[Program]") {
    Program msg;
    msg.executable = "foobar";


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.executable == "foobar");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.commandlineParameters", "[Program]") {
    Program msg;
    msg.commandlineParameters = "foobar";


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.commandlineParameters == "foobar");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.workingDirectory", "[Program]") {
    Program msg;
    msg.workingDirectory = "foobar";


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.workingDirectory == "foobar");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.shouldForwardMessages", "[Program]") {
    Program msg;
    msg.shouldForwardMessages = true;


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.shouldForwardMessages == true);

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.isEnabled", "[Program]") {
    Program msg;
    msg.isEnabled = false;


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.isEnabled == false);

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.favorites", "[Program]") {
    Program msg;
    msg.favorites.push_back({
        .cluster = "cluster1",
        .configuration = "configuration1",
        .name = "favorite1"
    });
    msg.favorites.push_back({
        .cluster = "cluster2",
        .configuration = "configuration2"
    });


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    REQUIRE(msgDeserialize.favorites.size() == 2);
    CHECK(msgDeserialize.favorites[0].cluster == "cluster1");
    CHECK(msgDeserialize.favorites[0].configuration == "configuration1");
    CHECK(msgDeserialize.favorites[0].name == "favorite1");
    CHECK(msgDeserialize.favorites[1].cluster == "cluster2");
    CHECK(msgDeserialize.favorites[1].configuration == "configuration2");
    CHECK(msgDeserialize.favorites[1].name.empty());

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.delay", "[Program]") {
    Program msg;
    msg.delay = std::chrono::milliseconds(13);


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.delay == std::chrono::milliseconds(13));

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.preStart", "[Program]") {
    Program msg;
    msg.preStart = "abc";


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.preStart == "abc");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.preStartNode", "[Program]") {
    Program msg;
    msg.preStartNode = "abc";


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.preStartNode == "abc");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.tags", "[Program]") {
    Program msg;
    msg.tags.push_back("foo");
    msg.tags.push_back("bar");


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    REQUIRE(msgDeserialize.tags.size() == 2);
    CHECK(msgDeserialize.tags[0] == "foo");
    CHECK(msgDeserialize.tags[1] == "bar");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.description", "[Program]") {
    Program msg;
    msg.description = "foobar";


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.description == "foobar");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.configurations", "[Program]") {
    Program msg;
    msg.configurations.emplace_back(Program::Configuration::ID(13), "foo", "bar", "baz");
    msg.configurations.emplace_back(
        Program::Configuration::ID(17), "fooz", "barz", "bazz"
    );


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    // IDs are not serialized but bork up the equality check here, so we patch manually
    REQUIRE(msgDeserialize.configurations.size() == 2);
    msgDeserialize.configurations[0].id = Program::Configuration::ID(13);
    msgDeserialize.configurations[1].id = Program::Configuration::ID(17);

    CHECK(msg == msgDeserialize);
    REQUIRE(msgDeserialize.configurations.size() == 2);
    CHECK(msgDeserialize.configurations[0].name == "foo");
    CHECK(msgDeserialize.configurations[0].parameters == "bar");
    CHECK(msgDeserialize.configurations[0].description == "baz");
    CHECK(msgDeserialize.configurations[1].name == "fooz");
    CHECK(msgDeserialize.configurations[1].parameters == "barz");
    CHECK(msgDeserialize.configurations[1].description == "bazz");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.clusters", "[Program]") {
    Program msg;
    msg.name = "foobar";
    msg.executable = "foobar";
    msg.commandlineParameters = "foobar";
    msg.workingDirectory = "foobar";
    msg.shouldForwardMessages = true;
    msg.isEnabled = false;
    msg.delay = std::chrono::milliseconds(13);
    msg.preStart = "barfoo";
    msg.preStartNode = "barfoonode";
    msg.tags.push_back("foo");
    msg.tags.push_back("bar");
    msg.description = "foobar";
    msg.configurations.emplace_back(Program::Configuration::ID(13), "foo", "bar", "baz");
    msg.configurations.emplace_back(
        Program::Configuration::ID(17), "fooz", "barz", "bazz"
    );
    msg.clusters.emplace_back("foo", "abc");
    msg.clusters.emplace_back("bar", "");


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    // IDs are not serialized but bork up the equality check here, so we patch manually
    REQUIRE(msgDeserialize.configurations.size() == 2);
    msgDeserialize.configurations[0].id = Program::Configuration::ID(13);
    msgDeserialize.configurations[1].id = Program::Configuration::ID(17);
    CHECK(msg == msgDeserialize);
    CHECK(msgDeserialize.name == "foobar");
    CHECK(msgDeserialize.executable == "foobar");
    CHECK(msgDeserialize.commandlineParameters == "foobar");
    CHECK(msgDeserialize.workingDirectory == "foobar");
    CHECK(msgDeserialize.shouldForwardMessages == true);
    CHECK(msgDeserialize.isEnabled == false);
    CHECK(msgDeserialize.delay == std::chrono::milliseconds(13));
    CHECK(msgDeserialize.preStart == "barfoo");
    CHECK(msgDeserialize.preStartNode == "barfoonode");
    REQUIRE(msgDeserialize.tags.size() == 2);
    CHECK(msgDeserialize.tags[0] == "foo");
    CHECK(msgDeserialize.tags[1] == "bar");
    CHECK(msgDeserialize.description == "foobar");
    REQUIRE(msgDeserialize.configurations.size() == 2);
    CHECK(msgDeserialize.configurations[0].name == "foo");
    CHECK(msgDeserialize.configurations[0].parameters == "bar");
    CHECK(msgDeserialize.configurations[0].description == "baz");
    CHECK(msgDeserialize.configurations[1].name == "fooz");
    CHECK(msgDeserialize.configurations[1].parameters == "barz");
    CHECK(msgDeserialize.configurations[1].description == "bazz");
    REQUIRE(msgDeserialize.clusters.size() == 2);
    CHECK(msgDeserialize.clusters[0].name == "foo");
    CHECK(msgDeserialize.clusters[0].parameters == "abc");
    CHECK(msgDeserialize.clusters[1].name == "bar");
    CHECK(msgDeserialize.clusters[1].parameters == "");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.nodes", "[Program]") {
    Program msg;
    msg.nodes.emplace_back("foo", "abc");
    msg.nodes.emplace_back("bar", "");


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    REQUIRE(msgDeserialize.nodes.size() == 2);
    CHECK(msgDeserialize.nodes[0].name == "foo");
    CHECK(msgDeserialize.nodes[0].parameters == "abc");
    CHECK(msgDeserialize.nodes[1].name == "bar");
    CHECK(msgDeserialize.nodes[1].parameters == "");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.templates", "[Program]") {
    Program msg;
    msg.templates["profile"] = {
        .path = "C:/profiles",
        .displayName = "Profile",
        .defaultValue = "default",
        .useRelative = false,
        .useExtension = false,
        .filter = "*.profile"
    };
    msg.templates["scene"] = { .path = "C:/scenes" };


    nlohmann::json j1;
    to_json(j1, msg);

    // Values that are the same as the defaults are not written
    CHECK(j1["templates"]["scene"] == nlohmann::json({ { "path", "C:/scenes" } }));

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    REQUIRE(msgDeserialize.templates.size() == 2);
    const Program::Template& profile = msgDeserialize.templates.at("profile");
    CHECK(profile.path == "C:/profiles");
    CHECK(profile.displayName == "Profile");
    CHECK(profile.defaultValue == "default");
    CHECK(profile.useRelative == false);
    CHECK(profile.useExtension == false);
    CHECK(profile.filter == "*.profile");
    const Program::Template& scene = msgDeserialize.templates.at("scene");
    CHECK(scene.path == "C:/scenes");
    CHECK(scene.displayName.empty());
    CHECK(scene.defaultValue.empty());
    CHECK(scene.useRelative == true);
    CHECK(scene.useExtension == true);
    CHECK(scene.filter.empty());

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program.templates not written if empty", "[Program]") {
    nlohmann::json j;
    to_json(j, Program());
    CHECK_FALSE(j.contains("templates"));
}

TEST_CASE("Program.templates invalid name", "[Program]") {
    using namespace nlohmann;

    const json conf = R"({
  "name": "name",
  "executable": "exe",
  "clusters": [ { "name": "Cluster" } ],
  "templates": { "profile-path": { "path": "C:/profiles" } }
})"_json;

    Program program;
    CHECK_THROWS_AS(::from_json(conf, program), std::runtime_error);
}

TEST_CASE("Program.favorites.templates", "[Program]") {
    Program msg;
    msg.favorites.push_back({
        .cluster = "cluster1",
        .configuration = "configuration1",
        .templateValues = { { "profile", "mars" }, { "scene", "earth" } }
    });
    msg.favorites.push_back({
        .cluster = "cluster2",
        .configuration = "configuration2"
    });


    nlohmann::json j1;
    to_json(j1, msg);
    CHECK_FALSE(j1["favorites"][1].contains("templates"));

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    REQUIRE(msgDeserialize.favorites.size() == 2);
    CHECK(
        msgDeserialize.favorites[0].templateValues ==
        Program::TemplateValues{ { "profile", "mars" }, { "scene", "earth" } }
    );
    CHECK(msgDeserialize.favorites[1].templateValues.empty());

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program full", "[Program]") {
    Program msg;
    msg.clusters.emplace_back("foo", "abc");
    msg.clusters.emplace_back("bar", "");


    nlohmann::json j1;
    to_json(j1, msg);

    Program msgDeserialize;
    from_json(j1, msgDeserialize);
    CHECK(msg == msgDeserialize);
    REQUIRE(msgDeserialize.clusters.size() == 2);
    CHECK(msgDeserialize.clusters[0].name == "foo");
    CHECK(msgDeserialize.clusters[0].parameters == "abc");
    CHECK(msgDeserialize.clusters[1].name == "bar");
    CHECK(msgDeserialize.clusters[1].parameters == "");

    nlohmann::json j2;
    to_json(j2, msgDeserialize);
    CHECK(j1 == j2);
}

TEST_CASE("Program v1->v2 upgrade", "[Program]") {
    using namespace nlohmann;

    // Moving from version 1 to version 2 we changed the 'clusters' tag from an array of
    // strings to an array of objects with 'name' + 'parameter' properties. To make
    // transitioning easier, we convert the old style into new style while loading

    const json confV1 = R"(
{
  "name": "name",
  "executable": "exe",
  "configurations": [ { "name": "Default" } ],
  "clusters": [
    "Cluster1", "Cluster2", "Cluster3"
  ]
}
)"_json;

    json confV2 = R"(
{
  "name": "name",
  "executable": "exe",
  "configurations": [ { "name": "Default" } ],
  "clusters": [
    { "name": "Cluster1" },
    { "name": "Cluster2" },
    { "name": "Cluster3" }
  ]
}
)"_json;

    Program v1 = confV1;
    REQUIRE(v1.clusters.size() == 3);
    CHECK(v1.clusters[0].name == "Cluster1");
    CHECK(v1.clusters[0].parameters.empty());
    CHECK(v1.clusters[1].name == "Cluster2");
    CHECK(v1.clusters[1].parameters.empty());
    CHECK(v1.clusters[2].name == "Cluster3");
    CHECK(v1.clusters[2].parameters.empty());
    Program v2 = confV2;
    REQUIRE(v2.clusters.size() == 3);
    CHECK(v2.clusters[0].name == "Cluster1");
    CHECK(v2.clusters[0].parameters.empty());
    CHECK(v2.clusters[1].name == "Cluster2");
    CHECK(v2.clusters[1].parameters.empty());
    CHECK(v2.clusters[2].name == "Cluster3");
    CHECK(v2.clusters[2].parameters.empty());

    CHECK(v1 == v2);
}

TEST_CASE("Program.version", "[Program]") {
    Program msg;

    nlohmann::json j;
    to_json(j, msg);
    CHECK(j.at("version").get<int>() == config::ProgramFileVersion);
}

TEST_CASE("Program.version missing", "[Program]") {
    using namespace nlohmann;

    // Files that were written before the 'version' tag was introduced have to keep
    // working and are treated as version 1
    const json conf = R"({
  "name": "name",
  "executable": "exe",
  "clusters": [ { "name": "Cluster" } ]
})"_json;

    Program program = conf;
    CHECK(program.name == "name");
}

TEST_CASE("Program.version unsupported", "[Program]") {
    using namespace nlohmann;

    json conf = R"({
  "name": "name",
  "executable": "exe",
  "clusters": [ { "name": "Cluster" } ]
})"_json;
    conf["version"] = config::ProgramFileVersion + 1;

    Program program;
    CHECK_THROWS_AS(::from_json(conf, program), std::runtime_error);
}
