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

#include "eventloop.h"
#include "jsonsocket.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <memory>
#include <string>

using test::waitUntil;

TEST_CASE("JsonSocket: Invalid UTF-8 is replaced when writing", "[JsonSocket]") {
    QTcpServer server;
    REQUIRE(server.listen(QHostAddress::LocalHost, 0));

    common::JsonSocket socket(std::make_unique<QTcpSocket>());
    socket.connectToHost("127.0.0.1", server.serverPort());
    REQUIRE(waitUntil([&]() {
        return socket.state() == QTcpSocket::ConnectedState &&
               server.hasPendingConnections();
    }));
    std::unique_ptr<QTcpSocket> peer =
        std::unique_ptr<QTcpSocket>(server.nextPendingConnection());

    // An 'ä' in the Windows-1252 code page, which is not valid UTF-8
    nlohmann::json message;
    message["text"] = "a\xe4" "b";
    REQUIRE_NOTHROW(socket.write(message));

    // The message is sent as <size>#<payload>
    QByteArray received;
    REQUIRE(waitUntil([&]() {
        received += peer->readAll();
        const qsizetype separator = received.indexOf('#');
        return separator != -1 &&
               received.size() - separator - 1 >= received.left(separator).toInt();
    }));
    const qsizetype separator = received.indexOf('#');
    const std::string payload = received.mid(separator + 1).toStdString();
    CHECK(received.left(separator).toInt() == static_cast<int>(payload.size()));

    const nlohmann::json parsed = nlohmann::json::parse(payload);
    CHECK(parsed["text"] == "a\xef\xbf\xbd" "b");
}
