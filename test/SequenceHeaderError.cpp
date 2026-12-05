// Copyright 2026 Proyectos y Sistemas de Mantenimiento SL (eProsima).
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <gtest/gtest.h>
#include <ucdr/microcdr.h>

#include <chrono>

// Sequence and string decoding must stop as soon as the sequence header has failed, either because
// the length on the wire is larger than the capacity or because the length itself cannot be read.

namespace {

const ucdrEndianness OPPOSITE_ENDIANNESS =
        (UCDR_LITTLE_ENDIANNESS == UCDR_MACHINE_ENDIANNESS) ? UCDR_BIG_ENDIANNESS : UCDR_LITTLE_ENDIANNESS;

// Once the header is in error, the time to return must not depend on the length on the wire, so
// it stays well under this bound. Before the fix, a length of 0xFFFFFFFF in the opposite
// endianness took tens of seconds.
const long long MAX_DECODE_TIME_MS = 1000;

long long elapsed_ms(
        std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

} // namespace

// Only a sequence header with a length of 0xFFFFFFFF (the same bytes in either endianness) and no
// elements after it, in the endianness opposite to the machine's. The capacity is 1.
TEST(SequenceHeaderError, OversizedLength)
{
    uint8_t wire[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    uint32_t output[1] = {0x7A7A7A7A};
    uint32_t length = 0;

    ucdrBuffer ub;
    ucdr_init_buffer_origin_offset_endian(&ub, wire, sizeof(wire), 0, 0, OPPOSITE_ENDIANNESS);

    auto start = std::chrono::steady_clock::now();
    EXPECT_FALSE(ucdr_deserialize_sequence_uint32_t(&ub, output, 1, &length));
    long long elapsed = elapsed_ms(start);

    EXPECT_TRUE(ucdr_buffer_has_error(&ub));
    EXPECT_LT(elapsed, MAX_DECODE_TIME_MS);
    EXPECT_EQ(0x7A7A7A7Au, output[0]);
}

// Same input, through the function that takes the endianness as a parameter.
TEST(SequenceHeaderError, OversizedLengthExplicitEndianness)
{
    uint8_t wire[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    uint32_t output[1] = {0x7A7A7A7A};
    uint32_t length = 0;

    ucdrBuffer ub;
    ucdr_init_buffer(&ub, wire, sizeof(wire));

    auto start = std::chrono::steady_clock::now();
    EXPECT_FALSE(ucdr_deserialize_endian_sequence_uint32_t(&ub, OPPOSITE_ENDIANNESS, output, 1, &length));
    long long elapsed = elapsed_ms(start);

    EXPECT_TRUE(ucdr_buffer_has_error(&ub));
    EXPECT_LT(elapsed, MAX_DECODE_TIME_MS);
    EXPECT_EQ(0x7A7A7A7Au, output[0]);
}

// Only 2 bytes are left, so the 4-byte length cannot be read. The caller's length is 0, which used
// to make the decoder return true even with the buffer error set.
TEST(SequenceHeaderError, TruncatedLength)
{
    uint8_t wire[2] = {0, 0};
    uint32_t output[4] = {0};
    uint32_t length = 0;

    ucdrBuffer ub;
    ucdr_init_buffer(&ub, wire, sizeof(wire));

    EXPECT_FALSE(ucdr_deserialize_sequence_uint32_t(&ub, output, 4, &length));
    EXPECT_TRUE(ucdr_buffer_has_error(&ub));
}

// The same truncated length when decoding a string. The string decoder used to pass an
// uninitialised length, so the result depended on leftover stack contents. Valgrind or
// MemorySanitizer report that read even when the result happens to be right.
TEST(SequenceHeaderError, TruncatedStringLength)
{
    uint8_t wire[2] = {0, 0};
    char output[8] = {0};

    ucdrBuffer ub;
    ucdr_init_buffer(&ub, wire, sizeof(wire));

    EXPECT_FALSE(ucdr_deserialize_string(&ub, output, sizeof(output)));
    EXPECT_TRUE(ucdr_buffer_has_error(&ub));
}
