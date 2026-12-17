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

#include "clusterwidget.h"

#include "database.h"
#include "node.h"
#include <QApplication>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QStyleOption>
#include <QVBoxLayout>
#include <algorithm>
#include <format>

namespace ctroll {

void ConnectionWidget::setStatus(Status status) {
    std::string string = [](Status s) {
        switch (s) {
            case Status::Connected:           return "connected";
            case Status::ConnectedButInvalid: return "connected invalid";
            case Status::PartiallyConnected:  return "partially connected";
            case Status::NotAllowed:          return "not allowed";
            case Status::Disconnected:        return "disconnected";
        }
        throw std::logic_error("Missing case label");
    }(status);

    const std::string tooltip = status == Status::NotAllowed ?
        "The Tray refused the connection as this computer is not one of the addresses "
        "that it accepts connections from" :
        string;
    setToolTip(QString::fromStdString(tooltip));

    setProperty("state", QString::fromStdString(string));
    style()->unpolish(this);
    style()->polish(this);
}

void ConnectionWidget::paintEvent(QPaintEvent*) {
    // Since this is a pretty empty widget, we need to overwrite this function:
    // https://doc.qt.io/qt-5/stylesheet-reference.html
    QStyleOption opt;
    opt.initFrom(this);
    QPainter p(this);
    style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);
}


//////////////////////////////////////////////////////////////////////////////////////////


NodeWidget::NodeWidget(const Node& node)
    : _nodeId(node.id)
{
    setToolTip(QString::fromStdString(node.description));
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
    // Needed for the :hover pseudo-state in the stylesheet
    setAttribute(Qt::WA_Hover);
    setProperty("selected", false);

    QBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(5, 5, 5, 5);

    _connectionLabel = new ConnectionWidget;
    layout->addWidget(_connectionLabel);

    QBoxLayout* textLayout = new QVBoxLayout;
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(0);

    QLabel* name = new QLabel(QString::fromStdString(node.name));
    name->setObjectName("name");
    textLayout->addWidget(name);

    QLabel* ip = new QLabel(QString::fromStdString(node.ipAddress));
    textLayout->addWidget(ip);

    layout->addLayout(textLayout);
    layout->addStretch();

    updateConnectionStatus();
}

void NodeWidget::updateConnectionStatus() {
    const Node* n = data::findNode(_nodeId);
    assert(n);
    assert(!(n->isConnecting && n->isConnected));
    // The rejection survives the reconnection attempts that keep running in the
    // background, so it is checked before the transient connection states
    if (n->isRejected) {
        _connectionLabel->setStatus(ConnectionWidget::Status::NotAllowed);
    }
    else if (n->isConnecting) {
        _connectionLabel->setStatus(ConnectionWidget::Status::ConnectedButInvalid);
    }
    else if (n->isConnected) {
        _connectionLabel->setStatus(ConnectionWidget::Status::Connected);
    }
    else {
        _connectionLabel->setStatus(ConnectionWidget::Status::Disconnected);
    }
}

bool NodeWidget::isSelected() const {
    return _isSelected;
}

void NodeWidget::setSelected(bool selected) {
    if (selected == _isSelected) {
        return;
    }

    _isSelected = selected;
    setProperty("selected", selected);
    style()->unpolish(this);
    style()->polish(this);
}

void NodeWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        emit clicked();
        event->accept();
    }
    else {
        QFrame::mousePressEvent(event);
    }
}


//////////////////////////////////////////////////////////////////////////////////////////


ClustersWidget::ClustersWidget(bool showShutdownButton) {
    QBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 2, 2, 2);
    layout->setSpacing(10);

    //
    // Clusters
    {
        QWidget* clusters = new QWidget;
        clusters->setObjectName("clusters");
        QGridLayout* clustersLayout = new QGridLayout(clusters);
        clustersLayout->setContentsMargins(0, 0, 0, 0);

        constexpr int Columns = 6;
        std::vector<const Cluster*> cs = data::clusters();
        for (size_t i = 0; i < cs.size(); i++) {
            const Cluster* c = cs[i];

            QPushButton* button = new QPushButton(QString::fromStdString(c->name));
            button->setObjectName("cluster");
            button->setProperty("selection", "none");
            std::string tooltip = std::format(
                "Click to select all nodes of this cluster: {}",
                [](const Cluster& cluster) {
                    std::string res;
                    for (const Node* n : data::findNodesForCluster(cluster)) {
                        res += res.empty() ? n->name : ", " + n->name;
                    }
                    return res;
                }(*c)
            );
            if (!c->description.empty()) {
                tooltip = c->description + "\n" + tooltip;
            }
            button->setToolTip(QString::fromStdString(tooltip));
            connect(
                button, &QPushButton::clicked,
                [this, id = c->id]() { toggleCluster(id); }
            );
            clustersLayout->addWidget(
                button,
                static_cast<int>(i) / Columns,
                static_cast<int>(i) % Columns
            );
            _clusterButtons[c->id] = button;
        }
        layout->addWidget(clusters);
    }

    //
    // Nodes
    {
        QScrollArea* area = new QScrollArea;
        area->setWidgetResizable(true);
        area->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Expanding);

        QWidget* content = new QWidget;
        QGridLayout* nodesLayout = new QGridLayout(content);
        nodesLayout->setContentsMargins(0, 0, 0, 0);

        constexpr int Columns = 5;
        std::vector<const Node*> nodes = data::nodes();
        for (size_t i = 0; i < nodes.size(); i++) {
            const Node* n = nodes[i];

            NodeWidget* w = new NodeWidget(*n);
            connect(
                w, &NodeWidget::clicked,
                [this, w]() {
                    w->setSelected(!w->isSelected());
                    selectionChanged();
                }
            );
            nodesLayout->addWidget(
                w,
                static_cast<int>(i) / Columns,
                static_cast<int>(i) % Columns
            );
            _nodeWidgets[n->id] = w;
        }
        // Push all nodes to the top-left corner
        nodesLayout->setRowStretch(nodesLayout->rowCount(), 1);
        nodesLayout->setColumnStretch(Columns, 1);

        area->setWidget(content);
        // The nodes only ever overflow vertically. Reserve room for the vertical scroll
        // bar up front so that it doesn't steal width from the content when it appears,
        // which would otherwise cause a useless horizontal scroll bar
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        area->setMinimumWidth(
            content->sizeHint().width() +
            area->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, area) +
            2 * area->frameWidth()
        );
        layout->addWidget(area);
    }

    //
    // Actions
    {
        // Three equally stretched columns so that the selection label is centered
        // independent of the widths of the button groups on either side
        QGridLayout* bar = new QGridLayout;
        bar->setContentsMargins(0, 0, 0, 0);
        bar->setColumnStretch(0, 1);
        bar->setColumnStretch(1, 1);
        bar->setColumnStretch(2, 1);

        QBoxLayout* selection = new QHBoxLayout;
        selection->setContentsMargins(0, 0, 0, 0);
        bar->addLayout(selection, 0, 0);

        _selectionLabel = new QLabel;
        bar->addWidget(_selectionLabel, 0, 1, Qt::AlignCenter);

        QBoxLayout* actions = new QHBoxLayout;
        actions->setContentsMargins(0, 0, 0, 0);
        bar->addLayout(actions, 0, 2);

        QPushButton* selectAll = new QPushButton("Select all");
        connect(
            selectAll, &QPushButton::clicked,
            [this]() {
                for (const auto& [id, w] : _nodeWidgets) {
                    w->setSelected(true);
                }
                selectionChanged();
            }
        );
        selection->addWidget(selectAll);

        QPushButton* clear = new QPushButton("Clear selection");
        connect(
            clear, &QPushButton::clicked,
            [this]() {
                for (const auto& [id, w] : _nodeWidgets) {
                    w->setSelected(false);
                }
                selectionChanged();
            }
        );
        selection->addWidget(clear);
        selection->addStretch();

        actions->addStretch();

        _killProcesses = new QPushButton("Kill processes");
        _killProcesses->setToolTip("Kills all processes on the selected nodes");
        connect(
            _killProcesses, &QPushButton::clicked,
            [this]() {
                performAction(
                    "Kill all processes", "kill all processes on", false,
                    &ClustersWidget::killProcesses
                );
            }
        );
        actions->addWidget(_killProcesses);

        _killTrays = new QPushButton("Kill trays");
        _killTrays->setObjectName("killtrays");
        _killTrays->setToolTip("Kills the Tray application on the selected nodes");
        connect(
            _killTrays, &QPushButton::clicked,
            [this]() {
                performAction(
                    "Kill TRAY applications", "kill the TRAY on", true,
                    &ClustersWidget::killTray
                );
            }
        );
        actions->addWidget(_killTrays);

        _restartNodes = new QPushButton("Restart nodes");
        _restartNodes->setObjectName("restartnodes");
        _restartNodes->setToolTip("Restarts the selected nodes");
        connect(
            _restartNodes, &QPushButton::clicked,
            [this]() {
                performAction(
                    "Restart nodes", "restart", true, &ClustersWidget::restartNode
                );
            }
        );
        actions->addWidget(_restartNodes);

        if (showShutdownButton) {
            _shutdownNodes = new QPushButton("Shutdown nodes");
            _shutdownNodes->setObjectName("shutdownnodes");
            _shutdownNodes->setToolTip("Shuts down the selected nodes");
            connect(
                _shutdownNodes, &QPushButton::clicked,
                [this]() {
                    performAction(
                        "Shut down nodes", "shut down", true,
                        &ClustersWidget::shutdownNode
                    );
                }
            );
            actions->addWidget(_shutdownNodes);
        }

        layout->addLayout(bar);
    }

    selectionChanged();
}

void ClustersWidget::connectedStatusChanged(Cluster::ID, Node::ID nodeId) {
    const auto it = _nodeWidgets.find(nodeId);
    assert(it != _nodeWidgets.end());
    it->second->updateConnectionStatus();

    // The action buttons depend on whether any of the selected nodes are connected
    selectionChanged();
}

void ClustersWidget::toggleCluster(Cluster::ID id) {
    const Cluster* cluster = data::findCluster(id);
    assert(cluster);
    std::vector<const Node*> nodes = data::findNodesForCluster(*cluster);

    const bool allSelected = std::ranges::all_of(
        nodes,
        [this](const Node* n) { return _nodeWidgets.at(n->id)->isSelected(); }
    );
    for (const Node* n : nodes) {
        _nodeWidgets.at(n->id)->setSelected(!allSelected);
    }
    selectionChanged();
}

void ClustersWidget::selectionChanged() {
    for (const auto& [clusterId, button] : _clusterButtons) {
        const Cluster* cluster = data::findCluster(clusterId);
        assert(cluster);
        std::vector<const Node*> nodes = data::findNodesForCluster(*cluster);

        const auto nSelected = std::ranges::count_if(
            nodes,
            [this](const Node* n) { return _nodeWidgets.at(n->id)->isSelected(); }
        );
        const char* selection = [&]() {
            if (nSelected == 0) {
                return "none";
            }
            else if (nSelected == static_cast<std::ptrdiff_t>(nodes.size())) {
                return "all";
            }
            else {
                return "partial";
            }
        }();

        if (button->property("selection").toString() != selection) {
            button->setProperty("selection", selection);
            button->style()->unpolish(button);
            button->style()->polish(button);
        }
    }

    std::vector<const Node*> selected = selectedNodes();
    const bool anyConnected = std::ranges::any_of(selected, &Node::isConnected);

    _selectionLabel->setText(QString::fromStdString(std::format(
        "{} of {} nodes selected", selected.size(), _nodeWidgets.size()
    )));

    _killProcesses->setEnabled(anyConnected);
    _killTrays->setEnabled(anyConnected);
    _restartNodes->setEnabled(anyConnected);
    if (_shutdownNodes) {
        _shutdownNodes->setEnabled(anyConnected);
    }
}

void ClustersWidget::performAction(const std::string& title, const std::string& verb,
                                   bool askTwice, void (ClustersWidget::*signal)(Node::ID))
{
    std::vector<const Node*> nodes = selectedNodes();
    const size_t nSelected = nodes.size();
    std::erase_if(nodes, [](const Node* n) { return !n->isConnected; });
    if (nodes.empty()) {
        return;
    }

    std::string names;
    for (const Node* n : nodes) {
        names += names.empty() ? n->name : ", " + n->name;
    }

    std::string text = nodes.size() == 1 ?
        std::format("Are you sure you want to {} '{}'?", verb, names) :
        std::format(
            "Are you sure you want to {} these {} nodes?\n\n{}", verb, nodes.size(), names
        );
    if (const size_t nSkipped = nSelected - nodes.size(); nSkipped > 0) {
        text += std::format(
            "\n\n{} selected {} not connected and will be skipped",
            nSkipped, nSkipped == 1 ? "node is" : "nodes are"
        );
    }

    QMessageBox box;
    box.setText(QString::fromStdString(title));
    box.setInformativeText(QString::fromStdString(text));
    box.setStandardButtons(QMessageBox::Ok | QMessageBox::Cancel);
    box.setDefaultButton(QMessageBox::Ok);
    if (box.exec() != QMessageBox::Ok) {
        return;
    }

    if (askTwice) {
        box.setInformativeText(QString::fromStdString("AGAIN: " + text));
        if (box.exec() != QMessageBox::Ok) {
            return;
        }
    }

    for (const Node* n : nodes) {
        emit (this->*signal)(n->id);
    }
}

std::vector<const Node*> ClustersWidget::selectedNodes() const {
    std::vector<const Node*> res;
    for (const Node* n : data::nodes()) {
        const auto it = _nodeWidgets.find(n->id);
        if (it != _nodeWidgets.end() && it->second->isSelected()) {
            res.push_back(n);
        }
    }
    return res;
}

} // namespace ctroll
