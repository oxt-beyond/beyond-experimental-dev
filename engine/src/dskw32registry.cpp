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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

// The registry of Windows. (This was in dskw32.cpp.)

#include "prefix.h"

#include "globdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "objdefs.h"
#include "oxtio.h"
#include "system.h"

#include "exec.h"
#include "globals.h"
#include "scriptresult.h"
#include "osspec.h"
#include "oxterror.h"
#include "util.h"
#include "variable.h"

#include "dskw32registry.h"

#include <shlwapi.h>

////////////////////////////////////////////////////////////////////////////////

typedef struct
{ //struct for WIN registry
	const char *token;
	HKEY key;
	uint32_t mode;
}
reg_keytype;

static reg_keytype Regkeys[] = {  //WIN registry root keys struct
                                   {"HKEY_CLASSES_ROOT", HKEY_CLASSES_ROOT, 0},
                                   {"HKEY_CURRENT_USER", HKEY_CURRENT_USER, 0},
                                   {"HKEY_LOCAL_MACHINE", HKEY_LOCAL_MACHINE, 0},
                                   {"HKEY_LOCAL_MACHINE_32", HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY},
                                   {"HKEY_LOCAL_MACHINE_64", HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY},
                                   {"HKEY_USERS", HKEY_USERS, 0},
                                   {"HKEY_PERFORMANCE_DATA", HKEY_PERFORMANCE_DATA, 0},
                                   {"HKEY_CURRENT_CONFIG", HKEY_CURRENT_CONFIG, 0},
                                   {"HKEY_DYN_DATA", HKEY_DYN_DATA, 0}
                               };

typedef struct
{
	const char *token;
	DWORD type;
}
reg_datatype;

static reg_datatype RegDatatypes[] = {  //WIN registry value types struct
                                         {"binary", REG_BINARY},
                                         {"dword", REG_DWORD},
                                         {"dwordlittleendian", REG_DWORD_LITTLE_ENDIAN},
                                         {"dwordbigendian", REG_DWORD_BIG_ENDIAN},
                                         {"expandsz", REG_EXPAND_SZ},
                                         {"link", REG_LINK},
                                         {"multisz", REG_MULTI_SZ},
                                         {"none", REG_NONE},
                                         {"resourcelist", REG_RESOURCE_LIST},
                                         {"string", REG_SZ},
                                         {"sz", REG_SZ},
										 {"qword", REG_QWORD},
										 {"qwordlittleendian", REG_QWORD_LITTLE_ENDIAN}
                                     };

bool OXTS_registry_split_key(OXTStringRef p_path, OXTStringRef& r_root, OXTStringRef& r_key)
{
	uindex_t t_length = OXTStringGetLength(p_path);
	uindex_t t_offset = t_length;
	if (!OXTStringFirstIndexOfChar(p_path, '\\', 0, kOXTStringOptionCompareExact, t_offset))
	{
		t_offset = t_length;
	}
	return OXTStringCopySubstring(p_path, OXTRangeMake(0, t_offset), r_root) &&
		OXTStringCopySubstring(p_path, OXTRangeMake(t_offset + 1, t_length), r_key);
}

bool OXTS_registry_split_key(OXTStringRef p_path, OXTStringRef& r_root, OXTStringRef& r_key, OXTStringRef& r_value)
{
	// only copy components out if they are present - <ROOT>\<KEY>\<VALUE>, <ROOT>\<VALUE>, <ROOT>
	// (components may be empty)
	bool t_success = true;
	uindex_t t_length = OXTStringGetLength(p_path);
	uindex_t t_path_offset = t_length;
	uindex_t t_value_offset = t_length;
	if (OXTStringLastIndexOfChar(p_path, '\\', t_length, kOXTStringOptionCompareExact, t_value_offset))
	{
		if (OXTStringFirstIndexOfChar(p_path, '\\', 0, kOXTStringOptionCompareExact, t_path_offset))
		{
			if (t_value_offset > t_path_offset)
				t_success = t_success && OXTStringCopySubstring(p_path, OXTRangeMakeMinMax(t_path_offset + 1, t_value_offset), r_key);
		}
		t_success = t_success && OXTStringCopySubstring(p_path, OXTRangeMakeMinMax(t_value_offset + 1, t_length), r_value);
	}
	return t_success && OXTStringCopySubstring(p_path, OXTRangeMake(0, t_path_offset), r_root);
}

bool OXTS_registry_root_to_hkey(OXTStringRef p_root, HKEY& r_hkey)
{
	for (uindex_t i = 0 ; i < ELEMENTS(Regkeys) ; i++)
	{
		if (OXTStringIsEqualToCString(p_root, Regkeys[i].token, kOXTCompareCaseless))
		{
			r_hkey = Regkeys[i].key;
			return true;
		}
	}
	return false;
}

bool OXTS_registry_root_to_hkey(OXTStringRef p_root, HKEY& r_hkey, uint32_t& x_access_mode)
{
	for (uindex_t i = 0 ; i < ELEMENTS(Regkeys) ; i++)
	{
		if (OXTStringIsEqualToCString(p_root, Regkeys[i].token, kOXTCompareCaseless))
		{
			r_hkey = Regkeys[i].key;
			if (OXTOSVersionGetCurrent() >= OXTOSVersionMake(5,1,0))
				x_access_mode |= Regkeys[i].mode;
			return true;
		}
	}
	return false;
}

bool OXTS_registry_type_to_string(uint32_t p_type, OXTStringRef& r_string)
{
	for (uindex_t i = 0 ; i < ELEMENTS(RegDatatypes) ; i++)
	{
		if (p_type == RegDatatypes[i].type)
		{
			r_string = OXTSTR(RegDatatypes[i].token);
			return true;
		}
	}

    // SN-2014-11-18: [[ Bug 14052 ]] Avoid to return a nil string (the result is not checked anyway).
    r_string = OXTValueRetain(kOXTEmptyString);
	return false;
}

OXTSRegistryValueType OXTWindowsRegistry::RegistryTypeFromString(OXTStringRef p_string)
{
	if (p_string != nil)
	{
		for (uindex_t i = 0; i < ELEMENTS(RegDatatypes); i++)
		{
			if (OXTStringIsEqualToCString(p_string, RegDatatypes[i].token, kOXTCompareCaseless))
				return (OXTSRegistryValueType)RegDatatypes[i].type;
		}
	}

	return kOXTSRegistryValueTypeSz;
}

class OXTAutoRegistryKey
{
public:
	OXTAutoRegistryKey(void)
	{
		m_key = NULL;
	}

	~OXTAutoRegistryKey(void)
	{
		if (m_key != NULL)
			RegCloseKey(m_key);
	}

	HKEY operator = (HKEY value)
	{
		OXTAssert(m_key == NULL);
		m_key = value;
		return m_key;
	}

	HKEY* operator & (void)
	{
		OXTAssert(m_key == NULL);
		return &m_key;
	}

	HKEY operator * (void) const
	{
		return m_key;
	}

private:
	HKEY m_key;
};

////////////////////////////////////////////////////////////////////////////////

bool OXTWindowsRegistry::QueryRegistry(OXTStringRef p_key, OXTValueRef& r_value, OXTStringRef& r_type, OXTStringRef& r_error)
{
    OXTAutoStringRef t_root, t_key, t_value;
    
    r_value = r_error = nil;
    
    //key = full path info such as: HKEY_LOCAL_MACHINE\\Software\\..\\valuename
	if (!OXTS_registry_split_key(p_key, &t_root, &t_key, &t_value))
        return false;
    
    if (*t_value == nil)
    {
        /* RESULT */ //OXTScriptResultSet("no key");
		r_error = OXTSTR("no key");
		r_value = OXTValueRetain(kOXTEmptyString);
		return true;
    }
    
    if (*t_key == nil)
        t_key = kOXTEmptyString;
    
    HKEY t_hkey;
    OXTAutoRegistryKey t_regkey;
    
    uint32_t t_access_mode = KEY_READ;
    
	OXTAutoStringRefAsWString t_key_wstr;
	if (!t_key_wstr.Lock(*t_key))
		return false;
	
	if (!OXTS_registry_root_to_hkey(*t_root, t_hkey, t_access_mode) ||
        (RegOpenKeyExW(t_hkey, *t_key_wstr, 0, t_access_mode, &t_regkey) != ERROR_SUCCESS))
    {
        /* RESULT */ //OXTScriptResultSet("bad key");
		r_error = OXTSTR("bad key");
		return true;
    }
    
    LONG err = 0;
	OXTAutoArray<BYTE> t_buffer;
    DWORD t_buffer_len = 0;
    DWORD t_type;
    
	OXTAutoStringRefAsWString t_value_wstr;
	if (!t_value_wstr.Lock(*t_value))
		return false;

    //determine the size of value buffer needed
	err = RegQueryValueExW(*t_regkey, *t_value_wstr, 0, NULL, NULL, &t_buffer_len);
	if (err == ERROR_SUCCESS)
    {
        if (!t_buffer.New(t_buffer_len))
            return false;
		err = RegQueryValueExW(*t_regkey, *t_value_wstr, 0, &t_type, t_buffer.Ptr(), &t_buffer_len);
		if (err == ERROR_SUCCESS && t_buffer_len == 0)
		{
			// OXT-Beyond: a value of any type may have no data, as those have that
			// say which programs open a kind of file. (There was no value then, which
			// ended the engine.)
			r_value = OXTValueRetain(kOXTEmptyString);
			OXTS_registry_type_to_string(t_type, r_type);
		}
		else if (err == ERROR_SUCCESS)
        {
			// Sets the type
			OXTS_registry_type_to_string(t_type, r_type);

			// Convert the value from the registry to the appropriate value type
			switch (t_type)
			{
			case REG_LINK:
				if (!OXTStringCreateWithChars((const unichar_t*)t_buffer.Ptr(), t_buffer_len/2, (OXTStringRef&)r_value))
					return false;
				break;

			case REG_EXPAND_SZ:
			case REG_MULTI_SZ:
			case REG_SZ:
				{						
					DWORD t_unicode_len;
					t_unicode_len = t_buffer_len / 2;

					unichar_t *t_chars = (unichar_t*)t_buffer.Ptr();
					// Get rid of any trailing NULL character
					while(t_unicode_len > 0 && t_chars[t_unicode_len - 1] == '\0')
						t_unicode_len -= 1;
				
					if (t_type == REG_MULTI_SZ && t_unicode_len < t_buffer_len / 2)
						t_unicode_len += 1;
     
					return OXTStringCreateWithChars((unichar_t*)t_buffer.Ptr(), t_unicode_len, (OXTStringRef&)r_value);
				}

			case REG_NONE:
				{
					// No data. Return an empty string ref as the nearest equivalent
					r_value = OXTValueRetain(kOXTEmptyString);
					break;
				}
				
			case REG_DWORD:
			case REG_QWORD:
			case REG_BINARY:
			default:
				{
					// Binary or unsupported type. Return as a binary blob
					// (For compatibility with existing scripts, DWORD and QWORD are binary)
					OXTAutoDataRef t_data;
					if (!OXTDataCreateWithBytes((const byte_t*)t_buffer.Ptr(), t_buffer_len, (OXTDataRef&)t_data))
						return false;

					r_value = OXTValueRetain(*t_data);
					break;
				}
			}
        }
    }
    else if (err == ERROR_FILE_NOT_FOUND)
    {
        // The query may have been for a value that is really a key, either
        // with or without a default/un-named value attached to it. Try
        // opening the path to the value as a key.
        OXTAutoStringRef t_alt_key;
        OXTAutoStringRefAsWString t_alt_key_wstr;
        if (OXTStringIsEmpty(*t_key))
            t_alt_key = *t_value;
        else if (!OXTStringFormat(&t_alt_key, "%@\\%@", *t_key, *t_value))
            return false;
        if (!t_alt_key_wstr.Lock(*t_alt_key))
            return false;
        
        OXTAutoRegistryKey t_alt_regkey;
        err = RegOpenKeyExW(t_hkey, *t_alt_key_wstr, 0, t_access_mode, &t_alt_regkey);
        if (err == ERROR_SUCCESS)
        {
            // Key exists
            r_value = OXTValueRetain(kOXTEmptyString);
            OXTS_registry_type_to_string(REG_NONE, r_type);
        }
    }
    
    if (err != ERROR_SUCCESS)
    {
        errno = err;
        r_error = OXTSTR("can't find key");
        return true;
    }
    
    return true;
}

bool OXTWindowsRegistry::SetRegistry(OXTStringRef p_key, OXTValueRef p_value, OXTSRegistryValueType p_type, OXTStringRef& r_error)
{
    OXTAutoStringRef t_root, t_key, t_value;
    HKEY t_root_hkey;
    
	if (!OXTS_registry_split_key(p_key, &t_root, &t_key, &t_value))
        return false;
    
    if (!OXTS_registry_root_to_hkey(*t_root, t_root_hkey))
    {
        /* RESULT */ //OXTScriptResultSet("bad key");
		r_error = OXTSTR("bad key");
		return true;
    }
    if (*t_key == nil)
    {
        /* RESULT */ //OXTScriptResultSet("bad key specified");
		r_error = OXTSTR("bad key specified");
		return true;
    }
    
    OXTAutoRegistryKey t_regkey;
    DWORD t_keystate;
    
	OXTAutoStringRefAsWString t_key_wstr;
	if (!t_key_wstr.Lock(*t_key))
		return false;

    if (RegCreateKeyExW(t_root_hkey, *t_key_wstr, 0, NULL, REG_OPTION_NON_VOLATILE,
                        KEY_ALL_ACCESS, NULL, &t_regkey, &t_keystate) != ERROR_SUCCESS)
    {
        OXTS_seterrno(GetLastError());
        /* RESULT */ //OXTScriptResultSet("can't create key");
		r_error = OXTSTR("can't create key");
		return true;
    }
    
	OXTAutoStringRefAsWString t_value_wstr;
	if (!t_value_wstr.Lock(*t_value))
		return false;

    if (OXTValueIsEmpty(p_value))
    {//delete this value
        if ((errno = RegDeleteValueW(*t_regkey, *t_value_wstr)) != ERROR_SUCCESS)
        {
            OXTS_seterrno(GetLastError());
            /* RESULT */ //OXTScriptResultSet("can't delete value");
			r_error = OXTSTR("can't delete value");
        }
        return true;
    }
    else
    {
        // The type enumeration is designed to have values equivalent to the REG_* values
		DWORD t_type;
        t_type = (DWORD)p_type;

		switch (t_type)
		{
		case REG_SZ:
		case REG_EXPAND_SZ:
		case REG_MULTI_SZ:
		case REG_LINK:
			{
				// Expecting a StringRef type
				if (OXTValueGetTypeCode(p_value) != kOXTValueTypeCodeString)
					return false;

				OXTAutoStringRefAsWString t_wstring;
				if (!t_wstring.Lock((OXTStringRef)p_value))
					return false;

				// NOTE: for string types, the length *must* include the terminating NULL
				if (RegSetValueExW(*t_regkey, *t_value_wstr, 0, t_type, 
					(const BYTE*)*t_wstring, (OXTStringGetLength((OXTStringRef)p_value) + 1) * sizeof(unichar_t)) == ERROR_SUCCESS)
				{
					r_error = nil;
					return true;
				}
				break;
			}

		case REG_NONE:
			{
				// There is no value to set but the type still needs to be specified
				if (RegSetValueExW(*t_regkey, *t_value_wstr, 0, t_type, NULL, 0) == ERROR_SUCCESS)
				{
					r_error = nil;
					return true;
				}
				break;
			}

		case REG_BINARY:
		case REG_DWORD:
		case REG_DWORD_BIG_ENDIAN:
		case REG_QWORD:
		default:
			{
				// Expecting a DataRef type
				if (OXTValueGetTypeCode(p_value) != kOXTValueTypeCodeData)
					return false;

				if (RegSetValueExW(*t_regkey, *t_value_wstr, 0, t_type,
					OXTDataGetBytePtr((OXTDataRef)p_value), OXTDataGetLength((OXTDataRef)p_value)) == ERROR_SUCCESS)
				{
					r_error = nil;
					return true;
				}
				break;
			}
		}
        
		// If we get to this point, something failed
		OXTS_seterrno(GetLastError());
		r_error = OXTSTR("can't set value");
		return true;
    }
    
	// Shouldn't get here
	OXTAssert(false);
	return false;
}

bool OXTWindowsRegistry::DeleteRegistry(OXTStringRef p_key, OXTStringRef& r_error)
{
    OXTAutoStringRef t_root, t_key;
    
    if (!OXTS_registry_split_key(p_key, &t_root, &t_key))
        return false;
    
    HKEY hkey = NULL;
    
    if (OXTStringIsEmpty(*t_key))
    {
        /* RESULT */ //OXTScriptResultSet("no key");
		r_error = OXTSTR("no key");
        return true;
    }
    
	if (!OXTS_registry_root_to_hkey(*t_root, hkey))
    {
        /* RESULT */ //OXTScriptResultSet("bad key");
		r_error = OXTSTR("bad key");
		return true;
    }

	OXTAutoStringRefAsWString t_key_wstr;
	if (!t_key_wstr.Lock(*t_key))
		return false;

    LSTATUS t_error;
	t_error = SHDeleteKeyW(hkey, *t_key_wstr);

    if (t_error != ERROR_SUCCESS)
    {
        /* RESULT */ //OXTScriptResultSet("could not delete key");
		r_error = OXTSTR("could not delete key");
		return true;
    }
    else
    {
        /* RESULT */ OXTScriptResultClear();
        r_error = nil;
        return true;
    }
}

bool OXTWindowsRegistry::ListRegistry(OXTStringRef p_path, OXTListRef& r_list, OXTStringRef& r_error)
{
    OXTAutoStringRef t_root, t_key;
    HKEY t_hkey;
    OXTAutoRegistryKey t_regkey;
    
    if (!OXTS_registry_split_key(p_path, &t_root, &t_key))
        return false;

	OXTAutoStringRefAsWString t_key_wstr;
	if (!t_key_wstr.Lock(*t_key))
		return false;

    if (!OXTS_registry_root_to_hkey(*t_root, t_hkey) ||
        RegOpenKeyExW(t_hkey, *t_key_wstr, 0, KEY_READ, &t_regkey) != ERROR_SUCCESS)
    {
        r_error = OXTSTR("bad key");
		return true;
    }
    
    OXTAutoListRef t_list;
    if (!OXTListCreateMutable('\n', &t_list))
        return false;
    
    // OXT-Beyond: (The names came in the computer's own code page, with a "?" for
    // each letter that it does not have.)
    DWORD t_max_key_length;
    if (ERROR_SUCCESS != RegQueryInfoKeyW(*t_regkey, NULL, NULL, NULL, NULL, &t_max_key_length, NULL, NULL, NULL, NULL, NULL, NULL))
        return false;
    
    DWORD t_index = 0;
    OXTAutoArray<unichar_t> t_buffer;
    
    t_max_key_length++;
    if (!t_buffer.New(t_max_key_length))
        return false;
    
    LONG t_result = ERROR_SUCCESS;
    while (t_result == ERROR_SUCCESS)
    {
        DWORD t_name_length = t_max_key_length;
        t_result = RegEnumKeyExW(*t_regkey, t_index, (LPWSTR)t_buffer.Ptr(), &t_name_length, NULL, NULL, NULL, NULL);
        if (t_result == ERROR_SUCCESS)
        {
            OXTAutoStringRef t_name;
            if (!OXTStringCreateWithChars(t_buffer.Ptr(), t_name_length, &t_name) ||
                !OXTListAppend(*t_list, *t_name))
                return false;
        }
        
        t_index += 1;
    }
    
    if (t_result != ERROR_NO_MORE_ITEMS)
        return false;
    
    r_error = nil;
    return OXTListCopy(*t_list, r_list);
}
