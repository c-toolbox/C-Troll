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

#ifndef __CTROLL__CLUSTERWIDGET_H__
#define __CTROLL__CLUSTERWIDGET_H__

#include <QFrame>
#include <QWidget>

#include "cluster.h"
#include "node.h"
#include <map>
#include <string>
#include <vector>

class QLabel;
class QPushButton;

namespace ctroll {

class ConnectionWidget : public QWidget {
Q_OBJECT
public:
    enum class Status {
        Connected = 0,
        ConnectedButInvalid, ///< If a port is listening, but it is not the tray
        PartiallyConnected,
        NotAllowed, ///< If the Tray refused this computer as a controlling address
        Disconnected
    };

    void setStatus(Status status);
    void paintEvent(QPaintEvent*) override;
};


//////////////////////////////////////////////////////////////////////////////////////////


/**
 * Shows the name, connection status, and IP address of a single node. Clicking on the
 * widget toggles whether the node is selected.
 */
class NodeWidget : public QFrame {
Q_OBJECT
public:
    explicit NodeWidget(const Node& node);

    void updateConnectionStatus();

    bool isSelected() const;
    void setSelected(bool selected);

signals:
    void clicked();

protected:
    void mousePressEvent(QMouseEvent* event) override;

private:
    const Node::ID _nodeId;
    bool _isSelected = false;

    ConnectionWidget* _connectionLabel = nullptr;
};


//////////////////////////////////////////////////////////////////////////////////////////


/**
 * Shows every node exactly once. Nodes are selected by clicking on them, or by clicking
 * on one of the cluster buttons at the top, which selects all nodes of that cluster. The
 * buttons at the bottom act on all selected nodes that are connected.
 */
class ClustersWidget : public QWidget {
Q_OBJECT
public:
    explicit ClustersWidget(bool showShutdownButton);

public slots:
    void connectedStatusChanged(Cluster::ID clusterId, Node::ID nodeId);

signals:
    void killProcesses(Node::ID id);
    void killTray(Node::ID id);
    void restartNode(Node::ID id);
    void shutdownNode(Node::ID id);

private:
    /// Selects all nodes of the cluster, or deselects them if they were all selected
    void toggleCluster(Cluster::ID id);

    /// Updates the cluster buttons, the selection label, and the action buttons
    void selectionChanged();

    /// Asks for confirmation, then sends the action to each selected, connected node.
    /// Actions that cannot be undone easily ask a second time
    void performAction(const std::string& title, const std::string& verb,
        bool askTwice, void (ClustersWidget::*signal)(Node::ID));

    std::vector<const Node*> selectedNodes() const;

    std::map<Node::ID, NodeWidget*> _nodeWidgets;
    std::map<Cluster::ID, QPushButton*> _clusterButtons;

    QLabel* _selectionLabel = nullptr;
    QPushButton* _killProcesses = nullptr;
    QPushButton* _killTrays = nullptr;
    QPushButton* _restartNodes = nullptr;
    QPushButton* _shutdownNodes = nullptr;
};

} // namespace ctroll

#endif // __CTROLL__CLUSTERWIDGET_H__
