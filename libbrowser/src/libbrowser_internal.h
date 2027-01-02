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

#ifndef __LIBBROWSER_INTERNAL_H__
#define __LIBBROWSER_INTERNAL_H__

#include <libbrowser.h>

////////////////////////////////////////////////////////////////////////////////

typedef bool (*OXTBrowserIterateCallback)(OXTBrowser *p_browser, void *p_context);

////////////////////////////////////////////////////////////////////////////////
// C++ Implementation Class

// Browser implementation base class
class OXTBrowserBase : public OXTBrowser
{
public:
    OXTBrowserBase(void);
    virtual ~OXTBrowserBase(void);

	void SetNavigationRequestHandler(OXTBrowserNavigationRequestHandler *p_handler);
	void SetEventHandler(OXTBrowserEventHandler *p_handler);
	void SetJavaScriptHandler(OXTBrowserJavaScriptHandler *p_handler);
	void SetProgressHandler(OXTBrowserProgressHandler *p_handler);

	OXTBrowserEventHandler *GetEventHandler(void);
	OXTBrowserJavaScriptHandler *GetJavaScriptHandler(void);

	virtual bool OnNavigationRequest(OXTBrowserNavigationRequest *p_request);

	virtual void OnNavigationBegin(bool p_in_frame, const char *p_url);
	virtual void OnNavigationComplete(bool p_in_frame, const char *p_url);
	virtual void OnNavigationFailed(bool p_in_frame, const char *p_url, const char *p_error);
	virtual void OnDocumentLoadBegin(bool p_in_frame, const char *p_url);
	virtual void OnDocumentLoadComplete(bool p_in_frame, const char *p_url);
	virtual void OnDocumentLoadFailed(bool p_in_frame, const char *p_url, const char *p_error);
	
	virtual void OnNavigationRequestUnhandled(bool p_in_frame, const char *p_url);
	
	virtual void OnJavaScriptCall(const char *p_handler, OXTBrowserListRef p_params);

	virtual void OnProgressChanged(const char *p_url, uint32_t p_progress);

	static bool BrowserListAdd(OXTBrowser *p_browser);
	static void BrowserListRemove(OXTBrowser *p_browser);
	static bool BrowserListIterate(OXTBrowserIterateCallback p_callback, void *p_context);

private:
	struct OXTBrowserListEntry
	{
		OXTBrowser *browser;
		
		OXTBrowserListEntry *next;
	};
	
	static OXTBrowserListEntry *s_browser_list;
	
	OXTBrowserNavigationRequestHandler *m_navigation_request_handler;
	OXTBrowserEventHandler *m_event_handler;
	OXTBrowserJavaScriptHandler *m_javascript_handler;
	OXTBrowserProgressHandler *m_progress_handler;
};

////////////////////////////////////////////////////////////////////////////////

class OXTBrowserNavigationRequestBase : public OXTBrowserNavigationRequest
{
public:
	OXTBrowserNavigationRequestBase(const char *p_url, bool p_frame, OXTBrowserNavigationType p_type);
	virtual ~OXTBrowserNavigationRequestBase();
	
	virtual const char *GetURL(void);
	virtual bool IsFrame(void);
	virtual OXTBrowserNavigationType GetNavigationType(void);
	
	virtual void Continue(void) = 0;
	virtual void Cancel(void) = 0;

private:
	char *m_url;
	bool m_frame;
	OXTBrowserNavigationType m_navigation_type;
};

////////////////////////////////////////////////////////////////////////////////

typedef bool (*OXTBrowserFactoryCreationFunc)(OXTBrowserFactoryRef &r_factory);
struct OXTBrowserFactoryMap
{
	const char *factory_id;
	OXTBrowserFactoryRef instance;
	
	OXTBrowserFactoryCreationFunc constructor;
};

extern OXTBrowserFactoryMap* s_factory_list;

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a JSON array as a list, with the values CEF gives a
// javascriptHandler's parameters (libbrowser_json.cpp)
// (Where it is no list that JSON has, or there is no memory for it: that is told)
bool OXTBrowserListCreateFromJSON(const char *p_json, OXTBrowserListRef &r_list);

////////////////////////////////////////////////////////////////////////////////

bool OXTBrowserAddRunloopAction(OXTBrowserRunloopCallback p_callback, void *p_context);
void OXTBrowserRemoveRunloopAction(OXTBrowserRunloopCallback p_callback, void *p_context);
bool OXTBrowserRunloopWait();
void OXTBrowserRunloopBreakWait();

// Something a browser has for a script is left out, because there is no memory for it: the script
// gets an error once its statement is over (engine/src/nomemory.h). Any thread may call this.
void OXTBrowserTellNoMemory(void);

// For a step that can fail for no other reason
inline bool OXTBrowserOrTellNoMemory(bool p_is_done)
{
	if (!p_is_done)
		OXTBrowserTellNoMemory();
	return p_is_done;
}

bool OXTBrowserMemoryAllocate(size_t p_size, void *&r_mem);
bool OXTBrowserMemoryReallocate(void *p_mem, size_t p_new_size, void *& r_new_mem);
void OXTBrowserMemoryDeallocate(void *p_mem);
void OXTBrowserMemoryClear(void *p_mem, size_t p_size);

inline bool OXTBrowserMemoryAllocateClear(size_t p_size, void *&r_mem)
{
	void *t_mem;
	if (!OXTBrowserMemoryAllocate(p_size, t_mem))
		return false;
	OXTBrowserMemoryClear(t_mem, p_size);
	r_mem = t_mem;
	return true;
}

template <class T>
inline bool OXTBrowserMemoryNew(T*&r_obj)
{
	return OXTBrowserMemoryAllocateClear(sizeof(T), (void*&)r_obj);
}

template <class T>
inline void OXTBrowserMemoryDelete(T* p_obj)
{
	OXTBrowserMemoryDeallocate(p_obj);
}

template<typename T>
inline bool OXTBrowserMemoryReallocate(T *p_block, size_t p_new_size, T*& r_new_block)
{
	return OXTBrowserMemoryReallocate((void*)p_block, p_new_size, (void*&)r_new_block);
}

template <class T>
inline bool OXTBrowserMemoryResizeArray(uindex_t p_new_count, T*& x_array, uindex_t& x_count)
{
	if (OXTBrowserMemoryReallocate(x_array, p_new_count * sizeof(T), x_array))
	{
		if (p_new_count > x_count)
			OXTBrowserMemoryClear((uint8_t *)(x_array) + x_count * sizeof(T), (p_new_count - x_count) * sizeof(T));
		x_count = p_new_count;
		return true;
	}
	return false;
}

template <class T>
inline void OXTBrowserMemoryDeleteArray(T*p_array)
{
	OXTBrowserMemoryDeallocate(p_array);
}
template <class T>
inline void OXTBrowserMemoryClear(T &p_struct)
{
	OXTBrowserMemoryClear(&p_struct, sizeof(T));
}

////////////////////////////////////////////////////////////////////////////////
// What has an owner goes with it

inline void OXTBrowserGiveBack(char *p_string) { OXTCStringFree(p_string); }
inline void OXTBrowserGiveBack(OXTBrowserListRef p_list) { OXTBrowserListRelease(p_list); }
inline void OXTBrowserGiveBack(OXTBrowserDictionaryRef p_dict) { OXTBrowserDictionaryRelease(p_dict); }
inline void OXTBrowserGiveBack(OXTBrowserRefCounted *p_object) { p_object->Release(); }

// & is for a function that makes one, * is the one there is (nil if there is none), and Take
// hands it on
template <class T>
class OXTBrowserAuto
{
public:
	OXTBrowserAuto(void) : m_value(nil) {}
	~OXTBrowserAuto(void) { Clear(); }

	OXTBrowserAuto(const OXTBrowserAuto &) = delete;
	OXTBrowserAuto &operator = (const OXTBrowserAuto &) = delete;

	T &operator & (void)
	{
		Clear();
		return m_value;
	}

	T operator * (void) const { return m_value; }
	T operator -> (void) const { return m_value; }

	T Take(void)
	{
		T t_value;
		t_value = m_value;
		m_value = nil;
		return t_value;
	}

	void Clear(void)
	{
		if (m_value != nil)
			OXTBrowserGiveBack(m_value);
		m_value = nil;
	}

private:
	T m_value;
};

typedef OXTBrowserAuto<char *> OXTBrowserAutoString;
typedef OXTBrowserAuto<OXTBrowserListRef> OXTBrowserAutoList;
typedef OXTBrowserAuto<OXTBrowserDictionaryRef> OXTBrowserAutoDictionary;

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

struct OXTBrowserValue
{
	OXTBrowserValueType type;
	union
	{
		bool boolean;
		int32_t integer;
		double double_val;
		char *utf8_string;
		OXTBrowserListRef array;
		OXTBrowserDictionaryRef dictionary;
	};
};

void OXTBrowserValueClear(OXTBrowserValue &p_value);
bool OXTBrowserValueCopy(const OXTBrowserValue &p_src, OXTBrowserValue &r_dst);

// A value that goes with its owner
struct OXTBrowserAutoValue : public OXTBrowserValue
{
	OXTBrowserAutoValue(void) { type = kOXTBrowserValueTypeNone; }
	~OXTBrowserAutoValue(void) { OXTBrowserValueClear(*this); }

	OXTBrowserAutoValue(const OXTBrowserAutoValue &) = delete;
	OXTBrowserAutoValue &operator = (const OXTBrowserAutoValue &) = delete;
};

bool OXTBrowserValueSetBoolean(OXTBrowserValue &self, bool p_value);
bool OXTBrowserValueGetBoolean(OXTBrowserValue &self, bool &r_value);
bool OXTBrowserValueSetInteger(OXTBrowserValue &self, int32_t p_value);
bool OXTBrowserValueGetInteger(OXTBrowserValue &self, int32_t &r_value);
bool OXTBrowserValueSetDouble(OXTBrowserValue &self, double p_value);
bool OXTBrowserValueGetDouble(OXTBrowserValue &self, double &r_value);
bool OXTBrowserValueSetUTF8String(OXTBrowserValue &self, const char *p_value);
bool OXTBrowserValueGetUTF8String(OXTBrowserValue &self, char *&r_value);
bool OXTBrowserValueSetList(OXTBrowserValue &self, OXTBrowserListRef p_value);
bool OXTBrowserValueGetList(OXTBrowserValue &self, OXTBrowserListRef &r_value);
bool OXTBrowserValueSetDictionary(OXTBrowserValue &self, OXTBrowserDictionaryRef p_value);
bool OXTBrowserValueGetDictionary(OXTBrowserValue &self, OXTBrowserDictionaryRef &r_value);

bool OXTBrowserListSetValue(OXTBrowserListRef p_list, uint32_t p_index, const OXTBrowserValue &p_value);
bool OXTBrowserListGetValue(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserValue &r_value);

bool OXTBrowserDictionarySetValue(OXTBrowserDictionaryRef p_dict, const char *p_key, const OXTBrowserValue &p_value);
bool OXTBrowserDictionaryGetValue(OXTBrowserDictionaryRef p_dict, const char *p_key, OXTBrowserValue &r_value);

////////////////////////////////////////////////////////////////////////////////

#endif //__LIBBROWSER_INTERNAL_H__
