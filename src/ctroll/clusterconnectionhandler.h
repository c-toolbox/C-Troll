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

#ifndef __CTROLL__CLUSTERCONNECTIONHANDLER_H__
#define __CTROLL__CLUSTERCONNECTIONHANDLER_H__

#include <QObject>

#include "cluster.h"
#include "jsonsocket.h"
#include "messages.h"
#include "node.h"
#include <QAbstractSocket>
#include <map>
#include <memory>
#include <string>

struct Cluster;
struct Node;

namespace ctroll {

class ClusterConnectionHandler : public QObject {
Q_OBJECT
public:
    ~ClusterConnectionHandler();

    void initialize();
    void sendMessage(const Node& node, nlohmann::json message) const;

    /// Brings the connections in line with the currently loaded Nodes. Connections to
    /// Nodes whose address did not change are kept open, connections to Nodes that were
    /// removed are closed, and new Nodes or Nodes with a changed address are connected
    void updateNodes();

signals:
    void connectedStatusChanged(Cluster::ID clusterId, Node::ID nodeId);

    /// Emitted when the connection to the Tray of the Node is established, before any
    /// message is received through it
    void nodeConnected(Node::ID nodeId);

    /// Emitted when the connection to the Tray of the Node was lost
    void nodeDisconnected(Node::ID nodeId);

    void receivedTrayProcess(common::ProcessStatusMessage status);
    void receivedTrayStatus(Node::ID id, common::TrayStatusMessage status);
    void receivedInvalidAuthStatus(Node::ID id, common::InvalidAuthMessage message);
    void receivedProcessMessage(Node::ID id, common::ProcessOutputMessage message);
    void receivedErrorMessage(Node::ID, common::ErrorOccurredMessage message);

private:
    void handleSocketStateChange(Node::ID nodeId, QAbstractSocket::SocketState state);
    void handleMessage(nlohmann::json message, Node::ID nodeId);

    void connectToNode(const Node& node);
    bool isCurrentSocket(Node::ID nodeId, const common::JsonSocket* socket) const;

    struct Connection {
        std::unique_ptr<common::JsonSocket> socket;
        /// The address that the socket connects to, which is used to detect when the
        /// address of the Node has changed
        std::string ipAddress;
        int port = -1;
    };
    std::map<Node::ID, Connection> _sockets;
};

} // namespace ctroll

#endif // __CTROLL__CLUSTERCONNECTIONHANDLER_H__
