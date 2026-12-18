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

#ifndef __EDITOR__PROGRAMDIALOG_H__
#define __EDITOR__PROGRAMDIALOG_H__

#include <QDialog>

#include "dynamiclist.h"
#include <QWidget>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class QBoxLayout;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

class ProgramDialog : public QDialog {
Q_OBJECT
public:
    struct ConfigurationWidget : QWidget {
        ConfigurationWidget();

        QLineEdit* name = nullptr;
        QLineEdit* parameters = nullptr;
        QLineEdit* description = nullptr;
    };

    struct ClusterWidget : QWidget {
        ClusterWidget(const std::string& cluster, const std::string& parameters);

        QLabel* label = nullptr;
        QLineEdit* arguments = nullptr;
    };

    struct NodeWidget : QWidget {
        NodeWidget(const std::string& node, const std::string& parameters);

        QLabel* label = nullptr;
        QLineEdit* arguments = nullptr;
    };

    struct TemplateWidget : QWidget {
        TemplateWidget();

        QLineEdit* name = nullptr;
        QLineEdit* displayName = nullptr;
        QLineEdit* path = nullptr;
        QLineEdit* defaultValue = nullptr;
        QLineEdit* filter = nullptr;
        QCheckBox* useRelative = nullptr;
        QCheckBox* useExtension = nullptr;
    };

    struct FavoriteWidget : QWidget {
        FavoriteWidget(const std::string& cluster, const std::string& configuration,
            const std::string& name, const std::string& templateValues);

        QLabel* cluster = nullptr;
        QLabel* configuration = nullptr;
        QLineEdit* name = nullptr;
        /// The values in the form `name=value; name=value`
        QLineEdit* templateValues = nullptr;
    };

    ProgramDialog(QWidget* parent, std::string programPath, std::string clusterPath,
        std::string nodePath);

    void setExecutableInformation(std::filesystem::path path);

private slots:
    void save();
    void updateSaveButton();

private:
    std::string selectCluster();
    std::string selectNode();
    std::optional<std::pair<std::string, std::string>> selectFavorite();
    TemplateWidget* addTemplate();

    const std::string _programPath;
    const std::string _clusterPath;
    const std::string _nodePath;

    QLineEdit* _name = nullptr;
    QLineEdit* _executable = nullptr;
    QLineEdit* _commandLineParameters = nullptr;
    QLineEdit* _workingDirectory = nullptr;
    QCheckBox* _isEnabled = nullptr;
    QCheckBox* _shouldForwardMessages = nullptr;
    QCheckBox* _shouldAutoRestart = nullptr;

    QCheckBox* _hasDelay = nullptr;
    QSpinBox* _delay = nullptr;

    QLineEdit* _preStart = nullptr;
    QLineEdit* _preStartNode = nullptr;
    QLineEdit* _description = nullptr;

    DynamicList* _tags = nullptr;
    DynamicList* _configurations = nullptr;
    DynamicList* _clusters = nullptr;
    DynamicList* _nodes = nullptr;
    DynamicList* _templates = nullptr;
    DynamicList* _favorites = nullptr;

    QPushButton* _saveButton = nullptr;
};

#endif // __EDITOR__PROGRAMDIALOG_H__
