/* Copyright (C) 2003-2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include <foundation.h>
#include <foundation-auto.h>

#include "foundation-private.h"

////////////////////////////////////////////////////////////////////////////////

struct __OXTStreamImpl
{
	const OXTStreamCallbacks *callbacks;
};

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTStreamTypeInfo;

extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTStreamTypeInfo() { return kOXTStreamTypeInfo; }

static inline __OXTStreamImpl &__OXTStreamGet(OXTStreamRef p_stream)
{
	return *(__OXTStreamImpl*)OXTValueGetExtraBytesPtr(p_stream);
}

static inline const OXTStreamCallbacks *__OXTStreamCallbacks(OXTStreamRef self)
{
	return __OXTStreamGet(self).callbacks;
}

////////////////////////////////////////////////////////////////////////////////

struct __OXTMemoryInputStream
{
	const void *buffer;
	size_t length;
	size_t pointer;
	size_t mark;
};

static void __OXTMemoryInputStreamDestroy(OXTStreamRef p_stream)
{
	/* Do nothing because the memory input stream doesn't own its buffer */
}

static bool __OXTMemoryInputStreamIsFinished(OXTStreamRef p_stream, bool& r_finished)
{
	__OXTMemoryInputStream *self;
	self = (__OXTMemoryInputStream *)OXTStreamGetExtraBytesPtr(p_stream);
	r_finished = self -> pointer == self -> length;
	return true;
}

static bool __OXTMemoryInputStreamGetAvailableForRead(OXTStreamRef p_stream, size_t& r_amount)
{
	__OXTMemoryInputStream *self;
	self = (__OXTMemoryInputStream *)OXTStreamGetExtraBytesPtr(p_stream);
	r_amount = self -> length - self -> pointer;
	return true;
}

static bool __OXTMemoryInputStreamRead(OXTStreamRef p_stream, void *p_buffer, size_t p_amount)
{
	__OXTMemoryInputStream *self;
	self = (__OXTMemoryInputStream *)OXTStreamGetExtraBytesPtr(p_stream);
	if (p_amount > self -> length - self -> pointer)
		return false;
	OXTMemoryCopy(p_buffer, (byte_t *)self -> buffer + self -> pointer, p_amount);
	self -> pointer += p_amount;
	return true;
}

static bool __OXTMemoryInputStreamSkip(OXTStreamRef p_stream, size_t p_amount)
{
	__OXTMemoryInputStream *self;
	self = (__OXTMemoryInputStream *)OXTStreamGetExtraBytesPtr(p_stream);
	if (p_amount > self -> length - self -> pointer)
		return false;
	self -> pointer += p_amount;
	return true;
}

static bool __OXTMemoryInputStreamMark(OXTStreamRef p_stream, size_t p_limit)
{
	__OXTMemoryInputStream *self;
	self = (__OXTMemoryInputStream *)OXTStreamGetExtraBytesPtr(p_stream);
	self -> mark = self -> pointer;
	return true;
}

static bool __OXTMemoryInputStreamReset(OXTStreamRef p_stream)
{
	__OXTMemoryInputStream *self;
	self = (__OXTMemoryInputStream *)OXTStreamGetExtraBytesPtr(p_stream);
	self -> pointer = self -> mark;
	return true;
}

static bool __OXTMemoryInputStreamTell(OXTStreamRef p_stream, filepos_t& r_position)
{
	__OXTMemoryInputStream *self;
	self = (__OXTMemoryInputStream *)OXTStreamGetExtraBytesPtr(p_stream);
    return OXTNarrow(self->pointer, r_position);
}

static bool __OXTMemoryInputStreamSeek(OXTStreamRef p_stream, filepos_t p_position)
{
	__OXTMemoryInputStream *self;
	self = (__OXTMemoryInputStream *)OXTStreamGetExtraBytesPtr(p_stream);

	// OXT-Beyond: not to a place behind the end. What was read there next came
	// from behind the block, as there seemed to be nearly endless bytes left.
	size_t t_pointer;
	if (!OXTNarrow(p_position, t_pointer) || t_pointer > self -> length)
		return false;

	self -> pointer = t_pointer;
	return true;
}

static OXTStreamCallbacks kOXTMemoryInputStreamCallbacks =
{
	__OXTMemoryInputStreamDestroy,
	__OXTMemoryInputStreamIsFinished,
	__OXTMemoryInputStreamGetAvailableForRead,
	__OXTMemoryInputStreamRead,
	nil,
	nil,
	__OXTMemoryInputStreamSkip,
	__OXTMemoryInputStreamMark,
	__OXTMemoryInputStreamReset,
	__OXTMemoryInputStreamTell,
	__OXTMemoryInputStreamSeek,
};

OXT_DLLEXPORT_DEF
bool OXTMemoryInputStreamCreate(const void *p_block, size_t p_size, OXTStreamRef& r_stream)
{
	OXTAssert(nil != p_block || 0 == p_size);

	OXTStreamRef t_stream;
	if (!OXTStreamCreate(&kOXTMemoryInputStreamCallbacks, sizeof(__OXTMemoryInputStream), t_stream))
		return false;

	__OXTMemoryInputStream *self;
	self = (__OXTMemoryInputStream *)OXTStreamGetExtraBytesPtr(t_stream);
	self -> buffer = p_block;
	self -> length = p_size;
	self -> mark = 0;
	self -> pointer = 0;

	r_stream = t_stream;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

struct __OXTMemoryOutputStream
{
    void *buffer;
	size_t length;
	size_t capacity;
};

static void __OXTMemoryOutputStreamDestroy(OXTStreamRef p_stream)
{
	__OXTMemoryOutputStream *self;
	self = (__OXTMemoryOutputStream *)OXTStreamGetExtraBytesPtr(p_stream);
    
    free(self -> buffer);
}

static bool __OXTMemoryOutputStreamIsFinished(OXTStreamRef p_stream, bool& r_finished)
{
    r_finished = false;
	return true;
}

static bool __OXTMemoryOutputStreamGetAvailableForWrite(OXTStreamRef p_stream, size_t& r_amount)
{
	r_amount = SIZE_MAX;
	return true;
}

static bool __OXTMemoryOutputStreamWrite(OXTStreamRef p_stream, const void *p_buffer, size_t p_amount)
{
	// (Nothing may come from nowhere: an empty array has no address)
	if (p_amount == 0)
		return true;
	
	__OXTMemoryOutputStream *self;
	self = (__OXTMemoryOutputStream *)OXTStreamGetExtraBytesPtr(p_stream);
	if (p_amount > self -> capacity - self -> length)
    {
        size_t t_new_capacity;
        t_new_capacity = (self -> length + p_amount + 65536) & ~65535;
        
        void *t_new_buffer;
        t_new_buffer = realloc(self -> buffer, t_new_capacity);
        if (t_new_buffer == nil)
            return false;
        
        self -> buffer = t_new_buffer;
        self -> capacity = t_new_capacity;
    }
	OXTMemoryCopy((byte_t *)self -> buffer + self -> length, p_buffer, p_amount);
	self -> length += p_amount;
	return true;
}

static OXTStreamCallbacks kOXTMemoryOutputStreamCallbacks =
{
	__OXTMemoryOutputStreamDestroy,
	__OXTMemoryOutputStreamIsFinished,
	nil,
	nil,
	__OXTMemoryOutputStreamGetAvailableForWrite,
	__OXTMemoryOutputStreamWrite,
	nil,
	nil,
	nil,
	nil,
	nil,
};

OXT_DLLEXPORT_DEF
bool OXTMemoryOutputStreamCreate(OXTStreamRef& r_stream)
{
	OXTStreamRef t_stream;
	if (!OXTStreamCreate(&kOXTMemoryOutputStreamCallbacks, sizeof(__OXTMemoryOutputStream), t_stream))
		return false;
    
	__OXTMemoryOutputStream *self;
	self = (__OXTMemoryOutputStream *)OXTStreamGetExtraBytesPtr(t_stream);
	self -> buffer = nil;
	self -> length = 0;
	self -> capacity = 0;
    
	r_stream = t_stream;
    
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTMemoryOutputStreamFinish(OXTStreamRef p_stream, void*& r_buffer, size_t& r_size)
{
	__OXTMemoryOutputStream *self;
	self = (__OXTMemoryOutputStream *)OXTStreamGetExtraBytesPtr(p_stream);
    
    // (If it can't be made smaller it does as it is)
    r_buffer = realloc(self -> buffer, self -> length);
    if (r_buffer == nil && self -> length != 0)
        r_buffer = self -> buffer;
    r_size = self -> length;
    
    self -> buffer = nil;
    self -> length = 0;
    self -> capacity = 0;
    
	return true;
}

////////////////////////////////////////////////////////////////////////////////

static void __OXTStreamDestroy(OXTValueRef p_value)
{
	__OXTStreamCallbacks((OXTStreamRef)p_value)->destroy((OXTStreamRef)p_value);
}

static bool __OXTStreamCopy(OXTValueRef p_value, bool p_release, OXTValueRef& r_value)
{
	if (!p_release)
		OXTValueRetain(p_value);
	r_value = p_value;
	return true;
}

static bool __OXTStreamEqual(OXTValueRef p_value, OXTValueRef p_other_value)
{
	return p_value == p_other_value;
}

static hash_t __OXTStreamHash(OXTValueRef p_value)
{
	return (hash_t) OXTHashPointer (p_value);
}

static bool __OXTStreamDescribe(OXTValueRef p_value, OXTStringRef& r_desc)
{
	return false;
}

static OXTValueCustomCallbacks kOXTStreamCustomValueCallbacks =
{
	true,
	__OXTStreamDestroy,
	__OXTStreamCopy,
	__OXTStreamEqual,
	__OXTStreamHash,
	__OXTStreamDescribe,
	nil,
	nil,
};

static inline void __OXTAssertIsStream(OXTStreamRef ref)
{
	__OXTValue *val = reinterpret_cast<__OXTValue *>(ref);
	OXTAssert(OXTValueGetTypeInfo(val) == kOXTStreamTypeInfo);
}

OXT_DLLEXPORT_DEF
bool OXTStreamCreate(const OXTStreamCallbacks *p_callbacks, size_t p_extra_bytes, OXTStreamRef& r_stream)
{
	OXTStreamRef self;
	if (!OXTValueCreateCustom(kOXTStreamTypeInfo, sizeof(__OXTStreamImpl) + p_extra_bytes, self))
		return false;

	__OXTStreamGet(self).callbacks = p_callbacks;

	r_stream = self;
	
	return true;
}

OXT_DLLEXPORT_DEF
const OXTStreamCallbacks *OXTStreamGetCallbacks(OXTStreamRef self)
{
	__OXTAssertIsStream(self);

	return __OXTStreamCallbacks(self);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStreamIsReadable(OXTStreamRef self)
{
	__OXTAssertIsStream(self);

	return __OXTStreamCallbacks(self) -> read != nil;
}

OXT_DLLEXPORT_DEF
bool OXTStreamIsWritable(OXTStreamRef self)
{
	__OXTAssertIsStream(self);

	return __OXTStreamCallbacks(self) -> write != nil;
}

OXT_DLLEXPORT_DEF
bool OXTStreamIsMarkable(OXTStreamRef self)
{
	__OXTAssertIsStream(self);

	return __OXTStreamCallbacks(self) -> mark != nil;
}

OXT_DLLEXPORT_DEF
bool OXTStreamIsSeekable(OXTStreamRef self)
{
	__OXTAssertIsStream(self);

	return __OXTStreamCallbacks(self) -> seek != nil;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStreamGetAvailableForRead(OXTStreamRef self, size_t& r_available)
{
	__OXTAssertIsStream(self);

	if (__OXTStreamCallbacks(self) -> get_available_for_read == nil)
		return false;
	return __OXTStreamCallbacks(self) -> get_available_for_read(self, r_available);
}

OXT_DLLEXPORT_DEF
bool OXTStreamRead(OXTStreamRef self, void *p_buffer, size_t p_amount)
{
	__OXTAssertIsStream(self);
	OXTAssert(nil != p_buffer || 0 == p_amount);

	if (__OXTStreamCallbacks(self) -> read == nil)
		return false;
	return __OXTStreamCallbacks(self) -> read(self, p_buffer, p_amount);
}

OXT_DLLEXPORT_DEF
bool OXTStreamGetAvailableForWrite(OXTStreamRef self, size_t& r_available)
{
	__OXTAssertIsStream(self);

	if (__OXTStreamCallbacks(self) -> get_available_for_write == nil)
		return false;
	return __OXTStreamCallbacks(self) -> get_available_for_write(self, r_available);
}

OXT_DLLEXPORT_DEF
bool OXTStreamWrite(OXTStreamRef self, const void *p_buffer, size_t p_amount)
{
	__OXTAssertIsStream(self);
	OXTAssert(nil != p_buffer || 0 == p_amount);

	if (__OXTStreamCallbacks(self) -> write == nil)
		return false;
	return __OXTStreamCallbacks(self) -> write(self, p_buffer, p_amount);
}

OXT_DLLEXPORT_DEF
bool OXTStreamSkip(OXTStreamRef self, size_t p_amount)
{
	__OXTAssertIsStream(self);

	if (__OXTStreamCallbacks(self) -> skip != nil)
		return __OXTStreamCallbacks(self) -> skip(self, p_amount);
	if (__OXTStreamCallbacks(self) -> seek != nil)
	{
		filepos_t t_pos;
		if (!__OXTStreamCallbacks(self) -> tell(self, t_pos))
			return false;
		return __OXTStreamCallbacks(self) -> seek(self, t_pos + p_amount);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStreamMark(OXTStreamRef self, size_t p_read_limit)
{
	__OXTAssertIsStream(self);

	if (__OXTStreamCallbacks(self) -> mark == nil)
		return false;
	return __OXTStreamCallbacks(self) -> mark(self, p_read_limit);
}

OXT_DLLEXPORT_DEF
bool OXTStreamReset(OXTStreamRef self)
{
	__OXTAssertIsStream(self);

	if (__OXTStreamCallbacks(self) -> reset == nil)
		return false;
	return __OXTStreamCallbacks(self) -> reset(self);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStreamTell(OXTStreamRef self, filepos_t& r_position)
{
	__OXTAssertIsStream(self);

	if (__OXTStreamCallbacks(self) -> tell == nil)
		return false;
	return __OXTStreamCallbacks(self) -> tell(self, r_position);
}

OXT_DLLEXPORT_DEF
bool OXTStreamSeek(OXTStreamRef self, filepos_t p_position)
{
	__OXTAssertIsStream(self);

	if (__OXTStreamCallbacks(self) -> seek == nil)
		return false;
	return __OXTStreamCallbacks(self) -> seek(self, p_position);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStreamReadUInt8(OXTStreamRef self, uint8_t& r_value)
{
	return OXTStreamRead(self, &r_value, sizeof(uint8_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadUInt16(OXTStreamRef self, uint16_t& r_value)
{
	if (OXTStreamRead(self, &r_value, sizeof(uint16_t)))
	{
		r_value = OXTSwapInt16NetworkToHost(r_value);
		return true;
	}
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadUInt32(OXTStreamRef self, uint32_t& r_value)
{
	if (OXTStreamRead(self, &r_value, sizeof(uint32_t)))
	{
		r_value = OXTSwapInt32NetworkToHost(r_value);
		return true;
	}
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadUInt64(OXTStreamRef self, uint64_t& r_value)
{
	if (OXTStreamRead(self, &r_value, sizeof(uint64_t)))
	{
		r_value = OXTSwapInt64NetworkToHost(r_value);
		return true;
	}
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadInt8(OXTStreamRef self, int8_t& r_value)
{
	return OXTStreamRead(self, &r_value, sizeof(int8_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadInt16(OXTStreamRef self, int16_t& r_value)
{
	if (OXTStreamRead(self, &r_value, sizeof(int16_t)))
	{
		r_value = (int16_t)OXTSwapInt16NetworkToHost((uint16_t)r_value);
		return true;
	}
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadInt32(OXTStreamRef self, int32_t& r_value)
{
	if (OXTStreamRead(self, &r_value, sizeof(int32_t)))
	{
		r_value = (int32_t)OXTSwapInt32NetworkToHost((uint32_t)r_value);
		return true;
	}
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadInt64(OXTStreamRef self, int64_t& r_value)
{
	if (OXTStreamRead(self, &r_value, sizeof(int64_t)))
	{
		r_value = (int64_t)OXTSwapInt64NetworkToHost((uint64_t)r_value);
		return true;
	}
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadDouble(OXTStreamRef stream, double& r_value)
{
	uint64_t t_bits;
	if (!OXTStreamReadUInt64(stream, t_bits))
		return false;

	OXTMemoryCopy(&r_value, &t_bits, sizeof(uint64_t));

	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStreamWriteUInt8(OXTStreamRef self, uint8_t p_value)
{
	return OXTStreamWrite(self, &p_value, sizeof(uint8_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamWriteUInt16(OXTStreamRef self, uint16_t p_value)
{
    uint16_t t_swapped_value;
    t_swapped_value = OXTSwapInt16NetworkToHost(p_value);
	return OXTStreamWrite(self, &t_swapped_value, sizeof(uint16_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamWriteUInt32(OXTStreamRef self, uint32_t p_value)
{
    uint32_t t_swapped_value;
    t_swapped_value = OXTSwapInt32NetworkToHost(p_value);
	return OXTStreamWrite(self, &t_swapped_value, sizeof(uint32_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamWriteUInt64(OXTStreamRef self, uint64_t p_value)
{
    uint64_t t_swapped_value;
    t_swapped_value = OXTSwapInt64NetworkToHost(p_value);
	return OXTStreamWrite(self, &t_swapped_value, sizeof(uint64_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamWriteInt8(OXTStreamRef self, int8_t p_value)
{
	return OXTStreamWrite(self, &p_value, sizeof(int8_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamWriteInt16(OXTStreamRef self, int16_t p_value)
{
    uint16_t t_swapped_value;
    t_swapped_value = OXTSwapInt16NetworkToHost((uint16_t)p_value);
	return OXTStreamWrite(self, &t_swapped_value, sizeof(uint16_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamWriteInt32(OXTStreamRef self, int32_t p_value)
{
    uint32_t t_swapped_value;
    t_swapped_value = OXTSwapInt32NetworkToHost((uint32_t)p_value);
	return OXTStreamWrite(self, &t_swapped_value, sizeof(uint32_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamWriteInt64(OXTStreamRef self, int64_t p_value)
{
    uint64_t t_swapped_value;
    t_swapped_value = OXTSwapInt64NetworkToHost((uint64_t)p_value);
	return OXTStreamWrite(self, &t_swapped_value, sizeof(uint64_t));
}

OXT_DLLEXPORT_DEF
bool OXTStreamWriteDouble(OXTStreamRef stream, double p_value)
{
	uint64_t t_bits;
    OXTMemoryCopy(&t_bits, &p_value, sizeof(uint64_t));
	return OXTStreamWriteUInt64(stream, t_bits);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStreamReadBoolean(OXTStreamRef stream, OXTBooleanRef& r_boolean)
{
	uint8_t t_value;
	if (!OXTStreamReadUInt8(stream, t_value))
		return false;

	if (t_value != 0)
		r_boolean = OXTValueRetain(kOXTTrue);
	else
		r_boolean = OXTValueRetain(kOXTFalse);

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadNumber(OXTStreamRef stream, OXTNumberRef& r_number)
{
	uint8_t t_tag;
	if (!OXTStreamReadUInt8(stream, t_tag))
		return false;

	if (t_tag == 0)
	{
		int32_t t_value;
		if (!OXTStreamReadInt32(stream, t_value))
			return false;
		return OXTNumberCreateWithInteger(t_value, r_number);
	}

	double t_value;
	if (!OXTStreamReadDouble(stream, t_value))
		return false;
	return OXTNumberCreateWithReal(t_value, r_number);
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadName(OXTStreamRef stream, OXTNameRef& r_name)
{
	OXTStringRef t_string;
	if (!OXTStreamReadString(stream, t_string))
		return false;

	return OXTNameCreateAndRelease(t_string, r_name);
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadString(OXTStreamRef stream, OXTStringRef& r_string)
{
	uint32_t t_length;
	if (!OXTStreamReadUInt32(stream, t_length))
		return false;

	if (t_length == 0)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	OXTAutoNativeCharArray t_chars;
	if (!t_chars . New(t_length))
		return false;

	if (!OXTStreamRead(stream, t_chars . Chars(), t_chars . CharCount()))
		return false;

	return t_chars . CreateStringAndRelease(r_string);
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadArray(OXTStreamRef stream, OXTArrayRef& r_array)
{
	uint32_t t_count;
	if (!OXTStreamReadUInt32(stream, t_count))
		return false;

	if (t_count == 0)
	{
		r_array = OXTValueRetain(kOXTEmptyArray);
		return true;
	}

	OXTArrayRef t_array;
	if (!OXTArrayCreateMutable(t_array))
		return false;

	while(t_count > 0)
	{
		OXTNewAutoNameRef t_name;
		if (!OXTStreamReadName(stream, &t_name))
			break;

		OXTAutoValueRef t_value;
		if (!OXTStreamReadValue(stream, &t_value))
			break;

		if (!OXTArrayStoreValue(t_array, true, *t_name, *t_value))
			break;

		t_count -= 1;
	}

	if (t_count != 0)
	{
		OXTValueRelease(t_array);
		return false;
	}

	return OXTArrayCopyAndRelease(t_array, r_array);
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadSet(OXTStreamRef stream, OXTSetRef& r_set)
{
	uint32_t t_length;
	if (!OXTStreamReadUInt32(stream, t_length))
		return false;

	if (t_length == 0)
	{
		r_set = OXTValueRetain(kOXTEmptySet);
		return true;
	}

	uindex_t *t_limbs;
	if (!OXTMemoryNewArray(t_length, t_limbs))
		return false;

	if (!OXTStreamRead(stream, t_limbs, sizeof(uint32_t) * t_length))
	{
		OXTMemoryDeleteArray(t_limbs);
		return false;
	}

	// (OXT-Beyond: in the order of bytes that every other number has here)
	for (uint32_t i = 0; i < t_length; i++)
		t_limbs[i] = OXTSwapInt32NetworkToHost(t_limbs[i]);

	if (!OXTSetCreateWithLimbsAndRelease(t_limbs, t_length, r_set))
	{
		OXTMemoryDeleteArray(t_limbs);
		return false;
	}

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStreamReadValue(OXTStreamRef stream, OXTValueRef& r_value)
{
	uint8_t t_tag;
	if (!OXTStreamReadUInt8(stream, t_tag))
		return false;

	switch(t_tag)
	{
	case 0:
		r_value = OXTValueRetain(kOXTNull);
		return true;
	case 1:
		r_value = OXTValueRetain(kOXTTrue);
		return true;
	case 2:
		r_value = OXTValueRetain(kOXTFalse);
		return true;
	case 3:
	{
		int32_t t_int;
		if (!OXTStreamReadInt32(stream, t_int))
			break;
		OXTNumberRef t_value;
		if (OXTNumberCreateWithInteger(t_int, t_value))
			return r_value = t_value, true;
		break;
	}
	case 4:
	{
		OXTStringRef t_value;
		if (OXTStreamReadString(stream, t_value))
			return r_value = t_value, true;
		break;
	}
	case 5:
	{
		OXTNameRef t_value;
		if (OXTStreamReadName(stream, t_value))
			return r_value = t_value, true;
		break;
	}
	case 6:
	{
		OXTSetRef t_value;
		if (OXTStreamReadSet(stream, t_value))
			return r_value = t_value, true;
		break;
	}
	}

	return false;
}

////////////////////////////////////////////////////////////////////////////////

bool __OXTStreamInitialize(void)
{
	if (!OXTNamedCustomTypeInfoCreate(OXTNAME("livecode.lang.Stream"), kOXTNullTypeInfo, &kOXTStreamCustomValueCallbacks, kOXTStreamTypeInfo))
		return false;
	
    return true;
}

void __OXTStreamFinalize(void)
{
    OXTValueRelease(kOXTStreamTypeInfo);
}

////////////////////////////////////////////////////////////////////////////////
