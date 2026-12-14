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

#include "tray/outputdecoder.h"
#include <nlohmann/json.hpp>
#include <format>
#include <string>
#include <vector>

using tray::OutputDecoder;
using tray::splitUtf8;

namespace {
    // The UTF-8 encoding of the replacement character U+FFFD
    constexpr std::string_view Replacement = "\xef\xbf\xbd";
} // namespace

TEST_CASE("OutputDecoder: ASCII", "[OutputDecoder]") {
    OutputDecoder decoder;
    CHECK(decoder.decode("Hello\r\nWorld") == "Hello\r\nWorld");
}

TEST_CASE("OutputDecoder: Valid UTF-8", "[OutputDecoder]") {
    OutputDecoder decoder;
    // 'ä' and the four byte long 😀
    CHECK(decoder.decode("\xc3\xa4 \xf0\x9f\x98\x80") == "\xc3\xa4 \xf0\x9f\x98\x80");
}

TEST_CASE("OutputDecoder: Character split between reads", "[OutputDecoder]") {
    OutputDecoder decoder;
    CHECK(decoder.decode("a\xf0\x9f") == "a");
    CHECK(decoder.decode("\x98") == "");
    CHECK(decoder.decode("\x80" "b") == "\xf0\x9f\x98\x80" "b");
}

TEST_CASE("OutputDecoder: Invalid UTF-8", "[OutputDecoder]") {
    OutputDecoder decoder;
    // An 'ä' in the Windows-1252 code page followed by a regular character, and a lone
    // continuation byte
    const std::string res = decoder.decode("\xe4" "b\x80");
    CHECK(res == std::format("{}b{}", Replacement, Replacement));

    // The result can be used in a JSON message without errors
    nlohmann::json j = res;
    CHECK_NOTHROW(j.dump());
}

TEST_CASE("OutputDecoder: Invalid character split between reads", "[OutputDecoder]") {
    // e4 looks like the start of a three byte long character, but the next byte shows
    // that it is not. The following character must not be lost
    OutputDecoder decoder;
    std::string res = decoder.decode("\xe4");
    res += decoder.decode("C\x80");
    CHECK(res == std::format("{}C{}", Replacement, Replacement));
}

TEST_CASE("OutputDecoder: Null characters are kept", "[OutputDecoder]") {
    OutputDecoder decoder;
    const std::string res = decoder.decode(QByteArrayView("a\0b", 3));
    CHECK(res == std::string("a\0b", 3));
}

TEST_CASE("splitUtf8: Short text", "[OutputDecoder]") {
    CHECK(splitUtf8("", 4).empty());
    CHECK(splitUtf8("abcd", 4) == std::vector<std::string>{ "abcd" });
}

TEST_CASE("splitUtf8: ASCII", "[OutputDecoder]") {
    CHECK(
        splitUtf8("abcdefghij", 4) == std::vector<std::string>{ "abcd", "efgh", "ij" }
    );
}

TEST_CASE("splitUtf8: Characters are not split", "[OutputDecoder]") {
    // 'a' followed by two 'ä' (2 bytes each) and a 😀 (4 bytes)
    const std::string text = "a\xc3\xa4\xc3\xa4\xf0\x9f\x98\x80";
    const std::vector<std::string> pieces = splitUtf8(text, 4);
    CHECK(
        pieces ==
        std::vector<std::string>{ "a\xc3\xa4", "\xc3\xa4", "\xf0\x9f\x98\x80" }
    );
}

TEST_CASE("splitUtf8: Invalid UTF-8 still makes progress", "[OutputDecoder]") {
    // Only continuation bytes, which can't occur in valid UTF-8
    const std::string text = std::string(10, '\x80');
    const std::vector<std::string> pieces = splitUtf8(text, 4);
    CHECK(pieces.size() == 3);
}
