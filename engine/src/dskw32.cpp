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

#include "prefix.h"
#include <AclAPI.h>
// OXT-Beyond: SHParseDisplayName and SHOpenFolderAndSelectItems, for
// RevealInFileManager
#include <shlobj.h>

#ifdef DeleteFile
#undef DeleteFile
#endif // DeleteFile
#ifdef GetCurrentTime
#undef GetCurrentTime
#endif // GetCurrentTime

#include "globdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "objdefs.h"
#include "oxtio.h"
#include "system.h"


#include "exec.h"
#include "globals.h"
#include "scriptresult.h"
#include "startup.h"
#include "alarm.h"
#include "clock.h"
#include "system.h"
#include "osspec.h"
#include "oxterror.h"
#include "util.h"
#include "oxtio.h"
#include "stack.h"
#include "handler.h"
#include "dispatch.h"
#include "card.h"
#include "group.h"
#include "button.h"
#include "param.h"
#include "mode.h"
#include "securemode.h"
#include "scriptenvironment.h"
#include "text.h"

#include "w32dc.h"
#include "w32dsk-legacy.h"
#include "socket_events.h"
#include "dskw32.h"
#include "dskw32files.h"
#include "dskw32path.h"
#include "dskw32process.h"
#include "dskw32registry.h"
#include "dskw32wait.h"

#include <locale.h>
#include <sys/stat.h>
#include <time.h>
#include <Winsock2.h>
#include <Mstcpip.h>
#include <Mswsock.h>
#include <Shlobj.h>
#include <sys\Timeb.h>
#include <Iphlpapi.h>
#include <process.h>
#include <signal.h>
#include <io.h> 
#include <strsafe.h>
#include <Shlwapi.h>

//////////////////////////////////////////////////////////////////////////////////

// That of the thread or fiber that scripts run on
static int *s_errno = nullptr;

void OXTWindowsUseErrnoOfThisThread(void)
{
	s_errno = _errno();
}

bool OXTWindowsHasErrno(void)
{
	return s_errno != nullptr;
}

//////////////////////////////////////////////////////////////////////////////////

#define PATH_DELIMITER '\\'

//////////////////////////////////////////////////////////////////////////////////

extern bool OXTStringsSplit(OXTStringRef p_string, codepoint_t p_separator, OXTStringRef*&r_strings, uindex_t& r_count);

//////////////////////////////////////////////////////////////////////////////////

#ifdef _WINDOWS_DESKTOP
// The program itself, as Windows knows it: its windows and their classes are made with it.
// The main function sets it (dskw32main.cpp)
HINSTANCE OXThInst;

// (the name of the program is left out)
static OXTStringRef s_command_line;

OXTStringRef OXTWindowsGetCommandLine(void)
{
	return s_command_line;
}

void OXTWindowsSetCommandLine(LPCWSTR p_command_line)
{
	// (Windows makes none of more than 32,767 characters)
	OXTMust(OXTStringCreateWithWString(p_command_line, s_command_line));
}

void OXTWindowsForgetCommandLine(void)
{
	OXTValueRelease(s_command_line);
}
#endif

static Boolean wsainited = False;
static HWND s_socket_window = NULL;
static HANDLE s_socket_event = NULL;

HWND OXTWindowsGetSocketWindow(void)
{
	return s_socket_window;
}

HANDLE OXTWindowsGetSocketEvent(void)
{
	return s_socket_event;
}

Boolean wsainit()
{
	if (!wsainited)
	{
		WORD request = MAKEWORD(1,1);
		WSADATA wsaData;
		if (WSAStartup(request, (LPWSADATA)&wsaData))
			OXTScriptResultSet("can't find a usable winsock.dll");
		else
		{
			wsainited = True;
			
			// OK-2009-02-24: [[Bug 7628]]
			// (Clear, and not an empty text, which counts as set: the first
			// "open socket" to a host that no server knows said nothing.)
			OXTScriptResultClear();
#ifdef _WINDOWS_DESKTOP
			if (OXTWindowsSocketsHaveWindow())
				s_socket_window = CreateWindowA(OXT_WIN_CLASS_NAME, "MCsocket", WS_POPUP, 0, 0,
										   8, 8, NULL, NULL, OXThInst, NULL);
#endif
		}
	}

	// Without a user interface (-ui, and the server engine) the sockets
	// signal this event (WSAEventSelect) instead of sending messages
	// to that window, and Poll waits for it. Creating it was lost when
	// w32spec.cpp was removed in 2016: since then WSAEventSelect failed
	// on its NULL handle, so accept connections never listened.
	// (Not only the first time: the C++ tests run both kinds one after the other.)
	if (wsainited && !OXTWindowsSocketsHaveWindow() && s_socket_event == NULL)
		s_socket_event = CreateEvent(NULL, FALSE, FALSE, NULL);

	OXTS_seterrno(0);
	return wsainited;
}

//////////////////////////////////////////////////////////////////////////////////

// MW-2004-11-28: A null FPE signal handler.
static void handle_fp_exception(int p_signal)
{
	p_signal = p_signal;
}

///////////////////////////////////////////////////////////////////////////////
static MMRESULT tid;

void CALLBACK OXTS_tp(UINT id, UINT msg, DWORD_PTR user, DWORD_PTR dw1, DWORD_PTR dw2)
{
	OXTAlarmGoesOff();
}

///////////////////////////////////////////////////////////////////////////////

#define DEFINE_GUID_(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
        EXTERN_C const GUID DECLSPEC_SELECTANY name \
                = { l, w1, w2, { b1, b2,  b3,  b4,  b5,  b6,  b7,  b8 } }
// {F0B7A1A2-9847-11cf-8F20-00805F2CD064}
DEFINE_GUID_(CATID_ActiveScriptParse, 0xf0b7a1a2, 0x9847, 0x11cf, 0x8f, 0x20, 0x00, 0x80, 0x5f, 0x2c, 0xd0, 0x64);

//////////////////////////////////////////////////////////////////////////////////


bool dns_servers_from_network_params(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	ULONG t_buffer_size = 0;
	OXTAutoBlock<byte_t> t_buffer;
    
	FIXED_INFO *t_fixed_info = nil;
    
	errno = GetNetworkParams(t_fixed_info, &t_buffer_size);
	if (errno == ERROR_NO_DATA)
	{
		r_list = OXTValueRetain(kOXTEmptyList);
		return true;
	}
	else if (errno != ERROR_BUFFER_OVERFLOW)
		return false;
    
	if (!t_buffer.Allocate(t_buffer_size))
		return false;
    
	if (!OXTListCreateMutable('\n', &t_list))
		return false;
    
	t_fixed_info = (FIXED_INFO*)*t_buffer;
	OXTMemoryClear(t_fixed_info, t_buffer_size);
    
	errno = GetNetworkParams(t_fixed_info, &t_buffer_size);
    
	if (errno == ERROR_SUCCESS)
	{
		IP_ADDR_STRING *t_addr_string = &t_fixed_info->DnsServerList;
		while (t_addr_string != nil && t_addr_string->IpAddress.String[0] != '\0')
		{
			if (!OXTListAppendCString(*t_list, t_addr_string->IpAddress.String))
				return false;
			t_addr_string = t_addr_string->Next;
		}
	}
    
	return OXTListCopy(*t_list, r_list);
}

#define NAMESERVER_REG_KEY "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\NameServer"
bool dns_servers_from_registry(OXTListRef& r_list)
{
	OXTAutoStringRef t_key, t_type, t_error;
	OXTAutoValueRef t_value;
	t_key = OXTSTR(NAMESERVER_REG_KEY);
	if (!OXTS_query_registry(*t_key, &t_value, &t_type, &t_error))
		return false;
    
	if (!OXTStringIsEmpty(*t_error))
	{
		r_list = OXTValueRetain(kOXTEmptyList);
		return true;
	}
    
	// If the type is wrong, abort
	if (OXTValueGetTypeCode(*t_value) != kOXTValueTypeCodeString)
		return false;

	OXTStringRef t_string = (OXTStringRef)*t_value;

	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;
    
	const unichar_t *t_chars;
	uindex_t t_char_count;
	t_chars = OXTStringGetCharPtr(t_string);
	t_char_count = OXTStringGetLength(t_string);
    
	uindex_t t_start = 0;
    
	for (uindex_t i = 0; i < t_char_count; i++)
	{
		if (t_chars[i] == ' ' || t_chars[i] == ',' || t_chars[i] == '\n')
		{
			OXTAutoStringRef t_substring;
			if (!OXTStringCopySubstring(t_string, OXTRangeMakeMinMax(t_start, i), &t_substring) || 
					!OXTListAppend(*t_list, *t_substring))
				return false;
			t_start = i + 1;
		}
	}
	if (t_start < t_char_count)
	{
		OXTAutoStringRef t_final_string;
		if (!OXTStringCopySubstring(t_string, OXTRangeMakeMinMax(t_start, OXTStringGetLength(t_string)), &t_final_string) ||
			!OXTListAppend(*t_list, *t_final_string))
			return false;
	}
    
	return OXTListCopy(*t_list, r_list);
}

//////////////////////////////////////////////////////////////////////////////////

static void OXTS_do_launch(OXTStringRef p_document)
{
	OXTAutoStringRefAsWString t_document_wstr;
	if (!t_document_wstr.Lock(p_document))
	{
		OXTScriptResultSet("no memory");
		return;
	}
	
	// MW-2011-02-01: [[ Bug 9332 ]] Adjust the 'show' hint to normal to see if that makes
	//   things always appear on top...
	int t_result;
	t_result = (int)(INT_PTR)ShellExecuteW(NULL, L"open", *t_document_wstr, NULL, NULL, SW_SHOWNORMAL);

	if (t_result < 32)
	{
		switch(t_result)
		{
		case ERROR_BAD_FORMAT:
		case SE_ERR_ACCESSDENIED:
		case SE_ERR_FNF:
		case SE_ERR_PNF:
		case SE_ERR_SHARE:
		case SE_ERR_DLLNOTFOUND:
			OXTScriptResultSet("can't open file");
		break;

		case SE_ERR_ASSOCINCOMPLETE:
		case SE_ERR_NOASSOC:
			OXTScriptResultSet("no association");
		break;

		case SE_ERR_DDEBUSY:
		case SE_ERR_DDEFAIL:
		case SE_ERR_DDETIMEOUT:
			OXTScriptResultSet("request failed");
		break;

		case 0:
		case SE_ERR_OOM:
			OXTScriptResultSet("no memory");
		break;
		}
	}
	else
		OXTScriptResultClear();
}

//////////////////////////////////////////////////////////////////////////////////
struct OXTWindowsSystemService: public OXTWindowsRegistry
{
    virtual bool OXTISendString(OXTStringRef p_command, OXTStringRef& r_result, bool& r_error)
    {
        OXTAutoStringRefAsWString t_command_wstr;
		if (!t_command_wstr.Lock(p_command))
			return false;
		
		DWORD t_error_code;
        WCHAR t_buffer[256];
        t_buffer[0] = '\0';
        t_error_code = mciSendStringW(*t_command_wstr, t_buffer, 255, NULL);
        r_error = t_error_code != 0;
        if (!r_error)
		{
			size_t t_length;
			if (SUCCEEDED(StringCchLengthW(t_buffer, 256, &t_length)))
				return OXTStringCreateWithChars(t_buffer, (uindex_t)t_length, r_result);
		}
        
        size_t t_length;
		return mciGetErrorStringW(t_error_code, t_buffer, 255) &&
			SUCCEEDED(StringCchLengthW(t_buffer, 256, &t_length)) &&
			OXTStringCreateWithChars(t_buffer, (uindex_t)t_length, r_result);
    }
};

static real8 starttime;
static DWORD startcount;

struct OXTWindowsDesktop: public OXTWindowsProcesses, public OXTWindowsSystemService
{
    virtual OXTServiceInterface *QueryService(OXTServiceType p_type)
    {
        if (p_type == kOXTServiceTypeWindowsSystem)
            return (OXTWindowsSystemServiceInterface *)this;
        return nil;
    }
    
	virtual bool Initialize(void)
	{
		IO_stdin = OXTsystem -> OpenFd(STD_INPUT_HANDLE, kOXTOpenFileModeRead);
		IO_stdout = OXTsystem -> OpenFd(STD_OUTPUT_HANDLE, kOXTOpenFileModeWrite);
		IO_stderr = OXTsystem -> OpenFd(STD_ERROR_HANDLE, kOXTOpenFileModeWrite);

		setlocale(LC_CTYPE, OXTnullstring);
		setlocale(LC_COLLATE, OXTnullstring);

		// The tempName is in the folder that %TMP% names as the engine starts,
		// also when a script puts another into $TMP for the programs that it
		// starts. _wtempnam reads the C library's own copy of the variables,
		// which is made when one of them is first asked for.
		(void)_wgetenv(L"TMP");

#ifdef _WINDOWS_SERVER
		WORD request = MAKEWORD(1, 1);
		WSADATA t_data;
		WSAStartup(request, &t_data);
#endif // _WINDOWS_SERVER

		// MW-2004-11-28: The ctype array seems to have changed in the latest version of VC++
		((unsigned short *)_pctype)[160] &= ~_SPACE;

		OXTS_time(); // force init
        OXTExecContext ctxt(nil, nil, nil);
		if (timeBeginPeriod(1) == TIMERR_NOERROR)
			OXTS_reset_time();
		else
			OXTClockSetUsesLowResolutionTimers(true);

		OXTStringRef t_key;
		t_key = OXTSTR("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings\\ProxyEnable");
        OXTAutoStringRef t_type, t_error;
        OXTAutoValueRef t_value;
        // (A value that isn't there is no proxy)
        OXTS_query_registry(t_key, &t_value, &t_type, &t_error);
        
        OXTAutoNumberRef t_enabled;
        if (*t_value != nil && ctxt.ConvertToNumber(*t_value, &t_enabled) && OXTNumberFetchAsInteger(*t_enabled) == 1)
		{
            OXTStringRef t_key2;
            t_key2 = OXTSTR("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings\\ProxyServer");
            OXTAutoStringRef t_type2, t_error2;
            OXTAutoValueRef t_value2;

			OXTS_query_registry(t_key2, &t_value2, &t_type2, &t_error2);

			if (*t_value2 != nil && !OXTValueIsEmpty(*t_value2))
			{
				OXTAutoStringRef t_http_proxy;
				if (ctxt . ConvertToString(*t_value2, &t_http_proxy))
					OXTNetworkSetHttpProxy(ctxt, *t_http_proxy);
			}
		}

		/* Default the shellCommand to the value of the COMSPEC environment
		 * variable. */
		OXTAutoStringRef t_comspec;
		if (OXTS_getenv(OXTSTR("COMSPEC"), &t_comspec))
		{
			OXTFilesSetShellCommand(ctxt, *t_comspec);
		}
		else
		{
			OXTFilesSetShellCommand(ctxt, kOXTEmptyString);
		}

		OXTWindowsFindOSVersion();

		OleInitialize(NULL); //for drag & drop

		// MW-2004-11-28: Install a signal handler for FP exceptions - these should be masked
		//   so it *should* be unnecessary but Win9x plays with the FP control word.
		signal(SIGFPE, handle_fp_exception);

		return true;
	}

	virtual void Finalize(void)
    {
        OleUninitialize();
    }
	
	virtual void Debug(OXTStringRef p_string)
	{
		OXTAutoStringRefAsWString t_string;
		if (t_string.Lock(p_string))
			OutputDebugStringW(*t_string);
	}

	virtual real64_t GetCurrentTime()
    {
        if (startcount)
        {
            DWORD newcount = timeGetTime();
            if (newcount < startcount)
                startcount = newcount;
            else
                return starttime + (newcount - startcount) / 1000.0;
        }
        struct _timeb timebuffer;
        _ftime(&timebuffer);
        starttime = timebuffer.time + timebuffer.millitm / 1000.0;
		return starttime;
    }
    
    virtual void ResetTime(void)
    {
        if (!OXTClockUsesLowResolutionTimers())
        {
            startcount = 0;
            OXTS_time();
            startcount = timeGetTime();
        }
    }
    
	virtual bool GetVersion(OXTStringRef& r_string)
    {
        return OXTStringFormat(r_string, "NT %d.%d", OXTOSVersionGetMajor(OXTOSVersionGetCurrent()), OXTOSVersionGetMinor(OXTOSVersionGetCurrent()));
    }
    
	virtual bool GetMachine(OXTStringRef& r_string)
    {
        return OXTS_getprocessor(r_string);
    }
    
	virtual bool GetAddress(OXTStringRef& r_address)
    {
        if (!wsainit())
		{
			r_address = OXTSTR("unknown");
			return true;
		}
        
        char buffer[MAXHOSTNAMELEN + 1] = "";
        gethostname(buffer, MAXHOSTNAMELEN);
		buffer[MAXHOSTNAMELEN] = '\0';
        return OXTStringFormat(r_address, "%s:%@", buffer, OXTStartupGetEnginePath());
    }
    
	virtual uint32_t GetProcessId(void)
    {
        return _getpid();
    }
	
	virtual void Alarm(real64_t p_when)
    {
        //no action
        if (OXTStartupHasUI())
            if (p_when == 0)
            {
                if (tid != 0)
                {
                    timeKillEvent(tid);
                    tid = 0;
                }
            }
            else
                if (tid == 0)
                    tid = timeSetEvent((UINT)(p_when * 1000.0), 100, OXTS_tp,
                                       0, TIME_PERIODIC);
    }
    
	virtual void Sleep(real64_t p_when)
    {
        SleepEx((DWORD)(p_when * 1000.0), False);  //takes milliseconds as parameter
    }
	
	virtual uint32_t TextConvert(const void *p_string, uint32_t p_string_length, void *r_buffer, uint32_t p_buffer_length, uint32_t p_from_charset, uint32_t p_to_charset)
	{
		char szLocaleData[6];
		uint2 codepage = 0;
		GetLocaleInfoA(MAKELCID(OXTS_charsettolangid(p_to_charset), SORT_DEFAULT)
					   , LOCALE_IDEFAULTANSICODEPAGE, szLocaleData, 6);
		codepage = (uint2)strtoul(szLocaleData, NULL, 10);
		uint4 dsize;
		const char *t_string_ptr = (char*)p_string;
		const char *t_buffer_ptr = (char*)r_buffer;
		if (p_from_charset == LCH_UNICODE)
			dsize = WideCharToMultiByte( codepage, 0, (LPCWSTR)t_string_ptr, p_string_length >> 1,
										   (LPSTR)t_buffer_ptr, p_buffer_length, NULL, NULL);
		else
		{
			dsize = MultiByteToWideChar( codepage, 0, (LPCSTR)t_string_ptr, p_string_length, (LPWSTR)t_buffer_ptr,
										   p_buffer_length >> 1);
			// SN-2014-12-15: [[ Bug 14203 ]] The required size must be adapted as it was beforehand
			dsize <<= 1;
		}

		return dsize;
	}

	virtual bool TextConvertToUnicode(uint32_t p_input_encoding, const void *p_input, uint4 p_input_length, void *p_output, uint4& p_output_length, uint4& r_used)
	{
		if (p_input_length == 0)
		{
			r_used = 0;
			return true;
		}

		UINT t_codepage;
		if (p_input_encoding >= kOXTTextEncodingWindowsNative)
			t_codepage = p_input_encoding - kOXTTextEncodingWindowsNative;
		else if (p_input_encoding >= kOXTTextEncodingMacNative)
			t_codepage = 10000 + p_input_encoding - kOXTTextEncodingMacNative;
		else
		{
			r_used = 0;
			return true;
		}

		// MW-2009-08-27: It is possible for t_codepage == 65001 which means UTF-8. In this case we can't
		//   use the precomposed flag...

		int t_required_size;
		t_required_size = MultiByteToWideChar(t_codepage, t_codepage == 65001 ? 0 : MB_PRECOMPOSED, (LPCSTR)p_input, p_input_length, NULL, 0);
		if (t_required_size > (int)p_output_length / 2)
		{
			r_used = t_required_size * 2;
			return false;
		}

		int t_used;
		t_used = MultiByteToWideChar(t_codepage, t_codepage == 65001 ? 0 : MB_PRECOMPOSED, (LPCSTR)p_input, p_input_length, (LPWSTR)p_output, p_output_length);
		r_used = t_used * 2;

		return true; 
	}
    
	virtual uint32_t GetSystemError(void)
	{
		return GetLastError();
	}
    
	virtual Boolean Poll(real8 p_delay, int p_fd)
	{
		return OXTWindowsWait(p_delay);
	}

    virtual Boolean IsInteractiveConsole(int p_fd)
	{
		if (_isatty(p_fd) != 0)
			return True;

		return False;
	}
    
    virtual int GetErrno(void)
    {
        return *s_errno;
    }
    
    // MW-2007-12-14: [[ Bug 5113 ]] Slow-down on mathematical operations - make sure
    //   we access errno directly to stop us having to do a thread-local-data lookup.
    virtual void SetErrno(int p_errno)
    {
        *s_errno = p_errno;
    }
    
    virtual void LaunchDocument(OXTStringRef p_document)
	{
		OXTS_do_launch(p_document);
	}

    virtual void LaunchUrl(OXTStringRef p_document)
	{
		OXTS_do_launch(p_document);
	}
    
    virtual void DoAlternateLanguage(OXTStringRef p_script, OXTStringRef p_language)
	{
		OXTScriptEnvironment *t_environment;
		t_environment = OXTscreen -> createscriptenvironment(p_language);
		if (t_environment == NULL)
			OXTScriptResultSet("alternate language not found");
		else
		{
			OXTAutoStringRef t_result;
			t_environment -> Run(p_script, &t_result);
			t_environment -> Release();

			if (*t_result != nil)
			{
				OXTScriptResultSetValue(*t_result);
			}
			else
				OXTScriptResultSet("execution error");
		}
	}

    virtual bool AlternateLanguages(OXTListRef& r_list)
	{
		OXTAutoListRef t_list;
		
		if (!OXTListCreateMutable('\n', &t_list))
			return false;

		bool t_success = true;
		HRESULT t_result;
		t_result = S_OK;

		ICatInformation *t_cat_info;
		t_cat_info = NULL;
		if (t_result == S_OK)
			t_result = CoCreateInstance(CLSID_StdComponentCategoriesMgr, NULL, CLSCTX_INPROC_SERVER, IID_ICatInformation, (void **)&t_cat_info);
		
		IEnumCLSID *t_cls_enum;
		t_cls_enum = NULL;
		if (t_result == S_OK)
			t_result = t_cat_info -> EnumClassesOfCategories(1, &CATID_ActiveScriptParse, (ULONG)-1, NULL, &t_cls_enum);

		if (t_result == S_OK)
		{
			GUID t_cls_uuid;

			while(t_success && t_cls_enum -> Next(1, &t_cls_uuid, NULL) == S_OK)
			{
				LPOLESTR t_prog_id;
				if (ProgIDFromCLSID(t_cls_uuid, &t_prog_id) == S_OK)
				{
					OXTAutoStringRef t_string;
					t_success = OXTStringCreateWithChars(t_prog_id, (uindex_t)wcslen(t_prog_id), &t_string) && OXTListAppend(*t_list, *t_string);

					CoTaskMemFree(t_prog_id);
				}
			}
		}

		if (t_cls_enum != NULL)
			t_cls_enum -> Release();

		if (t_cat_info != NULL)
			t_cat_info -> Release();
		
		return t_success && OXTListCopy(*t_list, r_list);
	}
    
    virtual bool GetDNSservers(OXTListRef& r_list)
    {
        OXTAutoListRef t_list;
        if (!dns_servers_from_network_params(&t_list))
            return false;
        
        if (!OXTListIsEmpty(*t_list))
            return OXTListCopy(*t_list, r_list);
        
        return dns_servers_from_registry(r_list);
    }
    
    virtual void ShowMessageDialog(OXTStringRef p_title,
                                   OXTStringRef p_message)
    {
        OXTAutoStringRefAsWString t_title_w;
        if (!t_title_w . Lock(p_title))
            return;
        
        OXTAutoStringRefAsWString t_message_w;
        if (!t_message_w . Lock(p_message))
            return;
        
        MessageBoxW(HWND_DESKTOP, *t_message_w, *t_title_w, MB_APPLMODAL | MB_OK);
    }
};

OXTSystemInterface *OXTSystemCreate(void)
{
	return new OXTWindowsDesktop;
}

struct  LangID2Charset
{
	Lang_charset charset;
	LANGID langid;
};

static LangID2Charset langidtocharsets[] = {
    { LCH_ENGLISH, MAKELANGID(LANG_ENGLISH, SUBLANG_DEFAULT) },
    { LCH_ROMAN, MAKELANGID(LANG_ENGLISH, SUBLANG_DEFAULT)},
    { LCH_JAPANESE, MAKELANGID(LANG_JAPANESE, SUBLANG_DEFAULT) },
    { LCH_CHINESE, MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL) },
    { LCH_ARABIC, MAKELANGID(LANG_ARABIC, SUBLANG_DEFAULT) },
    { LCH_RUSSIAN, MAKELANGID(LANG_RUSSIAN, SUBLANG_DEFAULT) },
    { LCH_TURKISH, MAKELANGID(LANG_TURKISH, SUBLANG_DEFAULT) },
    { LCH_BULGARIAN, MAKELANGID(LANG_BULGARIAN, SUBLANG_DEFAULT) },
    { LCH_POLISH, MAKELANGID(LANG_POLISH, SUBLANG_DEFAULT) },
    { LCH_UKRAINIAN, MAKELANGID(LANG_UKRAINIAN, SUBLANG_DEFAULT) },
    { LCH_HEBREW, MAKELANGID(LANG_HEBREW, SUBLANG_DEFAULT)},
    { LCH_GREEK, MAKELANGID(LANG_GREEK, SUBLANG_DEFAULT) },
    { LCH_KOREAN, MAKELANGID(LANG_KOREAN, SUBLANG_DEFAULT) },
    { LCH_THAI,	MAKELANGID(LANG_THAI, SUBLANG_DEFAULT) },
    { LCH_SIMPLE_CHINESE, MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED)},
    { LCH_UNICODE, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT)}
};

uint1 OXTS_langidtocharset(uint2 langid)
{
	uint2 i;
	for (i = 0; i < ELEMENTS(langidtocharsets); i++)
		if (langidtocharsets[i].langid == langid)
			return langidtocharsets[i].charset;
	return 0;
}

uint2 OXTS_charsettolangid(uint1 charset)
{
	uint2 i;
	for (i = 0; i < ELEMENTS(langidtocharsets); i++)
		if (langidtocharsets[i].charset == charset)
			return langidtocharsets[i].langid;
	return 0;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_get_browsers(OXTStringRef &r_browsers)
{
    r_browsers = nullptr;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
