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

#include <catch2/catch_test_macros.hpp>

#include "logging.h"
#include "logview.h"
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

using common::LogEntry;
using common::LogView;

namespace {
    LogEntry entry(std::string category, std::string message,
                   LogEntry::Level level = LogEntry::Level::Info, std::string source = "")
    {
        return {
            .time = "2026-12-15 12:34:56.789",
            .category = std::move(category),
            .message = std::move(message),
            .level = level,
            .source = std::move(source)
        };
    }

    // Returns the foreground color of the character at position `pos` of `block`
    QColor colorAt(const QTextBlock& block, int pos) {
        QTextCursor cursor(block);
        cursor.setPosition(block.position() + pos + 1);
        return cursor.charFormat().foreground().color();
    }

    // Returns the position of the first character of the category in the block
    int categoryPos(const LogEntry& e) {
        return static_cast<int>(e.time.size()) + 2;
    }

    // Returns the position of the first character of the message in the block
    int messagePos(const LogEntry& e) {
        const int debug = e.level == LogEntry::Level::Debug ? 8 : 0;
        return categoryPos(e) + static_cast<int>(e.category.size()) + 4 + debug;
    }
} // namespace

TEST_CASE("Logging: Plain text of a message", "[Logging]") {
    const LogEntry e = entry("Status", "Hello");
    CHECK(common::toString(e) == "2026-12-15 12:34:56.789  (Status): Hello");
}

TEST_CASE("Logging: Plain text of a debug message", "[Logging]") {
    const LogEntry e = entry("Status", "Hello", LogEntry::Level::Debug);
    CHECK(common::toString(e) == "2026-12-15 12:34:56.789  (Status): {Debug} Hello");
}

TEST_CASE("Logging: Source is not part of the plain text", "[Logging]") {
    const LogEntry e = entry("Sending [node]", "{}", LogEntry::Level::Info, "node");
    CHECK(common::toString(e) == "2026-12-15 12:34:56.789  (Sending [node]): {}");
}

TEST_CASE("LogView: Shows the same text as the log file", "[LogView]") {
    LogView view;
    const LogEntry e1 = entry("Status", "First");
    const LogEntry e2 = entry("Status", "Second", LogEntry::Level::Debug);
    view.appendEntry(e1);
    view.appendEntry(e2);

    const std::string expected = common::toString(e1) + "\n" + common::toString(e2);
    CHECK(view.toPlainText().toStdString() == expected);
}

TEST_CASE("LogView: Messages are never interpreted as markup", "[LogView]") {
    LogView view;
    const LogEntry e = entry("Received", "<b>bold</b> & <i>italic</i>");
    view.appendEntry(e);
    CHECK(view.toPlainText().toStdString() == common::toString(e));
}

TEST_CASE("LogView: Header and message are colored differently", "[LogView]") {
    LogView view;
    const LogEntry e = entry("Status", "Message");
    view.appendEntry(e);

    const QTextBlock block = view.document()->firstBlock();
    CHECK(colorAt(block, 0) == common::LogTimeColor);
    CHECK(colorAt(block, categoryPos(e)) == common::LogHeaderColor);
    CHECK(colorAt(block, messagePos(e)) != common::LogHeaderColor);
}

TEST_CASE("LogView: Errors and warnings", "[LogView]") {
    LogView view;
    const LogEntry error = entry("Process Error", "Failed");
    const LogEntry warning = entry("Warning", "Careful");
    view.appendEntry(error);
    view.appendEntry(warning);

    const QTextBlock errorBlock = view.document()->firstBlock();
    CHECK(colorAt(errorBlock, categoryPos(error)) == common::LogErrorColor);
    CHECK(colorAt(errorBlock, messagePos(error)) == common::LogErrorMessageColor);

    const QTextBlock warningBlock = errorBlock.next();
    CHECK(colorAt(warningBlock, categoryPos(warning)) == common::LogWarningColor);
    CHECK(colorAt(warningBlock, messagePos(warning)) == common::LogWarningMessageColor);
}

TEST_CASE("LogView: Debug messages", "[LogView]") {
    LogView view;
    const LogEntry e = entry("Status", "Message", LogEntry::Level::Debug);
    view.appendEntry(e);

    const QTextBlock block = view.document()->firstBlock();
    CHECK(colorAt(block, categoryPos(e)) == common::LogDebugColor);
    CHECK(colorAt(block, messagePos(e)) == common::LogDebugMessageColor);
}

TEST_CASE("LogView: Messages are colored by their source", "[LogView]") {
    LogView view;
    const LogEntry a1 = entry("Sending [a]", "1", LogEntry::Level::Info, "node-a");
    const LogEntry b = entry("Sending [b]", "2", LogEntry::Level::Info, "node-b");
    const LogEntry a2 = entry("Received [a]", "3", LogEntry::Level::Info, "node-a");
    view.appendEntry(a1);
    view.appendEntry(b);
    view.appendEntry(a2);

    const QTextBlock blockA1 = view.document()->firstBlock();
    const QTextBlock blockB = blockA1.next();
    const QTextBlock blockA2 = blockB.next();
    const QColor colorA1 = colorAt(blockA1, categoryPos(a1));
    const QColor colorB = colorAt(blockB, categoryPos(b));
    const QColor colorA2 = colorAt(blockA2, categoryPos(a2));

    CHECK(colorA1 == common::colorForSource("node-a"));
    CHECK(colorB == common::colorForSource("node-b"));
    CHECK(colorA1 == colorA2);
    CHECK(colorA1 != colorB);
    CHECK(colorA1 != common::LogHeaderColor);
}

TEST_CASE("LogView: Custom source color function", "[LogView]") {
    LogView view;
    view.setSourceColorFunction([](std::string_view) { return QColor(1, 2, 3); });
    const LogEntry e = entry("Sending", "1", LogEntry::Level::Info, "node");
    view.appendEntry(e);

    const QTextBlock block = view.document()->firstBlock();
    CHECK(colorAt(block, categoryPos(e)) == QColor(1, 2, 3));
}

TEST_CASE("LogView: Source colors are not confused with errors", "[LogView]") {
    for (std::uint64_t i = 0; i < 100; i++) {
        const int hue = common::colorForIndex(i).hslHue();
        CHECK(hue >= 70);
        CHECK(hue <= 320);
    }
    for (std::string_view source : { "Left", "Center", "Right", "127.0.0.1" }) {
        const int hue = common::colorForSource(source).hslHue();
        CHECK(hue >= 70);
        CHECK(hue <= 320);
    }
}

TEST_CASE("LogView: Indexed colors are distinct", "[LogView]") {
    for (std::uint64_t i = 0; i < 8; i++) {
        for (std::uint64_t j = i + 1; j < 8; j++) {
            const int hueI = common::colorForIndex(i).hslHue();
            const int hueJ = common::colorForIndex(j).hslHue();
            const int diff = std::abs(hueI - hueJ);
            CHECK(std::min(diff, 360 - diff) >= 20);
        }
    }
}
