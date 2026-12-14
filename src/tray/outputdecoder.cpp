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

#include "outputdecoder.h"

#include <algorithm>
#include <cassert>
#include <utility>

namespace {
    // Returns the position at which the last character of the UTF-8 encoded `data`
    // starts if that character is not complete yet. If the data ends with a complete
    // character, or with bytes that can't be part of a valid character, the size of the
    // data is returned
    qsizetype incompleteCharacterStart(QByteArrayView data) {
        // A character is at most four bytes long, so only the last three bytes can belong
        // to a character that is not complete yet
        const qsizetype first = std::max<qsizetype>(0, data.size() - 3);
        for (qsizetype i = data.size() - 1; i >= first; i--) {
            const unsigned char c = static_cast<unsigned char>(data[i]);
            if ((c & 0xC0) == 0x80) {
                // A continuation byte (10xxxxxx), so the character starts earlier
                continue;
            }

            // This is the first byte of a character, which encodes its length
            qsizetype length = 1;
            if ((c & 0xE0) == 0xC0) {
                length = 2;
            }
            else if ((c & 0xF0) == 0xE0) {
                length = 3;
            }
            else if ((c & 0xF8) == 0xF0) {
                length = 4;
            }
            return (i + length > data.size()) ? i : data.size();
        }
        return data.size();
    }
} // namespace

namespace tray {

std::string OutputDecoder::decode(QByteArrayView bytes) {
    QByteArray data = std::exchange(_incomplete, QByteArray());
    data.append(bytes);

    const qsizetype split = incompleteCharacterStart(data);
    _incomplete = data.sliced(split);
    data.truncate(split);

    const QString text = _decoder.decode(data);
    return text.toStdString();
}

std::vector<std::string> splitUtf8(std::string_view text, size_t maxSize) {
    assert(maxSize >= 4);

    std::vector<std::string> res;
    while (text.size() > maxSize) {
        // If the piece would end in the middle of a character, it ends before that
        // character instead. The bytes that continue a character are 10xxxxxx
        size_t end = maxSize;
        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
            end--;
        }
        if (end == 0) {
            // This only happens if the text is not valid UTF-8
            end = maxSize;
        }

        res.emplace_back(text.substr(0, end));
        text.remove_prefix(end);
    }

    if (!text.empty()) {
        res.emplace_back(text);
    }
    return res;
}

} // namespace tray
