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

#ifndef __TRAY__PROCESSHANDLER_H__
#define __TRAY__PROCESSHANDLER_H__

#include <QObject>

#include "messages.h"
#include "outputdecoder.h"
#include "processtree.h"
#include <QProcess>
#include <QTimer>
#include <nlohmann/json.hpp>
#include <chrono>
#include <map>
#include <memory>
#include <string>

namespace tray {

/**
 * Determines how a process that crashes is restarted, if it is configured to be restarted
 * automatically. The first restart happens after the \p initialDelay, and each following
 * restart waits twice as long as the previous one, up to the \p maxDelay. A process that
 * crashes more than \p maxRestarts times in a row, each time within the
 * \p stableRunTime after it was started, is no longer restarted. A process that runs for
 * longer than the \p stableRunTime before it crashes starts over with the initial delay
 */
struct RestartPolicy {
    std::chrono::milliseconds initialDelay = std::chrono::seconds(1);
    std::chrono::milliseconds maxDelay = std::chrono::seconds(30);
    int maxRestarts = 5;
    std::chrono::milliseconds stableRunTime = std::chrono::seconds(60);
};

class ProcessHandler : public QObject {
Q_OBJECT
public:
    struct ProcessInfo {
        int processId = -1;
        QProcess* process = nullptr;

        // The process together with all processes that it starts. When the process is
        // asked to exit, all of them are ended
        ProcessTree processTree;

        // The pre-start script of the process while it is running. The process itself is
        // only started after this script has finished
        QProcess* preStartProcess = nullptr;

        // The timer that delays the restart of a crashed process while it is waiting. The
        // pre-start script and the process are only started once it has fired
        QTimer* restartTimer = nullptr;

        // The number of times in a row that the process was restarted after it crashed
        // shortly after it was started
        int nRestarts = 0;

        // The time at which the process was started
        std::chrono::steady_clock::time_point startTime;

        // The decoders for the standard output and standard error of the process, if they
        // are forwarded to C-Troll. They are shared between copies of this struct, as
        // they keep the bytes of characters that are split between two reads
        std::shared_ptr<OutputDecoder> stdOutDecoder;
        std::shared_ptr<OutputDecoder> stdErrDecoder;

        std::string executable;

        // Additional information that was sent to us from the C-Troll application so that
        // we can mirror it back if a new instance connects. We don't do anything with
        // this information directly
        int programId = -1;
        int configurationId = -1;
        int clusterId = -1;
        int nodeId = -1;
        std::size_t dataHash = 0;
        bool shouldAutoRestart = false;

        // This is only needed if `shouldAutoRestart` is enabled and is used to be able to
        // gracefully restart the process with the same arguments
        nlohmann::json startMessage;

        // This value is used to store whether the process was killed by user input and
        // should thus not send out a CrashExit status. Such a process is only reported as
        // ended once all processes of its `processTree` have ended
        bool wasUserTerminated = false;
    };

    /**
     * Creates a new handler for processes. If a process is asked to exit, it is killed,
     * together with all processes that it started, if any of them is still running after
     * the \p terminateTimeout has passed. All processes that are still running are
     * killed when the handler is destroyed. Processes that crash and that should be
     * restarted automatically are restarted according to the \p restartPolicy
     */
    explicit ProcessHandler(
        std::chrono::milliseconds terminateTimeout = std::chrono::seconds(5),
        RestartPolicy restartPolicy = RestartPolicy());
    ~ProcessHandler();

public slots:
    void newConnection();
    void handleSocketMessage(const nlohmann::json& message, const std::string& peer);

signals:
    void sendSocketMessage(const nlohmann::json& message, bool printMessage = true);

    void startedProcess(ProcessInfo process);
    void closedProcess(ProcessInfo process);
    void closeApplication();

private slots:
    void handlerErrorOccurred(QProcess::ProcessError error);
    void handleFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void handleReadyReadStandardError();
    void handleReadyReadStandardOutput();
    void handleStarted();

private:
    // Creates the process for the \p command and starts it after the \p delay. The
    // \p nRestarts is the number of times in a row that the process has been restarted
    // after crashing
    void createAndRunProcessFromCommandMessage(
        const common::StartCommandMessage& command, int nRestarts = 0,
        std::chrono::milliseconds delay = std::chrono::milliseconds(0));

    // Starts the pre-start script of the process with the provided id, if it has one, or
    // the program itself otherwise
    void runPreStartOrProgram(int id);

    // Sends everything that the process has written to the standard output or standard
    // error since the last call to C-Troll
    void forwardOutput(QProcess* process,
        common::ProcessOutputMessage::OutputType outputType);

    // Called when the pre-start script of the process with the provided id has finished
    // or failed to start
    void finishPreStart(int id);

    // Starts the program of the process with the provided id
    void startProgram(int id);

    // Asks the process with the provided id and the processes it started to exit and
    // kills them if they don't exit in time. If the process was already asked to exit,
    // they are killed right away
    void exitProcess(int id);

    // Kills all processes and the processes they started. C-Troll is informed about
    // each process once it has ended
    void killAllProcesses();

    // Kills the process and all processes that it started
    static void killProcess(const ProcessInfo& info);

    // Reports and removes the processes that were ended at the request of the user and
    // whose processes trees have ended since they were last checked
    void checkEndingProcesses();

    // Informs C-Troll that the process was ended at the request of the user and removes
    // it
    void removeUserTerminatedProcess(std::map<int, ProcessInfo>::const_iterator it);

    // Removes the process from the list, destroys the owned QProcess and the pre-start
    // script, if there is one, and returns a copy of the removed information
    ProcessInfo removeProcess(std::map<int, ProcessInfo>::const_iterator it);

    std::map<int, ProcessInfo>::const_iterator processIt(QProcess* process) const;
    std::map<int, ProcessInfo>::const_iterator processIt(int id) const;

    // The key of this map is a unique id (received from core)
    // The value is the process which is running
    std::map<int, ProcessInfo> _processes;

    std::size_t _controllerDataHash = 0;

    const std::chrono::milliseconds _terminateTimeout;
    const RestartPolicy _restartPolicy;

    // Checks the processes that were ended at the request of the user, but that started
    // other processes which are still running. It is only active while there are such
    // processes
    QTimer _endingTimer;
};

} // namespace tray

#endif // __TRAY__PROCESSHANDLER_H__
