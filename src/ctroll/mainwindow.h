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

#ifndef __CTROLL__MAINWINDOW_H__
#define __CTROLL__MAINWINDOW_H__

#include <QMainWindow>

#include "clusterconnectionhandler.h"
#include "configuration.h"
#include "logwidget.h"
#include "process.h"
#include <QCloseEvent>
#include <QFileSystemWatcher>
#include <QSystemTrayIcon>
#include <QTextEdit>
#include <memory>
#include <mutex>
#include <string>

namespace ctroll {

class ClustersWidget;
class ProcessesWidget;
class RestConnectionHandler;

namespace programs {
    class FavoritesWidget;
    class ProgramsWidget;
} // namespace programs

class MainWindow : public QMainWindow {
Q_OBJECT
public:
    /// The exit code with which the application terminates if it should be restarted
    static constexpr int RestartExitCode = 1000;

    MainWindow(std::vector<std::string> defaultTags, Configuration config);

private slots:
    void handleTrayProcess(common::ProcessStatusMessage status);
    void handleTrayStatus(Node::ID, common::TrayStatusMessage status);
    void handleInvalidAuth(Node::ID id, common::InvalidAuthMessage message);
    void handleErrorMessage(Node::ID id, common::ErrorOccurredMessage message);

    void stopProcess(Process::ID processId) const;

    void iconActivated(QSystemTrayIcon::ActivationReason reason);

protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;

    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void startProgram(Cluster::ID clusterId, Program::ID programId,
        Program::Configuration::ID configurationId);
    void startCustomProgram(Node::ID nodeId, std::string executable,
        std::string workingDir, std::string arguments);
    void stopProgram(Cluster::ID clusterId, Program::ID programId,
        Program::Configuration::ID configurationId) const;
    void startProcess(Process::ID processId) const;
    void killAllProcesses(Cluster::ID id) const;
    void killAllProcesses(Node::ID id) const;
    void killTray(Node::ID id) const;
    void killTrays(Cluster::ID id) const;
    void restartNode(Node::ID id) const;
    void restartNodes(Cluster::ID id) const;
    void shutdownNode(Node::ID id) const;
    void shutdownNodes(Cluster::ID id) const;

    void log(const common::LogEntry& entry);

    programs::ProgramsWidget* _programWidget = nullptr;
    programs::FavoritesWidget* _favoritesWidget = nullptr;
    ClustersWidget* _clustersWidget = nullptr;
    ProcessesWidget* _processesWidget = nullptr;
    LogWidget _logWidget;

    ClusterConnectionHandler _clusterConnectionHandler;
    RestConnectionHandler* _restLoopbackHandler = nullptr;
    RestConnectionHandler* _restGeneralHandler = nullptr;

    QSystemTrayIcon _trayIcon;
    QFileSystemWatcher _watcher;

    QAction* _showAction = nullptr;
    QAction* _hideAction = nullptr;

    bool _isClosingApplication = false;
    bool _shouldShowDifferentDataHashMessage = false;
};

} // namespace ctroll

#endif // __CTROLL__MAINWINDOW_H__
