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
#include "mcio.h"
#include "system.h"

#include "exec.h"
#include "globals.h"
#include "scriptresult.h"
#include "osspec.h"
#include "mcerror.h"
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

bool MCS_registry_split_key(MCStringRef p_path, MCStringRef& r_root, MCStringRef& r_key)
{
	uindex_t t_length = MCStringGetLength(p_path);
	uindex_t t_offset = t_length;
	if (!MCStringFirstIndexOfChar(p_path, '\\', 0, kMCStringOptionCompareExact, t_offset))
	{
		t_offset = t_length;
	}
	return MCStringCopySubstring(p_path, MCRangeMake(0, t_offset), r_root) &&
		MCStringCopySubstring(p_path, MCRangeMake(t_offset + 1, t_length), r_key);
}

bool MCS_registry_split_key(MCStringRef p_path, MCStringRef& r_root, MCStringRef& r_key, MCStringRef& r_value)
{
	// only copy components out if they are present - <ROOT>\<KEY>\<VALUE>, <ROOT>\<VALUE>, <ROOT>
	// (components may be empty)
	bool t_success = true;
	uindex_t t_length = MCStringGetLength(p_path);
	uindex_t t_path_offset = t_length;
	uindex_t t_value_offset = t_length;
	if (MCStringLastIndexOfChar(p_path, '\\', t_length, kMCStringOptionCompareExact, t_value_offset))
	{
		if (MCStringFirstIndexOfChar(p_path, '\\', 0, kMCStringOptionCompareExact, t_path_offset))
		{
			if (t_value_offset > t_path_offset)
				t_success = t_success && MCStringCopySubstring(p_path, MCRangeMakeMinMax(t_path_offset + 1, t_value_offset), r_key);
		}
		t_success = t_success && MCStringCopySubstring(p_path, MCRangeMakeMinMax(t_value_offset + 1, t_length), r_value);
	}
	return t_success && MCStringCopySubstring(p_path, MCRangeMake(0, t_path_offset), r_root);
}

bool MCS_registry_root_to_hkey(MCStringRef p_root, HKEY& r_hkey)
{
	for (uindex_t i = 0 ; i < ELEMENTS(Regkeys) ; i++)
	{
		if (MCStringIsEqualToCString(p_root, Regkeys[i].token, kMCCompareCaseless))
		{
			r_hkey = Regkeys[i].key;
			return true;
		}
	}
	return false;
}

bool MCS_registry_root_to_hkey(MCStringRef p_root, HKEY& r_hkey, uint32_t& x_access_mode)
{
	for (uindex_t i = 0 ; i < ELEMENTS(Regkeys) ; i++)
	{
		if (MCStringIsEqualToCString(p_root, Regkeys[i].token, kMCCompareCaseless))
		{
			r_hkey = Regkeys[i].key;
			if (MCOSVersionGetCurrent() >= MCOSVersionMake(5,1,0))
				x_access_mode |= Regkeys[i].mode;
			return true;
		}
	}
	return false;
}

bool MCS_registry_type_to_string(uint32_t p_type, MCStringRef& r_string)
{
	for (uindex_t i = 0 ; i < ELEMENTS(RegDatatypes) ; i++)
	{
		if (p_type == RegDatatypes[i].type)
		{
			r_string = MCSTR(RegDatatypes[i].token);
			return true;
		}
	}

    // SN-2014-11-18: [[ Bug 14052 ]] Avoid to return a nil string (the result is not checked anyway).
    r_string = MCValueRetain(kMCEmptyString);
	return false;
}

MCSRegistryValueType MCS_registry_type_from_string(MCStringRef p_string)
{
	if (p_string != nil)
	{
		for (uindex_t i = 0; i < ELEMENTS(RegDatatypes); i++)
		{
			if (MCStringIsEqualToCString(p_string, RegDatatypes[i].token, kMCCompareCaseless))
				return (MCSRegistryValueType)RegDatatypes[i].type;
		}
	}

	return kMCSRegistryValueTypeSz;
}

class MCAutoRegistryKey
{
public:
	MCAutoRegistryKey(void)
	{
		m_key = NULL;
	}

	~MCAutoRegistryKey(void)
	{
		if (m_key != NULL)
			RegCloseKey(m_key);
	}

	HKEY operator = (HKEY value)
	{
		MCAssert(m_key == NULL);
		m_key = value;
		return m_key;
	}

	HKEY* operator & (void)
	{
		MCAssert(m_key == NULL);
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

bool MCWindowsRegistry::QueryRegistry(MCStringRef p_key, MCValueRef& r_value, MCStringRef& r_type, MCStringRef& r_error)
{
    MCAutoStringRef t_root, t_key, t_value;
    
    r_value = r_error = nil;
    
    //key = full path info such as: HKEY_LOCAL_MACHINE\\Software\\..\\valuename
	if (!MCS_registry_split_key(p_key, &t_root, &t_key, &t_value))
        return false;
    
    if (*t_value == nil)
    {
        /* RESULT */ //MCScriptResultSet("no key");
		r_error = MCSTR("no key");
		r_value = MCValueRetain(kMCEmptyString);
		return true;
    }
    
    if (*t_key == nil)
        t_key = kMCEmptyString;
    
    HKEY t_hkey;
    MCAutoRegistryKey t_regkey;
    
    uint32_t t_access_mode = KEY_READ;
    
	MCAutoStringRefAsWString t_key_wstr;
	/* UNCHECKED */ t_key_wstr.Lock(*t_key);
	
	if (!MCS_registry_root_to_hkey(*t_root, t_hkey, t_access_mode) ||
        (RegOpenKeyExW(t_hkey, *t_key_wstr, 0, t_access_mode, &t_regkey) != ERROR_SUCCESS))
    {
        /* RESULT */ //MCScriptResultSet("bad key");
		r_error = MCSTR("bad key");
		return true;
    }
    
    LONG err = 0;
	MCAutoArray<BYTE> t_buffer;
    DWORD t_buffer_len = 0;
    DWORD t_type;
    
	MCAutoStringRefAsWString t_value_wstr;
	/* UNCHECKED */ t_value_wstr.Lock(*t_value);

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
			r_value = MCValueRetain(kMCEmptyString);
			MCS_registry_type_to_string(t_type, r_type);
		}
		else if (err == ERROR_SUCCESS)
        {
			// Sets the type
			MCS_registry_type_to_string(t_type, r_type);

			// Convert the value from the registry to the appropriate value type
			switch (t_type)
			{
			case REG_LINK:
				if (!MCStringCreateWithChars((const unichar_t*)t_buffer.Ptr(), t_buffer_len/2, (MCStringRef&)r_value))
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
     
					return MCStringCreateWithChars((unichar_t*)t_buffer.Ptr(), t_unicode_len, (MCStringRef&)r_value);
				}

			case REG_NONE:
				{
					// No data. Return an empty string ref as the nearest equivalent
					r_value = MCValueRetain(kMCEmptyString);
					break;
				}
				
			case REG_DWORD:
			case REG_QWORD:
			case REG_BINARY:
			default:
				{
					// Binary or unsupported type. Return as a binary blob
					// (For compatibility with existing scripts, DWORD and QWORD are binary)
					MCAutoDataRef t_data;
					if (!MCDataCreateWithBytes((const byte_t*)t_buffer.Ptr(), t_buffer_len, (MCDataRef&)t_data))
						return false;

					r_value = MCValueRetain(*t_data);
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
        MCAutoStringRef t_alt_key;
        MCAutoStringRefAsWString t_alt_key_wstr;
        if (MCStringIsEmpty(*t_key))
            t_alt_key = *t_value;
        else
            /* UNCHECKED */ MCStringFormat(&t_alt_key, "%@\\%@", *t_key, *t_value);
        /* UNCHECKED */ t_alt_key_wstr.Lock(*t_alt_key);
        
        MCAutoRegistryKey t_alt_regkey;
        err = RegOpenKeyExW(t_hkey, *t_alt_key_wstr, 0, t_access_mode, &t_alt_regkey);
        if (err == ERROR_SUCCESS)
        {
            // Key exists
            r_value = MCValueRetain(kMCEmptyString);
            MCS_registry_type_to_string(REG_NONE, r_type);
        }
    }
    
    if (err != ERROR_SUCCESS)
    {
        errno = err;
        r_error = MCSTR("can't find key");
        return true;
    }
    
    return true;
}

bool MCWindowsRegistry::SetRegistry(MCStringRef p_key, MCValueRef p_value, MCSRegistryValueType p_type, MCStringRef& r_error)
{
    MCAutoStringRef t_root, t_key, t_value;
    HKEY t_root_hkey;
    
	if (!MCS_registry_split_key(p_key, &t_root, &t_key, &t_value))
        return false;
    
    if (!MCS_registry_root_to_hkey(*t_root, t_root_hkey))
    {
        /* RESULT */ //MCScriptResultSet("bad key");
		r_error = MCSTR("bad key");
		return true;
    }
    if (*t_key == nil)
    {
        /* RESULT */ //MCScriptResultSet("bad key specified");
		r_error = MCSTR("bad key specified");
		return true;
    }
    
    MCAutoRegistryKey t_regkey;
    DWORD t_keystate;
    
	MCAutoStringRefAsWString t_key_wstr;
	/* UNCHECKED */ t_key_wstr.Lock(*t_key);

    if (RegCreateKeyExW(t_root_hkey, *t_key_wstr, 0, NULL, REG_OPTION_NON_VOLATILE,
                        KEY_ALL_ACCESS, NULL, &t_regkey, &t_keystate) != ERROR_SUCCESS)
    {
        MCS_seterrno(GetLastError());
        /* RESULT */ //MCScriptResultSet("can't create key");
		r_error = MCSTR("can't create key");
		return true;
    }
    
	MCAutoStringRefAsWString t_value_wstr;
	/* UNCHECKED */ t_value_wstr.Lock(*t_value);

    if (MCValueIsEmpty(p_value))
    {//delete this value
        if ((errno = RegDeleteValueW(*t_regkey, *t_value_wstr)) != ERROR_SUCCESS)
        {
            MCS_seterrno(GetLastError());
            /* RESULT */ //MCScriptResultSet("can't delete value");
			r_error = MCSTR("can't delete value");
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
				if (MCValueGetTypeCode(p_value) != kMCValueTypeCodeString)
					return false;

				MCAutoStringRefAsWString t_wstring;
				/* UNCHECKED */ t_wstring.Lock((MCStringRef)p_value);

				// NOTE: for string types, the length *must* include the terminating NULL
				if (RegSetValueExW(*t_regkey, *t_value_wstr, 0, t_type, 
					(const BYTE*)*t_wstring, (MCStringGetLength((MCStringRef)p_value) + 1) * sizeof(unichar_t)) == ERROR_SUCCESS)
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
				if (MCValueGetTypeCode(p_value) != kMCValueTypeCodeData)
					return false;

				if (RegSetValueExW(*t_regkey, *t_value_wstr, 0, t_type,
					MCDataGetBytePtr((MCDataRef)p_value), MCDataGetLength((MCDataRef)p_value)) == ERROR_SUCCESS)
				{
					r_error = nil;
					return true;
				}
				break;
			}
		}
        
		// If we get to this point, something failed
		MCS_seterrno(GetLastError());
		r_error = MCSTR("can't set value");
		return true;
    }
    
	// Shouldn't get here
	MCAssert(false);
	return false;
}

bool MCWindowsRegistry::DeleteRegistry(MCStringRef p_key, MCStringRef& r_error)
{
    MCAutoStringRef t_root, t_key;
    
    if (!MCS_registry_split_key(p_key, &t_root, &t_key))
        return false;
    
    HKEY hkey = NULL;
    
    if (MCStringIsEmpty(*t_key))
    {
        /* RESULT */ //MCScriptResultSet("no key");
		r_error = MCSTR("no key");
        return true;
    }
    
	if (!MCS_registry_root_to_hkey(*t_root, hkey))
    {
        /* RESULT */ //MCScriptResultSet("bad key");
		r_error = MCSTR("bad key");
		return true;
    }

	MCAutoStringRefAsWString t_key_wstr;
	/* UNCHECKED */ t_key_wstr.Lock(*t_key);

    LSTATUS t_error;
	t_error = SHDeleteKeyW(hkey, *t_key_wstr);

    if (t_error != ERROR_SUCCESS)
    {
        /* RESULT */ //MCScriptResultSet("could not delete key");
		r_error = MCSTR("could not delete key");
		return true;
    }
    else
    {
        /* RESULT */ MCScriptResultClear();
        r_error = nil;
        return true;
    }
}

bool MCWindowsRegistry::ListRegistry(MCStringRef p_path, MCListRef& r_list, MCStringRef& r_error)
{
    MCAutoStringRef t_root, t_key;
    HKEY t_hkey;
    MCAutoRegistryKey t_regkey;
    
    if (!MCS_registry_split_key(p_path, &t_root, &t_key))
        return false;

	MCAutoStringRefAsWString t_key_wstr;
	/* UNCHECKED */ t_key_wstr.Lock(*t_key);

    if (!MCS_registry_root_to_hkey(*t_root, t_hkey) ||
        RegOpenKeyExW(t_hkey, *t_key_wstr, 0, KEY_READ, &t_regkey) != ERROR_SUCCESS)
    {
        r_error = MCSTR("bad key");
		return true;
    }
    
    MCAutoListRef t_list;
    if (!MCListCreateMutable('\n', &t_list))
        return false;
    
    // OXT-Beyond: (The names came in the computer's own code page, with a "?" for
    // each letter that it does not have.)
    DWORD t_max_key_length;
    if (ERROR_SUCCESS != RegQueryInfoKeyW(*t_regkey, NULL, NULL, NULL, NULL, &t_max_key_length, NULL, NULL, NULL, NULL, NULL, NULL))
        return false;
    
    DWORD t_index = 0;
    MCAutoArray<unichar_t> t_buffer;
    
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
            MCAutoStringRef t_name;
            if (!MCStringCreateWithChars(t_buffer.Ptr(), t_name_length, &t_name) ||
                !MCListAppend(*t_list, *t_name))
                return false;
        }
        
        t_index += 1;
    }
    
    if (t_result != ERROR_NO_MORE_ITEMS)
        return false;
    
    r_error = nil;
    return MCListCopy(*t_list, r_list);
}
