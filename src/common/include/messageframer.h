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

#ifndef __COMMON__MESSAGEFRAMER_H__
#define __COMMON__MESSAGEFRAMER_H__

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace common {

/**
 * Extracts JSON messages from a stream of bytes. Every message is sent as `<size>#<json>`,
 * where `<size>` is the length of the JSON text in bytes, written as a decimal number. A
 * message can be split across any number of reads and one read can contain any number of
 * messages.
 *
 * A malformed header or JSON text only causes the affected message to be dropped.
 * Exceeding one of the size limits, however, means that the stream is broken or
 * malicious, as resynchronizing would require buffering an arbitrary amount of data. In
 * that case the framer stops processing data and the connection should be closed.
 */
class MessageFramer {
public:
    /// The maximum size of the JSON text of a single message in bytes
    static constexpr size_t MaxPayloadSize = 16 * 1024 * 1024;

    /// The maximum length of the header in front of the `#`. It is longer than the
    /// MaxPayloadSize needs, so that a few leading zeros don't break the stream
    static constexpr size_t MaxHeaderSize = 10;

    /**
     * Adds the \p bytes to the stream and returns all messages that are complete now. If
     * a size limit is exceeded, the messages before that point are still returned and
     * hasFailed returns `true` afterwards.
     */
    std::vector<nlohmann::json> append(std::string_view bytes);

    /**
     * Returns whether a size limit was exceeded. All data that is appended afterwards is
     * ignored, until the framer is reset.
     */
    bool hasFailed() const;

    /**
     * Discards all data that has been received so far, for example when a new connection
     * is made.
     */
    void reset();

private:
    std::string _buffer;

    /// The size of the payload of the current message, once its header was read
    std::optional<size_t> _payloadSize;

    bool _hasFailed = false;
};

} // namespace common

#endif // __COMMON__MESSAGEFRAMER_H__
