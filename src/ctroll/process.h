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

#ifndef __CTROLL__PROCESS_H__
#define __CTROLL__PROCESS_H__

#include "messages.h"
#include "node.h"
#include "program.h"
#include "typedid.h"
#include <optional>
#include <string>

namespace ctroll {

struct Process {
    using ID = TypedId<struct ProcessIdTag>;

    Process(Program::ID programId, Program::Configuration::ID configurationId,
        Cluster::ID clusterId, Node::ID NodeId,
        Program::TemplateValues templateValues = {});

    // Explicitely setting the ID;  only use this constructor if you are absolutely sure
    // what you are doing as the process id is used as a unique identifier
    Process(ID id, Program::ID programId, Program::Configuration::ID configurationId,
        Cluster::ID clusterId, Node::ID NodeId,
        Program::TemplateValues templateValues = {});

    /// A custom program is started from an executable that the user entered rather than
    /// from a Program, so it doesn't belong to a Program, configuration, or Cluster
    struct CustomProgram {
        std::string executable;
        std::string arguments;
    };

    // Creates a custom program. Its id has to be negative, so that it can't collide with
    // the ids of the processes that are started from a Program
    Process(ID id, Node::ID nodeId, CustomProgram customProgram);

    const ID id;
    const Program::ID programId;
    const Program::Configuration::ID configurationId;
    const Cluster::ID clusterId;
    const Node::ID nodeId;
    common::ProcessStatusMessage::Status status;

    /// Only set for custom programs
    const std::optional<CustomProgram> customProgram;

    /// The values that were chosen for the Program's templates, keyed by the name of the
    /// template. Templates that are not listed here use their default value
    const Program::TemplateValues templateValues;

    static void setNextIdIfHigher(int id);

private:
    inline static int nextId = 0;
};

// Returns the start command for the provided process or std::nullopt if the process
// refers to a program, configuration, or cluster that does not exist (anymore)
std::optional<common::StartCommandMessage> startProcessCommand(const Process& process);
common::ExitCommandMessage exitProcessCommand(const Process& process);

} // namespace ctroll

#endif // __CTROLL__PROCESS_H__
