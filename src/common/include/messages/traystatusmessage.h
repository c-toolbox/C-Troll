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

#ifndef __COMMON__TRAYSTATUSMESSAGE_H__
#define __COMMON__TRAYSTATUSMESSAGE_H__

#include "message.h"

#include <nlohmann/json.hpp>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace common {

struct TrayStatusMessage : public Message {
    static constexpr std::string_view Type = "TrayStatusMessage";

    TrayStatusMessage();
    bool operator==(const TrayStatusMessage& rhs) const noexcept = default;

    struct ProcessInfo {
        bool operator==(const ProcessInfo& rhs) const noexcept = default;
        
        int processId;
        int programId;
        int configurationId;
        int clusterId;
        int nodeId;
        std::size_t dataHash;

        // The executable and its arguments, so that custom programs, which don't refer to
        // a Program, can still be shown. They are empty if the Tray didn't send them
        std::string executable;
        std::string commandlineParameters;

        // The values of the Program's templates with which the process was started, so
        // that it can be restarted with the same values. Empty if the Tray didn't send
        // them
        std::map<std::string, std::string> templateValues;
    };

    std::vector<ProcessInfo> processes;
};

void to_json(nlohmann::json& j, const TrayStatusMessage& m);
void from_json(const nlohmann::json& j, TrayStatusMessage& m);

} // namespace

#endif // __COMMON__TRAYSTATUSMESSAGE_H__
