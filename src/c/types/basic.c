// Copyright 2017 Proyectos y Sistemas de Mantenimiento SL (eProsima).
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

#include "../common_internal.h"

#include <string.h>

// -------------------------------------------------------------------
//                    SERIALIZE MACROS
// -------------------------------------------------------------------
#define UCDR_SERIALIZE_BYTE_1(TYPE, ENDIAN) \
    (void)ENDIAN; \
    if (ucdr_check_final_buffer_behavior(ub, 1)) \
    { \
        *ub->iterator = (uint8_t)value; \
        ub->iterator += 1; \
        ub->offset += 1; \
        ub->last_data_size = 1; \
    } \
    return !ub->error;

#define UCDR_SERIALIZE_BYTE_2_CORE() \
    const uint8_t* bytes_pointer = (uint8_t*)&value; \
    *ub->iterator = *(bytes_pointer + 1); \
    *(ub->iterator + 1) = *bytes_pointer;

#define UCDR_SERIALIZE_BYTE_4_CORE() \
    const uint8_t* bytes_pointer = (uint8_t*)&value; \
    *ub->iterator = *(bytes_pointer + 3); \
    *(ub->iterator + 1) = *(bytes_pointer + 2); \
    *(ub->iterator + 2) = *(bytes_pointer + 1); \
    *(ub->iterator + 3) = *bytes_pointer;

#define UCDR_SERIALIZE_BYTE_8_CORE() \
    const uint8_t* bytes_pointer = (uint8_t*)&value; \
    *ub->iterator = *(bytes_pointer + 7); \
    *(ub->iterator + 1) = *(bytes_pointer + 6); \
    *(ub->iterator + 2) = *(bytes_pointer + 5); \
    *(ub->iterator + 3) = *(bytes_pointer + 4); \
    *(ub->iterator + 4) = *(bytes_pointer + 3); \
    *(ub->iterator + 5) = *(bytes_pointer + 2); \
    *(ub->iterator + 6) = *(bytes_pointer + 1); \
    *(ub->iterator + 7) = *bytes_pointer;

#define UCDR_SERIALIZE_BYTE_N(TYPE, SIZE, ENDIAN) \
    size_t alignment = ucdr_buffer_alignment(ub, SIZE); \
    uint8_t last_data_size = ub->last_data_size; \
    ucdr_advance_buffer(ub, alignment); \
    if (ucdr_check_buffer_available_for(ub, SIZE)) \
    { \
        if (UCDR_MACHINE_ENDIANNESS == ENDIAN) \
        { \
            memcpy(ub->iterator, (void*)&value, SIZE); \
        } \
        else \
        { \
            UCDR_SERIALIZE_BYTE_ ## SIZE ## _CORE() \
        } \
        ub->iterator += SIZE; \
        ub->offset += SIZE; \
        ub->last_data_size = SIZE; \
    } \
    else if (ub->final > ub->iterator){ \
        void* first_slot = ub->iterator; \
        size_t first_slot_size = (size_t) (ub->final - ub->iterator); \
        uint8_t* first_init = ub->init; \
        uint8_t* first_final = ub->final; \
        ub->iterator += first_slot_size; \
        ub->offset += first_slot_size; \
        if (ucdr_check_final_buffer_behavior(ub, SIZE - first_slot_size)) \
        { \
            if (UCDR_MACHINE_ENDIANNESS == ENDIAN) \
            { \
                memcpy(first_slot, (void*)&value, first_slot_size); \
                memcpy(ub->iterator, ((uint8_t*)&value) + first_slot_size, SIZE - first_slot_size); \
            } \
            else \
            { \
                uint8_t wire[SIZE]; \
                for (size_t i = 0; i < SIZE; i++) \
                { \
                    wire[i] = ((uint8_t*)&value)[SIZE - 1 - i]; \
                } \
                memcpy(first_slot, wire, first_slot_size); \
                memcpy(ub->iterator, wire + first_slot_size, SIZE - first_slot_size); \
            } \
            ub->iterator += SIZE - first_slot_size; \
            ub->offset += SIZE - first_slot_size; \
            ub->last_data_size = SIZE; \
        } \
        else if ((ub->init == first_init) && (ub->final == first_final) && (ub->iterator == first_final)){ \
            /* The buffer was not replaced: undo the partial advance. */ \
            ub->iterator -= first_slot_size; \
            ub->offset -= first_slot_size; \
            ub->last_data_size = last_data_size; \
        } \
    } \
    else if (ucdr_check_final_buffer_behavior(ub, SIZE)) \
    { \
        if (UCDR_MACHINE_ENDIANNESS == ENDIAN) \
        { \
            memcpy(ub->iterator, (void*)&value, SIZE); \
        } \
        else \
        { \
            UCDR_SERIALIZE_BYTE_ ## SIZE ## _CORE() \
        } \
        ub->iterator += SIZE; \
        ub->offset += SIZE; \
        ub->last_data_size = SIZE; \
    } \
    return !ub->error;

#define UCDR_SERIALIZE_BYTE_2(TYPE, ENDIAN) UCDR_SERIALIZE_BYTE_N(TYPE, 2, ENDIAN)
#define UCDR_SERIALIZE_BYTE_4(TYPE, ENDIAN) UCDR_SERIALIZE_BYTE_N(TYPE, 4, ENDIAN)
#define UCDR_SERIALIZE_BYTE_8(TYPE, ENDIAN) UCDR_SERIALIZE_BYTE_N(TYPE, 8, ENDIAN)

#define UCDR_BASIC_TYPE_SERIALIZE_DEFINITION(SUFFIX, TYPE, SIZE) \
    bool ucdr_serialize ## SUFFIX(ucdrBuffer * ub, TYPE value) \
    { \
        UCDR_SERIALIZE_BYTE_ ## SIZE(TYPE, ub->endianness) \
    } \
    bool ucdr_serialize_endian ## SUFFIX(ucdrBuffer * ub, ucdrEndianness endianness, TYPE value) \
    { \
        UCDR_SERIALIZE_BYTE_ ## SIZE(TYPE, endianness) \
    }

// -------------------------------------------------------------------
//                    DESERIALIZE MACROS
// -------------------------------------------------------------------
#define UCDR_DESERIALIZE_BYTE_1(TYPE, ENDIAN) \
    (void)ENDIAN; \
    if (ucdr_check_final_buffer_behavior(ub, 1)) \
    { \
        *value = (TYPE)*ub->iterator; \
        ub->iterator += 1; \
        ub->offset += 1; \
        ub->last_data_size = 1; \
    } \
    return !ub->error;

#define UCDR_DESERIALIZE_BYTE_2_CORE() \
    uint8_t* bytes_pointer = (uint8_t*)value; \
    *bytes_pointer = *(ub->iterator + 1); \
    *(bytes_pointer + 1) = *ub->iterator; \

#define UCDR_DESERIALIZE_BYTE_4_CORE() \
    uint8_t* bytes_pointer = (uint8_t*)value; \
    *bytes_pointer = *(ub->iterator + 3); \
    *(bytes_pointer + 1) = *(ub->iterator + 2); \
    *(bytes_pointer + 2) = *(ub->iterator + 1); \
    *(bytes_pointer + 3) = *ub->iterator;

#define UCDR_DESERIALIZE_BYTE_8_CORE() \
    uint8_t* bytes_pointer = (uint8_t*)value; \
    *bytes_pointer = *(ub->iterator + 7); \
    *(bytes_pointer + 1) = *(ub->iterator + 6); \
    *(bytes_pointer + 2) = *(ub->iterator + 5); \
    *(bytes_pointer + 3) = *(ub->iterator + 4); \
    *(bytes_pointer + 4) = *(ub->iterator + 3); \
    *(bytes_pointer + 5) = *(ub->iterator + 2); \
    *(bytes_pointer + 6) = *(ub->iterator + 1); \
    *(bytes_pointer + 7) = *ub->iterator;

#define UCDR_DESERIALIZE_BYTE_N(TYPE, SIZE, ENDIAN) \
    size_t alignment = ucdr_buffer_alignment(ub, SIZE); \
    uint8_t last_data_size = ub->last_data_size; \
    ucdr_advance_buffer(ub, alignment); \
    if (ucdr_check_buffer_available_for(ub, SIZE)) \
    { \
        if (UCDR_MACHINE_ENDIANNESS == ENDIAN) \
        { \
            memcpy((void*)value, ub->iterator, SIZE); \
        } \
        else \
        { \
            UCDR_DESERIALIZE_BYTE_ ## SIZE ## _CORE() \
        } \
        ub->iterator += SIZE; \
        ub->offset += SIZE; \
        ub->last_data_size = SIZE; \
    } \
    else if (ub->final > ub->iterator){ \
        void* first_slot = ub->iterator; \
        size_t first_slot_size = (size_t) (ub->final - ub->iterator); \
        uint8_t* first_init = ub->init; \
        uint8_t* first_final = ub->final; \
        ub->iterator += first_slot_size; \
        ub->offset += first_slot_size; \
        if (ucdr_check_final_buffer_behavior(ub, SIZE - first_slot_size)) \
        { \
            if (UCDR_MACHINE_ENDIANNESS == ENDIAN) \
            { \
                memcpy((void*)value, first_slot, first_slot_size); \
                memcpy(((uint8_t*)value) + first_slot_size, ub->iterator, SIZE - first_slot_size); \
            } \
            else \
            { \
                uint8_t wire[SIZE]; \
                memcpy(wire, first_slot, first_slot_size); \
                memcpy(wire + first_slot_size, ub->iterator, SIZE - first_slot_size); \
                for (size_t i = 0; i < SIZE; i++) \
                { \
                    ((uint8_t*)value)[i] = wire[SIZE - 1 - i]; \
                } \
            } \
            ub->iterator += SIZE - first_slot_size; \
            ub->offset += SIZE - first_slot_size; \
            ub->last_data_size = SIZE; \
        } \
        else if ((ub->init == first_init) && (ub->final == first_final) && (ub->iterator == first_final)){ \
            /* The buffer was not replaced: undo the partial advance. */ \
            ub->iterator -= first_slot_size; \
            ub->offset -= first_slot_size; \
            ub->last_data_size = last_data_size; \
        } \
    } \
    else if (ucdr_check_final_buffer_behavior(ub, SIZE)) \
    { \
        if (UCDR_MACHINE_ENDIANNESS == ENDIAN) \
        { \
            memcpy((void*)value, ub->iterator, SIZE); \
        } \
        else \
        { \
            UCDR_DESERIALIZE_BYTE_ ## SIZE ## _CORE() \
        } \
        ub->iterator += SIZE; \
        ub->offset += SIZE; \
        ub->last_data_size = SIZE; \
    } \
    return !ub->error;

#define UCDR_DESERIALIZE_BYTE_2(TYPE, ENDIAN) UCDR_DESERIALIZE_BYTE_N(TYPE, 2, ENDIAN)
#define UCDR_DESERIALIZE_BYTE_4(TYPE, ENDIAN) UCDR_DESERIALIZE_BYTE_N(TYPE, 4, ENDIAN)
#define UCDR_DESERIALIZE_BYTE_8(TYPE, ENDIAN) UCDR_DESERIALIZE_BYTE_N(TYPE, 8, ENDIAN)

#define UCDR_BASIC_TYPE_DESERIALIZE_DEFINITION(SUFFIX, TYPE, SIZE) \
    bool ucdr_deserialize ## SUFFIX(ucdrBuffer * ub, TYPE * value) \
    { \
        UCDR_DESERIALIZE_BYTE_ ## SIZE(TYPE, ub->endianness) \
    } \
    bool ucdr_deserialize_endian ## SUFFIX(ucdrBuffer * ub, ucdrEndianness endianness, TYPE * value) \
    { \
        UCDR_DESERIALIZE_BYTE_ ## SIZE(TYPE, endianness) \
    }

// -------------------------------------------------------------------
//                         DEFINITION MACRO
// -------------------------------------------------------------------
#define UCDR_BASIC_TYPE_DEFINITIONS(SUFFIX, TYPE, SIZE) \
    UCDR_BASIC_TYPE_SERIALIZE_DEFINITION(SUFFIX, TYPE, SIZE) \
    UCDR_BASIC_TYPE_DESERIALIZE_DEFINITION(SUFFIX, TYPE, SIZE) \

// -------------------------------------------------------------------
//              PUBLIC DE-SERIALIZATION IMPLEMENTATIONS
// -------------------------------------------------------------------
UCDR_BASIC_TYPE_DEFINITIONS(_char, char, 1)
UCDR_BASIC_TYPE_DEFINITIONS(_bool, bool, 1)
UCDR_BASIC_TYPE_DEFINITIONS(_uint8_t, uint8_t, 1)
UCDR_BASIC_TYPE_DEFINITIONS(_uint16_t, uint16_t, 2)
UCDR_BASIC_TYPE_DEFINITIONS(_uint32_t, uint32_t, 4)
UCDR_BASIC_TYPE_DEFINITIONS(_uint64_t, uint64_t, 8)
UCDR_BASIC_TYPE_DEFINITIONS(_int8_t, int8_t, 1)
UCDR_BASIC_TYPE_DEFINITIONS(_int16_t, int16_t, 2)
UCDR_BASIC_TYPE_DEFINITIONS(_int32_t, int32_t, 4)
UCDR_BASIC_TYPE_DEFINITIONS(_int64_t, int64_t, 8)
UCDR_BASIC_TYPE_DEFINITIONS(_float, float, 4)
UCDR_BASIC_TYPE_DEFINITIONS(_double, double, 8)
