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

#include <algorithm>
#include <array>
#include <cstring>
#include <initializer_list>

// Values of 2, 4 and 8 bytes split across two fragments, at every possible split point,
// in both endiannesses. Each fragment lives in a larger storage area filled with a guard
// pattern, so bytes written past the end of a fragment, or bytes read from past its end,
// show up as wrong wire bytes or wrong values instead of as memory errors.
class EndiannessFragmentation : public ::testing::Test
{
protected:

    static constexpr size_t FRAGMENT_SIZE = 32;
    static constexpr size_t STORAGE_SIZE = FRAGMENT_SIZE + 8;
    static constexpr uint8_t GUARD = 0xA5;

    void reset_storage()
    {
        std::memset(first_fragment, GUARD, STORAGE_SIZE);
        std::memset(second_fragment, GUARD, STORAGE_SIZE);
    }

    // The first fragment holds `first_size` bytes; the callback then moves the buffer to the
    // second fragment, the same way the XRCE Client streams do.
    void init_fragmented_buffer(
            ucdrBuffer* ub,
            size_t first_size)
    {
        ucdr_init_buffer(ub, first_fragment, first_size);
        ucdr_set_on_full_buffer_callback(ub, on_full_buffer, this);
    }

    static bool on_full_buffer(
            ucdrBuffer* ub,
            void* args)
    {
        EndiannessFragmentation* self = static_cast<EndiannessFragmentation*>(args);
        ucdr_init_buffer_origin(ub, self->second_fragment, FRAGMENT_SIZE, ub->offset);
        return false;
    }

    template<typename T>
    static std::array<uint8_t, sizeof(T)> wire_bytes(
            T value,
            ucdrEndianness endianness)
    {
        std::array<uint8_t, sizeof(T)> bytes;
        std::memcpy(bytes.data(), &value, sizeof(T));
        if (UCDR_MACHINE_ENDIANNESS != endianness)
        {
            std::reverse(bytes.begin(), bytes.end());
        }
        return bytes;
    }

    template<typename T, size_t N>
    static std::array<uint8_t, N* sizeof(T)> array_wire_bytes(
            const std::array<T, N>& values,
            ucdrEndianness endianness)
    {
        std::array<uint8_t, N* sizeof(T)> bytes;
        for (size_t i = 0; i < N; ++i)
        {
            std::array<uint8_t, sizeof(T)> element = wire_bytes(values[i], endianness);
            std::copy(element.begin(), element.end(), bytes.begin() + i * sizeof(T));
        }
        return bytes;
    }

    // `wire` must hold exactly what was written: `split` bytes in the first fragment, the rest at
    // the start of the second one, and the guard pattern everywhere else.
    template<size_t SIZE>
    void expect_fragmented_wire(
            const std::array<uint8_t, SIZE>& wire,
            size_t split)
    {
        for (size_t i = 0; i < STORAGE_SIZE; ++i)
        {
            uint8_t expected = (i < split) ? wire[i] : GUARD;
            EXPECT_EQ(expected, first_fragment[i]) << "first fragment, byte " << i;
        }
        for (size_t i = 0; i < STORAGE_SIZE; ++i)
        {
            uint8_t expected = (i < SIZE - split) ? wire[split + i] : GUARD;
            EXPECT_EQ(expected, second_fragment[i]) << "second fragment, byte " << i;
        }
    }

    template<size_t SIZE>
    void write_fragmented_wire(
            const std::array<uint8_t, SIZE>& wire,
            size_t split)
    {
        reset_storage();
        std::copy(wire.begin(), wire.begin() + split, first_fragment);
        std::copy(wire.begin() + split, wire.end(), second_fragment);
    }

    template<typename T>
    void check_basic_type(
            bool (* serialize)(ucdrBuffer*, ucdrEndianness, T),
            bool (* deserialize)(ucdrBuffer*, ucdrEndianness, T*),
            T input)
    {
        for (ucdrEndianness endianness : {UCDR_LITTLE_ENDIANNESS, UCDR_BIG_ENDIANNESS})
        {
            const std::array<uint8_t, sizeof(T)> wire = wire_bytes(input, endianness);
            for (size_t split = 1; split < sizeof(T); ++split)
            {
                SCOPED_TRACE(::testing::Message() << "endianness " << endianness << ", split " << split);

                reset_storage();
                ucdrBuffer writer;
                init_fragmented_buffer(&writer, split);
                EXPECT_TRUE(serialize(&writer, endianness, input));
                EXPECT_EQ(sizeof(T), writer.offset);
                expect_fragmented_wire(wire, split);

                write_fragmented_wire(wire, split);
                ucdrBuffer reader;
                init_fragmented_buffer(&reader, split);
                T output = 0;
                EXPECT_TRUE(deserialize(&reader, endianness, &output));
                EXPECT_EQ(sizeof(T), reader.offset);
                EXPECT_EQ(input, output);
            }
        }
    }

    // The array path serializes element by element when the endianness is not the machine's.
    // The second element is the one split across the fragments.
    template<typename T>
    void check_array(
            bool (* serialize)(ucdrBuffer*, ucdrEndianness, const T*, size_t),
            bool (* deserialize)(ucdrBuffer*, ucdrEndianness, T*, size_t),
            const std::array<T, 3>& input)
    {
        for (ucdrEndianness endianness : {UCDR_LITTLE_ENDIANNESS, UCDR_BIG_ENDIANNESS})
        {
            const std::array<uint8_t, 3 * sizeof(T)> wire = array_wire_bytes(input, endianness);
            for (size_t split = sizeof(T) + 1; split < 2 * sizeof(T); ++split)
            {
                SCOPED_TRACE(::testing::Message() << "endianness " << endianness << ", split " << split);

                reset_storage();
                ucdrBuffer writer;
                init_fragmented_buffer(&writer, split);
                EXPECT_TRUE(serialize(&writer, endianness, input.data(), input.size()));
                EXPECT_EQ(wire.size(), writer.offset);
                expect_fragmented_wire(wire, split);

                write_fragmented_wire(wire, split);
                ucdrBuffer reader;
                init_fragmented_buffer(&reader, split);
                std::array<T, 3> output{};
                EXPECT_TRUE(deserialize(&reader, endianness, output.data(), output.size()));
                EXPECT_EQ(wire.size(), reader.offset);
                EXPECT_EQ(input, output);
            }
        }
    }

    uint8_t first_fragment[STORAGE_SIZE];
    uint8_t second_fragment[STORAGE_SIZE];
};

constexpr size_t EndiannessFragmentation::FRAGMENT_SIZE;
constexpr size_t EndiannessFragmentation::STORAGE_SIZE;
constexpr uint8_t EndiannessFragmentation::GUARD;

TEST_F(EndiannessFragmentation, Int16)
{
    check_basic_type<int16_t>(ucdr_serialize_endian_int16_t, ucdr_deserialize_endian_int16_t, 0x0102);
}

TEST_F(EndiannessFragmentation, Uint16)
{
    check_basic_type<uint16_t>(ucdr_serialize_endian_uint16_t, ucdr_deserialize_endian_uint16_t, 0x0102);
}

TEST_F(EndiannessFragmentation, Int32)
{
    check_basic_type<int32_t>(ucdr_serialize_endian_int32_t, ucdr_deserialize_endian_int32_t, 0x01020304);
}

TEST_F(EndiannessFragmentation, Uint32)
{
    check_basic_type<uint32_t>(ucdr_serialize_endian_uint32_t, ucdr_deserialize_endian_uint32_t, 0x01020304);
}

TEST_F(EndiannessFragmentation, Int64)
{
    check_basic_type<int64_t>(ucdr_serialize_endian_int64_t, ucdr_deserialize_endian_int64_t,
            0x0102030405060708LL);
}

TEST_F(EndiannessFragmentation, Uint64)
{
    check_basic_type<uint64_t>(ucdr_serialize_endian_uint64_t, ucdr_deserialize_endian_uint64_t,
            0x0102030405060708ULL);
}

TEST_F(EndiannessFragmentation, Float)
{
    check_basic_type<float>(ucdr_serialize_endian_float, ucdr_deserialize_endian_float, 3.14159274f);
}

TEST_F(EndiannessFragmentation, Double)
{
    check_basic_type<double>(ucdr_serialize_endian_double, ucdr_deserialize_endian_double, 3.141592653589793);
}

TEST_F(EndiannessFragmentation, ArrayUint16)
{
    check_array<uint16_t>(ucdr_serialize_endian_array_uint16_t, ucdr_deserialize_endian_array_uint16_t,
            {{0x0102, 0x0304, 0x0506}});
}

TEST_F(EndiannessFragmentation, ArrayUint32)
{
    check_array<uint32_t>(ucdr_serialize_endian_array_uint32_t, ucdr_deserialize_endian_array_uint32_t,
            {{0x01020304, 0x05060708, 0x090A0B0C}});
}

TEST_F(EndiannessFragmentation, ArrayUint64)
{
    check_array<uint64_t>(ucdr_serialize_endian_array_uint64_t, ucdr_deserialize_endian_array_uint64_t,
            {{0x0102030405060708ULL, 0x090A0B0C0D0E0F10ULL, 0x1112131415161718ULL}});
}

TEST_F(EndiannessFragmentation, ArrayDouble)
{
    check_array<double>(ucdr_serialize_endian_array_double, ucdr_deserialize_endian_array_double,
            {{3.141592653589793, 2.718281828459045, 1.4142135623730951}});
}
