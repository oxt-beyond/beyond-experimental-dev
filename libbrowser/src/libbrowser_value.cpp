/* Copyright (C) 2015 LiveCode Ltd.
 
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

#include <core.h>

#include "libbrowser.h"
#include "libbrowser_internal.h"

////////////////////////////////////////////////////////////////////////////////

void OXTBrowserValueClear(OXTBrowserValue &p_value)
{
	switch (p_value.type)
	{
		case kOXTBrowserValueTypeUTF8String:
			OXTCStringFree(p_value.utf8_string);
			break;
		
		case kOXTBrowserValueTypeList:
			OXTBrowserListRelease(p_value.array);
			break;
		
		case kOXTBrowserValueTypeDictionary:
			OXTBrowserDictionaryRelease(p_value.dictionary);
			break;
		
		default:
			break;
	}
	
	p_value.type = kOXTBrowserValueTypeNone;
}

bool OXTBrowserValueCopy(const OXTBrowserValue &p_src, OXTBrowserValue &r_dst)
{
	switch (p_src.type)
	{
		case kOXTBrowserValueTypeBoolean:
			return OXTBrowserValueSetBoolean(r_dst, p_src.boolean);
		
		case kOXTBrowserValueTypeInteger:
			return OXTBrowserValueSetInteger(r_dst, p_src.integer);
		
		case kOXTBrowserValueTypeDouble:
			return OXTBrowserValueSetDouble(r_dst, p_src.double_val);
		
		case kOXTBrowserValueTypeNone:
			OXTBrowserValueClear(r_dst);
			return true;
		
		case kOXTBrowserValueTypeUTF8String:
			return OXTBrowserValueSetUTF8String(r_dst, p_src.utf8_string);
		
		case kOXTBrowserValueTypeList:
			return OXTBrowserValueSetList(r_dst, p_src.array);
		
		case kOXTBrowserValueTypeDictionary:
			return OXTBrowserValueSetDictionary(r_dst, p_src.dictionary);
		
		default:
			// unknown type
			break;
	}
	
	return false;
}

bool OXTBrowserValueSetBoolean(OXTBrowserValue &self, bool p_value)
{
	OXTBrowserValueClear(self);
	self.type = kOXTBrowserValueTypeBoolean;
	self.boolean = p_value;
	
	return true;
}

bool OXTBrowserValueGetBoolean(OXTBrowserValue &self, bool &r_value)
{
	if (self.type != kOXTBrowserValueTypeBoolean)
		return false;
	
	r_value = self.boolean;
	return true;
}

bool OXTBrowserValueSetInteger(OXTBrowserValue &self, int32_t p_value)
{
	OXTBrowserValueClear(self);
	self.type = kOXTBrowserValueTypeInteger;
	self.integer = p_value;
	
	return true;
}

bool OXTBrowserValueGetInteger(OXTBrowserValue &self, int32_t &r_value)
{
	if (self.type != kOXTBrowserValueTypeInteger)
		return false;
	
	r_value = self.integer;
	return true;
}

bool OXTBrowserValueSetDouble(OXTBrowserValue &self, double p_value)
{
	OXTBrowserValueClear(self);
	self.type = kOXTBrowserValueTypeDouble;
	self.double_val = p_value;
	
	return true;
}

bool OXTBrowserValueGetDouble(OXTBrowserValue &self, double &r_value)
{
	if (self.type != kOXTBrowserValueTypeDouble)
		return false;
	
	r_value = self.double_val;
	return true;
}

bool OXTBrowserValueSetUTF8String(OXTBrowserValue &self, const char *p_value)
{
	char *t_string;
	t_string = nil;
	
	if (!OXTCStringClone(p_value, t_string))
		return false;
	
	OXTBrowserValueClear(self);
	self.type = kOXTBrowserValueTypeUTF8String;
	self.utf8_string = t_string;
	
	return true;
}

bool OXTBrowserValueGetUTF8String(OXTBrowserValue &self, char *&r_value)
{
	if (self.type != kOXTBrowserValueTypeUTF8String)
		return false;
	
	return OXTCStringClone(self.utf8_string, r_value);
}

bool OXTBrowserValueSetList(OXTBrowserValue &self, OXTBrowserListRef p_value)
{
	OXTBrowserListRef t_array;
	t_array = OXTBrowserListRetain(p_value);
	OXTBrowserValueClear(self);
	self.type = kOXTBrowserValueTypeList;
	self.array = t_array;

	return true;
}

bool OXTBrowserValueGetList(OXTBrowserValue &self, OXTBrowserListRef &r_value)
{
	if (self.type != kOXTBrowserValueTypeList)
		return false;
	
	r_value = self.array;
	return true;
}

bool OXTBrowserValueSetDictionary(OXTBrowserValue &self, OXTBrowserDictionaryRef p_value)
{
	OXTBrowserDictionaryRef t_dict;
	t_dict = OXTBrowserDictionaryRetain(p_value);
	OXTBrowserValueClear(self);
	self.type = kOXTBrowserValueTypeDictionary;
	self.dictionary = t_dict;
	
	return true;
}

bool OXTBrowserValueGetDictionary(OXTBrowserValue &self, OXTBrowserDictionaryRef &r_value)
{
	if (self.type != kOXTBrowserValueTypeDictionary)
		return false;
	
	r_value = self.dictionary;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

class OXTBrowserList : public OXTBrowserRefCounted
{
public:
	OXTBrowserList()
	{
		m_elements = nil;
		m_size = 0;
	}
	
	virtual ~OXTBrowserList()
	{
		for (uint32_t i = 0; i < m_size; i++)
			OXTBrowserValueClear(m_elements[i]);
		OXTBrowserMemoryDeleteArray(m_elements);
	}
	
	uint32_t GetSize()
	{
		return m_size;
	}
	
	bool Expand(uint32_t p_size)
	{
		if (p_size <= m_size)
			return true;
		
		return OXTBrowserMemoryResizeArray(p_size, m_elements, m_size);
	}
	
	bool GetType(uint32_t p_index, OXTBrowserValueType &r_type)
	{
		if (p_index >= m_size)
			return false;
		
		r_type = m_elements[p_index].type;
		return true;
	}
	
	bool SetValue(uint32_t p_index, const OXTBrowserValue &p_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueCopy(p_value, m_elements[p_index]);
	}
	
	bool GetValue(uint32_t p_index, OXTBrowserValue &r_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueCopy(m_elements[p_index], r_value);
	}
	
	bool SetBoolean(uint32_t p_index, bool p_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueSetBoolean(m_elements[p_index], p_value);
	}
	
	bool GetBoolean(uint32_t p_index, bool &r_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueGetBoolean(m_elements[p_index], r_value);
	}
	
	bool SetInteger(uint32_t p_index, int32_t p_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueSetInteger(m_elements[p_index], p_value);
	}
	
	bool GetInteger(uint32_t p_index, int32_t &r_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueGetInteger(m_elements[p_index], r_value);
	}
	
	bool SetDouble(uint32_t p_index, double p_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueSetDouble(m_elements[p_index], p_value);
	}

	bool GetDouble(uint32_t p_index, double &r_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueGetDouble(m_elements[p_index], r_value);
	}
	
	bool SetUTF8String(uint32_t p_index, const char *p_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueSetUTF8String(m_elements[p_index], p_value);
	}
	
	bool GetUTF8String(uint32_t p_index, char *&r_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueGetUTF8String(m_elements[p_index], r_value);
	}
	
	bool SetList(uint32_t p_index, OXTBrowserListRef p_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueSetList(m_elements[p_index], p_value);
	}
	
	bool GetList(uint32_t p_index, OXTBrowserListRef &r_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueGetList(m_elements[p_index], r_value);
	}
	
	bool SetDictionary(uint32_t p_index, OXTBrowserDictionaryRef p_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueSetDictionary(m_elements[p_index], p_value);
	}
	
	bool GetDictionary(uint32_t p_index, OXTBrowserDictionaryRef &r_value)
	{
		if (p_index >= m_size)
			return false;
		
		return OXTBrowserValueGetDictionary(m_elements[p_index], r_value);
	}
	
	bool AppendValue(const OXTBrowserValue &p_value)
	{
		uint32_t t_index;
		t_index = m_size;
		
		return Expand(m_size + 1) && SetValue(t_index, p_value);
	}
	
	bool AppendBoolean(bool p_value)
	{
		uint32_t t_index;
		t_index = m_size;
		
		return Expand(m_size + 1) && SetBoolean(t_index, p_value);
	}
	
	bool AppendInteger(int32_t p_value)
	{
		uint32_t t_index;
		t_index = m_size;
		
		return Expand(m_size + 1) && SetInteger(t_index, p_value);
	}
	
	bool AppendDouble(double p_value)
	{
		uint32_t t_index;
		t_index = m_size;
		
		return Expand(m_size + 1) && SetDouble(t_index, p_value);
	}
	
	bool AppendUTF8String(const char *p_value)
	{
		uint32_t t_index;
		t_index = m_size;
		
		return Expand(m_size + 1) && SetUTF8String(t_index, p_value);
	}
	
	bool AppendList(OXTBrowserListRef p_value)
	{
		uint32_t t_index;
		t_index = m_size;
		
		return Expand(m_size + 1) && SetList(t_index, p_value);
	}
	
	bool AppendDictionary(OXTBrowserDictionaryRef p_value)
	{
		uint32_t t_index;
		t_index = m_size;
		
		return Expand(m_size + 1) && SetDictionary(t_index, p_value);
	}

private:
	OXTBrowserValue *m_elements;
	uint32_t m_size;
};

////////////////////////////////////////////////////////////////////////////////

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListCreate(OXTBrowserListRef &r_browser, uint32_t p_size)
{
	OXTBrowserList *t_browser;
	t_browser = new (nothrow) OXTBrowserList();
	if (t_browser == nil)
		return false;
	
	if (!t_browser->Expand(p_size))
	{
		delete t_browser;
		return false;
	}
	
	r_browser = t_browser;
	return true;
}

OXT_BROWSER_DLLEXPORT_DEF
OXTBrowserListRef OXTBrowserListRetain(OXTBrowserListRef p_list)
{
	if (p_list != nil)
		p_list->Retain();
	
	return p_list;
}

OXT_BROWSER_DLLEXPORT_DEF
void OXTBrowserListRelease(OXTBrowserListRef p_list)
{
	if (p_list != nil)
		p_list->Release();
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListGetSize(OXTBrowserListRef p_list, uint32_t &r_size)
{
	if (p_list == nil)
		return false;
	
	r_size = p_list->GetSize();
	return true;
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListGetType(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserValueType &r_type)
{
	if (p_list == nil)
		return false;
	
	return p_list->GetType(p_index, r_type);
}

bool OXTBrowserListSetValue(OXTBrowserListRef p_list, uint32_t p_index, const OXTBrowserValue &p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->SetValue(p_index, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListSetBoolean(OXTBrowserListRef p_list, uint32_t p_index, bool p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->SetBoolean(p_index, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListSetInteger(OXTBrowserListRef p_list, uint32_t p_index, int32_t p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->SetInteger(p_index, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListSetDouble(OXTBrowserListRef p_list, uint32_t p_index, double p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->SetDouble(p_index, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListSetUTF8String(OXTBrowserListRef p_list, uint32_t p_index, const char *p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->SetUTF8String(p_index, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListSetList(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserListRef p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->SetList(p_index, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListSetDictionary(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserDictionaryRef p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->SetDictionary(p_index, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListAppendBoolean(OXTBrowserListRef p_list, bool p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->AppendBoolean(p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListAppendInteger(OXTBrowserListRef p_list, int32_t p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->AppendInteger(p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListAppendDouble(OXTBrowserListRef p_list, double p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->AppendDouble(p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListAppendUTF8String(OXTBrowserListRef p_list, const char *p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->AppendUTF8String(p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListAppendList(OXTBrowserListRef p_list, OXTBrowserListRef p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->AppendList(p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListAppendDictionary(OXTBrowserListRef p_list, OXTBrowserDictionaryRef p_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->AppendDictionary(p_value);
}

bool OXTBrowserListGetValue(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserValue &r_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->GetValue(p_index, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListGetBoolean(OXTBrowserListRef p_list, uint32_t p_index, bool &r_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->GetBoolean(p_index, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListGetInteger(OXTBrowserListRef p_list, uint32_t p_index, int32_t &r_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->GetInteger(p_index, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListGetDouble(OXTBrowserListRef p_list, uint32_t p_index, double &r_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->GetDouble(p_index, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListGetUTF8String(OXTBrowserListRef p_list, uint32_t p_index, char *&r_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->GetUTF8String(p_index, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListGetList(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserListRef &r_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->GetList(p_index, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserListGetDictionary(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserDictionaryRef &r_value)
{
	if (p_list == nil)
		return false;
	
	return p_list->GetDictionary(p_index, r_value);
}

////////////////////////////////////////////////////////////////////////////////

class OXTBrowserDictionary : public OXTBrowserRefCounted
{
public:
	OXTBrowserDictionary()
	{
		m_elements = nil;
		m_keys = nil;
		m_capacity = 0;
		m_size = 0;
	}
	
	virtual ~OXTBrowserDictionary()
	{
		for (uint32_t i = 0; i < m_size; i++)
			OXTBrowserValueClear(m_elements[i]);
		for (uint32_t i = 0; i < m_size; i++)
			OXTCStringFree(m_keys[i]);
			
		OXTBrowserMemoryDeleteArray(m_elements);
		OXTBrowserMemoryDeleteArray(m_keys);
	}
	
	bool GetKeys(char **&r_keys, uint32_t &r_count)
	{
		r_keys = m_keys;
		r_count = m_size;
		
		return true;
	}
	
	bool Expand(uint32_t p_size)
	{
		if (p_size <= m_capacity)
			return true;
		
		uindex_t t_element_capacity, t_key_capacity;
		// Need to pass original capacity to BOTH calls to OXTBrowserMemoryResizeArray, to ensure memory is appropriately cleared.
		t_element_capacity = t_key_capacity = m_capacity;
		if (OXTBrowserMemoryResizeArray(p_size, m_elements, t_element_capacity) && OXTBrowserMemoryResizeArray(p_size, m_keys, t_key_capacity))
		{
			m_capacity = t_element_capacity;
			return true;
		}
		
		return false;
	}
	
	bool FindElement(const char *p_key, uint32_t &r_index)
	{
		for (uint32_t i = 0; i < m_size; i++)
		{
			if (OXTCStringEqualCaseless(m_keys[i], p_key))
			{
				r_index = i;
				return true;
			}
		}
		
		return false;
	}
	
	bool EnsureElement(const char *p_key, uint32_t &r_index)
	{
		if (FindElement(p_key, r_index))
			return true;
		
		if (!Expand(m_size + 1))
			return false;
		
		if (!OXTCStringClone(p_key, m_keys[m_size]))
			return false;
		
		r_index = m_size;
		m_size += 1;
		
		return true;
	}
	
	bool GetType(const char *p_key, OXTBrowserValueType &r_type)
	{
		uint32_t t_index;
		if (!FindElement(p_key, t_index))
			return false;
		
		r_type = m_elements[t_index].type;
		return true;
	}
	
	bool SetValue(const char *p_key, const OXTBrowserValue &p_value)
	{
		uint32_t t_index;
		if (!EnsureElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueCopy(p_value, m_elements[t_index]);
	}
	
	bool GetValue(const char *p_key, OXTBrowserValue &r_value)
	{
		uint32_t t_index;
		if (!FindElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueCopy(m_elements[t_index], r_value);
	}
	
	bool SetBoolean(const char *p_key, bool p_value)
	{
		uint32_t t_index;
		if (!EnsureElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueSetBoolean(m_elements[t_index], p_value);
	}
	
	bool GetBoolean(const char *p_key, bool &r_value)
	{
		uint32_t t_index;
		if (!FindElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueGetBoolean(m_elements[t_index], r_value);
	}
	
	bool SetInteger(const char *p_key, int32_t p_value)
	{
		uint32_t t_index;
		if (!EnsureElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueSetInteger(m_elements[t_index], p_value);
	}
	
	bool GetInteger(const char *p_key, int32_t &r_value)
	{
		uint32_t t_index;
		if (!FindElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueGetInteger(m_elements[t_index], r_value);
	}
	
	bool SetDouble(const char *p_key, double p_value)
	{
		uint32_t t_index;
		if (!EnsureElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueSetDouble(m_elements[t_index], p_value);
	}

	bool GetDouble(const char *p_key, double &r_value)
	{
		uint32_t t_index;
		if (!FindElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueGetDouble(m_elements[t_index], r_value);
	}
	
	bool SetUTF8String(const char *p_key, const char *p_value)
	{
		uint32_t t_index;
		if (!EnsureElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueSetUTF8String(m_elements[t_index], p_value);
	}
	
	bool GetUTF8String(const char *p_key, char *&r_value)
	{
		uint32_t t_index;
		if (!FindElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueGetUTF8String(m_elements[t_index], r_value);
	}
	
	bool SetList(const char *p_key, OXTBrowserListRef p_value)
	{
		uint32_t t_index;
		if (!EnsureElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueSetList(m_elements[t_index], p_value);
	}
	
	bool GetList(const char *p_key, OXTBrowserListRef &r_value)
	{
		uint32_t t_index;
		if (!FindElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueGetList(m_elements[t_index], r_value);
	}
	
	bool SetDictionary(const char *p_key, OXTBrowserDictionaryRef p_value)
	{
		uint32_t t_index;
		if (!EnsureElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueSetDictionary(m_elements[t_index], p_value);
	}
	
	bool GetDictionary(const char *p_key, OXTBrowserDictionaryRef &r_value)
	{
		uint32_t t_index;
		if (!FindElement(p_key, t_index))
			return false;
		
		return OXTBrowserValueGetDictionary(m_elements[t_index], r_value);
	}
	
private:
	OXTBrowserValue *m_elements;
	char **m_keys;
	uint32_t m_capacity;
	uint32_t m_size;
};

////////////////////////////////////////////////////////////////////////////////

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryCreate(OXTBrowserDictionaryRef &r_dict, uint32_t p_size)
{
	OXTBrowserDictionary *t_dict;
	t_dict = new (nothrow) OXTBrowserDictionary();
	if (t_dict == nil)
		return false;
	
	if (!t_dict->Expand(p_size))
	{
		delete t_dict;
		return false;
	}
	
	r_dict = t_dict;
	return true;
}

OXT_BROWSER_DLLEXPORT_DEF
OXTBrowserDictionaryRef OXTBrowserDictionaryRetain(OXTBrowserDictionaryRef p_dictionary)
{
	if (p_dictionary != nil)
		p_dictionary->Retain();
	
	return p_dictionary;
}

OXT_BROWSER_DLLEXPORT_DEF
void OXTBrowserDictionaryRelease(OXTBrowserDictionaryRef p_dictionary)
{
	if (p_dictionary != nil)
		p_dictionary->Release();
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetKeys(OXTBrowserDictionaryRef p_dictionary, char **&r_keys, uint32_t &r_count)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->GetKeys(r_keys, r_count);
}

/* WORKAROUND - Lack of Pointer dereferencing or C Array abstraction in LCB */
OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetKeyCount(OXTBrowserDictionaryRef p_dictionary, uint32_t &r_count)
{
	char **t_keys;
	return OXTBrowserDictionaryGetKeys(p_dictionary, t_keys, r_count);
}

/* WORKAROUND - Lack of Pointer dereferencing or C Array abstraction in LCB */
OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetKey(OXTBrowserDictionaryRef p_dictionary, uint32_t p_index, char *&r_key)
{
	char **t_keys;
	uint32_t t_count;
	
	if (!OXTBrowserDictionaryGetKeys(p_dictionary, t_keys, t_count))
		return false;
	
	if (p_index >= t_count)
		return false;
	
	return OXTCStringClone(t_keys[p_index], r_key);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetType(OXTBrowserDictionaryRef p_dictionary, const char *p_key, OXTBrowserValueType &r_type)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->GetType(p_key, r_type);
}

bool OXTBrowserDictionarySetValue(OXTBrowserDictionaryRef p_dictionary, const char *p_key, const OXTBrowserValue &p_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->SetValue(p_key, p_value);
}

bool OXTBrowserDictionaryGetValue(OXTBrowserDictionaryRef p_dictionary, const char *p_key, OXTBrowserValue &r_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->GetValue(p_key, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionarySetBoolean(OXTBrowserDictionaryRef p_dictionary, const char *p_key, bool p_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->SetBoolean(p_key, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionarySetInteger(OXTBrowserDictionaryRef p_dictionary, const char *p_key, int32_t p_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->SetInteger(p_key, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionarySetDouble(OXTBrowserDictionaryRef p_dictionary, const char *p_key, double p_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->SetDouble(p_key, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionarySetUTF8String(OXTBrowserDictionaryRef p_dictionary, const char *p_key, const char *p_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->SetUTF8String(p_key, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionarySetList(OXTBrowserDictionaryRef p_dictionary, const char *p_key, OXTBrowserListRef p_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->SetList(p_key, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionarySetDictionary(OXTBrowserDictionaryRef p_dictionary, const char *p_key, OXTBrowserDictionaryRef p_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->SetDictionary(p_key, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetBoolean(OXTBrowserDictionaryRef p_dictionary, const char *p_key, bool &r_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->GetBoolean(p_key, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetInteger(OXTBrowserDictionaryRef p_dictionary, const char *p_key, int32_t &r_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->GetInteger(p_key, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetDouble(OXTBrowserDictionaryRef p_dictionary, const char *p_key, double &r_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->GetDouble(p_key, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetUTF8String(OXTBrowserDictionaryRef p_dictionary, const char *p_key, char *&r_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->GetUTF8String(p_key, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetList(OXTBrowserDictionaryRef p_dictionary, const char *p_key, OXTBrowserListRef &r_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->GetList(p_key, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserDictionaryGetDictionary(OXTBrowserDictionaryRef p_dictionary, const char *p_key, OXTBrowserDictionaryRef &r_value)
{
	if (p_dictionary == nil)
		return false;
	
	return p_dictionary->GetDictionary(p_key, r_value);
}

////////////////////////////////////////////////////////////////////////////////
