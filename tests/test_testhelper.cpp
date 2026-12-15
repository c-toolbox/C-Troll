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

#include <QProcess>

// These tests check that the helper program, which other tests use as a process with a
// predictable behavior, works as expected

namespace {
    constexpr int Timeout = 10000;

    void runHelper(QProcess& process, const QStringList& arguments) {
        process.start(QString::fromUtf8(TEST_HELPER), arguments);
        REQUIRE(process.waitForFinished(Timeout));
    }
} // namespace

TEST_CASE("TestHelper: Normal exit", "[TestHelper]") {
    QProcess process;
    runHelper(process, {});
    CHECK(process.exitStatus() == QProcess::NormalExit);
    CHECK(process.exitCode() == 0);
}

TEST_CASE("TestHelper: Exit code", "[TestHelper]") {
    QProcess process;
    runHelper(process, { "exit:3" });
    CHECK(process.exitStatus() == QProcess::NormalExit);
    CHECK(process.exitCode() == 3);
}

TEST_CASE("TestHelper: Crash exit", "[TestHelper]") {
    // 0xC0000005 is the code of an access violation, which Qt reports as a crash
    QProcess process;
    runHelper(process, { "exit:0xC0000005" });
    CHECK(process.exitStatus() == QProcess::CrashExit);
}

TEST_CASE("TestHelper: Output", "[TestHelper]") {
    QProcess process;
    runHelper(process, { "out:c3", "sleep:50", "out:a40a", "err:41" });
    CHECK(process.exitStatus() == QProcess::NormalExit);
    CHECK(process.readAllStandardOutput() == QByteArray("\xc3\xa4\n"));
    CHECK(process.readAllStandardError() == QByteArray("A"));
}

TEST_CASE("TestHelper: Spawn", "[TestHelper]") {
    QProcess process;
    runHelper(process, { "spawn:exit:0" });
    CHECK(process.exitCode() == 0);

    const QByteArray output = process.readAllStandardOutput();
    CHECK(output.endsWith('\n'));
    CHECK(output.trimmed().toULong() > 0);
}

TEST_CASE("TestHelper: Invalid argument", "[TestHelper]") {
    QProcess process;
    runHelper(process, { "unknown:1" });
    CHECK(process.exitCode() == 2);
}
