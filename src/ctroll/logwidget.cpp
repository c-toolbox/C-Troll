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

#include "logwidget.h"

#include "database.h"
#include "version.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>
#include <algorithm>
#include <iterator>

namespace ctroll {

LogWidget::LogWidget() {
    QBoxLayout* layout = new QVBoxLayout(this);
    // Messages that relate to a node get a color that is unique to that node. The
    // position of the node in the configuration determines the color so that the first
    // nodes have colors that are as different from each other as possible
    _message.setSourceColorFunction(
        [](std::string_view source) {
            const std::vector<const Node*> nodes = data::nodes();
            const auto it = std::ranges::find(nodes, source, &Node::name);
            if (it != nodes.end()) {
                return common::colorForIndex(std::distance(nodes.begin(), it));
            }
            else {
                return common::colorForSource(source);
            }
        }
    );
    layout->addWidget(&_message, 1);
    layout->setContentsMargins(0, 0, 0, 0);

    QWidget* container = new QWidget;
    container->setObjectName("info");
    QBoxLayout* versionLayout = new QHBoxLayout(container);
    QMargins m = versionLayout->contentsMargins();
    m.setTop(0);
    m.setBottom(10);
    versionLayout->setContentsMargins(m);

    std::string coreVer = std::format("Core Version: {}", app::Version);
    versionLayout->addWidget(new QLabel(QString::fromStdString(coreVer)));

    versionLayout->addStretch();

    std::string apiVer = std::format("API Version: {}", api::Version);
    versionLayout->addWidget(new QLabel(QString::fromStdString(apiVer)));

    layout->addWidget(container);
}

void LogWidget::appendMessage(const common::LogEntry& entry) {
    _message.appendEntry(entry);
}

} // namespace ctroll
