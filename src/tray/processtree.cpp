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

#include "processtree.h"

#include "logging.h"
#include <QProcess>
#include <Windows.h>
#include <algorithm>
#include <cstddef>
#include <format>
#include <vector>

namespace {
    void Log(std::string msg) {
        ::Log("ProcessTree", std::move(msg));
    }

    // The exit code of a process that was terminated. This is the same exit code that
    // QProcess::kill uses, so that QProcess reports these processes as crashed
    constexpr UINT KilledExitCode = 0xf291;
} // namespace

namespace tray {

// The processes of a tree are the processes of a Windows job object. Every process that a
// process of a job object starts is also part of the job object
struct ProcessTree::Job {
    Job() : handle(CreateJobObjectW(nullptr, nullptr)) {}

    ~Job() {
        if (attributes) {
            DeleteProcThreadAttributeList(attributes);
        }
        if (handle) {
            CloseHandle(handle);
        }
    }

    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;

    // The identifiers of all processes in the job that are still running
    std::vector<DWORD> processIds() const {
        // The list of the identifiers is a structure that ends in an array whose size is
        // only known once the number of processes is known, which might change between
        // the calls
        DWORD nProcesses = 16;
        while (true) {
            std::vector<std::byte> buffer = std::vector<std::byte>(
                sizeof(JOBOBJECT_BASIC_PROCESS_ID_LIST) + nProcesses * sizeof(ULONG_PTR)
            );
            auto list = reinterpret_cast<JOBOBJECT_BASIC_PROCESS_ID_LIST*>(buffer.data());
            const BOOL success = QueryInformationJobObject(
                handle,
                JobObjectBasicProcessIdList,
                list,
                static_cast<DWORD>(buffer.size()),
                nullptr
            );
            if (success) {
                std::vector<DWORD> res;
                for (DWORD i = 0; i < list->NumberOfProcessIdsInList; i++) {
                    res.push_back(static_cast<DWORD>(list->ProcessIdList[i]));
                }
                return res;
            }
            if (GetLastError() != ERROR_MORE_DATA) {
                return {};
            }
            nProcesses = std::max(list->NumberOfAssignedProcesses, nProcesses) * 2;
        }
    }

    HANDLE handle = nullptr;

    // The information that is passed to CreateProcess so that the new process starts in
    // this job. It has to stay valid until CreateProcess returns, which is after the
    // QProcess modifier that sets it up has returned
    std::vector<std::byte> attributeStorage;
    LPPROC_THREAD_ATTRIBUTE_LIST attributes = nullptr;
    STARTUPINFOEXW startupInfo = {};
};

ProcessTree::ProcessTree(QProcess& process)
    : _job(std::make_shared<Job>())
{
    if (!_job->handle) {
        // Without a job object, the tree is empty and only the process itself can be
        // ended by its QProcess
        Log(std::format("Could not create job object: error {}", GetLastError()));
        _job = nullptr;
        return;
    }

    // The process is placed into the job when it is created, rather than afterwards, so
    // that the processes it starts right away are also part of the job. The modifier is
    // owned by the QProcess, which thus keeps the job alive until the process was started
    process.setCreateProcessArgumentsModifier(
        [job = _job](QProcess::CreateProcessArguments* args) {
            SIZE_T size = 0;
            InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
            job->attributeStorage.resize(size);
            auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(
                job->attributeStorage.data()
            );
            if (!InitializeProcThreadAttributeList(attributes, 1, 0, &size)) {
                Log(std::format(
                    "Could not prepare job object: error {}", GetLastError()
                ));
                return;
            }
            job->attributes = attributes;

            const BOOL success = UpdateProcThreadAttribute(
                attributes,
                0,
                PROC_THREAD_ATTRIBUTE_JOB_LIST,
                &job->handle,
                sizeof(HANDLE),
                nullptr,
                nullptr
            );
            if (!success) {
                Log(std::format(
                    "Could not prepare job object: error {}", GetLastError()
                ));
                return;
            }

            // QProcess has prepared the startup information, for example with the pipes
            // for the output, which is extended with the job
            job->startupInfo.StartupInfo = *args->startupInfo;
            job->startupInfo.StartupInfo.cb = sizeof(STARTUPINFOEXW);
            job->startupInfo.lpAttributeList = attributes;
            args->startupInfo = &job->startupInfo.StartupInfo;
            args->flags |= EXTENDED_STARTUPINFO_PRESENT;
        }
    );
}

bool ProcessTree::isRunning() const {
    if (!_job) {
        return false;
    }

    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info = {};
    const BOOL success = QueryInformationJobObject(
        _job->handle,
        JobObjectBasicAccountingInformation,
        &info,
        sizeof(info),
        nullptr
    );
    return success && info.ActiveProcesses > 0;
}

void ProcessTree::close(qint64 excludedProcessId) const {
    if (!_job) {
        return;
    }

    struct Request {
        std::vector<DWORD> processIds;
        DWORD excludedProcessId = 0;
    };
    Request request = {
        .processIds = _job->processIds(),
        .excludedProcessId = static_cast<DWORD>(excludedProcessId)
    };

    // This is the same request that QProcess::terminate sends to the windows of a single
    // process
    EnumWindows(
        [](HWND window, LPARAM param) -> BOOL {
            const Request* req = reinterpret_cast<const Request*>(param);
            DWORD processId = 0;
            GetWindowThreadProcessId(window, &processId);
            const bool isInTree = std::ranges::find(req->processIds, processId) !=
                                  req->processIds.end();
            if (isInTree && processId != req->excludedProcessId) {
                PostMessageW(window, WM_CLOSE, 0, 0);
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&request)
    );
}

void ProcessTree::kill() const {
    if (!_job) {
        return;
    }

    if (!TerminateJobObject(_job->handle, KilledExitCode)) {
        Log(std::format("Could not terminate job object: error {}", GetLastError()));
    }
}

} // namespace tray
