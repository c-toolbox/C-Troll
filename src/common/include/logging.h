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

#ifndef __COMMON__LOGGING_H__
#define __COMMON__LOGGING_H__

#include <QString>
#include <fstream>
#include <functional>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>

namespace common {

/**
 * A single message that was logged. The individual parts are kept separate so that a
 * user interface can present them differently, for example coloring the header of the
 * message differently from its contents.
 */
struct LogEntry {
    enum class Level {
        Info = 0,
        Debug
    };

    /// The local time at which the message was logged
    std::string time;
    /// The category/type of the message
    std::string category;
    /// The actual message
    std::string message;
    /// Whether this is a regular or a debug message
    Level level = Level::Info;
    /// An optional identifier of the remote party that the message relates to, for
    /// example the name of a node or the address of a peer. Empty if the message does not
    /// relate to any specific remote party
    std::string source;
};

/**
 * Returns the plain text representation of the provided \p entry as it is written into
 * the log file.
 */
std::string toString(const LogEntry& entry);

} // namespace common

/**
 * This method is a shortcut for a more convenient logging. Calling this function is
 * equivalent to calling `common::Log::ref().logMessage(msg)`.
 *
 * \param category The category/type of the message to be logged
 * \param message The message that is to be logged and passed to the Log::logMessage
 *        function
 * \param source An optional identifier of the remote party (node, peer) that this
 *        message relates to. It is not part of the logged text but is used for the
 *        presentation in the user interface
 */
void Log(std::string category, std::string message, std::string source = "");

/**
 * This method is a shortcut for a more convenient debug logging. Calling this function is
 * equivalent to calling `common::Log::ref().logDebugMessage(msg)`, which means that if
 * the Log was created not accepting debug messages, this function will not do any work.
 *
 * \param category The category/type of the message to be logged
 * \param message The message that is to be logged and passed to the Log::logMessage
 *        function
 * \param source An optional identifier of the remote party (node, peer) that this
 *        message relates to. It is not part of the logged text but is used for the
 *        presentation in the user interface
 */
void Debug(std::string category, std::string message, std::string source = "");

/**
 * A logging function suitable to be passed to the qInstallMessageHandler to redirect Qt
 * log messages to our built-in functionality. See the Qt documentation for explanations
 * of the parameters
 */
void QtLogFunction(QtMsgType, const QMessageLogContext&, const QString& msg);

namespace common {

/**
 * This static class provides the ability to log information to both the console and a
 * persistent file. The file will be created in working directory of the application will
 * is partially determined by the \c application variable that is passed to the initialize
 * function. Every following call to logMessage will be relegated to both a file that is
 * called `log_{application}.txt`. as well as the console. Every time the log file is
 * created, the old contents will be silently overwritten.
 */
class Log {
public:
    /// The callback that is invoked for every message that is logged
    using LoggingFunction = std::function<void(const LogEntry&)>;

    /**
     * Initializes the static Log and opens the log file for reading.
     *
     * \param application The name of the application. This is used for creating
     *        unique(ish) names for the log.
     * \param createLogFile Determines whether all log messages should also be printed
     *        to file
     * \param shouldLogDebug Determines whether debug-style messages should be logged or
     *        ignored
     * \param loggingFunction This callback function is called whenever a message is
     *        logged
     */
    static void initialize(std::string application, bool createLogFile,
        bool shouldLogDebug,
        LoggingFunction loggingFunction = [](const LogEntry&) {});

    /**
     * Returns the static reference to the Log instance.
     *
     * \return The static reference to the Log instance
     *
     * \pre Log::initialize needs to be called before the first call to Log::ref
     */
    static Log* ref();

    /**
     * Logs a message with the Log. This message is both logged to the log file as well
     * as to the console using the \c qDebug macro. Every content to the file is flushed
     * immediately.
     *
     * \param category The category/type of the messages
     * \param message The message that is to be logged
     * \param source The optional remote party that the message relates to
     */
    static void logMessage(std::string category, std::string message,
        std::string source = "");

    /**
     * Logs a debug message with the Log. If the Log was created accepting debug log
     * messages, this message is both logged to the log file as well as to the console
     * using the \c qDebug macro. Every content to the file is flushed immediately.
     *
     * \param category The category/type of the messages
     * \param message The message that is to be logged
     * \param source The optional remote party that the message relates to
     */
    static void logDebugMessage(std::string category, std::string message,
        std::string source = "");

    /**
     * Performs a log rotation action. If \p keepLog is \c true, the old log file is saved
     * to a new filename by adding the current date. If the parameter is \c false, the old
     * log file is discarded.
     */
    void performLogRotation(bool keepLog);

    /**
     * Returns \c true if debug messages should be logged.
     */
    bool shouldLogDebugMessage() const;

    /**
     * Sets a logging function that will get called whenever a message should be logged.
     */
    void setLoggingFunction(LoggingFunction loggingFunction);

private:
    /// Writes the \p entry to the log file and passes it to the logging function
    static void logEntry(const LogEntry& entry);

    /**
     * Constructs a Log and opens the file for reading, overwriting any old content that
     * was in the file previously.
     *
     * \param application The name of the application that requested the log file
     * \param createLogFile Determines whether all log messages should also be printed
     *        to file
     * \param shouldLogDebug If this is set to \c true, debug messages will also be logged
     *        if it is \c false, these debug messages will be ignored
     */
    Log(std::string application, bool createLogFile, bool shouldLogDebug);

    // The static Log that is returned in the Log::ref method
    static Log* _log;

    const bool _shouldLogDebug;

    /// Mutex that protects the access to the log file
    std::mutex _access;

    /// The log file to which all messages from the logMessage method get logged
    std::string _filePath;
    std::ofstream _file;

    LoggingFunction _loggingFunction;
};

} // namespace common

inline void QtLogFunction(QtMsgType, const QMessageLogContext&, const QString& msg) {
    Log("Qt", msg.toLocal8Bit().constData());
}

inline void Log(std::string category, std::string message, std::string source) {
    common::Log::logMessage(std::move(category), std::move(message), std::move(source));
}

inline void Debug(std::string category, std::string message, std::string source) {
    // This function checks whether debug messages should be logged and ignores them if the
    // Log has not been initialized yet, for example in the unit tests
    common::Log::logDebugMessage(
        std::move(category), std::move(message), std::move(source)
    );
}

#endif // __COMMON__LOGGING_H__
