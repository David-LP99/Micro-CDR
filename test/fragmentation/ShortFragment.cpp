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

// The full buffer callback hands over a new buffer that may be smaller than the bytes the current
// value still needs. Every amount left in the first buffer is tried, from none (the whole value
// goes to the new buffer) to all but one byte, in both endiannesses. A new buffer of exactly the
// needed size must work; one byte short must fail with the buffer error set and without touching
// memory past either buffer. Each buffer lives in a larger storage area filled with a guard
// pattern, so such accesses show up as changed guard bytes or wrong results.
class ShortFragment : public ::testing::Test
{
protected:

    static constexpr size_t STORAGE_SIZE = 16;
    static constexpr uint8_t GUARD = 0xA5;

    void reset_storage()
    {
        std::memset(first_fragment, GUARD, STORAGE_SIZE);
        std::memset(second_fragment, GUARD, STORAGE_SIZE);
    }

    void init_fragmented_buffer(
            ucdrBuffer* ub,
            size_t first_size,
            size_t new_size)
    {
        second_size = new_size;
        ucdr_init_buffer(ub, first_fragment, first_size);
        ucdr_set_on_full_buffer_callback(ub, on_full_buffer, this);
    }

    static bool on_full_buffer(
            ucdrBuffer* ub,
            void* args)
    {
        ShortFragment* self = static_cast<ShortFragment*>(args);
        ucdr_init_buffer_origin(ub, self->second_fragment, self->second_size, ub->offset);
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

    void expect_guard_from(
            const uint8_t* storage,
            size_t from,
            const char* name)
    {
        for (size_t i = from; i < STORAGE_SIZE; ++i)
        {
            EXPECT_EQ(GUARD, storage[i]) << name << ", byte " << i;
        }
    }

    template<typename T>
    void check_type(
            bool (* serialize)(ucdrBuffer*, ucdrEndianness, T),
            bool (* deserialize)(ucdrBuffer*, ucdrEndianness, T*),
            T input)
    {
        for (ucdrEndianness endianness : {UCDR_LITTLE_ENDIANNESS, UCDR_BIG_ENDIANNESS})
        {
            const std::array<uint8_t, sizeof(T)> wire = wire_bytes(input, endianness);
            for (size_t first_size = 0; first_size < sizeof(T); ++first_size)
            {
                const size_t needed = sizeof(T) - first_size;
                check_exact_new_buffer(serialize, deserialize, input, endianness, wire, first_size, needed);
                check_short_new_buffer(serialize, deserialize, input, endianness, wire, first_size, needed - 1);
            }
        }
    }

    // Control case: the new buffer holds exactly the remaining bytes.
    template<typename T>
    void check_exact_new_buffer(
            bool (* serialize)(ucdrBuffer*, ucdrEndianness, T),
            bool (* deserialize)(ucdrBuffer*, ucdrEndianness, T*),
            T input,
            ucdrEndianness endianness,
            const std::array<uint8_t, sizeof(T)>& wire,
            size_t first_size,
            size_t new_size)
    {
        SCOPED_TRACE(::testing::Message() << "endianness " << endianness << ", first buffer " << first_size
                                          << ", new buffer " << new_size << " (exact)");

        reset_storage();
        ucdrBuffer writer;
        init_fragmented_buffer(&writer, first_size, new_size);
        EXPECT_TRUE(serialize(&writer, endianness, input));
        EXPECT_FALSE(ucdr_buffer_has_error(&writer));
        EXPECT_EQ(sizeof(T), writer.offset);
        EXPECT_TRUE(std::equal(wire.begin(), wire.begin() + first_size, first_fragment));
        EXPECT_TRUE(std::equal(wire.begin() + first_size, wire.end(), second_fragment));
        expect_guard_from(first_fragment, first_size, "first buffer");
        expect_guard_from(second_fragment, new_size, "new buffer");

        ucdrBuffer reader;
        init_fragmented_buffer(&reader, first_size, new_size);
        T output = 0;
        EXPECT_TRUE(deserialize(&reader, endianness, &output));
        EXPECT_FALSE(ucdr_buffer_has_error(&reader));
        EXPECT_EQ(sizeof(T), reader.offset);
        EXPECT_EQ(input, output);
    }

    // The new buffer is one byte short: the operation must fail and stay inside both buffers.
    template<typename T>
    void check_short_new_buffer(
            bool (* serialize)(ucdrBuffer*, ucdrEndianness, T),
            bool (* deserialize)(ucdrBuffer*, ucdrEndianness, T*),
            T input,
            ucdrEndianness endianness,
            const std::array<uint8_t, sizeof(T)>& wire,
            size_t first_size,
            size_t new_size)
    {
        SCOPED_TRACE(::testing::Message() << "endianness " << endianness << ", first buffer " << first_size
                                          << ", new buffer " << new_size << " (one byte short)");

        reset_storage();
        ucdrBuffer writer;
        init_fragmented_buffer(&writer, first_size, new_size);
        EXPECT_FALSE(serialize(&writer, endianness, input));
        EXPECT_TRUE(ucdr_buffer_has_error(&writer));
        expect_guard_from(first_fragment, first_size, "first buffer");
        expect_guard_from(second_fragment, new_size, "new buffer");

        reset_storage();
        std::copy(wire.begin(), wire.begin() + first_size, first_fragment);
        std::copy(wire.begin() + first_size, wire.begin() + first_size + new_size, second_fragment);
        ucdrBuffer reader;
        init_fragmented_buffer(&reader, first_size, new_size);
        T output = 0;
        EXPECT_FALSE(deserialize(&reader, endianness, &output));
        EXPECT_TRUE(ucdr_buffer_has_error(&reader));
    }

    uint8_t first_fragment[STORAGE_SIZE];
    uint8_t second_fragment[STORAGE_SIZE];
    size_t second_size = 0;
};

constexpr size_t ShortFragment::STORAGE_SIZE;
constexpr uint8_t ShortFragment::GUARD;

TEST_F(ShortFragment, Uint8)
{
    check_type<uint8_t>(ucdr_serialize_endian_uint8_t, ucdr_deserialize_endian_uint8_t, 0x11);
}

TEST_F(ShortFragment, Uint16)
{
    check_type<uint16_t>(ucdr_serialize_endian_uint16_t, ucdr_deserialize_endian_uint16_t, 0x1122);
}

TEST_F(ShortFragment, Uint32)
{
    check_type<uint32_t>(ucdr_serialize_endian_uint32_t, ucdr_deserialize_endian_uint32_t, 0x11223344);
}

TEST_F(ShortFragment, Uint64)
{
    check_type<uint64_t>(ucdr_serialize_endian_uint64_t, ucdr_deserialize_endian_uint64_t,
            0x1122334455667788ULL);
}
