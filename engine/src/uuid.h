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

#ifndef __OXT_UUID__
#define __OXT_UUID__

#define kOXTUuidCStringLength 37
#define kOXTUuidStringLength 36

enum OXTUuidType
{
	kOXTUuidTypeUnknown,
	kOXTUuidTypeTime,
	kOXTUuidTypeDCE,
	kOXTUuidTypeMD5,
	kOXTUuidTypeRandom,
	kOXTUuidTypeSHA1,
};

struct OXTUuid
{
	uint32_t time_low;
	uint16_t time_mid;
	uint16_t time_hi_and_version;
	uint8_t clock_seq_hi_and_reserved;
	uint8_t clock_seq_low;
	uint8_t node[6];
};

// Generate a (random) type v4 UUID.
// This returns false if generation failed (due to lack of random bytes).
bool OXTUuidGenerateRandom(OXTUuid& r_uuid);

// Generate a (non-random) type v3 UUID using the given name and namespace
// id.
bool OXTUuidGenerateMD5(const OXTUuid& namespace_id, OXTStringRef name, OXTUuid& r_uuid);

// Generate a (non-random) type v4 UUID using the given name and namespace
// id.
bool OXTUuidGenerateSHA1(const OXTUuid& namespace_id, OXTStringRef name, OXTUuid& r_uuid);

// Convert a UUID to a string. The output buffer is expected to be at
// least 37 bytes long.
void OXTUuidToCString(const OXTUuid& uuid, char t_uuid_string[kOXTUuidCStringLength]);

// Convert a UUID from a string. Returns false if the string is not a valid
// uuid.
bool OXTUuidFromCString(const char *string, OXTUuid& r_uuid);

// Encode a UUID as a endian-invariant sequence of bytes.
void OXTUuidToBytes(const OXTUuid& uuid, uint8_t r_bytes[16]);

// Decode a UUID from an endian-invariant sequence of bytes.
void OXTUuidFromBytes(uint8_t bytes[16], OXTUuid& r_uuid);

#endif
