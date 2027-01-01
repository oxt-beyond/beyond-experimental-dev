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

#include <stdio.h>
#include <stdlib.h>

#include "libbrowser_cef.h"
#include "libbrowser_cef_quiet.h"
#include "libbrowser_cef_result.h"
#include "libbrowser_cef_source.h"
#if defined(__linux__)
#include "libbrowser_cef_desktop_lnx.h"
#include "libbrowser_cef_temp_lnx.h"
#endif

#include <include/cef_app.h>
#include <include/cef_parser.h>
#include <include/wrapper/cef_scoped_temp_dir.h>
#include <atomic>
#include <list>
#include <mutex>
#include <set>

#if defined(TARGET_PLATFORM_POSIX)
#include "signal_restore_posix.h"
#include <sys/time.h>
#endif

////////////////////////////////////////////////////////////////////////////////

#define CEF_DUMMY_URL "http://libbrowser_dummy_url/"

////////////////////////////////////////////////////////////////////////////////
// String conversion

bool OXTCefStringToUtf8String(const CefString &p_cef_string, char *&r_u8_string)
{
	if (p_cef_string.empty())
		return OXTCStringClone("", r_u8_string);
	
	// CEF's UTF-16 strings are char16_t since CEF 116; the same 16-bit units as
	// unichar_t, which libcore's conversion takes
	static_assert(sizeof(*p_cef_string.c_str()) == sizeof(unichar_t), "CefString is not UTF-16");
	return OXTCStringFromUnicode(reinterpret_cast<const unichar_t *>(p_cef_string.c_str()), r_u8_string);
}

bool OXTCefStringFromUtf8String(const char *p_u8_string, cef_string_t *r_cef_string)
{
	return 0 != cef_string_from_utf8(p_u8_string, OXTCStringLength(p_u8_string), r_cef_string);
}

bool OXTCefStringFromUtf8String(const char *p_u8_string, CefString &r_cef_string)
{
	return OXTCefStringFromUtf8String(p_u8_string, r_cef_string.GetWritableStruct());
}

////////////////////////////////////////////////////////////////////////////////

bool OXTCefListToBrowserList(CefRefPtr<CefListValue> p_list, OXTBrowserListRef &r_list)
{
	bool t_success;
	t_success = true;
	
	OXTBrowserListRef t_list;
	t_list = nil;
	
	size_t t_size;
	t_size = p_list->GetSize();
	
	if (t_success)
		t_success = OXTBrowserListCreate(t_list, (uint32_t)t_size);
	
	for (uint32_t i = 0; t_success && i < t_size; i++)
	{
		switch (p_list->GetType(i))
		{
			case VTYPE_BOOL:
				t_success = OXTBrowserListSetBoolean(t_list, i, p_list->GetBool(i));
				break;
			
			case VTYPE_INT:
				t_success = OXTBrowserListSetInteger(t_list, i, p_list->GetInt(i));
				break;
			
			case VTYPE_DOUBLE:
				t_success = OXTBrowserListSetDouble(t_list, i, p_list->GetDouble(i));
				break;
			
			case VTYPE_STRING:
			{
				char *t_string = nil;
				t_success = OXTCefStringToUtf8String(p_list->GetString(i), t_string) && OXTBrowserListSetUTF8String(t_list, i, t_string);
				if (t_string != nil)
					OXTCStringFree(t_string);
				break;
			}
			
			case VTYPE_LIST:
			{
				OXTBrowserListRef t_list_val = nil;
				t_success = OXTCefListToBrowserList(p_list->GetList(i), t_list_val) && OXTBrowserListSetList(t_list, i, t_list_val);
				OXTBrowserListRelease(t_list_val);
				break;
			}
			
			case VTYPE_DICTIONARY:
			{
				OXTBrowserDictionaryRef t_dict_val = nil;
				t_success = OXTCefDictionaryToBrowserDictionary(p_list->GetDictionary(i), t_dict_val) && OXTBrowserListSetDictionary(t_list, i, t_dict_val);
				OXTBrowserDictionaryRelease(t_dict_val);
				break;
			}
			default:
				// unimplemented value type
				t_success = false;
		}
	}
	
	if (t_success)
		r_list = t_list;
	else
		OXTBrowserListRelease(t_list);
	
	return t_success;
}

bool OXTCefDictionaryToBrowserDictionary(CefRefPtr<CefDictionaryValue> p_dict, OXTBrowserDictionaryRef &r_dict)
{
	bool t_success;
	t_success = true;
	
	OXTBrowserDictionaryRef t_dict;
	t_dict = nil;
	
	CefDictionaryValue::KeyList t_key_list;
	if (t_success)
		t_success = p_dict->GetKeys(t_key_list);
	
	if (t_success)
		t_success = OXTBrowserDictionaryCreate(t_dict, (uint32_t)t_key_list.size());
	
	for (CefDictionaryValue::KeyList::iterator i = t_key_list.begin(); t_success && i < t_key_list.end(); i++)
	{
		char *t_key;
		t_key = nil;
		
		if (t_success)
			t_success = OXTCefStringToUtf8String(*i, t_key);
		
		if (t_success)
		{
			switch (p_dict->GetType(*i))
			{
				case VTYPE_BOOL:
					t_success = OXTBrowserDictionarySetBoolean(t_dict, t_key, p_dict->GetBool(*i));
					break;
				
				case VTYPE_INT:
					t_success = OXTBrowserDictionarySetInteger(t_dict, t_key, p_dict->GetInt(*i));
					break;
				
				case VTYPE_DOUBLE:
					t_success = OXTBrowserDictionarySetDouble(t_dict, t_key, p_dict->GetDouble(*i));
					break;
				
				case VTYPE_STRING:
				{
					char *t_string = nil;
					t_success = OXTCefStringToUtf8String(p_dict->GetString(*i), t_string) && OXTBrowserDictionarySetUTF8String(t_dict, t_key, t_string);
					if (t_string != nil)
						OXTCStringFree(t_string);
					break;
				}
				
				case VTYPE_LIST:
				{
					OXTBrowserListRef t_list_val = nil;
					t_success = OXTCefListToBrowserList(p_dict->GetList(*i), t_list_val) && OXTBrowserDictionarySetList(t_dict, t_key, t_list_val);
					OXTBrowserListRelease(t_list_val);
					break;
				}
				
				case VTYPE_DICTIONARY:
				{
					OXTBrowserDictionaryRef t_dict_val = nil;
					t_success = OXTCefDictionaryToBrowserDictionary(p_dict->GetDictionary(*i), t_dict_val) && OXTBrowserDictionarySetDictionary(t_dict, t_key, t_dict_val);
					OXTBrowserDictionaryRelease(t_dict_val);
					break;
				}
				
				default:
					// unimplemented value type
					t_success = false;
			}
		}
		
		if (t_key != nil)
			OXTCStringFree(t_key);
	}
	
	if (t_success)
		r_dict = t_dict;
	else
		OXTBrowserDictionaryRelease(t_dict);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

static const char *s_auth_scheme_strings[] =
{
	"basic",
	"digest",
	"ntlm",
	"negotiate",
	"spdyproxy",
	
	nil
};

bool OXTCefAuthSchemeFromCefString(const CefString &p_string, OXTCefAuthScheme &r_scheme)
{

	for (uint32_t i = 0; s_auth_scheme_strings[i] != nil; i++)
	{
		if (p_string == s_auth_scheme_strings[i])
		{
			r_scheme = (OXTCefAuthScheme)i;
			return true;
		}
	}
	
	return false;
}

////////////////////////////////////////////////////////////////////////////////
// Cef initialization / shutdown handling

static bool s_cef_initialised = false;
static bool s_cefbrowser_initialised = false;

static uint32_t s_instance_count = 0;

static CefScopedTempDir s_temp_cache;

void OXTCefBrowserExternalInit(void)
{
	// set up static vars
	s_cef_initialised = false;
	s_cefbrowser_initialised = false;
	s_instance_count = 0;
}

void OXTCefBrowserRunloopAction(void *p_context)
{
	CefDoMessageLoopWork();
}

class OXTCefBrowserApp : public CefApp, CefBrowserProcessHandler
{
public:
	virtual CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }

	virtual void OnBeforeChildProcessLaunch(CefRefPtr<CefCommandLine> p_command_line) override
	{
		if (OXTCefPlatformGetHiDPIEnabled())
			p_command_line->AppendSwitch(OXT_CEF_HIDPI_SWITCH);
#if defined(TARGET_PLATFORM_LINUX)
		AppendDeviceScaleFactor(p_command_line);
#endif
	}
	
	virtual void OnBeforeCommandLineProcessing(const CefString &p_process_type, CefRefPtr<CefCommandLine> p_command_line) override
	{
		// Enable WebRTC
		p_command_line->AppendSwitch("enable-media-stream");
#if defined(WIN32)
		// OXT-Beyond: [[ CEF 156 ]] Ask GetAuthCredentials for the name and
		// the password a page needs. Without this CEF leaves that to Chrome's
		// own prompt, which an Alloy style browser has no window for: the user
		// was never asked, and the page did not load.
		p_command_line->AppendSwitch("disable-chrome-login-prompt");
#endif
		OXTCefAppendQuietSwitches(p_command_line);
#if defined(TARGET_PLATFORM_LINUX)
		AppendDeviceScaleFactor(p_command_line);
		AppendLinuxUiToolkit(p_command_line);
		AppendLinuxOzonePlatform(p_command_line);
		AppendLinuxPasswordStore(p_command_line);
#endif
	}
	
#if defined(TARGET_PLATFORM_LINUX)
	// OXT-Beyond: [[ CEF 156 ]] The engine is a GTK 2 program. Chromium's
	// own Linux UI loads GTK 3 into the browser process (CEF 74 did not),
	// which cannot share it with GTK 2 ("cannot register existing type
	// 'GtkSettings'") and left CefInitialize to read through a null
	// pointer. The fallback UI takes nothing from GTK, as CEF 74 took
	// nothing: the page looks as it did. A ui-toolkit already given is kept.
	static void AppendLinuxUiToolkit(CefRefPtr<CefCommandLine> p_command_line)
	{
		static const char kUiToolkit[] = "ui-toolkit";
		if (!p_command_line->HasSwitch(kUiToolkit))
			p_command_line->AppendSwitchWithValue(kUiToolkit, "fallback");
	}
	
	// OXT-Beyond: [[ CEF 156 ]] The engine is an X11 program, in a Wayland
	// session too (there its windows are Xwayland's), and a browser is the
	// child of a stack's X window. Chromium chooses the platform of its own
	// windows by the session's name: where XDG_SESSION_TYPE is "wayland" it
	// takes Wayland unless it is told a platform (Chromium's
	// ui/linux/display_server_utils.cc, SetOzonePlatformForLinuxIfNeeded),
	// and a Wayland window cannot be the child of an X window (CEF issue
	// 2804). With CEF 156 before this, in a Weston and in a Mutter session,
	// Chromium made no X window in CEF's window of the stack, and with the
	// session's name alone on an X display no browser was made at all
	// (tools/ci/media_check.py --session runs both). CEF 74 had X11 alone.
	// The browser process's choice goes to its child processes with
	// Chromium's own switches. An ozone-platform already given is kept.
	static void AppendLinuxOzonePlatform(CefRefPtr<CefCommandLine> p_command_line)
	{
		static const char kOzonePlatform[] = "ozone-platform";
		if (!p_command_line->HasSwitch(kOzonePlatform))
			p_command_line->AppendSwitchWithValue(kOzonePlatform, "x11");
	}
	
	// OXT-Beyond: [[ CEF 156 ]] Chromium encrypts its cookies with a key that
	// it keeps in the desktop's key store (GNOME's keyring, KDE's wallet), and
	// asks the store for it as the first browser is made. Where the store is
	// locked or was never set up (a computer that logs its user in by itself,
	// a light desktop), the desktop then asked its user for a password as soon
	// as a stack had a browser, the Dictionary's too: "An application wants to
	// create a new keyring". The key has no use here. What a browser stores is
	// in a temporary folder of this program (s_temp_cache) and is removed as it
	// quits. So Chromium takes the key that is built into it, and the store is
	// not asked. A password-store already given is kept.
	static void AppendLinuxPasswordStore(CefRefPtr<CefCommandLine> p_command_line)
	{
		static const char kPasswordStore[] = "password-store";
		if (!p_command_line->HasSwitch(kPasswordStore))
			p_command_line->AppendSwitchWithValue(kPasswordStore, "basic");
	}
	
	// OXT-Beyond: [[ HiDPI ]] CEF on Linux takes no scale from the desktop (a
	// Chromium of its own gets it from GTK), so on a desktop at 200% the
	// browser's window had the right size and the page in it was drawn at
	// half the size of the rest of the stack. Where the engine scales its
	// windows (OXTLinuxGetLogicalToScreenScale), CEF now draws at that scale,
	// as Chromium does on Windows and macOS: CSS pixels stay the stack's
	// points. The renderer and GPU processes are given the switch too. At a
	// scale of 1 nothing is added, as before.
	static void AppendDeviceScaleFactor(CefRefPtr<CefCommandLine> p_command_line)
	{
		static const char kForceDeviceScaleFactor[] = "force-device-scale-factor";
		
		double t_scale;
		t_scale = OXTCefPlatformGetDeviceScaleFactor();
		if (t_scale <= 1.0 || p_command_line->HasSwitch(kForceDeviceScaleFactor))
			return;
		
		char t_value[32];
		snprintf(t_value, sizeof(t_value), "%g", t_scale);
		p_command_line->AppendSwitchWithValue(kForceDeviceScaleFactor, t_value);
	}
#endif

	IMPLEMENT_REFCOUNTING(OXTCefBrowserApp);
};

extern "C" int initialise_weak_link_cef(void);

// These come from the engine we link to.
extern "C" void *OXTSupportLibraryLoad(const char *p_path);
extern "C" void OXTSupportLibraryUnload(void *p_handle);
extern "C" char *OXTSupportLibraryCopyNativePath(void *p_handle);

#if defined(WIN32)
static const char *kCefProcessName = "libbrowser-cefprocess.exe";
static const char *kCefPathSeparatorStr = "\\";
static const char kCefPathSeparator = '\\';
#else
static const char *kCefProcessName = "libbrowser-cefprocess";
static const char *kCefPathSeparatorStr = "/";
static const char kCefPathSeparator = '/';
#endif

#if defined(TARGET_PLATFORM_LINUX)

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

////////////////////////////////////////////////////////////////////////////////

static bool get_link_size(const char *p_path, uint32_t &r_size)
{
    if (p_path == nil)
        return false;
    
    struct stat t_stat;
    if (lstat(p_path, &t_stat) == -1)
        return false;
    
    r_size = t_stat.st_size;
    return true;
}

static bool get_link_path(const char *p_link, char *&r_path)
{
    bool t_success;
    
    char *t_buffer;
    t_buffer = nil;
    
    uint32_t t_link_size;
    t_success = get_link_size(p_link, t_link_size);
    
    while (t_success)
    {
        uint32_t t_buffer_size;
        t_buffer_size = t_link_size + 1;
        t_success = OXTBrowserMemoryReallocate(t_buffer, t_buffer_size, t_buffer);
        
        if (t_success)
        {
            int32_t t_read;
            t_read = readlink(p_link, t_buffer, t_buffer_size);
            
            t_success = t_read >= 0;
            t_link_size = t_read;
            
            // All of it was read if there is room left
            if (t_success && t_link_size < t_buffer_size)
            {
                t_buffer[t_link_size] = '\0';
                r_path = t_buffer;
                return true;
            }
        }
    }
    
    OXTBrowserMemoryDeallocate(t_buffer);
    
    return false;
}

static bool get_exe_path_from_proc_fs(char *&r_path)
{
    return get_link_path("/proc/self/exe", r_path);
}

//////////

const char *__OXTCefPlatformGetExecutableFolder(void)
{
    static char *s_exe_path = nil;
    
    if (s_exe_path == nil)
    {
        bool t_success;
        t_success = get_exe_path_from_proc_fs(s_exe_path);
        if (t_success)
        {
            // remove library component from path
            uint32_t t_index;
            if (OXTCStringLastIndexOf(s_exe_path, '/', t_index))
                s_exe_path[t_index] = '\0';
        }
    }
    
    return s_exe_path;
}
#endif

// CEF 156 sends process messages through a frame, not a browser, and
// does not say whether one was sent. Messages go through the main frame,
// as CEF 74 sent a browser's: false when the browser has none (it has
// closed), as CEF 74's CefBrowser::SendProcessMessage returned then.
static inline bool OXTCefSendProcessMessage(CefRefPtr<CefBrowser> p_browser, CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message)
{
	if (p_browser == nullptr || p_message == nullptr)
		return false;
	CefRefPtr<CefFrame> t_frame = p_browser->GetMainFrame();
	if (t_frame == nullptr || !t_frame->IsValid())
		return false;
	t_frame->SendProcessMessage(p_target, p_message);
	return true;
}

static bool __OXTCefGetLibraryPath(char*& r_path)
{
    void *t_module = nullptr;
    if (t_module == nullptr)
        t_module = OXTSupportLibraryLoad("./CEF/libcef");
    /* TODO[Bug 19381] On Linux and Windows, the in-git-checkout
     * location of CEF is "./CEF" but once LiveCode is installed it's
     * in "./Externals/CEF". */
#if defined(WIN32) || defined(TARGET_PLATFORM_LINUX)
    if (t_module == nullptr)
        t_module = OXTSupportLibraryLoad("./Externals/CEF/libcef");
#endif

    char *t_module_path =
            t_module != nullptr ? OXTSupportLibraryCopyNativePath(t_module)
                                : nullptr;
    
    OXTSupportLibraryUnload(t_module);

    if (t_module_path == nullptr)
    {
        return false;
    }

    char *t_last_sep =
        strrchr(t_module_path,
                kCefPathSeparator);

    if (t_last_sep == nullptr)
    {
        free(t_module_path);
        return false;
    }

    *t_last_sep = '\0';

    r_path = t_module_path;

    return true;
}

static bool __OXTCefAppendPath(const char *p_base, const char *p_path, char *&r_path)
{
    if (p_base == nil)
        return OXTCStringClone(p_path, r_path);
    else if (OXTCStringEndsWith(p_base, kCefPathSeparatorStr) ||
             *p_path == '\0')
        return OXTCStringFormat(r_path, "%s%s", p_base, p_path);
    else
        return OXTCStringFormat(r_path, "%s%s%s", p_base, kCefPathSeparatorStr, p_path);
}

static bool __OXTCefBuildPath(const char *p_library_path,
                             const char *p_suffix,
                             cef_string_t* r_string)
{
    char *t_process_path = nullptr;
    if (!__OXTCefAppendPath(p_library_path,
                           p_suffix,
                           t_process_path) ||
        !OXTCefStringFromUtf8String(t_process_path,
                                   r_string))
    {
        free(t_process_path);
        return false;
    }

    return true;
}

#if defined(__linux__)
#include <limits.h>
#include <string.h>
#include <unistd.h>

// The arguments CefExecuteProcess and CefInitialize take on Linux. CEF 74
// took none; CEF 156 starts Chrome's browser process, which reads the
// program from them (command_line_args_disabled keeps any switch out), so
// they hold argv[0] as main() would: the engine, from /proc/self/exe
static CefMainArgs OXTCefLinuxMainArgs(void)
{
	static char s_program[PATH_MAX];
	static char *s_argv[2] = { s_program, nullptr };
	if (s_program[0] == '\0')
	{
		ssize_t t_length = readlink("/proc/self/exe", s_program, sizeof(s_program) - 1);
		if (t_length > 0)
			s_program[t_length] = '\0';
		else
			strcpy(s_program, "oxt-beyond");
	}
	return CefMainArgs(1, s_argv);
}
#endif

// IM-2014-03-13: [[ revBrowserCEF ]] Initialisation of the CEF library
bool OXTCefInitialise(void)
{
	if (s_cef_initialised)
		return true;

    ////////

    char *t_library_path = nullptr;
    if (!__OXTCefGetLibraryPath(t_library_path))
        return false;

    ////////

#if defined(__linux__)
	CefMainArgs t_args = OXTCefLinuxMainArgs();
#else
	CefMainArgs t_args;
#endif
	CefSettings t_settings;
	t_settings.multi_threaded_message_loop = OXT_CEF_USE_MULTITHREADED_MESSAGELOOP;
	t_settings.command_line_args_disabled = true;
	t_settings.windowless_rendering_enabled = true;
	t_settings.no_sandbox = true;
#ifdef _DEBUG
	t_settings.log_severity = LOGSEVERITY_VERBOSE;
#else
	t_settings.log_severity = LOGSEVERITY_DISABLE;
#endif
	
    bool t_success = true;
#ifdef TARGET_PLATFORM_LINUX
    if (t_success)
        t_success = __OXTCefBuildPath(__OXTCefPlatformGetExecutableFolder(), kCefProcessName, &t_settings.browser_subprocess_path);
#else
    if (t_success)
        t_success = __OXTCefBuildPath(t_library_path, kCefProcessName, &t_settings.browser_subprocess_path);
#endif

	if (t_success)
		t_success = __OXTCefBuildPath(t_library_path, "locales", &t_settings.locales_dir_path);
	if (t_success)
		t_success = __OXTCefBuildPath(t_library_path, "", &t_settings.resources_dir_path);

	if (t_success)
		t_success = s_temp_cache.CreateUniqueTempDir();
	
	if (t_success)
	{
		CefString(&t_settings.cache_path).FromString(s_temp_cache.GetPath());
		// (without them there is a browser too, one that calls more often)
		/* UNCHECKED */ OXTCefWriteQuietPreferences(s_temp_cache.GetPath());
	}

	CefRefPtr<CefApp> t_app = new (nothrow) OXTCefBrowserApp();
	
	if (t_success)
		t_success = -1 == CefExecuteProcess(t_args, t_app, nil);
	
	if (t_success)
	{
#if defined(TARGET_PLATFORM_POSIX)
		struct itimerval t_old_timer, t_new_timer;
		memset(&t_new_timer, 0, sizeof(t_new_timer));
		
		setitimer(ITIMER_REAL, &t_new_timer, &t_old_timer);
		BackupSignalHandlers();
#endif
#if defined(__linux__)
		{
			// OXT-Beyond: [[ CEF 156 ]] Chromium starts as on a desktop
			// with no name, or on GNOME and its like it loads GTK 3 into
			// this GTK 2 process and ends it (libbrowser_cef_desktop_lnx.h)
			OXTCefLinuxDesktopNameHider t_no_desktop_name;
			// and it ends the program where the path of the folder for
			// temporary files is long (libbrowser_cef_temp_lnx.h)
			OXTCefLinuxShortTempFolder t_short_temp_folder;
			t_success = CefInitialize(t_args, t_settings, t_app, nil);
		}
#else
		t_success = CefInitialize(t_args, t_settings, t_app, nil);
#endif
		
#if defined(TARGET_PLATFORM_POSIX)
		RestoreSignalHandlers();
		setitimer(ITIMER_REAL, &t_old_timer, nil);
#endif
	}
	
	s_cef_initialised = t_success;

    free(t_library_path);
	
	return s_cef_initialised;
}

// IM-2014-03-13: [[ revBrowserCEF ]] Initialise CEF & install the runloop action
bool OXTCefBrowserInitialise(void)
{
	if (s_cefbrowser_initialised)
		return true;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
	{
		t_success = initialise_weak_link_cef();
	}
	
	if (t_success)
		t_success = OXTCefInitialise();
	
	if (t_success && !OXT_CEF_USE_MULTITHREADED_MESSAGELOOP)
		t_success = OXTBrowserAddRunloopAction(OXTCefBrowserRunloopAction, nil);
	
	s_cefbrowser_initialised = t_success;
	
	return s_cefbrowser_initialised;
}

// IM-2014-03-13: [[ revBrowserCEF ]] Shutdown the CEF library
void OXTCefFinalise(void)
{
	if (!s_cef_initialised)
		return;

	if (s_temp_cache.IsValid())
	{
		(void) s_temp_cache.Delete();
	}
	
	CefShutdown();

	s_cef_initialised = false;
}

// IM-2014-03-13: [[ revBrowserCEF ]] Shut down the browser
void OXTCefBrowserFinalise(void)
{
	if (!s_cefbrowser_initialised)
		return;
	
	if (!OXT_CEF_USE_MULTITHREADED_MESSAGELOOP)
		OXTBrowserRemoveRunloopAction(OXTCefBrowserRunloopAction, nil);
	
	s_cefbrowser_initialised = false;
}

void OXTCefIncrementInstanceCount(void)
{
	if (s_instance_count == 0)
	/* UNCHECKED */ OXTCefBrowserInitialise();
	
	s_instance_count++;
}

void OXTCefDecrementInstanceCount(void)
{
	if (s_instance_count == 0)
		return;
	
	s_instance_count--;
	
	if (s_instance_count == 0)
		OXTCefBrowserFinalise();
}

////////////////////////////////////////////////////////////////////////////////
// Browser client - receives callback messages from the browser

struct OXTCefErrorInfo
{
	CefString url;
	CefString error_message;
	CefLoadHandler::ErrorCode error_code;
};

// The URL of Chromium's error page in CEF 74 (since Chromium shows it at the
// URL that failed)
static const char kOXTCefErrorPageURL[] = "chrome-error://chromewebdata/";

class OXTCefBrowserClient : public CefClient, CefLifeSpanHandler, CefRequestHandler, CefResourceRequestHandler, /* CefDownloadHandler ,*/ CefLoadHandler, CefContextMenuHandler, CefDragHandler, CefFocusHandler, CefFrameHandler, CefKeyboardHandler
{
public:
	enum PageOrigin
	{
		kNone,
		kSetUrl,
		kSetSource,
		kBrowse,
	};

private:
	int m_browser_id;
	int m_popup_browser_id = 0;

	// The browser, nil once it is closed.
	// OXT-Beyond: a script closes it on the engine's thread, and it is deleted
	// then, while CEF's threads may be in the methods below. Each of them holds
	// the lock from the look whether there is a browser until it is done with
	// it, and OnOwnerClosed waits for that. So nothing that waits for the
	// engine's thread is done with the lock held: a page is loaded (which moves
	// the focus) and a dialog shown without it. Recursive, as one of the
	// methods may lead CEF to call another.
	OXTCefBrowserBase *m_owner;
	std::recursive_mutex m_owner_mutex;
	
	// The requests sent to the page that it has not answered yet
	OXTCefPendingResults m_pending_results;
	// How many handlers wait in GetSource, and are woken when the page changes
	std::atomic<int> m_source_waits { 0 };
	// (frame identifiers are strings since CEF 121)
	std::map<CefString, OXTCefErrorInfo> m_load_error_frames;
	
	// Describes where loading url requests came from
	std::map<CefString, PageOrigin> m_load_url_origins;
	// OXT-Beyond: a script that loads a page adds to them on the engine's
	// thread, the loads look them up and take them off on CEF's
	std::mutex m_load_url_mutex;
	
	PageOrigin m_displayed_page_origin;

	// Whether the main frame shows Chromium's error page for a load that
	// failed: CEF 74 showed it at its own URL, and Chromium now shows it at
	// the URL that failed (see OnLoadEnd). Until the next page starts.
	bool m_shows_error_page = false;

	// The pages given as htmlText, until their URL is requested
	OXTCefPendingSource m_pending_sources;

	// Error handling - we need to keep track of url that failed to load in a
	// frame so we can send the correct url in onLoadEnd()
	void AddLoadErrorFrame(const CefString &p_id, const CefString &p_url, const CefString &p_error_msg, CefLoadHandler::ErrorCode p_error_code)
	{
		m_load_error_frames[p_id].url = p_url;
		m_load_error_frames[p_id].error_message = p_error_msg;
		m_load_error_frames[p_id].error_code = p_error_code;
	}
	
	bool FindLoadErrorFrame(const CefString &p_id, OXTCefErrorInfo &r_info, bool p_delete)
	{
		std::map<CefString, OXTCefErrorInfo>::iterator t_iter;
		t_iter = m_load_error_frames.find(p_id);
		
		if (t_iter == m_load_error_frames.end())
			return false;
		
		r_info = t_iter->second;
		
		if (p_delete)
			m_load_error_frames.erase(t_iter);
		
		return true;
	}
	
	bool RemoveLoadErrorFrame(const CefString &p_id, CefString &r_error_url, CefString &r_error_msg, CefLoadHandler::ErrorCode &r_error_code)
	{
		OXTCefErrorInfo t_info;
		
		if (!FindLoadErrorFrame(p_id, t_info, true))
			return false;
		
		r_error_url = t_info.url;
		r_error_msg = t_info.error_message;
		r_error_code = t_info.error_code;
		
		return true;
	}
	
	bool FetchLoadErrorFrame(const CefString &p_id, CefString &r_error_url, CefString &r_error_msg, CefLoadHandler::ErrorCode &r_error_code)
	{
		OXTCefErrorInfo t_info;
		
		if (!FindLoadErrorFrame(p_id, t_info, false))
			return false;
		
		r_error_url = t_info.url;
		r_error_msg = t_info.error_message;
		r_error_code = t_info.error_code;
		
		return true;
	}
	
public:
	OXTCefBrowserClient(OXTCefBrowserBase *p_owner)
	{
		m_owner = p_owner;
		m_browser_id = 0;
		m_displayed_page_origin = PageOrigin::kNone;
	}
	
	// IM-2014-07-21: [[ Bug 12296 ]] Method to allow owner to notify client of its deletion
	void OnOwnerClosed(void)
	{
		{
			std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
			m_owner = nil;
		}
		
		// OXT-Beyond: a handler that ran while another waits for the page
		// closed the browser: the wait ends
		if (m_pending_results.EndAll())
			OXTBrowserRunloopBreakWait();
	}
	
	// Tell browser which callback interfaces we implement
	virtual CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
	virtual CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
//	virtual CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
	virtual CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
	virtual CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return this; }
	virtual CefRefPtr<CefDragHandler> GetDragHandler() override { return this; }
	virtual CefRefPtr<CefFocusHandler> GetFocusHandler() override { return this; }
	virtual CefRefPtr<CefFrameHandler> GetFrameHandler() override { return this; }
	virtual CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
	
	void AddLoadingUrl(const CefString &p_url, PageOrigin p_origin)
	{
		std::lock_guard<std::mutex> t_lock(m_load_url_mutex);
		m_load_url_origins[p_url] = p_origin;
	}
	
	void RemoveLoadingUrl(const CefString &p_url)
	{
		std::lock_guard<std::mutex> t_lock(m_load_url_mutex);
		m_load_url_origins.erase(p_url);
	}
	
	bool GetLoadingUrlOrigin(const CefString &p_url, PageOrigin &r_origin)
	{
		std::lock_guard<std::mutex> t_lock(m_load_url_mutex);
		auto t_iter = m_load_url_origins.find(p_url);
		if (t_iter == m_load_url_origins.end())
			return false;

		r_origin = t_iter->second;
		return true;
	}

	// Loads the page in the browser: a script's, or the one a popup asks for
	bool GoToURL(CefRefPtr<CefBrowser> p_browser, const CefString &p_url)
	{
		CefRefPtr<CefFrame> t_frame;
		t_frame = p_browser->GetMainFrame();
		
		if (t_frame == nil)
			return false;
		
		AddLoadingUrl(p_url, PageOrigin::kSetUrl);
		
		t_frame->LoadURL(p_url);
		return true;
	}

	void ResetAuthRequests(bool p_page_left)
	{
		std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
		if (m_owner != nil)
			m_owner->PlatformResetAuthRequests(p_page_left);
	}

	void SetPendingSource(const CefString &p_url, const std::string &p_html)
	{
		m_pending_sources.Set(p_url, p_html);
	}

	bool TakePendingSource(const CefString &p_url, std::string &r_html)
	{
		return m_pending_sources.Take(p_url, r_html);
	}

	PageOrigin GetDisplayedPageOrigin()
	{
		return m_displayed_page_origin;
	}

	bool ShowsErrorPage()
	{
		return m_shows_error_page;
	}

	// OXT-Beyond: send the page a request it answers with OXT_CEFMSG_RESULT.
	// The answer goes to p_result (libbrowser_cef_result.h).
	void SendRequest(CefRefPtr<CefFrame> p_frame, CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message, CefRefPtr<OXTCefMessageResult> p_result)
	{
		CefString t_frame_id;
		t_frame_id = p_frame->GetIdentifier();
		
		CefRefPtr<CefListValue> t_args;
		t_args = p_message->GetArgumentList();
		t_args->SetInt(t_args->GetSize(), m_pending_results.Add(t_frame_id, p_result));
		
		p_frame->SendProcessMessage(p_target, p_message);
		
		// The frame may have gone just before the request was added, too early
		// for OnFrameDestroyed to end it: the message then went nowhere
		if (!p_frame->IsValid())
			m_pending_results.EndFrame(t_frame_id);
	}
	
	// OXT-Beyond: wait for the html that the page in this frame was asked for.
	// It never comes if the page is gone. CEF then lets go of the visitor, which
	// ends the request, but keeps one it could not send yet with a frame that
	// is still the browser's: a page whose process ended as it started.
	void WaitForSource(CefRefPtr<OXTCefMessageResult> p_result, const CefString &p_frame_id)
	{
		m_source_waits++;
		
		bool t_success;
		t_success = true;
		
		while (t_success && !p_result->HaveResult() && !m_pending_results.IsPageGone(p_frame_id))
			t_success = OXTBrowserRunloopWait();
		
		m_source_waits--;
	}
	
	// OXT-Beyond: the main frame that replaces the one with this identifier,
	// whose page is gone. CEF lets go of a page some milliseconds before the
	// next one is there. nil if none is coming: the page crashed, or the
	// browser is closed.
	CefRefPtr<CefFrame> WaitForNextPage(CefRefPtr<CefBrowser> p_browser, const CefString &p_frame_id)
	{
		m_source_waits++;
		
		CefRefPtr<CefFrame> t_frame;
		t_frame = p_browser->GetMainFrame();
		while (t_frame != nil && t_frame->GetIdentifier() == p_frame_id)
		{
			t_frame = nil;
			if (p_browser->IsLoading() && OXTBrowserRunloopWait())
				t_frame = p_browser->GetMainFrame();
		}
		
		m_source_waits--;
		
		return t_frame;
	}
	
	virtual bool OnProcessMessageReceived(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefProcessId p_source_process, CefRefPtr<CefProcessMessage> p_message) override
	{
		CefString t_message_name;
		t_message_name = p_message->GetName();
		
		if (t_message_name == OXT_CEFMSG_RESULT)
		{
			// When we get a result message, the result is stored in the message result object
			// of the request it answers (none, if that one waits no more)
			
			CefRefPtr<CefListValue> t_args;
			t_args = p_message->GetArgumentList();
			
			CefRefPtr<OXTCefMessageResult> t_result;
			t_result = m_pending_results.Take(t_args->GetInt(2));
			
			if (t_result != nil)
			{
				switch (t_args->GetType(1))
				{
					case VTYPE_STRING:
						t_result->SetResult(t_args->GetBool(0), t_args->GetString(1));
						break;
						
					case VTYPE_INT:
						t_result->SetResult(t_args->GetBool(0), t_args->GetInt(1));
						break;
						
					default:
						OXTAssert(false);
				}
			}
			
			OXTBrowserRunloopBreakWait();
			
			return true;
		}
		else if (t_message_name == OXT_CEFMSG_GET_JS_HANDLER_LIST)
		{
			// OXT-Beyond: [[ CEF 156 ]] A render process made a main frame's
			// script context before it was sent the handler list (a page of
			// another site, in a process of its own): send it to that frame.
			std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
			if (m_owner != nil && p_frame != nil && p_frame->IsMain())
				/* UNCHECKED */ m_owner->SyncJavaScriptHandlers(p_frame);
			return true;
		}
		else if (t_message_name == OXT_CEFMSG_JS_HANDLER)
		{
			// Handle JavaScript call to LiveCode handler
			
			CefRefPtr<CefListValue> t_args;
			t_args = p_message->GetArgumentList();
			
			char *t_handler;
			t_handler = nil;
			
			bool t_success;
			t_success = true;
			
			// IM-2014-07-21: [[ Bug 12296 ]] Don't proceed with callback if browser has been closed
			std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
			if (t_success)
				t_success = nil != m_owner;
			
			if (t_success)
				t_success = OXTCefStringToUtf8String(t_args->GetString(0), t_handler);

			OXTBrowserListRef t_param_list;
			t_param_list = nil;
			
			if (t_success)
				t_success = OXTCefListToBrowserList(t_args->GetList(1), t_param_list);
			
			if (t_success)
				m_owner->OnJavaScriptCall(t_handler, t_param_list);
			
			if (t_handler)
				OXTCStringFree(t_handler);
			
			if (t_param_list != nil)
				OXTBrowserListRelease(t_param_list);
			
			return true;
		}
#if defined(TARGET_PLATFORM_LINUX)
		else if (t_message_name == OXT_CEFMSG_TAKE_FOCUS)
		{
			// The page was clicked: give the browser the keyboard, as CEF
			// does itself only under some window managers (see
			// OXTCefRenderApp::OnContextCreated). OnSetFocus lets this one
			// through (FOCUS_SOURCE_SYSTEM).
			if (m_owner != nil && p_browser != nil)
				p_browser->GetHost()->SetFocus(true);
			return true;
		}
#endif
		
		return CefClient::OnProcessMessageReceived(p_browser, p_frame, p_source_process, p_message);
	}
	
	// CefLifeSpanHandler interface
	// Called on UI thread
	virtual void OnAfterCreated(CefRefPtr<CefBrowser> p_browser) override
	{
		// Keep track of first created browser instance. Any others belong to pop-ups
		if (m_browser_id == 0)
		{
			m_browser_id = p_browser->GetIdentifier();
			// IM-2014-07-21: [[ Bug 12296 ]] Check owner has not been closed before invoking callback
			std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
			if (m_owner != nil)
				m_owner->OnCefBrowserCreated(p_browser);
		}
		else
		{
			m_popup_browser_id = p_browser->GetIdentifier();
		}

		OXTCefIncrementInstanceCount();
	}
	
	virtual void OnBeforeClose(CefRefPtr<CefBrowser> p_browser) override
	{
		{
			std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
			if (m_owner != nil)
				m_owner->OnCefBrowserClosed(p_browser);
		}
		
		OXTCefDecrementInstanceCount();
	}
	
	virtual bool OnBeforePopup(
							   CefRefPtr<CefBrowser> p_browser,
							   CefRefPtr<CefFrame> p_frame,
							   int p_popup_id,
							   const CefString& p_target_url,
							   const CefString& p_target_frame_name,
							   CefLifeSpanHandler::WindowOpenDisposition p_target_disposition,
							   bool p_user_gesture,
							   const CefPopupFeatures& p_popup_features,
							   CefWindowInfo& p_window_info,
							   CefRefPtr<CefClient>& p_client,
							   CefBrowserSettings& p_settings,
							   CefRefPtr<CefDictionaryValue>& p_extra_info,
							   bool* p_no_javascript_access ) override
	{
		// returning true here will prevent popup windows from opening
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return true;

		CefWindowInfo t_window_info;
		t_window_info.SetAsWindowless(p_browser->GetHost()->GetWindowHandle());
		p_window_info = static_cast<const cef_window_info_t&>(t_window_info);
		return false;

	}
	
	// Called on UI thread
	// OXT-Beyond: the page crashed, or its process was ended. OnFrameDetached
	// has said so already, unless the process ended before the page's frame was
	// attached to it.
	virtual void OnRenderProcessTerminated(CefRefPtr<CefBrowser> p_browser, TerminationStatus p_status, int p_error_code, const CefString &p_error_string) override
	{
		CefRefPtr<CefFrame> t_frame;
		t_frame = p_browser->GetMainFrame();
		if ((t_frame != nil && m_pending_results.EndPage(t_frame->GetIdentifier())) || m_source_waits > 0)
			OXTBrowserRunloopBreakWait();
	}
	
	// CefFrameHandler interface
	
	// Called on UI thread
	virtual void OnFrameAttached(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, bool p_reattached) override
	{
		if (p_frame->IsMain())
			m_pending_results.StartPage(p_frame->GetIdentifier());
	}
	
	// Called on UI thread
	// OXT-Beyond: the page in this frame is gone (replaced by another, crashed
	// or closed): what it has not answered yet it never will
	virtual void OnFrameDetached(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame) override
	{
		if (p_frame->IsMain() && m_pending_results.EndPage(p_frame->GetIdentifier()))
			OXTBrowserRunloopBreakWait();
	}
	
	// Called on UI thread
	virtual void OnFrameDestroyed(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame) override
	{
		if (p_frame->IsMain() && m_pending_results.EndFrame(p_frame->GetIdentifier()))
			OXTBrowserRunloopBreakWait();
	}
	
	// Called on UI thread
	virtual void OnMainFrameChanged(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_old_frame, CefRefPtr<CefFrame> p_new_frame) override
	{
		if (m_source_waits > 0)
			OXTBrowserRunloopBreakWait();
	}
	
	// CefDragHandler interface

	// Called on UI thread
	virtual bool OnDragEnter(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefDragData> p_drag_data, CefDragHandler::DragOperationsMask p_mask)
	{
		// cancel the drag event
		return true;
	}

	// CefRequestHandler interface
	
	// Called on UI thread
	virtual bool OnBeforeBrowse(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefRequest> p_request, bool p_user_gesture, bool p_is_redirect) override
	{
		CefRefPtr<CefBrowser> t_owner_browser;
		{
			std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
			// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
			if (nil == m_owner)
				return true;
			t_owner_browser = m_owner->GetCefBrowser();
		}

		if (p_browser->GetIdentifier() == m_popup_browser_id)
		{
			if (t_owner_browser != nil)
				/* UNCHECKED */ GoToURL(t_owner_browser, p_request->GetURL());
			p_browser->GetHost()->CloseBrowser(true);
			return false;
		}

		// OXT-Beyond: another page comes, so the one there is needs no login
		// any more, nor does one that was still to load. (Or the user has
		// clicked a link in a frame.)
		if (p_frame->IsMain() || p_user_gesture)
			ResetAuthRequests(p_frame->IsMain());

		bool t_cancel;
		t_cancel = false;
		
		CefString t_url;
		t_url = p_request->GetURL();
		
		PageOrigin t_origin = PageOrigin::kNone;

		if (p_user_gesture)
		{
			t_origin = PageOrigin::kBrowse;
			/* UNCHECKED */ AddLoadingUrl(t_url, t_origin);
		}
		else
			/* UNCHECKED */ GetLoadingUrlOrigin(t_url, t_origin);

		if (t_origin == PageOrigin::kSetSource)
			return false;
		
		char *t_url_str;
		t_url_str = nil;
		/* UNCHECKED */ OXTCefStringToUtf8String(t_url, t_url_str);
		
		if (t_url_str != nil)
			OXTCStringFree(t_url_str);
		
		return t_cancel;
	}
	
	// CefRequestHandler: since CEF 75 the requests of a page go to a
	// CefResourceRequestHandler, which is this client too (called on the IO
	// thread, as OnBeforeResourceLoad was)
	virtual CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefRequest> p_request, bool p_is_navigation, bool p_is_download, const CefString &p_request_initiator, bool &r_disable_default_handling) override
	{
		return this;
	}

	// CefResourceRequestHandler: the page given as htmlText, for the request
	// of its URL (OXTCefBrowserBase::LoadHTMLText)
	virtual CefRefPtr<CefResourceHandler> GetResourceHandler(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefRequest> p_request) override
	{
		if (p_frame == nullptr || !p_frame->IsMain())
			return nullptr;
		std::string t_html;
		if (!TakePendingSource(p_request->GetURL(), t_html))
			return nullptr;
		return OXTCefCreateSourceResourceHandler(t_html);
	}

	virtual cef_return_value_t OnBeforeResourceLoad(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefRequest> p_request, CefRefPtr<CefCallback> p_callback) override
	{
		std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return RV_CANCEL;
		
		CefString t_url;
		t_url = p_request->GetURL();
		
		PageOrigin t_origin = PageOrigin::kNone;
		/* UNCHECKED */ GetLoadingUrlOrigin(t_url, t_origin);

		if (t_origin == PageOrigin::kSetSource)
			return RV_CONTINUE;
		
		CefString t_user_agent;
		if (!m_owner->GetUserAgent(t_user_agent))
			return RV_CONTINUE;
		
		// modify request headers to set user agent
		
		CefRequest::HeaderMap t_headers;
		p_request->GetHeaderMap(t_headers);
		
		CefString t_key = "User-Agent";
		// clear any current value
		t_headers.erase(t_key);
		
		// add new value
		t_headers.insert(std::pair<CefString, CefString>(t_key, t_user_agent));
		
		p_request->SetHeaderMap(t_headers);
		
		return RV_CONTINUE;
	}
	
	// Called on IO thread
	// IM-2014-04-28: [[ CefBrowser ]] Use platform-specific method to get credentials when requested
	// (CEF 156 passes the URL of what is loaded in place of the frame)
	// OXT-Beyond: this must not wait for the user. All that the pages of every
	// browser load comes through this thread: with a box opened here none of
	// them went on until it was answered, a handler that asked one for its
	// htmlText waited too, and the engine did not quit.
	virtual bool GetAuthCredentials( CefRefPtr<CefBrowser> p_browser, const CefString &p_origin_url, bool p_is_proxy, const CefString &p_host, int p_port, const CefString &p_realm, const CefString &p_method, CefRefPtr<CefAuthCallback> p_callback) override
	{
		OXTCefAuthRequest t_request;
		if (!OXTCefAuthSchemeFromCefString(p_method, t_request.scheme))
			return false;
		
		t_request.is_proxy = p_is_proxy;
		t_request.host = p_host;
		t_request.port = p_port;
		t_request.realm = p_realm;
		t_request.url = p_origin_url;
		t_request.callback = p_callback;
		
		std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return false;
		
		return m_owner->PlatformRequestAuthCredentials(t_request);
	}
	
	// CefDownloadHandler interface
	// Methods called on UI thread
	
#if CEF_ON_DOWNLOAD_CALLBACK
	// TODO - Implement OnDownload callback
	virtual void OnBeforeDownload(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefDownloadItem> p_item, const CefString & p_suggested_name, CefRefPtr<CefBeforeDownloadCallback> p_callback) override
	{
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return;
		
		bool t_cancel;
		t_cancel = false;
		
		CefString t_url;
		t_url = p_item->GetURL();
		
		char *t_url_str;
		t_url_str = nil;
		/* UNCHECKED */ OXTCefStringToUtf8String(t_url, t_url_str);
		
		CB_DownloadRequest(m_owner->GetInst(), t_url_str, &t_cancel);
		
		if (t_url_str != nil)
			OXTCStringFree(t_url_str);
		
		CefString t_download_path;
		
		if (!t_cancel)
			p_callback->Continue(t_download_path, false);
	}
#endif
	
	// CefLoadHandler interface
	// Methods called on UI thread or render process main thread

	virtual void OnLoadingStateChange(CefRefPtr<CefBrowser> p_browser, bool p_is_loading, bool p_can_go_back, bool p_can_go_forward) override
	{
		if (!p_is_loading && m_source_waits > 0)
			OXTBrowserRunloopBreakWait();
	}
	
	virtual void OnLoadStart(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, cef_transition_type_t p_transition_type) override
	{
		std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return;
		
		// render process may have restarted so resend js handler list
		// OXT-Beyond: [[ CEF 156 ]] through the frame the page committed in
		// when it is the main frame. A page of another site has a render
		// process of its own, and GetMainFrame could still name the frame
		// of the page before it while the navigation committed. The render
		// process also keeps the list and gives it to every new main-frame
		// document before the page's own script runs (OnContextCreated in
		// libbrowser_cefprocess.cpp), so this message is no longer the only
		// way the page gets its liveCode object.
		if (p_frame != nil && p_frame->IsMain())
			m_owner->SyncJavaScriptHandlers(p_frame);
		else
			m_owner->SyncJavaScriptHandlers();
		
		CefString t_url, t_error;
		CefLoadHandler::ErrorCode t_error_code = ERR_NONE;
		
		bool t_is_error;
		t_is_error = FetchLoadErrorFrame(p_frame->GetIdentifier(), t_url, t_error, t_error_code);
		
		if (!t_is_error)
			t_url = p_frame->GetURL();
		
		bool t_frame;
		t_frame = !p_frame->IsMain();

		PageOrigin t_origin = PageOrigin::kNone;
		/* UNCHECKED */ GetLoadingUrlOrigin(t_url, t_origin);

		if (!t_frame && !t_is_error)
		{
			m_displayed_page_origin = t_origin;
			// the next page leaves the error page
			m_shows_error_page = false;
		}

		if (!t_frame && t_origin == PageOrigin::kSetSource)
			return;
		
		char *t_url_str;
		t_url_str = nil;
		/* UNCHECKED */ OXTCefStringToUtf8String(t_url, t_url_str);
		
		if (!t_is_error)
		{
			if (!t_frame)
				m_owner->OnNavigationBegin(t_frame, t_url_str);
			
			m_owner->OnDocumentLoadBegin(t_frame, t_url_str);
		}
		
		if (t_url_str != nil)
			OXTCStringFree(t_url_str);
	}
	
	virtual void OnLoadEnd(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, int p_http_status_code) override
	{
		std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return;
		
		CefString t_url, t_error;
		CefLoadHandler::ErrorCode t_error_code = ERR_NONE;
		
		bool t_is_error;
		t_is_error = RemoveLoadErrorFrame(p_frame->GetIdentifier(), t_url, t_error, t_error_code);
		
		if (!t_is_error)
			t_url = p_frame->GetURL();
		
		bool t_frame;
		t_frame = !p_frame->IsMain();

		PageOrigin t_origin = PageOrigin::kNone;
		/* UNCHECKED */ GetLoadingUrlOrigin(t_url, t_origin);
		/* UNCHECKED */ RemoveLoadingUrl(t_url);

		if (!t_frame && t_origin == PageOrigin::kSetSource)
			return CefLoadHandler::OnLoadEnd(p_browser, p_frame, p_http_status_code);
		
		char *t_url_str;
		t_url_str = nil;
		/* UNCHECKED */ OXTCefStringToUtf8String(t_url, t_url_str);
		
		if (t_is_error)
		{
			if (t_error_code != ERR_UNKNOWN_URL_SCHEME)
			{
				char *t_err_str;
				t_err_str = nil;
				/* UNCHECKED */ OXTCefStringToUtf8String(t_error, t_err_str);
				
				m_owner->OnDocumentLoadFailed(t_frame, t_url_str, t_err_str);
				
				if (!t_frame)
					m_owner->OnNavigationFailed(t_frame, t_url_str, t_err_str);
				
				if (t_err_str != nil)
					OXTCStringFree(t_err_str);
				
				// OXT-Beyond: [[ CEF 156 ]] CEF 74 then loaded Chromium's
				// error page at its own URL, which sent these two messages
				// and was the url until the next page. Chromium now shows
				// the error page at the URL that failed, with no load of its
				// own: the messages and the url are as they were.
				if (!t_frame)
				{
					m_shows_error_page = true;
					m_owner->OnDocumentLoadComplete(t_frame, kOXTCefErrorPageURL);
					m_owner->OnNavigationComplete(t_frame, kOXTCefErrorPageURL);
				}
			}
		}
		else
		{
			if (!t_frame)
				m_shows_error_page = false;
			m_owner->OnDocumentLoadComplete(t_frame, t_url_str);
			
			if (!t_frame)
				m_owner->OnNavigationComplete(t_frame, t_url_str);
		}
		
		if (t_url_str != nil)
			OXTCStringFree(t_url_str);
	}
	
	virtual void OnLoadError(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefLoadHandler::ErrorCode p_error_code, const CefString &p_error_text, const CefString &p_failed_url) override
	{
		if (p_error_code == ERR_UNKNOWN_URL_SCHEME)
		{
			bool t_frame;
			t_frame = !p_frame->IsMain();

			// (no owner: the browser has been closed)
			std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
			char *t_url_str = nullptr;
			if (m_owner != nil && OXTCefStringToUtf8String(p_failed_url, t_url_str))
			{
				m_owner->OnNavigationRequestUnhandled(t_frame, t_url_str);
			}
		}
		else if (p_error_code != ERR_ABORTED)
		{
			// IM-2015-11-16: [[ Bug 16360 ]] Contrary to the CEF API docs, OnLoadEnd is NOT called after OnLoadError when the error code is ERR_ABORTED.
			//    This occurs when requesting a new url be loaded when in the middle of loading the previous url, or when the url load is otherwise cancelled.
			AddLoadErrorFrame(p_frame->GetIdentifier(), p_failed_url, p_error_text, p_error_code);
		}
	}
	
	// ContextMenuHandler interface
	// Methods called on UI thread
	
	virtual void OnBeforeContextMenu(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefContextMenuParams> p_params, CefRefPtr<CefMenuModel> p_model) override
	{
		// (something may be pasted without a key)
		if (p_params->IsEditable())
			OXTCefCheckSpelling(p_browser);
		
		std::lock_guard<std::recursive_mutex> t_lock(m_owner_mutex);
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return;
		
		extern void OXTCefMenuFilterItems(CefRefPtr<CefMenuModel> p_menu);

		if (m_owner->GetEnableContextMenu())
			OXTCefMenuFilterItems(p_model);
		else
			p_model->Clear();
	}
	
	// CefFocusHandler interface
	
	// On Linux CEF gives its browser window the X input focus whenever a page
	// starts to load, without the window manager knowing, so the keyboard
	// stayed in the browser: the IDE window the user then clicked (a field, the
	// message box) got no more key presses on window managers that do not set
	// the focus again on a click into the window they think is active already
	// (xfwm4, Mutter and others). The browser still takes the focus when it is
	// clicked (FOCUS_SOURCE_SYSTEM: OXT_CEFMSG_TAKE_FOCUS), and the engine takes
	// it back when one of its windows is clicked (OXTScreenDC, lnx-events.cpp).
	virtual bool OnSetFocus(CefRefPtr<CefBrowser> p_browser, FocusSource p_source) override
	{
#if defined(TARGET_PLATFORM_LINUX)
		return p_source == FOCUS_SOURCE_NAVIGATION;
#else
		return false;
#endif
	}
	
	// CefKeyboardHandler interface
	
	// Called on UI thread
	virtual bool OnPreKeyEvent(CefRefPtr<CefBrowser> p_browser, const CefKeyEvent &p_event, CefEventHandle p_os_event, bool *r_is_keyboard_shortcut) override
	{
		if (p_event.focus_on_editable_field)
			OXTCefCheckSpelling(p_browser);
		return false;
	}
	
	IMPLEMENT_REFCOUNTING(OXTCefBrowserClient);
};

void OXTCefMenuFilterItems(CefRefPtr<CefMenuModel> p_menu)
{
	// Remove unwanted items from the default menu,
	// keeping text editing and autocorrect options

	cef_menu_item_type_t t_prev_type = MENUITEMTYPE_NONE;

	uindex_t t_item_count = (uindex_t)p_menu->GetCount();
	uindex_t t_index = 0;
	while (t_index < t_item_count)
	{
		bool t_remove = false;
		cef_menu_item_type_t t_type = p_menu->GetTypeAt(t_index);
		if (t_type == MENUITEMTYPE_SUBMENU)
		{
			CefRefPtr<CefMenuModel> t_submenu;
			t_submenu = p_menu->GetSubMenuAt(t_index);
			OXTCefMenuFilterItems(t_submenu);
			// remove filtered submenu if empty
			t_remove = t_submenu->GetCount() == 0;
		}
		else if (t_type == MENUITEMTYPE_SEPARATOR)
		{
			// remove separator if last item in menu was a separator
			if (t_prev_type == MENUITEMTYPE_SEPARATOR)
				t_remove = true;
		}
		else
		{
			int t_command_id;
			t_command_id = p_menu->GetCommandIdAt(t_index);
			switch (t_command_id)
			{
			case MENU_ID_UNDO:
			case MENU_ID_REDO:
			case MENU_ID_CUT:
			case MENU_ID_COPY:
			case MENU_ID_PASTE:
			case MENU_ID_DELETE:
			case MENU_ID_SELECT_ALL:
				break;

			case MENU_ID_SPELLCHECK_SUGGESTION_0:
			case MENU_ID_SPELLCHECK_SUGGESTION_1:
			case MENU_ID_SPELLCHECK_SUGGESTION_2:
			case MENU_ID_SPELLCHECK_SUGGESTION_3:
			case MENU_ID_SPELLCHECK_SUGGESTION_4:
			case MENU_ID_NO_SPELLING_SUGGESTIONS:
			case MENU_ID_ADD_TO_DICTIONARY:
				break;

			default:
				t_remove = true;
				break;
			}
		}

		if (t_remove)
		{
			p_menu->RemoveAt(t_index);
			t_item_count--;
		}
		else
		{
			// remember the type of this item
			t_prev_type = t_type;
			t_index++;
		}
	}

	// if the last item is a separator then remove it
	if (t_prev_type == MENUITEMTYPE_SEPARATOR)
	{
		p_menu->RemoveAt(t_item_count - 1);
	}
}

bool OXTCefBrowserBase::Initialize()
{
	// create client and browser
	m_client = new (nothrow) OXTCefBrowserClient(this);
	
	CefWindowInfo t_window_info;
	CefBrowserSettings t_settings;
	
	// IM-2014-05-06: [[ Bug 12384 ]] Browser must be created with non-empty URL or setting
	// htmltext will not work
	
	// Using a blank data url here forces the CEF render process to load,
	// allowing subsequent calls to OXTCefBrowserBase::LoadHTMLText to succeed
	CefString t_url("data:text/html;charset=utf-8,");
	
	// IM-2014-05-06: [[ Bug 12384 ]] Prevent callback messages for dummy URL
	m_client->AddLoadingUrl(t_url, OXTCefBrowserClient::PageOrigin::kSetSource);
	PlatformConfigureWindow(t_window_info);
	// Alloy style, as every CEF 74 browser was: Chrome style (CEF 156's
	// default) brings Chrome's own download, permission and popup handling
	t_window_info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;

	if (OXT_CEF_USE_MULTITHREADED_MESSAGELOOP)
	{
		// need to use asnyc version when not on UI thread
		if (!CefBrowserHost::CreateBrowser(t_window_info, m_client.get(), t_url, t_settings, nullptr, nullptr))
			return false;

		while (m_browser == nil)
			OXTBrowserRunloopWait();
	}
	else
		CefBrowserHost::CreateBrowserSync(t_window_info, m_client.get(), t_url, t_settings, nullptr, nullptr);
	
	return m_browser != nil;
}

void OXTCefBrowserBase::Finalize()
{
	if (m_browser != nil)
		m_browser->GetHost()->CloseBrowser(true);
	
	// IM-2014-07-21: [[ Bug 12296 ]] Notify client of browser being closed
	if (m_client)
		m_client->OnOwnerClosed();
    
    if (m_javascript_handlers != nil)
        OXTCStringFree(m_javascript_handlers);
    
	m_browser = nil;
	m_client = nil;
}

OXTCefBrowserBase::OXTCefBrowserBase()
{
	OXTCefIncrementInstanceCount();
	
	m_browser = nil;
	m_client = nil;
	m_instance_id = 0;
	
	m_send_advanced_messages = false;
	m_show_context_menu = true;
	m_allow_new_window = false;
	
	m_javascript_handlers = nil;
	m_js_handler_list = CefListValue::Create();
}

OXTCefBrowserBase::~OXTCefBrowserBase(void)
{
	OXTCefDecrementInstanceCount();
}

void OXTCefBrowserBase::Destroy()
{
	// Calling virtual methods from the destructor is A Bad Thing, so make sure
	//   we close the CEF browser (which results in a call to 
	//   virtual method PlatformCloseBrowserWindow()) before destruction.
	Finalize();
	OXTBrowserRefCounted::Destroy();
}

////////////////////////////////////////////////////////////////////////////////

OXTBrowser *OXTCefBrowserInstantiate(void *p_display, void *p_parent_window)
{
	// IM-2014-03-18: [[ revBrowserCEF ]] Make sure cef library is loaded before trying to create browser
	if (!OXTCefBrowserInitialise())
		return nil;
	
	OXTCefBrowserBase *t_browser;
	if (!OXTCefPlatformCreateBrowser(p_display, p_parent_window, t_browser))
		return nil;
	
	if (!t_browser->Initialize())
	{
		delete t_browser;
		return nil;
	}
	
	return t_browser;
}

////////////////////////////////////////////////////////////////////////////////

void OXTCefBrowserBase::OnCefBrowserCreated(CefRefPtr<CefBrowser> p_browser)
{
	if (m_browser == nil)
	{
		m_browser = p_browser;
		// Make sure we break out of the wait loop if created asynchronously
		if (OXT_CEF_USE_MULTITHREADED_MESSAGELOOP)
			OXTBrowserRunloopBreakWait();
	}
}

void OXTCefBrowserBase::OnCefBrowserClosed(CefRefPtr<CefBrowser> p_browser)
{
}

////////////////////////////////////////////////////////////////////////////////

CefRefPtr<CefBrowser> OXTCefBrowserBase::GetCefBrowser(void)
{
	return m_browser;
}

bool OXTCefBrowserBase::GetUserAgent(CefString &r_user_agent)
{
	std::lock_guard<std::mutex> t_lock(m_page_settings_mutex);
	
	if (m_user_agent.empty())
		return false;
	
	r_user_agent = m_user_agent;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// wait for result from async request
//
// OXT-Beyond: handlers run during the wait, and one of them can close the
// browser. The OXTCefBrowserBase is then deleted before the wait is over, so
// nothing that comes after it may use one: only what its caller holds itself.
static void OXTCefWaitOnResult(CefRefPtr<OXTCefMessageResult> p_result)
{
	bool t_success;
	t_success = true;
	
	while (t_success && !p_result->HaveResult())
		t_success = OXTBrowserRunloopWait();
}

// send the process message and wait for the result
bool OXTCefBrowserBase::GetMessageResult(CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message, CefRefPtr<OXTCefMessageResult> &r_result)
{
	CefRefPtr<CefFrame> t_frame;
	t_frame = m_browser->GetMainFrame();
	if (t_frame == nil || !t_frame->IsValid())
		return false;
	
	CefRefPtr<OXTCefMessageResult> t_result;
	t_result = new (nothrow) OXTCefMessageResult();
	if (t_result == nil)
		return false;
	
	m_client->SendRequest(t_frame, p_target, p_message, t_result);
	
	OXTCefWaitOnResult(t_result);
	r_result = t_result;
	
	return true;
}

bool OXTCefBrowserBase::GetMessageResultString(CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message, CefString &r_result)
{
	bool t_success;
	
	CefRefPtr<OXTCefMessageResult> t_result;
	
	t_success = GetMessageResult(p_target, p_message, t_result);
	
	if (t_success)
		t_success = t_result->GetResult(r_result);
	
	return t_success;
}

// evaluate the javascript and return the result
bool OXTCefBrowserBase::EvalJavaScript(const CefString &p_script, CefRefPtr<OXTCefMessageResult> &r_result)
{
	bool t_success;
	
	CefRefPtr<CefProcessMessage> t_message;
	t_message = CefProcessMessage::Create(OXT_CEFMSG_EXECUTE_SCRIPT);
	
	t_success = t_message != nil;
	
	if (t_success)
	{
		CefRefPtr<CefListValue> t_args;
		t_args = t_message->GetArgumentList();
		
		t_success = t_args->SetString(0, p_script);
	}
	
	if (t_success)
		t_success = GetMessageResult(PID_RENDERER, t_message, r_result);
	
	return t_success;
}

bool OXTCefBrowserBase::EvalJavaScript(const CefString &p_script, CefString &r_value)
{
	bool t_success;
	
	CefRefPtr<OXTCefMessageResult> t_result;
	
	t_success = EvalJavaScript(p_script, t_result);
	
	if (t_success)
		t_success = t_result->GetResult(r_value);
	
	return t_success;
}

bool OXTCefBrowserBase::EvalJavaScript(const CefString &p_script, int &r_value)
{
	bool t_success;
	
	CefRefPtr<OXTCefMessageResult> t_result;
	
	t_success = EvalJavaScript(p_script, t_result);
	
	if (t_success)
		t_success = t_result->GetResult(r_value);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
// Browser Properties

bool OXTCefBrowserBase::GetEnableContextMenu(void)
{
	return m_show_context_menu;
}

void OXTCefBrowserBase::SetEnableContextMenu(bool p_menu)
{
	m_show_context_menu = p_menu;
}

bool OXTCefBrowserBase::GetAllowNewWindow(void)
{
	return m_allow_new_window;
}

void OXTCefBrowserBase::SetAllowNewWindow(bool p_new_window)
{
	m_allow_new_window = p_new_window;
}

// OXT-Beyond: the page's html, for the one request that asked for it. CEF
// lets go of the visitor without a visit when the page was gone before it
// answered: the request has then failed. Either can come on any thread.
class OXTStringVisitor : public CefStringVisitor
{
private:
	CefRefPtr<OXTCefMessageResult> m_result;
	
public:
	OXTStringVisitor(CefRefPtr<OXTCefMessageResult> p_result)
	{
		m_result = p_result;
	}
	
	~OXTStringVisitor() override
	{
		if (m_result->SetResult(false, CefString()))
			OXTBrowserRunloopBreakWait();
	}
	
	void Visit(const CefString &p_string) override
	{
		m_result->SetResult(true, p_string);
		OXTBrowserRunloopBreakWait();
	}
	
	IMPLEMENT_REFCOUNTING(OXTStringVisitor);
};

char *OXTCefBrowserBase::GetSource(void)
{
	// Held for after the wait (see OXTCefWaitOnResult)
	CefRefPtr<CefBrowser> t_browser;
	t_browser = m_browser;
	CefRefPtr<OXTCefBrowserClient> t_client;
	t_client = m_client;
	
	CefString t_src;
	
	CefRefPtr<CefFrame> t_frame;
	t_frame = t_browser->GetMainFrame();
	
	while (t_frame != nil)
	{
		CefString t_frame_id;
		t_frame_id = t_frame->GetIdentifier();
		
		CefRefPtr<OXTCefMessageResult> t_result;
		t_result = new (nothrow) OXTCefMessageResult();
		if (t_result == nil)
			break;
		
		CefRefPtr<CefStringVisitor> t_visitor;
		t_visitor = new (nothrow) OXTStringVisitor(t_result);
		if (t_visitor == nil)
			break;
		
		t_frame->GetSource(t_visitor);
		
		// CEF alone holds them now, and lets go of them when the page is gone
		t_visitor = nil;
		t_frame = nil;
		
		t_client->WaitForSource(t_result, t_frame_id);
		if (t_result->GetResult(t_src))
			break;
		
		// The page went away before it answered: ask the one that replaces it
		t_frame = t_client->WaitForNextPage(t_browser, t_frame_id);
	}
	
	char *t_src_str;
	t_src_str = nil;
	
	/* UNCHECKED */ OXTCefStringToUtf8String(t_src, t_src_str);
	
	return t_src_str;
}

bool OXTCefBrowserBase::LoadHTMLText(const char *p_htmltext, const char *p_base_url)
{
	// IM-2014-06-25: [[ Bug 12701 ]] CEF will crash if given an empty source string,
	// so replace here with the source of an empty page :)
	if (p_htmltext == nil || OXTCStringLength(p_htmltext) == 0)
		p_htmltext = "<html><head></head><body></body></html>";
	
	CefString t_htmltext;
	if (!OXTCefStringFromUtf8String(p_htmltext, t_htmltext))
		return false;
	
	CefString t_base_url;
	if (!OXTCefStringFromUtf8String(p_base_url, t_base_url))
		return false;
	
	m_client->AddLoadingUrl(t_base_url, OXTCefBrowserClient::PageOrigin::kSetSource);
	// CEF 74's LoadString: the page from its URL, the request for that URL
	// answered with the html (libbrowser_cef_source.h)
	m_client->SetPendingSource(t_base_url, t_htmltext.ToString());
	m_browser->GetMainFrame()->LoadURL(t_base_url);
	
	return true;
}

void OXTCefBrowserBase::SetSource(const char *p_source)
{
	/* UNCHECKED */ LoadHTMLText(p_source, CEF_DUMMY_URL);
}

#define OXTCEF_VERTICAL_OVERFLOW_PROPERTY "document.body.style.overflowY"
#define OXTCEF_HORIZONTAL_OVERFLOW_PROPERTY "document.body.style.overflowX"
inline const char *scrollbar_property(OXTCefScrollbarDirection p_direction)
{
	return p_direction == kOXTCefScrollbarVertical ? OXTCEF_VERTICAL_OVERFLOW_PROPERTY : OXTCEF_HORIZONTAL_OVERFLOW_PROPERTY;
}

// IM-2014-08-25: [[ Bug 13272 ]] Implement CEF browser scrollbar property.
bool OXTCefBrowserBase::GetOverflowHidden(OXTCefScrollbarDirection p_direction)
{
	// property available through JavaScript
	bool t_success;
	
	CefString t_value;
	
	t_success = EvalJavaScript(scrollbar_property(p_direction), t_value);
	
	// assume scrollbars are visible if property fetch fails
	if (!t_success)
		return true;
	
	return t_value == L"hidden";
}

// IM-2014-08-25: [[ Bug 13272 ]] Implement CEF browser scrollbar property.
void OXTCefBrowserBase::SetOverflowHidden(OXTCefScrollbarDirection p_direction, bool p_hidden)
{
	// property available through JavaScript
	
	bool t_success;
	
	char *t_overflow_script;
	t_overflow_script = nil;
	
	t_success = OXTCStringFormat(t_overflow_script, "%s = \"%s\"", scrollbar_property(p_direction), p_hidden ? "hidden" : "");
	
	CefString t_return_value;
	
	// (What the page says back is nothing)
	if (t_success)
		EvalJavaScript(t_overflow_script, t_return_value);
	
	OXTCStringFree(t_overflow_script);
}

bool OXTCefBrowserBase::GetVerticalScrollbarEnabled(void)
{
	// IM-2014-08-25: [[ Bug 13272 ]] Show / hide scrollbars by setting the overflow style to empty / "hidden".
	return !GetOverflowHidden(kOXTCefScrollbarVertical);
}

void OXTCefBrowserBase::SetVerticalScrollbarEnabled(bool p_scrollbars)
{
	// IM-2014-08-25: [[ Bug 13272 ]] Show / hide scrollbars by setting the overflow style to empty / "hidden".
	/* UNCHECKED */ SetOverflowHidden(kOXTCefScrollbarVertical, !p_scrollbars);
}

bool OXTCefBrowserBase::GetHorizontalScrollbarEnabled(void)
{
	// IM-2014-08-25: [[ Bug 13272 ]] Show / hide scrollbars by setting the overflow style to empty / "hidden".
	return !GetOverflowHidden(kOXTCefScrollbarHorizontal);
}

void OXTCefBrowserBase::SetHorizontalScrollbarEnabled(bool p_scrollbars)
{
	// IM-2014-08-25: [[ Bug 13272 ]] Show / hide scrollbars by setting the overflow style to empty / "hidden".
	/* UNCHECKED */ SetOverflowHidden(kOXTCefScrollbarHorizontal, !p_scrollbars);
}

bool OXTCefBrowserBase::GetRect(OXTBrowserRect &r_rect)
{
	return PlatformGetRect(r_rect);
}

bool OXTCefBrowserBase::SetRect(const OXTBrowserRect &p_rect)
{
	return PlatformSetRect(p_rect);
}

char *OXTCefBrowserBase::GetUserAgent(void)
{
	char *t_string;
	t_string = nil;
	
	std::lock_guard<std::mutex> t_lock(m_page_settings_mutex);
	/* UNCHECKED */ OXTCefStringToUtf8String(m_user_agent, t_string);
	return t_string;
}

void OXTCefBrowserBase::SetUserAgent(const char *p_user_agent)
{
	std::lock_guard<std::mutex> t_lock(m_page_settings_mutex);
	/* UNCHECKED */ OXTCefStringFromUtf8String(p_user_agent, m_user_agent);
}

char *OXTCefBrowserBase::GetURL(void)
{
	if (m_client->GetDisplayedPageOrigin() == OXTCefBrowserClient::PageOrigin::kSetSource)
	{
		// return empty string if page was loaded from source
		char *t_url_string;
		t_url_string = nil;
		/* UNCHECKED */ OXTCStringClone("", t_url_string);
		return t_url_string;
	}

	CefString t_url;
	if (m_client->ShowsErrorPage())
		t_url = kOXTCefErrorPageURL;
	else
		t_url = m_browser->GetMainFrame()->GetURL();
	
	char *t_url_str;
	t_url_str = nil;
	
	/* UNCHECKED */ OXTCefStringToUtf8String(t_url, t_url_str);
	
	return t_url_str;
}

bool OXTCefBrowserBase::GetImage(void*& r_data, int& r_length)
{
	/* TODO - IMPLEMENT */
	return false;
}

bool OXTCefBrowserBase::GetIsSecure(void)
{
	CefRefPtr<CefBrowser> t_browser = GetCefBrowser();
	if (t_browser == nil)
		return false;

	CefRefPtr<CefBrowserHost> t_host = t_browser->GetHost();
	if (t_host == nil)
		return false;

	CefRefPtr<CefNavigationEntry> t_navigation_entry = t_host->GetVisibleNavigationEntry();
	if (t_navigation_entry == nil)
		return false;

	CefRefPtr<CefSSLStatus> t_ssl_status = t_navigation_entry->GetSSLStatus();
	if (t_ssl_status == nil)
		return false;

	return t_ssl_status->IsSecureConnection();
}

bool OXTCefBrowserBase::GetAllowUserInteraction(void)
{
	bool t_value;
	/* UNCHECKED */ PlatformGetAllowUserInteraction(t_value);
	return t_value;
}

void OXTCefBrowserBase::SetAllowUserInteraction(bool p_value)
{
	/* UNCHECKED */ PlatformSetAllowUserInteraction(p_value);
}

////////////////////////////////////////////////////////////////////////////////

// Browser Actions

bool OXTCefBrowserBase::EvaluateJavaScript(const char *p_script, char *&r_result)
{
	bool t_success;

	CefString t_script;
	t_success = OXTCefStringFromUtf8String(p_script, t_script);
	
	CefString t_return_value;
	if (t_success)
		t_success = EvalJavaScript(t_script, t_return_value);
	
	char *t_return_value_str;
	t_return_value_str = nil;
	
	if (t_success)
		t_success = OXTCefStringToUtf8String(t_return_value, t_return_value_str);
	
	if (t_success)
		r_result = t_return_value_str;
	else
		OXTCStringFree(t_return_value_str);
	
	return t_success;
}

bool OXTCefBrowserBase::GoToURL(const char *p_url)
{
	CefRefPtr<CefBrowser> t_browser = GetCefBrowser();
	if (t_browser == nil)
		return false;
	
	CefString t_url;
	if (!OXTCefStringFromUtf8String(p_url, t_url))
		return false;
	
	return m_client->GoToURL(t_browser, t_url);
}

bool OXTCefBrowserBase::StopLoading(void)
{
	m_browser->StopLoad();
	return true;
}

bool OXTCefBrowserBase::Reload(void)
{
	m_browser->Reload();
	return true;
}

bool OXTCefBrowserBase::GoBack(void)
{
	m_browser->GoBack();
	return true;
}

bool OXTCefBrowserBase::GoForward(void)
{
	m_browser->GoForward();
	return true;
}

CefRefPtr<CefListValue> OXTCefBrowserBase::GetJavaScriptHandlerList()
{
	std::lock_guard<std::mutex> t_lock(m_page_settings_mutex);
	return m_js_handler_list;
}

bool OXTCefBrowserBase::SyncJavaScriptHandlers()
{
	CefRefPtr<CefProcessMessage> t_message;
	t_message = CefProcessMessage::Create(OXT_CEFMSG_SET_JS_HANDLER_LIST);
	
	CefRefPtr<CefListValue> t_args;
	t_args = t_message->GetArgumentList();
	
	t_args->SetList(0, GetJavaScriptHandlerList()->Copy());
	
	OXTCefSendProcessMessage(m_browser, PID_RENDERER, t_message);
	
	/* UNCHECKED */ return true;
}

bool OXTCefBrowserBase::SyncJavaScriptHandlers(CefRefPtr<CefFrame> p_frame)
{
	if (p_frame == nil || !p_frame->IsValid())
		return SyncJavaScriptHandlers();
	
	CefRefPtr<CefProcessMessage> t_message;
	t_message = CefProcessMessage::Create(OXT_CEFMSG_SET_JS_HANDLER_LIST);
	
	CefRefPtr<CefListValue> t_args;
	t_args = t_message->GetArgumentList();
	
	t_args->SetList(0, GetJavaScriptHandlerList()->Copy());
	
	p_frame->SendProcessMessage(PID_RENDERER, t_message);
	
	return true;
}

bool OXTCefBrowserBase::SetJavaScriptHandlers(const char *p_handlers)
{
	bool t_success;
	t_success = true;
	
	char *t_new_handlers;
	t_new_handlers = nil;
	
	if (t_success)
		t_success = OXTCStringClone(p_handlers, t_new_handlers);
	
	char **t_handlers;
	t_handlers = nil;
	
	uint32_t t_handler_count;
	t_handler_count = 0;
	
	CefRefPtr<CefListValue> t_handler_list;
	
	if (t_success)
		t_success = nil != (t_handler_list = CefListValue::Create());
	
	if (!OXTCStringIsEmpty(t_new_handlers))
	{
		if (t_success)
			t_success = OXTCStringSplit(t_new_handlers, '\n', t_handlers, t_handler_count);
		
		if (t_success)
			t_success = t_handler_list->SetSize(t_handler_count);
		
		for (uint32_t i = 0; t_success && i < t_handler_count; i++)
		{
			CefString t_string;
			t_success = OXTCefStringFromUtf8String(t_handlers[i], t_string);
			if (t_success)
				t_success = t_handler_list->SetString(i, t_string);
		}
	}
	
	if (t_success)
	{
		{
			std::lock_guard<std::mutex> t_lock(m_page_settings_mutex);
			m_js_handler_list = t_handler_list;
		}
		/* UNCHECKED */ SyncJavaScriptHandlers();
	}
	
	if (t_success)
	{
		if (m_javascript_handlers != nil)
			OXTCStringFree(m_javascript_handlers);
		m_javascript_handlers = t_new_handlers;
		t_new_handlers = nil;
	}
	
	if (t_handlers != nil)
		OXTCStringArrayFree(t_handlers, t_handler_count);
	
	if (t_new_handlers != nil)
		OXTCStringFree(t_new_handlers);

	return t_success;
}

bool OXTCefBrowserBase::GetJavaScriptHandlers(char *&r_handlers)
{
	if (m_javascript_handlers == nil)
		return OXTCStringClone("", r_handlers);
	else
		return OXTCStringClone(m_javascript_handlers, r_handlers);
}

////////////////////////////////////////////////////////////////////////////////

void *OXTCefBrowserBase::GetNativeLayer()
{
	void *t_layer;
	if (!PlatformGetNativeLayer(t_layer))
		return nil;
	
	return t_layer;
}

bool OXTCefBrowserBase::GetBoolProperty(OXTBrowserProperty p_property, bool &r_value)
{
	switch (p_property)
	{
		case kOXTBrowserAllowNewWindows:
			r_value = GetAllowNewWindow();
			return true;
			
		case kOXTBrowserEnableContextMenu:
			r_value = GetEnableContextMenu();
			return true;
			
		case kOXTBrowserVerticalScrollbarEnabled:
			r_value = GetVerticalScrollbarEnabled();
			return true;
			
		case kOXTBrowserHorizontalScrollbarEnabled:
			r_value = GetHorizontalScrollbarEnabled();
			return true;

		case kOXTBrowserIsSecure:
			r_value = GetIsSecure();
			return true;

		case kOXTBrowserAllowUserInteraction:
			r_value = GetAllowUserInteraction();
			return true;

		default:
			break;
	}
	
	return true;
}

bool OXTCefBrowserBase::SetBoolProperty(OXTBrowserProperty p_property, bool p_value)
{
	switch (p_property)
	{
		case kOXTBrowserAllowNewWindows:
			SetAllowNewWindow(p_value);
			return true;
			
		case kOXTBrowserEnableContextMenu:
			SetEnableContextMenu(p_value);
			return true;
			
		case kOXTBrowserVerticalScrollbarEnabled:
			SetVerticalScrollbarEnabled(p_value);
			return true;
			
		case kOXTBrowserHorizontalScrollbarEnabled:
			SetHorizontalScrollbarEnabled(p_value);
			return true;

		case kOXTBrowserAllowUserInteraction:
			SetAllowUserInteraction(p_value);
			return true;

		default:
			break;
	}
	
	return true;
}

bool OXTCefBrowserBase::SetStringProperty(OXTBrowserProperty p_property, const char *p_value)
{
	switch (p_property)
	{
		case kOXTBrowserHTMLText:
			SetSource(p_value);
			return true;
			
		case kOXTBrowserJavaScriptHandlers:
			return SetJavaScriptHandlers(p_value);
			
		case kOXTBrowserUserAgent:
			SetUserAgent(p_value);
			return true;
			
		default:
			break;
	}
	
	return true;
}

bool OXTCefBrowserBase::GetStringProperty(OXTBrowserProperty p_property, char *&r_value)
{
	switch (p_property)
	{
		case kOXTBrowserHTMLText:
			r_value = GetSource();
			return true;
			
		case kOXTBrowserJavaScriptHandlers:
			return GetJavaScriptHandlers(r_value);
			
		case kOXTBrowserUserAgent:
			r_value = GetUserAgent();
			return true;
			
		case kOXTBrowserURL:
			r_value = GetURL();
			return true;
			
		default:
			break;
	}
	
	return true;
}

bool OXTCefBrowserBase::SetIntegerProperty(OXTBrowserProperty p_property, int32_t p_value)
{
	return true;
}

bool OXTCefBrowserBase::GetIntegerProperty(OXTBrowserProperty p_property, int32_t &r_value)
{
	return true;
}

////////////////////////////////////////////////////////////////////////////////
// Cef browser factory

OXTCefBrowserFactory::OXTCefBrowserFactory()
{
	OXTCefBrowserExternalInit();
}

OXTCefBrowserFactory::~OXTCefBrowserFactory()
{
	// IM-2016-03-10: [[ Bug 17029 ]] Shutdown CEF library when factory deleted
	Finalize();
}

bool OXTCefBrowserFactory::Initialize()
{
	return OXTCefBrowserInitialise();
}

void OXTCefBrowserFactory::Finalize()
{
	OXTCefBrowserFinalise();
	OXTCefFinalise();
}

bool OXTCefBrowserFactory::CreateBrowser(void *p_display, void *p_parent_view, OXTBrowser *&r_browser)
{
	if (p_parent_view == nil)
		return false;
	
	OXTBrowser *t_browser;
	t_browser = OXTCefBrowserInstantiate(p_display, p_parent_view);
	
	if (t_browser == nil)
		return false;
	
	r_browser = t_browser;
	
	return true;
}

bool OXTCefBrowserFactoryCreate(OXTBrowserFactoryRef &r_factory)
{
	OXTCefBrowserFactory *t_factory;
	t_factory = new (nothrow) OXTCefBrowserFactory();
	
	if (t_factory == nil)
		return false;
	
	if (!t_factory->Initialize())
	{
		delete t_factory;
		return false;
	}
	
	r_factory = t_factory;
	return true;
}
