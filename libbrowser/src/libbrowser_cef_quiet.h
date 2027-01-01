/* Copyright (C) 2026 OXT-Beyond contributors.

 This file is part of OXT-Beyond.

 OXT-Beyond is free software; you can redistribute it and/or modify it under
 the terms of the GNU General Public License v3 as published by the Free
 Software Foundation.

 OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
 WARRANTY; without even the implied warranty of MERCHANTABILITY or
 FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 for more details.

 You should have received a copy of the GNU General Public License
 along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

// OXT-Beyond: [[ CEF 156 ]] The browser widget (libbrowser_cef.cpp) and
// revBrowser (revbrowser/src/cefbrowser.cpp) ask only for what a page or a
// script asks for.
//
// CEF 74, LiveCode's, was the part of Chromium that shows pages. It asked
// nobody for anything by itself, but for a spelling dictionary when someone
// wrote into a page. CEF 156 runs all of Chrome around the pages, and that
// calls Google's servers on its own account, for a page on the user's own
// computer too. As a program made its first browser it asked
//
//   clients2.google.com        for the time,
//   redirector.gvt1.com        for the spelling dictionary,
//   www.google.com             whether it may offer an AI search,
//   update.googleapis.com      for a list of AI models, and a minute later for
//                              new versions of about twenty of its components,
//   safebrowsing.googleapis.com  for its lists, a minute later too,
//
// and as its pages were used
//
//   content-autofill.googleapis.com       about every form in them,
//   passwordsleakcheck-pa.googleapis.com  about a password someone signed in
//                                         with,
//   connectivitycheck.gstatic.com         when a certificate was wrong.
//
// Nothing that lasted came of it: the components went into the browser's
// temporary folder, which goes as the program quits, and the questions about
// forms and passwords carried the key of no one ("dummytoken").
//
// So all of it is turned off, with what Chromium has for each: a switch, a
// feature or a preference. tools/ci/browser_calls_check.py holds the browsers
// to it; a new Chromium can bring new calls (thirdparty/libcef/UPDATE.md).

#ifndef __LIBBROWSER_CEF_QUIET_H__
#define __LIBBROWSER_CEF_QUIET_H__

#include <include/cef_browser.h>
#include <include/cef_command_line.h>
#include <include/cef_file_util.h>
#include <include/cef_request_context.h>
#include <include/cef_values.h>

#include <stdio.h>

#include <string>

// For CefApp::OnBeforeCommandLineProcessing
inline void OXTCefAppendQuietSwitches(CefRefPtr<CefCommandLine> p_command_line)
{
	// The components, and the list of AI models. Chromium asks for that one
	// with the updates off too, but not when it is given a list, and none is
	// given here.
	static const char *const kSwitches[] =
	{
		"disable-component-update",
		"optimization-guide-manifest-override",
	};
	for (const char *t_switch : kSwitches)
		if (!p_command_line->HasSwitch(t_switch))
			p_command_line->AppendSwitch(t_switch);
	
	// The time, the AI search and the forms. What is turned off already (CEF
	// has features of its own to turn off) stays so.
	static const char kDisableFeatures[] = "disable-features";
	static const char kFeatures[] = "NetworkTimeServiceQuerying,AimServerRequestOnStartupEnabled,AutofillServerCommunication";
	std::string t_features = p_command_line->GetSwitchValue(kDisableFeatures).ToString();
	if (!t_features.empty())
		t_features += ',';
	p_command_line->AppendSwitchWithValue(kDisableFeatures, t_features + kFeatures);
}

// The preferences Chromium starts with, written into the empty folder that it
// is given (root_cache_path, or cache_path where that is alone) before
// CefInitialize: it reads them as it makes its profile, and asks for the
// spelling dictionary in the same go, so that later is too late.
inline bool OXTCefWriteQuietPreferences(const CefString &p_folder)
{
	static const char kPreferences[] =
		"{"
		// what may be wrong with a connection
		"\"alternate_error_pages\":{\"enabled\":false},"
		// the spelling dictionary, until OXTCefCheckSpelling
		"\"browser\":{\"enable_spellchecking\":false},"
		// passwords
		"\"profile\":{\"password_manager_leak_detection\":false},"
		// the lists of Safe Browsing
		"\"safebrowsing\":{\"enabled\":false}"
		"}";
	
#if defined(_WIN32)
	static const char kSeparator[] = "\\";
#else
	static const char kSeparator[] = "/";
#endif
	
	// ("Default" is the profile of every browser that names no other)
	std::string t_profile = p_folder.ToString() + kSeparator + "Default";
	if (!CefCreateDirectory(t_profile))
		return false;
	
	// (CEF's own streams are of no use yet: before CefInitialize there is no
	// object of CEF's to be had)
	CefString t_path(t_profile + kSeparator + "Preferences");
#if defined(_WIN32)
	FILE *t_file = _wfopen(t_path.ToWString().c_str(), L"wb");
#else
	FILE *t_file = fopen(t_path.ToString().c_str(), "wb");
#endif
	if (t_file == nullptr)
		return false;
	bool t_written = fwrite(kPreferences, sizeof(kPreferences) - 1, 1, t_file) == 1;
	return fclose(t_file) == 0 && t_written;
}

// Someone writes into a page: the red marks under misspelled words come from
// now on, as they did with CEF 74, which asked for its dictionary then too.
// For CEF's handlers, which are all called on one thread.
inline void OXTCefCheckSpelling(CefRefPtr<CefBrowser> p_browser)
{
	static bool s_checks_spelling = false;
	if (s_checks_spelling)
		return;
	s_checks_spelling = true;
	
	CefRefPtr<CefValue> t_true = CefValue::Create();
	t_true->SetBool(true);
	CefString t_error;
	// (there are no red marks where it can't be set)
	CefRequestContext::GetGlobalContext()->SetPreference("browser.enable_spellchecking", t_true, t_error);
	
	// The preference alone changes nothing: Chromium makes what checks the
	// spelling with its profile, or when someone needs it. This does. (A space
	// is no word, so none is added.)
	p_browser->GetHost()->AddWordToDictionary(" ");
}

#endif
