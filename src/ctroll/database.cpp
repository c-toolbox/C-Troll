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

#include "database.h"

#include <jsonvalidation.h>
#include <logging.h>
#include <QObject>
#include <algorithm>
#include <format>
#include <map>
#include <random>
#include <set>
#include <string_view>

namespace {
    std::vector<std::unique_ptr<Cluster>> gClusters;
    std::vector<std::unique_ptr<Node>> gNodes;
    std::vector<std::unique_ptr<Program>> gPrograms;
    std::vector<std::unique_ptr<ctroll::Process>> gProcesses;

    std::set<std::string> gTags;

    std::vector<ctroll::Color> gTagColors;

    std::size_t gDataHash = 0;
} // namespace

namespace ctroll::data {

std::vector<const Cluster*> clusters() {
    std::vector<const Cluster*> clusters;
    for (const std::unique_ptr<Cluster>& c : gClusters) {
        assert(c.get());
        clusters.push_back(c.get());
    }
    return clusters;
}

std::vector<const Node*> nodes() {
    std::vector<const Node*> nodes;
    for (const std::unique_ptr<Node>& n : gNodes) {
        assert(n.get());
        nodes.push_back(n.get());
    }
    return nodes;
}

std::vector<const Program*> programs() {
    std::vector<const Program*> programs;
    for (const std::unique_ptr<Program>& p : gPrograms) {
        assert(p.get());
        if (p->isEnabled) {
            programs.push_back(p.get());
        }
    }
    return programs;
}

std::vector<const Process*> processes() {
    std::vector<const Process*> processes;
    for (const std::unique_ptr<Process>& p : gProcesses) {
        assert(p.get());
        processes.push_back(p.get());
    }
    return processes;
}

std::set<std::string> tags() {
    return gTags;
}


//////////////////////////////////////////////////////////////////////////////////////////


const Cluster* findCluster(Cluster::ID id) {
    const auto it = std::ranges::find(gClusters, id, &Cluster::id);
    return it != gClusters.end() ? it->get() : nullptr;
}

const Cluster* findCluster(std::string_view name) {
    const auto it = std::ranges::find(gClusters, name, &Cluster::name);
    return it != gClusters.end() ? it->get() : nullptr;
}

std::vector<const Cluster*> findClustersForProgram(const Program& program) {
    std::vector<const Cluster*> clusters;
    for (const Program::Cluster& cluster: program.clusters) {
        const Cluster* c = findCluster(cluster.name);
        assert(c);
        clusters.push_back(c);
    }
    return clusters;
}

std::vector<const Cluster*> findClusterForNode(const Node& node) {
    std::vector<const Cluster*> clusters;
    for (const std::unique_ptr<Cluster>& cluster : gClusters) {
        if (std::ranges::find(cluster->nodes, node.name) != cluster->nodes.end()) {
            clusters.push_back(cluster.get());
        }
    }
    return clusters;
}

const Node* findNode(Node::ID id) {
    const auto it = std::ranges::find(gNodes, id, &Node::id);
    return it != gNodes.end() ? it->get() : nullptr;
}

const Node* findNode(std::string_view name) {
    const auto it = std::ranges::find(gNodes, name, &Node::name);
    return it != gNodes.end() ? it->get() : nullptr;
}

std::vector<const Node*> findNodesForCluster(const Cluster& cluster) {
    std::vector<const Node*> nodes;
    nodes.reserve(cluster.nodes.size());
    for (const std::string& nodeName : cluster.nodes) {
        const Node* node = findNode(nodeName);
        assert(node);
        nodes.push_back(node);
    }
    return nodes;
}

void setNodeConnecting(Node::ID id, bool connected) {
    const auto it = std::ranges::find(gNodes, id, &Node::id);
    if (it != gNodes.end()) {
        (*it)->isConnecting = connected;
    }
}

void setNodeConnected(Node::ID id, bool connected) {
    const auto it = std::ranges::find(gNodes, id, &Node::id);
    if (it != gNodes.end()) {
        (*it)->isConnected = connected;
    }
}

void setNodeRejected(Node::ID id, bool rejected) {
    const auto it = std::ranges::find(gNodes, id, &Node::id);
    if (it != gNodes.end()) {
        (*it)->isRejected = rejected;
    }
}

void setNodeDisconnecting(Node::ID id) {
    const auto it = std::ranges::find(gNodes, id, &Node::id);
    if (it != gNodes.end()) {
        (*it)->isConnecting = false;
        (*it)->isConnected = false;
    }
}
const Program* findProgram(Program::ID id) {
    const auto it = std::ranges::find(gPrograms, id, &Program::id);
    return it != gPrograms.end() ? it->get() : nullptr;
}

const Program* findProgram(std::string_view name) {
    const auto it = std::ranges::find(gPrograms, name, &Program::name);
    return it != gPrograms.end() ? it->get() : nullptr;
}

const Program::Configuration* findConfigurationForProgram(const Program& program,
                                                          Program::Configuration::ID id)
{
    const auto it = std::ranges::find(
        program.configurations, id, &Program::Configuration::id
    );
    return it != program.configurations.end() ? &(*it) : nullptr;
}

const Program::Configuration* findConfigurationForProgram(const Program& program,
                                                          std::string_view name)
{
    const auto it = std::ranges::find(
        program.configurations, name, &Program::Configuration::name
    );
    return it != program.configurations.end() ? &(*it) : nullptr;
}

bool hasTag(Program::ID id, const std::vector<std::string>& tags) {
    assert(!tags.empty());
    const Program* program = findProgram(id);

    return std::ranges::all_of(
        tags,
        [program](const std::string& tag) {
            return std::ranges::find(program->tags, tag) != program->tags.end();
        }
    );
}

const Process* findProcess(Process::ID id) {
    const auto it = std::ranges::find(gProcesses, id, &Process::id);
    return it != gProcesses.end() ? it->get() : nullptr;
}

void addProcess(std::unique_ptr<Process> process) {
    gProcesses.push_back(std::move(process));
}

void setProcessStatus(Process::ID id, common::ProcessStatusMessage::Status status) {
    const auto it = std::ranges::find(gProcesses, id, &Process::id);
    if (it != gProcesses.end()) {
        (*it)->status = status;
    }
}

Color colorForTag(std::string_view tag) {
    // It doesn't make sense if someone requests the color for an empty tag
    assert(!tag.empty());

    // First check if we have a dedicated color for this tag
    auto it = std::ranges::find(gTagColors, tag, &Color::tag);

    if (it != gTagColors.end()) {
        // If we do, great, and we return it
        return *it;
    }
    else {
        // Otherwise we pick the first without a tag
        for (Color& c : gTagColors) {
            if (c.tag.empty()) {
                c.tag = tag;
                return c;
            }
        }

        // If we got this far, there was no tag specified;  if we are debugging, we make
        // the colors white, otherwise we pick a random color
#ifdef QT_DEBUG
        Color res = {
            .r = 255,
            .g = 255,
            .b = 255
        };
        return res;
#else // QT_DEBUG
        std::random_device rd;
        std::uniform_int_distribution<int> dist(0, 255);
        Color res = {
            .r = dist(rd),
            .g = dist(rd),
            .b = dist(rd)
        };
        return res;
#endif // QT_DEBUG
    }
}

void setTagColors(std::vector<Color> colors) {
    // This function should only be called once, so if the colors are already filled,
    // something went wrong
    assert(gTagColors.empty());
    gTagColors = std::move(colors);
}

} // namespace ctroll::data


//////////////////////////////////////////////////////////////////////////////////////////


namespace {
    // The data that is loaded from disk before it replaces the currently loaded data
    struct Data {
        std::vector<Node> nodes;
        std::vector<Cluster> clusters;
        std::vector<Program> programs;
    };

    // The identifiers are handed out by name and a name keeps its identifier for as long
    // as the application is running. The Trays refer to Programs, configurations,
    // Clusters, and Nodes only by these identifiers, so the processes that are running
    // remain associated with the correct objects when the data files are reloaded. A name
    // that disappears and comes back later, for example when a file is renamed, also gets
    // its previous identifier back
    using IdMap = std::map<std::string, int, std::less<>>;
    IdMap gNodeIds;
    IdMap gClusterIds;
    IdMap gProgramIds;
    // The configuration names are only unique within the same Program
    std::map<std::string, IdMap, std::less<>> gConfigurationIds;

    int idForName(IdMap& ids, const std::string& name) {
        // The identifiers are consecutive, so the next one is the current number of names
        const int nextId = static_cast<int>(ids.size());
        return ids.try_emplace(name, nextId).first->second;
    }

    // Loads all data files and checks that the files refer to each other correctly. The
    // second value is `false` if any of the files could not be loaded
    std::pair<Data, bool> loadFromDisk(std::string_view programPath,
                                       std::string_view clusterPath,
                                       std::string_view nodePath)
    {
        Data data;
        bool loadingSucceeded = true;

        //
        //  Nodes
        //
        try {
            std::pair<std::vector<Node>, bool> res = loadNodesFromDirectory(nodePath);
            data.nodes = std::move(res.first);
            loadingSucceeded &= res.second;
        }
        catch (const std::runtime_error& e) {
            ::Log("Error", std::format("Error loading nodes: {}", e.what()));
            loadingSucceeded = false;
        }

        auto hasNode = [&data](const std::string& name) {
            return std::ranges::find(data.nodes, name, &Node::name) != data.nodes.end();
        };


        //
        //  Clusters
        //
        try {
            std::pair<std::vector<Cluster>, bool> res = loadClustersFromDirectory(
                clusterPath
            );
            data.clusters = std::move(res.first);
            loadingSucceeded &= res.second;
        }
        catch (const std::runtime_error& e) {
            ::Log("Error", std::format("Error loading clusters: {}", e.what()));
            loadingSucceeded = false;
        }

        // Check for duplicates. The clusters themselves stay in the order in which they
        // were loaded, which determines their identifiers
        {
            std::vector<std::string> names;
            std::ranges::transform(
                data.clusters, std::back_inserter(names), &Cluster::name
            );
            std::ranges::sort(names);
            const auto it = std::ranges::adjacent_find(names);
            if (it != names.end()) {
                throw std::runtime_error(std::format(
                    "Duplicate cluster name '{}' found", *it
                ));
            }
        }

        for (const Cluster& cluster : data.clusters) {
            for (const std::string& node : cluster.nodes) {
                if (!hasNode(node)) {
                    throw std::runtime_error(std::format(
                        "Could not find node with name {}", node
                    ));
                }
            }
        }

        auto hasCluster = [&data](const std::string& name) {
            const auto it = std::ranges::find(data.clusters, name, &Cluster::name);
            return it != data.clusters.end();
        };


        //
        //  Programs
        //
        std::vector<Program> programs;
        try {
            std::pair<std::vector<Program>, bool> r = loadProgramsFromDirectory(
                programPath
            );
            programs = std::move(r.first);
            loadingSucceeded &= r.second;
        }
        catch (const std::runtime_error& e) {
            ::Log("Error", std::format("Error loading programs: {}", e.what()));
            loadingSucceeded = false;
        }

        // Programs are looked up by their name, so the names have to be unique. Lua
        // scripts can create many programs at once, so it's easy to accidentally reuse a
        // name there
        std::set<std::string> names;
        for (Program& program : programs) {
            const bool isNew = names.insert(program.name).second;
            if (isNew) {
                data.programs.push_back(std::move(program));
            }
            else {
                ::Log(
                    "Error",
                    std::format(
                        "Duplicate program name '{}' found. Only the first program with "
                        "this name is used", program.name
                    )
                );
                loadingSucceeded = false;
            }
        }

        for (const Program& program : data.programs) {
            for (const Program::Cluster& cluster : program.clusters) {
                if (!hasCluster(cluster.name)) {
                    throw std::runtime_error(std::format(
                        "Could not find cluster '{}'", cluster.name
                    ));
                }
            }
            for (const Program::NodeParameters& node : program.nodes) {
                if (!hasNode(node.name)) {
                    throw std::runtime_error(std::format(
                        "Could not find node '{}'", node.name
                    ));
                }
            }
            for (const Program::Favorite& favorite : program.favorites) {
                const bool hasClusterInProgram = std::ranges::any_of(
                    program.clusters,
                    [&favorite](const Program::Cluster& c) {
                        return c.name == favorite.cluster;
                    }
                );
                if (!hasClusterInProgram) {
                    throw std::runtime_error(std::format(
                        "Favorite of program '{}' refers to cluster '{}' which is not "
                        "one of the clusters of that program",
                        program.name, favorite.cluster
                    ));
                }

                const bool hasConfiguration = std::ranges::any_of(
                    program.configurations,
                    [&favorite](const Program::Configuration& c) {
                        return c.name == favorite.configuration;
                    }
                );
                if (!hasConfiguration) {
                    throw std::runtime_error(std::format(
                        "Favorite of program '{}' refers to configuration '{}' which is "
                        "not one of the configurations of that program",
                        program.name, favorite.configuration
                    ));
                }

                for (const auto& [name, value] : favorite.templateValues) {
                    if (!program.templates.contains(name)) {
                        throw std::runtime_error(std::format(
                            "Favorite of program '{}' refers to template '{}' which is "
                            "not one of the templates of that program",
                            program.name, name
                        ));
                    }
                }
            }

            // Placeholders that don't refer to a template are passed on unchanged, which
            // is most likely a typo in the name of the template
            std::vector<std::string_view> parameters = { program.commandlineParameters };
            for (const Program::Configuration& conf : program.configurations) {
                parameters.push_back(conf.parameters);
            }
            for (const Program::Cluster& cluster : program.clusters) {
                parameters.push_back(cluster.parameters);
            }
            for (const Program::NodeParameters& node : program.nodes) {
                parameters.push_back(node.parameters);
            }
            std::set<std::string> unknown;
            for (std::string_view params : parameters) {
                for (std::string& name : templatePlaceholders(params)) {
                    if (!program.templates.contains(name)) {
                        unknown.insert(std::move(name));
                    }
                }
            }
            for (const std::string& name : unknown) {
                ::Log(
                    "Warning",
                    std::format(
                        "Program '{}' uses the placeholder <{}> but has no template with "
                        "that name, so it is passed on unchanged", program.name, name
                    )
                );
            }
        }

        return { std::move(data), loadingSucceeded };
    }

    std::size_t calculateDataHash() {
        std::size_t hash = 0;

        auto addHash = [&hash](std::size_t rhs) {
            // Based on boost:hash_combine (Golden Ratio Hashing)
            // The Art of Computer Programming: Volume 3: Sorting and Searching

            // Unfortunately, sqrt is not constexpr (it will be in CPP26), so:
            // constexpr double phi = (std::sqrt(5) - 1.0) / 2.0;
            // constexpr double salt = round(phi * std::numeric_limits<uint_32>::max());
            // constexpr uint32_t hashConstant = static_cast<uint32_t>(salt);
            constexpr uint32_t hashConstant = 0x9e3779b9;

            hash ^= rhs + hashConstant + (hash << 6) + (hash >> 2);
        };

        // Clusters
        for (const std::unique_ptr<Cluster>& cluster : gClusters) {
            addHash(std::hash<int>()(cluster->id.v));
            addHash(std::hash<std::string>()(cluster->name));
            addHash(std::hash<bool>()(cluster->isEnabled));
            for (const std::string& nodeName : cluster->nodes) {
                const Node* node = ctroll::data::findNode(nodeName);
                addHash(std::hash<int>()(node->id.v));
            }
        }

        // Nodes. The connection status is not part of the hash as it is not part of the
        // data files and changes while the application is running
        for (const std::unique_ptr<Node>& node : gNodes) {
            addHash(std::hash<int>()(node->id.v));
            addHash(std::hash<std::string>()(node->name));
            addHash(std::hash<std::string>()(node->ipAddress));
            addHash(std::hash<int>()(node->port));
        }

        // Programs
        for (const std::unique_ptr<Program>& program : gPrograms) {
            addHash(std::hash<int>()(program->id.v));
            addHash(std::hash<std::string>()(program->name));
            addHash(std::hash<std::string>()(program->executable));
            addHash(std::hash<std::string>()(program->commandlineParameters));
            addHash(std::hash<std::string>()(program->workingDirectory));
            for (const std::string& tag : program->tags) {
                addHash(std::hash<std::string>()(tag));
            }
            for (const Program::Configuration& conf : program->configurations) {
                addHash(std::hash<int>()(conf.id.v));
                addHash(std::hash<std::string>()(conf.name));
                addHash(std::hash<std::string>()(conf.parameters));
            }
            for (const Program::Cluster& cluster : program->clusters) {
                const Cluster* c = ctroll::data::findCluster(cluster.name);
                addHash(std::hash<int>()(c->id.v));
                addHash(std::hash<std::string>()(cluster.parameters));
            }
            for (const Program::NodeParameters& node : program->nodes) {
                addHash(std::hash<std::string>()(node.name));
                addHash(std::hash<std::string>()(node.parameters));
            }
            for (const auto& [name, t] : program->templates) {
                addHash(std::hash<std::string>()(name));
                addHash(std::hash<std::string>()(t.path));
                addHash(std::hash<std::string>()(t.displayName));
                addHash(std::hash<std::string>()(t.defaultValue));
                addHash(std::hash<bool>()(t.useRelative));
                addHash(std::hash<bool>()(t.useExtension));
                addHash(std::hash<std::string>()(t.filter));
            }
        }

        return hash;
    }

    // Replaces the currently loaded data with the provided data. The Processes are kept
    // as they refer to the data only through identifiers, which remain stable
    void replaceData(Data data) {
        //
        //  Nodes
        //
        for (Node& node : data.nodes) {
            node.id = idForName(gNodeIds, node.name);

            // The connection to the Tray of a Node is kept open if its address did not
            // change, so the Node keeps its connection status as well
            const Node* previous = ctroll::data::findNode(node.name);
            if (previous && previous->ipAddress == node.ipAddress &&
                previous->port == node.port)
            {
                node.isConnecting = previous->isConnecting;
                node.isConnected = previous->isConnected;
                node.isRejected = previous->isRejected;
            }
        }

        gNodes.clear();
        for (Node& node : data.nodes) {
            gNodes.push_back(std::make_unique<Node>(std::move(node)));
        }


        //
        //  Clusters
        //
        for (Cluster& cluster : data.clusters) {
            cluster.id = idForName(gClusterIds, cluster.name);
        }
        std::ranges::sort(data.clusters, {}, &Cluster::name);

        gClusters.clear();
        for (Cluster& cluster : data.clusters) {
            gClusters.push_back(std::make_unique<Cluster>(std::move(cluster)));
        }


        //
        //  Programs
        //
        gPrograms.clear();
        gTags.clear();
        for (Program& program : data.programs) {
            program.id = idForName(gProgramIds, program.name);

            IdMap& configurationIds = gConfigurationIds[program.name];
            // A Program might contain the same configuration name multiple times, which
            // still have to get different identifiers
            std::map<std::string, int> occurrences;
            for (Program::Configuration& conf : program.configurations) {
                const int n = occurrences[conf.name]++;
                const std::string key =
                    n == 0 ? conf.name : std::format("{}\n{}", conf.name, n);
                conf.id = idForName(configurationIds, key);
            }

            for (const std::string& tag : program.tags) {
                gTags.insert(tag);
            }

            gPrograms.push_back(std::make_unique<Program>(std::move(program)));
        }

        gDataHash = calculateDataHash();
    }
} // namespace

namespace ctroll::data {

bool loadData(std::string_view programPath, std::string_view clusterPath,
              std::string_view nodePath)
{
    auto [data, loadingSucceeded] = loadFromDisk(programPath, clusterPath, nodePath);
    replaceData(std::move(data));
    return loadingSucceeded;
}

void reloadData(std::string_view programPath, std::string_view clusterPath,
                std::string_view nodePath)
{
    auto [data, loadingSucceeded] = loadFromDisk(programPath, clusterPath, nodePath);
    if (!loadingSucceeded) {
        throw std::runtime_error(
            "Not all data files could be loaded, inspect the Log for detailed information"
        );
    }
    replaceData(std::move(data));
}

std::size_t dataHash() {
    return gDataHash;
}

} // namespace ctroll::data
