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

#ifndef __CTROLL__PROGRAMWIDGET_H__
#define __CTROLL__PROGRAMWIDGET_H__

#include <QComboBox>
#include <QPushButton>
#include <QGroupBox>
#include <QWidget>

#include "process.h"
#include "program.h"
#include <map>
#include <set>
#include <string>
#include <vector>

struct Cluster;
class QBoxLayout;
class QLabel;
class QLineEdit;
class QMenu;
class QScrollArea;

namespace ctroll::programs {

class ProgramButton : public QPushButton {
Q_OBJECT
public:
    /// If \p displayName is empty, the name of the \p configuration is used as the label
    ProgramButton(const Cluster* cluster, const Program::Configuration* configuration,
        std::string displayName = std::string());

    void updateStatus();
    void processUpdated(Process::ID processId);

signals:
    void startProgram(Program::Configuration::ID configurationId);
    void stopProgram(Program::Configuration::ID configurationId);

    void restartProcess(Process::ID processId);
    void stopProcess(Process::ID processId);

private:
    void handleButtonPress();

    void updateButton();
    void updateMenu();

    bool isProcessRunning(Node::ID nodeId) const;
    bool hasNoProcessRunning() const;
    bool hasAllProcessesRunning() const;

    std::string id() const;

    const Cluster* _cluster = nullptr;
    const Program::Configuration* _configuration = nullptr;

    QString _startText;
    QString _stopText;
    QString _mixedText;

    struct ProcessInfo {
        Process::ID processId;
        QAction* menuAction = nullptr;
    };

    QMenu* _actionMenu = nullptr;
    std::map<Node::ID, ProcessInfo> _processes;
};


//////////////////////////////////////////////////////////////////////////////////////////


class ClusterWidget : public QGroupBox {
Q_OBJECT
public:
    ClusterWidget(const Cluster* cluster,
        const std::vector<Program::Configuration>& configurations);

    void updateStatus();
    void processUpdated(Process::ID processId);

signals:
    void startProgram(Program::Configuration::ID configurationId);
    void stopProgram(Program::Configuration::ID configurationId);

    void restartProcess(Process::ID processId);
    void stopProcess(Process::ID processId);

private:
    std::map<Program::Configuration::ID, ProgramButton*> _startButtons;
};


/////////////////////////////////////////////////////////////////////////////////////////


class TagInfoWidget : public QWidget {
Q_OBJECT
public:
    explicit TagInfoWidget(const std::vector<std::string>& tags);
};


 /////////////////////////////////////////////////////////////////////////////////////////


/// A combo box that offers the values of a single template. The files are listed again
/// whenever the list is opened, so that new files show up without reloading the data
class TemplateComboBox : public QComboBox {
Q_OBJECT
public:
    explicit TemplateComboBox(Program::Template t);

    /// Returns the currently selected value
    std::string value() const;

    void showPopup() override;

private:
    /// Lists the files again and keeps the current selection if it still exists
    void updateOptions();

    const Program::Template _template;
};


//////////////////////////////////////////////////////////////////////////////////////////


/// Shows a combo box for each of the templates of a Program
class TemplatesWidget : public QWidget {
Q_OBJECT
public:
    explicit TemplatesWidget(const std::map<std::string, Program::Template>& templates);

    /// Returns the selected values, keyed by the name of the template
    Program::TemplateValues values() const;

private:
    std::map<std::string, TemplateComboBox*> _boxes;
};


//////////////////////////////////////////////////////////////////////////////////////////


class ProgramWidget : public QGroupBox {
Q_OBJECT
public:
    explicit ProgramWidget(const Program& program);

    void updateStatus(Cluster::ID clusterId);
    void processUpdated(Process::ID processId);

signals:
    void startProgram(Cluster::ID clusterId, Program::Configuration::ID configurationId,
        Program::TemplateValues values);
    void stopProgram(Cluster::ID clusterId, Program::Configuration::ID configurationId);

    void restartProcess(Process::ID processId);
    void stopProcess(Process::ID processId);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    std::map<Cluster::ID, ClusterWidget*> _widgets;
    QPushButton* _gotoFolder = nullptr;
    /// Only exists if the Program has templates
    TemplatesWidget* _templates = nullptr;
};


//////////////////////////////////////////////////////////////////////////////////////////


/// A vertical list of tag buttons, sorted alphabetically
class TagsWidget : public QWidget {
Q_OBJECT
public:
    /// If \p isSelection is true, the buttons are shown in their checked state
    explicit TagsWidget(bool isSelection);

    void addTag(std::string tag);
    void removeTag(const std::string& tag);
    std::vector<std::string> tags() const;

signals:
    void pickedTag(std::string tags);

private:
    std::map<std::string, QPushButton*> _buttons;

    QBoxLayout* _layout = nullptr;
    bool _isSelection = false;
};


//////////////////////////////////////////////////////////////////////////////////////////


/// A group of tags, consisting of the tags that can be picked and the tags that are
/// selected. A program matches the group if it has all of the selected tags
class TagGroupWidget : public QWidget {
Q_OBJECT
public:
    TagGroupWidget();

    /// Updates the widget to reflect that this is the group at \p index out of \p nGroups
    void setIndex(size_t index, size_t nGroups);

    void selectTags(const std::vector<std::string>& tags);
    std::vector<std::string> selectedTags() const;

    /// Shows the \p tags as available, except the ones that are already selected
    void setAvailableTags(const std::set<std::string>& tags);

signals:
    void selectionChanged();
    void removeRequested();

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    /// Places the remove button on the right side of the group box's title line
    void placeRemoveButton();
    void updateSelectionVisibility();

    QLabel* _orLabel = nullptr;
    QGroupBox* _box = nullptr;
    TagsWidget* _availableTags = nullptr;
    QWidget* _separator = nullptr;
    QLabel* _selectedLabel = nullptr;
    TagsWidget* _selectedTags = nullptr;
    QPushButton* _removeButton = nullptr;
};


//////////////////////////////////////////////////////////////////////////////////////////


class CustomProgramWidget : public QWidget {
Q_OBJECT
public:
    explicit CustomProgramWidget(QWidget* parent = nullptr);

signals:
    void startCustomProgram(Node::ID nodeId, std::string executable,
        std::string workingDir, std::string arguments);
};

//////////////////////////////////////////////////////////////////////////////////////////


class ProgramsWidget : public QWidget {
Q_OBJECT
public:
    explicit ProgramsWidget();

    void processUpdated(Process::ID processId);

    /// Selects the tags in each of the \p tagGroups, creating as many tag groups as needed
    void selectTags(const std::vector<std::vector<std::string>>& tagGroups);
    std::vector<std::vector<std::string>> selectedTags() const;

    QString searchText() const;
    void setSearchText(const QString& text);

public slots:
    void connectedStatusChanged(Cluster::ID cluster, Node::ID node);

private slots:
    void searchUpdated(std::string text);

signals:
    void startProgram(Cluster::ID clusterId, Program::ID programId,
        Program::Configuration::ID configurationId, Program::TemplateValues values);
    void stopProgram(Cluster::ID clusterId, Program::ID programId,
        Program::Configuration::ID configurationId);
    void startCustomProgram(Node::ID nodeId, std::string executable,
        std::string workingDir, std::string arguments);

    void restartProcess(Process::ID processId);
    void stopProcess(Process::ID processId);

private:
    QWidget* createControls();
    QWidget* createPrograms();
    QWidget* createAddTagGroupButton();

    TagGroupWidget* addTagGroup();
    void removeTagGroup(TagGroupWidget* group);
    void updateTagGroupIndices();

    void tagsPicked();
    void updateAvailableTags();
    void updatedVisibilityState();

    QLineEdit* _search = nullptr;
    QScrollArea* _tagGroupsArea = nullptr;
    QBoxLayout* _tagGroupsLayout = nullptr;
    std::vector<TagGroupWidget*> _tagGroups;

    std::map<Program::ID, ProgramWidget*> _widgets;

    struct VisibilityInfo {
        bool byTag = true;
        bool bySearch = true;
    };
    std::map<Program::ID, VisibilityInfo> _visibilities;
};

} // namespace ctroll::programs

#endif // __CTROLL__PROGRAMWIDGET_H__
