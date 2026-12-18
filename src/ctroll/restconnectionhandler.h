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

#ifndef __CTROLL__RESTCONNECTIONHANDLER_H__
#define __CTROLL__RESTCONNECTIONHANDLER_H__

#include <QObject>

#include "cluster.h"
#include "node.h"
#include "program.h"
#include <QHostAddress>
#include <QHttpServer>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ctroll {

/**
 * Provides the REST API through which other applications, such as the Starter, can start
 * and stop programs and request information about the nodes, clusters, and programs.
 * Requests are handled by handleRequest, which is independent of the HTTP server that
 * receives them.
 */
class RestConnectionHandler : public QObject {
Q_OBJECT
public:
    /// A request to the REST API
    struct Request {
        enum class Method {
            Get,
            Post,
            Other
        };

        Method method = Method::Get;

        /// The path of the requested URL with all percent-encoded characters decoded
        std::string path;

        /// The parameters from the query of a GET request or the form-encoded body of a
        /// POST request
        std::map<std::string, std::string> parameters;

        /// The value of the Authorization header, if the request contained one
        std::optional<std::string> authorization;

        /// Whether the request was sent from the same computer
        bool isLoopback = true;
    };

    /// The response to a request to the REST API
    struct Response {
        enum class Status {
            Ok = 200,
            BadRequest = 400,
            Unauthorized = 401,
            Forbidden = 403,
            NotFound = 404
        };

        Status status = Status::Ok;

        /// The MIME type of the body, either `text/plain` or `application/json`
        std::string contentType;

        std::string body;
    };

    /**
     * Creates the handler and starts listening on the provided \p port. If
     * \p acceptOnlyLoopbackConnection is `true`, the API only listens on the loopback
     * addresses, so that it can't be reached from other computers. If the \p user and
     * \p password are not empty, every request has to provide them using basic
     * authentication. The endpoint that starts arbitrary executables is only available if
     * \p provideCustomProgramAPI is `true`.
     */
    RestConnectionHandler(QObject* parent, int port,
        bool acceptOnlyLoopbackConnection = true, std::string user = "",
        std::string password = "", bool provideCustomProgramAPI = false);

    /**
     * Handles the \p request and returns the response. Requests to start or stop
     * programs emit the corresponding signals.
     */
    Response handleRequest(const Request& request);

    /**
     * Returns the addresses and ports on which the API is listening.
     */
    std::vector<std::pair<QHostAddress, quint16>> listeners() const;

signals:
    void startProgram(Cluster::ID clusterId, Program::ID programId,
        Program::Configuration::ID configurationId, Program::TemplateValues values);
    void stopProgram(Cluster::ID clusterId, Program::ID programId,
        Program::Configuration::ID configurationId);
    void startCustomProgram(Node::ID nodeId, std::string executable,
        std::string workingDir, std::string arguments);

private:
    Response handleStartProgramMessage(const Cluster& cluster, const Program& program,
        const Program::Configuration& configuration, Program::TemplateValues values);
    Response handleStopProgramMessage(const Cluster& cluster, const Program& program,
        const Program::Configuration& configuration);
    Response handleStartCustomProgramMessage(
        std::map<std::string, std::string> params);
    Response handleProgramInfoMessage();
    Response handleClusterInfoMessage();
    Response handleNodeInfoMessage();
    Response handleApiInfoMessage();

    QHttpServer _server;
    const bool _hasCustomProgramAPI = false;
    const bool _acceptOnlyLoopbackConnection = true;
    const std::string _secret;
};

} // namespace ctroll

#endif // __CTROLL_RESTCONNECTIONHANDLER_H__
