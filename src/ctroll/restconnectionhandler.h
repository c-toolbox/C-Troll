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

#ifndef __CTROLL__RESTCONNECTIONHANDLER_H__
#define __CTROLL__RESTCONNECTIONHANDLER_H__

#include <QObject>

#include "cluster.h"
#include "node.h"
#include "program.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <variant>

namespace ctroll {

class RestConnectionHandler : public QObject {
Q_OBJECT
public:
    RestConnectionHandler(QObject* parent, int port,
        bool acceptOnlyLoopbackConnection = true, std::string user = "",
        std::string password = "", bool provideCustomProgramAPI = false);

signals:
    void startProgram(Cluster::ID clusterId, Program::ID programId,
        Program::Configuration::ID configurationId);
    void stopProgram(Cluster::ID clusterId, Program::ID programId,
        Program::Configuration::ID configurationId);
    void startCustomProgram(Node::ID nodeId, std::string executable,
        std::string workingDir, std::string arguments);

private slots:
    void newConnectionEstablished();
    void handleNewConnection();

private:
    void handleStartProgramMessage(QTcpSocket& socket, const Cluster& cluster,
        const Program& program, const Program::Configuration& configuration);
    void handleStopProgramMessage(QTcpSocket& socket, const Cluster& cluster,
        const Program& program, const Program::Configuration& configuration);
    void handleStartCustomProgramMessage(QTcpSocket& socket, const Cluster& cluster,
        std::string executable, std::string workingDir, std::string arguments);
    void handleStartCustomProgramMessage(QTcpSocket& socket, const Node& node,
        std::string executable, std::string workingDir, std::string arguments);
    void handleProgramInfoMessage(QTcpSocket& socket);
    void handleClusterInfoMessage(QTcpSocket& socket);
    void handleNodeInfoMessage(QTcpSocket& socket);
    void handleApiInfoMessage(QTcpSocket& socket);

    QTcpServer _server;
    const bool _hasCustomProgramAPI = false;
    const bool _acceptOnlyLoopbackConnection = true;
    const std::string _secret;
};

} // namespace ctroll

#endif // __CTROLL_RESTCONNECTIONHANDLER_H__
