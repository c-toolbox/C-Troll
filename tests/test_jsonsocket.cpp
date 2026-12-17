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

#include <WinSock2.h>
#include <WS2tcpip.h>

#include "eventloop.h"
#include "jsonsocket.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <memory>
#include <string>
#include <vector>

using namespace std::chrono_literals;
using test::processEventsFor;
using test::waitUntil;

namespace {
    // A JsonSocket that is connected to a plain socket on the other side, through which
    // the tests send raw data
    struct Connection {
        Connection() {
            REQUIRE(server.listen(QHostAddress::LocalHost, 0));
            QObject::connect(
                &socket, &common::JsonSocket::messageReceived,
                [this](nlohmann::json message) { received.push_back(std::move(message)); }
            );
        }

        // Connects the JsonSocket to the server and returns the other side of the
        // connection
        std::unique_ptr<QTcpSocket> connect() {
            socket.connectToHost("127.0.0.1", server.serverPort());
            REQUIRE(waitUntil([&]() {
                return socket.state() == QTcpSocket::ConnectedState &&
                       server.hasPendingConnections();
            }));
            return std::unique_ptr<QTcpSocket>(server.nextPendingConnection());
        }

        QTcpServer server;
        common::JsonSocket socket = common::JsonSocket(std::make_unique<QTcpSocket>());
        std::vector<nlohmann::json> received;
    };
} // namespace

TEST_CASE("JsonSocket: Messages are received", "[JsonSocket]") {
    Connection connection;
    std::unique_ptr<QTcpSocket> peer = connection.connect();

    // The second message is split across two writes
    peer->write("7#{\"a\":1}7#{\"a\"");
    peer->flush();
    processEventsFor(std::chrono::milliseconds(100));
    peer->write(":2}");

    REQUIRE(waitUntil([&]() { return connection.received.size() == 2; }));
    CHECK(connection.received[0]["a"] == 1);
    CHECK(connection.received[1]["a"] == 2);
}

namespace {
    // Returns the value of the TCP option of the provided socket
    DWORD socketOption(const QTcpSocket& socket, int level, int option) {
        DWORD value = 0;
        int size = sizeof(value);
        const int res = getsockopt(
            static_cast<SOCKET>(socket.socketDescriptor()),
            level,
            option,
            reinterpret_cast<char*>(&value),
            &size
        );
        REQUIRE(res == 0);
        return value;
    }
} // namespace

TEST_CASE("JsonSocket: Keep-alive is enabled", "[JsonSocket]") {
    QTcpServer server;
    REQUIRE(server.listen(QHostAddress::LocalHost, 0));

    // An outgoing connection
    std::unique_ptr<QTcpSocket> outgoing = std::make_unique<QTcpSocket>();
    const QTcpSocket* outgoingSocket = outgoing.get();
    common::JsonSocket client(std::move(outgoing));
    client.connectToHost("127.0.0.1", server.serverPort());
    REQUIRE(waitUntil([&]() {
        return client.state() == QTcpSocket::ConnectedState &&
               server.hasPendingConnections();
    }));

    // A connection that was accepted by a server
    std::unique_ptr<QTcpSocket> incoming =
        std::unique_ptr<QTcpSocket>(server.nextPendingConnection());
    const QTcpSocket* incomingSocket = incoming.get();
    common::JsonSocket accepted(std::move(incoming));

    for (const QTcpSocket* socket : { outgoingSocket, incomingSocket }) {
        CHECK(socketOption(*socket, SOL_SOCKET, SO_KEEPALIVE) != 0);
        CHECK(socketOption(*socket, IPPROTO_TCP, TCP_KEEPIDLE) == 5);
        CHECK(socketOption(*socket, IPPROTO_TCP, TCP_KEEPINTVL) == 1);
        CHECK(socketOption(*socket, IPPROTO_TCP, TCP_KEEPCNT) == 5);
    }
}

TEST_CASE("JsonSocket: Oversized message closes the connection", "[JsonSocket]") {
    Connection connection;
    std::unique_ptr<QTcpSocket> peer = connection.connect();

    peer->write("99999999#");
    REQUIRE(waitUntil([&]() {
        return connection.socket.state() == QTcpSocket::UnconnectedState;
    }));
    CHECK(connection.received.empty());
}

TEST_CASE("JsonSocket: Data of a previous connection is discarded", "[JsonSocket]") {
    Connection connection;
    std::unique_ptr<QTcpSocket> first = connection.connect();

    // The connection ends in the middle of a message
    first->write("10#{\"a\"");
    first->flush();
    processEventsFor(std::chrono::milliseconds(200));
    first->disconnectFromHost();
    REQUIRE(waitUntil([&]() {
        return connection.socket.state() == QTcpSocket::UnconnectedState;
    }));

    // The first message of the new connection must not be treated as the rest of the
    // old message
    std::unique_ptr<QTcpSocket> second = connection.connect();
    second->write("2#{}");
    REQUIRE(waitUntil([&]() { return connection.received.size() == 1; }, 2s));
    CHECK(connection.received[0] == nlohmann::json::object());
}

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
