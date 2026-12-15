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

#ifndef __TRAY__MAINWINDOW_H__
#define __TRAY__MAINWINDOW_H__

#include <QMainWindow>

#include "logging.h"
#include "processhandler.h"
#include <QIcon>
#include <QSystemTrayIcon>

class QAction;
class QCloseEvent;
class QEvent;
class QHideEvent;
class QShowEvent;

namespace tray {

class CentralWidget;

class MainWindow : public QMainWindow {
Q_OBJECT
public:
    MainWindow();

    void setPort(int port);

    void log(const common::LogEntry& entry);

public slots:
    void newConnection(const std::string& peerAddress);
    void closedConnection(const std::string& peerAddress);

    void newProcess(ProcessHandler::ProcessInfo process);
    void endedProcess(ProcessHandler::ProcessInfo process);

protected:
    void closeEvent(QCloseEvent* event);
    void changeEvent(QEvent* event);

    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private slots:
    void iconActivated(QSystemTrayIcon::ActivationReason reason);

private:
    CentralWidget* _centralWidget = nullptr;
    QSystemTrayIcon* _trayIcon = nullptr;

    QAction* _showAction = nullptr;
    QAction* _hideAction = nullptr;

    QIcon _onlineIcon;
    QIcon _offlineIcon;
};

} // namespace tray

#endif // __TRAY__MAINWINDOW_H__
