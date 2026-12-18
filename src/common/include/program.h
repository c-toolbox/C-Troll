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

#ifndef __COMMON__PROGRAM_H__
#define __COMMON__PROGRAM_H__

#include "cluster.h"
#include "typedid.h"
#include <nlohmann/json.hpp>
#include <nlohmann/json-schema.hpp>
#include <chrono>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct Program {
    /// The values of templates, keyed by the name of the template
    using TemplateValues = std::map<std::string, std::string>;

    struct Configuration {
        using ID = TypedId<struct ConfigurationTag>;

        bool operator==(const Configuration& rhs) const noexcept = default;
        
        /// Unique identifier of the configuration
        ID id{ -1 };

        /// User-facing name of the configuration
        std::string name;

        /// Commandline parameters that are associated with the configuration
        std::string parameters;

        /// A user-friendly description that better identifies this configuration
        std::string description;
    };

    struct Cluster {
        bool operator==(const Cluster& rhs) const noexcept = default;
        
        /// The name of the cluster
        std::string name;

        /// The commandline arguments that are specific for this cluster
        std::string parameters;
    };

    struct NodeParameters {
        bool operator==(const NodeParameters& rhs) const noexcept = default;

        /// The name of the node
        std::string name;

        /// The commandline arguments that are specific for this node
        std::string parameters;
    };

    struct Favorite {
        bool operator==(const Favorite& rhs) const noexcept = default;

        /// The name of the cluster on which this favorite starts the Program
        std::string cluster;

        /// The name of the configuration with which this favorite starts the Program
        std::string configuration;

        /// The user-facing name that is shown on the button on the Favorites tab. If
        /// this is empty, the name of the Program is used instead
        std::string name;

        /// The values for the Program's templates with which this favorite starts the
        /// Program, keyed by the name of the template. Templates that are not listed
        /// here use their default value
        TemplateValues templateValues;
    };

    /// A template describes a placeholder `<name>` that can be used in any of the
    /// commandline parameters. The user picks one of the files in a directory as the
    /// value that replaces the placeholder when the Program is started
    struct Template {
        bool operator==(const Template& rhs) const noexcept = default;

        /// The directory whose files are offered as the values for this template
        std::string path;

        /// The user-facing name that is shown in C-Troll. If this is empty, the name of
        /// the template, which is used in the placeholder, is shown instead
        std::string displayName;

        /// The value that is selected unless the user picks a different one. It has to
        /// be in the same form as the values that are offered, so it is affected by
        /// `useRelative` and `useExtension`
        std::string defaultValue;

        /// If this is `true`, the values are the paths of the files relative to `path`
        /// and the files in all subdirectories are offered as well. Otherwise, the values
        /// are absolute paths and only the files directly in `path` are offered
        bool useRelative = true;

        /// If this is `false`, the file extension is removed from the values
        bool useExtension = true;

        /// An optional wildcard pattern, such as `*.profile`, that the names of the files
        /// have to match to be offered. If this is empty, all files are offered
        std::string filter;
    };

    using ID = TypedId<struct ProgramTag>;

    bool operator==(const Program& rhs) const noexcept = default;
    
    /// A unique identifier
    ID id = ID(-1);
    /// A human readable name for this Program
    std::string name;
    /// The full path to the executable
    std::string executable;
    /// A fixed set of commandline parameters
    std::string commandlineParameters;
    /// The current working directory from which the Program is started
    std::string workingDirectory;
    /// If this is set to `true`, child processes will forward the Std and error streams
    bool shouldForwardMessages = false;
    /// If this is set to `true` the program will automatically restart if it crashes
    bool shouldAutoRestart = false;
    /// A flag showing whether this Program is enabled or disabled
    bool isEnabled = true;
    /// An optional delay that is introduced between startup of individual instances
    std::optional<std::chrono::milliseconds> delay;
    /// An optional application that gets executed on the C-Troll computer before this
    /// program is started
    std::string preStart;
    /// An optional application that gets executed on each node of the cluster before this
    /// program is started on that node. Each node only waits for its own script
    std::string preStartNode;
    /// A list of tags that are associated with this Program
    std::vector<std::string> tags;
    /// A user-friendly description that potentially better identifies the whole program
    std::string description;
    /// List of all configurations
    std::vector<Configuration> configurations;
    /// List of all clusters
    std::vector<Cluster> clusters;
    /// Optional list of node-specific commandline parameters
    std::vector<NodeParameters> nodes;
    /// Optional list of cluster+configuration combinations shown on the Favorites tab
    std::vector<Favorite> favorites;
    /// Optional templates that can be used in the commandline parameters, keyed by the
    /// name that is used in the placeholder
    std::map<std::string, Template> templates;
};

/**
 * Returns whether \p name can be used as the name of a template, which means that it
 * consists only of letters, digits, and underscores, and doesn't start with a digit.
 */
bool isValidTemplateName(std::string_view name);

/**
 * Returns the values that can be chosen for the template \p t, which are derived from the
 * files in the template's directory. The values are sorted and use `/` as the separator.
 * If the directory does not exist, an empty list is returned.
 */
std::vector<std::string> templateOptions(const Program::Template& t);

/**
 * Returns the user-facing name of the template \p name of the program \p p, which is
 * the template's display name if it has one and \p name otherwise.
 */
std::string templateDisplayName(const Program& p, const std::string& name);

/**
 * Returns the values for all of the templates of the program \p p. The value for a
 * template is taken from \p chosen if it contains the template and is the template's
 * default value otherwise. Entries in \p chosen for which \p p doesn't have a template
 * are ignored.
 */
Program::TemplateValues templateValues(const Program& p,
    const Program::TemplateValues& chosen = {});

/**
 * Replaces each placeholder `<name>` in \p parameters, for which \p values contains the
 * key `name`, with the corresponding value. Everything else is left untouched.
 */
std::string resolveTemplates(std::string_view parameters,
    const Program::TemplateValues& values);

/**
 * Returns the names of all placeholders `<name>` in \p parameters, in the order in which
 * they occur. A name occurs once for each of its placeholders.
 */
std::vector<std::string> templatePlaceholders(std::string_view parameters);

/**
 * Returns whether \p file has the extension of a file that describes Programs, which are
 * JSON files (`.json`) and Lua scripts (`.lua`).
 */
bool isProgramFile(const std::filesystem::path& file);

/**
 * Loads all Programs that are described in \p file. A JSON file (`.json`) describes a
 * single Program. A Lua script (`.lua`) is executed and returns either a single table
 * that describes one Program, or a list of such tables. The tables use the same keys as
 * the JSON files. Every Program is checked against the \p validator, if one is provided.
 * If any of the Programs in \p file is invalid, none of them are loaded.
 *
 * The returned Programs do not have their identifiers set yet.
 *
 * \param file The path to the JSON file or Lua script
 * \param validator The validator that every Program description is checked against
 * \return The Programs described in \p file
 *
 * \throw std::runtime_error If the file cannot be loaded or any Program is invalid
 */
std::vector<Program> loadProgramsFromFile(const std::filesystem::path& file,
    const std::optional<nlohmann::json_schema::json_validator>& validator = std::nullopt);

/**
 * Loads all Programs from the JSON files and Lua scripts in \p directory and all of its
 * subdirectories and assigns them unique identifiers. Files that fail to load are skipped
 * and their errors are logged.
 *
 * \param directory The directory that contains the Program files
 * \return The loaded Programs and whether all of the files were loaded successfully
 *
 * \throw std::runtime_error If \p directory does not exist
 */
std::pair<std::vector<Program>, bool> loadProgramsFromDirectory(
    std::string_view directory);

void from_json(const nlohmann::json& j, Program& p);
void to_json(nlohmann::json& j, const Program& p);

//bool operator==(const Program::Cluster& lhs, const Program::Cluster& rhs);

#endif // __COMMON__PROGRAM_H__
