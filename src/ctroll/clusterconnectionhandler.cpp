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

#include "clusterconnectionhandler.h"

#include "database.h"
#include "logging.h"
#include "messages.h"
#include "node.h"
#include <QTimer>
#include <assert.h>

namespace {
    constexpr std::string_view stateToString(QAbstractSocket::SocketState state) {
        switch (state) {
            case QAbstractSocket::SocketState::UnconnectedState: return "Unconnected";
            case QAbstractSocket::SocketState::HostLookupState:  return "Host Lookup";
            case QAbstractSocket::SocketState::ConnectingState:  return "Connecting";
            case QAbstractSocket::SocketState::ConnectedState:   return "Connected";
            case QAbstractSocket::SocketState::BoundState:       return "Bound";
            case QAbstractSocket::SocketState::ListeningState:   return "Listening";
            case QAbstractSocket::SocketState::ClosingState:     return "Closing";
        }
        throw std::logic_error("Missing case label");
    }
} // namespace

namespace ctroll {

ClusterConnectionHandler::~ClusterConnectionHandler() {
    // We need to do the deletion this way since there will be messages pending for the
    // JsonSocket on the event queue (particuarly the signalling that the connection is
    // closed.  So we keep the actual values around while the destructor is running and
    // only delete the sockets in the next tick (see `deleteLater`)
    for (std::pair<const Node::ID, Connection>& p : _sockets) {
        QObject::disconnect(p.second.socket.get());
        p.second.socket.release()->deleteLater();
    }
    _sockets.clear();
}

void ClusterConnectionHandler::initialize() {
    for (const Node* node : data::nodes()) {
        connectToNode(*node);
    }

    QTimer* timer = new QTimer(this);
    connect(
        timer, &QTimer::timeout,
        [this]() {
            for (const std::pair<const Node::ID, Connection>& p : _sockets) {
                // Try to reconnect all sockets that are currently unconnected
                const common::JsonSocket* socket = p.second.socket.get();
                if (socket->state() == QAbstractSocket::SocketState::UnconnectedState) {
                    p.second.socket->connectToHost(p.second.ipAddress, p.second.port);
                }
            }
        }
    );
    timer->start(std::chrono::milliseconds(2500));
}

void ClusterConnectionHandler::updateNodes() {
    // Close the connections to Nodes that no longer exist or whose address has changed
    for (auto it = _sockets.begin(); it != _sockets.end();) {
        const Node* node = data::findNode(it->first);
        const bool isUnchanged = node && node->ipAddress == it->second.ipAddress &&
            node->port == it->second.port;
        if (isUnchanged) {
            ++it;
            continue;
        }

        Log(
            "ClusterConnectionHandler",
            std::format(
                "Closing connection to {}:{}", it->second.ipAddress, it->second.port
            )
        );

        // The socket is removed from the list before the connection is closed, which
        // causes all of its remaining signals to be ignored. Otherwise the state changes
        // of the closing connection would be attributed to the Node with the same id
        std::unique_ptr<common::JsonSocket> socket = std::move(it->second.socket);
        it = _sockets.erase(it);
        socket->disconnectFromHost();
        socket.release()->deleteLater();
    }

    // Open the connections to all Nodes that are new or whose address has changed
    for (const Node* node : data::nodes()) {
        if (!_sockets.contains(node->id)) {
            connectToNode(*node);
        }
    }
}

void ClusterConnectionHandler::connectToNode(const Node& node) {
    // This handler keeps the sockets to the tray applications open
    std::unique_ptr<QTcpSocket> socket = std::make_unique<QTcpSocket>();
    QTcpSocket* tcpSocket = socket.get();

    std::unique_ptr<common::JsonSocket> jsonSocket =
        std::make_unique<common::JsonSocket>(std::move(socket));
    common::JsonSocket* s = jsonSocket.get();

    connect(
        tcpSocket, &QAbstractSocket::stateChanged,
        this,
        [this, id = node.id, s](QAbstractSocket::SocketState state) {
            if (isCurrentSocket(id, s)) {
                handleSocketStateChange(id, state);
            }
        }
    );

    connect(
        s, &common::JsonSocket::messageReceived,
        this,
        [this, id = node.id, s](nlohmann::json message) {
            if (!isCurrentSocket(id, s)) {
                return;
            }

            try {
                handleMessage(message, id);
            }
            catch (const std::exception& e) {
                Log(
                    "ClusterConnectionHandler",
                    std::format(
                        "Caught exception {} when receiving message {}",
                        e.what(), message.dump()
                    )
                );
            }
        }
    );

    _sockets[node.id] = Connection{
        .socket = std::move(jsonSocket),
        .ipAddress = node.ipAddress,
        .port = node.port
    };
    s->connectToHost(node.ipAddress, node.port);
}

bool ClusterConnectionHandler::isCurrentSocket(Node::ID nodeId,
                                               const common::JsonSocket* socket) const
{
    const auto it = _sockets.find(nodeId);
    return it != _sockets.end() && it->second.socket.get() == socket;
}

void ClusterConnectionHandler::handleSocketStateChange(Node::ID nodeId,
                                                       QAbstractSocket::SocketState state)
{
    // A connection that is closed usually passes through the closing state, but one that
    // fails, for example because the Tray stopped answering the keep-alive probes, might
    // go straight to the unconnected state
    const bool isConnected = state == QAbstractSocket::SocketState::ConnectedState;
    const bool isDisconnected =
        state == QAbstractSocket::SocketState::ClosingState ||
        state == QAbstractSocket::SocketState::UnconnectedState;
    if (!isConnected && !isDisconnected) {
        return;
    }

    const Node* node = data::findNode(nodeId);
    if (!node) {
        Log(
            "ClusterConnectionHandler",
            std::format("Could not find node with id {} for socket state change", nodeId.v)
        );
        return;
    }

    if (isDisconnected && !node->isConnected && !node->isConnecting) {
        // Either the connection was never established, which happens whenever an attempt
        // to reconnect fails, or the loss of the connection was already handled
        return;
    }

    Log(
        std::format("Socket State Change [{}:{}]", node->ipAddress, node->port),
        std::string(stateToString(state)),
        node->name
    );

    if (isConnected) {
        data::setNodeConnecting(nodeId, true);
        emit nodeConnected(nodeId);
    }
    else {
        data::setNodeDisconnecting(nodeId);
        emit nodeDisconnected(nodeId);
    }

    std::vector<const Cluster*> clusters = data::findClusterForNode(*node);
    for (const Cluster* cluster : clusters) {
        emit connectedStatusChanged(cluster->id, node->id);
    }
}

void ClusterConnectionHandler::handleMessage(nlohmann::json message, Node::ID nodeId) {
    const auto it = _sockets.find(nodeId);
    if (it == _sockets.end()) {
        Log(
            "ClusterConnectionHandler",
            std::format("Received message from unknown socket with id {}", nodeId.v)
        );
        return;
    }
    const Node* sender = data::findNode(nodeId);
    if (!sender) {
        Log(
            "ClusterConnectionHandler",
            std::format("Received message from unknown node with id {}", nodeId.v)
        );
        return;
    }

#ifdef QT_DEBUG
    std::string content = common::isValidMessage<common::ProcessOutputMessage>(message) ?
        std::string(common::ProcessOutputMessage::Type) :
        message.dump();

    std::string cat = std::format(
        "Received [{}:{} ({})]",
        sender->ipAddress, sender->port, sender->name
    );
    Debug(std::move(cat), std::move(content), sender->name);
#endif // QT_DEBUG

    if (common::isValidMessage<common::ProcessStatusMessage>(message)) {
        common::ProcessStatusMessage status = message;
        emit receivedTrayProcess(status);
    }
    else if (common::isValidMessage<common::TrayStatusMessage>(message)) {
        common::TrayStatusMessage status = message;
        emit receivedTrayStatus(nodeId, status);
    }
    else if (common::isValidMessage<common::TrayConnectedMessage>(message)) {
        data::setNodeConnecting(nodeId, false);
        data::setNodeConnected(nodeId, true);
        data::setNodeRejected(nodeId, false);

        std::vector<const Cluster*> clusters = data::findClusterForNode(*sender);
        for (const Cluster* cluster : clusters) {
            emit connectedStatusChanged(cluster->id, sender->id);
        }
    }
    else if (common::isValidMessage<common::InvalidAuthMessage>(message)) {
        common::InvalidAuthMessage msg = message;

        data::setNodeRejected(nodeId, true);

        std::vector<const Cluster*> clusters = data::findClusterForNode(*sender);
        for (const Cluster* cluster : clusters) {
            emit connectedStatusChanged(cluster->id, sender->id);
        }

        emit receivedInvalidAuthStatus(nodeId, msg);
    }
    else if (common::isValidMessage<common::ProcessOutputMessage>(message)) {
        common::ProcessOutputMessage msg = message;
        emit receivedProcessMessage(nodeId, msg);
    }
    else if (common::isValidMessage<common::ErrorOccurredMessage>(message)) {
        common::ErrorOccurredMessage msg = message;
        emit receivedErrorMessage(nodeId, msg);
    }
    else {
        std::vector<const Cluster*> clusters = data::findClusterForNode(*sender);

        for (const Cluster* c : clusters) {
            Log(
                std::format("Received [{} / {}]", c->name, sender->name),
                message.dump(),
                sender->name
            );
        }
    }
}

void ClusterConnectionHandler::sendMessage(const Node& node, nlohmann::json msg) const {
    assert(!msg.is_null());

    Log(
        std::format("Sending [{}:{} ({})]", node.ipAddress, node.port, node.name),
        msg.dump(),
        node.name
    );
    const auto it = _sockets.find(node.id);
    if (it == _sockets.end()) {
        Log(
            "ClusterConnectionHandler",
            std::format("No socket available for node {}", node.name)
        );
        return;
    }

    it->second.socket->write(msg);
}

} // namespace ctroll
