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

#include "mainwindow.h"

#include "clusterwidget.h"
#include "configuration.h"
#include "database.h"
#include "favoriteswidget.h"
#include "jsonload.h"
#include "messages.h"
#include "processwidget.h"
#include "programwidget.h"
#include "restconnectionhandler.h"
#include "settingswidget.h"
#include "version.h"
#include <QApplication>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QTabBar>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <numeric>
#include <set>
#include <string_view>
#include <thread>

namespace ctroll {

MainWindow::MainWindow(std::vector<std::string> defaultTags, Configuration config)
    : _trayIcon(QIcon(":/images/C_transparent.png"), this)
{
    setWindowTitle("C-Troll");

    //
    // Set up the logging
    qInstallMessageHandler(
        // Now that the log is enabled and available, we can pipe all Qt messages to that
        [](QtMsgType, const QMessageLogContext&, const QString& msg) {
            Log("Qt", msg.toLocal8Bit().constData());
        }
    );

    _trayIcon.setToolTip("C-Troll");

    // After that create a context menu of two items
    QMenu* menu = new QMenu(this);

    // The first menu item expands the application from the tray,
    _showAction = new QAction("Show", this);
    connect(_showAction, &QAction::triggered, this, &MainWindow::show);
    menu->addAction(_showAction);

    _hideAction = new QAction("Hide", this);
    connect(_hideAction, &QAction::triggered, this, &MainWindow::hide);
    menu->addAction(_hideAction);

    // The second menu item restarts the application to reload the configuration
    QAction* restart = new QAction("Restart", this);
    restart->setToolTip("Restarts C-Troll to reload the configuration and data files");
    connect(
        restart, &QAction::triggered,
        [this]() {
            Log("Info", "Restarting C-Troll");
            _isClosingApplication = true;
            qApp->exit(RestartExitCode);
        }
    );
    menu->addAction(restart);

    // The third menu item terminates the application
    QAction* quit = new QAction("Quit", this);
    connect(
        quit, &QAction::triggered,
        [this]() {
            _isClosingApplication = true;
            qApp->quit();
        }
    );
    menu->addAction(quit);

    // Set the context menu on the icon and show the application icon in the system tray
    _trayIcon.setContextMenu(menu);
    _trayIcon.show();

    // Also connect clicking on the icon to the signal processor of this press
    connect(&_trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::iconActivated);
    connect(qApp, &QCoreApplication::aboutToQuit, &_trayIcon, &QSystemTrayIcon::hide);

    //
    // Set up the container widgets
    QWidget* center = new QWidget;
    QBoxLayout* layout = new QVBoxLayout(center);
    layout->setContentsMargins(0, 0, 0, 0);
    setCentralWidget(center);

    _tabWidget = new QTabWidget;
    _tabWidget->setTabPosition(QTabWidget::West);
    layout->addWidget(_tabWidget);

    common::Log::ref()->setLoggingFunction(
        [this](const common::LogEntry& entry) { log(entry); }
    );

    //
    // Load the data
    Log(
        "Status",
        std::format(
            "Loading data relative to '{}'", std::filesystem::current_path().string()
        )
    );
    Log("Status", std::format("Loading programs from '{}'", config.applicationPath));
    if (!std::filesystem::exists(config.applicationPath)) {
        std::string msg = std::format(
            "Could not find application path '{}' (current working directory: '{}')",
            config.applicationPath, std::filesystem::current_path().string()
        );
        QMessageBox::critical(nullptr, "Error loading", QString::fromStdString(msg));
        exit(EXIT_FAILURE);
    }

    Log("Status", std::format("Loading nodes from '{}'", config.nodePath));
    if (!std::filesystem::exists(config.nodePath)) {
        std::string msg = std::format(
            "Could not find node path '{}' (current working directory: '{}')",
            config.nodePath, std::filesystem::current_path().string()
        );
        QMessageBox::critical(nullptr, "Error loading", QString::fromStdString(msg));
        exit(EXIT_FAILURE);
    }

    Log("Status", std::format("Loading clusters from '{}'", config.clusterPath));
    if (!std::filesystem::exists(config.clusterPath)) {
        std::string msg = std::format(
            "Could not find cluster path '{}' (current working directory: '{}')",
            config.clusterPath, std::filesystem::current_path().string()
        );
        QMessageBox::critical(nullptr, "Error loading", QString::fromStdString(msg));
        exit(EXIT_FAILURE);
    }

    _applicationPath = config.applicationPath;
    _clusterPath = config.clusterPath;
    _nodePath = config.nodePath;
    _showShutdownButtons = config.showShutdownButtons;

    bool success = data::loadData(_applicationPath, _clusterPath, _nodePath);
    if (!success) {
        QMessageBox::critical(
            nullptr,
            "Error loading",
            "Error occured while loading data, inspect the Log for detailed information"
        );
    }
    data::setTagColors(config.tagColors);

    if (config.logRotation.has_value()) {
        const bool keepLog = config.logRotation->keepPrevious;
        const std::chrono::hours freq = config.logRotation->frequency;

        QTimer* timer = new QTimer(this);
        timer->setTimerType(Qt::VeryCoarseTimer);
        connect(
            timer, &QTimer::timeout,
            [keepLog]() { common::Log::ref()->performLogRotation(keepLog); }
        );
        timer->start(std::chrono::duration_cast<std::chrono::milliseconds>(freq));
    }

    // Processes
    _processesWidget = new ProcessesWidget(config.removalTimeout);
    connect(
        &_clusterConnectionHandler, &ClusterConnectionHandler::receivedTrayProcess,
        this, &MainWindow::handleTrayProcess
    );
    connect(
        &_clusterConnectionHandler, &ClusterConnectionHandler::receivedTrayStatus,
        this, &MainWindow::handleTrayStatus
    );
    connect(
        &_clusterConnectionHandler, &ClusterConnectionHandler::nodeConnected,
        this, &MainWindow::handleNodeConnected
    );
    connect(
        &_clusterConnectionHandler, &ClusterConnectionHandler::nodeDisconnected,
        this, &MainWindow::handleNodeDisconnected
    );
    connect(
        &_clusterConnectionHandler, &ClusterConnectionHandler::receivedInvalidAuthStatus,
        this, &MainWindow::handleInvalidAuth
    );
    connect(
        &_clusterConnectionHandler, &ClusterConnectionHandler::receivedProcessMessage,
        _processesWidget, &ProcessesWidget::receivedProcessMessage
    );
    connect(
        &_clusterConnectionHandler, &ClusterConnectionHandler::receivedErrorMessage,
        this, &MainWindow::handleErrorMessage
    );
    connect(
        _processesWidget, &ProcessesWidget::killProcess,
        this, &MainWindow::stopProcess
    );
    connect(
        _processesWidget, &ProcessesWidget::killAllProcesses,
        [this]() { killAllProcesses(Cluster::ID(-1)); }
    );

    // Set up the tab widget. The tabs that show the loaded data are placed in front of
    // these tabs and are recreated whenever the data files change
    _tabWidget->addTab(_processesWidget, "Processes");
    _tabWidget->addTab(&_logWidget, "Log");
    _tabWidget->addTab(new SettingsWidget(config, "config.json"), "Settings");

    const bool anyMissingTags = std::ranges::any_of(
        defaultTags,
        [](const std::string& tag) { return !data::tags().contains(tag); }
    );
    if (anyMissingTags) {
        Log(
            "Status",
            "Started C-Troll with default tags, one of which did not exist. Removing the "
            "ones that did not exist"
        );
    }
    createDataWidgets(std::vector<std::vector<std::string>>{ defaultTags });
    _tabWidget->setCurrentIndex(0);

    // Open with a size that fits every tab, keeping the room for the Favorites tab even
    // if it is currently not part of the tab widget
    ensurePolished();
    const QTabBar* tabBar = _tabWidget->tabBar();
    const int nTabs = tabBar->count();
    const int nMaxTabs = _favoritesWidget ? nTabs : nTabs + 1;
    const int tabBarHeight = (tabBar->sizeHint().height() * nMaxTabs) / nTabs;
    resize(width(), std::max(height(), tabBarHeight));

    _clusterConnectionHandler.initialize();


    if (config.restLoopback.has_value()) {
        _restLoopbackHandler = new RestConnectionHandler(
            this,
            config.restLoopback->port,
            true, // only accept local connection
            config.restLoopback->username,
            config.restLoopback->password,
            config.restLoopback->allowCustomPrograms
        );

        connect(
            _restLoopbackHandler, &RestConnectionHandler::startProgram,
            this, &MainWindow::startProgram
        );
        connect(
            _restLoopbackHandler, &RestConnectionHandler::stopProgram,
            this, &MainWindow::stopProgram
        );
        connect(
            _restLoopbackHandler, &RestConnectionHandler::startCustomProgram,
            this, &MainWindow::startCustomProgram
        );
    }

    if (config.restGeneral.has_value()) {
        _restGeneralHandler = new RestConnectionHandler(
            this,
            config.restGeneral->port,
            false, // do not only accept local connection
            config.restGeneral->username,
            config.restGeneral->password,
            config.restGeneral->allowCustomPrograms
        );

        connect(
            _restGeneralHandler, &RestConnectionHandler::startProgram,
            this, &MainWindow::startProgram
        );
        connect(
            _restGeneralHandler, &RestConnectionHandler::stopProgram,
            this, &MainWindow::stopProgram
        );
        connect(
            _restGeneralHandler, &RestConnectionHandler::startCustomProgram,
            this, &MainWindow::startCustomProgram
        );
    }

    auto maybeShowMessages = [this]() {
        if (_shouldShowDifferentDataHashMessage) {
            constexpr const char* Text = "Received information from a tray about a "
                "running process that was started from a controller with a different set "
                "of configurations. Depending on what was changed this might lead to "
                "very strange behavior";
            _trayIcon.showMessage("Different Data", Text, QSystemTrayIcon::Warning);
            Log("Warning", Text);
            _shouldShowDifferentDataHashMessage = false;
        }
    };

    // A permanently running timer that will check every 5 seconds if a new tray has
    // connected and should show a message if the data hash has changed
    QTimer* longTermTimer = new QTimer(this);
    longTermTimer->setTimerType(Qt::VeryCoarseTimer);
    connect(longTermTimer, &QTimer::timeout, maybeShowMessages);
    longTermTimer->start(std::chrono::seconds(5));

    // Don't want to wait 5 seconds for the first message, so we check once after 250ms
    QTimer::singleShot(std::chrono::milliseconds(250), maybeShowMessages);

    // Reload the data whenever the data files change on disk
    _reloadTimer.setSingleShot(true);
    _reloadTimer.setInterval(std::chrono::milliseconds(500));
    connect(&_reloadTimer, &QTimer::timeout, this, &MainWindow::reloadData);

    watchDataFiles(QString::fromStdString(_applicationPath));
    watchDataFiles(QString::fromStdString(_clusterPath));
    watchDataFiles(QString::fromStdString(_nodePath));

    connect(
        &_watcher, &QFileSystemWatcher::directoryChanged,
        [this](const QString& path) {
            // Files or folders might have been added to the directory
            watchDataFiles(path);
            _reloadTimer.start();
        }
    );
    connect(
        &_watcher, &QFileSystemWatcher::fileChanged,
        [this](const QString& path) {
            if (!_watcher.files().contains(path) && QFile(path).exists()) {
                // The file was deleted, but has been recreated directly again, in which
                // case we have to continue watching it
                _watcher.addPath(path);
            }
            _reloadTimer.start();
        }
    );
}

void MainWindow::watchDataFiles(const QString& path) {
    QStringList paths = { path };
    QDirIterator it(
        path,
        { "*.json", "*.lua" },
        // The name filters only apply to the files, so all subdirectories are listed
        QDir::Files | QDir::AllDirs | QDir::NoDotAndDotDot,
        QDirIterator::Subdirectories
    );
    while (it.hasNext()) {
        paths.append(it.next());
    }

    const QStringList files = _watcher.files();
    const QStringList directories = _watcher.directories();
    paths.removeIf(
        [&files, &directories](const QString& p) {
            return files.contains(p) || directories.contains(p);
        }
    );
    if (!paths.isEmpty()) {
        _watcher.addPaths(paths);
    }
}

void MainWindow::reloadData() {
    // Recreating the widgets while a dialog or a menu is open would delete the widget
    // that opened it, so the reload has to wait until it is closed
    if (QApplication::activeModalWidget() || QApplication::activePopupWidget()) {
        _reloadTimer.start();
        return;
    }

    Log("Status", "The data files on disk have changed. Reloading the data");

    // Remember the state of the widgets that are recreated so that it can be restored
    const int currentTab = _tabWidget->currentIndex();
    const bool hadFavorites = _favoritesWidget != nullptr;
    const std::vector<std::vector<std::string>> selectedTags =
        _programWidget->selectedTags();
    const QString searchText = _programWidget->searchText();

    try {
        data::reloadData(_applicationPath, _clusterPath, _nodePath);
    }
    catch (const std::runtime_error& e) {
        // The data is unchanged, so the existing widgets remain valid
        const std::string text = std::format(
            "The data files on disk have changed, but could not be loaded: {}. The "
            "previous data is still used until the files are fixed", e.what()
        );
        Log("Error", text);
        _trayIcon.showMessage(
            "Error loading data",
            QString::fromStdString(text),
            QSystemTrayIcon::Warning
        );
        return;
    }

    setUpdatesEnabled(false);
    destroyDataWidgets();
    createDataWidgets(selectedTags);
    _programWidget->setSearchText(searchText);

    // Keep showing the same tab, accounting for the Favorites tab that might have been
    // added or removed in front of it
    const int offset = (_favoritesWidget ? 1 : 0) - (hadFavorites ? 1 : 0);
    _tabWidget->setCurrentIndex(std::max(currentTab + offset, 0));
    setUpdatesEnabled(true);

    _clusterConnectionHandler.updateNodes();

    // The new widgets have to learn about the processes that were started before the
    // reload and about the connection status of the nodes
    for (const Process* process : data::processes()) {
        _programWidget->processUpdated(process->id);
        if (_favoritesWidget) {
            _favoritesWidget->processUpdated(process->id);
        }
    }
    for (const Cluster* cluster : data::clusters()) {
        for (const Node* node : data::findNodesForCluster(*cluster)) {
            _programWidget->connectedStatusChanged(cluster->id, node->id);
            if (_favoritesWidget) {
                _favoritesWidget->connectedStatusChanged(cluster->id, node->id);
            }
        }
    }

    constexpr const char* Text = "The data files on disk have changed and were reloaded";
    Log("Info", Text);
    _trayIcon.showMessage("New Data", Text);
}

void MainWindow::createDataWidgets(
                                const std::vector<std::vector<std::string>>& selectedTags)
{
    assert(!_favoritesWidget && !_programWidget && !_clustersWidget);

    // Favorites
    if (programs::hasFavorites()) {
        _favoritesWidget = new programs::FavoritesWidget;
        connect(
            _favoritesWidget, &programs::FavoritesWidget::startProgram,
            this, &MainWindow::startProgram
        );
        connect(
            _favoritesWidget, &programs::FavoritesWidget::restartProcess,
            this, &MainWindow::startProcess
        );
        connect(
            _favoritesWidget, &programs::FavoritesWidget::stopProcess,
            this, &MainWindow::stopProcess
        );
        connect(
            &_clusterConnectionHandler, &ClusterConnectionHandler::connectedStatusChanged,
            _favoritesWidget, &programs::FavoritesWidget::connectedStatusChanged
        );
    }


    // Programs
    _programWidget = new programs::ProgramsWidget;

    // Tags that no longer exist can't be selected. The groups themselves are kept, even
    // if they end up empty, so that the layout of the tag groups stays the same
    std::vector<std::vector<std::string>> tagGroups = selectedTags;
    for (std::vector<std::string>& tags : tagGroups) {
        std::erase_if(
            tags,
            [](const std::string& tag) { return !data::tags().contains(tag); }
        );
    }
    _programWidget->selectTags(tagGroups);
    connect(
        _programWidget, &programs::ProgramsWidget::startProgram,
        this, &MainWindow::startProgram
    );
    connect(
        _programWidget, &programs::ProgramsWidget::stopProgram,
        this, &MainWindow::stopProgram
    );
    connect(
        _programWidget, &programs::ProgramsWidget::restartProcess,
        this, &MainWindow::startProcess
    );
    connect(
        _programWidget, &programs::ProgramsWidget::stopProcess,
        this, &MainWindow::stopProcess
    );
    connect(
        _programWidget, &programs::ProgramsWidget::startCustomProgram,
        this, &MainWindow::startCustomProgram
    );
    connect(
        &_clusterConnectionHandler, &ClusterConnectionHandler::connectedStatusChanged,
        _programWidget, &programs::ProgramsWidget::connectedStatusChanged
    );


    // Clusters
    _clustersWidget = new ClustersWidget(_showShutdownButtons);
    connect(
        &_clusterConnectionHandler, &ClusterConnectionHandler::connectedStatusChanged,
        _clustersWidget, &ClustersWidget::connectedStatusChanged
    );
    connect(
        _clustersWidget, &ClustersWidget::killProcesses,
        this, QOverload<Node::ID>::of(&MainWindow::killAllProcesses)
    );
    connect(_clustersWidget, &ClustersWidget::killTray, this, &MainWindow::killTray);
    connect(
        _clustersWidget, &ClustersWidget::restartNode,
        this, &MainWindow::restartNode
    );
    connect(
        _clustersWidget, &ClustersWidget::shutdownNode,
        this, &MainWindow::shutdownNode
    );


    // These tabs are always in front of the remaining tabs
    int index = 0;
    if (_favoritesWidget) {
        _tabWidget->insertTab(index, _favoritesWidget, "Favorites");
        index++;
    }
    _tabWidget->insertTab(index, _programWidget, "Programs");
    index++;
    _tabWidget->insertTab(index, _clustersWidget, "Clusters");
}

void MainWindow::destroyDataWidgets() {
    // The widgets are deleted immediately rather than with `deleteLater` as they refer to
    // the loaded data, which is replaced right afterwards. Deleting them also removes
    // their tabs and their signal connections
    delete _favoritesWidget;
    _favoritesWidget = nullptr;
    delete _programWidget;
    _programWidget = nullptr;
    delete _clustersWidget;
    _clustersWidget = nullptr;
}

void MainWindow::log(const common::LogEntry& entry) {
    _logWidget.appendMessage(entry);
}

void MainWindow::processUpdated(Process::ID processId) {
    _processesWidget->processUpdated(processId);
    if (_programWidget) {
        _programWidget->processUpdated(processId);
    }
    if (_favoritesWidget) {
        _favoritesWidget->processUpdated(processId);
    }
}

void MainWindow::handleTrayProcess(common::ProcessStatusMessage status) {
    const Process* process = data::findProcess(Process::ID(status.processId));
    if (!process) {
        // This state might happen if C-Troll was restarted while programs were
        // still running on the trays, if we than issue a killall command, we are
        // handed back a process id that we don't know.
        return;
    }

    data::setProcessStatus(process->id, status.status);

    // The process was already known to us, which should always be the case
    processUpdated(process->id);
}

void MainWindow::handleNodeConnected(Node::ID nodeId) {
    // The Tray reports the processes that are still running right after the connection
    // is established (see `handleTrayStatus`)
    std::vector<Process::ID>& unconfirmed = _unconfirmedProcesses[nodeId];
    unconfirmed.clear();
    for (const Process* process : data::processes()) {
        using Status = common::ProcessStatusMessage::Status;
        const bool mightBeRunning =
            process->status == Status::Unknown ||
            process->status == Status::Starting ||
            process->status == Status::Running;
        if (process->nodeId == nodeId && mightBeRunning) {
            unconfirmed.push_back(process->id);
        }
    }
}

void MainWindow::handleNodeDisconnected(Node::ID nodeId) {
    _unconfirmedProcesses.erase(nodeId);

    // Without a connection, there is no way to know whether the processes are still
    // running. This is resolved once the connection is established again
    for (const Process* process : data::processes()) {
        using Status = common::ProcessStatusMessage::Status;
        const bool isRunning =
            process->status == Status::Starting || process->status == Status::Running;
        if (process->nodeId == nodeId && isRunning) {
            data::setProcessStatus(process->id, Status::Unknown);
            processUpdated(process->id);
        }
    }
}

void MainWindow::handleTrayStatus(Node::ID nodeId, common::TrayStatusMessage status) {
    // Custom programs that are still running on the Tray keep their ids, which therefore
    // can't be used for new custom programs
    for (const common::TrayStatusMessage::ProcessInfo& pi : status.processes) {
        if (pi.processId < 0) {
            _nextCustomCommandId = std::min(_nextCustomCommandId, pi.processId - 1);
        }
    }

    // The status lists every process that is running on the Tray, so the processes that
    // we expected to be running on this node, but that are not listed, have ended while
    // the node was not connected, for example because the Tray or the computer restarted
    std::vector<Process::ID> confirmed;
    if (auto it = _unconfirmedProcesses.find(nodeId);  it != _unconfirmedProcesses.end()) {
        const std::vector<Process::ID> unconfirmed = std::move(it->second);
        _unconfirmedProcesses.erase(it);

        for (const Process::ID pid : unconfirmed) {
            const Process* process = data::findProcess(pid);
            if (!process) {
                continue;
            }

            const bool isRunning = std::ranges::any_of(
                status.processes,
                [pid](const common::TrayStatusMessage::ProcessInfo& pi) {
                    return pi.processId == pid.v;
                }
            );
            using Status = common::ProcessStatusMessage::Status;
            if (isRunning) {
                confirmed.push_back(pid);
                if (process->status == Status::Unknown) {
                    data::setProcessStatus(pid, Status::Running);
                }
            }
            else {
                const Node* node = data::findNode(nodeId);
                const Program* program = data::findProgram(process->programId);
                std::string name = "unknown program";
                if (process->customProgram.has_value()) {
                    name = process->customProgram->executable;
                }
                else if (program) {
                    name = program->name;
                }
                Log(
                    "Status",
                    std::format(
                        "Process {} ({}) on node {} is no longer running",
                        pid.v, name, node ? node->name : "unknown"
                    ),
                    node ? node->name : ""
                );
                data::setProcessStatus(pid, Status::NormalExit);
            }
            processUpdated(pid);
        }
    }

    if (status.processes.empty()) {
        // Nothing to do here
        return;
    }

    // We need to sort the incoming status messages as we need to figure out which
    // id values for new processes we should use
    std::ranges::sort(
        status.processes,
        {},
        &common::TrayStatusMessage::ProcessInfo::processId
    );
    const int hightestId = status.processes.back().processId;
    Process::setNextIdIfHigher(hightestId + 1);

    for (const common::TrayStatusMessage::ProcessInfo& pi : status.processes) {
        const Process::ID pid = Process::ID(pi.processId);

        // We need to check if a process with this ID already exists as we might
        // have made two connections to the node under two different IP addresses
        const Process* proc = data::findProcess(pid);
        if (proc) {
            if (std::ranges::find(confirmed, pid) == confirmed.end()) {
                Log(
                    "Status",
                    std::format("Ignoring process with duplicate id {}", pi.processId)
                );
            }
            continue;
        }

        std::unique_ptr<Process> process;
        if (pi.processId < 0) {
            // A custom program doesn't refer to the data files. The node is taken from
            // the connection, as older versions of C-Troll didn't send it to the Tray
            process = std::make_unique<Process>(
                pid,
                nodeId,
                Process::CustomProgram {
                    .executable = pi.executable,
                    .arguments = pi.commandlineParameters
                }
            );
        }
        else {
            if (pi.dataHash != data::dataHash()) {
                _shouldShowDifferentDataHashMessage = true;
            }

            process = std::make_unique<Process>(
                pid,
                Program::ID(pi.programId),
                Program::Configuration::ID(pi.configurationId),
                Cluster::ID(pi.clusterId),
                Node::ID(pi.nodeId),
                pi.templateValues
            );
        }
        process->status = common::ProcessStatusMessage::Status::Running;
        data::addProcess(std::move(process));
        _processesWidget->processAdded(pid);
        if (_programWidget) {
            _programWidget->processUpdated(pid);
        }
        if (_favoritesWidget) {
            _favoritesWidget->processUpdated(pid);
        }
    }
}

void MainWindow::handleInvalidAuth(Node::ID id, common::InvalidAuthMessage) {
    const Node* node = data::findNode(id);
    assert(node);

    // The cluster overview shows this as a separate state on the connection indicator, so
    // there is no need to interrupt the user with a dialog
    Log(
        "Status",
        std::format(
            "The Tray on node {} refused the connection as this computer is not one of "
            "the addresses that it accepts connections from",
            node->name
        ),
        node->name
    );
}

void MainWindow::handleErrorMessage(Node::ID id, common::ErrorOccurredMessage message) {
    const Node* node = data::findNode(id);
    assert(node);

    std::string msg = std::accumulate(
        message.lastMessages.begin(), message.lastMessages.end(),
        std::string(""),
        [](const std::string& lhs, const std::string& rhs) { return lhs + "\n\n" + rhs; }
    );
    QMessageBox::critical(
        this,
        "Tray error",
        QString::fromStdString(std::format(
            "Node {} reported a critical error. It said: \n{}\n\nThe last {} messages "
            "that were received on that node were:\n\n{}",
            node->name, message.error, message.lastMessages.size(), msg
        ))
    );
}

void MainWindow::startProgram(Cluster::ID clusterId, Program::ID programId,
                              Program::Configuration::ID configId,
                              Program::TemplateValues values)
{
    // We don't want to make sure that the program isn't already running as it might be
    // perfectly valid to start the program multiple times

    const Cluster* cluster = data::findCluster(clusterId);
    assert(cluster);

    const Program* p = data::findProgram(programId);
    assert(p);

    // If the program has a preStart script, we need to execute it first and wait until it
    // is finished
    if (!p->preStart.empty()) {
        Log("Program", "Starting pre-start script");
        QProcess proc;
        proc.startCommand(QString::fromStdString(p->preStart));
        proc.waitForFinished(-1);
    }

    // We store the values of all templates, not only the ones that were chosen, so that a
    // restarted process keeps using the same values even if the defaults change
    values = templateValues(*p, values);

    for (const std::string& nodeName : cluster->nodes) {
        const Node* node = data::findNode(nodeName);
        auto proc = std::make_unique<Process>(
            programId, configId, clusterId, node->id, values
        );
        Process::ID id = proc->id;
        data::addProcess(std::move(proc));

        startProcess(id);
        _processesWidget->processAdded(id);

        // If the program wants, we need to sleep for a duration before submitting the
        // next process
        if (p->delay.has_value()) {
            std::this_thread::sleep_for(*p->delay);
        }
    }
}

void MainWindow::startCustomProgram(Node::ID nodeId, std::string executable,
                                    std::string workingDir, std::string arguments)
{
    const Node* n = data::findNode(nodeId);
    assert(n);

    const Process::ID id = Process::ID(_nextCustomCommandId);
    _nextCustomCommandId--;

    common::StartCommandMessage command;
    command.id = id.v;
    command.executable = std::move(executable);
    command.workingDirectory = std::move(workingDir);
    command.commandlineParameters = std::move(arguments);
    command.nodeId = nodeId.v;

    // The process is stored like any other, so that it shows up in the list of processes
    // and can be stopped from there
    auto process = std::make_unique<Process>(
        id,
        nodeId,
        Process::CustomProgram {
            .executable = command.executable,
            .arguments = command.commandlineParameters
        }
    );
    data::addProcess(std::move(process));

    _clusterConnectionHandler.sendMessage(*n, command);
    _processesWidget->processAdded(id);
}

void MainWindow::stopProgram(Cluster::ID clusterId, Program::ID programId,
                             Program::Configuration::ID configurationId) const
{
    // First, collect all the processes that belong to this program combination
    std::vector<const Process*> processes;
    for (const Process* process : data::processes()) {
        assert(process);
        const bool clusterMatch = (process->clusterId == clusterId);
        const bool programMatch = (process->programId == programId);
        const bool configurationMatch = (process->configurationId == configurationId);

        if (clusterMatch && programMatch && configurationMatch) {
            processes.push_back(process);
        }
    }

    for (const Process* process : processes) {
        stopProcess(process->id);
    }
}

void MainWindow::startProcess(Process::ID processId) const {
    const Process* process = data::findProcess(processId);
    if (!process) {
        Log(
            "MainWindow::startProcess",
            std::format("Could not find process with id {}", processId.v)
        );
        return;
    }
    const Node* node = data::findNode(process->nodeId);
    if (!node) {
        Log(
            "MainWindow::startProcess",
            std::format("Could not find node with id {}", process->nodeId.v)
        );
        return;
    }

    std::optional<common::StartCommandMessage> command = startProcessCommand(*process);
    if (!command.has_value()) {
        return;
    }

    _clusterConnectionHandler.sendMessage(*node, *command);
}

void MainWindow::stopProcess(Process::ID processId) const {
    const Process* process = data::findProcess(processId);
    if (!process) {
        Log(
            "MainWindow::stopProcess",
            std::format("Could not find process with id {}", processId.v)
        );
        return;
    }
    const Node* node = data::findNode(process->nodeId);
    if (!node) {
        Log(
            "MainWindow::stopProcess",
            std::format("Could not find node with id {}", process->nodeId.v)
        );
        return;
    }

    common::ExitCommandMessage command = exitProcessCommand(*process);

    _clusterConnectionHandler.sendMessage(*node, command);
}

void MainWindow::killAllProcesses(Cluster::ID id) const {
    Log("Sending", "Send message to stop all programs");

    std::vector<const Node*> nodes;
    if (id.v == -1) {
        // Send kill command to all clusters
        for (const Cluster* cluster : data::clusters()) {
            std::vector<const Node*> ns = data::findNodesForCluster(*cluster);
            std::ranges::copy(ns, std::back_inserter(nodes));
        }

        // We have probably picked up a number of duplicates in this process as nodes can
        // be specified in multiple clusters
        std::ranges::sort(nodes);
        const auto [first, last] = std::ranges::unique(nodes);
        nodes.erase(first, last);
    }
    else {
        // We want to send the kill command only to the nodes of a specific cluster
        const Cluster* cluster = data::findCluster(id);
        nodes = data::findNodesForCluster(*cluster);
    }

    for (const Node* node : nodes) {
        if (!node->isConnected) {
            continue;
        }

        common::KillAllMessage command;
        _clusterConnectionHandler.sendMessage(*node, command);
    }
}

void MainWindow::killAllProcesses(Node::ID id) const {
    const Node* node = data::findNode(id);
    assert(node);

    common::KillAllMessage command;
    _clusterConnectionHandler.sendMessage(*node, command);
}

void MainWindow::killTray(Node::ID id) const {
    Log("Sending", std::format("Send message to kill Tray on {}", id.v));
    const Node* node = data::findNode(id);
    assert(node);

    common::KillTrayMessage command;
    _clusterConnectionHandler.sendMessage(*node, command);
}

void MainWindow::restartNode(Node::ID id) const {
    Log("Sending", std::format("Send message to restart node {}", id.v));
    const Node* node = data::findNode(id);
    assert(node);

    common::RestartNodeMessage command;
    _clusterConnectionHandler.sendMessage(*node, command);
}

void MainWindow::shutdownNode(Node::ID id) const {
    Log("Sending", std::format("Send message to shut down node {}", id.v));
    const Node* node = data::findNode(id);
    assert(node);

    common::ShutdownNodeMessage command;
    _clusterConnectionHandler.sendMessage(*node, command);
}

// The method that handles the closing event of the application window
void MainWindow::closeEvent(QCloseEvent* event) {
    if (_isClosingApplication) {
        // We are closing the appliation via the system tray, so we don't interfere
        return;
    }

    // If the window is visible, and the checkbox is checked, then the completion of the
    // application. Ignored, and the window simply hides that accompanied the
    // corresponding pop-up message
    if (isVisible()) {
        event->ignore();
        hide();

        _trayIcon.showMessage(
            "C-Troll",
            "C-Troll is still running in the background",
            QSystemTrayIcon::Information,
            1000
        );
    }
}

void MainWindow::changeEvent(QEvent* event) {
    if (event->type() == QEvent::WindowStateChange) {
        // Hide the taskbar icon if the window is minimized
        if (isMinimized()) {
            hide();
        }
        event->ignore();
    }
}

// The method that handles click on the application icon in the system tray
void MainWindow::iconActivated(QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::Trigger) {
        // If the window is visible, it is hidden
        // Conversely, if hidden, it unfolds on the screen
        if (isVisible()) {
            hide(); // Hide the taskbar icon

        }
        else {
            show(); // Show the taskbar icon
            showNormal(); // Bring the window to the front

        }
    }
}

void MainWindow::showEvent(QShowEvent*) {
    _showAction->setVisible(false);
    _hideAction->setVisible(true);
}

void MainWindow::hideEvent(QHideEvent*) {
    _showAction->setVisible(true);
    _hideAction->setVisible(false);
}

} // namespace ctroll
