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

#include "messageframer.h"

#include "logging.h"
#include <charconv>
#include <format>

namespace {
    void logError(std::string msg) {
        ::Log("MessageFramer", std::move(msg));
    }

    // Received data is only included in log messages up to this length, as it might be
    // very long
    constexpr size_t MaxLoggedLength = 200;

    std::string shortened(std::string_view text) {
        if (text.size() <= MaxLoggedLength) {
            return std::string(text);
        }
        return std::format(
            "{}... ({} bytes)", text.substr(0, MaxLoggedLength), text.size()
        );
    }
} // namespace

namespace common {

std::vector<nlohmann::json> MessageFramer::append(std::string_view bytes) {
    std::vector<nlohmann::json> res;
    if (_hasFailed) {
        return res;
    }

    _buffer.append(bytes);

    // The processed data is only removed from the buffer at the end, rather than after
    // every message, to not move the remaining data repeatedly
    size_t position = 0;
    while (true) {
        const std::string_view remaining = std::string_view(_buffer).substr(position);

        if (!_payloadSize.has_value()) {
            // We are at the beginning of a message and have to read its header first
            const size_t separator = remaining.find('#');
            const size_t headerSize =
                separator == std::string_view::npos ? remaining.size() : separator;
            if (headerSize > MaxHeaderSize) {
                logError(std::format(
                    "Message header starting with '{}' is too long",
                    remaining.substr(0, MaxHeaderSize + 1)
                ));
                _hasFailed = true;
                break;
            }
            if (separator == std::string_view::npos) {
                // The header has not been fully received yet
                break;
            }

            const std::string_view header = remaining.substr(0, separator);
            position += separator + 1;

            size_t payloadSize = 0;
            const char* end = header.data() + header.size();
            const auto [ptr, ec] = std::from_chars(header.data(), end, payloadSize);
            if (header.empty() || ec != std::errc() || ptr != end) {
                // The header is malformed, so we drop it and try to resynchronize on the
                // next header separator rather than discarding the remaining messages
                logError(std::format("Received invalid message header '{}'", header));
                continue;
            }

            if (payloadSize > MaxPayloadSize) {
                logError(std::format(
                    "Message of {} bytes exceeds the maximum size of {} bytes",
                    payloadSize, MaxPayloadSize
                ));
                _hasFailed = true;
                break;
            }

            _payloadSize = payloadSize;
            continue;
        }

        if (remaining.size() < *_payloadSize) {
            // The payload has not been fully received yet
            break;
        }

        const std::string_view json = remaining.substr(0, *_payloadSize);
        position += *_payloadSize;
        _payloadSize.reset();

        try {
            res.push_back(nlohmann::json::parse(json));
        }
        catch (const nlohmann::json::exception&) {
            // Only the offending message is dropped; the framing stays intact so any
            // following message can still be parsed
            logError(std::format("Error parsing message '{}'", shortened(json)));
        }
    }

    if (_hasFailed) {
        _buffer.clear();
        _payloadSize.reset();
    }
    else {
        _buffer.erase(0, position);
    }
    return res;
}

bool MessageFramer::hasFailed() const {
    return _hasFailed;
}

void MessageFramer::reset() {
    _buffer.clear();
    _payloadSize.reset();
    _hasFailed = false;
}

} // namespace common
