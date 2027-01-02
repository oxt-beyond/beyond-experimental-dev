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
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "objectstream.h"
#include "variable.h"
#include "oxtio.h"

#include "exec-array-encode.h"
#include "exec-interface.h"

#include "stackfileformat.h"

////////////////////////////////////////////////////////////////////////////////

// The version that a script gives, for the arrayEncode function and for the stackFileVersion
// (exec-interface.h)
void OXTInterfaceStackFileVersionParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceStackFileVersion& r_version)
{
	uint4 major = 0, minor = 0, revision = 0, version = 0;
	uint4 count;
	// MW-2006-03-24: This should be snscanf - except it doesn't exist on BSD!!
	char *t_version;
	if (!OXTStringConvertToCString(p_input, t_version))
	{
		ctxt . Throw();
		return;
	}
    count = sscanf(t_version, "%d.%d.%d", &major, &minor, &revision);
    OXTMemoryDeleteArray(t_version);
	
	version = major * 1000 + minor * 100 + revision * 10;
	
	// MW-2012-03-04: [[ StackFile5500 ]] Allow versions up to 5500 to be set.
	// MW-2013-12-05: [[ UnicodeFileFormat ]] Allow versions up to 7000 to be set.
    // MW-2014-12-17: [[ Widgets ]] Allow versions up to 8000 to be set.
	if (count < 2 || version < kOXTStackFileFormatMinimumExportVersion || version > kOXTStackFileFormatCurrentVersion)
	{
		ctxt . LegacyThrow(EE_PROPERTY_STACKFILEBADVERSION);
		return;
	}
    
    r_version . version = version;
}

////////////////////////////////////////////////////////////////////////////////

void OXTArraysEvalArrayEncode(OXTExecContext& ctxt, OXTArrayRef p_array, OXTStringRef p_version, OXTDataRef& r_encoding)
{
	bool t_success;
	t_success = true;

	IO_handle t_stream_handle;
	t_stream_handle = nil;
	if (t_success)
	{
		t_stream_handle = OXTS_fakeopenwrite();
		if (t_stream_handle == nil)
			t_success = false;
	}

    // AL-2014-05-15: [[ Bug 12203 ]] Add version parameter to arrayEncode, to allow
    //  version 7.0 variant to preserve unicode. 
    // OXT-Beyond: the Parse sets no version when it throws
    OXTInterfaceStackFileVersion t_version;
    t_version . version = kOXTStackFileFormatCurrentVersion;
    if (p_version != nil)
        OXTInterfaceStackFileVersionParse(ctxt, p_version, t_version);
    
    // AL-2014-05-22: [[ Bug 12547 ]] Make arrayEncode encode in 7.0 format by default.
    bool t_legacy;
    t_legacy = p_version != nil && t_version . version < kOXTStackFileFormatVersion_7_0;
    
    if (t_legacy)
    {
        OXTObjectOutputStream *t_stream;
        t_stream = nil;
        if (t_success)
        {
            t_stream = new (nothrow) OXTObjectOutputStream(t_stream_handle);
            if (t_stream == nil)
                t_success = false;
        }
        
        if (t_success)
        {
            if (t_stream -> WriteU8(kOXTEncodedValueTypeLegacyArray) != IO_NORMAL)
                t_success = false;
        }
        
        if (t_success)
            if (OXTArraySaveToStreamLegacy(p_array, false, *t_stream) != IO_NORMAL)
                t_success = false;
        
        if (t_success)
            t_stream -> Flush(true);
        
        delete t_stream;
    }
    else
    {
        if (t_success)
            if (IO_write_uint1(kOXTEncodedValueTypeArray, t_stream_handle) != IO_NORMAL)
                t_success = false;
        
        if (t_success)
            if (IO_write_valueref_new(p_array, t_stream_handle) != IO_NORMAL)
                t_success = false;
    }
	
	//////////

	void *t_buffer;
	size_t t_length;
	t_buffer = nil;
	t_length = 0;
	if (OXTS_closetakingbuffer(t_stream_handle, t_buffer, t_length) != IO_NORMAL)
		t_success = false;

	if (t_success)
		t_success = OXTDataCreateWithBytes((const byte_t *)t_buffer, (uindex_t)t_length, r_encoding);

	free(t_buffer);

	if (t_success)
		return;

	ctxt . Throw();
}

void OXTArraysEvalArrayDecode(OXTExecContext& ctxt, OXTDataRef p_encoding, OXTArrayRef& r_array)
{
	bool t_success;
	t_success = true;

	IO_handle t_stream_handle;
	t_stream_handle = nil;
    if (t_success)
    {
        t_stream_handle = OXTS_fakeopen(OXTDataGetBytePtr(p_encoding), OXTDataGetLength(p_encoding));
		if (t_stream_handle == nil)
			t_success = false;
	}

    uint8_t t_type;
    t_type = kOXTEncodedValueTypeUndefined;
	if (t_success)
		if (IO_read_uint1(&t_type, t_stream_handle) != IO_NORMAL)
			t_success = false;
        
    // AL-2014-05-01: [[ Bug 11989 ]] If the type is 'empty' then just return the empty array.
	if (t_success && t_type == kOXTEncodedValueTypeEmpty)
    {
        OXTS_close(t_stream_handle);
        r_array = OXTValueRetain(kOXTEmptyArray);
        return;
    }
    
    // AL-2014-05-15: [[ Bug 12203 ]] Check initial byte for version 7.0 encoded array.
    bool t_legacy;
    t_legacy = t_type < kOXTEncodedValueTypeArray;

    OXTArrayRef t_array = nil;
	if (t_legacy)
    {
        if (t_success)
            t_success = OXTArrayCreateMutable(t_array);
        
        if (t_success)
            if (OXTS_putback(t_type, t_stream_handle) != IO_NORMAL)
                t_success = false;
        
        OXTObjectInputStream *t_stream;
        t_stream = nil;
        if (t_success)
        {
            t_stream = new (nothrow) OXTObjectInputStream(t_stream_handle, OXTDataGetLength(p_encoding), false);
            if (t_stream == nil)
                t_success = false;
        }
        
        if (t_success)
            if (t_stream -> ReadU8(t_type) != IO_NORMAL)
                t_success = false;
        
        if (t_success)
            if (OXTArrayLoadFromStreamLegacy(t_array, *t_stream) != IO_NORMAL)
                t_success = false;
        
        if (t_success)
        {
            if (!OXTArrayCopyAndRelease(t_array, t_array))
                t_success = false;
        }
        
        delete t_stream;
    }
    else
    {
        // OXT-Beyond: this can be any value, not only an array, when
        // arrayEncode did not make the bytes. OXTArrayDecode minds that.
        if (t_success)
            if (IO_read_valueref_new((OXTValueRef &)t_array, t_stream_handle) != IO_NORMAL)
                t_success = false;
    }
    
	OXTS_close(t_stream_handle);

	if (t_success)
	{
		r_array = t_array;
		return;
	}

	// OXT-Beyond: what was made before the bytes ended or were wrong
	if (t_array != nil)
		OXTValueRelease(t_array);

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////
