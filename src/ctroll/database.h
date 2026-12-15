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

#ifndef __CTROLL__DATABASE_H__
#define __CTROLL__DATABASE_H__

#include "cluster.h"
#include "color.h"
#include "node.h"
#include "process.h"
#include "program.h"
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace ctroll::data {

[[nodiscard]] std::vector<const Cluster*> clusters();
[[nodiscard]] std::vector<const Node*> nodes();
[[nodiscard]] std::vector<const Program*> programs();
[[nodiscard]] std::vector<const Process*> processes();
[[nodiscard]] std::set<std::string> tags();

[[nodiscard]] const Cluster* findCluster(Cluster::ID id);
[[nodiscard]] const Cluster* findCluster(std::string_view name);
[[nodiscard]] std::vector<const Cluster*> findClustersForProgram(const Program& program);
[[nodiscard]] std::vector<const Cluster*> findClusterForNode(const Node& node);

[[nodiscard]] const Node* findNode(Node::ID id);
[[nodiscard]] const Node* findNode(std::string_view name);
[[nodiscard]] std::vector<const Node*> findNodesForCluster(const Cluster& cluster);
void setNodeConnecting(Node::ID id, bool connected);
void setNodeConnected(Node::ID id, bool connected);
void setNodeRejected(Node::ID id, bool rejected);
void setNodeDisconnecting(Node::ID id);

[[nodiscard]] const Program* findProgram(Program::ID id);
[[nodiscard]] const Program* findProgram(std::string_view name);

[[nodiscard]] const Program::Configuration* findConfigurationForProgram(
    const Program& program, Program::Configuration::ID id);
[[nodiscard]] const Program::Configuration* findConfigurationForProgram(
    const Program& program, std::string_view name);

[[nodiscard]] bool hasTag(Program::ID id, const std::vector<std::string>& tags);

[[nodiscard]] const Process* findProcess(Process::ID id);
void addProcess(std::unique_ptr<Process> process);
void setProcessStatus(Process::ID id, common::ProcessStatusMessage::Status status);

[[nodiscard]] Color colorForTag(std::string_view tag);
void setTagColors(std::vector<Color> colors);

/**
 * Loads the Programs, Clusters, and Nodes from the provided directories and replaces the
 * currently loaded data with them. Files that cannot be loaded are skipped and their
 * errors are logged.
 *
 * Programs, configurations, Clusters, and Nodes keep their identifier for as long as
 * their name does not change, even if the data is loaded multiple times. The Processes
 * that were started previously refer to these identifiers and thus remain valid.
 *
 * \return `true` if all files were loaded successfully, `false` otherwise
 *
 * \throw std::runtime_error If the files refer to Clusters or Nodes that do not exist.
 *        In that case, the currently loaded data is left unchanged
 */
[[nodiscard]] bool loadData(std::string_view programPath, std::string_view clusterPath,
    std::string_view nodePath);

/**
 * Loads the data in the same way as #loadData, but only replaces the currently loaded
 * data if every file could be loaded successfully. This is used to pick up changes to
 * the files while C-Troll is running, where a file might only be partially written.
 *
 * \throw std::runtime_error If any file could not be loaded or if the files refer to
 *        Clusters or Nodes that do not exist. In that case, the currently loaded data is
 *        left unchanged
 */
void reloadData(std::string_view programPath, std::string_view clusterPath,
    std::string_view nodePath);

[[nodiscard]] std::size_t dataHash();

} // namespace ctroll::data

#endif // __CTROLL__DATABASE_H__
