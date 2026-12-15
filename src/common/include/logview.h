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

#ifndef __COMMON__LOGVIEW_H__
#define __COMMON__LOGVIEW_H__

#include <QTextEdit>

#include "logging.h"
#include <QColor>
#include <cstdint>
#include <functional>
#include <string_view>

namespace common {

/**
 * A read-only text view that presents log entries. The parts of each entry are formatted
 * differently: the time stamp is subdued, the header (the category) is colored according
 * to the type of the message, and the message itself is shown in the regular text color.
 * Errors and warnings use a dedicated header color, debug messages are subdued, and
 * messages that relate to a remote party (for example a node) get a header color that is
 * unique to that remote party.
 */
class LogView : public QTextEdit {
public:
    /// Returns the header color that is used for messages from the provided source
    using SourceColorFunction = std::function<QColor(std::string_view source)>;

    explicit LogView(QWidget* parent = nullptr);

    /**
     * Adds the \p entry at the end of the view. If the view was scrolled to the bottom
     * before, it will stay at the bottom after the entry was added.
     */
    void appendEntry(const LogEntry& entry);

    /**
     * Sets the function that is used to determine the header color for messages that
     * have a source. By default, the color is derived from the name of the source.
     */
    void setSourceColorFunction(SourceColorFunction sourceColor);

private:
    SourceColorFunction _sourceColor;
};

/// The color in which the time stamp of each message is shown
inline const QColor LogTimeColor = QColor(128, 128, 128);
/// The header color for regular messages that don't relate to a specific source
inline const QColor LogHeaderColor = QColor(154, 180, 206);
/// The header color for debug messages that don't relate to a specific source
inline const QColor LogDebugColor = QColor(128, 128, 128);
/// The header and message color for debug messages
inline const QColor LogDebugMessageColor = QColor(160, 160, 160);
/// The header color for warnings
inline const QColor LogWarningColor = QColor(240, 176, 80);
/// The message color for warnings
inline const QColor LogWarningMessageColor = QColor(240, 200, 128);
/// The header color for errors
inline const QColor LogErrorColor = QColor(255, 96, 96);
/// The message color for errors
inline const QColor LogErrorMessageColor = QColor(255, 140, 140);

/**
 * Returns a color for the \p index. Consecutive indices result in colors whose hues are
 * spread out as far as possible, so that the first few colors are easily distinguishable
 * from each other. All colors are readable on a dark background.
 */
QColor colorForIndex(std::uint64_t index);

/**
 * Returns a color that is derived from the \p source name. The same name will always
 * result in the same color.
 */
QColor colorForSource(std::string_view source);

/**
 * Returns \c true if the \p entry represents an error, as determined by its category.
 */
bool isError(const LogEntry& entry);

/**
 * Returns \c true if the \p entry represents a warning, as determined by its category.
 */
bool isWarning(const LogEntry& entry);

} // namespace common

#endif // __COMMON__LOGVIEW_H__
