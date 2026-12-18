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

#include "programwidget.h"

#include "cluster.h"
#include "configuration.h"
#include "database.h"
#include "logging.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <filesystem>
#include <format>
#include <ranges>
#include <set>

namespace ctroll::programs {

ProgramButton::ProgramButton(const Cluster* cluster,
                             const Program::Configuration* configuration,
                             std::string displayName)
    : _cluster(cluster)
    , _configuration(configuration)
    , _startText(
        QString::fromStdString(displayName.empty() ? configuration->name : displayName)
    )
    , _stopText(
        QString::fromStdString(
            displayName.empty() ?
                "Stop:" + cluster->name :
                "Stop\n" + displayName
        )
    )
    , _mixedText(
        QString::fromStdString(
            displayName.empty() ?
                "Mixed:" + cluster->name :
                "Mixed\n" + displayName
        )
    )
    , _actionMenu(new QMenu(this))
{
    assert(cluster);
    assert(configuration);

    setText(_startText);
    setToolTip(QString::fromStdString(configuration->description));
    setEnabled(false);
    connect(this, &QPushButton::clicked, this, &ProgramButton::handleButtonPress);
}

void ProgramButton::updateStatus() {
    std::vector<const Node*> nodes = data::findNodesForCluster(*_cluster);

    const bool allConnected = std::ranges::all_of(nodes, &Node::isConnected);
    setEnabled(allConnected);

    Debug(id(), std::format("Update status. All connected: {}", allConnected));
}

void ProgramButton::processUpdated(Process::ID processId) {
    Debug(id(), std::format("Update process {}", processId.v));

    const Process* process = data::findProcess(processId);

    auto it = std::ranges::find_if(
        _processes,
        [processId](const std::pair<const Node::ID, ProcessInfo>& p) {
            return p.second.processId.v == processId.v;
        }
    );
    if (it == _processes.end()) {
        Debug(id(), "New process");
        // This is a brand new process, so it better be in a Starting status

        const Node* node = data::findNode(process->nodeId);
        if (!node) {
            // The node was removed from the data files after the process was started
            Debug(id(), std::format("Unknown node {}", process->nodeId.v));
            return;
        }

        ProcessInfo info;
        info.processId = processId;
        info.menuAction = new QAction(QString::fromStdString(node->name));
        // We store the name of the node as the user data in order to sort them later
        info.menuAction->setData(QString::fromStdString(node->name));
        _processes[process->nodeId] = info;
    }
    else {
        Debug(id(), "Existing process");
        // This is a process that already exists and we should update it depending on the
        // status of the incoming process
        assert(it->second.processId.v == processId.v);
    }

    updateButton();
}

void ProgramButton::handleButtonPress() {
    // This should only be called if either all processes or no process are running
    assert(
        (hasNoProcessRunning() || hasAllProcessesRunning()) &&
        (hasNoProcessRunning() != hasAllProcessesRunning())
    );

    Debug(id(), "Handle button");
    Debug(id(), std::format("  No process running: {}", hasNoProcessRunning()));
    Debug(id(), std::format("  All processes running: {}", hasAllProcessesRunning()));

    if (hasNoProcessRunning()) {
        emit startProgram(_configuration->id);

        // We disable the button until we get another message back from the tray
        setEnabled(false);
    }

    if (hasAllProcessesRunning()) {
        emit stopProgram(_configuration->id);

        // We disable the button until we get another message back from the tray
        setEnabled(false);
    }
}

void ProgramButton::updateButton() {
    Debug(id(), "Update button");
    Debug(id(), std::format("  No process running: {}", hasNoProcessRunning()));
    Debug(id(), std::format("  All processes running: {}", hasAllProcessesRunning()));

    setEnabled(true);

    // If all processes don't exist or are in NormalExit/CrashExit/FailedToStart, we show
    // the regular start button without any menus attached
    if (hasNoProcessRunning()) {
        setMenu(nullptr);
        setObjectName("start"); // used in the QSS sheet to style this button
        setText(_startText);
    }
    else if (hasAllProcessesRunning()) {
        setMenu(nullptr);
        setObjectName("stop"); // used in the QSS sheet to style this button
        setText(_stopText);
    }
    else {
        setMenu(_actionMenu);
        setObjectName("mixed"); // used in the QSS sheet to style this button
        setText(_mixedText);

        updateMenu();
    }
}

void ProgramButton::updateMenu() {
    // First a bit of cleanup so that we don't have old signal connections laying around
    for (const std::pair<const Node::ID, ProcessInfo>& p : _processes) {
        QObject::disconnect(p.second.menuAction);
    }
    _actionMenu->clear();

    std::vector<QAction*> actions;
    actions.reserve(_processes.size());
    for (const std::pair<const Node::ID, ProcessInfo>& p : _processes) {
        actions.push_back(p.second.menuAction);
    }
    std::ranges::sort(actions, {}, [](QAction* a) { return a->data().toString(); });

    for (QAction* action : actions) {
        QString actName = action->data().toString();
        const std::string nodeName = actName.toLocal8Bit().constData();
        const auto it = std::ranges::find_if(
            _processes,
            [nodeName](const std::pair<const Node::ID, ProcessInfo>& p) {
                const Node* node = data::findNode(p.first);
                return node->name == nodeName;
            }
        );
        // If we are getting this far, the node for this action has to exist in the map
        assert(it != _processes.end());

        // We only going to update the actions if some of the nodes are not running but
        // some others are. So we basically have to provide the ability to start the nodes
        // that are currently not running and close the ones that currently are
        if (isProcessRunning(it->first)) {
            setObjectName("stop"); // used in the QSS sheet to style this button
            connect(
                action, &QAction::triggered,
                [this, id = it->second.processId]() { emit stopProcess(id); }
            );

            action->setText("Stop: " + actName);
        }
        else {
            setObjectName("restart"); // used in the QSS sheet to style this button
            connect(
                action, &QAction::triggered,
                [this, id = it->second.processId]() { emit restartProcess(id); }
            );

            action->setText("Restart: " + actName);
        }

        _actionMenu->addAction(action);
    }
}

bool ProgramButton::isProcessRunning(Node::ID nodeId) const {
    using Status = common::ProcessStatusMessage::Status;
    const auto it = _processes.find(nodeId);
    return (it != _processes.end()) &&
        data::findProcess(it->second.processId)->status == Status::Running;
}

bool ProgramButton::hasNoProcessRunning() const {
    return std::ranges::none_of(
        _cluster->nodes,
        [this](const std::string& n) {
            const Node* node = data::findNode(n);
            return isProcessRunning(node->id);
        }
    );
}

bool ProgramButton::hasAllProcessesRunning() const {
    return std::ranges::all_of(
        _cluster->nodes,
        [this](const std::string& n) {
            const Node* node = data::findNode(n);
            return isProcessRunning(node->id);
        }
    );
}

std::string ProgramButton::id() const {
    return std::format("Program Button ({}|{})", _cluster->name, _configuration->name);
}


//////////////////////////////////////////////////////////////////////////////////////////


ClusterWidget::ClusterWidget(const Cluster* cluster,
                             const std::vector<Program::Configuration>& configurations)
{
    assert(cluster);
    setTitle(QString::fromStdString(cluster->name));
    setToolTip(QString::fromStdString(cluster->description));

    QBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(5, 5, 5, 5);

    for (const Program::Configuration& configuration : configurations) {
        ProgramButton* button = new ProgramButton(cluster, &configuration);

        connect(
            button, &ProgramButton::startProgram,
            this, &ClusterWidget::startProgram
        );
        connect(
            button, &ProgramButton::stopProgram,
            this, &ClusterWidget::stopProgram
        );

        connect(
            button, &ProgramButton::restartProcess,
            this, &ClusterWidget::restartProcess
        );
        connect(
            button, &ProgramButton::stopProcess,
            this, &ClusterWidget::stopProcess
        );

        _startButtons[configuration.id] = button;
        layout->addWidget(button);
    }
}

void ClusterWidget::updateStatus() {
    std::ranges::for_each(
        _startButtons | std::views::values,
        &ProgramButton::updateStatus
    );
}

void ClusterWidget::processUpdated(Process::ID processId) {
    const Process* process = data::findProcess(processId);
    const auto it = _startButtons.find(process->configurationId);
    if (it != _startButtons.end()) {
        it->second->processUpdated(processId);
    }
}


//////////////////////////////////////////////////////////////////////////////////////////


TagInfoWidget::TagInfoWidget(const std::vector<std::string>& tags) {
    QBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    for (const std::string& tag : tags) {
        QWidget* w = new QWidget;

        Color color = data::colorForTag(tag);
        // The stylesheet also applies to the tooltip, so pick a text color that is
        // readable on top of the tag color based on its perceived brightness
        const double brightness = 0.299 * color.r + 0.587 * color.g + 0.114 * color.b;
        const std::string_view textColor = brightness > 140.0 ? "#000000" : "#efefef";
        w->setStyleSheet(QString::fromStdString(std::format(
            "background: #{0:02x}{1:02x}{2:02x}; color: {3}",
            color.r, color.g, color.b, textColor
        )));

        w->setToolTip(QString::fromStdString(tag));
        layout->addWidget(w);
    }
}


//////////////////////////////////////////////////////////////////////////////////////////


TemplateComboBox::TemplateComboBox(Program::Template t)
    : _template(std::move(t))
{
    setSizeAdjustPolicy(QComboBox::AdjustToContents);
    updateOptions();
}

std::string TemplateComboBox::value() const {
    return currentText().toStdString();
}

void TemplateComboBox::showPopup() {
    updateOptions();
    QComboBox::showPopup();
}

void TemplateComboBox::updateOptions() {
    // Keep the current selection if it still exists, otherwise fall back to the default
    const std::string previous = count() > 0 ? value() : _template.defaultValue;

    const std::vector<std::string> options = templateOptions(_template);
    const bool hasDefault = std::ranges::binary_search(options, _template.defaultValue);

    // Changing the items would otherwise emit a signal for each intermediate selection
    QSignalBlocker blocker(this);
    clear();

    // The default value is used if nothing else is selected, so it has to be selectable
    // even if it is not one of the files. It is shown in italics to point that out
    if (!_template.defaultValue.empty() && !hasDefault) {
        addItem(QString::fromStdString(_template.defaultValue));
        QFont f = font();
        f.setItalic(true);
        setItemData(0, f, Qt::FontRole);
        setItemData(
            0,
            QString::fromStdString(std::format(
                "The default value '{}' is not one of the files in '{}'",
                _template.defaultValue, _template.path
            )),
            Qt::ToolTipRole
        );
    }
    for (const std::string& option : options) {
        addItem(QString::fromStdString(option));
    }

    int idx = findText(QString::fromStdString(previous));
    if (idx == -1) {
        idx = findText(QString::fromStdString(_template.defaultValue));
    }
    if (idx == -1 && count() > 0) {
        idx = 0;
    }
    setCurrentIndex(idx);

    std::error_code ec;
    const std::u8string path(_template.path.begin(), _template.path.end());
    if (std::filesystem::is_directory(std::filesystem::path(path), ec)) {
        setEnabled(true);
        setToolTip(QString::fromStdString(
            std::format("The files in '{}'", _template.path)
        ));
    }
    else {
        // Without the directory, the default value is the only choice
        setEnabled(false);
        setToolTip(QString::fromStdString(std::format(
            "Unable to find the directory '{}' on this computer", _template.path
        )));
    }
}


//////////////////////////////////////////////////////////////////////////////////////////


TemplatesWidget::TemplatesWidget(
                               const std::map<std::string, Program::Template>& templates)
{
    QBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);

    for (const auto& [name, t] : templates) {
        QLabel* label = new QLabel(QString::fromStdString(
            t.displayName.empty() ? name : t.displayName
        ));
        label->setToolTip(QString::fromStdString(
            std::format("Replaces the placeholder <{}> in the parameters", name)
        ));
        layout->addWidget(label);
        TemplateComboBox* box = new TemplateComboBox(t);
        layout->addWidget(box);
        _boxes[name] = box;
    }

    // Only take as much width as the values need, so that the clusters get the rest
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
}

Program::TemplateValues TemplatesWidget::values() const {
    Program::TemplateValues res;
    for (const auto& [name, box] : _boxes) {
        res[name] = box->value();
    }
    return res;
}


//////////////////////////////////////////////////////////////////////////////////////////


ProgramWidget::ProgramWidget(const Program& program)
    : QGroupBox(QString::fromStdString(program.name))
{
    setToolTip(QString::fromStdString(program.description));

    QBoxLayout* layout = new QHBoxLayout(this);
    // The space for the title is reserved by the padding in the stylesheet, so only a
    // small gap is needed at the top
    layout->setContentsMargins(5, 2, 5, 5);
    layout->setSpacing(10);

    layout->addWidget(new TagInfoWidget(program.tags));

    // The values are picked before starting the program, so they are placed in front of
    // the clusters
    if (!program.templates.empty()) {
        _templates = new TemplatesWidget(program.templates);
        // Aligning the widget keeps it at the top and at its natural height instead of
        // stretching it to the height of the clusters
        layout->addWidget(_templates, 0, Qt::AlignTop);
    }

    std::vector<const Cluster*> clusters = data::findClustersForProgram(program);
    for (const Cluster* cluster : clusters) {
        assert(cluster);
        ClusterWidget* w = new ClusterWidget(cluster, program.configurations);

        connect(
            w, &ClusterWidget::startProgram,
            [this, clusterId = cluster->id](Program::Configuration::ID configurationId) {
                emit startProgram(
                    clusterId,
                    configurationId,
                    _templates ? _templates->values() : Program::TemplateValues()
                );
            }
        );

        connect(
            w, &ClusterWidget::stopProgram,
            [this, clusterId = cluster->id](Program::Configuration::ID configurationId) {
                emit stopProgram(clusterId, configurationId);
            }
        );

        connect(w, &ClusterWidget::restartProcess, this, &ProgramWidget::restartProcess);
        connect(w, &ClusterWidget::stopProcess, this, &ProgramWidget::stopProcess);

        _widgets[cluster->id] = w;
        layout->addWidget(w);
    }

    // The button is not part of the layout, but placed in the title line of the box by
    // the resizeEvent so that the clusters can use the full width
    QPushButton* gotoFolder = new QPushButton(this);
    _gotoFolder = gotoFolder;
    gotoFolder->setObjectName("gotoFolder");
    gotoFolder->setIcon(gotoFolder->style()->standardIcon(QStyle::SP_DirIcon));
    gotoFolder->setFlat(true);
    gotoFolder->setContentsMargins(0, 0, 0, 0);

    connect(
        gotoFolder, &QPushButton::clicked,
        [exe = program.executable]() {
            std::string path = std::format(
                "file:///{}", std::filesystem::path(exe).parent_path().string()
            );
            QDesktopServices::openUrl(QString::fromStdString(path));
        }
    );

    // Only enable the button if the program exists on this machine
    if (std::filesystem::exists(program.executable)) {
        gotoFolder->setEnabled(true);
        gotoFolder->setToolTip(
            "Open the explorer to the directory where this program is located on this "
            "machine"
        );
    }
    else {
        gotoFolder->setEnabled(false);
        gotoFolder->setToolTip(QString::fromStdString(std::format(
            "Unable to find the executable '{}' on this computer", program.executable
        )));
    }
}

void ProgramWidget::resizeEvent(QResizeEvent* event) {
    QGroupBox::resizeEvent(event);

    // Place the button in the top right corner at its natural size
    constexpr int Margin = 2;
    const QSize size = _gotoFolder->sizeHint();
    _gotoFolder->setGeometry(
        width() - size.width() - Margin, Margin, size.width(), size.height()
    );
    _gotoFolder->raise();
}

void ProgramWidget::updateStatus(Cluster::ID clusterId) {
    const auto it = _widgets.find(clusterId);
    // We have to check as a cluster that is active might not have any associated programs
    if (it != _widgets.end()) {
        it->second->updateStatus();
    }
}

void ProgramWidget::processUpdated(Process::ID processId) {
    const Process* process = data::findProcess(processId);
    assert(process);
    const auto it = _widgets.find(process->clusterId);
    // 'it' might be end() if a Tray has a running process whose program ID was removed
    if (it != _widgets.end()) {
        it->second->processUpdated(processId);
    }
}


//////////////////////////////////////////////////////////////////////////////////////////


TagsWidget::TagsWidget(bool isSelection)
    : _isSelection(isSelection)
{
    _layout = new QVBoxLayout(this);
    _layout->setContentsMargins(0, 0, 0, 0);
    _layout->setSpacing(3);
}

void TagsWidget::addTag(std::string tag) {
    QPushButton* button = new QPushButton(QString::fromStdString(tag));

    const Color color = data::colorForTag(tag);

    constexpr int Delta = 40;
    const Color darkColor = {
        .r = std::max(0, color.r - Delta),
        .g = std::max(0, color.g - Delta),
        .b = std::max(0, color.b - Delta)
    };

    std::string colorText = std::format(R"(
            QPushButton {{ background-color: #{0:02x}{1:02x}{2:02x}; }}
            QPushButton:hover {{ background-color: #{3:02x}{4:02x}{5:02x}; }}
        )",
        color.r, color.g, color.b, darkColor.r, darkColor.g, darkColor.b
    );
    button->setStyleSheet(QString::fromStdString(colorText));
    button->setCheckable(true);
    button->setChecked(_isSelection);
    connect(button, &QPushButton::clicked, [this, tag]() { emit pickedTag(tag); });

    // Find the position in the list of buttons where to insert the new tag alphabetically
    int position = 0;
    for (position = 0; position < _layout->count(); position++) {
        QPushButton* w = static_cast<QPushButton*>(_layout->itemAt(position)->widget());
        std::string label = w->text().toStdString();
        if (tag < label) {
            break;
        }
    }

    _layout->insertWidget(position, button);
    _buttons[tag] = button;
}

void TagsWidget::removeTag(const std::string& tag) {
    auto it = _buttons.find(tag);
    assert(it != _buttons.end());
    _layout->removeWidget(it->second);
    // The button might be the one whose click signal triggered this removal, so it can't
    // be deleted right away
    it->second->hide();
    it->second->deleteLater();
    _buttons.erase(it);
}

std::vector<std::string> TagsWidget::tags() const {
    std::vector<std::string> selectedTags;
    for (const std::pair<const std::string, QPushButton*>& p : _buttons) {
        selectedTags.push_back(p.first);
    }
    return selectedTags;
}


//////////////////////////////////////////////////////////////////////////////////////////


TagGroupWidget::TagGroupWidget() {
    QBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    _orLabel = new QLabel("OR");
    _orLabel->setAlignment(Qt::AlignCenter);
    QFont font = _orLabel->font();
    font.setBold(true);
    _orLabel->setFont(font);
    layout->addWidget(_orLabel);

    _box = new QGroupBox("Tags");
    layout->addWidget(_box);
    QBoxLayout* boxLayout = new QVBoxLayout(_box);
    boxLayout->setContentsMargins(4, 2, 4, 4);
    boxLayout->setSpacing(3);

    _availableTags = new TagsWidget(false);
    connect(
        _availableTags, &TagsWidget::pickedTag,
        [this](const std::string& tag) {
            _availableTags->removeTag(tag);
            _selectedTags->addTag(tag);
            updateSelectionVisibility();
            emit selectionChanged();
        }
    );
    boxLayout->addWidget(_availableTags);

    // The selected tags are placed at the bottom of the box
    boxLayout->addStretch(1);

    _separator = new QFrame;
    _separator->setObjectName("separator");
    _separator->setFixedHeight(1);
    boxLayout->addWidget(_separator);

    _selectedLabel = new QLabel("Selected");
    _selectedLabel->setObjectName("selected");
    boxLayout->addWidget(_selectedLabel);

    _selectedTags = new TagsWidget(true);
    connect(
        _selectedTags, &TagsWidget::pickedTag,
        [this](const std::string& tag) {
            _selectedTags->removeTag(tag);
            _availableTags->addTag(tag);
            updateSelectionVisibility();
            emit selectionChanged();
        }
    );
    boxLayout->addWidget(_selectedTags);

    // The remove button is not part of the layout, but placed in the title line of the box
    _removeButton = new QPushButton("Remove", _box);
    _removeButton->setObjectName("removegroup");
    connect(_removeButton, &QPushButton::clicked, this, &TagGroupWidget::removeRequested);
    _box->installEventFilter(this);

    updateSelectionVisibility();
}

bool TagGroupWidget::eventFilter(QObject* object, QEvent* event) {
    if (object == _box &&
        (event->type() == QEvent::Resize || event->type() == QEvent::Show))
    {
        placeRemoveButton();
    }
    return QWidget::eventFilter(object, event);
}

void TagGroupWidget::placeRemoveButton() {
    constexpr int RightMargin = 6;
    const int height = _box->fontMetrics().height();
    _removeButton->ensurePolished();
    const int width = _removeButton->sizeHint().width();
    _removeButton->setGeometry(_box->width() - width - RightMargin, 0, width, height);
    _removeButton->raise();
}

void TagGroupWidget::updateSelectionVisibility() {
    const bool hasSelection = !_selectedTags->tags().empty();
    _separator->setVisible(hasSelection);
    _selectedLabel->setVisible(hasSelection);
    _selectedTags->setVisible(hasSelection);
}

void TagGroupWidget::setIndex(size_t index, size_t nGroups) {
    _orLabel->setVisible(index > 0);
    _removeButton->setVisible(nGroups > 1);
    placeRemoveButton();
}

void TagGroupWidget::selectTags(const std::vector<std::string>& tags) {
    const std::vector<std::string> selected = _selectedTags->tags();
    for (const std::string& tag : tags) {
        if (std::ranges::find(selected, tag) == selected.end()) {
            _selectedTags->addTag(tag);
        }
    }
    updateSelectionVisibility();
}

std::vector<std::string> TagGroupWidget::selectedTags() const {
    return _selectedTags->tags();
}

void TagGroupWidget::setAvailableTags(const std::set<std::string>& tags) {
    std::set<std::string> available = tags;
    for (const std::string& tag : _selectedTags->tags()) {
        available.erase(tag);
    }

    for (const std::string& tag : _availableTags->tags()) {
        if (!available.contains(tag)) {
            _availableTags->removeTag(tag);
        }
    }
    const std::vector<std::string> current = _availableTags->tags();
    for (const std::string& tag : available) {
        if (std::ranges::find(current, tag) == current.end()) {
            _availableTags->addTag(tag);
        }
    }
}


//////////////////////////////////////////////////////////////////////////////////////////


CustomProgramWidget::CustomProgramWidget(QWidget* parent)
    : QWidget(parent)
{
    constexpr int TagSeparator = -1;
    constexpr int TagCluster = 0;
    constexpr int TagNode = 1;

    QBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    layout->addStretch(0);

    QComboBox* targetList = new QComboBox;
    targetList->setPlaceholderText("Select target");

    // The section headers are shown in bold and can't be selected. Removing all flags
    // also makes the keyboard and mouse wheel navigation skip over them
    auto addHeader = [targetList](const QString& text) {
        targetList->addItem(text, TagSeparator);
        QStandardItemModel* model = qobject_cast<QStandardItemModel*>(targetList->model());
        assert(model);
        QStandardItem* item = model->item(targetList->count() - 1);
        item->setFlags(Qt::NoItemFlags);
        QFont font = item->font();
        font.setBold(true);
        item->setFont(font);
    };

    std::vector<const Cluster*> clusters = data::clusters();
    if (!clusters.empty()) {
        addHeader("Clusters");
        for (const Cluster* c : clusters) {
            targetList->addItem(QString::fromStdString(c->name), TagCluster);
        }
    }

    std::vector<const Node*> nodes = data::nodes();
    if (!nodes.empty()) {
        if (!clusters.empty()) {
            targetList->insertSeparator(targetList->count());
        }
        addHeader("Nodes");
        for (const Node* n : nodes) {
            targetList->addItem(QString::fromStdString(n->name), TagNode);
        }
    }
    targetList->setCurrentIndex(-1);
    layout->addWidget(targetList);

    QLineEdit* executable = new QLineEdit;
    executable->setPlaceholderText("Executable name");
    layout->addWidget(executable);

    QLineEdit* workingDirectory = new QLineEdit;
    workingDirectory->setPlaceholderText("Working directory");
    layout->addWidget(workingDirectory);

    QLineEdit* parameters = new QLineEdit;
    parameters->setPlaceholderText("Parameters (optional)");
    layout->addWidget(parameters);

    QPushButton* run = new QPushButton("Run");
    run->setObjectName("run");
    run->setEnabled(false); // since the "Clusters" target will be selected by default
    connect(
        run, &QPushButton::clicked,
        [this, targetList, executable, workingDirectory, parameters]() {
            const std::string exec = executable->text().toStdString();
            const std::string workDir = workingDirectory->text().toStdString();
            const std::string args = parameters->text().toStdString();

            const int tag = targetList->currentData().toInt();
            assert(tag == TagCluster || tag == TagNode);
            if (tag == TagCluster) {
                const std::string cluster = targetList->currentText().toStdString();
                const Cluster* c = data::findCluster(cluster);
                assert(c);
                for (const std::string& node : c->nodes) {
                    const Node* n = data::findNode(node);
                    assert(n);
                    emit startCustomProgram(n->id, exec, workDir, args);
                }
            }
            else {
                const std::string node = targetList->currentText().toStdString();
                const Node* n = data::findNode(node);
                assert(n);
                emit startCustomProgram(n->id, exec, workDir, args);
            }
        }
    );
    layout->addWidget(run);

    auto updateRunButton = [targetList, executable, run]() {
        const int targetTag = targetList->currentData().toInt();
        const QString targetName = targetList->currentText();
        const bool goodTarget = targetTag != TagSeparator && !targetName.isEmpty();
        const bool goodExec = !executable->text().isEmpty();
        run->setEnabled(goodTarget && goodExec);
    };

    connect(
        targetList, QOverload<int>::of(&QComboBox::currentIndexChanged),
        updateRunButton
    );
    connect(executable, &QLineEdit::textChanged, updateRunButton);
}


//////////////////////////////////////////////////////////////////////////////////////////


ProgramsWidget::ProgramsWidget() {
    QGridLayout* layout = new QGridLayout(this);
    layout->setContentsMargins(10, 2, 2, 2);
    layout->addWidget(createControls(), 0, 0);
    layout->addWidget(createPrograms(), 0, 1);
    layout->setColumnStretch(1, 5);

    // Needs to happen after the programs have been created as the tags shown depend on
    // the available programs
    updateAvailableTags();

    // The bottom row contains the button to add tag groups below the tags and the bar to
    // start custom programs below the programs. The button fills the height of the row
    // so that it is as high as the bar next to it
    layout->addWidget(createAddTagGroupButton(), 1, 0);

    CustomProgramWidget* customPrograms = new CustomProgramWidget(this);
    connect(
        customPrograms, &CustomProgramWidget::startCustomProgram,
        this, &ProgramsWidget::startCustomProgram
    );
    layout->addWidget(customPrograms, 1, 1);

    // Only the top row grows, the bottom row keeps the height of the bar
    layout->setRowStretch(0, 1);
}

QWidget* ProgramsWidget::createControls() {
    QWidget* controls = new QWidget;
    QBoxLayout* layout = new QVBoxLayout(controls);
    layout->setContentsMargins(0, 0, 0, 0);

    _search = new QLineEdit;
    _search->setPlaceholderText("Search...");
    layout->addWidget(_search);

    connect(
        _search, &QLineEdit::textChanged,
        [this](const QString& str) { emit searchUpdated(str.toLocal8Bit().constData()); }
    );

    // The tag groups are placed in a scroll area as multiple groups might not fit. The
    // button to add a group is outside of it so that it is always visible
    _tagGroupsArea = new QScrollArea;
    _tagGroupsArea->setWidgetResizable(true);
    _tagGroupsArea->setFrameShape(QFrame::NoFrame);
    _tagGroupsArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QWidget* content = new QWidget;
    _tagGroupsArea->setWidget(content);
    _tagGroupsLayout = new QVBoxLayout(content);
    _tagGroupsLayout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(_tagGroupsArea, 1);

    addTagGroup();

    return controls;
}

QWidget* ProgramsWidget::createAddTagGroupButton() {
    QPushButton* addGroup = new QPushButton("Add tag group");
    addGroup->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    addGroup->setToolTip(
        "Adds another group of tags. An application is shown if it has all of the "
        "selected tags of at least one group"
    );
    connect(
        addGroup, &QPushButton::clicked,
        [this]() {
            TagGroupWidget* group = addTagGroup();
            // An empty group does not change which programs are shown, but the new group
            // needs to know which tags it can offer
            updateAvailableTags();

            // Scroll to the new group once the layout has been updated to include it
            QTimer::singleShot(
                0, group,
                [area = _tagGroupsArea, group]() { area->ensureWidgetVisible(group); }
            );
        }
    );
    return addGroup;
}

TagGroupWidget* ProgramsWidget::addTagGroup() {
    TagGroupWidget* group = new TagGroupWidget;
    connect(group, &TagGroupWidget::selectionChanged, this, &ProgramsWidget::tagsPicked);
    connect(
        group, &TagGroupWidget::removeRequested,
        this, [this, group]() { removeTagGroup(group); }
    );
    _tagGroupsLayout->addWidget(group, 1);
    _tagGroups.push_back(group);
    updateTagGroupIndices();
    return group;
}

void ProgramsWidget::removeTagGroup(TagGroupWidget* group) {
    const auto it = std::ranges::find(_tagGroups, group);
    assert(it != _tagGroups.end());
    _tagGroups.erase(it);

    _tagGroupsLayout->removeWidget(group);
    // The removal was triggered by a button inside the group, so it can't be deleted now
    group->hide();
    group->deleteLater();

    updateTagGroupIndices();
    tagsPicked();
}

void ProgramsWidget::updateTagGroupIndices() {
    for (size_t i = 0; i < _tagGroups.size(); i++) {
        _tagGroups[i]->setIndex(i, _tagGroups.size());
    }
}

QWidget* ProgramsWidget::createPrograms() {
    QScrollArea* area = new QScrollArea;
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QWidget* content = new QWidget;
    area->setWidget(content);
    QBoxLayout* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 5, 0, 5);
    area->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Expanding);

    for (const Program* p : data::programs()) {
        assert(p);
        ProgramWidget* w = new ProgramWidget(*p);

        connect(
            w, &ProgramWidget::startProgram,
            [this, programId = p->id](Cluster::ID clusterId,
                                      Program::Configuration::ID configurationId,
                                      Program::TemplateValues values)
            {
                emit startProgram(
                    clusterId, programId, configurationId, std::move(values)
                );
            }
        );
        connect(
            w, &ProgramWidget::stopProgram,
            [this, programId = p->id](Cluster::ID clusterId,
                                      Program::Configuration::ID configurationId)
            {
                emit stopProgram(clusterId, programId, configurationId);
            }
        );

        connect(w, &ProgramWidget::restartProcess, this, &ProgramsWidget::restartProcess);
        connect(w, &ProgramWidget::stopProcess, this, &ProgramsWidget::stopProcess);

        _widgets[p->id] = w;
        VisibilityInfo info = {
            .byTag = true,
            .bySearch = true
        };
        _visibilities[p->id] = std::move(info);
        contentLayout->addWidget(w);
    }

    contentLayout->addStretch(0);

    return area;
}

void ProgramsWidget::processUpdated(Process::ID processId) {
    const Process* process = data::findProcess(processId);
    assert(process);

    const auto it = _widgets.find(process->programId);
    if (it != _widgets.end()) {
        it->second->processUpdated(processId);
    }
}

void ProgramsWidget::selectTags(const std::vector<std::vector<std::string>>& tagGroups) {
    // Check that all that want to be picked also exist
    assert(
        std::ranges::all_of(
            tagGroups,
            [](const std::vector<std::string>& tags) {
                return std::ranges::all_of(
                    tags,
                    [](const std::string& tag) { return data::tags().contains(tag); }
                );
            }
        )
    );

    while (_tagGroups.size() < tagGroups.size()) {
        addTagGroup();
    }
    for (size_t i = 0; i < tagGroups.size(); i++) {
        _tagGroups[i]->selectTags(tagGroups[i]);
    }
    tagsPicked();
}

std::vector<std::vector<std::string>> ProgramsWidget::selectedTags() const {
    std::vector<std::vector<std::string>> res;
    for (const TagGroupWidget* group : _tagGroups) {
        res.push_back(group->selectedTags());
    }
    return res;
}

QString ProgramsWidget::searchText() const {
    return _search->text();
}

void ProgramsWidget::setSearchText(const QString& text) {
    _search->setText(text);
}

void ProgramsWidget::connectedStatusChanged(Cluster::ID cluster, Node::ID) {
    for (const std::pair<const Program::ID, ProgramWidget*>& p : _widgets) {
        p.second->updateStatus(cluster);
    }
}

void ProgramsWidget::tagsPicked() {
    // Within a group all tags have to match, and a program is shown if it matches any of
    // the groups. Groups without a selection are ignored, as otherwise adding an empty
    // group would show all programs again
    std::vector<std::vector<std::string>> groups = selectedTags();
    std::erase_if(groups, [](const std::vector<std::string>& g) { return g.empty(); });

    for (std::pair<const Program::ID, VisibilityInfo>& p : _visibilities) {
        p.second.byTag = groups.empty() || std::ranges::any_of(
            groups,
            [id = p.first](const std::vector<std::string>& g) {
                return data::hasTag(id, g);
            }
        );
    }

    updateAvailableTags();
    updatedVisibilityState();
}

void ProgramsWidget::updateAvailableTags() {
    // Each group only offers the tags that belong to at least one program that matches
    // that group's own selection
    for (TagGroupWidget* group : _tagGroups) {
        const std::vector<std::string> selection = group->selectedTags();

        std::set<std::string> available;
        for (const std::pair<const Program::ID, ProgramWidget*>& p : _widgets) {
            if (!selection.empty() && !data::hasTag(p.first, selection)) {
                continue;
            }

            const Program* program = data::findProgram(p.first);
            assert(program);
            available.insert(program->tags.begin(), program->tags.end());
        }
        group->setAvailableTags(available);
    }
}

void ProgramsWidget::searchUpdated(std::string text) {
    if (text.empty()) {
        for (std::pair<const Program::ID, VisibilityInfo>& p : _visibilities) {
            p.second.bySearch = true;
        }
    }
    else {
        for (std::pair<const Program::ID, VisibilityInfo>& p : _visibilities) {
            const Program* program = data::findProgram(p.first);
            if (text.size() > program->name.size()) {
                p.second.bySearch = false;
            }
            else {
                auto toLower = [](const std::string& str) {
                    std::string res;
                    std::ranges::transform(
                        str,
                        std::back_inserter(res),
                        [](char c) { return static_cast<char>(::tolower(c)); }
                    );
                    return res;
                };

                const std::string sub = program->name.substr(0, text.size());
                p.second.bySearch = (toLower(sub) == toLower(text));
            }
        }
    }

    updatedVisibilityState();
}

void ProgramsWidget::updatedVisibilityState() {
    for (std::pair<const Program::ID, ProgramWidget*>& p : _widgets) {
        VisibilityInfo vi = _visibilities[p.first];
        p.second->setVisible(vi.bySearch && vi.byTag);
    }
}

} // namespace ctroll::programs
