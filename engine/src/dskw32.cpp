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
#include "mcio.h"
#include "system.h"


#include "exec.h"
#include "globals.h"
#include "system.h"
#include "osspec.h"
#include "mcerror.h"
#include "util.h"
#include "mcio.h"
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
#include "notify.h"

#include "socket.h"
#include "socket_events.h"
#include "socket_list.h"

#include "w32dc.h"
#include "w32dsk-legacy.h"
#include "dskw32files.h"
#include "dskw32path.h"
#include "dskw32process.h"
#include "dskw32registry.h"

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

int *g_mainthread_errno;

//////////////////////////////////////////////////////////////////////////////////

// --tperry 11th October 2025: RtlGetVersion function typedef for getting true Windows version
// This is more reliable than GetVersionEx which is affected by manifest settings
// Use OSVERSIONINFOEXW which is compatible with RtlGetVersion
typedef LONG (NTAPI* RtlGetVersionPtr)(OSVERSIONINFOEXW*);

//////////////////////////////////////////////////////////////////////////////////

#define PATH_DELIMITER '\\'

//////////////////////////////////////////////////////////////////////////////////

extern bool MCFiltersUrlEncode(MCStringRef p_source, bool p_use_utf8, MCStringRef& r_result);
extern bool MCStringsSplit(MCStringRef p_string, codepoint_t p_separator, MCStringRef*&r_strings, uindex_t& r_count);

//////////////////////////////////////////////////////////////////////////////////


// MW-2005-02-22: Make these global for the code of the sockets (socket_*.cpp)
static Boolean wsainited = False;
HWND sockethwnd;
HANDLE g_socket_wakeup;

Boolean wsainit()
{
	if (!wsainited)
	{
		WORD request = MAKEWORD(1,1);
		WSADATA wsaData;
		if (WSAStartup(request, (LPWSADATA)&wsaData))
			MCresult->sets("can't find a usable winsock.dll");
		else
		{
			wsainited = True;
			
			// OK-2009-02-24: [[Bug 7628]]
			// (Clear, and not an empty text, which counts as set: the first
			// "open socket" to a host that no server knows said nothing.)
			MCresult -> clear();
#ifdef _WINDOWS_DESKTOP
			if (!MCnoui)
				sockethwnd = CreateWindowA(MC_WIN_CLASS_NAME, "MCsocket", WS_POPUP, 0, 0,
										   8, 8, NULL, NULL, MChInst, NULL);
#endif
			// Without a user interface (-ui, and the server engine) the sockets
			// signal this event (WSAEventSelect) instead of sending messages
			// to sockethwnd, and Poll waits for it. Creating it was lost when
			// w32spec.cpp was removed in 2016: since then WSAEventSelect failed
			// on its NULL handle, so accept connections never listened.
			if (MCnoui && g_socket_wakeup == NULL)
				g_socket_wakeup = CreateEvent(NULL, FALSE, FALSE, NULL);
		}
	}
	MCS_seterrno(0);
	return wsainited;
}

// Whether any socket of the sets is ready now (a select() that does not wait,
// on copies, as select() changes the sets it is given).
static bool MCWindowsSocketsReady(const fd_set& p_read, const fd_set& p_write, const fd_set& p_except)
{
	fd_set t_read = p_read, t_write = p_write, t_except = p_except;
	struct timeval t_no_wait = {0, 0};
	return select(0, &t_read, &t_write, &t_except, &t_no_wait) > 0;
}

// Wait at most p_delay seconds for the notify module's event (set when
// another thread pushes a notification, for example when shell() has read
// a command's output) or the sockets' event.
static void MCWindowsWaitForWakeup(real8 p_delay)
{
	extern HANDLE g_notify_wakeup;
	HANDLE t_handles[2];
	DWORD t_count = 0;
	if (g_notify_wakeup != NULL)
		t_handles[t_count++] = g_notify_wakeup;
	if (g_socket_wakeup != NULL)
		t_handles[t_count++] = g_socket_wakeup;

	// Whole milliseconds, rounded up so that a short wait still waits; a
	// wait of INFINITE would never end.
	real8 t_milliseconds = ceil(p_delay * 1000.0);
	DWORD t_timeout = t_milliseconds < (real8)(INFINITE - 1) ? (DWORD)t_milliseconds : INFINITE - 1;
	if (t_count != 0)
		WaitForMultipleObjects(t_count, t_handles, FALSE, t_timeout);
	else
		Sleep(t_timeout);
}

//////////////////////////////////////////////////////////////////////////////////

// MW-2004-11-28: A null FPE signal handler.
static void handle_fp_exception(int p_signal)
{
	p_signal = p_signal;
}

static bool handle_is_pipe(MCWinSysHandle p_handle)
{
	DWORD t_flags;

	int t_result;
	t_result = GetNamedPipeInfo((HANDLE)p_handle, &t_flags, NULL, NULL, NULL);

	return t_result != 0;
}

///////////////////////////////////////////////////////////////////////////////
static MMRESULT tid;

void CALLBACK MCS_tp(UINT id, UINT msg, DWORD_PTR user, DWORD_PTR dw1, DWORD_PTR dw2)
{
	MCalarm = True;
}

///////////////////////////////////////////////////////////////////////////////

#define DEFINE_GUID_(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
        EXTERN_C const GUID DECLSPEC_SELECTANY name \
                = { l, w1, w2, { b1, b2,  b3,  b4,  b5,  b6,  b7,  b8 } }
// {F0B7A1A2-9847-11cf-8F20-00805F2CD064}
DEFINE_GUID_(CATID_ActiveScriptParse, 0xf0b7a1a2, 0x9847, 0x11cf, 0x8f, 0x20, 0x00, 0x80, 0x5f, 0x2c, 0xd0, 0x64);

//////////////////////////////////////////////////////////////////////////////////


bool dns_servers_from_network_params(MCListRef& r_list)
{
	MCAutoListRef t_list;
	ULONG t_buffer_size = 0;
	MCAutoBlock<byte_t> t_buffer;
    
	FIXED_INFO *t_fixed_info = nil;
    
	errno = GetNetworkParams(t_fixed_info, &t_buffer_size);
	if (errno == ERROR_NO_DATA)
	{
		r_list = MCValueRetain(kMCEmptyList);
		return true;
	}
	else if (errno != ERROR_BUFFER_OVERFLOW)
		return false;
    
	if (!t_buffer.Allocate(t_buffer_size))
		return false;
    
	if (!MCListCreateMutable('\n', &t_list))
		return false;
    
	t_fixed_info = (FIXED_INFO*)*t_buffer;
	MCMemoryClear(t_fixed_info, t_buffer_size);
    
	errno = GetNetworkParams(t_fixed_info, &t_buffer_size);
    
	if (errno == ERROR_SUCCESS)
	{
		IP_ADDR_STRING *t_addr_string = &t_fixed_info->DnsServerList;
		while (t_addr_string != nil && t_addr_string->IpAddress.String[0] != '\0')
		{
			if (!MCListAppendCString(*t_list, t_addr_string->IpAddress.String))
				return false;
			t_addr_string = t_addr_string->Next;
		}
	}
    
	return MCListCopy(*t_list, r_list);
}

#define NAMESERVER_REG_KEY "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\NameServer"
bool dns_servers_from_registry(MCListRef& r_list)
{
	MCAutoStringRef t_key, t_type, t_error;
	MCAutoValueRef t_value;
	t_key = MCSTR(NAMESERVER_REG_KEY);
	if (!MCS_query_registry(*t_key, &t_value, &t_type, &t_error))
		return false;
    
	if (!MCStringIsEmpty(*t_error))
	{
		r_list = MCValueRetain(kMCEmptyList);
		return true;
	}
    
	// If the type is wrong, abort
	if (MCValueGetTypeCode(*t_value) != kMCValueTypeCodeString)
		return false;

	MCStringRef t_string = (MCStringRef)*t_value;

	MCAutoListRef t_list;
	if (!MCListCreateMutable('\n', &t_list))
		return false;
    
	const unichar_t *t_chars;
	uindex_t t_char_count;
	t_chars = MCStringGetCharPtr(t_string);
	t_char_count = MCStringGetLength(t_string);
    
	uindex_t t_start = 0;
    
	for (uindex_t i = 0; i < t_char_count; i++)
	{
		if (t_chars[i] == ' ' || t_chars[i] == ',' || t_chars[i] == '\n')
		{
			MCAutoStringRef t_substring;
			if (!MCStringCopySubstring(t_string, MCRangeMakeMinMax(t_start, i), &t_substring) || 
					!MCListAppend(*t_list, *t_substring))
				return false;
			t_start = i + 1;
		}
	}
	if (t_start < t_char_count)
	{
		MCAutoStringRef t_final_string;
		if (!MCStringCopySubstring(t_string, MCRangeMakeMinMax(t_start, MCStringGetLength(t_string)), &t_final_string) ||
			!MCListAppend(*t_list, *t_final_string))
			return false;
	}
    
	return MCListCopy(*t_list, r_list);
}

//////////////////////////////////////////////////////////////////////////////////

static void MCS_do_launch(MCStringRef p_document)
{
	MCAutoStringRefAsWString t_document_wstr;
	/* UNCHECKED */ t_document_wstr.Lock(p_document);
	
	// MW-2011-02-01: [[ Bug 9332 ]] Adjust the 'show' hint to normal to see if that makes
	//   things always appear on top...
	int t_result;
	t_result = (int)ShellExecuteW(NULL, L"open", *t_document_wstr, NULL, NULL, SW_SHOWNORMAL);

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
			MCresult -> sets("can't open file");
		break;

		case SE_ERR_ASSOCINCOMPLETE:
		case SE_ERR_NOASSOC:
			MCresult -> sets("no association");
		break;

		case SE_ERR_DDEBUSY:
		case SE_ERR_DDEFAIL:
		case SE_ERR_DDETIMEOUT:
			MCresult -> sets("request failed");
		break;

		case 0:
		case SE_ERR_OOM:
			MCresult -> sets("no memory");
		break;
		}
	}
	else
		MCresult -> clear();
}

//////////////////////////////////////////////////////////////////////////////////
struct MCWindowsSystemService: public MCWindowsRegistry
{
    virtual bool MCISendString(MCStringRef p_command, MCStringRef& r_result, bool& r_error)
    {
        MCAutoStringRefAsWString t_command_wstr;
		/* UNCHECKED */ t_command_wstr.Lock(p_command);
		
		DWORD t_error_code;
        WCHAR t_buffer[256];
        t_buffer[0] = '\0';
        t_error_code = mciSendStringW(*t_command_wstr, t_buffer, 255, NULL);
        r_error = t_error_code != 0;
        if (!r_error)
		{
			size_t t_length;
			if (SUCCEEDED(StringCchLengthW(t_buffer, 256, &t_length)))
				return MCStringCreateWithChars(t_buffer, t_length, r_result);
		}
        
        size_t t_length;
		return mciGetErrorStringW(t_error_code, t_buffer, 255) &&
			SUCCEEDED(StringCchLengthW(t_buffer, 256, &t_length)) &&
			MCStringCreateWithChars(t_buffer, t_length, r_result);
    }
};

// MW-2005-02-22: Make this global for now so it is accesible by socket_io.cpp
real8 curtime;
static real8 starttime;
static DWORD startcount;

struct MCWindowsDesktop: public MCWindowsProcesses, public MCWindowsSystemService
{
    virtual MCServiceInterface *QueryService(MCServiceType p_type)
    {
        if (p_type == kMCServiceTypeWindowsSystem)
            return (MCWindowsSystemServiceInterface *)this;
        return nil;
    }
    
	virtual bool Initialize(void)
	{
		IO_stdin = MCsystem -> OpenFd(STD_INPUT_HANDLE, kMCOpenFileModeRead);
		IO_stdout = MCsystem -> OpenFd(STD_OUTPUT_HANDLE, kMCOpenFileModeWrite);
		IO_stderr = MCsystem -> OpenFd(STD_ERROR_HANDLE, kMCOpenFileModeWrite);

		setlocale(LC_CTYPE, MCnullstring);
		setlocale(LC_COLLATE, MCnullstring);

#ifdef _WINDOWS_SERVER
		WORD request = MAKEWORD(1, 1);
		WSADATA t_data;
		WSAStartup(request, &t_data);
#endif // _WINDOWS_SERVER

		// MW-2004-11-28: The ctype array seems to have changed in the latest version of VC++
		((unsigned short *)_pctype)[160] &= ~_SPACE;

		MCinfinity = HUGE_VAL;
		MCS_time(); // force init
		if (timeBeginPeriod(1) == TIMERR_NOERROR)
			MCS_reset_time();
		else
			MClowrestimers = True;

        MCExecContext ctxt(nil, nil, nil);
		MCStringRef t_key;
		t_key = MCSTR("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings\\ProxyEnable");
        MCAutoStringRef t_type, t_error;
        MCAutoValueRef t_value;
        MCS_query_registry(t_key, &t_value, &t_type, &t_error);
        
        MCAutoNumberRef t_enabled;
        if (*t_value != nil && ctxt.ConvertToNumber(*t_value, &t_enabled) && MCNumberFetchAsInteger(*t_enabled) == 1)
		{
            MCStringRef t_key2;
            t_key2 = MCSTR("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings\\ProxyServer");
            MCAutoStringRef t_type2, t_error2;
            MCAutoValueRef t_value2;

			MCS_query_registry(t_key2, &t_value2, &t_type2, &t_error2);

			if (*t_value2 != nil && !MCValueIsEmpty(*t_value2))
			{
				MCAutoStringRef t_http_proxy;
				/* UNCHECKED */ ctxt . ConvertToString(*t_value2, &t_http_proxy);
				MCValueAssign(MChttpproxy, *t_http_proxy);
			}
		}

		/* Default the shellCommand to the value of the COMSPEC environment
		 * variable. */
		MCAutoStringRef t_comspec;
		if (MCS_getenv(MCSTR("COMSPEC"), &t_comspec))
		{
			MCValueAssign(MCshellcmd, *t_comspec);
		}
		else
		{
			MCValueAssign(MCshellcmd, kMCEmptyString);
		}

		// MW-2005-05-26: Store a global variable containing major OS version...
		HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
		if (hNtdll)
		{
			RtlGetVersionPtr RtlGetVersion = (RtlGetVersionPtr)GetProcAddress(hNtdll, "RtlGetVersion");
			if (RtlGetVersion)
			{
				OSVERSIONINFOEXW osv;
				memset(&osv, 0, sizeof(OSVERSIONINFOEXW));
				osv.dwOSVersionInfoSize = sizeof(OSVERSIONINFOEXW);
				if (RtlGetVersion(&osv) == 0)
				{
					// Windows 11 is identified by build number >= 22000 (still reports as 10.0.x)
					if (osv.dwMajorVersion == 10 && osv.dwBuildNumber >= 22000)
					{
						// Report as Windows 11 for user clarity
						MCmajorosversion = MCOSVersionMake(11, 0, 0);
					}
					else
					{
						MCmajorosversion = MCOSVersionMake(osv.dwMajorVersion, osv.dwMinorVersion, 0);
					}
				}
			}
		}
		else
		{
			// Fallback to GetVersionExA if RtlGetVersion is not available (unlikely)
			OSVERSIONINFOA osv;
			memset(&osv, 0, sizeof(OSVERSIONINFOA));
			osv.dwOSVersionInfoSize = sizeof(OSVERSIONINFOA);
			GetVersionExA(&osv);
			MCmajorosversion = MCOSVersionMake(osv.dwMajorVersion, osv.dwMinorVersion, 0);
		}

		// MW-2012-09-19: [[ Bug ]] Adjustment to tooltip metrics for Windows.
		if (MCmajorosversion >= MCOSVersionMake(5,0,0))
		{
			MCttsize = 11;
			MCValueAssign(MCttfont, MCSTR("Tahoma"));
		}
		else if (MCmajorosversion >= MCOSVersionMake(6,0,0))
		{
			MCttsize = 11;
			MCValueAssign(MCttfont, MCSTR("Segoe UI"));
		}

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
	
	virtual void Debug(MCStringRef p_string)
	{
		MCAutoStringRefAsWString t_string;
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
            {
                curtime = starttime + (newcount - startcount) / 1000.0;
                return curtime;
            }
        }
        struct _timeb timebuffer;
        _ftime(&timebuffer);
        starttime = timebuffer.time + timebuffer.millitm / 1000.0;
		return starttime;
    }
    
    virtual void ResetTime(void)
    {
        if (!MClowrestimers)
        {
            startcount = 0;
            MCS_time();
            startcount = timeGetTime();
        }
    }
    
	virtual bool GetVersion(MCStringRef& r_string)
    {
        return MCStringFormat(r_string, "NT %d.%d", MCOSVersionGetMajor(MCmajorosversion), MCOSVersionGetMinor(MCmajorosversion));
    }
    
	virtual bool GetMachine(MCStringRef& r_string)
    {
        return MCS_getprocessor(r_string);
    }
    
	virtual bool GetAddress(MCStringRef& r_address)
    {
        if (!wsainit())
		{
			r_address = MCSTR("unknown");
			return true;
		}
        
        char *buffer = new (nothrow) char[MAXHOSTNAMELEN + 1];
        gethostname(buffer, MAXHOSTNAMELEN);
		buffer[MAXHOSTNAMELEN] = '\0';
        return MCStringFormat(r_address, "%s:%@", buffer, MCcmd);
    }
    
	virtual uint32_t GetProcessId(void)
    {
        return _getpid();
    }
	
	virtual void Alarm(real64_t p_when)
    {
        //no action
        if (!MCnoui)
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
                    tid = timeSetEvent((UINT)(p_when * 1000.0), 100, MCS_tp,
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
		GetLocaleInfoA(MAKELCID(MCS_charsettolangid(p_to_charset), SORT_DEFAULT)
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
		if (p_input_encoding >= kMCTextEncodingWindowsNative)
			t_codepage = p_input_encoding - kMCTextEncodingWindowsNative;
		else if (p_input_encoding >= kMCTextEncodingMacNative)
			t_codepage = 10000 + p_input_encoding - kMCTextEncodingMacNative;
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
		Boolean handled = False;
		int4 n;
		uindex_t i;
		fd_set rmaskfd, wmaskfd, emaskfd;
		FD_ZERO(&rmaskfd);
		FD_ZERO(&wmaskfd);
		FD_ZERO(&emaskfd);
		int4 maxfd = 0;
		if (!MCnoui)
		{
			FD_SET(p_fd, &rmaskfd);
			maxfd = p_fd;
		}
		for (i = 0 ; i < MCsockets.GetCount() ; i++)
		{
			if (MCsockets[i]->doread)
			{
				MCsockets[i]->readsome();
				i = 0;
			}
		}
		for (i = 0 ; i < MCsockets.GetCount() ; i++)
		{
			MCSocket *t_socket = MCsockets[i];
			// a socket that has something to say (a message it posted) is
			// handled whether or not its descriptor is watched
			if (t_socket->added && t_socket->fd != 0 && t_socket->resolve_state != kMCSocketStateResolving
				&& t_socket->resolve_state != kMCSocketStateError)
			{
				t_socket->added = False;
				handled = True;
			}
			uint32_t t_events = t_socket->eventswanted();
			if (t_events & kMCSocketEventRead)
				FD_SET(t_socket->fd, &rmaskfd);
			if (t_events & kMCSocketEventWrite)
				FD_SET(t_socket->fd, &wmaskfd);
			if (t_events & kMCSocketEventException)
				FD_SET(t_socket->fd, &emaskfd);
		}
        if (handled)
            p_delay = 0.0;

		// Poll is the wait of MCUIDC::wait, which runs without a user
		// interface (-ui, and the server engine). select() cannot do that
		// waiting on Windows: it fails at once (WSAEINVAL) when no socket is
		// open, so every wait used to spin a processor for its whole length.
		// Wait for the notify or the socket event instead, unless a socket is
		// ready already, and then poll the sockets without waiting, as
		// MCS_poll did before w32spec.cpp was removed in 2016.
		bool t_have_sockets = rmaskfd.fd_count != 0 || wmaskfd.fd_count != 0 || emaskfd.fd_count != 0;
		if (MCnoui)
		{
			if (p_delay > 0.0 && !(t_have_sockets && MCWindowsSocketsReady(rmaskfd, wmaskfd, emaskfd)))
				MCWindowsWaitForWakeup(p_delay);
			p_delay = 0.0;
		}
		if (!t_have_sockets)
			return handled;

		struct timeval timeoutval;
		timeoutval.tv_sec = (long)p_delay;
		timeoutval.tv_usec = (long)((p_delay - floor(p_delay)) * 1000000.0);
		n = select(maxfd + 1, &rmaskfd, &wmaskfd, &emaskfd, &timeoutval);
		if (n <= 0)
			return handled;
		for (i = 0 ; i < MCsockets.GetCount() ; i++)
		{
			MCSocket *t_socket = MCsockets[i];
			uint32_t t_events = 0;
			if (FD_ISSET(t_socket->fd, &rmaskfd))
				t_events |= kMCSocketEventRead;
			if (FD_ISSET(t_socket->fd, &wmaskfd))
				t_events |= kMCSocketEventWrite;
			if (FD_ISSET(t_socket->fd, &emaskfd))
				t_events |= kMCSocketEventException;
			if (t_events != 0)
				t_socket->handleevents(t_events);
		}
		return n != 0;
	}
    
    virtual Boolean IsInteractiveConsole(int p_fd)
	{
		if (_isatty(p_fd) != 0)
			return True;

		return False;
	}
    
    virtual int GetErrno(void)
    {
        return *g_mainthread_errno;
    }
    
    // MW-2007-12-14: [[ Bug 5113 ]] Slow-down on mathematical operations - make sure
    //   we access errno directly to stop us having to do a thread-local-data lookup.
    virtual void SetErrno(int p_errno)
    {
        *g_mainthread_errno = p_errno;
    }
    
    virtual void LaunchDocument(MCStringRef p_document)
	{
		MCS_do_launch(p_document);
	}

    virtual void LaunchUrl(MCStringRef p_document)
	{
		MCS_do_launch(p_document);
	}
    
    virtual void DoAlternateLanguage(MCStringRef p_script, MCStringRef p_language)
	{
		MCScriptEnvironment *t_environment;
		t_environment = MCscreen -> createscriptenvironment(p_language);
		if (t_environment == NULL)
			MCresult -> sets("alternate language not found");
		else
		{
			MCAutoStringRef t_result;
			t_environment -> Run(p_script, &t_result);
			t_environment -> Release();

			if (*t_result != nil)
			{
				MCresult -> setvalueref(*t_result);
			}
			else
				MCresult -> sets("execution error");
		}
	}

    virtual bool AlternateLanguages(MCListRef& r_list)
	{
		MCAutoListRef t_list;
		
		if (!MCListCreateMutable('\n', &t_list))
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
					MCAutoStringRef t_string;
					t_success = MCStringCreateWithChars(t_prog_id, wcslen(t_prog_id), &t_string) && MCListAppend(*t_list, *t_string);

					CoTaskMemFree(t_prog_id);
				}
			}
		}

		if (t_cls_enum != NULL)
			t_cls_enum -> Release();

		if (t_cat_info != NULL)
			t_cat_info -> Release();
		
		return t_success && MCListCopy(*t_list, r_list);
	}
    
    virtual bool GetDNSservers(MCListRef& r_list)
    {
        MCAutoListRef t_list;
        if (!dns_servers_from_network_params(&t_list))
            return false;
        
        if (!MCListIsEmpty(*t_list))
            return MCListCopy(*t_list, r_list);
        
        return dns_servers_from_registry(r_list);
    }
    
    virtual void ShowMessageDialog(MCStringRef p_title,
                                   MCStringRef p_message)
    {
        MCAutoStringRefAsWString t_title_w;
        if (!t_title_w . Lock(p_title))
            return;
        
        MCAutoStringRefAsWString t_message_w;
        if (!t_message_w . Lock(p_message))
            return;
        
        MessageBoxW(HWND_DESKTOP, *t_message_w, *t_title_w, MB_APPLMODAL | MB_OK);
    }
};

void MCS_multibytetounicode(const char *s, uint4 len, char *d,
                            uint4 destbufferlength, uint4 &destlen,
                            uint1 charset)
{
	char szLocaleData[6];
	uint2 codepage = 0;
	GetLocaleInfoA(MAKELCID(MCS_charsettolangid(charset), SORT_DEFAULT) ,
	               LOCALE_IDEFAULTANSICODEPAGE, szLocaleData, 6);
	codepage = (uint2)strtoul(szLocaleData, NULL, 10);
	uint4 dsize = MultiByteToWideChar( codepage, 0, s, len, (LPWSTR)d,
	                                   destbufferlength >> 1);
	destlen = dsize << 1;
}

void MCS_unicodetomultibyte(const char *s, uint4 len, char *d,
                            uint4 destbufferlength, uint4 &destlen,
                            uint1 charset)
{
	char szLocaleData[6];
	uint2 codepage = 0;
	GetLocaleInfoA(MAKELCID(MCS_charsettolangid(charset), SORT_DEFAULT)
	               , LOCALE_IDEFAULTANSICODEPAGE, szLocaleData, 6);
	codepage = (uint2)strtoul(szLocaleData, NULL, 10);
	uint4 dsize = WideCharToMultiByte( codepage, 0, (LPCWSTR)s, len >> 1,
	                                   d, destbufferlength, NULL, NULL);
	destlen = dsize;
}

MCSystemInterface *MCDesktopCreateWindowsSystem(void)
{
	return new MCWindowsDesktop;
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

uint1 MCS_langidtocharset(uint2 langid)
{
	uint2 i;
	for (i = 0; i < ELEMENTS(langidtocharsets); i++)
		if (langidtocharsets[i].langid == langid)
			return langidtocharsets[i].charset;
	return 0;
}

uint2 MCS_charsettolangid(uint1 charset)
{
	uint2 i;
	for (i = 0; i < ELEMENTS(langidtocharsets); i++)
		if (langidtocharsets[i].charset == charset)
			return langidtocharsets[i].langid;
	return 0;
}

////////////////////////////////////////////////////////////////////////////////

bool MCS_get_browsers(MCStringRef &r_browsers)
{
    r_browsers = nullptr;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
