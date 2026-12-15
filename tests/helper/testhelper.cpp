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

// This program is used by the unit tests as a process with a predictable behavior. Every
// commandline argument is one command and the commands are executed in order:
//   out:<hex>     Writes the bytes given as hexadecimal digits to the standard output
//   err:<hex>     Writes the bytes given as hexadecimal digits to the standard error
//   sleep:<ms>    Waits for the given number of milliseconds
//   exit:<code>   Exits immediately with the given exit code. The code can be given in
//                 decimal or, with a 0x prefix, in hexadecimal notation, so that codes
//                 that Windows uses for crashes, such as 0xC0000005, can be used
//   spawn:<cmd>   Starts another instance of this program with the single command
//                 <cmd>, such as spawn:sleep:1000, without waiting for it, and writes the
//                 process id of the new instance and a newline to the standard output
// If no exit command is given, the program exits with code 0 after the last command

#include <Windows.h>
#include <chrono>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

namespace {
    std::string fromHex(std::string_view hex) {
        if (hex.size() % 2 != 0) {
            throw std::invalid_argument(std::string(hex));
        }

        std::string res;
        for (size_t i = 0; i < hex.size(); i += 2) {
            const std::string byte = std::string(hex.substr(i, 2));
            res.push_back(static_cast<char>(std::stoi(byte, nullptr, 16)));
        }
        return res;
    }

    void write(FILE* stream, std::string_view hex) {
        const std::string bytes = fromHex(hex);
        std::fwrite(bytes.data(), 1, bytes.size(), stream);
        std::fflush(stream);
    }

    void spawn(const std::string& command) {
        std::wstring path = std::wstring(MAX_PATH, L'\0');
        const DWORD length =
            GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        path.resize(length);

        std::wstring cmdline = L"\"" + path + L"\" " +
                               std::wstring(command.begin(), command.end());
        STARTUPINFOW startupInfo = { .cb = sizeof(STARTUPINFOW) };
        PROCESS_INFORMATION processInfo = {};
        const BOOL success = CreateProcessW(
            path.c_str(),
            cmdline.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_NO_WINDOW,
            nullptr,
            nullptr,
            &startupInfo,
            &processInfo
        );
        if (!success) {
            throw std::runtime_error("Could not spawn process");
        }
        CloseHandle(processInfo.hThread);
        CloseHandle(processInfo.hProcess);

        std::printf("%lu\n", processInfo.dwProcessId);
        std::fflush(stdout);
    }
} // namespace

int main(int argc, char** argv) {
    // Prevent the C runtime from converting \n into \r\n, so that the tests receive
    // exactly the bytes that they requested
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);

    try {
        for (int i = 1; i < argc; i++) {
            const std::string_view arg = argv[i];
            const size_t colon = arg.find(':');
            if (colon == std::string_view::npos) {
                throw std::invalid_argument(std::string(arg));
            }
            const std::string_view command = arg.substr(0, colon);
            const std::string value = std::string(arg.substr(colon + 1));

            if (command == "out") {
                write(stdout, value);
            }
            else if (command == "err") {
                write(stderr, value);
            }
            else if (command == "sleep") {
                std::this_thread::sleep_for(std::chrono::milliseconds(std::stoi(value)));
            }
            else if (command == "spawn") {
                spawn(value);
            }
            else if (command == "exit") {
                ExitProcess(static_cast<UINT>(std::stoul(value, nullptr, 0)));
            }
            else {
                throw std::invalid_argument(std::string(arg));
            }
        }
    }
    catch (const std::exception& e) {
        std::cerr << "TestHelper: invalid argument " << e.what() << '\n';
        return 2;
    }

    return 0;
}
