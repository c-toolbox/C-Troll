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

#include "jsonsocket.h"

#include "logging.h"
#include <QNetworkProxy>
#include <string_view>

namespace {
    void Debug(std::string msg) {
        ::Debug("JsonSocket", std::move(msg));
    }
} // namespace

namespace common {

JsonSocket::JsonSocket(std::unique_ptr<QTcpSocket> socket)
    : QObject()
    , _socket(std::move(socket))
{
    connect(_socket.get(), &QTcpSocket::readyRead, this, &JsonSocket::readToBuffer);

    // Data that was left over from a previous connection must not be combined with the
    // data of a new connection
    connect(
        _socket.get(), &QTcpSocket::disconnected,
        this, [this]() { _framer.reset(); }
    );
    connect(_socket.get(), &QTcpSocket::disconnected, this, &JsonSocket::disconnected);
    _socket->setProxy(QNetworkProxy::NoProxy);
}

void JsonSocket::connectToHost(const std::string& host, int port) {
    Debug(std::format("Connecting to {}:{}", host, port));
    _framer.reset();
    _socket->connectToHost(QString::fromStdString(host), static_cast<quint16>(port));
}

void JsonSocket::disconnectFromHost() {
    _socket->disconnectFromHost();
}

QTcpSocket::SocketState JsonSocket::state() const {
    return _socket->state();
}
void JsonSocket::write(const nlohmann::json& jsonDocument) {
    // Text that is not valid UTF-8 would cause `dump` to throw an exception, so invalid
    // bytes are replaced instead. The Tray already ensures that the output of processes
    // is valid UTF-8, but other text, such as paths, might not be
    const std::string jsonText = jsonDocument.dump(
        -1,
        ' ',
        false,
        nlohmann::json::error_handler_t::replace
    );
    if (jsonText.size() > MessageFramer::MaxPayloadSize) {
        // The receiver would close the connection, so the message is dropped instead
        ::Log(
            "JsonSocket",
            std::format(
                "Dropping message of {} bytes as it exceeds the maximum size of {} bytes",
                jsonText.size(), MessageFramer::MaxPayloadSize
            )
        );
        return;
    }
    const std::string msg = std::format("{}#{}", jsonText.size(), jsonText);

    const qint64 res = _socket->write(msg.data(), static_cast<qint64>(msg.size()));
    if (res != static_cast<qint64>(msg.size())) {
        ::Log("JsonSocket", std::format("Error writing message: {})", msg));
    }
    _socket->flush();
}

void JsonSocket::readToBuffer() {
    const QByteArray incomingData = _socket->readAll();
    std::vector<nlohmann::json> messages = _framer.append(
        std::string_view(incomingData.data(), static_cast<size_t>(incomingData.size()))
    );

    for (nlohmann::json& message : messages) {
        // An exception from one of the receivers must neither leak into the event loop
        // nor prevent the remaining messages from being handled
        try {
            emit messageReceived(std::move(message));
        }
        catch (const std::exception& e) {
            ::Log(
                "JsonSocket",
                std::format("Caught exception while handling a message: {}", e.what())
            );
        }
    }

    if (_framer.hasFailed()) {
        // The remote side sent a message that exceeds the size limits, so nothing that
        // it sends afterwards can be trusted to be framed correctly
        ::Log(
            "JsonSocket",
            std::format(
                "Closing the connection to {} after receiving an invalid message",
                peerAddress()
            )
        );
        _socket->abort();
    }
}

std::string JsonSocket::localAddress() const {
    return _socket->localAddress().toString().toLocal8Bit().constData();
}

std::string JsonSocket::peerAddress() const {
    return _socket->peerAddress().toString().toLocal8Bit().constData();
}

} // namespace common
