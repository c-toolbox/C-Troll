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

#include "ctroll/database.h"
#include "ctroll/restconnectionhandler.h"
#include "eventloop.h"
#include <QTcpSocket>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <chrono>
#include <future>
#include <map>
#include <string>
#include <vector>

using namespace std::chrono_literals;
using test::processEventsFor;
using test::waitUntil;
using ctroll::RestConnectionHandler;
using Method = RestConnectionHandler::Request::Method;
using Request = RestConnectionHandler::Request;
using Response = RestConnectionHandler::Response;
using Status = RestConnectionHandler::Response::Status;
namespace data = ctroll::data;

namespace {
    // The handlers in these tests listen on a port chosen by the operating system
    constexpr int AnyPort = 0;

    void loadExampleData() {
        REQUIRE(data::loadData(
            EXAMPLE_DIR "/applications",
            EXAMPLE_DIR "/clusters",
            EXAMPLE_DIR "/nodes"
        ));
    }

    Request request(Method method, std::string path,
                    std::map<std::string, std::string> parameters = {})
    {
        return {
            .method = method,
            .path = std::move(path),
            .parameters = std::move(parameters)
        };
    }

    std::map<std::string, std::string> calcOn(std::string cluster) {
        return {
            { "program", "Calc" },
            { "configuration", "Default" },
            { "cluster", std::move(cluster) }
        };
    }

    // Records the signals that the handler emits
    struct Recorder {
        struct ProgramCommand {
            Cluster::ID cluster;
            Program::ID program;
            Program::Configuration::ID configuration;
            Program::TemplateValues templateValues;
        };

        struct CustomCommand {
            Node::ID node;
            std::string executable;
            std::string workingDir;
            std::string arguments;
        };

        explicit Recorder(RestConnectionHandler& handler) {
            QObject::connect(
                &handler, &RestConnectionHandler::startProgram,
                [this](Cluster::ID c, Program::ID p, Program::Configuration::ID conf,
                       Program::TemplateValues values)
                {
                    started.push_back({ c, p, conf, std::move(values) });
                }
            );
            QObject::connect(
                &handler, &RestConnectionHandler::stopProgram,
                [this](Cluster::ID c, Program::ID p, Program::Configuration::ID conf) {
                    stopped.push_back({ c, p, conf });
                }
            );
            QObject::connect(
                &handler, &RestConnectionHandler::startCustomProgram,
                [this](Node::ID n, std::string exe, std::string dir, std::string args) {
                    custom.push_back({ n, exe, dir, args });
                }
            );
        }

        std::vector<ProgramCommand> started;
        std::vector<ProgramCommand> stopped;
        std::vector<CustomCommand> custom;
    };

    // Returns the port on which the handler listens on the IPv4 loopback address
    quint16 ipv4Port(const RestConnectionHandler& handler) {
        quint16 res = 0;
        for (const auto& [address, port] : handler.listeners()) {
            if (address == QHostAddress(QHostAddress::LocalHost) ||
                address == QHostAddress(QHostAddress::Any))
            {
                res = port;
            }
        }
        REQUIRE(res != 0);
        return res;
    }

    struct HttpResponse {
        int status = 0;
        QByteArray body;
    };

    // Sends the raw HTTP request in the provided pieces, with a pause after each of
    // them, and returns the response
    HttpResponse sendInPieces(quint16 port, const std::vector<QByteArray>& pieces) {
        QTcpSocket socket;
        socket.connectToHost(QHostAddress(QHostAddress::LocalHost), port);
        REQUIRE(waitUntil([&]() {
            return socket.state() == QTcpSocket::ConnectedState;
        }));

        for (const QByteArray& piece : pieces) {
            socket.write(piece);
            socket.flush();
            processEventsFor(100ms);
        }

        QByteArray data;
        HttpResponse res;
        const bool complete = waitUntil([&]() {
            data += socket.readAll();
            const qsizetype headerEnd = data.indexOf("\r\n\r\n");
            if (headerEnd == -1) {
                return false;
            }

            qsizetype contentLength = 0;
            for (const QByteArray& line : data.left(headerEnd).split('\n')) {
                const QByteArray l = line.trimmed().toLower();
                if (l.startsWith("content-length:")) {
                    contentLength = l.mid(15).trimmed().toLongLong();
                }
            }
            if (data.size() < headerEnd + 4 + contentLength) {
                return false;
            }

            res.status = data.split(' ').value(1).toInt();
            res.body = data.mid(headerEnd + 4, contentLength);
            return true;
        });
        REQUIRE(complete);
        return res;
    }

    // Sends a POST request with the same HTTP client that the Starter uses. The client
    // blocks, so it runs on a separate thread while this thread handles the request
    httplib::Result postLikeStarter(quint16 port, std::string path,
                                    httplib::Params params, bool authenticate = false)
    {
        std::future<httplib::Result> result = std::async(
            std::launch::async,
            [port, path, params, authenticate]() {
                httplib::Client client = httplib::Client("127.0.0.1", port);
                client.set_keep_alive(false);
                client.set_read_timeout(std::chrono::seconds(5));
                if (authenticate) {
                    client.set_basic_auth("user", "password");
                }
                return client.Post(path, params);
            }
        );
        REQUIRE(waitUntil([&]() { return result.wait_for(0s) == std::future_status::ready; }));
        return result.get();
    }
} // namespace

TEST_CASE("REST: Start program", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);
    Recorder rec = Recorder(handler);

    const Response res = handler.handleRequest(
        request(Method::Get, "/program/start", calcOn("Local"))
    );
    CHECK(res.status == Status::Ok);
    CHECK(res.body == "Received command to start Calc (Default) on Local");

    const Program* program = data::findProgram("Calc");
    REQUIRE(program);
    REQUIRE(rec.started.size() == 1);
    CHECK(rec.started[0].cluster == data::findCluster("Local")->id);
    CHECK(rec.started[0].program == program->id);
    CHECK(
        rec.started[0].configuration ==
        data::findConfigurationForProgram(*program, "Default")->id
    );
    CHECK(rec.started[0].templateValues.empty());
    CHECK(rec.stopped.empty());
}

TEST_CASE("REST: Start program with template values", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);
    Recorder rec = Recorder(handler);

    std::map<std::string, std::string> params = {
        { "program", "OpenSpace" },
        { "configuration", "Default" },
        { "cluster", "Local" }
    };

    SECTION("Known template") {
        params["template.profile"] = "missions/mars";
        const Response res = handler.handleRequest(
            request(Method::Get, "/program/start", params)
        );
        CHECK(res.status == Status::Ok);
        CHECK(
            res.body ==
            "Received command to start OpenSpace (Default) on Local with profile = "
            "'missions/mars'"
        );
        REQUIRE(rec.started.size() == 1);
        CHECK(
            rec.started[0].templateValues ==
            Program::TemplateValues{ { "profile", "missions/mars" } }
        );
    }

    SECTION("Unknown template") {
        params["template.unknown"] = "x";
        const Response res = handler.handleRequest(
            request(Method::Get, "/program/start", params)
        );
        CHECK(res.status == Status::BadRequest);
        CHECK(res.body == "Template 'unknown' not found");
        CHECK(rec.started.empty());
    }

    SECTION("Without values") {
        const Response res = handler.handleRequest(
            request(Method::Get, "/program/start", params)
        );
        CHECK(res.status == Status::Ok);
        REQUIRE(rec.started.size() == 1);
        CHECK(rec.started[0].templateValues.empty());
    }
}

TEST_CASE("REST: Stop program", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);
    Recorder rec = Recorder(handler);

    const Response res = handler.handleRequest(
        request(Method::Post, "/program/stop", calcOn("Local"))
    );
    CHECK(res.status == Status::Ok);
    CHECK(res.body == "Received command to stop Calc (Default) on Local");
    CHECK(rec.stopped.size() == 1);
    CHECK(rec.started.empty());
}

TEST_CASE("REST: Invalid program parameters", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);
    Recorder rec = Recorder(handler);

    const Response missing = handler.handleRequest(request(Method::Get, "/program/start"));
    CHECK(missing.status == Status::BadRequest);
    CHECK(missing.body == "Cluster not found");

    std::map<std::string, std::string> params = calcOn("Local");
    params["program"] = "Unknown";
    const Response program = handler.handleRequest(
        request(Method::Get, "/program/start", params)
    );
    CHECK(program.status == Status::BadRequest);
    CHECK(program.body == "Program not found");

    params = calcOn("Local");
    params["configuration"] = "Unknown";
    const Response configuration = handler.handleRequest(
        request(Method::Get, "/program/stop", params)
    );
    CHECK(configuration.status == Status::BadRequest);
    CHECK(configuration.body == "Configuration not found");

    CHECK(rec.started.empty());
    CHECK(rec.stopped.empty());
}

TEST_CASE("REST: Endpoints and methods", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);

    const Response unknown = handler.handleRequest(request(Method::Get, "/unknown"));
    CHECK(unknown.status == Status::NotFound);
    CHECK(unknown.body == "No endpoint found");

    // A trailing slash is allowed
    const Response slash = handler.handleRequest(request(Method::Get, "/api/"));
    CHECK(slash.status == Status::Ok);

    const Response method = handler.handleRequest(request(Method::Other, "/api"));
    CHECK(method.status == Status::BadRequest);
    CHECK(method.body == "Rejecting due to unknown HTTP method");
}

TEST_CASE("REST: Authentication", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(
        nullptr,
        AnyPort,
        true,
        "user",
        "password"
    );

    Request req = request(Method::Get, "/api");
    CHECK(handler.handleRequest(req).status == Status::Unauthorized);

    // "user:wrong" and "user:password" in Base64
    req.authorization = "Basic dXNlcjp3cm9uZw==";
    CHECK(handler.handleRequest(req).status == Status::Unauthorized);

    req.authorization = "Bearer dXNlcjpwYXNzd29yZA==";
    CHECK(handler.handleRequest(req).status == Status::Unauthorized);

    req.authorization = "Basic dXNlcjpwYXNzd29yZA==";
    CHECK(handler.handleRequest(req).status == Status::Ok);

    // The name of the scheme is not case-sensitive
    req.authorization = "basic  dXNlcjpwYXNzd29yZA==";
    CHECK(handler.handleRequest(req).status == Status::Ok);
}

TEST_CASE("REST: Custom programs", "[REST]") {
    loadExampleData();

    SECTION("Disabled") {
        RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);
        Recorder rec = Recorder(handler);
        const Response res = handler.handleRequest(request(
            Method::Get,
            "/program/custom",
            { { "node", "Local" }, { "executable", "app.exe" } }
        ));
        CHECK(res.status == Status::Forbidden);
        CHECK(rec.custom.empty());
    }

    SECTION("Enabled") {
        RestConnectionHandler handler = RestConnectionHandler(
            nullptr,
            AnyPort,
            true,
            "",
            "",
            true
        );
        Recorder rec = Recorder(handler);

        const Response node = handler.handleRequest(request(
            Method::Get,
            "/program/custom",
            {
                { "node", "Local" },
                { "executable", "app.exe" },
                { "workingDir", "C:/dir" },
                { "arguments", "-a b" }
            }
        ));
        CHECK(node.status == Status::Ok);
        REQUIRE(rec.custom.size() == 1);
        CHECK(rec.custom[0].node == data::findNode("Local")->id);
        CHECK(rec.custom[0].executable == "app.exe");
        CHECK(rec.custom[0].workingDir == "C:/dir");
        CHECK(rec.custom[0].arguments == "-a b");

        // A cluster starts the executable on each of its nodes
        const Response cluster = handler.handleRequest(request(
            Method::Get,
            "/program/custom",
            { { "cluster", "Local" }, { "executable", "app.exe" } }
        ));
        CHECK(cluster.status == Status::Ok);
        CHECK(rec.custom.size() == 1 + data::findCluster("Local")->nodes.size());

        const Response missing = handler.handleRequest(
            request(Method::Get, "/program/custom", { { "node", "Local" } })
        );
        CHECK(missing.status == Status::BadRequest);
        CHECK(missing.body == "Missing parameters");

        // A cluster and a node can't be provided at the same time
        const size_t nCustom = rec.custom.size();
        const Response both = handler.handleRequest(request(
            Method::Get,
            "/program/custom",
            { { "cluster", "Local" }, { "node", "Local" }, { "executable", "app.exe" } }
        ));
        CHECK(both.status == Status::BadRequest);
        CHECK(rec.custom.size() == nCustom);

        const Response unknown = handler.handleRequest(request(
            Method::Get,
            "/program/custom",
            { { "node", "Unknown" }, { "executable", "app.exe" } }
        ));
        CHECK(unknown.status == Status::BadRequest);
        CHECK(unknown.body == "Could not find node");
    }
}

TEST_CASE("REST: Information endpoints", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);

    const Response programs = handler.handleRequest(request(Method::Get, "/program"));
    CHECK(programs.status == Status::Ok);
    CHECK(programs.contentType == "application/json");
    const nlohmann::json p = nlohmann::json::parse(programs.body);
    REQUIRE(p.is_array());
    CHECK(std::ranges::any_of(p, [](const nlohmann::json& e) { return e["name"] == "Calc"; }));

    // Only programs with templates list them
    for (const nlohmann::json& e : p) {
        const Program* program = data::findProgram(e["name"].get<std::string>());
        REQUIRE(program);
        CHECK(e.contains("templates") == !program->templates.empty());
        if (e["name"] == "OpenSpace") {
            REQUIRE(e.contains("templates"));
            CHECK(e["templates"]["profile"]["default"] == "default");
            CHECK(e["templates"]["profile"]["options"].is_array());
        }
    }

    const nlohmann::json clusters =
        nlohmann::json::parse(handler.handleRequest(request(Method::Get, "/cluster")).body);
    REQUIRE(clusters.is_array());
    CHECK(
        std::ranges::any_of(clusters, [](const nlohmann::json& e) {
            return e["name"] == "Local";
        })
    );

    const nlohmann::json nodes =
        nlohmann::json::parse(handler.handleRequest(request(Method::Get, "/node")).body);
    REQUIRE(nodes.is_array());
    CHECK(nodes.size() == data::nodes().size());

    // The custom program endpoint is only listed if it is enabled
    const nlohmann::json api =
        nlohmann::json::parse(handler.handleRequest(request(Method::Get, "/api")).body);
    CHECK(api["endpoints"].size() == 5);

    RestConnectionHandler custom(nullptr, AnyPort, true, "", "", true);
    const nlohmann::json customApi =
        nlohmann::json::parse(custom.handleRequest(request(Method::Get, "/api")).body);
    CHECK(customApi["endpoints"].size() == 6);
}

TEST_CASE("REST: Template options of the Notepad example", "[REST]") {
    // The Notepad example offers the files that come with every Windows installation
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);

    const nlohmann::json programs =
        nlohmann::json::parse(handler.handleRequest(request(Method::Get, "/program")).body);
    const auto it = std::ranges::find_if(
        programs,
        [](const nlohmann::json& e) { return e["name"] == "Notepad"; }
    );
    REQUIRE(it != programs.end());
    const nlohmann::json& file = (*it)["templates"]["file"];
    CHECK(file["default"] == "hosts");
    CHECK(file["displayName"] == "File to open");
    const std::vector<std::string> options = file["options"];
    CHECK(std::ranges::find(options, "hosts") != options.end());
    CHECK(std::ranges::find(options, "services") != options.end());
}

TEST_CASE("REST: Requests from other computers", "[REST]") {
    loadExampleData();
    Request req = request(Method::Get, "/api");
    req.isLoopback = false;

    RestConnectionHandler loopbackOnly = RestConnectionHandler(nullptr, AnyPort, true);
    CHECK(loopbackOnly.handleRequest(req).status == Status::Forbidden);

    RestConnectionHandler everyone = RestConnectionHandler(nullptr, AnyPort, false);
    CHECK(everyone.handleRequest(req).status == Status::Ok);
}

TEST_CASE("REST: Listening addresses", "[REST]") {
    RestConnectionHandler loopbackOnly = RestConnectionHandler(nullptr, AnyPort, true);
    const std::vector<std::pair<QHostAddress, quint16>> loopback =
        loopbackOnly.listeners();
    REQUIRE_FALSE(loopback.empty());
    for (const auto& [address, port] : loopback) {
        CHECK(address.isLoopback());
        CHECK(port != 0);
    }

    RestConnectionHandler everyone(nullptr, AnyPort, false);
    const std::vector<std::pair<QHostAddress, quint16>> any = everyone.listeners();
    REQUIRE(any.size() == 1);
    CHECK(any[0].first == QHostAddress(QHostAddress::Any));
}

TEST_CASE("REST: Request split across several packets", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);

    const HttpResponse res = sendInPieces(
        ipv4Port(handler),
        { "GET /a", "pi HTTP/1.1\r\nHost: localhost\r\n", "\r\n" }
    );
    CHECK(res.status == 200);
    const nlohmann::json api = nlohmann::json::parse(res.body.toStdString());
    CHECK(api.contains("endpoints"));
}

TEST_CASE("REST: Form-encoded POST request", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(nullptr, AnyPort);
    Recorder rec = Recorder(handler);

    // The '+' in the name of the cluster is percent-encoded, and the body arrives
    // separately from the header
    const QByteArray body = "program=Calc&configuration=Default&cluster=Local%2BOffice";
    const HttpResponse res = sendInPieces(
        ipv4Port(handler),
        {
            "POST /program/start HTTP/1.1\r\nHost: localhost\r\n"
            "Content-Type: application/x-www-form-urlencoded\r\n"
            "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n",
            body
        }
    );
    CHECK(res.status == 200);
    CHECK(res.body == "Received command to start Calc (Default) on Local+Office");
    REQUIRE(rec.started.size() == 1);
    CHECK(rec.started[0].cluster == data::findCluster("Local+Office")->id);
}

TEST_CASE("REST: Requests from the Starter's HTTP client", "[REST]") {
    loadExampleData();
    RestConnectionHandler handler = RestConnectionHandler(
        nullptr,
        AnyPort,
        true,
        "user",
        "password",
        true
    );
    Recorder rec = Recorder(handler);
    const quint16 port = ipv4Port(handler);

    // Without credentials
    const httplib::Result unauthorized = postLikeStarter(port, "/program/start", {});
    REQUIRE(unauthorized);
    CHECK(unauthorized->status == 401);

    // The client encodes a '+' as %2B and a space as '+'. The custom program endpoint is
    // used as it passes the arguments through unchanged
    const httplib::Result res = postLikeStarter(
        port,
        "/program/custom",
        {
            { "node", "Local" },
            { "executable", "C:/Program Files/app.exe" },
            { "arguments", "--name a+b c&d=e" }
        },
        true
    );
    REQUIRE(res);
    CHECK(res->status == 200);
    REQUIRE(rec.custom.size() == 1);
    CHECK(rec.custom[0].executable == "C:/Program Files/app.exe");
    CHECK(rec.custom[0].arguments == "--name a+b c&d=e");
}
