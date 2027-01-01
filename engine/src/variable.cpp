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
   Seth Morrow (2026), Emily-Elizabeth Howard (2026) and
   Stam Kapetanakis (2026); its Git history and CHANGELOG.md say what
   changed. */

#include "prefix.h"

#include "globdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "objdefs.h"
#include "oxtio.h"

#include "handler.h"
#include "hndlrlst.h"

#include "scriptpt.h"
#include "oxterror.h"
#include "scriptdebugger.h"
#include "oxtstring.h"
#include "scriptobject.h"
#include "osspec.h"
#include "variable.h"
#include "literal.h"
#include "nomemory.h"

#include <utility>

////////////////////////////////////////////////////////////////////////////////

bool OXTfastpaths = true;

// The environment is read once, as the engine starts, so that every script of
// a run is compiled alike
void OXTFastPathsInitialize(void)
{
    const char *t_fast_paths = getenv("OXT_FAST_PATHS");
    OXTfastpaths = t_fast_paths == nullptr || strcmp(t_fast_paths, "0") != 0;
}

////////////////////////////////////////////////////////////////////////////////

// The frame allocator keeps one free list per block size, for each thread.
// Sizes are rounded up to a multiple of kOXTFrameBlockGranularity; anything
// over kOXTFrameBlockMaxSize goes straight to the heap, as does a block freed
// when its list already holds kOXTFrameBlockListLimit bytes.
enum
{
    kOXTFrameBlockGranularity = 16,
    kOXTFrameBlockMaxSize = 256,
    kOXTFrameBlockListCount = kOXTFrameBlockMaxSize / kOXTFrameBlockGranularity,
    kOXTFrameBlockListLimit = 8192,
};

struct OXTFrameBlock
{
    OXTFrameBlock *next;
};

struct OXTFrameBlockList
{
    OXTFrameBlock *head;
    size_t count;
};

// Zero-initialised for each thread, so no set-up is needed.
static thread_local OXTFrameBlockList s_frame_blocks[kOXTFrameBlockListCount];

// A tool that watches the memory sees no use of a block while it waits here
// for the next frame. With one, each list counts as full from the start, so
// that a block goes back to the heap as it is freed.
void OXTFrameInitialize(void)
{
    if (!OXTMemoryIsWatched())
        return;
    
    for(size_t i = 0; i < kOXTFrameBlockListCount; i++)
        s_frame_blocks[i].count = kOXTFrameBlockListLimit;
}

void *OXTFrameAllocate(size_t p_size)
{
    if (p_size > kOXTFrameBlockMaxSize)
        return ::operator new(p_size, std::nothrow);
    
    // A request for no bytes still gets a distinct block.
    size_t t_index = p_size == 0 ? 0 : (p_size - 1) / kOXTFrameBlockGranularity;
    
    OXTFrameBlockList& t_list = s_frame_blocks[t_index];
    if (t_list.head != nullptr)
    {
        OXTFrameBlock *t_block = t_list.head;
        t_list.head = t_block->next;
        t_list.count -= 1;
        return t_block;
    }
    
    return ::operator new((t_index + 1) * kOXTFrameBlockGranularity, std::nothrow);
}

void OXTFrameDeallocate(void *p_block, size_t p_size)
{
    if (p_block == nullptr)
        return;
    
    if (p_size > kOXTFrameBlockMaxSize)
    {
        ::operator delete(p_block);
        return;
    }
    
    size_t t_index = p_size == 0 ? 0 : (p_size - 1) / kOXTFrameBlockGranularity;
    
    OXTFrameBlockList& t_list = s_frame_blocks[t_index];
    if ((t_list.count + 1) * (t_index + 1) * kOXTFrameBlockGranularity > kOXTFrameBlockListLimit)
    {
        ::operator delete(p_block);
        return;
    }
    
    OXTFrameBlock *t_block = static_cast<OXTFrameBlock *>(p_block);
    t_block->next = t_list.head;
    t_list.head = t_block;
    t_list.count += 1;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTVariable::createwithname(OXTNameRef p_name, OXTVariable*& r_var)
{
	OXTVariable *self;
	self = new (nothrow) OXTVariable;
	if (self == nil)
		return false;

    self->name.Reset(p_name);

	r_var = self;

	return true;
}

bool OXTVariable::createwithinit(OXTNameRef p_name, OXTValueRef p_init, OXTVariable*& r_var)
{
	OXTVariable *self;
	if (!createwithname(p_name, self))
		return false;
	
	// What setvalueref does for a variable with no keys, but for releasing
	// the value the variable had, which a new variable does not have. A
	// variable whose value cannot be copied is kept empty, as it was.
	OXTValueRef t_value;
	if (OXTValueCopy(p_init != nil ? p_init : p_name, t_value))
		OXTExecTypeSetValueRef(self -> value, t_value);
	
	// The unquoted literal: its value is its name (OXTHandler::exec)
	if (p_init == nil)
		self -> is_uql = true;
	
	r_var = self;
	return true;
}

bool OXTVariable::encode(void *&r_buffer, uindex_t& r_size)
{
    IO_handle t_stream;
    t_stream = OXTS_fakeopenwrite();
    if (t_stream == NULL)
        return false;

    IO_stat t_stat;

    if (value . type == kOXTExecValueTypeArrayRef)
    {
        t_stat = IO_write_uint1(kOXTEncodedValueTypeLegacyArray, t_stream);

        if (t_stat == IO_NORMAL)
            t_stat = OXTArraySaveToHandleLegacy(value . arrayref_value, t_stream);
    }
    else if (value . type == kOXTExecValueTypeDataRef)
    {
        t_stat = IO_write_uint1(kOXTEncodedValueTypeString, t_stream);
        if (t_stat == IO_NORMAL)
            t_stat = IO_write(OXTDataGetBytePtr(value . dataref_value), 1, OXTDataGetLength(value . dataref_value), t_stream);
    }
    else if (value . type == kOXTExecValueTypeStringRef)
    {
        t_stat = IO_write_uint1(kOXTEncodedValueTypeString, t_stream);
        if (t_stat == IO_NORMAL)
            t_stat = IO_write_stringref_legacy(value . stringref_value, t_stream, false);
    }
    else if (value . type == kOXTExecValueTypeNone)
    {
        t_stat = IO_write_uint1((uint1)kOXTEncodedValueTypeEmpty, t_stream);
    }
    else if (OXTExecTypeIsNumber(value . type))
    {
        double t_value = 0.0;
        if (value . type == kOXTExecValueTypeUInt)
            t_value = (double)value . uint_value;
        else if (value . type == kOXTExecValueTypeUInt)
            t_value = (double) value . int_value;
        else if (value . type == kOXTExecValueTypeUInt)
            t_value = (double) value . float_value;
        else if (value . type == kOXTExecValueTypeUInt)
            t_value = value . double_value;

        t_stat = IO_write_uint1((uint1)kOXTEncodedValueTypeNumber, t_stream);

        if (t_stat == IO_NORMAL)
            t_stat = IO_write_real8(t_value, t_stream);
    }
    else
        t_stat = IO_ERROR;

    if (t_stat == IO_NORMAL)
    {
        char *t_buffer;
        size_t t_length;
        t_stat = OXTS_closetakingbuffer(t_stream, (void*&)t_buffer, t_length);

        if (t_stat == IO_NORMAL)
        {
            r_buffer = t_buffer;
            r_size = (uindex_t)t_length;
        }
        else
            delete t_buffer;
    }
    else
        OXTS_close(t_stream);
    
    return t_stat == IO_NORMAL;
}

bool OXTVariable::decode(void *p_buffer, uindex_t p_size)
{
    IO_handle t_stream;
    t_stream = OXTS_fakeopen(p_buffer, p_size);
    if (t_stream == NULL)
        return false;

    IO_stat t_stat;

    uint8_t t_type;
    t_stat = IO_read_uint1((uint1*)&t_type, t_stream);
    if (t_stat == IO_NORMAL)
    {
        switch(t_type)
        {
        case kOXTEncodedValueTypeEmpty:
            clear();
        break;
        case kOXTEncodedValueTypeString:
        {
            OXTAutoStringRef t_value;
            t_stat = IO_read_stringref_legacy(&t_value, t_stream, false);

            if (t_stat == IO_NORMAL && !setvalueref(*t_value))
                t_stat = IO_ERROR;
        }
        break;
        case kOXTEncodedValueTypeNumber:
        {
            real8 t_value;
            t_stat = IO_read_real8(&t_value, t_stream);

            if (t_stat == IO_NORMAL)
                setnvalue(t_value);
        }
        break;
        case kOXTEncodedValueTypeLegacyArray:
        {
            OXTAutoArrayRef t_array;
			if (!OXTArrayCreateMutable(&t_array))
				t_stat = IO_ERROR;
				
			if (t_stat == IO_NORMAL)
            	t_stat = OXTArrayLoadFromHandleLegacy(*t_array, t_stream);

            if (t_stat == IO_NORMAL && !setvalueref(*t_array))
                t_stat = IO_ERROR;
        }
		break;
        default:
            t_stat = IO_ERROR;
        break;
        }
    }

    OXTS_close(t_stream);
    return t_stat == IO_NORMAL;
}

OXTVariable::~OXTVariable(void)
{
    OXTExecTypeRelease(value);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTVariable::isuql(void) const
{
	return is_uql;
}

void OXTVariable::clearuql(void)
{    
	if (!is_uql)
		return;
    
    // SN-2014-04-09 [[ Bug 12160 ]] Put after/before on an uninitialised, by-reference parameter inserts the variable's name in it
    // The content of a UQL value was not cleared when needed
    if (value . type == kOXTExecValueTypeNameRef && OXTNameIsEqualToCaseless(value . nameref_value, *name))
        clear();
    
	is_uql = false;
}

Boolean OXTVariable::isclear(void) const
{
    return value . type == kOXTExecValueTypeNone;
}

Boolean OXTVariable::isarray(void) const
{
	return value . type == kOXTExecValueTypeArrayRef;
}

Boolean OXTVariable::isempty(void) const
{
	if (value . nameref_value== kOXTEmptyName)
		return True;
	return value . type == kOXTExecValueTypeStringRef && OXTValueIsEmpty(value . stringref_value);
}

void OXTVariable::clear(Boolean p_delete_buffer)
{
    OXTExecTypeRelease(value);
    value . type = kOXTExecValueTypeNone;
}

// OXT-Beyond: see variable.h
void OXTVariable::exchangevalue(OXTExecValue& x_value)
{
    OXTExecValue t_value = value;
    value = x_value;
    x_value = t_value;
}

Exec_stat OXTVariable::sets(const OXTString& p_string)
{
	copysvalue(p_string);
	return ES_NORMAL;
}

void OXTVariable::copysvalue(const OXTString& p_string)
{
	OXTStringRef t_string;
	if (OXTStringCreateWithNativeChars((const char_t *)p_string . getstring(), p_string . getlength(), t_string))
	{
        OXTExecTypeRelease(value);
        value . type = kOXTExecValueTypeStringRef;
		value . stringref_value = t_string;
		return;
	}
}

void OXTVariable::grab(char *p_buffer, uint32_t p_length)
{
	copysvalue(OXTString(p_buffer, p_length));
	free(p_buffer);
}

void OXTVariable::setnvalue(real8 p_number)
{
	OXTExecTypeRelease(value);
	value . type = kOXTExecValueTypeDouble;
    value . double_value = p_number;
}

// OXT-Beyond: whether a variable could be changed. If there was no memory for that, it is as it was,
// and the script is told so once the statement is over: not all of those who change one look at
// what comes back.
static bool is_changed(bool p_is_done)
{
    OXTOrTellIfNoMemory(p_is_done);
    return p_is_done;
}

bool OXTVariable::setvalueref(OXTValueRef p_value)
{
	return setvalueref({}, false, p_value);
}

bool OXTVariable::setvalueref(OXTSpan<OXTNameRef> p_path, bool p_case_sensitive, OXTValueRef p_value)
{
	if (p_path.empty())
	{
		OXTValueRef t_new_value;
		if (!OXTValueCopy(p_value, t_new_value))
			return is_changed(false);
        
		OXTExecTypeRelease(value);
		OXTExecTypeSetValueRef(value, t_new_value);
		return true;
	}

    OXTAutoValueRef t_copied_value;
    return is_changed(converttomutablearray() &&
                      OXTValueCopy(p_value, &t_copied_value) &&
                      OXTArrayStoreValueOnPath(value . arrayref_value, p_case_sensitive, p_path, *t_copied_value));
}

OXTValueRef OXTVariable::getvalueref(void)
{
	if (!is_uql)
    {
        if (!OXTExecTypeIsValueRef(value . type))
        {
            OXTExecContext ctxt(nil, nil, nil);
            OXTExecTypeConvertAndReleaseAlways(ctxt, value . type, &value, kOXTExecValueTypeValueRef, &value);
            OXTMust(!ctxt . HasError());
            // SN-2014-07-28: [[ Bug 12937 ]] The value stored is now a valueRef
            value . type = kOXTExecValueTypeValueRef;
        }
        
        return value . valueref_value;
    }
	return *name;
}

OXTValueRef OXTVariable::getvalueref(OXTSpan<OXTNameRef> p_path, bool p_case_sensitive)
{
	if (p_path.empty())
		return getvalueref();

	OXTValueRef t_value;
	if (value . type == kOXTExecValueTypeArrayRef &&
            OXTArrayFetchValueOnPath(value . arrayref_value, p_case_sensitive, p_path, t_value))
		return t_value;

	return kOXTEmptyString;
}

OXTExecValue OXTVariable::getexecvalue(void)
{
    return value;
}

bool OXTVariable::copyasvalueref(OXTValueRef& r_value)
{
    return copyasvalueref({}, false, r_value);
}

bool OXTVariable::copyasvalueref(OXTSpan<OXTNameRef> p_path, bool p_case_sensitive, OXTValueRef& r_value)
{
    return OXTValueCopy(getvalueref(p_path, p_case_sensitive), r_value);
}

bool OXTVariable::eval(OXTExecContext& ctxt, OXTValueRef& r_value)
{
    return eval(ctxt, {}, r_value);
}

bool OXTVariable::eval(OXTExecContext& ctxt, OXTSpan<OXTNameRef> p_path, OXTValueRef& r_value)
{
    return copyasvalueref(p_path, ctxt . GetCaseSensitive(), r_value);
}

bool OXTVariable::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    return OXTExecTypeCopy(value, r_value);
}

bool OXTVariable::eval_ctxt(OXTExecContext& ctxt, OXTSpan<OXTNameRef> p_path, OXTExecValue& r_value)
{
    if (p_path.empty())
        return eval_ctxt(ctxt, r_value);
    
    if (copyasvalueref(p_path, ctxt . GetCaseSensitive(), r_value . valueref_value))
    {
        r_value . type = kOXTExecValueTypeValueRef;
        return true;
    }
    return false;
}

bool OXTVariable::set(OXTExecContext& ctxt, OXTValueRef p_value, OXTVariableSettingStyle p_setting)
{
    return set(ctxt, p_value, {}, p_setting);
}

bool OXTVariable::set(OXTExecContext& ctxt, OXTValueRef p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting)
{
    if (p_setting != kOXTVariableSetInto)
        return modify(ctxt, p_value, p_path, p_setting);
    
    if (setvalueref(p_path, ctxt . GetCaseSensitive(), p_value))
    {
        synchronize(ctxt, true);
        return true;
    }
    
    return false;
}

bool OXTVariable::give_value(OXTExecContext& ctxt, OXTExecValue p_value, OXTVariableSettingStyle p_setting)
{
    if (p_setting != kOXTVariableSetInto)
        return modify_ctxt(ctxt, p_value, p_setting);
    
    if (OXTExecTypeIsValueRef(p_value . type))
    {
        bool t_success = setvalueref(p_value . valueref_value);
        OXTValueRelease(p_value . valueref_value);
        if (!t_success)
            return false;
    }
    else
    {
        OXTExecTypeRelease(value);
        value = p_value;
    }
    
    // SN-2014-09-18 [[ Bug 13453 ]] give_value should notify the debugger about it
    synchronize(ctxt, true);
    return true;
}

bool OXTVariable::give_value(OXTExecContext& ctxt, OXTExecValue p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting)
{
    if (p_setting != kOXTVariableSetInto)
        return modify_ctxt(ctxt, p_value, p_path, p_setting);
    
    if (p_path.empty())
        return give_value(ctxt, p_value, p_setting);
    
    OXTAutoValueRef t_value;
    OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeValueRef, &(&t_value));
    
    if (!ctxt . HasError() && setvalueref(p_path, ctxt . GetCaseSensitive(), *t_value))
    {
        synchronize(ctxt, true);
        return true;
    }
    
    return false;
}

bool OXTVariable::can_become_data(OXTExecContext& ctxt, OXTSpan<OXTNameRef> p_path)
{
    OXTValueRef t_current_value;
    t_current_value = nil;
 
    if (p_path.empty())
    {
        // If we are already data, then we can stay data
        if (value . type == kOXTExecValueTypeDataRef)
            return true;
        
        // If we are anything other than a value, we can always convert to data safely
        if (!OXTExecTypeIsValueRef(value . type))
            return true;
        
        // Otherwise, check the value ref
        t_current_value = value . valueref_value;
    }
    else
        t_current_value = getvalueref(p_path, ctxt . GetCaseSensitive());
    
    // The only values that cannot convert losslessly to data are strings or names that contain non-native characters
    if (OXTValueGetTypeCode(t_current_value) == kOXTValueTypeCodeString)
        return OXTStringIsNative((OXTStringRef)t_current_value);
    
    if (OXTValueGetTypeCode(t_current_value) == kOXTValueTypeCodeName)
        return OXTStringIsNative(OXTNameGetString((OXTNameRef)t_current_value));
    
    return true;
}

bool OXTVariable::modify(OXTExecContext& ctxt, OXTValueRef p_value, OXTVariableSettingStyle p_setting)
{
	return modify(ctxt, p_value, {}, p_setting);
}

// OXT-Beyond: Something could not be put before or after a value. When that is
// for want of memory, or because the whole would be longer than a text or data
// can be, the script is told, as it is by "&" (OXTStringsEvalConcatenate). It
// went on without a word, and with a text that lacked a piece.
static bool modify_failed(OXTExecContext& ctxt)
{
    if (!ctxt . HasError() && OXTErrorIsPending())
    {
        OXTErrorReset();
        ctxt . LegacyThrow(EE_NO_MEMORY);
    }
    return false;
}

bool OXTVariable::modify_data(OXTExecContext& ctxt, OXTDataRef p_data, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting)
{    
	if (p_path.empty())
	{
        if (!converttomutabledata(ctxt))
            return false;
        
        bool t_success = false;
        // SN-2014-04-11 [[ FasterVariable ]] now chose between appending or prepending
        if (p_setting == kOXTVariableSetAfter)
            t_success = OXTDataAppend(value . dataref_value, p_data);
        else if (p_setting == kOXTVariableSetBefore)
            t_success = OXTDataPrepend(value . dataref_value, p_data);
        
        if (!t_success)
			return modify_failed(ctxt);
        
        synchronize(ctxt, true);
        
		return true;
	}
    
	OXTValueRef t_current_value;
	t_current_value = getvalueref(p_path, ctxt . GetCaseSensitive());

    OXTDataRef t_value_as_data;
    t_value_as_data = nil;
	if (!ctxt . ConvertToData(t_current_value, t_value_as_data))
		return false;

	// OXT-Beyond: an element that holds data lets go of it while it is
	// added to, so that the data is this one's alone and grows where it is
	// (see modify_string)
	bool t_handed_over = false;
	if (OXTValueGetTypeCode(t_current_value) == kOXTValueTypeCodeData)
	{
		if (!setvalueref(p_path, ctxt . GetCaseSensitive(), kOXTEmptyData))
		{
			OXTValueRelease(t_value_as_data);
			return false;
		}
		t_handed_over = true;
	}

    // SN-2014-04-11 [[ FasterVariable ]] now chose between appending or prepending
	if (OXTDataMutableCopyAndRelease(t_value_as_data, t_value_as_data) &&
		((p_setting == kOXTVariableSetAfter && OXTDataAppend(t_value_as_data, p_data)) ||
         (p_setting == kOXTVariableSetBefore && OXTDataPrepend(t_value_as_data, p_data))) &&
		setvalueref(p_path, ctxt . GetCaseSensitive(), t_value_as_data))
	{
		OXTValueRelease(t_value_as_data);
        synchronize(ctxt, true);
		return true;
	}
    
	// The element gets its data back (an append that fails, for want of
	// memory, leaves it as it was)
	if (t_handed_over)
		setvalueref(p_path, ctxt . GetCaseSensitive(), t_value_as_data);
	OXTValueRelease(t_value_as_data);
	return modify_failed(ctxt);
}

bool OXTVariable::modify_string(OXTExecContext& ctxt, OXTStringRef p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting)
{
    if (p_path.empty())
    {
        if (!converttomutablestring(ctxt))
            return false;
        
        bool t_success = false;
        // SN-2014-04-11 [[ FasterVariable ]] now chose between appending or prepending
        // The value is now a stringref
        if (p_setting == kOXTVariableSetAfter)
            t_success = OXTStringAppend(value . stringref_value, p_value);
        else if (p_setting == kOXTVariableSetBefore)
            t_success = OXTStringPrepend(value . stringref_value, p_value);
        
        if (!t_success)
            return modify_failed(ctxt);
        
        synchronize(ctxt, true);
        
        return true;
    }
    
    OXTValueRef t_current_value;
    t_current_value = getvalueref(p_path, ctxt . GetCaseSensitive());
    
    OXTStringRef t_current_value_as_string;
    t_current_value_as_string = nil;
    if (!ctxt . ConvertToString(t_current_value, t_current_value_as_string))
        return false;
    
    // OXT-Beyond: an element that holds a string lets go of it while it is
    // added to. The string was shared by the element and this, so making it
    // changeable copied it whole, and "put x after tArray[k]" took as long
    // as the element was long: a buffer built in an array's element from
    // many pieces took the square of its length (64 MB in 1,024 pieces, 15
    // seconds; in a variable, 50 ms). Now this has the only reference, the
    // string grows where it is, and it goes back into the element. Nothing
    // runs in between, so no script sees the element empty. Only a string
    // already there is handed over: then the string this holds is that
    // very string, and a failure can put it back as it was. Anything else
    // (no element, a number, a name, data) becomes a new string here,
    // which is this one's alone already.
    bool t_handed_over = false;
    if (OXTValueGetTypeCode(t_current_value) == kOXTValueTypeCodeString &&
        t_current_value != kOXTEmptyString)
    {
        if (!setvalueref(p_path, ctxt . GetCaseSensitive(), kOXTEmptyString))
        {
            OXTValueRelease(t_current_value_as_string);
            return false;
        }
        t_handed_over = true;
    }
    
    // SN-2014-04-11 [[ FasterVariable ]] now chose between appending or prepending
    if (OXTStringMutableCopyAndRelease(t_current_value_as_string, t_current_value_as_string) &&
        ((p_setting == kOXTVariableSetAfter && OXTStringAppend(t_current_value_as_string, p_value)) ||
         (p_setting == kOXTVariableSetBefore && OXTStringPrepend(t_current_value_as_string, p_value))) &&
        setvalueref(p_path, ctxt . GetCaseSensitive(), t_current_value_as_string))
    {
        OXTValueRelease(t_current_value_as_string);
        synchronize(ctxt, true);
        return true;
    }
    
    // The element gets its string back (an append that fails, for want of
    // memory, leaves it as it was)
    if (t_handed_over)
        setvalueref(p_path, ctxt . GetCaseSensitive(), t_current_value_as_string);
    OXTValueRelease(t_current_value_as_string);
    return modify_failed(ctxt);
}

bool OXTVariable::modify(OXTExecContext& ctxt, OXTValueRef p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting)
{
    if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeData && can_become_data(ctxt, p_path))
        return modify_data(ctxt, (OXTDataRef)p_value, p_path, p_setting);

    OXTAutoStringRef t_value;
    if (!ctxt . ConvertToString(p_value, &t_value))
        return false;
    
    return modify_string(ctxt, *t_value, p_path, p_setting);
}

bool OXTVariable::modify_ctxt(OXTExecContext& ctxt, OXTExecValue p_value, OXTVariableSettingStyle p_setting)
{
	return modify_ctxt(ctxt, p_value, {}, p_setting);
}

bool OXTVariable::modify_ctxt(OXTExecContext& ctxt, OXTExecValue p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting)
{
    if (OXTExecTypeIsValueRef(p_value.type) &&
        OXTValueGetTypeCode(p_value.valueref_value) == kOXTValueTypeCodeData)
    {
        if (can_become_data(ctxt, p_path))
        {
            // AL-2014-11-20: In this codepath, we are taking the value rather than retaining, so make sure the DataRef is released.
            OXTAutoDataRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeDataRef, &(&t_value));
            return modify_data(ctxt, *t_value, p_path, p_setting);
        }
    }
    
    OXTAutoStringRef t_value;
    OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_value));
    
    if (ctxt . HasError())
        return ctxt . IgnoreLastError(), false;
    
    return modify_string(ctxt, *t_value, p_path, p_setting);
}

bool OXTVariable::replace(OXTExecContext& ctxt, OXTValueRef p_replacement, OXTRange p_range)
{
    return replace(ctxt, p_replacement, p_range, {});
}

bool OXTVariable::replace_data(OXTExecContext& ctxt, OXTDataRef p_replacement, OXTRange p_range, OXTSpan<OXTNameRef> p_path)
{
    if (p_path.empty())
    {
        if (!converttomutabledata(ctxt))
            return false;
            
        // We are now sure to have a dataref in our ExecValue
        if (!is_changed(OXTDataReplace(value . dataref_value, p_range, (OXTDataRef)p_replacement)))
            return false;
        
        synchronize(ctxt, true);
        
        return true;
    }
    
    OXTValueRef t_current_value;
    t_current_value = getvalueref(p_path, ctxt . GetCaseSensitive());
    
    OXTDataRef t_current_value_as_data;
    t_current_value_as_data = nil;
        
    if (ctxt . ConvertToData(t_current_value, t_current_value_as_data) &&
        OXTDataMutableCopyAndRelease(t_current_value_as_data, t_current_value_as_data) &&
        OXTDataReplace(t_current_value_as_data, p_range, (OXTDataRef)p_replacement) &&
        setvalueref(p_path, ctxt . GetCaseSensitive(), t_current_value_as_data))
    {
        OXTValueRelease(t_current_value_as_data);
        synchronize(ctxt, true);
        return true;
    }
        
    OXTValueRelease(t_current_value_as_data);
    return is_changed(false);
}

bool OXTVariable::replace_string(OXTExecContext& ctxt, OXTStringRef p_replacement, OXTRange p_range, OXTSpan<OXTNameRef> p_path)
{
    if (p_path.empty())
    {
        if (!converttomutablestring(ctxt))
            return false;
        
        // We are now sure to have a stringref in our ExecValue
        if (!is_changed(OXTStringReplace(value . stringref_value, p_range, p_replacement)))
            return false;
        
        synchronize(ctxt, true);
        
        return true;
    }
    
    OXTValueRef t_current_value;
    t_current_value = getvalueref(p_path, ctxt . GetCaseSensitive());
    
    OXTStringRef t_current_value_as_string;
    t_current_value_as_string = nil;
    // SN-2014-04-11 [[ FasterVariable ]] now chose between appending or prepending
    if (ctxt . ConvertToString(t_current_value, t_current_value_as_string) &&
        OXTStringMutableCopyAndRelease(t_current_value_as_string, t_current_value_as_string) &&
        OXTStringReplace(t_current_value_as_string, p_range, p_replacement) &&
        setvalueref(p_path, ctxt . GetCaseSensitive(), t_current_value_as_string))
    {
        OXTValueRelease(t_current_value_as_string);
        synchronize(ctxt, true);
        return true;
    }
    
    OXTValueRelease(t_current_value_as_string);
    return is_changed(false);
}

bool OXTVariable::replace(OXTExecContext& ctxt, OXTValueRef p_replacement, OXTRange p_range, OXTSpan<OXTNameRef> p_path)
{
    if (OXTValueGetTypeCode(p_replacement) == kOXTValueTypeCodeData && can_become_data(ctxt, p_path))
        return replace_data(ctxt, (OXTDataRef)p_replacement, p_range, p_path);
    
    OXTAutoStringRef t_replacement;
    if (!ctxt . ConvertToString(p_replacement, &t_replacement))
        return false;
    
    return replace_string(ctxt, *t_replacement, p_range, p_path);
}

bool OXTVariable::deleterange(OXTExecContext& ctxt, OXTRange p_range, OXTSpan<OXTNameRef> p_path)
{
    if (OXTValueGetTypeCode(getvalueref(p_path, ctxt . GetCaseSensitive())) == kOXTValueTypeCodeData)
        return replace_data(ctxt, kOXTEmptyData, p_range, p_path);
    
    return replace_string(ctxt, kOXTEmptyString, p_range, p_path);
}

bool OXTVariable::remove(OXTExecContext& ctxt)
{
	return remove(ctxt, {});
}

bool OXTVariable::remove(OXTExecContext& ctxt, OXTSpan<OXTNameRef> p_path)
{
	if (p_path.empty())
	{
		clear();
		
		if (is_env)
		{
            OXTStringRef t_name_string = OXTNameGetString(*name);
			if (!isdigit(OXTStringGetNativeCharAtIndex(t_name_string, 1)) && OXTStringGetNativeCharAtIndex(t_name_string, 1) != '#')
			{
				OXTAutoStringRef t_env;
				OXTMust(OXTStringCopySubstring(OXTNameGetString(*name), OXTRangeMake(1, OXTStringGetLength(t_name_string)), &t_env));
				OXTS_unsetenv(*t_env);
			}
		}
	}
    
	if (value . type != kOXTExecValueTypeArrayRef)
		return true;
    
	if (!is_changed(converttomutablearray()))
		return false;
    
	// (It also fails where there is nothing to remove, which is no error)
	OXTOrTellIfNoMemory(OXTArrayRemoveValueOnPath(value . arrayref_value, ctxt . GetCaseSensitive(), p_path));
	return true;
}


bool OXTVariable::converttomutablearray(void)
{
	if (value . type == kOXTExecValueTypeArrayRef)
	{
        if (!OXTArrayIsMutable(value . arrayref_value))
        {
            OXTArrayRef t_array;
            if (!OXTArrayMutableCopyAndRelease(value . arrayref_value, t_array))
                return false;
            value . arrayref_value = t_array;
        }
	}
	else
	{
		OXTArrayRef t_array;
		if (!OXTArrayCreateMutable(t_array))
			return false;
		OXTExecTypeRelease(value);
		OXTExecTypeSetValueRef(value, t_array);
	}

	return true;
}

bool OXTVariable::converttomutablestring(OXTExecContext& ctxt)
{
	if (value . type != kOXTExecValueTypeStringRef)
	{
		OXTStringRef t_string = nil;
        
        // If we have nothing stored, we don't try to convert - but we may need to release kOXTNull in case it has been stored
        if (value . type == kOXTExecValueTypeDataRef)
        {
            // (Data stays what it is if there is no memory for a text that long)
            if (!ctxt . ConvertToString(value . dataref_value, t_string))
                return is_changed(false);
            OXTExecTypeRelease(value);
        }
        else if (value . type != kOXTExecValueTypeNone)
        {
            OXTExecTypeConvertAndReleaseAlways(ctxt, value . type, &value, kOXTExecValueTypeStringRef, &t_string);
            value = OXTExecValue();
        }
        else
            OXTExecTypeRelease(value);
        
        if (t_string == nil || ctxt . HasError())
        {
            OXTStringRef t_mutable_string;
            ctxt . IgnoreLastError();
            if (OXTStringCreateMutable(0, t_mutable_string))
            {
                OXTExecTypeRelease(value);
                OXTExecTypeSetValueRef(value, t_mutable_string);
                return true;
            }
            
            return false;
        }
        else
        {
            OXTExecTypeSetValueRef(value, t_string);
        }
	}
    
    if (!OXTStringIsMutable(value . stringref_value))
    {
        OXTStringRef t_mutable_string;
        if (OXTStringMutableCopyAndRelease(value . stringref_value, t_mutable_string))
        {
            value . stringref_value = t_mutable_string;
            return true;
        }
        return is_changed(false);
    }
    return true;
}

bool OXTVariable::converttomutabledata(OXTExecContext& ctxt)
{
	if (value . type != kOXTExecValueTypeDataRef)
	{
		OXTAutoStringRef t_string;
        
        // If we have nothing stored, we don't try to convert - but we may need to release kOXTNull in case it has been stored
        if (value . type != kOXTExecValueTypeNone)
        {
            OXTExecTypeConvertAndReleaseAlways(ctxt, value . type, &value, kOXTExecValueTypeStringRef, &(&t_string));
            value = OXTExecValue();
        }
        else
            OXTExecTypeRelease(value);
        
        if (*t_string == nil || ctxt . HasError())
        {
            OXTDataRef t_mutable_data;
            ctxt . IgnoreLastError();
            if (OXTDataCreateMutable(0, t_mutable_data))
            {
                OXTExecTypeRelease(value);
                OXTExecTypeSetValueRef(value, t_mutable_data);
                return true;
            }
            
            return false;
        }
        else
        {
            OXTDataRef t_data;
            if (!ctxt . ConvertToData(*t_string, t_data))
            {
                // (The text stays if there is no memory for its data)
                OXTExecTypeSetValueRef(value, t_string . Take());
                return is_changed(false);
            }
            
            OXTExecTypeSetValueRef(value, t_data);
        }
	}
    
    if (!OXTDataIsMutable(value . dataref_value))
    {
        OXTDataRef t_mutable_data;
        if (OXTDataMutableCopyAndRelease(value . dataref_value, t_mutable_data))
        {
            value . dataref_value = t_mutable_data;
            return true;
        }
        return is_changed(false);
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////

static OXTVariable *s_globals;
static OXTVariable *s_message_box;
static OXTVariable *s_each;

void OXTGlobalVariablesInitialize(void)
{
	s_globals = nil;
	s_message_box = nil;
	s_each = nil;
}

void OXTGlobalVariablesFinalize(void)
{
	OXTGlobalVariablesDeleteNewerThan(nil);
	s_message_box = nil;
	s_each = nil;
}

bool OXTGlobalVariablesOpen(void)
{
	if (!OXTVariable::ensureglobal(OXTN_msg, s_message_box))
		return false;
	s_message_box -> setmsg();

	return OXTVariable::ensureglobal(OXTN_each, s_each);
}

OXTVariable *OXTGlobalVariablesGetNewest(void)
{
	return s_globals;
}

void OXTGlobalVariablesAdd(OXTVariable *p_variable)
{
	p_variable -> setnext(s_globals);
	s_globals = p_variable;
}

void OXTGlobalVariablesDeleteNewerThan(OXTVariable *p_variable)
{
	while (s_globals != p_variable && s_globals != nil)
	{
		OXTVariable *t_global = s_globals;
		s_globals = t_global -> getnext();
		delete t_global;
	}
}

OXTVariable *OXTGlobalVariablesGetMessageBox(void)
{
	return s_message_box;
}

OXTVariable *OXTGlobalVariablesGetEach(void)
{
	return s_each;
}

OXTVariable *OXTVariable::lookupglobal_cstring(const char *p_name)
{
    OXTAutoStringRef t_string;
    OXTMust(OXTStringCreateWithCString(p_name, &t_string));

	// If we can't find an existing name, then there can be no global with
	// name 'p_name'.
	OXTNameRef t_name;
	t_name = OXTNameLookupCaseless(*t_string);
	if (t_name == nil)
		return nil;

	// The name is in use, so check to see if there is a global using it.
	return lookupglobal(t_name);
}

OXTVariable *OXTVariable::lookupglobal(OXTNameRef p_name)
{
	// See if the global already exists.
	for (OXTVariable *t_var = s_globals; t_var != nil; t_var = t_var -> next)
		if (t_var -> hasname(p_name))
			return t_var;

	return nil;
}

bool OXTVariable::ensureglobal(OXTNameRef p_name, OXTVariable*& r_var)
{
	// First check to see if the global variable already exists
	OXTVariable *t_var;
	t_var = lookupglobal(p_name);
	if (t_var != nil)
	{
		r_var = t_var;
		return true;
	}

	// Didn't find one, so create a shiny new one!
	OXTVariable *t_new_global;
	if (!createwithname(p_name, t_new_global))
		return false;

	if (OXTStringGetNativeCharAtIndex(OXTNameGetString(p_name), 0) == '$')
    {
        OXTAutoStringRef t_env;
        OXTMust(OXTStringCopySubstring(OXTNameGetString(p_name),
                                       OXTRangeMake(1, OXTStringGetLength(OXTNameGetString(p_name))),
                                       &t_env));
            
        OXTAutoStringRef t_value;
        if (OXTS_getenv(*t_env, &t_value))
            t_new_global -> setvalueref(*t_value);

        t_new_global -> is_env = true;
    }

	t_new_global -> is_global = true;

	OXTGlobalVariablesAdd(t_new_global);

	r_var = t_new_global;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: synchronize (variable.h) calls this only for a variable that
// may have something to bring up to date, after the same test as below.
void OXTVariable::dosynchronize(OXTExecContext& ctxt, bool p_notify)
{
    // Nearly every variable is neither an environment variable nor the
    // message box, and is not being watched by the debugger, so there is
    // nothing to bring up to date.
    if (!is_env && !is_msg && !(p_notify && OXTScriptDebugger::IsWatching()))
        return;
    
    OXTExecValue t_value;
    OXTAutoStringRef t_stringref_value;
	if (is_env)
	{
        OXTStringRef t_name_string = OXTNameGetString(*name);
		if (!isdigit(OXTStringGetNativeCharAtIndex(t_name_string, 1)) && OXTStringGetNativeCharAtIndex(t_name_string, 1) != '#')
		{
            if (!is_changed(OXTExecTypeCopy(value, t_value)))
                return;
            OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeStringRef, &(&t_stringref_value));
            if (!ctxt . HasError())
            {
                OXTAutoStringRef t_env;
				OXTMust(OXTStringCopySubstring(OXTNameGetString(*name), OXTRangeMake(1, OXTStringGetLength(OXTNameGetString(*name))), &t_env));
				OXTS_setenv(*t_env, *t_stringref_value);
            }
		}
	}
	else if (is_msg)
    {
        if (!is_changed(OXTExecTypeCopy(value, t_value)))
            return;
        OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeStringRef, &(&t_stringref_value));
        if (!ctxt . HasError())
            OXTB_setmsg(ctxt, *t_stringref_value);
	}
    
	if (p_notify && OXTScriptDebugger::IsWatching())
		OXTB_variablechanged(ctxt, *name, is_global, value);
}

OXTVarref *OXTVariable::newvarref(void)
{
	if (!is_deferred)
		return new OXTVarref(this);

	return new OXTDeferredVarref(this);
}

////////////////////////////////////////////////////////////////////////////////

OXTContainer *OXTContainer::createarray(uindex_t p_count)
{
    // Always ask for room for at least one container, so that there is valid
    // storage to refer to even when a call has no container arguments.
    size_t t_size = (p_count != 0 ? p_count : 1) * sizeof(OXTContainer);
    OXTAssert(t_size >= sizeof(OXTContainer));
    void *t_storage = OXTFrameAllocate(t_size);
    if (t_storage == nullptr)
        return nullptr;
    
    OXTContainer *t_containers = static_cast<OXTContainer *>(t_storage);
    for(uindex_t i = 0; i < p_count; i++)
        ::new (static_cast<void *>(&t_containers[i])) OXTContainer;
    
    return t_containers;
}

void OXTContainer::destroyarray(OXTContainer *p_containers, uindex_t p_count)
{
    if (p_containers == nullptr)
        return;
    
    for(uindex_t i = p_count; i > 0; i--)
        p_containers[i - 1].~OXTContainer();
    
    OXTFrameDeallocate(p_containers, (p_count != 0 ? p_count : 1) * sizeof(OXTContainer));
}

OXTContainer::~OXTContainer(void)
{
    /* If the path_length < 6, then use fallthrough to release each element
     * explicitly. This should compile to a 'jump' followed by straight thru
     * execution on most archs. */
    switch(m_path_length)
    {
    case 6:
        OXTValueRelease(m_short_path[5]);
        [[fallthrough]];
    case 5:
        OXTValueRelease(m_short_path[4]);
        [[fallthrough]];
    case 4:
        OXTValueRelease(m_short_path[3]);
        [[fallthrough]];
    case 3:
        OXTValueRelease(m_short_path[2]);
        [[fallthrough]];
    case 2:
        OXTValueRelease(m_short_path[1]);
        [[fallthrough]];
    case 1:
        OXTValueRelease(m_short_path[0]);
    case 0:
        break;
    default:
        for(unsigned i = 0; i < m_path_length; i++)
            OXTValueRelease(m_long_path[i]);
        OXTMemoryDeleteArray(m_long_path);
        break;
    }
}

bool OXTContainer::eval(OXTExecContext& ctxt, OXTValueRef& r_value)
{
    return m_variable -> eval(ctxt, getpath(), r_value);
}

bool OXTContainer::set(OXTExecContext& ctxt, OXTValueRef p_value, OXTVariableSettingStyle p_setting)
{
	return m_variable -> set(ctxt, p_value, getpath(), p_setting);
}

bool OXTContainer::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    return m_variable -> eval_ctxt(ctxt, getpath(), r_value);
}

bool OXTContainer::give_value(OXTExecContext& ctxt, OXTExecValue p_value, OXTVariableSettingStyle p_setting)
{
	return m_variable -> give_value(ctxt, p_value, getpath(), p_setting);
}

bool OXTContainer::replace(OXTExecContext &ctxt, OXTValueRef p_replacement, OXTRange p_range)
{
    return m_variable -> replace(ctxt, p_replacement, p_range, getpath());
}

bool OXTContainer::deleterange(OXTExecContext &ctxt, OXTRange p_range)
{
    return m_variable -> deleterange(ctxt, p_range, getpath());
}

bool OXTContainer::remove(OXTExecContext& ctxt)
{
	return m_variable -> remove(ctxt, getpath());
}

bool OXTContainer::set_valueref(OXTValueRef p_value)
{
    m_variable -> clearuql();
    return m_variable -> setvalueref(getpath(), false, p_value);
}

OXTValueRef OXTContainer::get_valueref()
{
	return m_variable -> getvalueref(getpath(), false);
}

bool OXTContainer::clear(void)
{
	return set_valueref(kOXTEmptyString);
}

OXTSpan<OXTNameRef> OXTContainer::getpath()
{
    OXTNameRef *t_path = nullptr;
    if (m_path_length <= sizeof(m_short_path) / sizeof(m_short_path[0]))
        t_path = m_short_path;
    else
        t_path = m_long_path;
    return OXTMakeSpan(t_path, m_path_length);
}

////////////////////////////////////////////////////////////////////////////////

OXTVarref::~OXTVarref()
{
    if (dimensions <= 1)
        delete exp;
    else
    {
        for(uint4 i = 0; i < dimensions; ++i)
            delete exps[i];
        OXTMemoryDeleteArray(exps); /* Allocated with OXTMemoryNewArray() */
    }
}

OXTVariable *OXTVarref::fetchvar(OXTExecContext& ctxt)
{
	// MW-2009-01-28: [[ Inherited parentScripts ]]
	// If we are in parentScript context, then fetch the script local from there,
	// otherwise use the information stored in this.
	OXTParentScriptUse *t_parentscript;
	t_parentscript = ctxt . GetParentScript();
	if (!isscriptlocal || t_parentscript == NULL)
	{
		if (ref != NULL)
			return ref;
        
		return handler -> getvar(index, isparam);
	}
	
	return OXTScriptObjectGetBehaviorVariable(t_parentscript, ctxt . GetParentScriptObject(), index);
}

OXTContainer *OXTVarref::fetchcontainer(OXTExecContext& ctxt)
{
	// MW-2009-01-28: [[ Inherited parentScripts ]]
	// If we are in parentScript context, then fetch the script local from there,
	// otherwise use the information stored in this.
	OXTParentScriptUse *t_parentscript;
	t_parentscript = ctxt . GetParentScript();
	if (!isscriptlocal || t_parentscript == NULL)
		return handler -> getcontainer(index, isparam);
    
    return nil;
}

OXTVariable *OXTVarref::fetchwholevar(OXTExecContext& ctxt)
{
    if (dimensions != 0 || isparam)
        return nullptr;
    
    // A deferred variable is computed by OXTDeferredVarref::evalcontainer, so
    // it has to go the long way round until that has happened.
    if (ref != nullptr && ref->isdeferred())
        return nullptr;
    
    return fetchvar(ctxt);
}

void OXTVarref::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    // OXT-Beyond: the compile step's fast path for a whole local of the
    // handler (variable.h, OXTfastpaths). fetchwholevar would find the same
    // variable through fetchvar (no keys, no parameter, no deferred or
    // script-local variable), and OXTVariable::eval_ctxt copies its value
    // with nothing else to do for a whole variable, so the result is the
    // one the code below gives.
    if (OXTfastpaths && islocal())
    {
        if (!handler -> getvar(index, False) -> eval_ctxt(ctxt, r_value))
            ctxt . Throw();
        return;
    }
    
    // The common cases - a whole variable, or a whole parameter - can be read
    // directly rather than through a temporary container.
    if (dimensions == 0)
    {
        if (isparam)
        {
            if (fetchcontainer(ctxt)->eval_ctxt(ctxt, r_value))
                return;
            
            ctxt . Throw();
            return;
        }
        
        OXTVariable *t_var = fetchwholevar(ctxt);
        if (t_var != nullptr)
        {
            if (t_var->eval_ctxt(ctxt, OXTSpan<OXTNameRef>(), r_value))
                return;
            
            ctxt . Throw();
            return;
        }
    }
    
    OXTContainer t_container;
    if (evalcontainer(ctxt, t_container)
            && t_container.eval_ctxt(ctxt, r_value))
        return;
    
    ctxt . Throw();
}

bool OXTVarref::evalcontainer(OXTExecContext& ctxt, OXTContainer& r_container)
{
    return resolve(ctxt, r_container);
}

OXTVarref *OXTVarref::getrootvarref(void)
{
	return this;
}

bool OXTVarref::set(OXTExecContext& ctxt, OXTValueRef p_value, OXTVariableSettingStyle p_setting)
{
    // As for eval_ctxt, a whole variable or parameter is written directly.
    if (dimensions == 0)
    {
        if (isparam)
            return fetchcontainer(ctxt)->set(ctxt, p_value, p_setting);
        
        OXTVariable *t_var = fetchwholevar(ctxt);
        if (t_var != nullptr)
            return t_var->set(ctxt, p_value, OXTSpan<OXTNameRef>(), p_setting);
    }
    
	OXTContainer t_container;
    if (!evalcontainer(ctxt, t_container))
		return false;
	
	return t_container.set(ctxt, p_value, p_setting);
}

bool OXTVarref::give_value(OXTExecContext& ctxt, OXTExecValue p_value, OXTVariableSettingStyle p_setting)
{
    // As for eval_ctxt, a whole variable or parameter is written directly.
    if (dimensions == 0)
    {
        if (isparam)
            return fetchcontainer(ctxt)->give_value(ctxt, p_value, p_setting);
        
        OXTVariable *t_var = fetchwholevar(ctxt);
        if (t_var != nullptr)
            return t_var->give_value(ctxt, p_value, OXTSpan<OXTNameRef>(), p_setting);
    }
    
    OXTContainer t_container;
    if (!evalcontainer(ctxt, t_container))
		return false;
	
    return t_container.give_value(ctxt, p_value, p_setting);
}

bool OXTVarref::replace(OXTExecContext &ctxt, OXTValueRef p_replacement, OXTRange p_range)
{
    OXTContainer t_container;
    if (!evalcontainer(ctxt, t_container))
        return false;
    
    return t_container.replace(ctxt, p_replacement, p_range);
}

bool OXTVarref::deleterange(OXTExecContext &ctxt, OXTRange p_range)
{
    OXTContainer t_container;
    if (!evalcontainer(ctxt, t_container))
        return false;
    
    return t_container.deleterange(ctxt, p_range);
}

// OXT-Beyond: whether the key that starts at sp (just after its "[") is one
// word, followed by "]", that does not read as an expression: a word of the
// language that can name no variable, such as "from" or "to". If so, it is
// read as a literal key of that word, r_key is set, and sp is left at the
// "]"; otherwise sp is where it was, r_key is unset, and the key is read as
// before. A word that reads as an expression (a variable, a constant, a
// property such as "name" where it reads as one) is read as it always was,
// and so is a word that is none of the language's (an undeclared variable
// when the explicitVariables is true stays an error).
// From HyperXTalk (Emily-Elizabeth Howard, commit 2144ce3a, HyperXTalk #608),
// tried only for one word between the brackets, so that the errors of every
// other key that fails to compile are the ones they were
static bool OXTVarrefKeywordKey(OXTScriptPoint &sp, OXTExpression *&r_key)
{
	OXTScriptPoint t_start(sp);

	// One word, then "]"
	Symbol_type t_type;
	if (sp.next(t_type) != PS_NORMAL || t_type != ST_ID)
	{
		sp.restore(t_start);
		return false;
	}
	OXTNewAutoNameRef t_word;
	t_word = sp.gettoken_nameref();

	// Only a word of the language's expressions (the factor table: from,
	// to, into, the, of, and, line, ...). Any other word that fails to read
	// as an expression is a variable that was not declared while the
	// explicitVariables is true: that stays the error it was, so a key
	// mistyped there is still caught, and is never read as a literal key
	const LT *t_entry;
	if (sp.lookup(SP_FACTOR, t_entry) != PS_NORMAL)
	{
		sp.restore(t_start);
		return false;
	}

	if (sp.next(t_type) != PS_NORMAL || t_type != ST_RB)
	{
		sp.restore(t_start);
		return false;
	}

	// Does the word read as an expression? Its errors are not kept: if it
	// does not, it is the key, and if it does, it is read again below
	sp.restore(t_start);
	OXTExpression *t_exp = nullptr;
	bool t_reads;
	{
		OXTErrorsLocked t_locked;
		t_reads = sp.parseexp(False, True, &t_exp) == PS_NORMAL;
	}
	delete t_exp;
	sp.restore(t_start);
	if (t_reads)
		return false;

	// It does not: the word is the key, and sp goes to the "]"
	(void)sp.next(t_type);
	r_key = new (nothrow) OXTLiteral(*t_word);
	return r_key != nullptr;
}

Parse_stat OXTVarref::parsearray(OXTScriptPoint &sp)
{
	Symbol_type type;

	for(;;)
	{
		if (sp.next(type) != PS_NORMAL)
			return PS_NORMAL;

		if (type != ST_LB)
		{
			sp.backup();
			return PS_NORMAL;
		}

		// OXT-Beyond: a key that is one word which is not an expression by
		// itself, because the word is one of the language's (from, to,
		// before, after, into, ...), is that word as a literal key, as an
		// unquoted word that names no variable is: tArray[from] is
		// tArray["from"]. Such a key failed to compile before, so no script
		// that compiled reads differently, and anything else in the brackets
		// is read, and fails, exactly as before. From HyperXTalk (Emily-
		// Elizabeth Howard, commit 2144ce3a, "Fix debugger failure when array
		// keys are reserved words", HyperXTalk #608)
		OXTExpression *t_new_dimension = nullptr;
		if (dimensions != 255 && OXTVarrefKeywordKey(sp, t_new_dimension))
			;
		else if (dimensions == 255 || sp.parseexp(False, True, &t_new_dimension) != PS_NORMAL)
		{
			delete t_new_dimension;
			sp.adderror(PE_VARIABLE_BADINDEX);
			return PS_ERROR;
		}

		if (sp.next(type) != PS_NORMAL || type != ST_RB)
		{
			delete t_new_dimension;
			sp.adderror(PE_VARIABLE_NORBRACE);
			return PS_ERROR;
		}

        if (dimensions == 0)
		{
			exp = t_new_dimension;
			dimensions = 1;
		}
		else if (dimensions == 1)
		{
			OXTExpression *t_current_exp = exp;
			uindex_t t_dimensions = dimensions;
			if (!OXTMemoryNewArray(2, exps, t_dimensions))
			{
				delete t_new_dimension;
				return PS_ERROR;
			}
			exps[0] = t_current_exp;
			exps[1] = t_new_dimension;
			dimensions = t_dimensions;
		}
		else
		{
			uindex_t t_dimensions = dimensions;
			if (!OXTMemoryResizeArray(t_dimensions + 1, exps, t_dimensions))
			{
				delete t_new_dimension;
				return PS_ERROR;
			}
			exps[dimensions] = t_new_dimension;
			dimensions = t_dimensions;
		}
	}

	return PS_NORMAL;
}

Exec_stat OXTVarref::sets(const OXTString &s)
{
	if (ref != NULL)
		return ref->sets(s);
	return handler->getvar(index, isparam)->sets(s);
}

void OXTVarref::clear()
{
	if (ref != NULL)
		ref->clear(True);
	else
		handler->getvar(index, isparam)->clear(True);
}

void OXTVarref::clearuql()
{
	if (ref != NULL)
		ref->clearuql();
	else if (!isparam)
		handler->getvar(index, isparam)->clearuql();
    // SN-2015-02-25: [[ Bug 14536 ]] Reinstate the UQL unsetting
    //  for the container as well.
    else
        handler->getcontainer(index, isparam)->getvar()->clearuql();
}

// MW-2008-08-18: [[ Bug 6945 ]] Cannot delete a nested array key.
bool OXTVarref::dofree(OXTExecContext& ctxt)
{
	OXTContainer t_container;
    if (!resolve(ctxt, t_container))
        return false;
    
	return t_container.remove(ctxt);
}

class OXTContainerBuilder
{
public:
    OXTContainerBuilder(OXTContainer& p_target)
        : m_container(p_target)
    {
    }
    
    /* Append a value-ref to the path. If the value-ref is a sequence array then
     * each element of the sequence will be added (as a value-ref); otherwise
     * value is converted to a name and appended. */
    bool AppendValueRef(OXTExecContext& ctxt, OXTValueRef p_value)
    {
        OXTValueTypeCode t_code = OXTValueGetTypeCode(p_value);
        if (t_code == kOXTValueTypeCodeName)
            return AppendNameRef((OXTNameRef)p_value);
        else if (t_code != kOXTValueTypeCodeArray ||
                 (OXTArrayRef)p_value == kOXTEmptyArray)
            return AppendNonArrayRef(ctxt, p_value);
        else
            return AppendArrayRef(ctxt, (OXTArrayRef)p_value);
    }
    
    bool AppendNameSpan(OXTSpan<OXTNameRef> p_path)
    {
        for (OXTNameRef t_name : p_path)
            if (!AppendNameRef(t_name))
                return false;
        return true;
    }
    
private:
    bool AppendNonArrayRef(OXTExecContext& ctxt, OXTValueRef p_value)
    {
        OXTNewAutoNameRef t_name;
        if (!ctxt.ConvertToName(p_value, &t_name))
        {
            ctxt.LegacyThrow(EE_VARIABLE_BADINDEX);
            return false;
        }
        return AppendNameRef(*t_name);
    }
    
    // (What it needs of the stack isn't in the frame of its caller, which is there
    // while the value is worked out that goes into the element.)
    OXT_NOT_DURING_CALLS bool AppendArrayRef(OXTExecContext& ctxt, OXTArrayRef p_value)
    {
        if (!OXTArrayIsSequence(p_value))
        {
            ctxt . LegacyThrow(EE_VARIABLE_BADINDEX);
            return false;
        }
        
        // OXT-Beyond: no room for as many arrays as there are in each other
        if (OXTExecIsTooDeep(ctxt))
            return false;
        
        uindex_t t_length = OXTArrayGetCount(p_value);
        for(uindex_t t_index = 1; t_index <= t_length; t_index += 1)
        {
            OXTValueRef t_value_fetched;
            if (!OXTArrayFetchValueAtIndex(p_value, t_index, t_value_fetched))
                return false;
            if (!AppendValueRef(ctxt, t_value_fetched))
                return false;
        }
        return true;
    }

    bool AppendNameRef(OXTNameRef p_name)
    {
        if (m_container.m_path_length < OXTContainer::kShortPathLength)
        {
            m_container.m_short_path[m_container.m_path_length++] = OXTValueRetain(p_name);
            return true;
        }
        else if (m_container.m_path_length != OXTContainer::kShortPathLength)
        {
            if (m_container.m_path_length == m_container.m_long_path_capacity)
            {
                if (!Extend())
                    return false;
            }
        }
        else
        {
            if (!Switch())
                return false;
        }
        
        m_container.m_long_path[m_container.m_path_length++] = OXTValueRetain(p_name);
        
        return true;
    }
    
    bool Extend(void)
    {
        // OXT-Beyond: (by more each time, or a long path is copied again and again)
        return OXTMemoryResizeArray(m_container.m_long_path_capacity +
                                       OXTU_max(m_container.m_long_path_capacity / 2, uindex_t(OXTContainer::kLongPathSegmentLength)),
                                   m_container.m_long_path,
                                   m_container.m_long_path_capacity);
    }
    
    bool Switch(void)
    {
        OXTNameRef *t_long_path;
        if (!OXTMemoryNewArray(OXTContainer::kLongPathSegmentLength, t_long_path))
            return false;
        OXTMemoryCopy(t_long_path, m_container.m_short_path, sizeof(m_container.m_short_path));
        m_container.m_long_path = t_long_path;
        m_container.m_long_path_capacity = OXTContainer::kLongPathSegmentLength;
        return true;
    }
    
    OXTContainer& m_container;
};

// Resolve references to the appropriate element refered to by this Varref.
bool OXTVarref::resolve(OXTExecContext& ctxt, OXTContainer& r_container)
{
    OXTAssert(r_container.m_variable == nullptr && r_container.m_path_length == 0);
    
    if (dimensions == 0 && !isparam)
    {
        r_container.m_variable = fetchvar(ctxt);
        return true;
    }

	OXTExpression **t_dimensions;
	if (dimensions == 1)
		t_dimensions = &exp;
	else
		t_dimensions = exps;
    
    OXTContainerBuilder t_builder(r_container);
    
    // AL-2014-08-20: [[ ArrayElementRefParams ]] If the Varref refers to a container then
    //  resolving the path requires appending the new dimensions to the old path
    OXTSpan<OXTNameRef> t_old_path = getpath(ctxt);
    if (t_old_path.length() > 0)
        if (!t_builder.AppendNameSpan(t_old_path))
            return false;
            
    // OXT-Beyond: a[a[a[...
    if (OXTExecIsTooDeepInAPage(ctxt))
        return false;

    for(uindex_t i = 0; i < dimensions; i++)
	{
        OXTAutoValueRef t_value;
        if (!ctxt . EvalExprAsValueRef(t_dimensions[i], EE_VARIABLE_BADINDEX, &t_value))
            return false;
        
        if (!t_builder.AppendValueRef(ctxt, *t_value))
            return false;
    }

    refetch(ctxt, r_container);
    return true;
}

void OXTVarref::refetch(OXTExecContext& ctxt, OXTContainer& x_container)
{
    x_container.m_variable = !isparam ? fetchvar(ctxt) : fetchcontainer(ctxt)->getvar();
}

OXTSpan<OXTNameRef> OXTVarref::getpath(OXTExecContext& ctxt)
{
    if (!isparam)
        return {};

    return fetchcontainer(ctxt) -> getpath();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTDeferredVariable::createwithname(OXTNameRef p_name, OXTDeferredVariableComputeCallback p_callback, void *p_context, OXTVariable*& r_var)
{
	OXTDeferredVariable *self;
	self = new (nothrow) OXTDeferredVariable;
	if (self == nil)
		return false;

	self -> next = nil;
	self -> name = OXTValueRetain(p_name);

	self -> value . type = kOXTExecValueTypeNone;
    self -> value . valueref_value = nil;
	self -> is_msg = false;
	self -> is_env = false;
	self -> is_global = false;
	self -> is_deferred = true;
	self -> is_uql = false;

	self -> m_callback = p_callback;
	self -> m_context = p_context;

	r_var = self;

	return true;
}

bool OXTDeferredVariable::compute(void)
{
	// Compute can only be called once. By setting deferred to false here, any
	// future access of the variable via an OXTDeferredVarref will result in this
	// not being called.
	is_deferred = false;

    return m_callback(m_context, this);
}

void OXTDeferredVarref::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    if (ref -> isdeferred() && !static_cast<OXTDeferredVariable *>(ref) -> compute())
    {
        ctxt . Throw();
        return;
    }

    OXTVarref::eval_ctxt(ctxt, r_value);
}

bool OXTDeferredVarref::evalcontainer(OXTExecContext &ctxt, OXTContainer& r_container)
{
    // OXT-Beyond: a variable that cannot be computed (a web form that breaks
    //   off before its end) is an error here too. This said that all was well,
    //   and the engine crashed where a script wrote into $_POST before it had
    //   read it.
    if (ref -> isdeferred() && !static_cast<OXTDeferredVariable *>(ref) -> compute())
    {
        ctxt . LegacyThrow(EE_CHUNK_CANTGETDEST);
        return false;
    }

    return OXTVarref::evalcontainer(ctxt, r_container);
}

////////////////////////////////////////////////////////////////////////////////
