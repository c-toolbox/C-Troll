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

#include "program.h"

#include "jsonload.h"
#include "logging.h"
#include "luaload.h"
#include "version.h"
#include <assert.h>
#include <format>
#include <iterator>
#include <stdexcept>
#include <string_view>

namespace {
    constexpr std::string_view KeyName = "name";
    constexpr std::string_view KeyExecutable = "executable";
    constexpr std::string_view KeyCommandlineParameters = "commandlineParameters";
    constexpr std::string_view KeyWorkingDirectory = "workingDirectory";
    constexpr std::string_view KeyClusters = "clusters";
    constexpr std::string_view KeyNodes = "nodes";
    constexpr std::string_view KeyTags = "tags";
    constexpr std::string_view KeyDescription = "description";
    constexpr std::string_view KeyForwardMessages = "shouldForwardMessages";
    constexpr std::string_view KeyAutoRestart = "shouldAutorestart";
    constexpr std::string_view KeyEnabled = "enabled";
    constexpr std::string_view KeyDelay = "delay";
    constexpr std::string_view KeyPreStart = "prestart";
    constexpr std::string_view KeyPreStartNode = "prestartnode";
    constexpr std::string_view KeyConfigurations = "configurations";
    constexpr std::string_view KeyFavorites = "favorites";

    constexpr std::string_view KeyConfigurationName = "name";
    constexpr std::string_view KeyConfigurationParameters = "parameters";
    constexpr std::string_view KeyConfigurationDescription = "description";

    constexpr std::string_view KeyClusterName = "name";
    constexpr std::string_view KeyClusterParameters = "parameters";

    constexpr std::string_view KeyNodeName = "name";
    constexpr std::string_view KeyNodeParameters = "parameters";

    constexpr std::string_view KeyFavoriteCluster = "cluster";
    constexpr std::string_view KeyFavoriteConfiguration = "configuration";
    constexpr std::string_view KeyFavoriteName = "name";
} // namespace

void from_json(const nlohmann::json& j, Program::Configuration& p) {
    j.at(KeyConfigurationName).get_to(p.name);
    if (auto it = j.find(KeyConfigurationParameters);  it != j.end()) {
        it->get_to(p.parameters);
    }
    if (auto it = j.find(KeyConfigurationDescription);  it != j.end()) {
        it->get_to(p.description);
    }
}

void to_json(nlohmann::json& j, const Program::Configuration& p) {
    j[KeyConfigurationName] = p.name;
    j[KeyConfigurationParameters] = p.parameters;
    if (p.description != Program::Configuration().description) {
        j[KeyConfigurationDescription] = p.description;
    }
}

void from_json(const nlohmann::json& j, Program::Cluster& c) {
    j.at(KeyClusterName).get_to(c.name);
    if (auto it = j.find(KeyClusterParameters);  it != j.end()) {
        it->get_to(c.parameters);
    }
}

void to_json(nlohmann::json& j, const Program::Cluster& c) {
    j[KeyClusterName] = c.name;
    if (c.parameters != Program::Cluster().parameters) {
        j[KeyClusterParameters] = c.parameters;
    }
}

void from_json(const nlohmann::json& j, Program::NodeParameters& n) {
    j.at(KeyNodeName).get_to(n.name);
    if (auto it = j.find(KeyNodeParameters);  it != j.end()) {
        it->get_to(n.parameters);
    }
}

void to_json(nlohmann::json& j, const Program::NodeParameters& n) {
    j[KeyNodeName] = n.name;
    if (n.parameters != Program::NodeParameters().parameters) {
        j[KeyNodeParameters] = n.parameters;
    }
}

void from_json(const nlohmann::json& j, Program::Favorite& f) {
    j.at(KeyFavoriteCluster).get_to(f.cluster);
    j.at(KeyFavoriteConfiguration).get_to(f.configuration);
    if (auto it = j.find(KeyFavoriteName);  it != j.end()) {
        it->get_to(f.name);
    }
}

void to_json(nlohmann::json& j, const Program::Favorite& f) {
    j[KeyFavoriteCluster] = f.cluster;
    j[KeyFavoriteConfiguration] = f.configuration;
    if (f.name != Program::Favorite().name) {
        j[KeyFavoriteName] = f.name;
    }
}

void from_json(const nlohmann::json& j, Program& p) {
    common::versionFromJson(j, config::ProgramFileVersion, "program");

    j.at(KeyName).get_to(p.name);
    j.at(KeyExecutable).get_to(p.executable);
    if (auto it = j.find(KeyCommandlineParameters);  it != j.end()) {
        it->get_to(p.commandlineParameters);
    }
    if (auto it = j.find(KeyWorkingDirectory);  it != j.end()) {
        it->get_to(p.workingDirectory);
    }
    if (auto it = j.find(KeyTags);  it != j.end()) {
        it->get_to(p.tags);
    }
    if (auto it = j.find(KeyDescription);  it != j.end()) {
        it->get_to(p.description);
    }
    if (auto it = j.find(KeyForwardMessages);  it != j.end()) {
        it->get_to(p.shouldForwardMessages);
    }
    if (auto it = j.find(KeyAutoRestart);  it != j.end()) {
        it->get_to(p.shouldAutoRestart);
    }
    if (auto it = j.find(KeyEnabled);  it != j.end()) {
        it->get_to(p.isEnabled);
    }
    if (auto it = j.find(KeyDelay);  it != j.end()) {
        const unsigned int delay = it->get<unsigned int>();
        p.delay = std::chrono::milliseconds(delay);
    }
    if (auto it = j.find(KeyPreStart);  it != j.end()) {
        it->get_to(p.preStart);
    }
    if (auto it = j.find(KeyPreStartNode);  it != j.end()) {
        it->get_to(p.preStartNode);
    }
    if (auto it = j.find(KeyConfigurations);  it != j.end()) {
        it->get_to(p.configurations);
    }
    else {
        // There always has to be at least a default configuration
        p.configurations.push_back({ Program::Configuration::ID(0), "Default", "", "" });
    }

    if (auto it = j.find(KeyNodes);  it != j.end()) {
        it->get_to(p.nodes);
    }

    if (auto it = j.find(KeyFavorites);  it != j.end()) {
        it->get_to(p.favorites);
    }

    // For backwards-compatibility with v1, we still support the option to provide the
    // clusters as an array of strings, in which case we have to manually wrap them
    nlohmann::json::array_t it = j.at(KeyClusters);
    if (!it.empty()) {
        if (it[0].is_object()) {
            j.at(KeyClusters).get_to(p.clusters);
        }
        else {
            std::vector<std::string> clusters;
            j.at(KeyClusters).get_to(clusters);
            for (std::string& cluster : clusters) {
                p.clusters.push_back({ .name = std::move(cluster) });
            }
        }
    }
}

void to_json(nlohmann::json& j, const Program& p) {
    j[common::KeyVersion] = config::ProgramFileVersion;
    j[KeyName] = p.name;
    j[KeyExecutable] = p.executable;
    if (p.commandlineParameters != Program().commandlineParameters) {
        j[KeyCommandlineParameters] = p.commandlineParameters;
    }
    if (p.workingDirectory != Program().workingDirectory) {
        j[KeyWorkingDirectory] = p.workingDirectory;
    }
    if (p.tags != Program().tags) {
        j[KeyTags] = p.tags;
    }
    if (p.description != Program().description) {
        j[KeyDescription] = p.description;
    }
    if (p.shouldForwardMessages != Program().shouldForwardMessages) {
        j[KeyForwardMessages] = p.shouldForwardMessages;
    }
    if (p.shouldAutoRestart != Program().shouldAutoRestart) {
        j[KeyAutoRestart] = p.shouldAutoRestart;
    }
    if (p.isEnabled != Program().isEnabled) {
        j[KeyEnabled] = p.isEnabled;
    }
    if (p.delay != Program().delay && p.delay.has_value() ) {
        j[KeyDelay] = p.delay->count();
    }
    if (p.preStart != Program().preStart) {
        j[KeyPreStart] = p.preStart;
    }
    if (p.preStartNode != Program().preStartNode) {
        j[KeyPreStartNode] = p.preStartNode;
    }
    j[KeyConfigurations] = p.configurations;
    j[KeyClusters] = p.clusters;
    if (p.nodes != Program().nodes) {
        j[KeyNodes] = p.nodes;
    }
    if (p.favorites != Program().favorites) {
        j[KeyFavorites] = p.favorites;
    }
}

namespace {
    constexpr std::string_view ExtensionJson = ".json";
    constexpr std::string_view ExtensionLua = ".lua";

    Program programFromJson(const nlohmann::json& j,
                    const std::optional<nlohmann::json_schema::json_validator>& validator)
    {
        if (validator.has_value()) {
            validation::ErrorHandler err;
            validator->validate(j, err);
            if (err) {
                throw validation::JsonError(std::move(err));
            }
        }

        try {
            return j.get<Program>();
        }
        catch (const nlohmann::json::exception& e) {
            // Turn the JSON library's errors into the same type of error that all other
            // loading problems have
            throw std::runtime_error(e.what());
        }
    }

    std::vector<Program> loadProgramsFromLua(const std::filesystem::path& file,
                    const std::optional<nlohmann::json_schema::json_validator>& validator)
    {
        const nlohmann::json res = common::runLuaScript(file);

        if (res.is_object()) {
            // The script returned a single program
            return { programFromJson(res, validator) };
        }

        // Otherwise, the script returned a list of programs
        assert(res.is_array());
        std::vector<Program> programs;
        programs.reserve(res.size());
        for (std::size_t i = 0; i < res.size(); i++) {
            const nlohmann::json& entry = res[i];
            try {
                programs.push_back(programFromJson(entry, validator));
            }
            catch (const std::runtime_error& e) {
                // Mention which of the programs is the faulty one. The scripts use Lua's
                // 1-based indexing, so we do the same here
                std::string name;
                if (auto it = entry.find(KeyName);
                    entry.is_object() && it != entry.end() && it->is_string())
                {
                    name = std::format(" ('{}')", it->get<std::string>());
                }
                throw std::runtime_error(std::format(
                    "Program #{}{}: {}", i + 1, name, e.what()
                ));
            }
        }
        return programs;
    }
} // namespace

bool isProgramFile(const std::filesystem::path& file) {
    const std::filesystem::path extension = file.extension();
    return extension == ExtensionJson || extension == ExtensionLua;
}

std::vector<Program> loadProgramsFromFile(const std::filesystem::path& file,
                    const std::optional<nlohmann::json_schema::json_validator>& validator)
{
    const std::filesystem::path extension = file.extension();
    if (extension == ExtensionJson) {
        return { common::loadFromJson<Program>(file.string(), validator) };
    }
    else if (extension == ExtensionLua) {
        return loadProgramsFromLua(file, validator);
    }
    else {
        throw std::runtime_error(std::format(
            "Unsupported file type '{}'. Programs can only be loaded from '{}' or '{}' "
            "files", extension.string(), ExtensionJson, ExtensionLua
        ));
    }
}

std::pair<std::vector<Program>, bool> loadProgramsFromDirectory(
                                                               std::string_view directory)
{
    namespace fs = std::filesystem;
    if (!fs::is_directory(directory)) {
        throw std::runtime_error(std::format("Could not find directory '{}'", directory));
    }

    const std::optional<nlohmann::json_schema::json_validator> validator =
        validation::loadValidator(":/schema/config/program.schema.json");

    std::pair<std::vector<Program>, bool> res = { {}, true };
    for (const fs::directory_entry& p : fs::recursive_directory_iterator(directory)) {
        if (!p.is_regular_file() || !isProgramFile(p.path())) {
            continue;
        }

        const std::string file = p.path().string();
        ::Log("Status", std::format("Loading file '{}'", file));
        try {
            std::vector<Program> programs = loadProgramsFromFile(p.path(), validator);
            res.first.insert(
                res.first.end(),
                std::make_move_iterator(programs.begin()),
                std::make_move_iterator(programs.end())
            );
        }
        catch (const std::exception& e) {
            // We catch all exceptions here as a JSON file with a syntax error raises an
            // exception that is not derived from std::runtime_error
            ::Log("Error", std::format("Failed to load file '{}': {}", file, e.what()));
            res.second = false;
        }
    }

    // Inject the unique identifiers into the nodes
    int programId = 0;
    for (Program& program : res.first) {
        program.id = programId;
        programId++;

        int configurationId = 0;
        for (Program::Configuration& conf : program.configurations) {
            conf.id = configurationId;
            configurationId++;
        }
    }

    return res;
}
