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

#include "commandlineparsing.h"
#include "configuration.h"
#include "jsonload.h"
#include "logging.h"
#include "mainwindow.h"
#include "version.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QMessageBox>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSharedMemory>
#include <QTimer>
#include <algorithm>
#include <chrono>

namespace {
    struct SharedMemoryMarker {
        short majorVersion = -1;
        short minorVersion = -1;
        short patchVersion = -1;
        std::byte showWindowMarker = std::byte(0);
        std::byte unused[25] = {};
    };
    static_assert(sizeof(SharedMemoryMarker) == 32);

    std::vector<std::string> tokenizeString(const std::string& input, char separator) {
        size_t separatorPos = input.find(separator);
        if (separatorPos == std::string::npos) {
            return { input };
        }
        else {
            std::vector<std::string> res;
            size_t prevSeparator = 0;
            while (separatorPos != std::string::npos) {
                res.push_back(input.substr(prevSeparator, separatorPos - prevSeparator));
                prevSeparator = separatorPos + 1;
                separatorPos = input.find(separator, separatorPos + 1);
            }
            res.push_back(input.substr(prevSeparator));
            return res;
        }
    }

    std::vector<std::string> parseTagsArgument(const std::vector<std::string>& args) {
        auto it = std::ranges::find(args, "--tags");
        if (it == args.end()) {
            return std::vector<std::string>();
        }

        // The rest of the commandline argument is a comma-separated list of tags
        std::string allTags = std::accumulate(
            it + 1, args.end(),
            std::string(),
            [](std::string lhs, std::string rhs) {
                return std::move(lhs) + " " + std::move(rhs);
            }
        );
        // We have an empty character at the beginning we need to remove
        allTags = allTags.substr(1);

        return tokenizeString(allTags, ',');
    }
} // namespace

int main(int argc, char** argv) {
    Q_INIT_RESOURCE(resources);

    QApplication app = QApplication(argc, argv);
    app.setWindowIcon(QIcon(":/images/C_transparent.png"));

    // Remember the environment in which we were started so that we can recreate it if the
    // user asks us to restart the application
    const QString startupDirectory = QDir::currentPath();
    QStringList startupArguments;
    for (int i = 1; i < argc; i += 1) {
        startupArguments.append(QString::fromLocal8Bit(argv[i]));
    }

    //
    // Handle shared memory
    QSharedMemory mem = QSharedMemory("/C-Troll/Single-Instance-Marker");
    bool ret = mem.create(sizeof(SharedMemoryMarker));
    if (!ret) {
        // Something went wrong with creating the memory
        QSharedMemory::SharedMemoryError err = mem.error();
        if (err == QSharedMemory::AlreadyExists) {
            // Another instance of C-Troll already run on the computer and we need to
            // signal to it to come to the front instead
            mem.attach();
            mem.lock();
            auto data = reinterpret_cast<SharedMemoryMarker*>(mem.data());
            if (data->majorVersion != app::MajorVersion) {
                QMessageBox::critical(
                    nullptr,
                    "Version mismatch",
                    QString::fromStdString(std::format(
                        "Starting to launch C-Troll of version {}.{}.{} while "
                        "incompatible version {}.{}.{} is still running",
                        data->majorVersion, data->minorVersion, data->patchVersion,
                        app::MajorVersion, app::MinorVersion, app::PatchVersion
                    ))
                );
                mem.unlock();
                exit(EXIT_FAILURE);
            }

            data->showWindowMarker = std::byte(1);
            mem.unlock();
            exit(EXIT_SUCCESS);
        }
        else {
            QMessageBox::critical(
                nullptr,
                "Memory error",
                QString::fromStdString(std::format(
                    "Error creating shared memory: {}", mem.errorString().toStdString()
                ))
            );
        }
    }
    else {
        // Creation of the SharedMemory block succeeded, so we are the first to start
        mem.attach();
        mem.lock();
        SharedMemoryMarker* data = new (mem.data()) SharedMemoryMarker;
        data->majorVersion = app::MajorVersion;
        data->minorVersion = app::MinorVersion;
        data->patchVersion = app::PatchVersion;
        mem.unlock();
    }

    std::vector<std::string> args = { argv, argv + argc };
    const bool logDebug = common::parseDebugCommandlineArgument(args);
    std::optional<std::pair<int, int>> pos = common::parseLocationArgument(args);
    std::vector<std::string> defaultTags = parseTagsArgument(args);
    std::string configLoc = common::parseConfigLocationArgument(args);

    qInstallMessageHandler(QtLogFunction);

    {
        QFile file = QFile(":/qss/c-troll.qss");
        file.open(QFile::ReadOnly | QFile::Text);
        QString styleSheet = QLatin1String(file.readAll());
        app.setStyleSheet(styleSheet);
    }

    if (!configLoc.empty()) {
        std::filesystem::current_path(configLoc);
    }

    std::string cfg = "config.json";
    if (QProcessEnvironment::systemEnvironment().contains("CTROLL_CONFIG")) {
        QString c = QProcessEnvironment::systemEnvironment().value("CTROLL_CONFIG");
        cfg = c.toStdString();

        // We assume the paths in the configuration file to be relative to the file,
        // so we need to change the current working directory to the folder where the
        // configuration file exists
        std::filesystem::current_path(std::filesystem::path(cfg).parent_path());
    }

    ctroll::Configuration config;
    try {
        config = common::loadConfiguration<ctroll::Configuration>(
            cfg,
            ":/schema/application/ctroll.schema.json"
        );
    }
    catch (const std::runtime_error& err) {
        QMessageBox::critical(
            nullptr,
            "Configuration error",
            QString::fromStdString(err.what())
        );
        exit(EXIT_FAILURE);
    }

    common::Log::initialize("ctroll", config.logFile, logDebug);
    Log("Config", std::format("Finished loading configuration file '{}'", cfg));

    bool shouldRestart = false;

    try {
        ctroll::MainWindow mw = ctroll::MainWindow(defaultTags, config);
        if (pos.has_value()) {
            mw.move(pos->first, pos->second);
        }
        mw.show();

        QTimer* timer = new QTimer(&mw);
        timer->setTimerType(Qt::VeryCoarseTimer);
        QObject::connect(
            timer, &QTimer::timeout,
            [&]() {
                mem.attach();
                SharedMemoryMarker* m = reinterpret_cast<SharedMemoryMarker*>(mem.data());
                if (m->showWindowMarker == std::byte(1)) {
                    mw.show();
                    mw.setWindowState(Qt::WindowState::WindowActive);
                    m->showWindowMarker = std::byte(0);
                }
            }
        );
        timer->start(std::chrono::milliseconds(1000));

        shouldRestart = app.exec() == ctroll::MainWindow::RestartExitCode;
    }
    catch (const std::exception& e) {
        QMessageBox::critical(nullptr, "Exception", e.what());
    }
    catch (...) {
        QMessageBox::critical(nullptr, "Exception", "Unknown error");
    }

    // The MainWindow owning the logging function and the Qt message handler is gone by
    // now, so any further message would access a destroyed object
    common::Log::ref()->setLoggingFunction(
        [](const common::LogEntry& entry) {
            std::cout << common::toString(entry) << '\n';
        }
    );
    qInstallMessageHandler(nullptr);

    Q_CLEANUP_RESOURCE(resources);

    if (shouldRestart) {
        // The new instance has to be able to create the single-instance marker, so we
        // have to release our claim on it before starting the new process
        mem.detach();

        QProcess::startDetached(
            QCoreApplication::applicationFilePath(),
            startupArguments,
            startupDirectory
        );
    }

    return 0;
}
