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

#include "system.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "printer.h"
#include "globals.h"
#include "currentstacks.h"
#include "engine-settings.h"
#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "player.h"
#include "param.h"
#include "chunk.h"
#include "scriptpt.h"

#include "eventqueue.h"
#include "debug.h"

#include "mblsyntax.h"

#include "mblandroid.h"
#include "mblandroidutil.h"
#include "mbldc.h"
#include "mblstore.h"

#include "osspec.h"
#include "text.h"

#include "mblandroidjava.h"
#include "exec-interface.h"

////////////////////////////////////////////////////////////////////////////////

void OXTQuit(void)
{
	// IM-2013-05-01: [[ BZ 10586 ]] send shutdown message when closing due
	// to unhandled backKey message
	if (OXTDefaultStackGet() != nil)
		OXTDefaultStackGet()->getcard()->message(OXTM_shut_down);
	OXTEngineQuitAndExitHandlers();
	// IM-2013-05-01: [[ BZ 10586 ]] No longer call finishActivity from here,
	// instead wait for main loop to terminate in mobile_main()
}

class OXTMessageEvent : public OXTCustomEvent
{
public:
	template <class C>
	static OXTMessageEvent* create(OXTObjectHandle p_object, const char *p_message)
	{
		C *t_event = nil;
		if (!OXTMemoryCreate(t_event))
			return nil;

		if (!t_event->setMessage(p_message))
		{
			OXTMemoryDestroy(t_event);
			return nil;
		}

		t_event->setObject(p_object);

		return t_event;
	}
    
    static OXTMessageEvent* create(OXTObjectHandle p_object, const char *p_message)
    {
        return create<OXTMessageEvent>(p_object, p_message);
    }

	void Dispatch(void)
	{
        //OXTLog("dispatch message \"%@\"", OXTNameGetString(m_message));
		if (m_object.IsValid())
			m_object -> message(m_message);
	}

	void Destroy(void)
	{
		OXTValueRelease(m_message);
		delete this;
	}

protected:
	OXTNameRef m_message;
	OXTObjectHandle m_object;

	bool setMessage(const char *p_message)
	{
		return OXTNameCreateWithNativeChars((const char_t*)p_message, strlen(p_message), m_message);
	}

	bool setObject(OXTObjectHandle p_object)
	{
		m_object = p_object;
		return true;
	}
};

////////////////////////////////////////////////////////////////////////////////


bool OXTParseParameters(OXTParameter*& p_parameters, const char *p_format, ...)
{
    OXTExecContext ctxt(nil, nil, nil);
	
	bool t_success;
	t_success = true;
	
	bool t_now_optional;
	t_now_optional = false;
	
	va_list t_args;
	va_start(t_args, p_format);
	
	while(*p_format != '\0' && t_success)
	{
		if (*p_format == '|')
		{
			t_now_optional = true;
			p_format++;
			continue;
		}
		
        OXTAutoValueRef t_value;
		if (p_parameters != nil)
        {
            // AL-2014-05-28: [[ Bug 12477 ]] Use eval_argument here otherwise variable references do not get resolved
			t_success = p_parameters -> eval_argument(ctxt, &t_value);
        }
		else if (t_now_optional)
			break;
		else
			t_success = false;
		
		switch(*p_format)
		{
			case 'b':
				if (t_success)
                {
                    OXTAutoStringRef t_string;
                    /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
					*(va_arg(t_args, bool *)) = OXTStringIsEqualTo(*t_string, kOXTTrueString, kOXTCompareCaseless);
                }
				break;
				
			case 's':
				if (t_success)
                {
                    OXTAutoStringRef t_string;
                    /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
                    char *temp;
                    /* UNCHECKED */ OXTStringConvertToCString(*t_string, temp);
					*(va_arg(t_args, char **)) = temp;
                }
				else
					*(va_arg(t_args, char **)) = nil;
				break;
                
			case 'd':
				if (t_success)
                {
                    OXTAutoDataRef t_data;
                    /* UNCHECKED */ ctxt . ConvertToData(*t_value, &t_data);
                    *(va_arg(t_args, OXTDataRef *)) = OXTValueRetain(*t_data);
                }
				else
                    *(va_arg(t_args, OXTDataRef *)) = OXTValueRetain(kOXTEmptyData);
				break;
                
            case 'x':
            {
				if (t_success)
                {
                    /* UNCHECKED */ ctxt . ConvertToString(*t_value, *(va_arg(t_args, OXTStringRef *)));
                }
				else
					t_success = false;
				break;
            }
                
			case 'a':
            {
				if (t_success)
                /* UNCHECKED */ ctxt . ConvertToArray(*t_value, *(va_arg(t_args, OXTArrayRef *)));
				else
					t_success = false;
				break;
            }
				
			case 'r':
			{
				int2 i1, i2, i3, i4;
				if (t_success)
                {
                    OXTAutoStringRef t_string;
                    ctxt . ConvertToString(*t_value, &t_string);
					t_success = OXTU_stoi2x4(*t_string, i1, i2, i3, i4) == True;
                }
				if (t_success)
					OXTU_set_rect(*(va_arg(t_args, OXTRectangle *)), i1, i2, i3 - i1, i4 - i2);
			}
				break;
				
			case 'i':
				if (t_success)
				{
                    integer_t t_int;
					if (ctxt . ConvertToInteger(*t_value, t_int))
						*(va_arg(t_args, integer_t *)) = t_int;
					else
						t_success = false;
				}
				break;
				
			case 'u':
				if (t_success)
				{
                    uinteger_t t_uint;
					if (ctxt . ConvertToUnsignedInteger(*t_value, t_uint))
						*(va_arg(t_args, uinteger_t *)) = t_uint;
					else
						t_success = false;
				}
				break;
		};
		
		p_format += 1;
		
		if (p_parameters != nil)
			p_parameters = p_parameters -> getnext();
	}
	
	va_end(t_args);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemPick(OXTStringRef p_options, bool p_use_checkmark, uint32_t p_initial_index, uint32_t& r_chosen_index, OXTRectangle p_button_rect)
{
	r_chosen_index = 0;
	
	OXTStringRef *t_options_array = nil;
	OXTPickList *t_pick_list = nil;
	
	OXTAutoProperListRef t_options_list;
	uindex_t t_count = 0;
	
	// Split the string on new lines
	bool t_success = true;
	t_success = OXTStringSplitByDelimiter(p_options, kOXTLineEndString, kOXTStringOptionCompareExact, &t_options_list);
	
	if (t_success)
	{
		t_count = OXTProperListGetLength(*t_options_list);
		t_success = OXTMemoryNewArray(t_count, t_options_array);
		
		for (uindex_t i = 0; t_success && i < t_count; i++)
			t_options_array[i] = static_cast<OXTStringRef>(OXTProperListFetchElementAtIndex(*t_options_list, i));
	}
	
	if (t_success)
	{
		t_success = OXTMemoryNew(t_pick_list);
		
		t_pick_list -> options = t_options_array;
		t_pick_list -> option_count = t_count;
		t_pick_list -> initial = p_initial_index;
	}
	
	if (t_success)
	{
		uindex_t *t_result = nil;
		uint32_t t_chosen_index;
		
		bool t_cancelled;
		
		t_success = OXTSystemPickOption(t_pick_list, 1, t_result, t_chosen_index, p_use_checkmark, false, false, false, t_cancelled, p_button_rect);
		
		r_chosen_index = t_cancelled ? 0 : *t_result;
	}
	
	if (t_success)
	{
		// cleanup
		OXTMemoryDeleteArray(t_options_array);
		OXTMemoryDelete(t_pick_list);
	}
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

uint32_t NativeToUnicode(const char *p_string, uint32_t p_string_length, unichar_t *p_buffer, uint32_t p_buffer_length)
{
	uint32_t t_to_write = OXTU_min(p_string_length, p_buffer_length);
	if (p_buffer != nil)
		// (A char has a sign on x86, and a byte of 128 or more has none)
		for (uint32_t i = 0; i < t_to_write; i++)
			p_buffer[i] = (uint8_t)p_string[i];
	else
		t_to_write = p_string_length;

	return t_to_write;
}

uint32_t UnicodeToNative(const unichar_t *p_string, uint32_t p_string_length, char *p_buffer, uint32_t p_buffer_length)
{
	uint32_t t_to_write = OXTU_min(p_string_length, p_buffer_length);
	if (p_buffer != nil)
		for (uint32_t i = 0; i < t_to_write; i++)
		{
			if (p_string[i] & 0xFF00)
				p_buffer[i] = '?';
			else
				p_buffer[i] = (char) p_string[i];
		}
	else
		// (How much room it takes: this said none, and uniDecode with "ANSI" gave nothing)
		t_to_write = p_string_length;

	return t_to_write;
}

typedef struct
{
	uint1 charset;
	const char *name;
} charset_to_name_t;

static charset_to_name_t s_charset_to_name[] = {
	{ LCH_ENGLISH, "ISO-8859-1" },
	{ LCH_ROMAN, "ISO-8859-1" },
	{ LCH_JAPANESE, "Shift_JIS" },
	{ LCH_CHINESE, "Big5" },
	{ LCH_KOREAN, "windows-949" },
	{ LCH_ARABIC, "windows-1256" },
	{ LCH_HEBREW, "windows-1255" },
	{ LCH_TURKISH, "windows-1254" },
	{ LCH_POLISH, "windows-1250" },
	{ LCH_GREEK, "windows-1253" },
	{ LCH_SIMPLE_CHINESE, "GB2312" },
	{ LCH_THAI, "cp874" },
	{ LCH_VIETNAMESE, "windows-1258" },
	{ LCH_UTF8, "UTF-8" },
	{ LCH_UNICODE, "UTF-16LE" },

	{ LCH_RUSSIAN, "windows-1251" },
	{ LCH_BULGARIAN, "windows-1251" },
	{ LCH_UKRAINIAN, "windows-1251" },

    // SN-2015-06-18: [[ Bug 11803 ]] Conversion added
    { LCH_WINDOWS_NATIVE, "windows-1252" },
	{ LCH_LITHUANIAN, "windows-1257" },
	//LCH_DEFAULT = 255
};

const char *OXTCharsetToName(uint1 p_charset)
{
	for (uint32_t i = 0; i < (sizeof(s_charset_to_name) / sizeof(charset_to_name_t)); i++)
		if (s_charset_to_name[i].charset == p_charset)
			return s_charset_to_name[i].name;

	return nil;
}

uint32_t OXTAndroidSystem::TextConvert(const void *p_string, uint32_t p_string_length, void *p_buffer, uint32_t p_buffer_length, uint32_t p_from_charset, uint32_t p_to_charset)
{
	// OXT-Beyond: (these two count in bytes on both sides, unlike those below. What came
	// behind the text in memory was taken for more of it)
	if (p_from_charset == LCH_UTF8 && p_to_charset == LCH_UNICODE)
		return UTF8ToUnicode((const char *)p_string, p_string_length, (unichar_t*)p_buffer, p_buffer_length);
	else if (p_from_charset == LCH_UNICODE && p_to_charset == LCH_UTF8)
		return UnicodeToUTF8((unichar_t*)p_string, p_string_length, (char *)p_buffer, p_buffer_length);
	else if ((p_from_charset == LCH_ENGLISH || p_from_charset == LCH_ROMAN) && p_to_charset == LCH_UNICODE)
		return NativeToUnicode((const char *)p_string, p_string_length, (unichar_t*)p_buffer, p_buffer_length / 2) * 2;
	else if (p_from_charset == LCH_UNICODE && (p_to_charset == LCH_ENGLISH || p_to_charset == LCH_ROMAN))
		return UnicodeToNative((unichar_t*)p_string, p_string_length / 2, (char *)p_buffer, p_buffer_length);
	//OXTLog("text conversion %d to %d", p_from_charset, p_to_charset);

	OXTAutoDataRef t_from_data, t_to_data;
	/* UNCHECKED */ OXTDataCreateWithBytes((const byte_t *)p_string, p_string_length, &t_from_data);

	const char *t_from_charset, *t_to_charset;
	t_from_charset = OXTCharsetToName(p_from_charset);
	t_to_charset = OXTCharsetToName(p_to_charset);
    
	if (p_buffer == NULL)
	{
		int32_t t_bytecount = 0;
		OXTAndroidEngineCall("conversionByteCount", "idss", &t_bytecount, *t_from_data, t_from_charset, t_to_charset);
		//OXTLog("byte count: %d", t_bytecount);
		return t_bytecount;
	}
	else
	{
		OXTAndroidEngineCall("convertCharset", "ddss", &(&t_to_data), *t_from_data, t_from_charset, t_to_charset);

		// OXT-Beyond: Java gives nothing for a text that it can not read, and no more than
		// there is room for is taken
		if (*t_to_data == nil)
			return 0;

		uindex_t t_length;
		t_length = OXTMin(OXTDataGetLength(*t_to_data), p_buffer_length);
		if (t_length > 0)
			OXTMemoryCopy(p_buffer, OXTDataGetBytePtr(*t_to_data), t_length);

		return t_length;
	}
}

// SN-2015-06-18: [[ Bug 11803 ]] Converts the input enum to the Android Engine one.
//  Defaults to LCH_WINDOWS_NATIVE (as does RTFReader)
static void OXTTextEncodingEnumToAndroidSystemEncodingEnum(uint32_t p_OXTTextEncodingEnum, uint32_t &r_androidSystemTextEncoding)
{
    switch (p_OXTTextEncodingEnum)
    {
        case kOXTTextEncodingUTF8:
            r_androidSystemTextEncoding = LCH_UTF8;
            break;

        case kOXTTextEncodingMacNative:
            r_androidSystemTextEncoding = LCH_ROMAN;
            break;

        case kOXTTextEncodingNative:
            r_androidSystemTextEncoding = LCH_ENGLISH;

        case kOXTTextEncodingWindowsNative:
        case kOXTTextEncodingWindows1252:
        default:
            r_androidSystemTextEncoding = LCH_WINDOWS_NATIVE;
            break;
    }
}

// OXT-Beyond: Java's name of a Windows code page, or nil for one that the other
// engines do not have either (and for 1252, which is read as before)
static const char *OXTAndroidNameOfCodepage(uint32_t p_codepage)
{
	static const struct { uint32_t codepage; const char *name; } s_codepages[] =
	{
		{ 437, "IBM437" },
		{ 850, "IBM850" },
		{ 874, "cp874" },
		{ 932, "Shift_JIS" },
		{ 936, "GBK" },
		{ 949, "windows-949" },
		{ 950, "Big5" },
		{ 1250, "windows-1250" },
		{ 1251, "windows-1251" },
		{ 1253, "windows-1253" },
		{ 1254, "windows-1254" },
		{ 1255, "windows-1255" },
		{ 1256, "windows-1256" },
		{ 1257, "windows-1257" },
		{ 1258, "windows-1258" },
	};

	for (uint32_t i = 0; i < sizeof(s_codepages) / sizeof(s_codepages[0]); i++)
		if (s_codepages[i] . codepage == p_codepage)
			return s_codepages[i] . name;

	return nil;
}

// OXT-Beyond: text in one of these, as UTF-16. Java gives nothing for a text with
// bytes that are no character, or half of one
static bool OXTAndroidConvertFromCodepage(const char *p_codepage_name, const byte_t *p_input, uindex_t p_input_length, OXTDataRef& r_output)
{
	OXTAutoDataRef t_input;
	if (!OXTDataCreateWithBytes(p_input, p_input_length, &t_input))
		return false;

	r_output = nil;
	OXTAndroidEngineCall("convertCharset", "ddss", &r_output, *t_input, p_codepage_name, "UTF-16LE");
	if (r_output != nil && OXTDataGetLength(r_output) > 0)
		return true;

	OXTValueRelease(r_output);
	r_output = nil;
	return false;
}

bool OXTAndroidSystem::TextConvertToUnicode(uint32_t p_input_encoding, const void *p_input, uint4 p_input_length, void *p_output, uint4& p_output_length, uint4& r_used)
{
    // SN-2015-06-18: [[ Bug 11803 ]] Implement the function.
    uint32_t t_android_encoding;
    
    // Converting from UTF-16 to Unicode only requires a memory copy
    if (p_input_encoding == kOXTTextEncodingUTF16)
    {
        // We still need to check whether we're only querying the needed size.
        if (p_output_length == 0)
        {
            r_used = p_input_length;
            return false;
        }
        else
        {
            uint4 t_length = OXTMin(p_input_length, p_output_length);
            OXTMemoryCopy(p_output, p_input, t_length);
            r_used = t_length;
            return true;
        }
    }
    
    // OXT-Beyond: text of a Mac or of another code page, as RTF has it, was read
    // as Windows 1252. (RTF can name these two by their numbers)
    if (p_input_encoding == kOXTTextEncodingWindowsNative + 10000)
        p_input_encoding = kOXTTextEncodingMacNative;
    else if (p_input_encoding == kOXTTextEncodingWindowsNative + 65001)
        p_input_encoding = kOXTTextEncodingUTF8;
    
    const char *t_codepage_name;
    t_codepage_name = nil;
    if (p_input_encoding >= kOXTTextEncodingWindowsNative)
        t_codepage_name = OXTAndroidNameOfCodepage(p_input_encoding - kOXTTextEncodingWindowsNative);

    if (t_codepage_name != nil || p_input_encoding == kOXTTextEncodingMacNative)
    {
        // (as in the other engines: how much room is enough for any of them)
        r_used = p_input_length * 4;
        if (p_input_length == 0)
            return true;
        if (p_output_length == 0)
            return false;
        
        if (t_codepage_name == nil)
        {
            if (p_output_length < p_input_length * 2)
                return false;
            for (uint4 i = 0; i < p_input_length; i++)
                ((unichar_t *)p_output)[i] = unichar_t(OXTUnicodeMapFromNative_MacRoman(((const char_t *)p_input)[i]));
            r_used = p_input_length * 2;
            return true;
        }
        
        const byte_t *t_input;
        t_input = (const byte_t *)p_input;
        
        OXTAutoDataRef t_converted;
        if (OXTAndroidConvertFromCodepage(t_codepage_name, t_input, p_input_length, &t_converted))
        {
            if (OXTDataGetLength(*t_converted) > p_output_length)
                return false;
            OXTMemoryCopy(p_output, OXTDataGetBytePtr(*t_converted), OXTDataGetLength(*t_converted));
            r_used = OXTDataGetLength(*t_converted);
            return true;
        }
        
        // Letter by letter, which is of one byte or of two: U+FFFD for a byte that
        // is none, as in the other engines
        uint4 t_used;
        t_used = 0;
        for (uint4 i = 0; i < p_input_length; )
        {
            unichar_t t_none;
            t_none = 0xFFFD;
            
            const void *t_letter;
            uint4 t_letter_size, t_bytes;
            OXTAutoDataRef t_one, t_two;
            if (OXTAndroidConvertFromCodepage(t_codepage_name, t_input + i, 1, &t_one))
                t_letter = OXTDataGetBytePtr(*t_one), t_letter_size = OXTDataGetLength(*t_one), t_bytes = 1;
            else if (i + 1 < p_input_length && OXTAndroidConvertFromCodepage(t_codepage_name, t_input + i, 2, &t_two))
                t_letter = OXTDataGetBytePtr(*t_two), t_letter_size = OXTDataGetLength(*t_two), t_bytes = 2;
            else
                t_letter = &t_none, t_letter_size = sizeof(t_none), t_bytes = 1;
            
            if (t_used + t_letter_size > p_output_length)
                return false;
            OXTMemoryCopy((byte_t *)p_output + t_used, t_letter, t_letter_size);
            t_used += t_letter_size;
            i += t_bytes;
        }
        r_used = t_used;
        return true;
    }
    
    OXTTextEncodingEnumToAndroidSystemEncodingEnum(p_input_encoding, t_android_encoding);
    
    // OXT-Beyond: how much room there has to be. No byte of these makes more than one unit of
    // UTF-16. With less than the text takes, the rest of it was left out.
    if (p_output_length < p_input_length * 2)
    {
        r_used = p_input_length * 2;
        return false;
    }
    
    r_used = p_input_length == 0 ? 0 : TextConvert(p_input, p_input_length, p_output, p_output_length, t_android_encoding, LCH_UNICODE);
    return true;
}

////////////////////////////////////////////////////////////////////////////////

class OXTBackPressedEvent : public OXTMessageEvent
{
public:
	void Dispatch()
	{
		//OXTLog("dispatching backPressed event", nil);
		if (m_object.IsValid())
		{
			Exec_stat t_stat = m_object -> message(m_message);
			//OXTLog("message result: %d", t_stat);
			if (ES_PASS == t_stat || ES_NOT_HANDLED == t_stat)
			{
				//OXTLog("quiting", nil);
				OXTQuit();
			}
		}
	}
};

void OXTAndroidBackPressed()
{
    if (OXTDefaultStackGet() == nil)
        return;
    
	OXTMessageEvent *t_event;
	OXTObjectHandle t_handle;
	t_handle = OXTDefaultStackGet()->getcurcard()->GetHandle();
	t_event = OXTMessageEvent::create<OXTBackPressedEvent>(t_handle, "backKey");
	OXTEventQueuePostCustom(t_event);
}

void OXTAndroidMenuKey()
{
    if (OXTDefaultStackGet() == nil)
        return;
    
    OXTMessageEvent *t_event;
    OXTObjectHandle t_handle;
    t_handle = OXTDefaultStackGet()->getcurcard()->GetHandle();
    t_event = OXTMessageEvent::create(t_handle, "menuKey");
    OXTEventQueuePostCustom(t_event);
}

void OXTAndroidSearchKey()
{
    if (OXTDefaultStackGet() == nil)
        return;
    
    //OXTLog("OXTAndroidSearchKey()", nil);
    OXTMessageEvent *t_event;
    OXTObjectHandle t_handle;
    t_handle = OXTDefaultStackGet()->getcurcard()->GetHandle();
    t_event = OXTMessageEvent::create(t_handle, "searchKey");
    OXTEventQueuePostCustom(t_event);
}

////////////////////////////////////////////////////////////////////////////////

int32_t OXTInterfaceAndroidKeyboardEnumFromOXTExecEnum(OXTInterfaceKeyboardType p_type)
{
    switch(p_type)
    {
        case kOXTInterfaceKeyboardTypeAlphabet:
            return 1;
        case kOXTInterfaceKeyboardTypeDecimal:
            return 1;
        case kOXTInterfaceKeyboardTypeNumeric:
            return 3;
        case kOXTInterfaceKeyboardTypeNumber:
            return 2;
        case kOXTInterfaceKeyboardTypePhone:
            return 4;
        case kOXTInterfaceKeyboardTypeEmail:
            return 5;
        default:
            return 1;
    }
}

bool OXTSystemSetKeyboardType(intenum_t p_type)
{
    int32_t t_type = OXTInterfaceAndroidKeyboardEnumFromOXTExecEnum((OXTInterfaceKeyboardType)p_type);
    
	OXTAndroidEngineRemoteCall("setTextInputMode", "vi", nil, t_type);
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemSetStatusBarStyle(intenum_t p_status_bar_style)
{
    // not implemented on Android
    return false;
}

bool OXTSystemShowStatusBar()
{
    OXTAndroidEngineRemoteCall("setStatusbarVisibility", "vb", nil, true);
    
    return true;
}

bool OXTSystemHideStatusBar()
{
    OXTAndroidEngineRemoteCall("setStatusbarVisibility", "vb", nil, false);
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemGetLaunchData(OXTArrayRef &r_launch_data)
{
	jobject t_jmap = nil;
	OXTAndroidEngineRemoteCall("getLaunchData", "m", &t_jmap);
	
	if (t_jmap == nil)
		return false;
	
	bool t_success = OXTJavaMapToArrayRef(OXTJavaGetThreadEnv(), t_jmap, r_launch_data);

	OXTJavaGetThreadEnv()->DeleteGlobalRef(t_jmap);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
bool OXTSystemBeep (int32_t p_number_of_beeps)
{
    OXTAndroidEngineRemoteCall("doBeep", "vi", nil, p_number_of_beeps);
    return true;
}

bool OXTSystemVibrate (int32_t p_number_of_vibrates)
{
    OXTAndroidEngineRemoteCall("doVibrate", "vi", nil, p_number_of_vibrates);
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemGetPixelDensity(real64_t& r_density)
{
    // SN-2014-09-04: [[ Bug 13336 ]] 'f' is the signature for a 'float' pointer
    float t_density;
    OXTAndroidEngineRemoteCall("getPixelDensity", "f", &t_density);
    r_density = t_density;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemGetDeviceModel(OXTStringRef& p_model)
{
    // Not implemented
    return false;
}

bool OXTSystemGetDeviceResolution(OXTStringRef& p_resolution)
{
    // Not implemented
    return false;
}

bool OXTSystemSetDeviceUseResolution(bool p_use_device_res, bool p_use_control_device_res)
{
    //not implemented on Android
    return false;
}

bool OXTSystemGetDeviceScale(real64_t& r_scale)
{
    //not implemented on Android
    return false;
}

bool OXTSystemGetSystemIdentifier(OXTStringRef& r_identifier)
{
    // not implemented on Android
    return false;
}

bool OXTSystemGetTrackingAuthorizationStatus (OXTStringRef& r_status)
{
    // not supported on Android
    return false;
}

bool OXTSystemGetApplicationIdentifier(OXTStringRef& r_identifier)
{
    // not implemented on Android
    return false;
}

bool OXTSystemSetReachabilityTarget(OXTStringRef hostname)
{
    // not implemented on Android
    return false;
}

bool OXTSystemGetReachabilityTarget(OXTStringRef& r_target)
{
    // not implemented on Android
    return false;
}

int32_t OXTInterfaceAndroidReturnKeyTypeEnumFromOXTExecEnum(OXTInterfaceReturnKeyType p_type)
{
    switch(p_type)
    {
        case kOXTInterfaceReturnKeyTypeGo:
            return 0x2; // IME_ACTION_GO
        case kOXTInterfaceReturnKeyTypeNext:
            return 0x5; // IME_ACTION_NEXT
        case kOXTInterfaceReturnKeyTypeSearch:
            return 0x3; // IME_ACTION_SEARCH
        case kOXTInterfaceReturnKeyTypeSend:
            return 0x4; // IME_ACTION_SEND
        case kOXTInterfaceReturnKeyTypeDone:
            return 0x6; // IME_ACTION_DONE
        case kOXTInterfaceReturnKeyTypeDefault:
            return 0x40000000 | 0x6; // IME_FLAG_NO_ENTER_ACTION | IME_ACTION_DONE
        default:
            return 0x0; // IME_ACTION_UNSPECIFIED
    }
}

bool OXTSystemSetKeyboardReturnKey(intenum_t p_type)
{
    int32_t t_type = OXTInterfaceAndroidReturnKeyTypeEnumFromOXTExecEnum(static_cast<OXTInterfaceReturnKeyType>(p_type));
    OXTAndroidEngineRemoteCall("setKeyboardReturnKey", "vi", nullptr, t_type);
    
    return true;
}


bool OXTSystemSetKeyboardDisplay(intenum_t p_type)
{
    OXTAndroidEngineRemoteCall("setKeyboardDisplay", "vi", nullptr, p_type);
    return true;
}

// SN-2014-12-18: [[ Bug 13860 ]] Parameter added in case it's a filename, not raw data, in the DataRef
bool OXTSystemExportImageToAlbum(OXTStringRef& r_save_result, OXTDataRef p_raw_data, OXTStringRef p_file_name, OXTStringRef p_file_extension, bool p_is_raw_data)
{
    // SN-2015-01-05: [[ Bug 11417 ]] The file extension has a trailing '\n', which causes issues on Android.
    OXTAutoStringRef t_android_filetype;
    OXTStringCopySubstring(p_file_extension, OXTRangeMake(0, OXTStringGetLength(p_file_extension) - 1), &t_android_filetype);
    
    if (!OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.WRITE_EXTERNAL_STORAGE")))
        return false;
    
    OXTAndroidEngineCall("exportImageToAlbum", "xdxx", &r_save_result, p_raw_data, p_file_name, *t_android_filetype);
    
    return true;
}

// SN-2014-12-11: [[ Merge-6.7.1-rc-4 ]]
bool OXTSystemGetIsVoiceOverRunning(bool& r_is_vo_running)
{
    // Not implemented on Android
    return false;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_getnetworkinterfaces(OXTStringRef& r_interfaces)
{
    OXTAutoStringRef t_interfaces;
	OXTAndroidEngineCall("getNetworkInterfaces", "x", &(&t_interfaces));

    if (OXTStringIsEmpty(*t_interfaces))
		r_interfaces = OXTValueRetain(kOXTEmptyString);
	else
		r_interfaces = OXTValueRetain(*t_interfaces);
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemGetPreferredLanguages(OXTStringRef& r_preferred_languages)
{
    OXTAndroidEngineCall("getPreferredLanguages", "x", &r_preferred_languages);
    
    return true;
}

bool OXTSystemGetCurrentLocale(OXTStringRef& r_current_locale)
{
    OXTAndroidEngineCall("getPreferredLocale", "x", &r_current_locale);
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemSetRedrawInterval(int32_t p_interval)
{
    // not implemented on Android
    return false;
}

bool OXTSystemSetAnimateAutorotation(bool p_enabled)
{
    // not implemented on Android
    return false;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemFileSetDoNotBackup(OXTStringRef p_path, bool p_no_backup)
{
    // not implemented on Android
    return false;
}

bool OXTSystemFileGetDoNotBackup(OXTStringRef p_path, bool& r_no_backup)
{
    // not implemented on Android
    return false;
}

bool OXTSystemFileSetDataProtection(OXTStringRef p_path, OXTStringRef p_protection_string, OXTStringRef& r_status)
{
    // not implemented on Android
    return false;
}

bool OXTSystemFileGetDataProtection(OXTStringRef p_path, OXTStringRef& r_protection_string)
{
    // not implemented on Android
    return false;
}

bool OXTSystemBuildInfo(OXTStringRef p_key, OXTStringRef& r_value)
{
    return OXTAndroidGetBuildInfo(p_key, r_value);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemRequestPermission(OXTStringRef p_permission, bool& r_granted)
{
    r_granted = OXTAndroidCheckRuntimePermission(p_permission);
    return true;
}

bool OXTSystemPermissionExists(OXTStringRef p_permission, bool& r_exists)
{
    r_exists = OXTAndroidCheckPermissionExists(p_permission);
    return true;
}

bool OXTSystemHasPermission(OXTStringRef p_permission, bool& r_permission_granted)
{
    r_permission_granted = OXTAndroidHasPermission(p_permission);
    return true;
}

////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////

static bool is_png_data(const OXTString& p_data)
{
	return p_data . getlength() > 4 && OXTMemoryEqual(p_data . getstring(), "\211PNG", 4);
}

static bool is_gif_data(const OXTString& p_data)
{
	return p_data . getlength() > 4 && OXTMemoryEqual(p_data . getstring(), "GIF8", 4);
}

static bool is_jpeg_data(const OXTString& p_data)
{
	return p_data . getlength() > 2 && OXTMemoryEqual(p_data . getstring(), "\xff\xd8", 2);
}

////////////////////////////////////////////////////////////////////////////////

extern Exec_stat OXTHandleCanMakePurchase(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleEnablePurchaseUpdates(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleDisablePurchaseUpdates(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleRestorePurchases(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandlePurchaseList(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleConsumePurchase(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleProductSetType(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleGetPurchaseProperty(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleGetPurchases(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleRequestProductDetails(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandlePurchaseCreate(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandlePurchaseState(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandlePurchaseError(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandlePurchaseSet(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandlePurchaseGet(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandlePurchaseSendRequest(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleMakePurchase(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandleConfirmPurchase(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandlePurchaseConfirmDelivery(void *context, OXTParameter *p_parameters);
extern Exec_stat OXTHandlePurchaseVerify(void *context, OXTParameter *p_parameters);

////////////////////////////////////////////////////////////////////////////////
//
//extern Exec_stat OXTHandleRequestProductDetails(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleCanMakePurchase(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleEnablePurchaseUpdates(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleDisablePurchaseUpdates(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleRestorePurchases(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePurchaseList(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePurchaseCreate(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePurchaseState(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePurchaseError(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePurchaseSet(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePurchaseGet(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePurchaseSendRequest(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePurchaseConfirmDelivery(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePurchaseVerify(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleRevMail(void *context, OXTParameter *parameters);
//extern Exec_stat OXTHandleCanSendMail(void *context, OXTParameter *parameters);
//extern Exec_stat OXTHandleComposePlainMail(void *context, OXTParameter *parameters);
//extern Exec_stat OXTHandleComposeUnicodeMail(void *context, OXTParameter *parameters);
//extern Exec_stat OXTHandleComposeHtmlMail(void *context, OXTParameter *parameters);
//
//extern Exec_stat OXTHandleDeviceOrientation(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleOrientation(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAllowedOrientations(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSetAllowedOrientations(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleLockOrientation(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleUnlockOrientation(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleOrientationLocked(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleStartTrackingSensor(void *, OXTParameter *);
//extern Exec_stat OXTHandleStopTrackingSensor(void *, OXTParameter *);
//extern Exec_stat OXTHandleSensorReading(void *, OXTParameter *);
//extern Exec_stat OXTHandleSensorAvailable(void *, OXTParameter *);
//
//extern Exec_stat OXTHandleCurrentLocation(void *, OXTParameter *);
//extern Exec_stat OXTHandleCurrentHeading(void *, OXTParameter *);
//extern Exec_stat OXTHandleAccelerometerEnablement(void *, OXTParameter *);
//extern Exec_stat OXTHandleCanTrackLocation(void *, OXTParameter *);
//extern Exec_stat OXTHandleCanTrackHeading(void *, OXTParameter *);
//extern Exec_stat OXTHandleLocationTrackingState(void *, OXTParameter *);
//extern Exec_stat OXTHandleHeadingTrackingState(void *, OXTParameter *);
//
//extern Exec_stat OXTHandlePickDate(void *, OXTParameter *);
//extern Exec_stat OXTHandlePickTime(void *, OXTParameter *);
//extern Exec_stat OXTHandlePickDateAndTime(void *, OXTParameter *);
//extern Exec_stat OXTHandlePick(void *, OXTParameter *);
//
//extern Exec_stat OXTHandleStartBusyIndicator(void *, OXTParameter *);
//extern Exec_stat OXTHandleStopBusyIndicator(void *, OXTParameter *);
//
//extern Exec_stat OXTHandleBeep(void *, OXTParameter *);
//extern Exec_stat OXTHandleVibrate(void *, OXTParameter *);
//extern Exec_stat OXTHandleComposeTextMessage(void *, OXTParameter *);
//extern Exec_stat OXTHandleCanComposeTextMessage(void *, OXTParameter *);
//
//extern Exec_stat OXTHandleControlCreate(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleControlDelete(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleControlSet(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleControlGet(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleControlDo(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleControlTarget(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleControlList(void *context, OXTParameter *p_parameters);
//
//// MM-2012-02-09: Add support for multi channel sound syntax
//extern Exec_stat OXTHandlePlaySoundOnChannel(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePausePlayingOnChannel(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleResumePlayingOnChannel(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleStopPlayingOnChannel(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleDeleteSoundChannel(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSetSoundChannelVolume(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSoundChannelVolume(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSoundChannelStatus(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSoundOnChannel(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleNextSoundOnChannel(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSoundChannels(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSetAudioCategory(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleCreateLocalNotification(void *, OXTParameter *);
//extern Exec_stat OXTHandleGetRegisteredNotifications(void *, OXTParameter *);
//extern Exec_stat OXTHandleGetNotificationDetails(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleCancelLocalNotification(void *, OXTParameter *);
//extern Exec_stat OXTHandleCancelAllLocalNotifications(void *, OXTParameter *);
//extern Exec_stat OXTHandleGetNotificationBadgeValue(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSetNotificationBadgeValue(void *context, OXTParameter *p_parameters);
//
//
//
//// MM-2012-02-22: Added support for ad management
//extern Exec_stat OXTHandleAdRegister(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAdCreate(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAdDelete(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAdGetVisible(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAdSetVisible(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAdGetTopLeft(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAdSetTopLeft(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAds(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandlePickContact(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleShowContact(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleGetContactData(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleUpdateContact(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleCreateContact(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAddContact(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleFindContact(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleRemoveContact(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleFileSetDoNotBackup(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleFileGetDoNotBackup(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleFileSetDataProtection(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleFileGetDataProtection(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleCreateEvent(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleUpdateEvent(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleAddEvent(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleGetCalendarsEvent(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleFindEvent(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleRemoveEvent(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleLockIdleTimer(void* p_context, OXTParameter* p_parameters);
//extern Exec_stat OXTHandleUnlockIdleTimer(void* p_context, OXTParameter* p_parameters);
//extern Exec_stat OXTHandleIdleTimerLocked(void* p_context, OXTParameter* p_parameters);
//
//extern Exec_stat OXTHandleGetDeviceToken (void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleGetLaunchUrl (void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleBeep(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleVibrate(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleDeviceResolution(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleUseDeviceResolution(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleDeviceScale(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePixelDensity(void* p_context, OXTParameter* p_parameters);
//
//extern Exec_stat OXTHandleSetStatusBarStyle(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleShowStatusBar(void* p_context, OXTParameter* p_parameter);
//extern Exec_stat OXTHandleHideStatusBar(void* p_context, OXTParameter* p_parameter);
//extern Exec_stat OXTHandleSetKeyboardType (void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSetKeyboardReturnKey (void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandlePreferredLanguages(void* p_context, OXTParameter* p_parameter);
//extern Exec_stat OXTHandleCurrentLocale(void* p_context, OXTParameter* p_parameter);
//
//extern Exec_stat OXTHandleApplicationIdentifier(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSystemIdentifier(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleSetReachabilityTarget(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleReachabilityTarget(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleExportImageToAlbum(void* p_context, OXTParameter* p_parameter);
//
//extern Exec_stat OXTHandleLibUrlDownloadToFile(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleSetRedrawInterval(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandleSetAnimateAutorotation(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleBuildInfo(void *context, OXTParameter *p_parameters);
//
//extern Exec_stat OXTHandleClearTouches(void* p_context, OXTParameter* p_parameter);
//
//extern Exec_stat OXTHandleCameraFeatures(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePickPhoto(void *context, OXTParameter *p_parameters);
//extern Exec_stat OXTHandlePickMedia(void *context, OXTParameter *p_parameters);

//////////////////////////////////////////////////////////////////////////////////
//
//typedef Exec_stat (*OXTPlatformMessageHandler)(void *context, OXTParameter *parameters);
//
//struct OXTPlatformMessageSpec
//{
//	const char *message;
//	OXTPlatformMessageHandler handler;
//	void *context;
//};
//
//static OXTPlatformMessageSpec s_platform_messages[] =
//{
//    // MM-2012-02-22: Added support for ad management
//    {"mobileAdRegister", OXTHandleAdRegister, nil},
//    {"mobileAdCreate", OXTHandleAdCreate, nil},
//    {"mobileAdDelete", OXTHandleAdDelete, nil},
//    {"mobileAdGetVisible", OXTHandleAdGetVisible, nil},
//    {"mobileAdSetVisible", OXTHandleAdSetVisible, nil},
//    {"mobileAdGetTopLeft", OXTHandleAdGetTopLeft, nil},
//    {"mobileAdSetTopLeft", OXTHandleAdSetTopLeft, nil},
//    {"mobileAds", OXTHandleAds, nil},
//    {"iphoneAdRegister", OXTHandleAdRegister, nil},
//    {"iphoneAdCreate", OXTHandleAdCreate, nil},
//    {"iphoneAdDelete", OXTHandleAdDelete, nil},
//    {"iphoneAdGetVisible", OXTHandleAdGetVisible, nil},
//    {"iphoneAdSetVisible", OXTHandleAdSetVisible, nil},
//    {"iphoneAdGetTopLeft", OXTHandleAdGetTopLeft, nil},
//    {"iphoneAdSetTopLeft", OXTHandleAdSetTopLeft, nil},
//    {"iphoneAds", OXTHandleAds, nil},
//    
//	{"libUrlDownloadToFile", OXTHandleLibUrlDownloadToFile, nil},    
//    
//    {"mobileStartTrackingSensor", OXTHandleStartTrackingSensor, nil},
//    {"mobileStopTrackingSensor", OXTHandleStopTrackingSensor, nil},
//    {"mobileSensorReading", OXTHandleSensorReading, nil},
//    {"mobileSensorAvailable", OXTHandleSensorAvailable, nil},	
//    
//    // MM-2012-02-11: Added support old style senseor syntax
//	/* DEPRECATED */ {"iphoneCanTrackLocation", OXTHandleCanTrackLocation, nil},
//	/* DEPRECATED */ {"iphoneStartTrackingLocation", OXTHandleLocationTrackingState, (void *)true},
//	/* DEPRECATED */ {"iphoneStopTrackingLocation", OXTHandleLocationTrackingState, (void *)false},
//	/* DEPRECATED */ {"iphoneCurrentLocation", OXTHandleCurrentLocation, nil},
//	/* DEPRECATED */ {"mobileCanTrackLocation", OXTHandleCanTrackLocation, nil},
//    /* DEPRECATED */ {"mobileStartTrackingLocation", OXTHandleLocationTrackingState, (void *)true},
//	/* DEPRECATED */ {"mobileStopTrackingLocation", OXTHandleLocationTrackingState, (void *)false},
//	/* DEPRECATED */ {"mobileCurrentLocation", OXTHandleCurrentLocation, nil},
//	
//	/* DEPRECATED */ {"iphoneCanTrackHeading", OXTHandleCanTrackHeading, nil},
//	/* DEPRECATED */ {"iphoneStartTrackingHeading", OXTHandleHeadingTrackingState, (void *)true},
//	/* DEPRECATED */ {"iphoneStopTrackingHeading", OXTHandleHeadingTrackingState, (void *)false},
//	/* DEPRECATED */ {"iphoneCurrentHeading", OXTHandleCurrentHeading, nil},
//	{"iphoneSetHeadingCalibrationTimeout", OXTHandleSetHeadingCalibrationTimeout, nil},
//	{"iphoneHeadingCalibrationTimeout", OXTHandleHeadingCalibrationTimeout, nil},
//	/* DEPRECATED */ {"mobileCanTrackHeading", OXTHandleCanTrackHeading, nil},
//    /* DEPRECATED */ {"mobileStartTrackingHeading", OXTHandleHeadingTrackingState, (void *)true},
//	/* DEPRECATED */ {"mobileStopTrackingHeading", OXTHandleHeadingTrackingState, (void *)false},
//	/* DEPRECATED */ {"mobileCurrentHeading", OXTHandleCurrentHeading, nil},
//    
//    /* DEPRECATED */ {"iphoneEnableAccelerometer", OXTHandleAccelerometerEnablement, (void *)true},
//	/* DEPRECATED */ {"iphoneDisableAccelerometer", OXTHandleAccelerometerEnablement, (void *)false},
//	/* DEPRECATED */ {"mobileEnableAccelerometer", OXTHandleAccelerometerEnablement, (void *)true},
//	/* DEPRECATED */ {"mobileDisableAccelerometer", OXTHandleAccelerometerEnablement, (void *)false},
//
//    {"mobileBusyIndicatorStart", OXTHandleStartBusyIndicator, nil},
//    {"mobileBusyIndicatorStop", OXTHandleStopBusyIndicator, nil},
//    {"iphoneBusyIndicatorStart", OXTHandleStartBusyIndicator, nil},
//    {"iphoneBusyIndicatorStop", OXTHandleStopBusyIndicator, nil},
//    
//    {"mobileBeep", OXTHandleBeep, nil},
//    {"mobileVibrate", OXTHandleVibrate, nil},
//    {"iphoneBeep", OXTHandleBeep, nil},
//    {"iphoneVibrate", OXTHandleVibrate, nil},
//	
//    {"iphoneComposeTextMessage", OXTHandleComposeTextMessage, nil},
//    {"iphoneCanComposeTextMessage", OXTHandleCanComposeTextMessage, nil},
//    {"mobileComposeTextMessage", OXTHandleComposeTextMessage, nil},
//    {"mobileCanComposeTextMessage", OXTHandleCanComposeTextMessage, nil},
//    
//    {"iphoneCameraFeatures", OXTHandleCameraFeatures, nil},
//	{"mobileCameraFeatures", OXTHandleCameraFeatures, nil},
//	{"iphonePickPhoto", OXTHandlePickPhoto, nil},
//	{"mobilePickPhoto", OXTHandlePickPhoto, nil},
//	
//	{"iphonePickDate", OXTHandlePickDate, nil},
//    {"mobilePickDate", OXTHandlePickDate, nil},
//    {"mobilePickTime", OXTHandlePickTime, nil},
//    {"mobilePickDateAndTime", OXTHandlePickDateAndTime, nil},
//    
//	{"iphonePick", OXTHandlePick, nil},
//    {"mobilePick", OXTHandlePick, nil},
//    
//    {"mobilePickMedia", OXTHandlePickMedia, nil},
//    {"iphonePickMedia", OXTHandleIPhonePickMedia, nil},
//
//	{"revMail", OXTHandleRevMail, nil},
//	{"iphoneCanSendMail", OXTHandleCanSendMail, nil},
//	{"iphoneComposeMail", OXTHandleComposePlainMail, nil},
//	{"iphoneComposeUnicodeMail", OXTHandleComposeUnicodeMail, nil},
//	{"iphoneComposeHtmlMail", OXTHandleComposeHtmlMail, nil},
//	{"mobileCanSendMail", OXTHandleCanSendMail, nil},
//	{"mobileComposeMail", OXTHandleComposePlainMail, nil},
//	{"mobileComposeUnicodeMail", OXTHandleComposeUnicodeMail, nil},
//	{"mobileComposeHtmlMail", OXTHandleComposeHtmlMail, nil},
//
//	{"iphoneDeviceOrientation", OXTHandleDeviceOrientation, nil},
//	{"iphoneOrientation", OXTHandleOrientation, nil},
//	{"iphoneAllowedOrientations", OXTHandleAllowedOrientations, nil},
//	{"iphoneSetAllowedOrientations", OXTHandleSetAllowedOrientations, nil},
//	{"iphoneOrientationLocked", OXTHandleOrientationLocked, nil},
//	{"iphoneLockOrientation", OXTHandleLockOrientation, nil},
//	{"iphoneUnlockOrientation", OXTHandleUnlockOrientation, nil},
//	{"mobileDeviceOrientation", OXTHandleDeviceOrientation, nil},
//	{"mobileOrientation", OXTHandleOrientation, nil},
//	{"mobileAllowedOrientations", OXTHandleAllowedOrientations, nil},
//	{"mobileSetAllowedOrientations", OXTHandleSetAllowedOrientations, nil},
//	{"mobileLockOrientation", OXTHandleLockOrientation, nil},
//	{"mobileUnlockOrientation", OXTHandleUnlockOrientation, nil},
//	{"mobileOrientationLocked", OXTHandleOrientationLocked, nil},
//    
//    {"mobileGetDeviceToken", OXTHandleGetDeviceToken, nil},
//    {"mobileGetLaunchUrl", OXTHandleGetLaunchUrl, nil},
//    {"iphoneGetDeviceToken", OXTHandleGetDeviceToken, nil},
//    {"iphoneGetLaunchUrl", OXTHandleGetLaunchUrl, nil},
//
//	{"iphoneSetStatusBarStyle", OXTHandleSetStatusBarStyle, nil},
//	{"iphoneShowStatusBar", OXTHandleShowStatusBar, nil},
//	{"iphoneHideStatusBar", OXTHandleHideStatusBar, nil},
//    {"mobileSetStatusBarStyle", OXTHandleSetStatusBarStyle, nil},
//	{"mobileShowStatusBar", OXTHandleShowStatusBar, nil},
//	{"mobileHideStatusBar", OXTHandleHideStatusBar, nil},
//    
//	{"iphoneSetKeyboardType", OXTHandleSetKeyboardType, nil},
//	{"iphoneSetKeyboardReturnKey", OXTHandleSetKeyboardReturnKey, nil},
//    {"mobileSetKeyboardType", OXTHandleSetKeyboardType, nil},
//    {"mobileSetKeyboardReturnKey", OXTHandleSetKeyboardReturnKey, nil},
//    
//	{"iphoneDeviceResolution", OXTHandleDeviceResolution, nil},
//	{"iphoneUseDeviceResolution", OXTHandleUseDeviceResolution, nil},
//	{"iphoneDeviceScale", OXTHandleDeviceScale, nil},
//    {"mobileDeviceResolution", OXTHandleDeviceResolution, nil},
//    {"mobileUseDeviceResolution", OXTHandleUseDeviceResolution, nil},
//    {"mobileDeviceScale", OXTHandleDeviceScale, nil},
//	{"mobilePixelDensity", OXTHandlePixelDensity, nil},
//
//	{"mobileBuildInfo", OXTHandleBuildInfo, nil},
//
//    {"mobileCanMakePurchase", OXTHandleCanMakePurchase, nil},
//	{"mobileEnablePurchaseUpdates", OXTHandleEnablePurchaseUpdates, nil},
//	{"mobileDisablePurchaseUpdates", OXTHandleDisablePurchaseUpdates, nil},
//	{"mobileRestorePurchases", OXTHandleRestorePurchases, nil},
//	{"mobilePurchases", OXTHandlePurchaseList, nil},
//	{"mobilePurchaseCreate", OXTHandlePurchaseCreate, nil},
//	{"mobilePurchaseState", OXTHandlePurchaseState, nil},
//	{"mobilePurchaseError", OXTHandlePurchaseError, nil},
//	{"mobilePurchaseGet", OXTHandlePurchaseGet, nil},
//	{"mobilePurchaseSet", OXTHandlePurchaseSet, nil},
//	{"mobilePurchaseSendRequest", OXTHandlePurchaseSendRequest, nil},
//	{"mobilePurchaseConfirmDelivery", OXTHandlePurchaseConfirmDelivery, nil},
//    {"mobilePurchaseVerify", OXTHandlePurchaseVerify, nil},
//    {"iphoneRequestProductDetails", OXTHandleRequestProductDetails, nil},
//    
//	{"iphoneControlCreate", OXTHandleControlCreate, nil},
//	{"iphoneControlDelete", OXTHandleControlDelete, nil},
//	{"iphoneControlSet", OXTHandleControlSet, nil},
//	{"iphoneControlGet", OXTHandleControlGet, nil},
//	{"iphoneControlDo", OXTHandleControlDo, nil},
//	{"iphoneControlTarget", OXTHandleControlTarget, nil},
//	{"iphoneControls", OXTHandleControlList, nil},
//	{"mobileControlCreate", OXTHandleControlCreate, nil},
//	{"mobileControlDelete", OXTHandleControlDelete, nil},
//	{"mobileControlSet", OXTHandleControlSet, nil},
//	{"mobileControlGet", OXTHandleControlGet, nil},
//	{"mobileControlDo", OXTHandleControlDo, nil},
//	{"mobileControlTarget", OXTHandleControlTarget, nil},
//	{"mobileControls", OXTHandleControlList, nil},
//
//	{"iphonePreferredLanguages", OXTHandlePreferredLanguages, nil},
//	{"mobilePreferredLanguages", OXTHandlePreferredLanguages, nil},
//	{"iphoneCurrentLocale", OXTHandleCurrentLocale, nil},
//	{"mobileCurrentLocale", OXTHandleCurrentLocale, nil},
//    
//    {"iphoneApplicationIdentifier", OXTHandleApplicationIdentifier, nil},
//    {"iphoneSystemIdentifier", OXTHandleSystemIdentifier, nil},
//    
//	{"iphoneSetReachabilityTarget", OXTHandleSetReachabilityTarget, nil},
//	{"iphoneReachabilityTarget", OXTHandleReachabilityTarget, nil},
//    
//    // MM-2012-02-09: Add support for multi channel sound syntax
//    {"mobilePlaySoundOnChannel", OXTHandlePlaySoundOnChannel, nil},
//	{"mobilePausePlayingOnChannel", OXTHandlePausePlayingOnChannel},
//	{"mobileResumePlayingOnChannel", OXTHandleResumePlayingOnChannel},
//	{"mobileStopPlayingOnChannel", OXTHandleStopPlayingOnChannel, nil},
//	{"mobileDeleteSoundChannel", OXTHandleDeleteSoundChannel, nil},
//	{"mobileSetSoundChannelVolume", OXTHandleSetSoundChannelVolume, nil},
//	{"mobileSoundChannelVolume", OXTHandleSoundChannelVolume, nil},
//	{"mobileSoundChannelStatus", OXTHandleSoundChannelStatus, nil},
//	{"mobileSoundOnChannel", OXTHandleSoundOnChannel, nil},
//	{"mobileNextSoundOnChannel", OXTHandleNextSoundOnChannel, nil},
//	{"mobileSoundChannels", OXTHandleSoundChannels, nil},
//	{"iphonePlaySoundOnChannel", OXTHandlePlaySoundOnChannel, nil},
//	{"iphonePausePlayingOnChannel", OXTHandlePausePlayingOnChannel},
//	{"iphoneResumePlayingOnChannel", OXTHandleResumePlayingOnChannel},
//	{"iphoneStopPlayingOnChannel", OXTHandleStopPlayingOnChannel, nil},
//	{"iphoneDeleteSoundChannel", OXTHandleDeleteSoundChannel, nil},
//	{"iphoneSetSoundChannelVolume", OXTHandleSetSoundChannelVolume, nil},
//	{"iphoneSoundChannelVolume", OXTHandleSoundChannelVolume, nil},
//	{"iphoneSoundChannelStatus", OXTHandleSoundChannelStatus, nil},
//	{"iphoneSoundOnChannel", OXTHandleSoundOnChannel, nil},
//	{"iphoneNextSoundOnChannel", OXTHandleNextSoundOnChannel, nil},
//	{"iphoneSoundChannels", OXTHandleSoundChannels, nil},
//    // MM-2012-09-07: Added support for setting the category of the current audio session (how mute button is handled etc.)
//    {"iphoneSetAudioCategory", OXTHandleSetAudioCategory, nil},
//    {"mobileSetAudioCategory", OXTHandleSetAudioCategory, nil},
//    
//    {"iphoneSetDoNotBackupFile", OXTHandleFileSetDoNotBackup, nil},
//    {"iphoneDoNotBackupFile", OXTHandleFileGetDoNotBackup, nil},
//    {"iphoneSetFileDataProtection", OXTHandleFileSetDataProtection, nil},
//    {"iphoneFileDataProtection", OXTHandleFileGetDataProtection, nil},
//    
//	{"iphoneLockIdleTimer", OXTHandleLockIdleTimer, nil},
//	{"mobileLockIdleTimer", OXTHandleLockIdleTimer, nil},
//	{"iphoneUnlockIdleTimer", OXTHandleUnlockIdleTimer, nil},
//	{"mobileUnlockIdleTimer", OXTHandleUnlockIdleTimer, nil},
//	{"iphoneIdleTimerLocked", OXTHandleIdleTimerLocked, nil},
//	{"mobileIdleTimerLocked", OXTHandleIdleTimerLocked, nil},
//    
//    {"mobileCreateLocalNotification", OXTHandleCreateLocalNotification, nil},
//    {"mobileGetRegisteredNotifications", OXTHandleGetRegisteredNotifications, nil},
//    {"mobileGetNotificationDetails", OXTHandleGetNotificationDetails, nil},
//    {"mobileCancelLocalNotification", OXTHandleCancelLocalNotification, nil},
//    {"mobileCancelAllLocalNotifications", OXTHandleCancelAllLocalNotifications, nil},
//    {"iphoneCreateLocalNotification", OXTHandleCreateLocalNotification, nil},
//    {"iphoneGetRegisteredNotifications", OXTHandleGetRegisteredNotifications, nil},
//    {"iphoneCancelLocalNotification", OXTHandleCancelLocalNotification, nil},
//    {"iphoneCancelAllLocalNotifications", OXTHandleCancelAllLocalNotifications, nil},
//    
//    {"iphoneGetNotificationBadgeValue", OXTHandleGetNotificationBadgeValue, nil},
//    {"iphoneSetNotificationBadgeValue", OXTHandleSetNotificationBadgeValue, nil},
//    
//	{"iphoneActivityIndicatorStart", OXTHandleStartActivityIndicator, nil},
//	{"iphoneActivityIndicatorStop", OXTHandleStopActivityIndicator, nil},
//    
//	{"iphoneExportImageToAlbum", OXTHandleExportImageToAlbum, nil},
//    {"mobileExportImageToAlbum", OXTHandleExportImageToAlbum, nil},
//    
//	{"iphoneSetRedrawInterval", OXTHandleSetRedrawInterval, nil},
//	
//    // MW-2012-02-15: [[ Bug 9985 ]] Control whether the autorotation animation happens
//    //   or not.
//	{"iphoneSetAnimateAutorotation", OXTHandleSetAnimateAutorotation, nil},
//
//    {"mobilePickContact", OXTHandlePickContact, nil},
//    {"mobileShowContact", OXTHandleShowContact, nil},
//    {"mobileGetContactData", OXTHandleGetContactData, nil},
//    {"mobileUpdateContact", OXTHandleUpdateContact, nil},
//    {"mobileCreateContact", OXTHandleCreateContact, nil},
//    {"mobileAddContact", OXTHandleAddContact, nil},
//    {"mobileFindContact", OXTHandleFindContact, nil},
//    {"mobileRemoveContact", OXTHandleRemoveContact, nil},
//
//    {"mobileShowEvent", OXTHandleShowEvent, nil},                     // ???                      // UI
//    {"mobileGetEventData", OXTHandleGetEventData, nil},               // get calendar data for
//    {"mobileCreateEvent", OXTHandleCreateEvent, nil},
//    {"mobileUpdateEvent", OXTHandleUpdateEvent, nil},
//    {"mobileAddEvent", OXTHandleAddEvent, nil},
//    {"mobileGetCalendarsEvent", OXTHandleGetCalendarsEvent, nil},
//    {"mobileFindEvent", OXTHandleFindEvent, nil},
//    {"mobileRemoveEvent", OXTHandleRemoveEvent, nil},
//	
//	{"iphoneClearTouches", OXTHandleClearTouches, nil},
//	{"mobileClearTouches", OXTHandleClearTouches, nil},
//    
//    {nil, nil, nil}
//};

//Exec_stat OXTHandlePlatformMessage(Handler_type p_type, const OXTString& p_message, OXTParameter *p_parameters)
//{
//	for(uint32_t i = 0; s_platform_messages[i] . message != nil; i++)
//		if (p_message == s_platform_messages[i] . message)
//			return s_platform_messages[i] . handler(s_platform_messages[i] . context, p_parameters);
//	
//	return ES_NOT_HANDLED;
//}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemGetIdentifierForVendor(OXTStringRef& r_identifier)
{
    // not applicable on android
    return false;
}

bool OXTSystemEnableRemoteControl()
{
    // not applicable on android
    return false;
}

bool OXTSystemDisableRemoteControl()
{
    // not applicable on android
    return false;
}

bool OXTSystemGetRemoteControlEnabled(bool& r_enabled)
{
    // not applicable on android
    return false;
}

bool OXTSystemSetRemoteControlDisplayProperties(OXTExecContext& ctxt, OXTArrayRef p_array)
{
    // not applicable on android
    return false;
}

