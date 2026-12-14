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

#include "messageframer.h"
#include <format>
#include <string>
#include <string_view>

using common::MessageFramer;

namespace {
    // Returns the JSON text in the format in which it is sent
    std::string frame(std::string_view json) {
        return std::format("{}#{}", json.size(), json);
    }
} // namespace

TEST_CASE("MessageFramer: Single message", "[MessageFramer]") {
    MessageFramer framer;
    const std::vector<nlohmann::json> messages = framer.append(frame(R"({"a":1})"));
    REQUIRE(messages.size() == 1);
    CHECK(messages[0]["a"] == 1);
    CHECK_FALSE(framer.hasFailed());
}

TEST_CASE("MessageFramer: Message split into single bytes", "[MessageFramer]") {
    MessageFramer framer;
    const std::string data = frame(R"({"a":1})");
    for (size_t i = 0; i < data.size() - 1; i++) {
        CHECK(framer.append(data.substr(i, 1)).empty());
    }
    const std::vector<nlohmann::json> messages = framer.append(data.substr(data.size() - 1));
    REQUIRE(messages.size() == 1);
    CHECK(messages[0]["a"] == 1);
}

TEST_CASE("MessageFramer: Several messages in one read", "[MessageFramer]") {
    MessageFramer framer;
    const std::string third = frame(R"({"a":3})");
    const std::vector<nlohmann::json> first = framer.append(
        frame(R"({"a":1})") + frame(R"({"a":2})") + third.substr(0, 4)
    );
    REQUIRE(first.size() == 2);
    CHECK(first[0]["a"] == 1);
    CHECK(first[1]["a"] == 2);

    const std::vector<nlohmann::json> second = framer.append(third.substr(4));
    REQUIRE(second.size() == 1);
    CHECK(second[0]["a"] == 3);
}

TEST_CASE("MessageFramer: Invalid headers are skipped", "[MessageFramer]") {
    MessageFramer framer;
    const std::vector<nlohmann::json> messages =
        framer.append("abc#" + std::string("-1#") + "#" + "1 #" + frame("{}"));
    CHECK(messages.size() == 1);
    CHECK_FALSE(framer.hasFailed());
}

TEST_CASE("MessageFramer: Invalid JSON is skipped", "[MessageFramer]") {
    MessageFramer framer;
    const std::vector<nlohmann::json> messages =
        framer.append(frame("{x") + frame(R"({"a":1})"));
    REQUIRE(messages.size() == 1);
    CHECK(messages[0]["a"] == 1);
    CHECK_FALSE(framer.hasFailed());
}

TEST_CASE("MessageFramer: Maximum payload size", "[MessageFramer]") {
    MessageFramer accepted;
    CHECK(accepted.append(std::format("{}#", MessageFramer::MaxPayloadSize)).empty());
    CHECK_FALSE(accepted.hasFailed());

    MessageFramer rejected;
    CHECK(rejected.append(std::format("{}#", MessageFramer::MaxPayloadSize + 1)).empty());
    CHECK(rejected.hasFailed());
}

TEST_CASE("MessageFramer: Maximum header size", "[MessageFramer]") {
    // A header of the maximum length with leading zeros is still accepted
    MessageFramer accepted;
    CHECK(accepted.append("0000000002#{}").size() == 1);
    CHECK_FALSE(accepted.hasFailed());

    // The limit applies whether or not the separator has been received yet
    MessageFramer withoutSeparator;
    CHECK(withoutSeparator.append(std::string(MessageFramer::MaxHeaderSize, '1')).empty());
    CHECK_FALSE(withoutSeparator.hasFailed());
    CHECK(withoutSeparator.append("1").empty());
    CHECK(withoutSeparator.hasFailed());

    MessageFramer withSeparator;
    CHECK(withSeparator.append("00000000002#{}").empty());
    CHECK(withSeparator.hasFailed());
}

TEST_CASE("MessageFramer: Messages before a failure are returned", "[MessageFramer]") {
    MessageFramer framer;
    const std::vector<nlohmann::json> messages =
        framer.append(frame("{}") + "99999999999#");
    CHECK(messages.size() == 1);
    CHECK(framer.hasFailed());

    // Everything after the failure is ignored
    CHECK(framer.append(frame("{}")).empty());
    CHECK(framer.hasFailed());
}

TEST_CASE("MessageFramer: Reset", "[MessageFramer]") {
    MessageFramer framer;
    CHECK(framer.append("10#{\"a\"").empty());
    framer.reset();
    CHECK(framer.append(frame("{}")).size() == 1);

    CHECK(framer.append("99999999999#").empty());
    CHECK(framer.hasFailed());
    framer.reset();
    CHECK_FALSE(framer.hasFailed());
    CHECK(framer.append(frame("{}")).size() == 1);
}
