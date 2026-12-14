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

#include "messages.h"
#include "tray/processhandler.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEvent>
#include <QProcess>
#include <chrono>
#include <format>
#include <functional>
#include <string>
#include <thread>
#include <vector>

// These tests use the TestHelper program as the process that the ProcessHandler starts

using namespace std::chrono_literals;
using Status = common::ProcessStatusMessage::Status;
using tray::ProcessHandler;

namespace {
    // The time after which the handler kills a process that was asked to exit
    constexpr std::chrono::milliseconds TerminateTimeout = 200ms;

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

    nlohmann::json exitCommand(int id) {
        common::ExitCommandMessage msg;
        msg.id = id;
        return msg;
    }

    std::string helperCommand(std::string_view parameters) {
        return std::format("\"{}\" {}", TEST_HELPER, parameters);
    }

    // Processes events until the condition is fulfilled or the timeout has passed and
    // returns whether the condition was fulfilled
    bool waitUntil(const std::function<bool()>& condition,
                   std::chrono::milliseconds timeout = 10s)
    {
        QElapsedTimer timer;
        timer.start();
        while (!condition()) {
            if (timer.elapsed() > timeout.count()) {
                return false;
            }
            QCoreApplication::processEvents();
            std::this_thread::sleep_for(5ms);
        }
        return true;
    }

    // Processes events for the provided amount of time
    void processEventsFor(std::chrono::milliseconds duration) {
        waitUntil([]() { return false; }, duration);
    }

    // Returns the number of QProcess objects that the handler still owns, after deleting
    // those that were scheduled for deletion
    qsizetype ownedProcesses(const ProcessHandler& handler) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return handler.findChildren<QProcess*>().size();
    }
} // namespace

TEST_CASE("ProcessHandler: Normal exit is reported", "[ProcessHandler]") {
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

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
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

    common::StartCommandMessage msg;
    msg.id = 1;
    msg.executable = "C:/this/executable/does/not/exist.exe";
    handler.handleSocketMessage(msg, "test");
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));

    CHECK(rec.started.empty());
    CHECK(rec.statuses(1) == std::vector{ Status::Starting, Status::FailedToStart });
}

TEST_CASE("ProcessHandler: Crashed process is restarted", "[ProcessHandler]") {
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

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

TEST_CASE("ProcessHandler: Normal exit does not restart", "[ProcessHandler]") {
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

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
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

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

TEST_CASE("ProcessHandler: Exit of an unknown process", "[ProcessHandler]") {
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

    handler.handleSocketMessage(exitCommand(42), "test");

    CHECK(rec.statuses(42) == std::vector{ Status::NormalExit });
    CHECK(rec.closed.empty());
}

TEST_CASE("ProcessHandler: KillAll", "[ProcessHandler]") {
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

    handler.handleSocketMessage(startCommand(1, "sleep:30000"), "test");
    handler.handleSocketMessage(startCommand(2, "sleep:30000"), "test");
    REQUIRE(waitUntil([&]() { return rec.started.size() == 2; }));

    handler.handleSocketMessage(common::KillAllMessage(), "test");

    CHECK(rec.closed == std::vector{ 1, 2 });
    CHECK(rec.statuses(1).back() == Status::NormalExit);
    CHECK(rec.statuses(2).back() == Status::NormalExit);
    CHECK(ownedProcesses(handler) == 0);
}

TEST_CASE("ProcessHandler: Duplicate start command is ignored", "[ProcessHandler]") {
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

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
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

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
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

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
    ProcessHandler handler(TerminateTimeout);
    Recorder rec(handler);

    handler.handleSocketMessage(
        startCommand(1, "exit:0", "\"C:/this/script/does/not/exist.exe\""),
        "test"
    );
    REQUIRE(waitUntil([&]() { return rec.closed.size() == 1; }));
    CHECK(rec.started == std::vector{ 1 });
    CHECK(rec.statuses(1).back() == Status::NormalExit);
}
