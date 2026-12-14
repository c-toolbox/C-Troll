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

#ifndef __TRAY__OUTPUTDECODER_H__
#define __TRAY__OUTPUTDECODER_H__

#include <QByteArrayView>
#include <QStringDecoder>
#include <string>
#include <string_view>
#include <vector>

namespace tray {

/**
 * Converts the output of a process into UTF-8 text that can always be sent in a JSON
 * message. The output is expected to be UTF-8 encoded and every byte that is not valid
 * UTF-8 is replaced with the replacement character U+FFFD. The bytes of a character that
 * is split between two reads are kept until the rest of the character arrives, so every
 * stream of a process needs its own decoder.
 */
class OutputDecoder {
public:
    std::string decode(QByteArrayView bytes);

private:
    // The bytes at the end of the previous read that might be the beginning of a
    // character whose remaining bytes have not arrived yet
    QByteArray _incomplete;

    // Qt's decoder can keep an incomplete character between calls by itself, but if the
    // character turns out to be invalid, it also drops the character that follows. So
    // the incomplete bytes are kept in `_incomplete` instead and the decoder only ever
    // gets complete characters
    QStringDecoder _decoder =
        QStringDecoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
};

/**
 * Splits the UTF-8 encoded \p text into pieces that are at most \p maxSize bytes long,
 * without splitting any character.
 *
 * \pre \p maxSize must be at least 4, the maximum length of a UTF-8 character
 */
std::vector<std::string> splitUtf8(std::string_view text, size_t maxSize);

} // namespace tray

#endif // __TRAY__OUTPUTDECODER_H__
