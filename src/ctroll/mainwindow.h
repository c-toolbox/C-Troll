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
#include <QTimer>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class QTabWidget;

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
    void handleTrayStatus(Node::ID nodeId, common::TrayStatusMessage status);
    void handleNodeConnected(Node::ID nodeId);
    void handleNodeDisconnected(Node::ID nodeId);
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
        Program::Configuration::ID configurationId, Program::TemplateValues values);
    void startCustomProgram(Node::ID nodeId, std::string executable,
        std::string workingDir, std::string arguments);
    void stopProgram(Cluster::ID clusterId, Program::ID programId,
        Program::Configuration::ID configurationId) const;
    void startProcess(Process::ID processId) const;
    void killAllProcesses(Cluster::ID id) const;
    void killAllProcesses(Node::ID id) const;
    void killTray(Node::ID id) const;
    void restartNode(Node::ID id) const;
    void shutdownNode(Node::ID id) const;

    void log(const common::LogEntry& entry);

    /// Updates the widgets that show the process with the provided id
    void processUpdated(Process::ID processId);

    /// Loads the data files again and updates the user interface to show the new data.
    /// The processes that were started before remain and are shown in the new widgets
    void reloadData();

    /// Creates the widgets that show the loaded data and adds them to the tab widget
    void createDataWidgets(const std::vector<std::vector<std::string>>& selectedTags);

    /// Removes the widgets that show the loaded data. This has to happen before the
    /// data is replaced as the widgets refer to the loaded objects directly
    void destroyDataWidgets();

    /// Watches the provided directory and all data files in it and its subdirectories
    void watchDataFiles(const QString& path);

    QTabWidget* _tabWidget = nullptr;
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
    /// Delays the reload until the data files have not changed for a short time, as
    /// editors often write a file in multiple steps
    QTimer _reloadTimer;

    std::string _applicationPath;
    std::string _clusterPath;
    std::string _nodePath;
    bool _showShutdownButtons = false;

    QAction* _showAction = nullptr;
    QAction* _hideAction = nullptr;

    bool _isClosingApplication = false;
    bool _shouldShowDifferentDataHashMessage = false;

    /// The processes that were not known to have ended when the connection to their Node
    /// was established. The status message that the Tray sends right after connecting
    /// confirms which of them are still running; the others ended while the Node was not
    /// connected. Processes that are started after the connection was established are
    /// not included, as the Tray only learns about them after it sent its status
    std::map<Node::ID, std::vector<Process::ID>> _unconfirmedProcesses;

    /// The id of the next custom program. Custom programs have negative ids so that they
    /// can't collide with regular processes. Each one needs its own id, as the Tray
    /// ignores a request to start a process whose id it already knows. The ids reported
    /// by the Trays are skipped, as they might still run custom programs that were
    /// started before C-Troll was restarted
    int _nextCustomCommandId = -1;
};

} // namespace ctroll

#endif // __CTROLL__MAINWINDOW_H__
