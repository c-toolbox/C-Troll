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
#include <algorithm>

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
    connect(_socket.get(), &QTcpSocket::disconnected, this, &JsonSocket::disconnected);
    _socket->setProxy(QNetworkProxy::NoProxy);
}

void JsonSocket::connectToHost(const std::string& host, int port) {
    Debug(std::format("Connecting to {}:{}", host, port));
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
    const std::string msg = std::format("{}#{}", jsonText.size(), jsonText);

    const qint64 res = _socket->write(msg.data(), static_cast<qint64>(msg.size()));
    if (res != static_cast<qint64>(msg.size())) {
        ::Log("JsonSocket", std::format("Error writing message: {})", msg));
    }
    _socket->flush();
}

void JsonSocket::readToBuffer() {
    try {
        const QByteArray incomingData = _socket->readAll();

        // A message can be split across multiple packages, so the new data has to be
        // appended to whatever is left over from the previous read
        _buffer.insert(_buffer.end(), incomingData.begin(), incomingData.end());

        parseBuffer();
    }
    catch (const std::exception&) {
        ::Log("JsonSocket::readToBuffer", "Caught exception when trying to read buffer");
        ::Log("JsonSocket::readToBuffer (Buffer Size", std::to_string(_buffer.size()));
        ::Log("JsonSocket::readToBuffer (payload size)", std::to_string(_payloadSize));
    }
}

void JsonSocket::parseBuffer() {
    // A single read might contain any number of messages, so we keep extracting messages
    // until the buffer only holds an incomplete one
    while (true) {
        // If it is the first package to arrive, we extract the expected length of the
        // message
        if (_payloadSize == -1) {
            const auto it = std::ranges::find(_buffer, '#');
            if (it == _buffer.end()) {
                // The header has not been fully received yet
                return;
            }

            const std::string sizeString = std::string(_buffer.begin(), it);
            _buffer.erase(_buffer.begin(), it + 1);

            int payloadSize = -1;
            try {
                size_t nCharacters = 0;
                payloadSize = std::stoi(sizeString, &nCharacters);
                if (nCharacters != sizeString.size() || payloadSize < 0) {
                    payloadSize = -1;
                }
            }
            catch (const std::exception&) {
                payloadSize = -1;
            }

            if (payloadSize == -1) {
                // The header is malformed, so we drop it and try to resynchronize on the
                // next header separator rather than discarding the remaining messages
                ::Log(
                    "JsonSocket::parseBuffer",
                    std::format("Received invalid message header '{}'", sizeString)
                );
                continue;
            }

            _payloadSize = payloadSize;
        }

        if (_payloadSize > static_cast<int>(_buffer.size())) {
            // The payload has not been fully received yet
            return;
        }

        const std::string json = std::string(
            _buffer.begin(),
            _buffer.begin() + _payloadSize
        );
        _buffer.erase(_buffer.begin(), _buffer.begin() + _payloadSize);
        _payloadSize = -1;

        try {
            nlohmann::json message = nlohmann::json::parse(json);
            emit messageReceived(std::move(message));
        }
        catch (const std::exception&) {
            // Only the offending message is dropped; the framing stays intact so any
            // following message can still be parsed
            ::Log(
                "JsonSocket::parseBuffer",
                std::format("Error parsing message '{}'", json)
            );
        }
    }
}

std::string JsonSocket::localAddress() const {
    return _socket->localAddress().toString().toLocal8Bit().constData();
}

std::string JsonSocket::peerAddress() const {
    return _socket->peerAddress().toString().toLocal8Bit().constData();
}

} // namespace common
