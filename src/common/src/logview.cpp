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

#include "logview.h"

#include <QScrollBar>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

namespace {
    bool containsCaseInsensitive(std::string_view haystack, std::string_view needle) {
        const auto it = std::ranges::search(
            haystack,
            needle,
            [](char lhs, char rhs) {
                const unsigned char l = static_cast<unsigned char>(lhs);
                const unsigned char r = static_cast<unsigned char>(rhs);
                return std::tolower(l) == std::tolower(r);
            }
        );
        return !it.empty();
    }

    // Returns a color that is readable on a dark background for the provided value in
    // [0, 1). The red, orange, and amber hues are reserved for errors and warnings, so the
    // value is mapped onto the remaining hues between yellow-green and magenta
    QColor colorForHue(double value) {
        constexpr double MinHue = 70.0 / 360.0;
        constexpr double MaxHue = 320.0 / 360.0;
        const double hue = MinHue + value * (MaxHue - MinHue);
        return QColor::fromHslF(static_cast<float>(hue), 0.7f, 0.65f);
    }

    QTextCharFormat format(const QColor& color, bool bold = false) {
        QTextCharFormat f;
        if (color.isValid()) {
            f.setForeground(color);
        }
        if (bold) {
            f.setFontWeight(QFont::DemiBold);
        }
        return f;
    }
} // namespace

namespace common {

QColor colorForIndex(std::uint64_t index) {
    // Stepping around the color wheel by the golden ratio distributes the hues evenly
    // for any number of colors. The offset makes the first color green
    constexpr double GoldenRatio = 0.618033988749895;
    constexpr double Offset = 0.2;
    const double hue = std::fmod(Offset + static_cast<double>(index) * GoldenRatio, 1.0);
    return colorForHue(hue);
}

QColor colorForSource(std::string_view source) {
    // FNV-1a hash, which is stable across runs and platforms in contrast to std::hash
    std::uint32_t hash = 2166136261u;
    for (char c : source) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 16777619u;
    }

    // The FNV-1a hashes of similar names are too similar to each other, so the bits are
    // mixed with the finalizer of MurmurHash3 to spread similar names across all hues
    hash ^= hash >> 16;
    hash *= 0x85ebca6bu;
    hash ^= hash >> 13;
    hash *= 0xc2b2ae35u;
    hash ^= hash >> 16;
    return colorForHue(static_cast<double>(hash % 360) / 360.0);
}

bool isError(const LogEntry& entry) {
    return containsCaseInsensitive(entry.category, "error");
}

bool isWarning(const LogEntry& entry) {
    return containsCaseInsensitive(entry.category, "warning");
}

LogView::LogView(QWidget* parent)
    : QTextEdit(parent)
    , _sourceColor(&colorForSource)
{
    setReadOnly(true);
    setUndoRedoEnabled(false);
}

void LogView::appendEntry(const LogEntry& entry) {
    // An invalid color means that the default text color of the widget is used
    QColor headerColor = LogHeaderColor;
    QColor messageColor;
    if (isError(entry)) {
        headerColor = LogErrorColor;
        messageColor = LogErrorMessageColor;
    }
    else if (isWarning(entry)) {
        headerColor = LogWarningColor;
        messageColor = LogWarningMessageColor;
    }
    else if (!entry.source.empty()) {
        headerColor = _sourceColor(entry.source);
    }
    else if (entry.level == LogEntry::Level::Debug) {
        headerColor = LogDebugColor;
    }

    if (entry.level == LogEntry::Level::Debug && !messageColor.isValid()) {
        messageColor = LogDebugMessageColor;
    }

    // We only want to follow new messages if the user has not scrolled away from the end
    QScrollBar* scrollBar = verticalScrollBar();
    const bool isAtBottom = scrollBar->value() == scrollBar->maximum();

    QTextCursor cursor = QTextCursor(document());
    cursor.movePosition(QTextCursor::End);
    cursor.beginEditBlock();
    if (!document()->isEmpty()) {
        cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
    }

    // The text is inserted as plain text in separate parts so that nothing in the
    // message can ever be interpreted as markup
    cursor.insertText(QString::fromStdString(entry.time), format(LogTimeColor));
    cursor.insertText("  ", QTextCharFormat());
    cursor.insertText(
        QString::fromStdString(std::format("({})", entry.category)),
        format(headerColor, true)
    );
    cursor.insertText(": ", QTextCharFormat());
    if (entry.level == LogEntry::Level::Debug) {
        cursor.insertText("{Debug} ", format(LogDebugColor));
    }
    cursor.insertText(QString::fromStdString(entry.message), format(messageColor));
    cursor.endEditBlock();

    if (isAtBottom) {
        scrollBar->setValue(scrollBar->maximum());
    }
}

void LogView::setSourceColorFunction(SourceColorFunction sourceColor) {
    _sourceColor = std::move(sourceColor);
}

} // namespace common
