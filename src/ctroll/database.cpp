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
#include <random>

namespace {
    std::vector<std::unique_ptr<Cluster>> gClusters;
    std::vector<std::unique_ptr<Node>> gNodes;
    std::vector<std::unique_ptr<Program>> gPrograms;
    std::vector<std::unique_ptr<Process>> gProcesses;

    std::set<std::string> gTags;

    std::vector<Color> gTagColors;

    std::size_t gDataHash = 0;
} // namespace

namespace data {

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
    const auto it = std::find_if(
        gClusters.begin(), gClusters.end(),
        [id](const std::unique_ptr<Cluster>& c) { return c->id == id; }
    );
    return it != gClusters.end() ? it->get() : nullptr;
}

const Cluster* findCluster(std::string_view name) {
    const auto it = std::find_if(
        gClusters.begin(), gClusters.end(),
        [name](const std::unique_ptr<Cluster>& c) { return c->name == name; }
    );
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
        auto i = std::find(cluster->nodes.begin(), cluster->nodes.end(), node.name);
        if (i != cluster->nodes.end()) {
            clusters.push_back(cluster.get());
        }
    }
    return clusters;
}

const Node* findNode(Node::ID id) {
    const auto it = std::find_if(
        gNodes.begin(), gNodes.end(),
        [id](const std::unique_ptr<Node>& n) { return n->id == id; }
    );
    return it != gNodes.end() ? it->get() : nullptr;
}

const Node* findNode(std::string_view name) {
    const auto it = std::find_if(
        gNodes.begin(), gNodes.end(),
        [name](const std::unique_ptr<Node>& n) { return n->name == name; }
    );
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
    const auto it = std::find_if(
        gNodes.begin(), gNodes.end(),
        [id](const std::unique_ptr<Node>& n) { return n->id == id; }
    );
    if (it != gNodes.end()) {
        (*it)->isConnecting = connected;
    }
}

void setNodeConnected(Node::ID id, bool connected) {
    const auto it = std::find_if(
        gNodes.begin(), gNodes.end(),
        [id](const std::unique_ptr<Node>& n) { return n->id == id; }
    );
    if (it != gNodes.end()) {
        (*it)->isConnected = connected;
    }
}

void setNodeRejected(Node::ID id, bool rejected) {
    const auto it = std::find_if(
        gNodes.begin(), gNodes.end(),
        [id](const std::unique_ptr<Node>& n) { return n->id == id; }
    );
    if (it != gNodes.end()) {
        (*it)->isRejected = rejected;
    }
}

void setNodeDisconnecting(Node::ID id) {
    const auto it = std::find_if(
        gNodes.begin(), gNodes.end(),
        [id](const std::unique_ptr<Node>& n) { return n->id == id; }
    );
    if (it != gNodes.end()) {
        (*it)->isConnecting = false;
        (*it)->isConnected = false;
    }
}
const Program* findProgram(Program::ID id) {
    const auto it = std::find_if(
        gPrograms.begin(), gPrograms.end(),
        [id](const std::unique_ptr<Program>& p) { return p->id == id; }
    );
    return it != gPrograms.end() ? it->get() : nullptr;
}

const Program* findProgram(std::string_view name) {
    const auto it = std::find_if(
        gPrograms.begin(), gPrograms.end(),
        [name](const std::unique_ptr<Program>& p) { return p->name == name; }
    );
    return it != gPrograms.end() ? it->get() : nullptr;
}

const Program::Configuration* findConfigurationForProgram(const Program& program,
                                                          Program::Configuration::ID id)
{
    const auto it = std::find_if(
        program.configurations.begin(), program.configurations.end(),
        [id](const Program::Configuration& c) { return c.id == id; }
    );
    return it != program.configurations.end() ? &(*it) : nullptr;
}

const Program::Configuration* findConfigurationForProgram(const Program& program,
                                                          std::string_view name)
{
    const auto it = std::find_if(
        program.configurations.begin(), program.configurations.end(),
        [name](const Program::Configuration& c) { return c.name == name; }
    );
    return it != program.configurations.end() ? &(*it) : nullptr;
}

bool hasTag(Program::ID id, const std::vector<std::string>& tags) {
    assert(!tags.empty());
    const Program* program = findProgram(id);

    bool res = true;
    for (const std::string& tag : tags) {
        const auto it = std::find(program->tags.begin(), program->tags.end(), tag);
        bool foundTag = it != program->tags.end();
        res &= foundTag;
    }
    return res;
}

const Process* findProcess(Process::ID id) {
    const auto it = std::find_if(
        gProcesses.begin(), gProcesses.end(),
        [id](const std::unique_ptr<Process>& p) { return p->id.v == id.v; }
    );
    return it != gProcesses.end() ? it->get() : nullptr;
}

void addProcess(std::unique_ptr<Process> process) {
    gProcesses.push_back(std::move(process));
}

void setProcessStatus(Process::ID id, common::ProcessStatusMessage::Status status) {
    const auto it = std::find_if(
        gProcesses.begin(), gProcesses.end(),
        [id](const std::unique_ptr<Process>& p) { return p->id.v == id.v; }
    );
    if (it != gProcesses.end()) {
        (*it)->status = status;
    }
}

Color colorForTag(std::string_view tag) {
    // It doesn't make sense if someone requests the color for an empty tag
    assert(!tag.empty());

    // First check if we have a dedicated color for this tag
    auto it = std::find_if(
        gTagColors.begin(), gTagColors.end(),
        [tag](const Color& c) { return c.tag == tag; }
    );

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


//////////////////////////////////////////////////////////////////////////////////////////


bool loadData(std::string_view programPath, std::string_view clusterPath,
              std::string_view nodePath)
{
    bool loadingSucceeded = true;

    //
    //  Nodes
    //
    gNodes.clear();

    std::vector<Node> nodes;
    try {
        std::pair<std::vector<Node>, bool> res = loadNodesFromDirectory(nodePath);
        nodes = res.first;
        loadingSucceeded &= res.second;
    }
    catch (const std::runtime_error&) {
        loadingSucceeded = false;
    }

    for (Node& node : nodes) {
        std::unique_ptr<Node> n = std::make_unique<Node>(std::move(node));
        gNodes.push_back(std::move(n));
    }


    //
    //  Clusters
    //
    gClusters.clear();

    std::vector<Cluster> clusters;
    try {
        std::pair<std::vector<Cluster>, bool> res = loadClustersFromDirectory(
            clusterPath
        );
        clusters = res.first;
        loadingSucceeded &= res.second;
    }
    catch (const std::runtime_error&) {
        loadingSucceeded = false;
    }

    // Check for duplicates
    std::sort(
        clusters.begin(), clusters.end(),
        [](const Cluster& lhs, const Cluster& rhs) { return lhs.name < rhs.name; }
    );
    const auto it = std::adjacent_find(
        clusters.begin(), clusters.end(),
        [](const Cluster& lhs, const Cluster& rhs) { return lhs.name == rhs.name; }
    );
    if (it != clusters.end()) {
        throw std::runtime_error(std::format(
            "Duplicate cluster name '{}' found", it->name
        ));
    }

    for (Cluster& cluster : clusters) {
        for (const std::string& node : cluster.nodes) {
            const Node* n = findNode(node);
            if (!n) {
                throw std::runtime_error(std::format(
                    "Could not find node with name {}", node
                ));
            }
        }

        std::unique_ptr<Cluster> c = std::make_unique<Cluster>(std::move(cluster));
        gClusters.push_back(std::move(c));
    }


    //
    //  Programs
    //
    gPrograms.clear();

    std::vector<Program> programs;
    try {
        std::pair<std::vector<Program>, bool> r = loadProgramsFromDirectory(programPath);
        programs = r.first;
        loadingSucceeded &= r.second;
    }
    catch (const std::runtime_error&) {
        loadingSucceeded = false;
    }

    // Programs are looked up by their name, so the names have to be unique. Lua scripts
    // can create many programs at once, so it's easy to accidentally reuse a name there
    {
        std::set<std::string> names;
        std::vector<Program> uniquePrograms;
        uniquePrograms.reserve(programs.size());
        for (Program& program : programs) {
            const bool isNew = names.insert(program.name).second;
            if (isNew) {
                uniquePrograms.push_back(std::move(program));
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
        programs = std::move(uniquePrograms);
    }

    for (Program& program : programs) {
        for (const Program::Cluster& cluster : program.clusters) {
            const Cluster* c = data::findCluster(cluster.name);
            if (!c) {
                throw std::runtime_error(std::format(
                    "Could not find cluster '{}'", cluster.name
                ));
            }
        }
        for (const Program::NodeParameters& node : program.nodes) {
            const Node* n = data::findNode(node.name);
            if (!n) {
                throw std::runtime_error(std::format(
                    "Could not find node '{}'", node.name
                ));
            }
        }
        for (const Program::Favorite& favorite : program.favorites) {
            const bool hasCluster = std::any_of(
                program.clusters.begin(), program.clusters.end(),
                [&favorite](const Program::Cluster& c) {
                    return c.name == favorite.cluster;
                }
            );
            if (!hasCluster) {
                throw std::runtime_error(std::format(
                    "Favorite of program '{}' refers to cluster '{}' which is not one of "
                    "the clusters of that program", program.name, favorite.cluster
                ));
            }

            const bool hasConfiguration = std::any_of(
                program.configurations.begin(), program.configurations.end(),
                [&favorite](const Program::Configuration& c) {
                    return c.name == favorite.configuration;
                }
            );
            if (!hasConfiguration) {
                throw std::runtime_error(std::format(
                    "Favorite of program '{}' refers to configuration '{}' which is not "
                    "one of the configurations of that program",
                    program.name, favorite.configuration
                ));
            }
        }

        std::unique_ptr<Program> p = std::make_unique<Program>(std::move(program));

        for (const std::string& tag : p->tags) {
            gTags.insert(tag);
        }

        gPrograms.push_back(std::move(p));
    }

    // Calculate the hash of all the data that was just loaded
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
            const Node* node = findNode(nodeName);
            addHash(std::hash<int>()(node->id.v));
        }
    }

    // Nodes
    for (const std::unique_ptr<Node>& node : gNodes) {
        addHash(std::hash<int>()(node->id.v));
        addHash(std::hash<std::string>()(node->name));
        addHash(std::hash<std::string>()(node->ipAddress));
        addHash(std::hash<int>()(node->port));
        addHash(std::hash<bool>()(node->isConnected));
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
            const Cluster* c = findCluster(cluster.name);
            addHash(std::hash<int>()(c->id.v));
            addHash(std::hash<std::string>()(cluster.parameters));
        }
        for (const Program::NodeParameters& node : program->nodes) {
            addHash(std::hash<std::string>()(node.name));
            addHash(std::hash<std::string>()(node.parameters));
        }
    }

    gDataHash = hash;

    return loadingSucceeded;
}

std::size_t dataHash() {
    return gDataHash;
}

} // namespace data
