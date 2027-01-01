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

#include <revolution/external.h>

#include "core.h"

#include "cefbrowser.h"
#include "cefbrowser_msg.h"
#include "libbrowser_cef_quiet.h"
#include "libbrowser_cef_result.h"
#include "libbrowser_cef_source.h"
#if defined(__linux__)
#include "libbrowser_cef_desktop_lnx.h"
#include "libbrowser_cef_temp_lnx.h"
#endif

#include <include/cef_app.h>

#include <list>
#include <set>
#include <string>

#if defined(TARGET_PLATFORM_POSIX)
#include "signal_restore_posix.h"
#include <sys/time.h>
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

// The same for what goes to a script. The caller frees it. It is nil when there is no
// memory for it, and the script gets an empty text then, as from a page that has none.
static char *OXTCefCopyText(const CefString &p_cef_string)
{
	char *t_text;
	t_text = nil;
	if (!OXTCefStringToUtf8String(p_cef_string, t_text))
		return nil;
	return t_text;
}

// (This also says false of a text that is not right UTF-8. What it gives back has
// all that is right of it then)
bool OXTCefStringFromUtf8String(const char *p_u8_string, cef_string_t *r_cef_string)
{
	return 0 != cef_string_from_utf8(p_u8_string, OXTCStringLength(p_u8_string), r_cef_string);
}

bool OXTCefStringFromUtf8String(const char *p_u8_string, CefString &r_cef_string)
{
	return OXTCefStringFromUtf8String(p_u8_string, r_cef_string.GetWritableStruct());
}

bool OXTCefStringToUInt(const CefString &p_string, uint32_t &r_int)
{
	char_t * t_tmp_string;
	t_tmp_string = nil;
	
	uint32_t t_int;
	
	bool t_success;
	t_success = OXTCefStringToUtf8String(p_string, t_tmp_string);
	if (t_success)
		t_success = OXTCStringToCardinal(t_tmp_string, t_int);
	
	if (t_tmp_string != nil)
		OXTCStringFree(t_tmp_string);
	
	if (t_success)
		r_int = t_int;
	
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
static OXTRunloopActionRef s_runloop_action = nil;

void OXTCefBrowserExternalInit(void)
{
	// set up static vars
	s_cef_initialised = false;
	s_cefbrowser_initialised = false;
	s_instance_count = 0;
	s_runloop_action = nil;
}

void OXTCefBrowserRunloopAction(void *p_context)
{
	CefDoMessageLoopWork();
}

extern "C" int initialise_weak_link_cef(void);

#if defined(WIN32)
static const char *kCefProcessName = "revbrowser-cefprocess.exe";
static const char *kCefPathSeparatorStr = "\\";
static const char kCefPathSeparator = '\\';
#else
static const char *kCefProcessName = "revbrowser-cefprocess";
static const char *kCefPathSeparatorStr = "/";
static const char kCefPathSeparator = '/';
#endif

static bool __OXTCefGetLibraryPath(char*& r_path)
{
    int t_retval = EXTERNAL_SUCCESS;

    void *t_module = nullptr;
    if (t_module == nullptr)
    {
        LoadModuleByName("./CEF/libcef", &t_module, &t_retval);
        if (t_retval != EXTERNAL_SUCCESS)
            t_module = nullptr;
    }
#if defined(WIN32) || defined(TARGET_PLATFORM_LINUX)
    if (t_module == nullptr)
    {
        LoadModuleByName("./Externals/CEF/libcef", &t_module, &t_retval);
        if (t_retval != EXTERNAL_SUCCESS)
            t_module = nullptr;
    }
#endif

    char *t_module_path =
        t_module != nullptr ? CopyNativePathOfModule(t_module, &t_retval)
        : nullptr;
    if (t_retval != EXTERNAL_SUCCESS)
        t_module_path = nullptr;

    UnloadModule(t_module, &t_retval);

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
    else if (OXTCStringEndsWith(p_base, kCefPathSeparatorStr))
        return OXTCStringFormat(r_path, "%s%s", p_base, p_path);
    else
        return OXTCStringFormat(r_path, "%s%s%s", p_base, kCefPathSeparatorStr, p_path);
}

static bool __OXTCefBuildPath(const char *p_library_path,
    const char *p_suffix,
    cef_string_t* r_string)
{
    char *t_process_path = nullptr;
    bool t_success = __OXTCefAppendPath(p_library_path, p_suffix, t_process_path) &&
        OXTCefStringFromUtf8String(t_process_path, r_string);
    free(t_process_path);

    return t_success;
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

// OXT-Beyond: [[ CEF 156 ]] What Chromium is told as it starts: that it calls
// nobody by itself (libbrowser_cef_quiet.h), and three things more on Linux.
//
// The engine is a GTK 2 program. Chromium's own Linux UI loads GTK 3 into the
// browser process (CEF 74 did not), which cannot share it with GTK 2 ("cannot
// register existing type 'GtkSettings'") and left CefInitialize to read
// through a null pointer. The fallback UI takes nothing from GTK, as CEF 74
// took nothing.
//
// And the engine is an X11 program, in a Wayland session too, with the
// browser the child of a stack's X window: Chromium, which takes Wayland
// for its own windows where XDG_SESSION_TYPE is "wayland", is told X11
// (libbrowser_cef.cpp's AppendLinuxOzonePlatform says more).
//
// And Chromium asks the desktop's key store for no key, which would make some
// desktops ask their user for a password (AppendLinuxPasswordStore there).
class OXTRevBrowserCefApp : public CefApp
{
public:
	virtual void OnBeforeCommandLineProcessing(const CefString &p_process_type, CefRefPtr<CefCommandLine> p_command_line) override
	{
		OXTCefAppendQuietSwitches(p_command_line);
		
#if defined(__linux__)
		static const char kUiToolkit[] = "ui-toolkit";
		if (!p_command_line->HasSwitch(kUiToolkit))
			p_command_line->AppendSwitchWithValue(kUiToolkit, "fallback");
		
		static const char kOzonePlatform[] = "ozone-platform";
		if (!p_command_line->HasSwitch(kOzonePlatform))
			p_command_line->AppendSwitchWithValue(kOzonePlatform, "x11");
		
		static const char kPasswordStore[] = "password-store";
		if (!p_command_line->HasSwitch(kPasswordStore))
			p_command_line->AppendSwitchWithValue(kPasswordStore, "basic");
#endif
	}
	
	IMPLEMENT_REFCOUNTING(OXTRevBrowserCefApp);
};

// OXT-Beyond: [[ CEF 156 ]] Chromium has files of its own even where its
// browsers keep nothing (revBrowser gives it no cache_path), and since CEF 120
// only one program at a time can use the folder that they are in
// (root_cache_path). No folder was given here, so all programs had the same
// one, ~/.config/cef_user_data or, on Windows, AppData\Local\CEF\User Data.
// While one of them had a revBrowser, revBrowserOpenCef said "creation failed"
// in the next, and the first opened a window of Chromium's own instead, with
// Google's start page in it (0.2.8-dp.2 to 0.2.10). With CEF 74 each had its
// browser. So each program has a folder of its own, a temporary one as the
// browser widget's is (libbrowser_cef.cpp, s_temp_cache), and it goes with the
// program: see OXTCefPlatformRemoveFolder and OXTCefPlatformRemoveOldFolders.
static const char kCefFolderPrefix[] = "oxt-revbrowser-";
static std::string s_cef_folder;

static bool __OXTCefMakeFolder(void)
{
	CefString t_temp, t_folder;
	if (!CefGetTempDirectory(t_temp))
		return false;
	
	OXTCefPlatformRemoveOldFolders(t_temp, kCefFolderPrefix);
	
	if (!CefCreateTempDirectoryInDirectory(t_temp, kCefFolderPrefix, t_folder))
		return false;
	
	s_cef_folder = t_folder.ToString();
	return true;
}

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
	t_settings.multi_threaded_message_loop = false;
	t_settings.command_line_args_disabled = true;
	t_settings.no_sandbox = true;
	t_settings.log_severity = LOGSEVERITY_VERBOSE;

    bool t_success = true;
    if (t_success)
        t_success = __OXTCefBuildPath(t_library_path, kCefProcessName, &t_settings.browser_subprocess_path);
    if (t_success)
        t_success = __OXTCefBuildPath(t_library_path, "locales", &t_settings.locales_dir_path);
    if (t_success)
        t_success = __OXTCefBuildPath(t_library_path, "", &t_settings.resources_dir_path);
    free(t_library_path);

	// (where none can be made there is still CEF's)
	if (t_success && __OXTCefMakeFolder())
	{
		CefString(&t_settings.root_cache_path).FromString(s_cef_folder);
		// (without them there is a browser too, one that calls more often)
		OXTCefWriteQuietPreferences(s_cef_folder);
	}

	CefRefPtr<CefApp> t_app = new OXTRevBrowserCefApp();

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

	if (t_success)
	{
		// (without it Chromium would never do anything)
		int t_result;
		AddRunloopAction(OXTCefBrowserRunloopAction, nil, &s_runloop_action, &t_result);
		t_success = t_result == EXTERNAL_SUCCESS;
	}

	s_cefbrowser_initialised = t_success;

	return s_cefbrowser_initialised;
}

// IM-2014-03-13: [[ revBrowserCEF ]] Shutdown the CEF library
void OXTCefFinalise(void)
{
	if (!s_cef_initialised)
		return;

    //CefShutdown();

	if (!s_cef_folder.empty())
		OXTCefPlatformRemoveFolder(s_cef_folder.c_str());
	s_cef_folder.clear();

	s_cef_initialised = false;
}

// IM-2014-03-13: [[ revBrowserCEF ]] Shut down the browser
void OXTCefBrowserFinalise(void)
{
	if (!s_cefbrowser_initialised)
		return;
	
	// IM-2014-03-13: [[ revBrowserCEF ]] CEF library can't be cleanly shutdown and restarted - don't call finalise
	// OXTCefFinalise();
	
	int t_result;
	RemoveRunloopAction(s_runloop_action, &t_result);
	s_runloop_action = nil;
	
	s_cefbrowser_initialised = false;
}

void OXTCefIncrementInstanceCount(void)
{
	// (whoever opens a browser has looked at whether this can be done:
	// OXTCefBrowserInstantiate)
	if (s_instance_count == 0)
		OXTCefBrowserInitialise();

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

// OXT-Beyond: lets the stacks run for a moment. Chromium works then too (it is a
// runloop action), and so the page's answers come. Whether to go on waiting
static bool OXTCefRunloopWait(void)
{
	int t_success;
	t_success = EXTERNAL_SUCCESS;
	RunloopWait(&t_success);
	return t_success == EXTERNAL_SUCCESS;
}

// Ends that, as what it waits for has come. It went on until something else happened,
// such as a move of the mouse, or for a minute
static void OXTCefRunloopBreakWait(void)
{
	int t_success;
	RunloopBreakWait(&t_success);
}

////////////////////////////////////////////////////////////////////////////////
// Browser client - receives callback messages from the browser

// The URL of Chromium's error page in CEF 74 (since Chromium shows it at the
// URL that failed)
static const char kOXTCefErrorPageURL[] = "chrome-error://chromewebdata/";

struct OXTCefErrorInfo
{
	CefString url;
	CefString error_message;
};

class OXTCefBrowserClient : public CefClient, CefLifeSpanHandler, CefRequestHandler, CefResourceRequestHandler, CefDownloadHandler, CefLoadHandler, CefContextMenuHandler, CefFrameHandler, CefKeyboardHandler
{
private:
	int m_browser_id;

	OXTCefBrowserBase *m_owner;

	// OXT-Beyond: what the page was asked and has not answered yet
	// (libbrowser_cef_result.h). There was one place for all its answers, and a
	// page that went away before it had answered left its handler waiting for good
	OXTCefPendingResults m_pending_results;
	// How many handlers wait for the html of a page, or for the page that replaces it
	int m_source_waits = 0;
	// (frame identifiers are strings since CEF 121)
	std::map<CefString, OXTCefErrorInfo> m_load_error_frames;

	// The pages given as htmltext, until their URL is requested
	OXTCefPendingSource m_pending_sources;
	
	// IM-2014-05-06: [[ Bug 12384 ]] Set of URLs for which callback messages will not be sent 
	std::set<CefString> m_ignore_urls;

	CefString m_last_request_url;

	// Whether the main frame shows Chromium's error page for a load that
	// failed: CEF 74 showed it at its own URL, and Chromium now shows it at
	// the URL that failed (see OnLoadEnd). Until the next page starts.
	bool m_shows_error_page = false;

	// Error handling - we need to keep track of url that failed to load in a
	// frame so we can send the correct url in onLoadEnd()
	void AddLoadErrorFrame(const CefString &p_id, const CefString &p_url, const CefString &p_error_msg)
	{
		m_load_error_frames[p_id].url = p_url;
		m_load_error_frames[p_id].error_message = p_error_msg;
	}

	bool RemoveLoadErrorFrame(const CefString &p_id, CefString &r_error_url, CefString &r_error_msg)
	{
		std::map<CefString, OXTCefErrorInfo>::iterator t_iter;
		t_iter = m_load_error_frames.find(p_id);

		if (t_iter == m_load_error_frames.end())
			return false;

		r_error_url = t_iter->second.url;
		r_error_msg = t_iter->second.error_message;
		m_load_error_frames.erase(t_iter);

		return true;
	}

public:
	OXTCefBrowserClient(OXTCefBrowserBase *p_owner)
	{
		m_owner = p_owner;
		m_browser_id = 0;
	}

	void SetPendingSource(const CefString &p_url, const std::string &p_html)
	{
		m_pending_sources.Set(p_url, p_html);
	}

	// The main frame's URL as CEF 74 named it: Chromium's error page by its
	// own URL while it is shown for a load that failed
	CefString MainFrameURL(CefRefPtr<CefFrame> p_frame)
	{
		if (m_shows_error_page)
			return kOXTCefErrorPageURL;
		return p_frame != nil ? p_frame->GetURL() : CefString();
	}

	// IM-2014-07-21: [[ Bug 12296 ]] Method to allow owner to notify client of its deletion
	// (What a script of the page gives can still come, until the browser is gone:
	// OnBeforeClose)
	void OnOwnerClosed(void)
	{
		m_owner = nil;
		if (m_source_waits > 0)
			OXTCefRunloopBreakWait();
	}

	// Tell browser which callback interfaces we implement
	virtual CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
	virtual CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
	virtual CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
	virtual CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
	virtual CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return this; }
	virtual CefRefPtr<CefFrameHandler> GetFrameHandler() override { return this; }
	virtual CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }

	void AddIgnoreUrl(const CefString &p_url)
	{
		m_ignore_urls.insert(p_url);
	}

	void RemoveIgnoreUrl(const CefString &p_url)
	{
		m_ignore_urls.erase(p_url);
	}

	// IM-2014-05-06: [[ Bug 12384 ]] Test if callback should be sent for URL
	bool IgnoreUrl(const CefString &p_url)
	{
		std::set<CefString>::iterator t_iter;
		t_iter = m_ignore_urls.find(p_url);

		return t_iter != m_ignore_urls.end();
	}

	// OXT-Beyond: send the page a request it answers with OXT_CEFMSG_RESULT.
	// The answer goes to p_result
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

	// Waits for the html that the page in this frame was asked for. It never comes
	// if the page is gone. (CEF keeps one that it could not ask yet with a frame that
	// is still the browser's: a page whose process ended as it started.) Whether
	// there is an answer, or the page is gone
	bool WaitForSource(CefRefPtr<OXTCefMessageResult> p_result, const CefString &p_frame_id)
	{
		m_source_waits++;

		bool t_success;
		t_success = true;
		while (t_success && m_owner != nil && !p_result->HaveResult() && !m_pending_results.IsPageGone(p_frame_id))
			t_success = OXTCefRunloopWait();

		m_source_waits--;
		return t_success;
	}

	// Waits until another page is in the main frame than the one with this identifier,
	// which is gone. The next one is there some milliseconds later, if one is coming
	bool WaitForNextPage(CefRefPtr<CefBrowser> p_browser, const CefString &p_frame_id)
	{
		m_source_waits++;

		bool t_success;
		t_success = true;
		while (t_success && m_owner != nil)
		{
			CefRefPtr<CefFrame> t_frame;
			t_frame = p_browser->GetMainFrame();
			if (t_frame != nil && t_frame->IsValid() && t_frame->GetIdentifier() != p_frame_id)
				break;
			t_frame = nil;
			t_success = p_browser->IsLoading() && OXTCefRunloopWait();
		}

		m_source_waits--;
		return t_success && m_owner != nil;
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
			if (t_result == nil)
				return true;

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

			OXTCefRunloopBreakWait();
			return true;
		}
		else if (t_message_name == OXT_CEFMSG_JS_HANDLER)
		{
			// Handle JavaScript call to LiveCode handler

			CefRefPtr<CefListValue> t_args;
			t_args = p_message->GetArgumentList();

			char *t_handler;
			t_handler = nil;

			char **t_arg_strings;
			t_arg_strings = nil;

			bool t_success;
			t_success = true;
			
			// IM-2014-07-21: [[ Bug 12296 ]] Don't proceed with callback if browser has been closed
			if (t_success)
				t_success = nil != m_owner;
			
			if (t_success)
				t_success = OXTCefStringToUtf8String(t_args->GetString(0), t_handler);

			uint32_t t_arg_count;
			t_arg_count = 0;

			// Convert message args to strings and pass to handler parameters
			if (t_success)
			{
				t_arg_count = (uint32_t)t_args->GetSize() - 1;
				t_success = OXTMemoryNewArray(t_arg_count, t_arg_strings);
			}

			for (uint32_t i = 0; t_success && i < t_arg_count; i++)
				t_success = OXTCefStringToUtf8String(t_args->GetString(i + 1), t_arg_strings[i]);

			bool t_cancel;
			if (t_success)
				CB_Custom(m_owner->GetInst(), t_handler, t_arg_strings, t_arg_count, &t_cancel);

			if (t_handler)
				OXTCStringFree(t_handler);

			if (t_arg_strings != nil)
			{
				for (uint32_t i = 0; i < t_arg_count; i++)
					if (t_arg_strings[i] != nil)
						OXTCStringFree(t_arg_strings[i]);
				OXTMemoryDeleteArray(t_arg_strings);
			}

			return true;
		}
#if defined(__linux__)
		else if (t_message_name == OXT_CEFMSG_TAKE_FOCUS)
		{
			// The page was clicked (libbrowser_cef_take_focus_lnx.h)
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
			if (m_owner != nil)
				m_owner->OnCefBrowserCreated(p_browser);
		}

		OXTCefIncrementInstanceCount();
	}

	virtual bool DoClose(CefRefPtr<CefBrowser> p_browser) override
	{
		// We handle browser closing here to stop CEF sending WM_CLOSE to the stack window
		if (p_browser->GetIdentifier() == m_browser_id)
		{
			// Close the browser window
			OXTCefPlatformCloseBrowserWindow(p_browser);

			// return true to prevent default handling
			return true;
		}

		return CefLifeSpanHandler::DoClose(p_browser);
	}

	virtual void OnBeforeClose(CefRefPtr<CefBrowser> p_browser) override
	{
		if (m_owner != nil)
			m_owner->OnCefBrowserClosed(p_browser);

		// OXT-Beyond: what the page was asked and has not answered stays without an answer
		if (p_browser->GetIdentifier() == m_browser_id && m_pending_results.EndAll())
			OXTCefRunloopBreakWait();
		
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
		
		return !m_owner->GetNewWindow();
	}

	// CefRequestHandler interface

	// Called on UI thread
	virtual bool OnBeforeBrowse(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefRequest> p_request, bool p_user_gesture, bool p_is_redirect) override
	{
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return true;
		
		bool t_cancel;
		t_cancel = false;

		CefString t_url;
		t_url = p_request->GetURL();

		if (IgnoreUrl(t_url))
			return false;

		// OXT-Beyond: [[ CEF 156 ]] CEF 74's LoadString showed the htmltext
		// without asking: no browserBeforeNavigate for it, as before
		if (p_frame->IsMain() && !p_is_redirect && m_pending_sources.Has(t_url))
			return false;

		char *t_url_str;
		t_url_str = OXTCefCopyText(t_url);

		if (p_frame->IsMain())
		{
			CB_NavigateRequest(m_owner->GetInst(), t_url_str, &t_cancel);
		}
		else
		{
			CB_NavigateFrameRequest(m_owner->GetInst(), t_url_str, &t_cancel);
		}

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

	// CefResourceRequestHandler: the page given as htmltext, for the request
	// of its URL (OXTCefBrowserBase::SetSource)
	virtual CefRefPtr<CefResourceHandler> GetResourceHandler(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefRequest> p_request) override
	{
		if (p_frame == nullptr || !p_frame->IsMain())
			return nullptr;
		std::string t_html;
		if (!m_pending_sources.Take(p_request->GetURL(), t_html))
			return nullptr;
		return OXTCefCreateSourceResourceHandler(t_html);
	}

	virtual cef_return_value_t OnBeforeResourceLoad(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefRequest> p_request, CefRefPtr<CefCallback>) override
	{
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return RV_CANCEL;
		
		CefString t_url;
		t_url = p_request->GetURL();

		if (IgnoreUrl(t_url))
			return RV_CONTINUE;

		m_last_request_url = t_url;
		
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

	// IM-2014-04-28: [[ CefBrowser ]] Use platform-specific method to get credentials when requested
	// (CEF 156 passes the origin URL in place of the frame, which this never used)
	virtual bool GetAuthCredentials( CefRefPtr<CefBrowser> p_browser, const CefString &p_origin_url, bool p_is_proxy, const CefString &p_host, int p_port, const CefString &p_realm, const CefString &p_method, CefRefPtr<CefAuthCallback> p_callback) override
	{
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return true;
		
		bool t_success;
		t_success = true;
		
		CefString t_user, t_pass;
		OXTCefAuthScheme t_auth;
		
		if (t_success)
			t_success = OXTCefAuthSchemeFromCefString(p_method, t_auth);
		
		if (t_success)
			t_success = m_owner->PlatformGetAuthCredentials(p_is_proxy, m_last_request_url, p_realm, t_auth, t_user, t_pass);
		
		if (t_success)
			t_success = !t_user.empty() && !t_pass.empty();
		
		if (t_success)
			p_callback->Continue(t_user, t_pass);
		
		return t_success;
	}

	// CefDownloadHandler interface
	// Methods called on UI thread

	// (CEF 156 returns whether the callback is used: false cancels the
	// download, as leaving the callback did with CEF 74, in a browser of
	// Alloy style, which these are: PlatformConfigureWindow)
	virtual bool OnBeforeDownload(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefDownloadItem> p_item, const CefString & p_suggested_name, CefRefPtr<CefBeforeDownloadCallback> p_callback) override
	{
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return false;
		
		bool t_cancel;
		t_cancel = false;

		CefString t_url;
		t_url = p_item->GetURL();

		char *t_url_str;
		t_url_str = OXTCefCopyText(t_url);

		CB_DownloadRequest(m_owner->GetInst(), t_url_str, &t_cancel);

		if (t_url_str != nil)
			OXTCStringFree(t_url_str);

		CefString t_download_path;

		if (t_cancel)
			return false;

		p_callback->Continue(t_download_path, false);
		return true;
	}

	// CefLoadHandler interface
	// Methods called on UI thread or render process main thread

	virtual void OnLoadingStateChange(CefRefPtr<CefBrowser> p_browser, bool p_is_loading, bool p_can_go_back, bool p_can_go_forward) override
	{
		// (no page replaces the one that is gone)
		if (!p_is_loading && m_source_waits > 0)
			OXTCefRunloopBreakWait();
	}

	virtual void OnLoadStart(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, cef_transition_type_t p_transition_type) override
	{
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return;
		
		CefString t_url;
		t_url = p_frame->GetURL();

		// the next page leaves the error page
		if (p_frame->IsMain())
			m_shows_error_page = false;

		if (IgnoreUrl(t_url))
			return;

		char *t_url_str;
		t_url_str = OXTCefCopyText(t_url);

		if (p_frame->IsMain())
			CB_NavigateComplete(m_owner->GetInst(), t_url_str);
		else
			CB_NavigateFrameComplete(m_owner->GetInst(), t_url_str);

		if (t_url_str != nil)
			OXTCStringFree(t_url_str);
	}

	virtual void OnLoadEnd(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, int p_http_status_code) override
	{
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return;
		
		CefString t_url, t_error;

		bool t_is_error;
		t_is_error = RemoveLoadErrorFrame(p_frame->GetIdentifier(), t_url, t_error);

		/* TODO - Load error handling */
		// For now we don't send a browser load error message - instead make sure documentComplete is sent with the correct url
		if (!t_is_error)
			t_url = p_frame->GetURL();

		if (IgnoreUrl(t_url))
			return CefLoadHandler::OnLoadEnd(p_browser, p_frame, p_http_status_code);

		char *t_url_str;
		t_url_str = OXTCefCopyText(t_url);

		if (t_is_error)
		{
			char *t_err_str;
			t_err_str = OXTCefCopyText(t_error);
			
			if (p_frame->IsMain())
				CB_DocumentFailed(m_owner->GetInst(), t_url_str, t_err_str);
			else
				CB_DocumentFrameFailed(m_owner->GetInst(), t_url_str, t_err_str);
			
			if (t_err_str != nil)
				OXTCStringFree(t_err_str);

			// OXT-Beyond: [[ CEF 156 ]] CEF 74 then loaded Chromium's error
			// page at its own URL, which sent browserDocumentComplete for it
			// and was the url until the next page. Chromium now shows the
			// error page at the URL that failed, with no load of its own: the
			// message and the url are as they were.
			if (p_frame->IsMain() && m_owner != nil)
			{
				m_shows_error_page = true;
				CB_DocumentComplete(m_owner->GetInst(), kOXTCefErrorPageURL);
			}
		}
		else
		{
			if (p_frame->IsMain())
				m_shows_error_page = false;
			if (p_frame->IsMain())
				CB_DocumentComplete(m_owner->GetInst(), t_url_str);
			else
				CB_DocumentFrameComplete(m_owner->GetInst(), t_url_str);
		}
		
		if (t_url_str != nil)
			OXTCStringFree(t_url_str);
	}

	virtual void OnLoadError(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefLoadHandler::ErrorCode p_error_code, const CefString &p_error_text, const CefString &p_failed_url) override
	{
		if (IgnoreUrl(p_failed_url))
			return;

		AddLoadErrorFrame(p_frame->GetIdentifier(), p_failed_url, p_error_text);
	}

	// ContextMenuHandler interface
	// Methods called on UI thread

	virtual void OnBeforeContextMenu(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefContextMenuParams> p_params, CefRefPtr<CefMenuModel> p_model) override
	{
		// (something may be pasted without a key)
		if (p_params->IsEditable())
			OXTCefCheckSpelling(p_browser);
		
		// IM-2014-07-21: [[ Bug 12296 ]] If browser has been closed then exit
		if (nil == m_owner)
			return;
		
		// clearing the menu model prevents the context menu from opening
		if (!m_owner->GetContextMenu())
			p_model->Clear();
	}

	// CefFrameHandler interface
	// Methods called on UI thread

	// OXT-Beyond: the page crashed, or its process was ended. OnFrameDetached
	// has said so already, unless the process ended before the page's frame was
	// attached to it. (CefRequestHandler)
	virtual void OnRenderProcessTerminated(CefRefPtr<CefBrowser> p_browser, TerminationStatus p_status, int p_error_code, const CefString &p_error_string) override
	{
		CefRefPtr<CefFrame> t_frame;
		t_frame = p_browser->GetMainFrame();
		if ((t_frame != nil && m_pending_results.EndPage(t_frame->GetIdentifier())) || m_source_waits > 0)
			OXTCefRunloopBreakWait();
	}

	virtual void OnFrameAttached(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, bool p_reattached) override
	{
		if (p_frame->IsMain())
			m_pending_results.StartPage(p_frame->GetIdentifier());
	}

	// The page in this frame is gone (replaced by another, crashed or closed):
	// what it has not answered yet it never will
	virtual void OnFrameDetached(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame) override
	{
		if (p_frame->IsMain() && (m_pending_results.EndPage(p_frame->GetIdentifier()) || m_source_waits > 0))
			OXTCefRunloopBreakWait();
	}

	virtual void OnFrameDestroyed(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame) override
	{
		if (p_frame->IsMain() && m_pending_results.EndFrame(p_frame->GetIdentifier()))
			OXTCefRunloopBreakWait();
	}

	virtual void OnMainFrameChanged(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_old_frame, CefRefPtr<CefFrame> p_new_frame) override
	{
		if (m_source_waits > 0)
			OXTCefRunloopBreakWait();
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

bool OXTCefBrowserBase::Initialize()
{
	// create client and browser
	m_client = new (nothrow) OXTCefBrowserClient(this);
	if (m_client == nil)
		return false;

	CefWindowInfo t_window_info;
	CefBrowserSettings t_settings;

	// IM-2014-05-06: [[ Bug 12384 ]] Browser must be created with non-empty URL or setting
	// htmltext will not work
	CefString t_url("dummy:");

	// IM-2014-05-06: [[ Bug 12384 ]] Prevent callback messages for dummy URL
	m_client->AddIgnoreUrl(t_url);
	PlatformConfigureWindow(t_window_info);
	// Alloy style, as every CEF 74 browser was: Chrome style (CEF 156's
	// default) brings Chrome's own download, permission and popup handling
	t_window_info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
	CefBrowserHost::CreateBrowserSync(t_window_info, m_client.get(), t_url, t_settings, nullptr, nullptr);

	return m_browser != nil;
}


OXTCefBrowserBase::OXTCefBrowserBase()
{
	OXTCefIncrementInstanceCount();

	m_browser = nil;
	m_client = nil;
	m_instance_id = 0;

	m_send_advanced_messages = false;
	m_show_context_menu = false;
	m_allow_new_window = false;
}

OXTCefBrowserBase::~OXTCefBrowserBase(void)
{
	OXTCefBrowserBase::Close();
	
	m_browser = nil;
	m_client = nil;

	OXTCefDecrementInstanceCount();
}

// OXT-Beyond: a handler that runs while another one waits for the page can close
// the browser. That one goes on then, and the object is deleted after it
void OXTCefBrowserBase::Close(void)
{
	if (m_is_closed)
		return;
	m_is_closed = true;

	if (m_browser != nil)
		m_browser->GetHost()->CloseBrowser(false);

	// IM-2014-07-21: [[ Bug 12296 ]] Notify client of browser being closed
	if (m_client)
		m_client->OnOwnerClosed();
}

////////////////////////////////////////////////////////////////////////////////

CWebBrowserBase *OXTCefBrowserInstantiate(int p_window_id)
{
	// IM-2014-03-18: [[ revBrowserCEF ]] Make sure cef library is loaded before trying to create browser
	if (!OXTCefBrowserInitialise())
		return nil;

	OXTCefBrowserBase *t_browser;
	if (!OXTCefPlatformCreateBrowser(p_window_id, t_browser))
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
		m_browser = p_browser;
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
	if (m_user_agent.empty())
		return false;

	r_user_agent = m_user_agent;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

// send the process message and wait for the result
bool OXTCefBrowserBase::GetMessageResult(CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message, CefRefPtr<OXTCefMessageResult> &r_result)
{
	if (p_message == nil || m_is_closed)
		return false;

	CefRefPtr<CefFrame> t_frame;
	t_frame = m_browser->GetMainFrame();
	if (t_frame == nil || !t_frame->IsValid())
		return false;

	CefRefPtr<OXTCefMessageResult> t_result;
	t_result = new (nothrow) OXTCefMessageResult();
	if (t_result == nil)
		return false;

	m_client->SendRequest(t_frame, p_target, p_message, t_result);

	while (!t_result->HaveResult() && OXTCefRunloopWait())
		;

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

bool OXTCefBrowserBase::GetVisible(void)
{
	// (a browser without a window is not seen)
	bool t_visible;
	t_visible = false;
	PlatformGetVisible(t_visible);

	return t_visible;
}

void OXTCefBrowserBase::SetVisible(bool p_visible)
{
	PlatformSetVisible(p_visible);
}

//////////

char *OXTCefBrowserBase::GetBrowser(void)
{
	return OXTCefCopyText("Chromium");
}

void OXTCefBrowserBase::SetBrowser(const char *p_type)
{
}

//////////

/* TODO - implement advanced event messages */
bool OXTCefBrowserBase::GetMessages(void)
{
	return m_send_advanced_messages;
}

void OXTCefBrowserBase::SetMessages(bool p_value)
{
	m_send_advanced_messages = p_value;
}

//////////

char *OXTCefBrowserBase::GetSelectedText(void)
{
	bool t_success;

	// Need to call out to the browser subprocess
	CefRefPtr<CefProcessMessage> t_message;
	t_message = CefProcessMessage::Create(OXT_CEFMSG_GET_SELECTED_TEXT);

	CefString t_return_value;
	t_success = GetMessageResultString(PID_RENDERER, t_message, t_return_value);

	return t_success ? OXTCefCopyText(t_return_value) : nil;
}

void OXTCefBrowserBase::SetSelectedText(const char *p_text)
{
	/* TODO - IMPLEMENT */
}

bool OXTCefBrowserBase::GetOffline(void)
{
	/* TODO - IMPLEMENT */
	return false;
}

void OXTCefBrowserBase::SetOffline(bool p_value)
{
	/* TODO - IMPLEMENT */
}

bool OXTCefBrowserBase::GetContextMenu(void)
{
	return m_show_context_menu;
}

void OXTCefBrowserBase::SetContextMenu(bool p_menu)
{
	m_show_context_menu = p_menu;
}

bool OXTCefBrowserBase::GetNewWindow(void)
{
	return m_allow_new_window;
}

void OXTCefBrowserBase::SetNewWindow(bool p_new_window)
{
	m_allow_new_window = p_new_window;
}

// OXT-Beyond: gives the html of a page to the one that asked for it, or nothing
// when CEF lets go of it: the page is gone
class OXTStringVisitor : public CefStringVisitor
{
private:
	CefRefPtr<OXTCefMessageResult> m_result;

public:
	OXTStringVisitor(CefRefPtr<OXTCefMessageResult> p_result)
		: m_result(p_result)
	{
	}

	~OXTStringVisitor() override
	{
		if (m_result->SetResult(false, CefString()))
			OXTCefRunloopBreakWait();
	}

	void Visit(const CefString &p_string) override
	{
		if (m_result->SetResult(true, p_string))
			OXTCefRunloopBreakWait();
	}

	IMPLEMENT_REFCOUNTING(OXTStringVisitor);
};

char *OXTCefBrowserBase::GetSource(void)
{
	// (the page that answers, which can be one that replaces the first)
	CefString t_gone_id;
	while (!m_is_closed && m_client->WaitForNextPage(m_browser, t_gone_id))
	{
		CefRefPtr<CefFrame> t_frame;
		t_frame = m_browser->GetMainFrame();
		if (t_frame == nil)
			continue;
		t_gone_id = t_frame->GetIdentifier();

		CefRefPtr<OXTCefMessageResult> t_result;
		t_result = new (nothrow) OXTCefMessageResult();
		if (t_result == nil)
			return nil;

		CefRefPtr<CefStringVisitor> t_visitor;
		t_visitor = new (nothrow) OXTStringVisitor(t_result);
		if (t_visitor == nil)
			return nil;

		t_frame->GetSource(t_visitor);

		// CEF alone holds them now, and lets go of them when the page is gone
		t_visitor = nil;
		t_frame = nil;

		if (!m_client->WaitForSource(t_result, t_gone_id))
			return nil;

		CefString t_source;
		if (t_result->GetResult(t_source))
			return OXTCefCopyText(t_source);
	}

	return nil;
}

void OXTCefBrowserBase::SetSource(const char *p_source)
{
	// IM-2014-06-25: [[ Bug 12701 ]] CEF will crash if given an empty source string,
	// so replace here with the source of an empty page :)
	if (p_source == nil || OXTCStringLength(p_source) == 0)
		p_source = "<html><head></head><body></body></html>";
	
	// (where it is not right UTF-8 the page shows what is)
	CefString t_source;
	OXTCefStringFromUtf8String(p_source, t_source);

	// The page's URL, as CEF 74's LoadString gave it (the url property
	// reports it)
	CefString t_url;
	t_url = "http://revbrowser_dummy_url";

	// CEF 74's LoadString: the page from its URL, the request for that URL
	// answered with the html (libbrowser_cef_source.h)
	m_client->SetPendingSource(t_url, t_source.ToString());
	m_browser->GetMainFrame()->LoadURL(t_url);
}

bool OXTCefBrowserBase::GetScale(void)
{
	/* TODO - IMPLEMENT */
	return false;
}

void OXTCefBrowserBase::SetScale(bool p_scale)
{
	/* TODO - IMPLEMENT */
}

bool OXTCefBrowserBase::GetBorder(void)
{
	/* TODO - IMPLEMENT */
	return false;
}

void OXTCefBrowserBase::SetBorder(bool p_border)
{
	/* TODO - IMPLEMENT */
}

// IM-2014-08-25: [[ Bug 13272 ]] Implement CEF browser scrollbar property.
bool OXTCefBrowserBase::GetOverflowHidden()
{
	// property available through JavaScript
	bool t_success;
	
	CefString t_value;
	
	t_success = EvalJavaScript("document.body.style.overflow", t_value);
	
	// assume scrollbars are visible if property fetch fails
	if (!t_success)
		return true;
	
	return t_value == L"hidden";
}

// IM-2014-08-25: [[ Bug 13272 ]] Implement CEF browser scrollbar property.
void OXTCefBrowserBase::SetOverflowHidden(bool p_hidden)
{
	// property available through JavaScript
	
	bool t_success;
	
	char *t_overflow_script;
	t_overflow_script = nil;
	
	t_success = OXTCStringFormat(t_overflow_script, "document.body.style.overflow = \"%s\"", p_hidden ? "hidden" : "");
	
	CefString t_return_value;
	
	// (there is nothing to set where there is no page)
	if (t_success)
		EvalJavaScript(t_overflow_script, t_return_value);
	
	OXTCStringFree(t_overflow_script);
}

bool OXTCefBrowserBase::GetScrollbars(void)
{
	// IM-2014-08-25: [[ Bug 13272 ]] Show / hide scrollbars by setting the overflow style to empty / "hidden".
	return !GetOverflowHidden();
}

void OXTCefBrowserBase::SetScrollbars(bool p_scrollbars)
{
	// IM-2014-08-25: [[ Bug 13272 ]] Show / hide scrollbars by setting the overflow style to empty / "hidden".
	SetOverflowHidden(!p_scrollbars);
}

void OXTCefBrowserBase::GetRect(int& r_left, int& r_top, int& r_right, int& r_bottom)
{
	// (a browser without a window has no place)
	r_left = r_top = r_right = r_bottom = 0;
	PlatformGetRect(r_left, r_top, r_right, r_bottom);
}

void OXTCefBrowserBase::SetRect(int p_left, int p_top, int p_right, int p_bottom)
{
	PlatformSetRect(p_left, p_top, p_right, p_bottom);
}

int OXTCefBrowserBase::GetInst(void)
{
	return m_instance_id;
}

void OXTCefBrowserBase::SetInst(int p_id)
{
	m_instance_id = p_id;
}

int OXTCefBrowserBase::GetVScroll(void)
{
	// property available through JavaScript

	int t_int_value;
	t_int_value = 0;

	// (0 where there is no page)
	EvalJavaScript("document.body.scrollTop", t_int_value);

	return t_int_value;
}

void OXTCefBrowserBase::SetVScroll(int p_vscroll_pixels)
{
	// property available through JavaScript

	bool t_success;

	char *t_scroll_script;
	t_scroll_script = nil;

	t_success = OXTCStringFormat(t_scroll_script, "window.scroll(%d,%d)", GetHScroll(), p_vscroll_pixels);

	CefString t_return_value;

	// (What the page says back is nothing)
	if (t_success)
		EvalJavaScript(t_scroll_script, t_return_value);

	OXTCStringFree(t_scroll_script);
}

int OXTCefBrowserBase::GetHScroll(void)
{
	// property available through JavaScript

	int t_int_value;
	t_int_value = 0;

	// (0 where there is no page)
	EvalJavaScript("document.body.scrollLeft", t_int_value);

	return t_int_value;
}

void OXTCefBrowserBase::SetHScroll(int p_hscroll_pixels)
{
	// property available through JavaScript

	bool t_success;

	char *t_scroll_script;
	t_scroll_script = nil;

	t_success = OXTCStringFormat(t_scroll_script, "window.scroll(%d,%d)", p_hscroll_pixels, GetVScroll());

	CefString t_return_value;

	// (What the page says back is nothing)
	if (t_success)
		EvalJavaScript(t_scroll_script, t_return_value);

	OXTCStringFree(t_scroll_script);
}

uintptr_t OXTCefBrowserBase::GetWindowId(void)
{
	uintptr_t t_id;
	t_id = 0;

	PlatformGetWindowID(t_id);

	return t_id;
}

void OXTCefBrowserBase::SetWindowId(uintptr_t p_new_id)
{
	/* TODO - IMPLEMENT */
}

char *OXTCefBrowserBase::GetUserAgent(void)
{
	return OXTCefCopyText(m_user_agent);
}

void OXTCefBrowserBase::SetUserAgent(const char *p_user_agent)
{
	OXTCefStringFromUtf8String(p_user_agent, m_user_agent);
}

bool OXTCefBrowserBase::GetBusy(void)
{
	return m_browser->IsLoading();
}

char *OXTCefBrowserBase::GetURL(void)
{
	return OXTCefCopyText(m_client->MainFrameURL(m_browser->GetMainFrame()));
}

char *OXTCefBrowserBase::GetTitle(void)
{
	// Need to call out to the browser subprocess

	bool t_success;

	CefRefPtr<CefProcessMessage> t_message;
	t_message = CefProcessMessage::Create(OXT_CEFMSG_GET_TITLE);

	CefString t_return_value;
	t_success = GetMessageResultString(PID_RENDERER, t_message, t_return_value);

	return t_success ? OXTCefCopyText(t_return_value) : nil;
}

bool OXTCefBrowserBase::GetImage(void*& r_data, int& r_length)
{
	/* TODO - IMPLEMENT */
	return false;
}

int OXTCefBrowserBase::GetFormattedHeight(void)
{
	// property available through JavaScript

	int t_int_value;
	t_int_value = 0;

	// (0 where there is no page)
	EvalJavaScript("document.body.scrollHeight", t_int_value);

	return t_int_value;
}

int OXTCefBrowserBase::GetFormattedWidth(void)
{
	// property available through JavaScript

	int t_int_value;
	t_int_value = 0;

	// (0 where there is no page)
	EvalJavaScript("document.body.scrollWidth", t_int_value);

	return t_int_value;
}

void OXTCefBrowserBase::GetFormattedRect(int& r_left, int& r_top, int& r_right, int& r_bottom)
{
	int t_browser_left, t_browser_top, t_browser_right, t_browser_bottom;
	GetRect(t_browser_left, t_browser_top, t_browser_right, t_browser_bottom);

	r_left = t_browser_left - GetHScroll();
	r_top = t_browser_top - GetVScroll();
	r_right = r_left + GetFormattedWidth();
	r_bottom = r_top + GetFormattedHeight();
}

////////////////////////////////////////////////////////////////////////////////

// Browser Actions

char *OXTCefBrowserBase::ExecuteScript(const char *p_javascript_string)
{
	bool t_success;

	CefString t_script;
	t_success = OXTCefStringFromUtf8String(p_javascript_string, t_script);

	CefString t_return_value;
	if (t_success)
		t_success = EvalJavaScript(t_script, t_return_value);

	return t_success ? OXTCefCopyText(t_return_value) : nil;
}

char *OXTCefBrowserBase::CallScript(const char *p_function_name, char **p_arguments, unsigned int p_argument_count)
{
	bool t_success;

	CefString t_function_name;
	t_success = OXTCefStringFromUtf8String(p_function_name, t_function_name);

	CefRefPtr<CefListValue> t_args_list;
	if (t_success)
	{
		t_args_list = CefListValue::Create();
		t_success = t_args_list != nil;
	}

	for (uint32_t i = 0; t_success && i < p_argument_count; i++)
	{
		CefString t_arg_string;
		t_success = OXTCefStringFromUtf8String(p_arguments[i], t_arg_string);
		if (t_success)
			t_success = t_args_list->SetString(i, t_arg_string);
	}

	CefRefPtr<CefProcessMessage> t_message;
	if (t_success)
	{
		t_message = CefProcessMessage::Create(OXT_CEFMSG_CALL_SCRIPT);
		t_success = t_message != nil;
	}

	CefRefPtr<CefListValue> t_args;
	if (t_success)
	{
		t_args = t_message->GetArgumentList();
		t_success = t_args->SetString(0, t_function_name) &&
			t_args->SetList(1, t_args_list);
	}

	CefString t_return_value;
	if (t_success)
		t_success = GetMessageResultString(PID_RENDERER, t_message, t_return_value);

	return t_success ? OXTCefCopyText(t_return_value) : nil;
}

bool OXTCefBrowserBase::FindString(const char *p_string, bool p_search_up)
{
	CefString t_searchstring;
	OXTCefStringFromUtf8String(p_string, t_searchstring);

	bool t_forward;
	t_forward = !p_search_up;

	bool t_match_case;
	t_match_case = false;

	bool t_find_next;
	t_find_next = false;

	bool t_found;
	/* TODO - get result of search */
	t_found = true;

	m_browser->GetHost()->Find(t_searchstring, t_forward, t_match_case, t_find_next);

	return t_found;
}

void OXTCefBrowserBase::GoURL(const char *p_url, const char *p_target_frame)
{
	CefRefPtr<CefBrowser> t_browser = GetCefBrowser();
	if (t_browser == nil)
		return;

	CefRefPtr<CefFrame> t_frame;
	if (p_target_frame == nil)
		t_frame = t_browser->GetMainFrame();
	else
	{
		CefString t_frame_name;
		if (OXTCefStringFromUtf8String(p_target_frame, t_frame_name))
			t_frame = t_browser->GetFrameByName(t_frame_name);
	}

	if (t_frame == nil)
		return;

	CefString t_url;
	if (OXTCefStringFromUtf8String(p_url, t_url))
		t_frame->LoadURL(t_url);
}

void OXTCefBrowserBase::GoBack(void)
{
	m_browser->GoBack();
}

void OXTCefBrowserBase::GoForward(void)
{
	m_browser->GoForward();
}

void OXTCefBrowserBase::Focus(void)
{
	/* TODO - IMPLEMENT */
}

void OXTCefBrowserBase::Unfocus(void)
{
	/* TODO - IMPLEMENT */
}

void OXTCefBrowserBase::Refresh(void)
{
	m_browser->Reload();
}

void OXTCefBrowserBase::Stop(void)
{
	m_browser->StopLoad();
}

void OXTCefBrowserBase::Print(void)
{
	m_browser->GetHost()->Print();
}

void OXTCefBrowserBase::Redraw(void)
{
	/* TODO - IMPLEMENT */
}

void OXTCefBrowserBase::MakeTextBigger(void)
{
	/* TODO - IMPLEMENT */
}

void OXTCefBrowserBase::MakeTextSmaller(void)
{
	/* TODO - IMPLEMENT */
}

void OXTCefBrowserBase::SetJavaScriptHandlerEnabled(const char *p_handler, bool p_enabled)
{
	CefString t_handler;
	OXTCefStringFromUtf8String(p_handler, t_handler);

	CefRefPtr<CefProcessMessage> t_message;
	t_message = CefProcessMessage::Create(OXT_CEFMSG_ENABLE_JS_HANDLER);
	if (t_message == nil)
		return;

	CefRefPtr<CefListValue> t_args;
	t_args = t_message->GetArgumentList();

	t_args->SetString(0, t_handler);
	t_args->SetBool(1, p_enabled);

	OXTCefSendProcessMessage(m_browser, PID_RENDERER, t_message);
}

void OXTCefBrowserBase::AddJavaScriptHandler(const char *p_handler)
{
	SetJavaScriptHandlerEnabled(p_handler, true);
}

void OXTCefBrowserBase::RemoveJavaScriptHandler(const char *p_handler)
{
	SetJavaScriptHandlerEnabled(p_handler, false);
}
