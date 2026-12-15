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

#include "sockethandler.h"

#include "jsonsocket.h"
#include "logging.h"
#include "messages.h"
#include <QHostAddress>
#include <QMessageBox>
#include <QTcpSocket>
#include <Windows.h>
#include <algorithm>
#include <iostream>
#include <iterator>
#include <memory>
#include <numeric>

namespace {
    std::string currentTime() {
        SYSTEMTIME t = {};
        GetLocalTime(&t);

        return std::format(
            "{:0>4}-{:0>2}-{:0>2} {:0>2}:{:0>2}:{:0>2}.{:0<3}",
            t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds
        );
    }

    void Debug(std::string msg) {
        ::Debug("SocketHandler", std::move(msg));
    }
} // namespace

namespace tray {

SocketHandler::SocketHandler(int port, const std::vector<std::string>& allowedAddresses)
    : _allowList(allowedAddresses)
    , _allowAnyAddress(allowedAddresses.empty())
{
    Debug("Creating socket handler");
    Log("Status", std::format("Listening on port: {}", port));

    for (const std::string& entry : _allowList.invalidEntries()) {
        Log("Error", std::format("Ignoring malformed allowed address '{}'", entry));
    }

    if (_allowAnyAddress) {
        Log(
            "Status",
            "No allowed addresses were configured. Every address is able to control this "
            "Tray, which is only safe on a trusted network"
        );
    }
    else {
        // If every configured entry was malformed the list ends up empty, in which case
        // all connections are refused rather than silently allowing everything
        const std::string addresses = std::accumulate(
            allowedAddresses.begin(),
            allowedAddresses.end(),
            std::string(),
            [](const std::string& lhs, const std::string& rhs) {
                return lhs.empty() ? rhs : lhs + ", " + rhs;
            }
        );
        Log("Status", std::format("Allowed addresses: {}", addresses));
    }

    const bool success = _server.listen(QHostAddress::Any, static_cast<quint16>(port));
    if (!success) {
        std::string msg = std::format("Failed to listen on port {}", port);
        QMessageBox::critical(nullptr, "Socket Creation", QString::fromStdString(msg));
        Log("Error", msg);
        exit(EXIT_FAILURE);
    }
    connect(
        &_server, &QTcpServer::newConnection,
        this, &SocketHandler::newConnectionEstablished
    );
}

SocketHandler::~SocketHandler() {
    Debug("Destroying socket handler");
}

std::array<SocketHandler::MessageLog, 3> SocketHandler::lastMessages() const {
    return _lastMessages;
}

void SocketHandler::handleMessage(nlohmann::json message, common::JsonSocket* socket) {
    Debug(std::format("Received message: {}", message.dump(2)));
    emit messageReceived(std::move(message), socket->peerAddress());
}

void SocketHandler::sendMessage(const nlohmann::json& message, bool printMessage) {
    for (common::JsonSocket* jsonSocket : _sockets) {
        std::string peer = jsonSocket->peerAddress();
        if (printMessage) {
            Log(std::format("Sending [{}]", peer), message.dump(), peer);
        }
        jsonSocket->write(message);
    }
}

void SocketHandler::disconnected(common::JsonSocket* socket) {
    Debug(std::format("Disconnected remote socket to {}", socket->peerAddress()));

    auto ptr = std::ranges::find(_sockets, socket);
    if (ptr != _sockets.end()) {
        (*ptr)->deleteLater();
        _sockets.erase(ptr);
        Log(
            "Status",
            std::format("Socket from {} disconnected", socket->peerAddress()),
            socket->peerAddress()
        );

        emit closedConnection(socket->peerAddress());
    }
    else {
        Debug("Could not find socket");
    }
}

void SocketHandler::newConnectionEstablished() {
    while (_server.hasPendingConnections()) {
        std::unique_ptr<QTcpSocket> incoming =
            std::unique_ptr<QTcpSocket>(_server.nextPendingConnection());
        const QHostAddress peer = incoming->peerAddress();

        common::JsonSocket* socket = new common::JsonSocket(std::move(incoming));

        if (!_allowAnyAddress && !_allowList.contains(peer)) {
            Log("Status", std::format(
                "Rejected connection from {} as it is not an allowed address",
                peer.toString().toStdString()
            ));

            // Tell the other side why it is dropped so that C-Troll can report a
            // misconfigured allow list instead of an unexplained disconnect
            common::InvalidAuthMessage invalidAuthMsg;
            socket->write(invalidAuthMsg);
            socket->disconnectFromHost();
            socket->deleteLater();
            continue;
        }

        Debug(std::format("Creating new connection to {}", socket->peerAddress()));

        connect(
            socket, &common::JsonSocket::disconnected,
            [this, socket]() { disconnected(socket); }
        );

        connect(
            socket, &common::JsonSocket::messageReceived,
            [this, socket](nlohmann::json message) {
                try {
                    // We store a copy of the last n messages to be able to print those in
                    // case of a catastrophic error
                    std::ranges::rotate(_lastMessages, std::prev(_lastMessages.end()));

                    MessageLog ml = {
                        .time = currentTime(),
                        .message = message,
                        .peer = socket->peerAddress()
                    };
                    _lastMessages.front() = std::move(ml);

                    handleMessage(message, socket);
                }
                catch (const std::exception& e) {
                    Log("Message Decode", e.what());
                }
            }
        );

        _sockets.push_back(socket);
        Log(
            "Status",
            std::format("Socket connected from {}", socket->peerAddress()),
            socket->peerAddress()
        );

        common::TrayConnectedMessage msg;
        Log(
            std::format("Sending [{}]", socket->peerAddress()),
            nlohmann::json(msg).dump(),
            socket->peerAddress()
        );
        socket->write(msg);

        emit newConnection(socket->peerAddress());
    }
}

} // namespace tray
