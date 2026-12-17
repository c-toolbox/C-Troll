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

#include "eventloop.h"
#include "messages.h"
#include "tray/processhandler.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEvent>
#include <QProcess>
#include <Windows.h>
#include <algorithm>
#include <chrono>
#include <format>
#include <memory>
#include <string>
#include <vector>

// These tests use the TestHelper program as the process that the ProcessHandler starts

using namespace std::chrono_literals;
using test::processEventsFor;
using test::waitUntil;
using Status = common::ProcessStatusMessage::Status;
using OutputType = common::ProcessOutputMessage::OutputType;
using tray::ProcessHandler;

namespace {
    // The time after which the handler kills a process that was asked to exit
    constexpr std::chrono::milliseconds TerminateTimeout = 200ms;

    // Restarts crashed processes quickly, so that the tests don't have to wait long
    constexpr tray::RestartPolicy FastRestarts = {
        .initialDelay = 50ms,
        .maxDelay = 200ms,
        .maxRestarts = 5,
        .stableRunTime = 30s
    };

    // Records everything that the ProcessHandler reports
    struct Recorder {
        explicit Recorder(ProcessHandler& handler) {
            QObject::connect(
                &handler, &ProcessHandler::sendSocketMessage,
                [this](const nlohmann::json& message, bool) {
                    messages.push_back(message);
                }
            );
            QObject::connect(
                &handler, &ProcessHandler::startedProcess,
                [this](ProcessHandler::ProcessInfo info) {
                    started.push_back(info.processId);
                }
            );
            QObject::connect(
                &handler, &ProcessHandler::closedProcess,
                [this](ProcessHandler::ProcessInfo info) {
                    closed.push_back(info.processId);
                }
            );
        }

        // Returns all status updates that were sent for the process with the provided id
        std::vector<Status> statuses(int id) const {
            std::vector<Status> res;
            for (const nlohmann::json& message : messages) {
                if (common::isValidMessage<common::ProcessStatusMessage>(message)) {
                    common::ProcessStatusMessage msg = message;
                    if (msg.processId == id) {
                        res.push_back(msg.status);
                    }
                }
            }
            return res;
        }

        // Returns the combined output of the requested type of the process with the
        // provided id
        std::string output(int id, OutputType type) const {
            std::string res;
            for (const nlohmann::json& message : messages) {
                if (common::isValidMessage<common::ProcessOutputMessage>(message)) {
                    common::ProcessOutputMessage msg = message;
                    if (msg.processId == id && msg.outputType == type) {
                        res += msg.message;
                    }
                }
            }
            return res;
        }

        std::vector<nlohmann::json> messages;
        std::vector<int> started;
        std::vector<int> closed;
    };

    nlohmann::json startCommand(int id, std::string parameters, std::string preStart = "",
                                bool autoRestart = false)
    {
        common::StartCommandMessage msg;
        msg.id = id;
        msg.executable = TEST_HELPER;
        msg.commandlineParameters = std::move(parameters);
        msg.preStart = std::move(preStart);
        msg.autoRestart = autoRestart;
        return msg;
    }

    // Starts the TestHelper with its output forwarded, so that the id of a process that
    // it spawns can be read with `spawnedProcessId`
    nlohmann::json spawnCommand(int id, std::string parameters) {
        common::StartCommandMessage msg = startCommand(id, std::move(parameters));
        msg.forwardStdOutStdErr = true;
        return msg;
    }

    nlohmann::json exitCommand(int id) {
        common::ExitCommandMessage msg;
        msg.id = id;
        return msg;
    }

    std::string helperCommand(std::string_view parameters) {
        return std::format("\"{}\" {}", TEST_HELPER, parameters);
    }

    // A process that was not started by the ProcessHandler itself, but by one of its
    // processes. The handle keeps the process id from being reused by another process
    class ExternalProcess {
    public:
        explicit ExternalProcess(DWORD processId)
            : _handle(OpenProcess(SYNCHRONIZE, FALSE, processId))
        {}

        ~ExternalProcess() {
            if (_handle) {
                CloseHandle(_handle);
            }
        }

        ExternalProcess(const ExternalProcess&) = delete;
        ExternalProcess& operator=(const ExternalProcess&) = delete;

        bool isValid() const {
            return _handle != nullptr;
        }

        bool isRunning() const {
            return WaitForSingleObject(_handle, 0) == WAIT_TIMEOUT;
        }

    private:
        HANDLE _handle = nullptr;
    };

    // Waits until the process with the provided id, which was started with a `spawn`
    // command, has written the id of the process that it spawned and opens that process
    std::unique_ptr<ExternalProcess> spawnedProcess(const Recorder& rec, int id) {
        std::string output;
        const bool hasOutput = waitUntil([&]() {
            output = rec.output(id, OutputType::StdOut);
            return output.find('\n') != std::string::npos;
        });
        REQUIRE(hasOutput);

        auto process = std::make_unique<ExternalProcess>(std::stoul(output));
        REQUIRE(process->isValid());
        REQUIRE(process->isRunning());
        return process;
    }

    // Returns the number of QProcess objects that the handler still owns, after deleting
    // those that were scheduled for deletion
    qsizetype ownedProcesses(const ProcessHandler& handler) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return handler.findChildren<QProcess*>().size();
    }
} // namespace

TEST_CASE("ProcessHandler: Normal exit is reported", "[ProcessHandler]") {
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(startCommand(1, "exit:0"), "test");
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));

    CHECK(rec.started == std::vector{ 1 });
    CHECK(
        rec.statuses(1) ==
        std::vector{ Status::Starting, Status::Running, Status::NormalExit }
    );
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Executable that can't be started", "[ProcessHandler]") {
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    common::StartCommandMessage msg;
    msg.id = 1;
    msg.executable = "C:/this/executable/does/not/exist.exe";
    handler.handleSocketMessage(msg, "test");
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));

    CHECK(rec.started.empty());
    CHECK(rec.statuses(1) == std::vector{ Status::Starting, Status::FailedToStart });
}

TEST_CASE("ProcessHandler: Crashed process is restarted", "[ProcessHandler]") {
    ProcessHandler handler = ProcessHandler(TerminateTimeout, FastRestarts);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(
        startCommand(1, "sleep:100 exit:0xC0000005", "", true),
        "test"
    );
    REQUIRE(waitUntil([&]() { return rec.started.size() >= 2; }));

    // Stop the restarted process, which should not be restarted another time
    handler.handleSocketMessage(exitCommand(1), "test");
    REQUIRE(waitUntil([&]() { return rec.statuses(1).back() == Status::NormalExit; }));
    const size_t nStarted = rec.started.size();
    processEventsFor(500ms);
    CHECK(rec.started.size() == nStarted);
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Restart of a crashed process is delayed",
          "[ProcessHandler]")
{
    tray::RestartPolicy policy = FastRestarts;
    policy.initialDelay = 500ms;
    policy.maxDelay = 500ms;
    ProcessHandler handler = ProcessHandler(TerminateTimeout, policy);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(
        startCommand(1, "sleep:100 exit:0xC0000005", "", true),
        "test"
    );
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));
    QElapsedTimer timer;
    timer.start();

    // C-Troll is told right away that the process is starting again
    CHECK(rec.statuses(1).back() == Status::Starting);

    REQUIRE(waitUntil([&]() { return rec.started.size() == 2; }));
    CHECK(timer.elapsed() >= 400);

    handler.handleSocketMessage(exitCommand(1), "test");
    REQUIRE(waitUntil([&]() { return rec.statuses(1).back() == Status::NormalExit; }));
}

TEST_CASE("ProcessHandler: Process that keeps crashing is no longer restarted",
          "[ProcessHandler]")
{
    tray::RestartPolicy policy = FastRestarts;
    policy.maxRestarts = 2;
    ProcessHandler handler = ProcessHandler(TerminateTimeout, policy);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(startCommand(1, "exit:0xC0000005", "", true), "test");

    // The process is started once and then restarted twice
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 3; }));
    processEventsFor(500ms);
    CHECK(rec.started == std::vector{ 1, 1, 1 });
    CHECK(rec.closed.size() == 3);
    CHECK(rec.statuses(1).back() == Status::CrashExit);
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Exit cancels a pending restart", "[ProcessHandler]") {
    tray::RestartPolicy policy = FastRestarts;
    policy.initialDelay = 30s;
    policy.maxDelay = 30s;
    ProcessHandler handler = ProcessHandler(TerminateTimeout, policy);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(
        startCommand(1, "sleep:100 exit:0xC0000005", "", true),
        "test"
    );
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));

    // While the process waits to be restarted, it is reported as running to a new
    // connection, so that C-Troll doesn't consider it ended
    rec.messages.clear();
    handler.newConnection();
    REQUIRE(rec.messages.size() == 1);
    const common::TrayStatusMessage status = rec.messages[0];
    REQUIRE(status.processes.size() == 1);
    CHECK(status.processes[0].processId == 1);

    handler.handleSocketMessage(exitCommand(1), "test");
    CHECK(rec.statuses(1).back() == Status::NormalExit);
    CHECK(rec.closed.size() == 2);
    CHECK(ownedProcesses(handler) == 0);

    processEventsFor(300ms);
    CHECK(rec.started == std::vector{ 1 });
}

TEST_CASE("ProcessHandler: KillAll cancels a pending restart", "[ProcessHandler]") {
    tray::RestartPolicy policy = FastRestarts;
    policy.initialDelay = 30s;
    policy.maxDelay = 30s;
    ProcessHandler handler = ProcessHandler(TerminateTimeout, policy);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(
        startCommand(1, "sleep:100 exit:0xC0000005", "", true),
        "test"
    );
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));

    handler.handleSocketMessage(common::KillAllMessage(), "test");
    CHECK(rec.statuses(1).back() == Status::NormalExit);
    CHECK(rec.closed.size() == 2);
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Normal exit does not restart", "[ProcessHandler]") {
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(startCommand(1, "exit:0", "", true), "test");
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));
    processEventsFor(500ms);

    CHECK(rec.started == std::vector{ 1 });
    CHECK(rec.statuses(1).back() == Status::NormalExit);
}

TEST_CASE("ProcessHandler: Exit stops a process without restarting it",
          "[ProcessHandler]")
{
    // The TestHelper is a console application which ignores the request to close, so
    // it has to be killed after the timeout. A killed process counts as crashed, which
    // must not lead to a restart
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(startCommand(1, "sleep:30000", "", true), "test");
    REQUIRE(waitUntil([&]() { return rec.started.size() == 1; }));

    handler.handleSocketMessage(exitCommand(1), "test");

    // The process is only reported as ended once it has actually ended
    CHECK(rec.closed.empty());
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }, 5s));
    CHECK(rec.statuses(1).back() == Status::NormalExit);

    processEventsFor(500ms);
    CHECK(rec.started == std::vector{ 1 });
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Exit also stops the processes that the program started",
          "[ProcessHandler]")
{
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(spawnCommand(1, "spawn:sleep:30000 sleep:30000"), "test");
    const std::unique_ptr<ExternalProcess> child = spawnedProcess(rec, 1);

    handler.handleSocketMessage(exitCommand(1), "test");
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }, 5s));

    // The process is only reported as ended once the process that it started has ended
    CHECK_FALSE(child->isRunning());
    CHECK(rec.statuses(1).back() == Status::NormalExit);
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Exit waits for the processes that the program started",
          "[ProcessHandler]")
{
    // The program ends on its own shortly after it was asked to exit, but the process
    // that it started keeps running until it is killed after the timeout
    ProcessHandler handler = ProcessHandler(1500ms);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(spawnCommand(1, "spawn:sleep:30000 sleep:300"), "test");
    const std::unique_ptr<ExternalProcess> child = spawnedProcess(rec, 1);
    handler.handleSocketMessage(exitCommand(1), "test");

    processEventsFor(800ms);
    CHECK(rec.closed.empty());
    CHECK(child->isRunning());

    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }, 5s));
    CHECK_FALSE(child->isRunning());
    CHECK(rec.statuses(1).back() == Status::NormalExit);
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Repeated exit kills the process right away",
          "[ProcessHandler]")
{
    ProcessHandler handler = ProcessHandler(30s);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(startCommand(1, "sleep:30000", "", true), "test");
    REQUIRE(waitUntil([&]() { return rec.started.size() == 1; }));

    // The TestHelper ignores the first request, so it would only be killed after the
    // timeout
    handler.handleSocketMessage(exitCommand(1), "test");
    processEventsFor(300ms);
    CHECK(rec.closed.empty());

    handler.handleSocketMessage(exitCommand(1), "test");
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }, 5s));
    CHECK(rec.statuses(1).back() == Status::NormalExit);

    processEventsFor(300ms);
    CHECK(rec.started == std::vector{ 1 });
}

TEST_CASE("ProcessHandler: Exit of an unknown process", "[ProcessHandler]") {
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(exitCommand(42), "test");

    CHECK(rec.statuses(42) == std::vector{ Status::NormalExit });
    CHECK(rec.closed.empty());
}

TEST_CASE("ProcessHandler: KillAll", "[ProcessHandler]") {
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(startCommand(1, "sleep:30000"), "test");
    handler.handleSocketMessage(spawnCommand(2, "spawn:sleep:30000 sleep:30000"), "test");
    REQUIRE(waitUntil([&]() { return rec.started.size() == 2; }));
    const std::unique_ptr<ExternalProcess> child = spawnedProcess(rec, 2);

    handler.handleSocketMessage(common::KillAllMessage(), "test");

    // The processes are only reported as ended once they have actually ended
    CHECK(rec.closed.empty());
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 2; }, 5s));
    std::ranges::sort(rec.closed);
    CHECK(rec.closed == std::vector{ 1, 2 });
    CHECK_FALSE(child->isRunning());
    CHECK(rec.statuses(1).back() == Status::NormalExit);
    CHECK(rec.statuses(2).back() == Status::NormalExit);
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Destroying the handler stops all processes",
          "[ProcessHandler]")
{
    std::unique_ptr<ExternalProcess> child;
    {
        ProcessHandler handler = ProcessHandler(TerminateTimeout);
        Recorder rec = Recorder(handler);

        handler.handleSocketMessage(
            spawnCommand(1, "spawn:sleep:30000 sleep:30000"),
            "test"
        );
        child = spawnedProcess(rec, 1);
    }

    CHECK(waitUntil([&]() { return !child->isRunning(); }, 5s));
}

TEST_CASE("ProcessHandler: Duplicate start command is ignored", "[ProcessHandler]") {
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(startCommand(1, "sleep:30000"), "test");
    REQUIRE(waitUntil([&]() { return rec.started.size() == 1; }));
    handler.handleSocketMessage(startCommand(1, "sleep:30000"), "test");
    processEventsFor(300ms);

    CHECK(rec.started == std::vector{ 1 });
    CHECK(rec.statuses(1) == std::vector{ Status::Starting, Status::Running });
}

TEST_CASE("ProcessHandler: Program starts after the pre-start script",
          "[ProcessHandler]")
{
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    QElapsedTimer timer;
    timer.start();
    handler.handleSocketMessage(
        startCommand(1, "exit:0", helperCommand("sleep:300")),
        "test"
    );
    REQUIRE(waitUntil([&]() { return rec.started.size() == 1; }));
    CHECK(timer.elapsed() >= 300);

    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));
    CHECK(rec.statuses(1).back() == Status::NormalExit);
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Messages are handled while the pre-start script runs",
          "[ProcessHandler]")
{
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    QElapsedTimer timer;
    timer.start();
    handler.handleSocketMessage(
        startCommand(1, "exit:0", helperCommand("sleep:30000")),
        "test"
    );
    // The handler must not wait for the script to finish
    CHECK(timer.elapsed() < 2000);
    CHECK(rec.statuses(1) == std::vector{ Status::Starting });

    processEventsFor(300ms);
    CHECK(rec.started.empty());

    // Stopping the process also stops the script, and the program is never started
    handler.handleSocketMessage(exitCommand(1), "test");
    CHECK(rec.closed == std::vector{ 1 });
    CHECK(rec.statuses(1).back() == Status::NormalExit);
    CHECK(ownedProcesses(handler) == 0);

    processEventsFor(300ms);
    CHECK(rec.started.empty());
}

TEST_CASE("ProcessHandler: Pre-start script that can't be started",
          "[ProcessHandler]")
{
    // A failing pre-start script does not prevent the program from being started
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    handler.handleSocketMessage(
        startCommand(1, "exit:0", "\"C:/this/script/does/not/exist.exe\""),
        "test"
    );
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));
    CHECK(rec.started == std::vector{ 1 });
    CHECK(rec.statuses(1).back() == Status::NormalExit);
}

TEST_CASE("ProcessHandler: Output is forwarded as valid UTF-8", "[ProcessHandler]") {
    ProcessHandler handler = ProcessHandler(TerminateTimeout);
    Recorder rec = Recorder(handler);

    // The 'ä' (c3 a4) on the standard output is written in two parts, so that it is split
    // between two reads. On the standard error, e4 is an 'ä' in the Windows-1252 code
    // page and 80 is a lone continuation byte, neither of which is valid UTF-8
    common::StartCommandMessage msg;
    msg.id = 1;
    msg.executable = TEST_HELPER;
    msg.commandlineParameters = "out:41c3 sleep:200 out:a442 err:e4 sleep:200 err:4380";
    msg.forwardStdOutStdErr = true;
    handler.handleSocketMessage(msg, "test");
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));

    CHECK(rec.output(1, OutputType::StdOut) == "A\xc3\xa4" "B");
    CHECK(rec.output(1, OutputType::StdErr) == "\xef\xbf\xbd" "C" "\xef\xbf\xbd");

    // Every message can be converted to text without replacing any invalid characters
    for (const nlohmann::json& message : rec.messages) {
        CHECK_NOTHROW(message.dump());
    }
}
