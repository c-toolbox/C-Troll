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

#ifndef __COMMON__JSONSOCKET_H__
#define __COMMON__JSONSOCKET_H__

#include <QObject>

#include "messageframer.h"
#include <QTcpSocket>
#include <nlohmann/json.hpp>
#include <memory>
#include <string>
#include <vector>

namespace common {

/**
 * This socket handles connections that transmit entire JSON messages. Individual packages
 * are cached. When a complete JSON object is received, the messageReceived signal is
 * emitted. Similarly, the write method will transmit a JSON object through the socket to
 * the receiver. See MessageFramer for the format of the messages. If the remote side
 * sends a message that exceeds the size limits, the connection is closed. The connection
 * is also closed if the remote side stops responding, for example because the computer
 * lost power, which is detected with TCP keep-alive probes.
 */
class JsonSocket : public QObject {
Q_OBJECT
public:
    explicit JsonSocket(std::unique_ptr<QTcpSocket> socket);
    virtual ~JsonSocket() = default;

    void connectToHost(const std::string& host, int port);
    void disconnectFromHost();
    QTcpSocket::SocketState state() const;

    void write(const nlohmann::json& json);

    std::string localAddress() const;
    std::string peerAddress() const;

signals:
    void messageReceived(nlohmann::json message);
    void disconnected();

private:
    void readToBuffer();

    // Configures the connection so that it is closed within seconds if the remote side
    // disappears without closing it
    void enableKeepAlive();

    std::unique_ptr<QTcpSocket> _socket;
    MessageFramer _framer;
};

} // namespace common

#endif // __COMMON__JSONSOCKET_H__
