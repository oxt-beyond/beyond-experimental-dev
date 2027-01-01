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

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"


#include "handler.h"
#include "scriptpt.h"
#include "variable.h"
#include "statemnt.h"

#include "ide.h"
#include "deploy.h"
#include "capsule.h"
#include "md5.h"
#include "mode.h"
#include "license.h"

#include "deploysecurity.h"

#include <zlib.h>

////////////////////////////////////////////////////////////////////////////////

// This constant determines the maximum amount of data we put into the exe's
// project section before overflowing to an external file. It should be 4K -
// header size - magic size. i.e. Right now this is 4088. The intention here is
// that we don't create unnecessary padding. Block size in EXE's tends to be
// 4K. (Due to the fact that this is the 'natural' page size of many platforms).
#define kOXTDeployCapsuleSpillLimit 4088

// An OXTDeployCapsuleSection represents a section that will be written to a
// capsule.
struct OXTDeployCapsuleSection
{
	// We link the capsule sections into a linked list.
	OXTDeployCapsuleSection *next;

	// The type of section.
	OXTCapsuleSectionType type;

	// The length of the section.
	uint32_t length;

	// The data and/or file containing the data - if data is nil, then
	// data_file must not be and vice-versa.
	void *buffer;
	OXTDeployFileRef file;
};

// The state structure for the OXTDeployCapsule opaque type. At present this is
// simply just a linked list of OXTDeployCapsuleSection structures.
struct OXTDeployCapsule
{
	OXTDeployCapsuleSection *sections;
};

////////////////////////////////////////////////////////////////////////////////

static bool OXTDeployCapsuleSectionCreate(OXTCapsuleSectionType p_type, OXTDeployCapsuleSection*& r_self);
static void OXTDeployCapsuleSectionDestroy(OXTDeployCapsuleSection *self);

static bool OXTDeployCapsuleSectionCreate(OXTCapsuleSectionType p_type, OXTDeployCapsuleSection*& r_self)
{
	bool t_success;
	t_success = true;

	// Allocate the state structure
	OXTDeployCapsuleSection *self;
	self = nil;
	if (t_success)
		t_success = OXTMemoryNew(self);

	// If successful, initialize the state
	if (t_success)
	{
		self -> type = p_type;
		r_self = self;
	}
	else
		OXTDeployCapsuleSectionDestroy(self);
	
	return t_success;
}

static void OXTDeployCapsuleSectionDestroy(OXTDeployCapsuleSection *self)
{
	if (self == nil)
		return;

	// Delete the data
	OXTMemoryDeallocate(self -> buffer);

	// Delete the state
	OXTMemoryDelete(self);
}

typedef OXTAutoCustomPointer<OXTDeployCapsuleSection, OXTDeployCapsuleSectionDestroy> OXTDeployCapsuleSectionOwner;

// The capsule's list has the section from here
static void OXTDeployCapsuleAppend(OXTDeployCapsuleRef self, OXTDeployCapsuleSectionOwner& x_section)
{
	OXTDeployCapsuleSection *t_section;
	t_section = x_section . Release();
	OXTListPushBack(self -> sections, t_section);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTDeployCapsuleCreate(OXTDeployCapsuleRef& r_self)
{
	bool t_success;
	t_success = true;

	// Allocate the state structure (initialized to zero)
	OXTDeployCapsule *self;
	self = nil;
	if (t_success)
		t_success = OXTMemoryNew(self);

	// Process success
	if (t_success)
		r_self = self;
	
	return t_success;
}

void OXTDeployCapsuleDestroy(OXTDeployCapsuleRef self)
{
	if (self == nil)
		return;

	// Loop through all the sections and destroy them
	while(self -> sections != nil)
		OXTDeployCapsuleSectionDestroy(OXTListPopFront(self -> sections));

	// Delete the deploy capsule structure
	OXTMemoryDelete(self);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTDeployCapsuleDefine(OXTDeployCapsuleRef self, OXTCapsuleSectionType p_type, const void *p_data, uint32_t p_data_size)
{
	OXTAssert(self != nil);
	OXTAssert(p_data != nil || p_data_size == 0);

	// Allocate a new section structure, and its data segment, if needed
	OXTDeployCapsuleSectionOwner t_section;
	if (!OXTDeployCapsuleSectionCreate(p_type, &t_section) ||
		(p_data != nil && !OXTMemoryAllocateCopy(p_data, p_data_size, t_section -> buffer)))
		return false;
	t_section -> length = p_data_size;

	// Link into chain at end
	OXTDeployCapsuleAppend(self, t_section);
	return true;
}

bool OXTDeployCapsuleDefineString(OXTDeployCapsuleRef self, OXTCapsuleSectionType p_type, OXTStringRef p_string)
{
    OXTAutoStringRefAsCString t_auto_cstring;
    if (!t_auto_cstring . Lock(p_string))
        return OXTDeployThrow(kOXTDeployErrorNoMemory);
    return OXTDeployCapsuleDefine(self, p_type, *t_auto_cstring, OXTCStringLength(*t_auto_cstring) + 1);
}

bool OXTDeployCapsuleDefineFromFile(OXTDeployCapsuleRef self, OXTCapsuleSectionType p_type, OXTDeployFileRef p_file)
{
	OXTAssert(self != nil);
	OXTAssert(p_file != nil);

	// Allocate a new section, and measure the length of the file
	OXTDeployCapsuleSectionOwner t_section;
	if (!OXTDeployCapsuleSectionCreate(p_type, &t_section) ||
		!OXTDeployFileMeasure(p_file, t_section -> length))
		return false;

	// Link to the file
	t_section -> file = p_file;

	// Append to section list
	OXTDeployCapsuleAppend(self, t_section);
	return true;
}

bool OXTDeployCapsuleChecksum(OXTDeployCapsuleRef self)
{
	OXTAssert(self != nil);

	OXTDeployCapsuleSectionOwner t_section;
	if (!OXTDeployCapsuleSectionCreate(kOXTCapsuleSectionTypeDigest, &t_section))
		return false;

	OXTDeployCapsuleAppend(self, t_section);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// This holds state for a simple compressed data writing filter. The filter
// uses the zlib library to perform raw deflate. There is no need for anything
// beyong the raw level of compression since we know precisely what data we
// are expecting back *and* also digest/checksum the whole lot already.
//
struct OXTDeployCapsuleFilterState
{
	// The target output file
	OXTDeployFileRef file = nil;

	// The target split file
	OXTDeployFileRef spill_file = nil;

	// The initial offset into the output file
	uint32_t start_offset = 0;

	// The offset into the output file to write
	uint32_t offset = 0;

	// The offset into the spill file we are
	uint32_t spill_offset = 0;

	// The number of bytes we've written
	uint32_t amount = 0;

	// The md5 state for computing the digest as we go along
	md5_state_t md5_stream = {};

	// The input/output buffers in use by zlib
	OXTAutoArray<uint8_t> input;
	OXTAutoArray<uint8_t> output;

	// The zlib state
	z_stream stream = {};

	~OXTDeployCapsuleFilterState(void)
	{
		deflateEnd(&stream);
	}
};

static bool OXTDeployCapsuleFilterStart(OXTDeployCapsuleFilterState& self, OXTDeployFileRef p_output, OXTDeployFileRef p_spill_output, uint32_t p_offset)
{
	self . file = p_output;
	self . spill_file = p_spill_output;
	self . offset = p_offset;
	self . start_offset = p_offset;

	if (!self . input . New(65536) ||
		!self . output . New(65536))
		return false;

	// Initialize the md5 stream
	md5_init(&self . md5_stream);

	// Initialize the deflate stream
	int t_result;
	self . stream . next_in = self . input . Ptr();
	self . stream . avail_in = 0;
	self . stream . next_out = self . output . Ptr();
	self . stream . avail_out = self . output . Size();
	t_result = deflateInit2(&self . stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8,Z_DEFAULT_STRATEGY);
	if (t_result == Z_MEM_ERROR)
		return OXTDeployThrow(kOXTDeployErrorNoMemory);
	if (t_result != Z_OK)
		return OXTDeployThrow(kOXTDeployErrorBadCompress);

	return true;
}

// This method outputs the current buffer into the output file/split output file.
// If we are splitting output, then the following happens:
//   1) We fill up to the first 4K - header size in the output file
//   2) If we overflow this, we move the last 2K into the split file and continue
//      output there.
//   3) When we are done, we shift the last 2K of data back into the exe.
// If this is the last block of data to output, p_last will be true.
//
static bool OXTDeployCapsuleFilterOutput(OXTDeployCapsuleFilterState& self, bool p_last)
{
	// Compute the amount of data we have
	uint32_t t_amount;
	t_amount = self . stream . next_out - self . output . Ptr();

	// If we aren't splitting, this is easy
	if (self . spill_file == nil)
	{
		if (!OXTDeployFileWriteAt(self . file, self . output . Ptr(), t_amount, self . offset))
			return false;
	
		// Update the offset
		self . offset += t_amount;

		// Update the amount written
		self . amount += t_amount;
	}
	else
	{
		if (!OXTDeployFileWriteAt(self . spill_file, self . output . Ptr(), t_amount, self . spill_offset))
			return false;
		self . spill_offset += t_amount;
		self . amount += t_amount;
	}


	// Reset the stream
	self . stream . next_out = self . output . Ptr();
	self . stream . avail_out = self . output . Size();

	return true;
}

static bool OXTDeployCapsuleFilterFlush(OXTDeployCapsuleFilterState& self)
{
	// Now attempt to do the deflate
	int t_result;
	t_result = deflate(&self . stream, Z_NO_FLUSH);
	if (t_result == Z_STREAM_ERROR)
		return OXTDeployThrow(kOXTDeployErrorBadCompress);

	// First ensure we maximum space in the input buffer
	if (self . stream . next_in != self . input . Ptr())
	{
		memmove(self . input . Ptr(), self . stream . next_in, self . stream . avail_in);
		self . stream . next_in = self . input . Ptr();
	}

	// If a buf error occurred, we either need more space, or more input
	if (t_result == Z_BUF_ERROR)
	{
		// If the input buffer is not maxed out, return as we need more input
		if (self . stream . avail_in != self . input . Size())
			return true;

		// Otherwise, we must need a bigger input buffer, so extend it.
		if (!self . input . Extend(self . input . Size() * 2))
			return OXTDeployThrow(kOXTDeployErrorNoMemory);

		// Update the stream input pointer
		self . stream . next_in = self . input . Ptr();

		return true;
	}

	// Otherwise, first write out any produced output
	if (self . stream . avail_out != self . output . Size())
	{
		// Write out the data.
		if (!OXTDeployCapsuleFilterOutput(self, false))
			return false;
	}

	return true;
}

// How much of p_size bytes there is room for behind what the input buffer has
static uint32_t OXTDeployCapsuleFilterRoomFor(OXTDeployCapsuleFilterState& self, uint32_t p_size)
{
	size_t t_used;
	t_used = (self . stream . next_in - self . input . Ptr()) + self . stream . avail_in;
	return OXTMin(uint32_t(self . input . Size() - t_used), p_size);
}

static bool OXTDeployCapsuleFilterWrite(OXTDeployCapsuleFilterState& self, void *p_buffer, uint32_t p_size)
{
	// Loop until we have no more input to write
	while(p_size > 0)
	{
		// Fill the input buffer as much as we can
		uint32_t t_amount;
		t_amount = OXTDeployCapsuleFilterRoomFor(self, p_size);
		memcpy(self . stream . next_in + self . stream . avail_in, p_buffer, t_amount);

		// Mix in the new data into the MD5 stream.
		md5_append(&self . md5_stream, self . stream . next_in + self . stream . avail_in, t_amount);

		// Update the amount that is available
		self . stream . avail_in += t_amount;

		// Adjust the input buffer/size
		p_size -= t_amount;
		p_buffer = (uint8_t *)p_buffer + t_amount;

		// Attempt to flush the data
		if (!OXTDeployCapsuleFilterFlush(self))
			return false;
	}

	return true;
}

static bool OXTDeployCapsuleFilterWriteFile(OXTDeployCapsuleFilterState& self, OXTDeployFileRef p_file, uint32_t p_from, uint32_t p_size)
{
	while(p_size > 0)
	{
		uint32_t t_amount;
		t_amount = OXTDeployCapsuleFilterRoomFor(self, p_size);
		if (!OXTDeployFileReadAt(p_file, self . stream . next_in + self . stream . avail_in, t_amount, p_from))
			return false;

		// Mix in the new data into the MD5 stream.
		md5_append(&self . md5_stream, self . stream . next_in + self . stream . avail_in, t_amount);

		self . stream . avail_in += t_amount;

		p_size -= t_amount;
		p_from += t_amount;

		if (!OXTDeployCapsuleFilterFlush(self))
			return false;
	}

	return true;
}

static bool OXTDeployCapsuleFilterFinish(OXTDeployCapsuleFilterState& self, uint32_t& r_offset, md5_byte_t r_digest[16])
{
	if (deflate(&self . stream, Z_FINISH) != Z_STREAM_END)
		return OXTDeployThrow(kOXTDeployErrorBadCompress);

	// Write out any remaining data
	if (!OXTDeployCapsuleFilterOutput(self, true))
		return false;

	// Finish off the md5
	md5_finish(&self  . md5_stream, r_digest);

	r_offset = self . offset;

	return true;
}

bool OXTDeployCapsuleGenerate(OXTDeployCapsuleRef self, OXTDeployFileRef p_file, OXTDeployFileRef p_spill_file, uint32_t& x_offset)
{
	OXTAssert(self != nil);
	OXTAssert(p_file != nil);

	bool t_success;
	t_success = true;

	OXTDeployCapsuleFilterState t_filter;

	// Here we hold the number of bytes written before compression, and the starting file offset
	uint32_t t_generated;
	t_generated = 0;

	// Startup the filter
	if (t_success)
		t_success = OXTDeployCapsuleFilterStart(t_filter, p_file, p_spill_file, x_offset);

	// Loop through the sections, generating them as needed.
	if (t_success)
		for(OXTDeployCapsuleSection *t_section = self -> sections; t_section != nil && t_success; t_section = t_section -> next)
		{
			// If this is a digest section we generate the data and write
			if (t_section -> type == kOXTCapsuleSectionTypeDigest)
			{
				// Compute the digest
				md5_byte_t t_digest[16];
				md5_finish_copy(&t_filter . md5_stream, t_digest);

				// Now construct the header and write out
				uint32_t t_header;
				t_header = (kOXTCapsuleSectionTypeDigest << 24) | 16;
				OXTDeployByteSwap32(true, t_header);

				if (t_success)
					t_success = OXTDeployCapsuleFilterWrite(t_filter, &t_header, sizeof(uint32_t));
				if (t_success)
					t_success = OXTDeployCapsuleFilterWrite(t_filter, t_digest, 16);
				if (t_success)
					t_generated += sizeof(uint32_t) + 16;

				continue;
			}
			
			// This is a section for which data has been supplied so first write
			// out the header.
			if (t_section -> length >= 1 << 24 || (integer_t)t_section -> type >= 128)
			{
				// MW-2009-07-14: Probably best to make sure we fill the *right* indices in the
				//   header array :o)
				uint32_t t_header[2];
				t_header[0] = (1U << 31) | ((t_section -> type & 0x7f) << 24) | (t_section -> length & 0xffffff);
				t_header[1] = ((t_section -> type & 0x7fffff80) << 1) | (t_section -> length >> 24);
				OXTDeployByteSwapRecord(true, "ll", t_header, sizeof(t_header));
				t_success = OXTDeployCapsuleFilterWrite(t_filter, t_header, sizeof(t_header));
				if (t_success)
					t_generated += sizeof(t_header);
			}
			else
			{
				uint32_t t_header;
				t_header = ((t_section -> type & 0x7f) << 24) | (t_section -> length & 0xffffff);
				OXTDeployByteSwap32(true, t_header);
				t_success = OXTDeployCapsuleFilterWrite(t_filter, &t_header, sizeof(uint32_t));
				if (t_success)
					t_generated += sizeof(uint32_t);
			}

			// Now write out the data
			if (t_success)
			{
				if (t_section -> buffer != nil)
					t_success = OXTDeployCapsuleFilterWrite(t_filter, t_section -> buffer, t_section -> length);
				else if (t_section -> file != nil)
					t_success = OXTDeployCapsuleFilterWriteFile(t_filter, t_section -> file, 0, t_section -> length);

				if (t_success)
					t_generated += t_section -> length;
			}

			// Finally write out any necessary padding
			if (t_success && (t_generated & 3) != 0)
			{
				uint32_t t_zero;
				t_zero = 0;
				t_success = OXTDeployCapsuleFilterWrite(t_filter, &t_zero, 4 - (t_generated & 3));
				if (t_success)
					t_generated = (t_generated + 3) & ~3;
			}
		}

	// Now we've written out all the principal data, finish the filter
	uint32_t t_offset;
	md5_byte_t t_digest[16];
	if (t_success)
		t_success = OXTDeployCapsuleFilterFinish(t_filter, t_offset, t_digest);

	// Now actually run the masking
	if (t_success)
	{
		if (t_filter . spill_file == NULL)
			t_success = OXTDeploySecuritySecureStandalone(p_file, t_filter . start_offset, t_filter . amount, t_offset, t_digest);
		else
			t_success = OXTDeploySecuritySecureStandalone(t_filter . spill_file, 0, t_filter . amount, t_filter . spill_offset, t_digest);
	}

	// Return the new offset if successful
	if (t_success)
		x_offset = t_offset;

	return t_success;
}
