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

#include "processhandler.h"

#include <QMetaEnum>
#include <QTimer>
#include "logging.h"
#include "messages.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <functional>
#include <utility>
#include <vector>

namespace {
    common::ProcessStatusMessage::Status toTrayStatus(QProcess::ProcessError error) {
        using PSM = common::ProcessStatusMessage;
        switch (error) {
            case QProcess::FailedToStart: return PSM::Status::FailedToStart;
            case QProcess::Crashed:       return PSM::Status::CrashExit;
            case QProcess::Timedout:      return PSM::Status::TimedOut;
            case QProcess::WriteError:    return PSM::Status::WriteError;
            case QProcess::ReadError:     return PSM::Status::ReadError;
            case QProcess::UnknownError:  return PSM::Status::UnknownError;
        }
        throw std::logic_error("Unhandled case exception");
    }

    common::ProcessStatusMessage::Status toTrayStatus(QProcess::ExitStatus status) {
        using PSM = common::ProcessStatusMessage;
        switch (status) {
            case QProcess::NormalExit: return PSM::Status::NormalExit;
            case QProcess::CrashExit:  return PSM::Status::CrashExit;
        }
        throw std::logic_error("Unhandled case exception");
    }

    void Debug(std::string msg) {
        ::Debug("ProcessHandler", std::move(msg));
    }

    void Log(std::string msg) {
        ::Log("ProcessHandler", std::move(msg));
    }

    void LogReceived(const std::string& peer, const nlohmann::json& message) {
        ::Log(
            "ProcessHandler",
            std::format("Received [{}]: {}", peer, message.dump()),
            peer
        );
    }

    // The maximum number of bytes of output that is sent in a single message
    constexpr size_t MaxOutputMessageSize = 1024 * 1024;

    // How often to check whether the processes that a process started have ended, if
    // the process was asked to exit but the processes it started are still running
    constexpr std::chrono::milliseconds EndingCheckInterval =
        std::chrono::milliseconds(100);
} // namespace

namespace tray {

ProcessHandler::ProcessHandler(std::chrono::milliseconds terminateTimeout,
                               RestartPolicy restartPolicy)
    : _terminateTimeout(terminateTimeout)
    , _restartPolicy(restartPolicy)
{
    Debug("Creating process handler");

    _endingTimer.setInterval(EndingCheckInterval);
    connect(&_endingTimer, &QTimer::timeout, this, &ProcessHandler::checkEndingProcesses);
}

ProcessHandler::~ProcessHandler() {
    Debug("Destroying process handler");

    // Destroying a QProcess kills the process, but not the processes that it started
    for (const std::pair<const int, ProcessInfo>& p : _processes) {
        p.second.processTree.kill();
    }
}

void ProcessHandler::newConnection() {
    common::TrayStatusMessage msg;
    for (const std::pair<const int, ProcessInfo>& it : _processes) {
        const ProcessInfo& p = it.second;
        const common::StartCommandMessage start =
            p.startMessage.get<common::StartCommandMessage>();
        common::TrayStatusMessage::ProcessInfo pi = {
            .processId = p.processId,
            .programId = p.programId,
            .configurationId = p.configurationId,
            .clusterId = p.clusterId,
            .nodeId = p.nodeId,
            .dataHash = p.dataHash,
            .executable = p.executable,
            .commandlineParameters = start.commandlineParameters,
            .templateValues = start.templateValues
        };
        msg.processes.push_back(std::move(pi));
    }

    emit sendSocketMessage(msg);
}

void ProcessHandler::handleSocketMessage(const nlohmann::json& message,
                                         const std::string& peer)
{
    try {
        Debug(std::format("Received message: {}", message.dump(2)));

        const bool validMessage = common::isValidMessage(message);
        if (!validMessage) {
            Debug("Message was invalid");
            return;
        }

        Debug("Parsing base message");
        if (common::isValidMessage<common::StartCommandMessage>(message)) {
            common::StartCommandMessage command = message;
            LogReceived(peer, message);

            // The ids are unique, so a process with the same id can only exist if the
            // same command was received twice, in which case the process is already
            // running and the second command is ignored
            if (processIt(command.id) != _processes.end()) {
                Log(std::format(
                    "Ignoring command to start process {} as it already exists",
                    command.id
                ));
            }
            else {
                Debug("Creating new process for command");
                createAndRunProcessFromCommandMessage(command);
            }
        }
        else if (common::isValidMessage<common::ExitCommandMessage>(message)) {
            common::ExitCommandMessage command = message;
            LogReceived(peer, message);

            exitProcess(command.id);
        }
        else if (common::isValidMessage<common::KillAllMessage>(message)) {
            LogReceived(peer, message);

            killAllProcesses();
        }
        else if (common::isValidMessage<common::KillTrayMessage>(message)) {
            LogReceived(peer, message);

            emit closeApplication();
        }
        else if (common::isValidMessage<common::RestartNodeMessage>(message)) {
            LogReceived(peer, message);

            QProcess::startDetached("shutdown", { "/r", "/t", "0" });
        }
        else if (common::isValidMessage<common::ShutdownNodeMessage>(message)) {
            LogReceived(peer, message);

            QProcess::startDetached("shutdown", { "/s", "/t", "0" });
        }
    }
    catch (const std::exception& e) {
        Log(std::format(
            "Caught exception {} with message: {}", e.what(), message.dump()
        ));
    }
}

void ProcessHandler::handlerErrorOccurred(QProcess::ProcessError error) {
    QProcess* process = qobject_cast<QProcess*>(QObject::sender());
    std::string err = QMetaEnum::fromType<QProcess::ProcessError>().valueToKey(error);
    ::Log("Process Error", err);

    // Find specifc value in process map i.e. process
    const auto p = processIt(process);
    if (p == _processes.end()) {
        // This shouldn't normally happen, but if it does it would cause the Tray to crash
        // which is something we want to prevent at all costs
        return;
    }

    if (p->second.wasUserTerminated && error == QProcess::Crashed) {
        // If the process was terminated on behest of the user, than this error message is
        // going to be the error that tells us that the program "crashed", which we don't
        // want to sent to the UI as it would be confusing. If the user wanted to
        // terminate the process, they wouldn't expect it to show up as crashed instead
        return;
    }

    Debug(std::format("Found process {}", p->second.processId));
    common::ProcessStatusMessage msg;
    msg.processId = p->second.processId;
    msg.status = toTrayStatus(error);
    emit sendSocketMessage(msg);

    // The FailedToStart error is handled differently since that is the one that will not
    // also lead to a `handleFinished` call
    if (error == QProcess::ProcessError::FailedToStart) {
        Debug(std::format("Removing process {}", p->second.processId));
        const ProcessInfo info = removeProcess(p);
        emit closedProcess(info);
    }
}

void ProcessHandler::handleStarted() {
    Debug("Process started");
    QProcess* process = qobject_cast<QProcess*>(QObject::sender());

    // Find specific value in process map i.e. process
    auto p = processIt(process);
    assert(p != _processes.end());
    if (p != _processes.end()) {
        Debug(std::format("Found process {}", p->second.processId));
        _processes[p->first].startTime = std::chrono::steady_clock::now();

        // Send out the TrayProcessStatus with the status string
        common::ProcessStatusMessage msg;
        msg.processId = p->second.processId;
        msg.status = common::ProcessStatusMessage::Status::Running;
        emit sendSocketMessage(msg);

        emit startedProcess(p->second);
    }
}

void ProcessHandler::handleFinished(int, QProcess::ExitStatus exitStatus) {
    Debug("Process finished");

    QProcess* process = qobject_cast<QProcess*>(QObject::sender());

    // Find specifc value in process map i.e. process
    auto p = processIt(process);
    // p might be .end() if we caused the process to be killed which also removes it from
    // the _processes list immediately before the handleFinished function can be called
    if (p == _processes.end()) {
        return;
    }

    Debug(std::format("Found process {}", p->second.processId));

    if (p->second.wasUserTerminated) {
        // The user wants the process to stop, so it is not restarted, even though it is
        // reported as crashed if it was killed. It is only reported as ended once the
        // processes that it started have ended as well, for example the application that
        // a launcher started
        if (p->second.processTree.isRunning()) {
            Debug(std::format(
                "Waiting for the processes started by process {} to end",
                p->second.processId
            ));
            if (!_endingTimer.isActive()) {
                _endingTimer.start();
            }
        }
        else {
            removeUserTerminatedProcess(p);
        }
        return;
    }

    common::ProcessStatusMessage msg;
    msg.processId = p->second.processId;
    msg.status = toTrayStatus(exitStatus);

    // Only a crashed process is restarted. A process that keeps crashing shortly after it
    // was started is restarted with increasing delays and eventually given up on, so that
    // it doesn't occupy the node and flood C-Troll with messages
    bool shouldRestart = p->second.shouldAutoRestart && exitStatus == QProcess::CrashExit;
    int nRestarts = 0;
    if (shouldRestart) {
        const auto runTime = std::chrono::steady_clock::now() - p->second.startTime;
        const bool wasStable = runTime >= _restartPolicy.stableRunTime;
        nRestarts = wasStable ? 0 : p->second.nRestarts;

        if (nRestarts >= _restartPolicy.maxRestarts) {
            Log(std::format(
                "Not restarting process {} as it crashed {} times in a row",
                p->second.processId, nRestarts + 1
            ));
            shouldRestart = false;
        }
    }

    if (!shouldRestart) {
        // Inform C-Troll about the death of the process
        emit sendSocketMessage(msg);
    }

    // Remove this process from the list as we consider it finished
    const ProcessInfo info = removeProcess(p);
    emit closedProcess(info);

    if (shouldRestart) {
        // The delay doubles with every restart. The number of doublings is limited, as
        // the delay would otherwise overflow long before it reaches the maximum
        std::chrono::milliseconds delay = _restartPolicy.initialDelay;
        for (int i = 0; i < nRestarts && delay < _restartPolicy.maxDelay; i++) {
            delay *= 2;
        }
        delay = std::min(delay, _restartPolicy.maxDelay);

        Log(std::format(
            "Restarting crashed process {} in {} ms", info.processId, delay.count()
        ));
        createAndRunProcessFromCommandMessage(info.startMessage, nRestarts + 1, delay);
    }
}

void ProcessHandler::handleReadyReadStandardError() {
    QProcess* proc = qobject_cast<QProcess*>(QObject::sender());
    forwardOutput(proc, common::ProcessOutputMessage::OutputType::StdErr);
}

void ProcessHandler::handleReadyReadStandardOutput() {
    QProcess* proc = qobject_cast<QProcess*>(QObject::sender());
    forwardOutput(proc, common::ProcessOutputMessage::OutputType::StdOut);
}

void ProcessHandler::forwardOutput(QProcess* process,
                                   common::ProcessOutputMessage::OutputType outputType)
{
    const auto p = processIt(process);
    if (p == _processes.end()) {
        return;
    }

    const bool isStdOut = outputType == common::ProcessOutputMessage::OutputType::StdOut;
    const QByteArray bytes =
        isStdOut ? process->readAllStandardOutput() : process->readAllStandardError();
    const std::shared_ptr<OutputDecoder>& decoder =
        isStdOut ? p->second.stdOutDecoder : p->second.stdErrDecoder;
    assert(decoder);
    const std::string text = decoder->decode(bytes);

    // A process can write a lot of output at once, which is split into several messages
    // to stay well below the maximum size of a message, even if every byte of a piece
    // has to be escaped in the JSON message
    for (std::string& piece : splitUtf8(text, MaxOutputMessageSize)) {
        common::ProcessOutputMessage msg;
        msg.processId = p->second.processId;
        msg.outputType = outputType;
        msg.message = std::move(piece);

        // We don't need to print every console message to the log of the tray
        // application, but errors are worth keeping
        emit sendSocketMessage(msg, !isStdOut);
    }
}

void ProcessHandler::createAndRunProcessFromCommandMessage(
                                                   const common::StartCommandMessage& cmd,
                                                                            int nRestarts,
                                                       std::chrono::milliseconds delay)
{
    Debug("Starting process");

    QProcess* proc = new QProcess(this);

    // Connect all process signals for logging feedback to core
    connect(proc, &QProcess::errorOccurred, this, &ProcessHandler::handlerErrorOccurred);
    connect(proc, &QProcess::finished, this, &ProcessHandler::handleFinished);

    if (cmd.forwardStdOutStdErr) {
        // Only forward the standard out and standard error pipes if the core wanted to
        connect(
            proc, &QProcess::readyReadStandardError,
            this, &ProcessHandler::handleReadyReadStandardError
        );
        connect(
            proc, &QProcess::readyReadStandardOutput,
            this, &ProcessHandler::handleReadyReadStandardOutput
        );
    }
    else {
        // We are not interested in the output of the process
        proc->closeReadChannel(QProcess::ProcessChannel::StandardOutput);
        proc->closeReadChannel(QProcess::ProcessChannel::StandardError);
    }
    connect(proc, &QProcess::started, this, &ProcessHandler::handleStarted);

    // Insert command identifier and process into out lists
    ProcessInfo info = {
        .processId = cmd.id,
        .process = proc,
        .processTree = ProcessTree(*proc),
        .nRestarts = nRestarts,
        .executable = cmd.executable,
        .programId = cmd.programId,
        .configurationId = cmd.configurationId,
        .clusterId = cmd.clusterId,
        .nodeId = cmd.nodeId,
        .dataHash = cmd.dataHash,
        .shouldAutoRestart = cmd.autoRestart,
        .startMessage = cmd
    };
    if (cmd.forwardStdOutStdErr) {
        info.stdOutDecoder = std::make_shared<OutputDecoder>();
        info.stdErrDecoder = std::make_shared<OutputDecoder>();
    }
    _processes[info.processId] = info;

    // Send out the TrayProcessStatus with the status "Starting"
    common::ProcessStatusMessage msg;
    msg.processId = cmd.id;
    msg.status = common::ProcessStatusMessage::Status::Starting;
    emit sendSocketMessage(msg);

    if (delay <= std::chrono::milliseconds(0)) {
        runPreStartOrProgram(cmd.id);
        return;
    }

    // While the process waits to be restarted, it is kept in the list of processes, so
    // that it is reported to C-Troll as running and so that it can be stopped
    QTimer* timer = new QTimer(this);
    timer->setSingleShot(true);
    _processes[cmd.id].restartTimer = timer;
    const int id = cmd.id;
    connect(
        timer, &QTimer::timeout,
        this, [this, id]() {
            const auto it = _processes.find(id);
            if (it == _processes.end() || !it->second.restartTimer) {
                return;
            }
            std::exchange(it->second.restartTimer, nullptr)->deleteLater();
            runPreStartOrProgram(id);
        }
    );
    timer->start(delay);
}

void ProcessHandler::runPreStartOrProgram(int id) {
    const auto it = _processes.find(id);
    if (it == _processes.end()) {
        return;
    }
    const common::StartCommandMessage command = it->second.startMessage;
    const std::string& preStartCommand = command.preStart;

    if (preStartCommand.empty()) {
        startProgram(id);
        return;
    }

    // The pre-start script has to finish on this node before the actual process is
    // started. Other nodes are unaffected as each Tray only waits for its own script. The
    // script runs asynchronously, so that the Tray can still handle messages while it is
    // running, for example a request to stop the process
    Log(std::format("Starting pre-start script '{}'", preStartCommand));
    QProcess* preStart = new QProcess(this);
    it->second.preStartProcess = preStart;

    // Nobody reads the output of the script, so it is discarded rather than collected
    preStart->setStandardOutputFile(QProcess::nullDevice());
    preStart->setStandardErrorFile(QProcess::nullDevice());

    connect(
        preStart, &QProcess::finished,
        this, [this, id](int exitCode, QProcess::ExitStatus) {
            Log(std::format("Pre-start script finished with exit code {}", exitCode));
            finishPreStart(id);
        }
    );
    connect(
        preStart, &QProcess::errorOccurred,
        this, [this, id](QProcess::ProcessError error) {
            // A script that fails to start is the only error that is not followed by
            // the `finished` signal. Like any other failing script, it doesn't prevent
            // the process from being started
            if (error == QProcess::ProcessError::FailedToStart) {
                Log("Pre-start script failed to start");
                finishPreStart(id);
            }
        }
    );
    preStart->startCommand(QString::fromStdString(preStartCommand));
}

void ProcessHandler::finishPreStart(int id) {
    const auto it = _processes.find(id);
    if (it == _processes.end() || !it->second.preStartProcess) {
        // The process was stopped while the pre-start script was running
        return;
    }

    QProcess* preStart = std::exchange(it->second.preStartProcess, nullptr);
    preStart->disconnect(this);
    preStart->deleteLater();

    startProgram(id);
}

void ProcessHandler::startProgram(int id) {
    Debug("Executing process");

    const auto it = _processes.find(id);
    if (it == _processes.end()) {
        return;
    }
    QProcess* process = it->second.process;
    const common::StartCommandMessage command = it->second.startMessage;

    if (!command.workingDirectory.empty()) {
        process->setWorkingDirectory(QString::fromStdString(command.workingDirectory));
    }
    else {
        std::filesystem::path executablePath = std::filesystem::path(command.executable);
        std::string workingDirectory = executablePath.parent_path().string();
        process->setWorkingDirectory(QString::fromStdString(workingDirectory));
    }

    // If the executable does not exist, the `errorOccurred` signal is emitted before
    // `startCommand` returns, which removes the process. Otherwise, the `started` signal
    // follows once the process is running
    if (command.commandlineParameters.empty()) {
        std::string cmd = std::format("\"{}\"", command.executable);
        process->startCommand(QString::fromStdString(cmd));
    }
    else {
        std::string cmd = std::format(
            "\"{}\" {}", command.executable, command.commandlineParameters
        );
        process->startCommand(QString::fromStdString(cmd));
    }
}

void ProcessHandler::exitProcess(int id) {
    const auto it = _processes.find(id);
    if (it == _processes.end()) {
        // The process might have ended on its own while the request was on its way.
        // Either way it is not running, which is what C-Troll has to know
        Log(std::format("Received request to exit unknown process {}", id));
        common::ProcessStatusMessage msg;
        msg.processId = id;
        msg.status = common::ProcessStatusMessage::Status::NormalExit;
        emit sendSocketMessage(msg);
        return;
    }

    ProcessInfo& info = it->second;
    if (info.wasUserTerminated) {
        // The process was already asked to exit, but it or a process that it started is
        // still running. Asking again means that the user doesn't want to wait any longer
        Log(std::format("Killing process {} as it was asked to exit again", id));
        killProcess(info);
        return;
    }
    info.wasUserTerminated = true;

    const bool isWaiting = info.preStartProcess || info.restartTimer;
    if (isWaiting || info.process->state() == QProcess::NotRunning) {
        // The process has not been started yet, so there is nothing to wait for
        Debug("Removing process that was not started yet");
        removeUserTerminatedProcess(it);
        return;
    }

    // On Windows, `terminate` asks the windows of the process to close, which console
    // applications and hanging processes ignore. The processes that it started are asked
    // in the same way. Those that are still running are killed after the timeout. If all
    // of them end before that, the QProcess is deleted, which also stops the timer. The
    // status of the process is sent once all of them have ended (see `handleFinished`)
    Debug("Terminating existing process");
    QProcess* process = info.process;
    process->terminate();
    info.processTree.close(process->processId());
    QTimer::singleShot(
        _terminateTimeout,
        process,
        [this, id]() {
            const auto p = _processes.find(id);
            if (p == _processes.end()) {
                return;
            }

            const bool isRunning = p->second.process->state() != QProcess::NotRunning ||
                                   p->second.processTree.isRunning();
            if (isRunning) {
                Log(std::format("Killing process {} as it did not exit in time", id));
                killProcess(p->second);
            }
        }
    );
}

void ProcessHandler::killAllProcesses() {
    // Processes that were not started yet are removed right away, which invalidates the
    // iterator, so they are collected first. All other processes are removed once they
    // and the processes that they started have ended (see `handleFinished`)
    std::vector<int> notStarted;
    for (std::pair<const int, ProcessInfo>& p : _processes) {
        Log(std::format("Killing process {}", p.first));
        p.second.wasUserTerminated = true;

        if (p.second.preStartProcess || p.second.restartTimer) {
            notStarted.push_back(p.first);
        }
        else {
            killProcess(p.second);
        }
    }

    for (const int id : notStarted) {
        removeUserTerminatedProcess(_processes.find(id));
    }
}

void ProcessHandler::killProcess(const ProcessInfo& info) {
    info.processTree.kill();
    if (info.process->state() != QProcess::NotRunning) {
        // The process is part of the tree, unless the tree could not be created
        info.process->kill();
    }
}

void ProcessHandler::checkEndingProcesses() {
    // Removing a process invalidates the iterator, so they are collected first. A process
    // that was asked to exit and that is no longer running is still kept if the
    // processes that it started are still running
    std::vector<int> ended;
    bool isWaiting = false;
    for (const std::pair<const int, ProcessInfo>& p : _processes) {
        const bool isEnding =
            p.second.wasUserTerminated &&
            p.second.process->state() == QProcess::NotRunning;
        if (!isEnding) {
            continue;
        }

        if (p.second.processTree.isRunning()) {
            isWaiting = true;
        }
        else {
            ended.push_back(p.first);
        }
    }

    for (const int id : ended) {
        Debug(std::format("The processes started by process {} have ended", id));
        removeUserTerminatedProcess(_processes.find(id));
    }

    if (!isWaiting) {
        _endingTimer.stop();
    }
}

void ProcessHandler::removeUserTerminatedProcess(
                                            std::map<int, ProcessInfo>::const_iterator it)
{
    common::ProcessStatusMessage msg;
    msg.processId = it->second.processId;
    msg.status = common::ProcessStatusMessage::Status::NormalExit;
    emit sendSocketMessage(msg);

    const ProcessInfo info = removeProcess(it);
    emit closedProcess(info);
}

std::map<int, ProcessHandler::ProcessInfo>::const_iterator ProcessHandler::processIt(
                                                                  QProcess* process) const
{
    const auto p = std::ranges::find_if(
        _processes,
        [process](const std::pair<const int, ProcessInfo>& proc) {
            return proc.second.process == process;
        }
    );
    return p;
}

std::map<int, ProcessHandler::ProcessInfo>::const_iterator ProcessHandler::processIt(
                                                                             int id) const
{
    return _processes.find(id);
}

ProcessHandler::ProcessInfo ProcessHandler::removeProcess(
                                            std::map<int, ProcessInfo>::const_iterator it)
{
    ProcessInfo info = it->second;
    _processes.erase(it);

    if (info.preStartProcess) {
        info.preStartProcess->disconnect(this);
        info.preStartProcess->kill();
        info.preStartProcess->deleteLater();
        info.preStartProcess = nullptr;
    }

    if (info.restartTimer) {
        info.restartTimer->stop();
        info.restartTimer->deleteLater();
        info.restartTimer = nullptr;
    }

    if (info.process) {
        info.process->disconnect(this);
        info.process->deleteLater();
        info.process = nullptr;
    }
    return info;
}

} // namespace tray
