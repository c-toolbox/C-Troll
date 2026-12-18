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

#include "restconnectionhandler.h"

#include "database.h"
#include "logging.h"
#include <QHttpHeaders>
#include <QHttpServerRequest>
#include <QHttpServerResponder>
#include <QHttpServerResponse>
#include <QTcpServer>
#include <QUrl>
#include <QUrlQuery>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cassert>
#include <cctype>
#include <format>
#include <ranges>
#include <stdexcept>
#include <string_view>

namespace {
    using Request = ctroll::RestConnectionHandler::Request;
    using Response = ctroll::RestConnectionHandler::Response;
    using Status = ctroll::RestConnectionHandler::Response::Status;

    enum class Endpoint {
        StartProgram,
        StopProgram,
        InfoApi,
        InfoCluster,
        InfoProgram,
        InfoNode,
        StartCustomProgram,
        Unknown
    };

    void Debug(std::string msg) {
        ::Debug("RestConnectionHandler", std::move(msg));
    }

    void Log(std::string msg) {
        ::Log("REST", std::move(msg));
    }

    Response textResponse(Status status, std::string content) {
        Debug(content);
        return {
            .status = status,
            .contentType = "text/plain; charset=utf-8",
            .body = std::move(content)
        };
    }

    Response jsonResponse(const nlohmann::json& payload) {
        return {
            .status = Status::Ok,
            .contentType = "application/json",
            .body = payload.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)
        };
    }

    Endpoint parseEndpoint(std::string_view value) {
        if (!value.empty() && value.back() == '/') {
            value.remove_suffix(1);
        }

        if (value == "/program/start")       { return Endpoint::StartProgram;       }
        else if (value == "/program/stop")   { return Endpoint::StopProgram;        }
        else if (value == "/program/custom") { return Endpoint::StartCustomProgram; }
        else if (value == "/program")        { return Endpoint::InfoProgram;        }
        else if (value == "/cluster")        { return Endpoint::InfoCluster;        }
        else if (value == "/node")           { return Endpoint::InfoNode;           }
        else if (value == "/api")            { return Endpoint::InfoApi;            }
        else                                 { return Endpoint::Unknown;            }
    }

    // Returns whether the value of an Authorization header contains the expected
    // credentials of the basic authentication scheme. The value has the form
    // `Basic <credentials>`, where the name of the scheme is not case-sensitive
    bool hasCredentials(std::string_view header, std::string_view credentials) {
        const size_t space = header.find(' ');
        if (space == std::string_view::npos) {
            return false;
        }

        const std::string_view scheme = header.substr(0, space);
        std::string_view value = header.substr(space + 1);
        while (!value.empty() && value.front() == ' ') {
            value.remove_prefix(1);
        }

        const bool isBasic = std::ranges::equal(
            scheme,
            std::string_view("basic"),
            [](char lhs, char rhs) {
                return std::tolower(static_cast<unsigned char>(lhs)) == rhs;
            }
        );
        return isBasic && value == credentials;
    }

    std::map<std::string, std::string> parameters(const QUrlQuery& query) {
        std::map<std::string, std::string> res;
        const QList<std::pair<QString, QString>> items =
            query.queryItems(QUrl::FullyDecoded);
        for (const std::pair<QString, QString>& item : items) {
            res[item.first.toStdString()] = item.second.toStdString();
        }
        return res;
    }

    Request toRequest(const QHttpServerRequest& request) {
        Request res;
        switch (request.method()) {
            case QHttpServerRequest::Method::Get:
                res.method = Request::Method::Get;
                break;
            case QHttpServerRequest::Method::Post:
                res.method = Request::Method::Post;
                break;
            default:
                res.method = Request::Method::Other;
                break;
        }

        res.path = request.url().path(QUrl::FullyDecoded).toStdString();

        if (res.method == Request::Method::Get) {
            res.parameters = parameters(request.query());
        }
        else if (res.method == Request::Method::Post) {
            // The body is form-encoded, in which a space is written as '+' and a '+'
            // itself is percent-encoded. QUrlQuery doesn't know about the former
            QByteArray body = request.body();
            body.replace('+', ' ');
            res.parameters = parameters(QUrlQuery(QString::fromUtf8(body)));
        }

        const QHttpHeaders& headers = request.headers();
        if (headers.contains(QHttpHeaders::WellKnownHeader::Authorization)) {
            res.authorization = headers.value(
                QHttpHeaders::WellKnownHeader::Authorization
            ).toByteArray().toStdString();
        }

        res.isLoopback = request.remoteAddress().isLoopback();
        return res;
    }

    struct ProgramInfo {
        const Cluster* cluster = nullptr;
        const Program* program = nullptr;
        const Program::Configuration* configuration = nullptr;
    };

    ProgramInfo extractProgramInfo(const std::map<std::string, std::string>& params) {
        constexpr const char* KeyCluster = "cluster";
        constexpr const char* KeyProgram = "program";
        constexpr const char* KeyConfiguration = "configuration";

        const bool hasCluster = params.contains(KeyCluster);
        const bool hasProgram = params.contains(KeyProgram);
        const bool hasConfiguration = params.contains(KeyConfiguration);
        if (!hasCluster || !hasProgram || !hasConfiguration) {
            return { nullptr, nullptr, nullptr };
        }

        const std::string& cluster = params.at(KeyCluster);
        const std::string& program = params.at(KeyProgram);
        const std::string& configuration = params.at(KeyConfiguration);

        const Cluster* c = ctroll::data::findCluster(cluster);
        const Program* p = ctroll::data::findProgram(program);
        const Program::Configuration* conf =
            p != nullptr ?
            ctroll::data::findConfigurationForProgram(*p, configuration) :
            nullptr;
        return { c, p, conf };
    }

    // Template values are passed as `template.<name>=<value>`. As the names of templates
    // can't contain a `.`, they can't collide with any of the other parameters
    constexpr std::string_view TemplatePrefix = "template.";

    Program::TemplateValues extractTemplateValues(
                                         const std::map<std::string, std::string>& params)
    {
        Program::TemplateValues res;
        for (const auto& [key, value] : params) {
            if (key.starts_with(TemplatePrefix)) {
                res[key.substr(TemplatePrefix.size())] = value;
            }
        }
        return res;
    }

    // Returns the response for an invalid program info, or nothing if it is valid
    std::optional<Response> validate(const ProgramInfo& pi) {
        if (!pi.cluster) {
            return textResponse(Status::BadRequest, "Cluster not found");
        }
        if (!pi.program) {
            return textResponse(Status::BadRequest, "Program not found");
        }
        if (!pi.configuration) {
            return textResponse(Status::BadRequest, "Configuration not found");
        }
        return std::nullopt;
    }
} // namespace

namespace ctroll {

RestConnectionHandler::RestConnectionHandler(QObject* parent, int port,
                                             bool acceptOnlyLoopbackConnection,
                                             std::string user, std::string password,
                                             bool provideCustomProgramAPI)
    : QObject(parent)
    , _hasCustomProgramAPI(provideCustomProgramAPI)
    , _acceptOnlyLoopbackConnection(acceptOnlyLoopbackConnection)
    , _secret(
        (!user.empty() && !password.empty()) ?
        QString::fromStdString(user + ':' + password).toUtf8().toBase64().toStdString() :
        ""
    )
{
    // No routes are registered, so every request ends up in this handler, which leaves
    // the dispatching to `handleRequest`
    _server.setMissingHandler(
        this,
        [this](const QHttpServerRequest& request, QHttpServerResponder& responder) {
            const Response response = handleRequest(toRequest(request));
            responder.sendResponse(QHttpServerResponse(
                QByteArray::fromStdString(response.contentType),
                QByteArray::fromStdString(response.body),
                static_cast<QHttpServerResponder::StatusCode>(response.status)
            ));
        }
    );

    // Listening only on the loopback addresses makes the API unreachable from other
    // computers. Both addresses are needed as `localhost` might resolve to either
    const std::vector<QHostAddress> addresses =
        acceptOnlyLoopbackConnection ?
        std::vector<QHostAddress>{
            QHostAddress(QHostAddress::LocalHost),
            QHostAddress(QHostAddress::LocalHostIPv6)
        } :
        std::vector<QHostAddress>{ QHostAddress(QHostAddress::Any) };

    for (const QHostAddress& address : addresses) {
        const std::string addr = address.toString().toStdString();

        // The HTTP server takes ownership of the TCP server when binding to it
        QTcpServer* server = new QTcpServer(this);
        if (!server->listen(address, static_cast<quint16>(port)) ||
            !_server.bind(server))
        {
            ::Log(
                "Error",
                std::format("Listening to REST API on {}:{} failed", addr, port)
            );
            delete server;
            continue;
        }

        ::Log(
            "Status",
            std::format("REST API listening on {}:{}", addr, server->serverPort())
        );
    }
}

RestConnectionHandler::Response RestConnectionHandler::handleRequest(
                                                                   const Request& request)
{
    Debug(std::format("Handling request for {}", request.path));

    if (_acceptOnlyLoopbackConnection && !request.isLoopback) {
        // This can't normally happen, as the server only listens on the loopback
        // addresses in this case
        return textResponse(
            Status::Forbidden,
            "Rejecting connection that does not come from this computer"
        );
    }

    // We only want to check if we actually want authorization. If so we only want to
    // proceed if we have authorization and if it is correct
    const bool wantsAuth = !_secret.empty();
    const bool authCorrect =
        request.authorization.has_value() &&
        hasCredentials(*request.authorization, _secret);
    if (wantsAuth && !authCorrect) {
        return textResponse(Status::Unauthorized, "Rejecting due to bad authorization");
    }

    if (request.method == Request::Method::Other) {
        return textResponse(Status::BadRequest, "Rejecting due to unknown HTTP method");
    }

    const std::map<std::string, std::string>& params = request.parameters;
    switch (parseEndpoint(request.path)) {
        case Endpoint::StartProgram:
        {
            const ProgramInfo pi = extractProgramInfo(params);
            if (std::optional<Response> error = validate(pi);  error.has_value()) {
                return *error;
            }
            Program::TemplateValues values = extractTemplateValues(params);
            for (const std::string& name : values | std::views::keys) {
                if (!pi.program->templates.contains(name)) {
                    return textResponse(
                        Status::BadRequest,
                        std::format("Template '{}' not found", name)
                    );
                }
            }
            return handleStartProgramMessage(
                *pi.cluster, *pi.program, *pi.configuration, std::move(values)
            );
        }
        case Endpoint::StopProgram:
        {
            const ProgramInfo pi = extractProgramInfo(params);
            if (std::optional<Response> error = validate(pi);  error.has_value()) {
                return *error;
            }
            return handleStopProgramMessage(*pi.cluster, *pi.program, *pi.configuration);
        }
        case Endpoint::StartCustomProgram:
            if (!_hasCustomProgramAPI) {
                return textResponse(Status::Forbidden, "No program found");
            }
            return handleStartCustomProgramMessage(params);
        case Endpoint::InfoProgram:
            return handleProgramInfoMessage();
        case Endpoint::InfoCluster:
            return handleClusterInfoMessage();
        case Endpoint::InfoNode:
            return handleNodeInfoMessage();
        case Endpoint::InfoApi:
            return handleApiInfoMessage();
        case Endpoint::Unknown:
            return textResponse(Status::NotFound, "No endpoint found");
    }
    throw std::logic_error("Unhandled case label");
}

std::vector<std::pair<QHostAddress, quint16>> RestConnectionHandler::listeners() const {
    std::vector<std::pair<QHostAddress, quint16>> res;
    for (const QTcpServer* server : _server.servers()) {
        res.emplace_back(server->serverAddress(), server->serverPort());
    }
    return res;
}

RestConnectionHandler::Response RestConnectionHandler::handleStartProgramMessage(
                                                    const Cluster& cluster,
                                                    const Program& program,
                                              const Program::Configuration& configuration,
                                                          Program::TemplateValues values)
{
    std::string message = std::format(
        "Received command to start {} ({}) on {}",
        program.name, configuration.name, cluster.name
    );
    for (const auto& [name, value] : values) {
        message += std::format(" with {} = '{}'", name, value);
    }
    Log(message);

    emit startProgram(cluster.id, program.id, configuration.id, std::move(values));
    return textResponse(Status::Ok, message);
}

RestConnectionHandler::Response RestConnectionHandler::handleStopProgramMessage(
                                                    const Cluster& cluster,
                                                    const Program& program,
                                              const Program::Configuration& configuration)
{
    std::string message = std::format(
        "Received command to stop {} ({}) on {}",
        program.name, configuration.name, cluster.name
    );
    Log(message);

    emit stopProgram(cluster.id, program.id, configuration.id);
    return textResponse(Status::Ok, message);
}

RestConnectionHandler::Response RestConnectionHandler::handleStartCustomProgramMessage(
                                                 std::map<std::string, std::string> params)
{
    constexpr const char* KeyCluster = "cluster";
    constexpr const char* KeyNode = "node";
    constexpr const char* KeyExecutable = "executable";
    constexpr const char* KeyWorkingDir = "workingDir";
    constexpr const char* KeyArguments = "arguments";

    const bool hasCluster = params.contains(KeyCluster);
    const bool hasNode = params.contains(KeyNode);
    const bool hasExecutable = params.contains(KeyExecutable);

    if (!(hasCluster || hasNode) || !hasExecutable) {
        return textResponse(Status::BadRequest, "Missing parameters");
    }
    if (hasCluster && hasNode) {
        return textResponse(
            Status::BadRequest,
            "The 'cluster' and 'node' parameters can't be used together"
        );
    }

    const std::string exec = params[KeyExecutable];
    const std::string workingDir = params.contains(KeyWorkingDir) ?
        params[KeyWorkingDir] : "";
    const std::string arguments = params.contains(KeyArguments) ?
        params[KeyArguments] : "";

    if (hasCluster) {
        const Cluster* c = data::findCluster(params[KeyCluster]);
        if (!c) {
            return textResponse(Status::BadRequest, "Could not find cluster");
        }

        std::string message = std::format(
            "Received command to start {} {} in {} on cluster {}",
            exec, arguments, workingDir, c->name
        );
        Log(message);

        for (const std::string& node : c->nodes) {
            const Node* n = data::findNode(node);
            assert(n);

            emit startCustomProgram(n->id, exec, workingDir, arguments);
        }
        return textResponse(Status::Ok, message);
    }
    else {
        const Node* n = data::findNode(params[KeyNode]);
        if (!n) {
            return textResponse(Status::BadRequest, "Could not find node");
        }

        std::string message = std::format(
            "Received command to start {} {} in {} on node {}",
            exec, arguments, workingDir, n->name
        );
        Log(message);

        emit startCustomProgram(n->id, exec, workingDir, arguments);
        return textResponse(Status::Ok, message);
    }
}

RestConnectionHandler::Response RestConnectionHandler::handleProgramInfoMessage() {
    Debug("Received command to send programs info message");

    std::vector<const Program*> programs = data::programs();
    nlohmann::json result = nlohmann::json::array();
    for (const Program* program : programs) {
        assert(program);
        nlohmann::json p;
        p["name"] = program->name;
        p["tags"] = program->tags;
        p["configurations"] = nlohmann::json::array();
        for (const Program::Configuration& conf : program->configurations) {
            p["configurations"].push_back(conf.name);
        }
        p["clusters"] = nlohmann::json::array();
        for (const Program::Cluster& cluster : program->clusters) {
            const Cluster* c = data::findCluster(cluster.name);
            p["clusters"].push_back(c->name);
        }
        if (!program->templates.empty()) {
            p["templates"] = nlohmann::json::object();
            for (const auto& [name, t] : program->templates) {
                p["templates"][name] = {
                    { "displayName", templateDisplayName(*program, name) },
                    { "default", t.defaultValue },
                    { "options", templateOptions(t) }
                };
            }
        }
        result.push_back(p);
    }

    return jsonResponse(result);
}

RestConnectionHandler::Response RestConnectionHandler::handleClusterInfoMessage() {
    Debug("Received command to send clusters info message");

    std::vector<const Cluster*> clusters = data::clusters();
    nlohmann::json result = nlohmann::json::array();
    for (const Cluster* cluster : clusters) {
        assert(cluster);
        if (cluster->isEnabled) {
            nlohmann::json c;
            c["name"] = cluster->name;
            c["nodes"] = nlohmann::json::array();
            bool allConnected = true;
            for (const std::string& nodeName : cluster->nodes) {
                const Node* node = data::findNode(nodeName);
                c["nodes"].push_back(nodeName);
                allConnected &= node->isConnected;
            }
            c["allConnected"] = allConnected;
            result.push_back(c);
        }
    }

    return jsonResponse(result);
}

RestConnectionHandler::Response RestConnectionHandler::handleNodeInfoMessage() {
    Debug("Received command to send nodes info message");

    std::vector<const Node*> nodes = data::nodes();
    nlohmann::json result = nlohmann::json::array();
    for (const Node* node : nodes) {
        assert(node);
        nlohmann::json n;
        n["name"] = node->name;
        n["isConnected"] = node->isConnected;
        result.push_back(n);
    }

    return jsonResponse(result);
}

RestConnectionHandler::Response RestConnectionHandler::handleApiInfoMessage() {
    Debug("Received command to send API info message");

    nlohmann::json result;
    result["endpoints"] = nlohmann::json::array();

    result["endpoints"].push_back({
        { "url", "/program/start" },
        { "description", "Starts already registered programs" },
        { "parameters", {
            { "program", "Name of the program to start" },
            { "configuration", "Which configuration of the program should be started" },
            { "cluster", "On which cluster should the program be started" },
            {
                "template.<name>",
                "Optional. The value for the program's template <name>. Templates "
                "without a value use their default value"
            }
        }}
    });

    result["endpoints"].push_back({
        { "url", "/program/stop" },
        { "description", "Stops already registered programs" },
        { "parameters", {
            { "program", "Name of the program to stop" },
            { "configuration", "Which configuration of the program should be stopped" },
            { "cluster", "On which cluster should the program be stopped" }
        }}
    });

    if (_hasCustomProgramAPI) {
        result["endpoints"].push_back({
            { "url", "/program/custom" },
            { "description", "Starts an arbitrary executable on a node or a cluster" },
            { "parameters", {
                {
                    "cluster",
                    "The name of the cluster on which to start the executable, this "
                    "parameter and the 'node' parameter are mutually exclusive and "
                    "cannot be used at the same time"
                },
                {
                    "node",
                    "The name of the node on which to start the executable, this "
                    "parameter and the 'cluster' parameter are mutually exclusive and "
                    "cannot be used at the same time"
                },
                { "executable", "The name of the executable to start" },
                { "workingDir", "The working directory where to start the executable" },
                {
                    "arguments",
                    "Additional commandline arguments to pass to the program"
                }
            }}
        });
    }

    result["endpoints"].push_back({
        { "url", "/program" },
        { "description", "Gets information about the available programs" }
    });

    result["endpoints"].push_back({
        { "url", "/cluster" },
        { "description", "Gets information about the available clusters" }
    });

    result["endpoints"].push_back({
        { "url", "/node" },
        { "description", "Gets information about the available nodes" }
    });

    return jsonResponse(result);
}

} // namespace ctroll
