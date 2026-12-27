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

// Another program on Windows, for the checks of the clipboard, of drag and drop
// (windows_exchange_check.py), of the keys and the mouse (input_check.py) and of the
// windows (window_check.py): what an engine gives to it, and what it takes from it.
//
//   windows_peer offer FORM=FILE[:HOW]...
//       copies these forms, until its input ends. Each is made when somebody asks
//       for it, as most programs do ("now": at once).
//   windows_peer offer-object FORM=FILE[:HOW]...
//       the same with an object (OleSetClipboard), as programs do that can also be
//       dragged from
//   windows_peer read FORM FILE
//       reads one form into FILE ("FORMATS": the names of the forms)
//   windows_peer read-object FORM FILE
//       the same through the object (OleGetClipboard), asking for just what is in
//       its list
//   windows_peer hold MILLISECONDS [FORM FILE]
//       keeps the clipboard open for so long, and reads one form at the end
//   windows_peer drag WINDOW X,Y ACTIONS FORM=FILE[:HOW]...
//       drags these forms to a place in the window with that title and drops them
//       there; ACTIONS are what it allows ("copy,move,link")
//   windows_peer over WINDOW X,Y ACTIONS FORM=FILE[:HOW]...
//       drags them over that place, and away again
//   windows_peer target X,Y,WIDTH,HEIGHT ACTION FORM FILE
//       opens a window that takes this form from what is dropped on it, and says
//       that it did ACTION with it (copy, move, link, none)
//   windows_peer mouse WINDOW X,Y[:down|:up]...
//       moves the mouse there; places are in the window with that title, or on the
//       screen if it is "-"
//   windows_peer input
//       types and clicks, as the lines of its input say: "down KEY", "up KEY", "hold
//       KEY" (one that is down comes again and again), "type NUMBER" (a character),
//       "move X Y" (on the screen), "press N", "release N", "tap X Y" (all three in one
//       go, for many clicks: theme_check.py), "wheel DIRECTION", "wait MILLISECONDS",
//       "layout NAME" (of the keyboard, for the program in front), "focus TITLE" (that
//       window lies over all others), "leave" (a window of this program is in front)
//       and "come back". input_check.py has the names of the keys. At "end" it writes
//       "DONE" and the longest time, in milliseconds, from one "press" to the next with
//       no "wait" between them.
//       "program TITLE" is about the program that has a window with this title:
//       "windows" says which of its windows are on the screen, and "taskbar WHAT
//       TITLE" does what a taskbar does with one ("show", "minimize", "maximize",
//       "restore", "close"; window_check.py). Until this program ends the windows of
//       all others are put away. "screen WIDTH HEIGHT" gives the screen that
//       size until this program ends, and "screens" tells every window that the
//       screens are others, which Windows does itself, but Wine does not. "panel EDGE X
//       Y WIDTH HEIGHT" is a bar at the left, right, top or bottom of the main screen
//       that keeps its place free, as the taskbar does, until "no panel" (Wine opens it
//       and leaves nothing free; screen_check.py)
//
// HOW is "now", "refuse", "stream" (gives a stream, 1000 bytes at a time) or "older"
// (says 0 for the index in the list and wants -1, as engines up to 0.2.9 do).
//
// What happens is written to the output, one line each: "READY", "ASKED form",
// "LOST" (another program copied something), "GOT bytes", "NOTHING", "ENTER actions
// forms", "LEAVE", "DROPPED action", "FINISHED action", "CANCELLED", "WINDOW" and what
// is known of it (JSON).
//
// windows_exchange_check.py builds it, with Visual Studio or with MinGW.

#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <initializer_list>
#include <string>
#include <thread>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

static void Say(const std::string& p_line)
{
	fwrite((p_line + "\n").data(), 1, p_line.size() + 1, stdout);
	fflush(stdout);
}

static std::string UTF8(const std::wstring& p_text)
{
	int t_size = WideCharToMultiByte(CP_UTF8, 0, p_text.data(), int(p_text.size()), NULL, 0, NULL, NULL);
	std::string t_text(t_size, '\0');
	WideCharToMultiByte(CP_UTF8, 0, p_text.data(), int(p_text.size()), &t_text[0], t_size, NULL, NULL);
	return t_text;
}

[[noreturn]] static void Fail(const std::string& p_what)
{
	Say("FAILED " + p_what + " (" + std::to_string(GetLastError()) + ")");
	ExitProcess(2);
}

static std::string ReadWhole(const std::wstring& p_path)
{
	FILE *t_file = _wfopen(p_path.c_str(), L"rb");
	if (t_file == NULL)
		Fail("reading " + UTF8(p_path));
	std::string t_data;
	char t_buffer[65536];
	for (size_t t_count; (t_count = fread(t_buffer, 1, sizeof(t_buffer), t_file)) > 0;)
		t_data.append(t_buffer, t_count);
	fclose(t_file);
	return t_data;
}

static void WriteWhole(const std::wstring& p_path, const std::string& p_data)
{
	FILE *t_file = _wfopen(p_path.c_str(), L"wb");
	if (t_file == NULL)
		Fail("writing " + UTF8(p_path));
	fwrite(p_data.data(), 1, p_data.size(), t_file);
	fclose(t_file);
}

static HGLOBAL MemoryWith(const std::string& p_data)
{
	HGLOBAL t_memory = GlobalAlloc(GMEM_MOVEABLE, p_data.size());
	if (!p_data.empty())
	{
		memcpy(GlobalLock(t_memory), p_data.data(), p_data.size());
		GlobalUnlock(t_memory);
	}
	return t_memory;
}

static std::string BytesOf(HGLOBAL p_memory)
{
	std::string t_bytes((const char *)GlobalLock(p_memory), GlobalSize(p_memory));
	GlobalUnlock(p_memory);
	return t_bytes;
}

////////////////////////////////////////////////////////////////////////////////

static const struct { UINT atom; const wchar_t *name; } kForms[] =
{
	{ CF_TEXT, L"CF_TEXT" },
	{ CF_OEMTEXT, L"CF_OEMTEXT" },
	{ CF_UNICODETEXT, L"CF_UNICODETEXT" },
	{ CF_LOCALE, L"CF_LOCALE" },
	{ CF_BITMAP, L"CF_BITMAP" },
	{ CF_DIB, L"CF_DIB" },
	{ CF_DIBV5, L"CF_DIBV5" },
	{ CF_HDROP, L"CF_HDROP" },
};

static UINT AtomOf(const std::wstring& p_name)
{
	for (const auto& t_form : kForms)
		if (p_name == t_form.name)
			return t_form.atom;
	return RegisterClipboardFormatW(p_name.c_str());
}

static std::string NameOf(UINT p_atom)
{
	for (const auto& t_form : kForms)
		if (p_atom == t_form.atom)
			return UTF8(t_form.name);
	wchar_t t_name[256];
	int t_length = GetClipboardFormatNameW(p_atom, t_name, 256);
	return t_length > 0 ? UTF8(std::wstring(t_name, t_length)) : std::to_string(p_atom);
}

struct Form
{
	UINT atom;
	std::string data;
	std::wstring how;
};

// FORM=FILE[:HOW]. (A file may begin with a drive and a ":")
static std::vector<Form> FormsFrom(const std::vector<std::wstring>& p_args, size_t p_first)
{
	std::vector<Form> t_forms;
	for (size_t i = p_first; i < p_args.size(); i++)
	{
		size_t t_equals = p_args[i].find(L'=');
		std::wstring t_file = p_args[i].substr(t_equals + 1), t_how;
		size_t t_colon = t_file.rfind(L':');
		if (t_colon != std::wstring::npos && t_colon > 1)
		{
			t_how = t_file.substr(t_colon + 1);
			t_file.resize(t_colon);
		}
		t_forms.push_back({ AtomOf(p_args[i].substr(0, t_equals)), ReadWhole(t_file), t_how });
	}
	return t_forms;
}

static const struct { DWORD effect; const wchar_t *name; } kActions[] =
{
	{ DROPEFFECT_COPY, L"copy" }, { DROPEFFECT_MOVE, L"move" }, { DROPEFFECT_LINK, L"link" },
};

static DWORD EffectsFrom(const std::wstring& p_names)
{
	DWORD t_effects = DROPEFFECT_NONE;
	for (const auto& t_action : kActions)
		if (p_names.find(t_action.name) != std::wstring::npos)
			t_effects |= t_action.effect;
	return t_effects;
}

static std::string NamesOf(DWORD p_effects)
{
	std::string t_names;
	for (const auto& t_action : kActions)
		if ((p_effects & t_action.effect) != 0)
			t_names += (t_names.empty() ? "" : ",") + UTF8(t_action.name);
	return t_names.empty() ? "none" : t_names;
}

static POINT PlaceFrom(const std::wstring& p_text)
{
	POINT t_point = { _wtoi(p_text.c_str()), _wtoi(p_text.c_str() + p_text.find(L',') + 1) };
	return t_point;
}

////////////////////////////////////////////////////////////////////////////////

// Counts who holds on to it. (None of these is ever freed.)
template <typename Interface>
class Counted : public Interface
{
public:
	virtual ~Counted() {}
	STDMETHODIMP_(ULONG) AddRef() override { return ++m_refs; }
	STDMETHODIMP_(ULONG) Release() override { return --m_refs; }
	STDMETHODIMP QueryInterface(REFIID p_id, void **r_object) override
	{
		*r_object = p_id == IID_IUnknown || p_id == __uuidof(Interface) ? this : NULL;
		if (*r_object == NULL)
			return E_NOINTERFACE;
		AddRef();
		return S_OK;
	}

private:
	ULONG m_refs = 1;
};

// A stream that gives 1000 bytes at a time
class SlowStream : public Counted<IStream>
{
public:
	SlowStream(const std::string& p_data) : m_data(p_data) {}

	STDMETHODIMP Read(void *p_buffer, ULONG p_count, ULONG *r_read) override
	{
		size_t t_count = std::min<size_t>({ p_count, 1000, m_data.size() - m_position });
		memcpy(p_buffer, m_data.data() + m_position, t_count);
		m_position += t_count;
		if (r_read != NULL)
			*r_read = ULONG(t_count);
		return S_OK;
	}
	STDMETHODIMP Seek(LARGE_INTEGER p_offset, DWORD p_origin, ULARGE_INTEGER *r_position) override
	{
		if (p_origin != STREAM_SEEK_SET || p_offset.QuadPart < 0 || size_t(p_offset.QuadPart) > m_data.size())
			return E_INVALIDARG;
		m_position = size_t(p_offset.QuadPart);
		if (r_position != NULL)
			r_position->QuadPart = m_position;
		return S_OK;
	}
	STDMETHODIMP Stat(STATSTG *r_info, DWORD) override
	{
		memset(r_info, 0, sizeof(*r_info));
		r_info->type = STGTY_STREAM;
		r_info->cbSize.QuadPart = m_data.size();
		return S_OK;
	}
	STDMETHODIMP Write(const void *, ULONG, ULONG *) override { return E_NOTIMPL; }
	STDMETHODIMP SetSize(ULARGE_INTEGER) override { return E_NOTIMPL; }
	STDMETHODIMP CopyTo(IStream *, ULARGE_INTEGER, ULARGE_INTEGER *, ULARGE_INTEGER *) override { return E_NOTIMPL; }
	STDMETHODIMP Commit(DWORD) override { return E_NOTIMPL; }
	STDMETHODIMP Revert() override { return E_NOTIMPL; }
	STDMETHODIMP LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
	STDMETHODIMP UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
	STDMETHODIMP Clone(IStream **) override { return E_NOTIMPL; }

private:
	std::string m_data;
	size_t m_position = 0;
};

// What this program has copied, or drags
class Object : public Counted<IDataObject>
{
public:
	Object(const std::vector<Form>& p_forms) : m_forms(p_forms) {}

	STDMETHODIMP EnumFormatEtc(DWORD p_direction, IEnumFORMATETC **r_list) override
	{
		if (p_direction != DATADIR_GET)
			return E_NOTIMPL;
		std::vector<FORMATETC> t_formats;
		for (const Form& t_form : m_forms)
			t_formats.push_back({ CLIPFORMAT(t_form.atom), NULL, DVASPECT_CONTENT, t_form.how == L"older" ? 0 : -1, Medium(t_form) });
		return SHCreateStdEnumFmtEtc(UINT(t_formats.size()), t_formats.data(), r_list);
	}
	STDMETHODIMP QueryGetData(FORMATETC *p_format) override
	{
		return Find(p_format) != NULL ? S_OK : DV_E_FORMATETC;
	}
	STDMETHODIMP GetData(FORMATETC *p_format, STGMEDIUM *r_medium) override
	{
		const Form *t_form = Find(p_format);
		if (t_form == NULL)
			return DV_E_FORMATETC;

		Say("ASKED " + NameOf(t_form->atom));
		if (t_form->how == L"refuse")
			return E_FAIL;
		memset(r_medium, 0, sizeof(*r_medium));
		r_medium->tymed = Medium(*t_form);
		if (r_medium->tymed == TYMED_ISTREAM)
			r_medium->pstm = new SlowStream(t_form->data);
		else
			r_medium->hGlobal = MemoryWith(t_form->data);
		return S_OK;
	}
	STDMETHODIMP GetDataHere(FORMATETC *, STGMEDIUM *) override { return E_NOTIMPL; }
	STDMETHODIMP GetCanonicalFormatEtc(FORMATETC *, FORMATETC *) override { return E_NOTIMPL; }
	STDMETHODIMP SetData(FORMATETC *, STGMEDIUM *, BOOL) override { return E_NOTIMPL; }
	STDMETHODIMP DAdvise(FORMATETC *, DWORD, IAdviseSink *, DWORD *) override { return OLE_E_ADVISENOTSUPPORTED; }
	STDMETHODIMP DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
	STDMETHODIMP EnumDAdvise(IEnumSTATDATA **) override { return OLE_E_ADVISENOTSUPPORTED; }

private:
	static DWORD Medium(const Form& p_form)
	{
		return p_form.how == L"stream" ? TYMED_ISTREAM : TYMED_HGLOBAL;
	}
	const Form *Find(const FORMATETC *p_format) const
	{
		for (const Form& t_form : m_forms)
			if (t_form.atom == p_format->cfFormat && p_format->lindex == -1 && (p_format->tymed & Medium(t_form)) != 0)
				return &t_form;
		return NULL;
	}

	std::vector<Form> m_forms;
};

// How each form of an object is listed
static std::vector<FORMATETC> ListOf(IDataObject *p_object)
{
	std::vector<FORMATETC> t_formats;
	IEnumFORMATETC *t_list = NULL;
	if (p_object->EnumFormatEtc(DATADIR_GET, &t_list) == S_OK)
	{
		FORMATETC t_format;
		while (t_list->Next(1, &t_format, NULL) == S_OK)
			t_formats.push_back(t_format);
		t_list->Release();
	}
	return t_formats;
}

static std::string FormsOf(IDataObject *p_object)
{
	std::string t_forms;
	for (const FORMATETC& t_format : ListOf(p_object))
		t_forms += (t_forms.empty() ? "" : "|") + NameOf(t_format.cfFormat);
	return t_forms;
}

// Asks for just what is in the list, or for what is in none
static void TakeFrom(IDataObject *p_object, const std::wstring& p_form, const std::wstring& p_file)
{
	FORMATETC t_format = { CLIPFORMAT(AtomOf(p_form)), NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
	for (const FORMATETC& t_listed : ListOf(p_object))
		if (t_listed.cfFormat == t_format.cfFormat)
			t_format = t_listed;

	STGMEDIUM t_medium = { 0 };
	HRESULT t_result = p_object->GetData(&t_format, &t_medium);
	if (t_result != S_OK)
	{
		Say("NOTHING");
		return;
	}
	std::string t_data = t_medium.tymed == TYMED_HGLOBAL ? BytesOf(t_medium.hGlobal) : "";
	ReleaseStgMedium(&t_medium);
	WriteWhole(p_file, t_data);
	Say("GOT " + std::to_string(t_data.size()));
}

////////////////////////////////////////////////////////////////////////////////

static std::vector<Form> s_offered;

static LRESULT CALLBACK OwnerProc(HWND p_window, UINT p_message, WPARAM p_wparam, LPARAM p_lparam)
{
	switch (p_message)
	{
	case WM_RENDERFORMAT:
		for (const Form& t_form : s_offered)
			if (t_form.atom == p_wparam)
			{
				Say("ASKED " + NameOf(t_form.atom));
				if (t_form.how != L"refuse")
					SetClipboardData(t_form.atom, MemoryWith(t_form.data));
				break;
			}
		return 0;
	case WM_DESTROYCLIPBOARD:
		// (Not at the end, when this program empties it)
		if (!s_offered.empty())
			Say("LOST");
		return 0;
	}
	return DefWindowProcW(p_window, p_message, p_wparam, p_lparam);
}

static HWND OpenWindow(WNDPROC p_proc, DWORD p_style, int p_left, int p_top, int p_width, int p_height)
{
	WNDCLASSEXW t_class = { 0 };
	t_class.cbSize = sizeof(t_class);
	t_class.lpfnWndProc = p_proc;
	t_class.hInstance = GetModuleHandleW(NULL);
	t_class.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
	t_class.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	t_class.lpszClassName = L"OXTPeer";
	RegisterClassExW(&t_class);
	HWND t_window = CreateWindowExW((p_style & WS_VISIBLE) != 0 ? WS_EX_TOPMOST : 0, L"OXTPeer", L"Peer", p_style, p_left, p_top,
									p_width, p_height, NULL, NULL, t_class.hInstance, NULL);
	if (t_window == NULL)
		Fail("opening a window");
	return t_window;
}

static void OpenTheClipboard(HWND p_window)
{
	for (int i = 0; i < 1000; i++)
	{
		if (OpenClipboard(p_window))
			return;
		Sleep(5);
	}
	Fail("opening the clipboard");
}

// Answers messages until the input ends
static void WaitForTheEnd()
{
	DWORD t_thread = GetCurrentThreadId();
	std::thread([t_thread]()
	{
		char t_buffer[64];
		while (fread(t_buffer, 1, 1, stdin) > 0)
			;
		PostThreadMessageW(t_thread, WM_QUIT, 0, 0);
	}).detach();

	MSG t_message;
	while (GetMessageW(&t_message, NULL, 0, 0) > 0)
	{
		TranslateMessage(&t_message);
		DispatchMessageW(&t_message);
	}
}

static void Offer(const std::vector<Form>& p_forms)
{
	s_offered = p_forms;
	HWND t_window = OpenWindow(OwnerProc, WS_POPUP, 0, 0, 1, 1);
	OpenTheClipboard(t_window);
	EmptyClipboard();
	for (const Form& t_form : s_offered)
		SetClipboardData(t_form.atom, t_form.how == L"now" ? MemoryWith(t_form.data) : NULL);
	CloseClipboard();
	Say("READY");
	WaitForTheEnd();
	if (GetClipboardOwner() == t_window)
	{
		s_offered.clear();
		OpenTheClipboard(t_window);
		EmptyClipboard();
		CloseClipboard();
	}
}

static void OfferObject(const std::vector<Form>& p_forms)
{
	Object *t_object = new Object(p_forms);
	HRESULT t_result = S_OK;
	for (int i = 0; i < 1000 && (t_result = OleSetClipboard(t_object)) != S_OK; i++)
		Sleep(5);
	if (t_result != S_OK)
		Fail("copying the object");
	Say("READY");
	WaitForTheEnd();
	if (OleIsCurrentClipboard(t_object) == S_OK)
		OleSetClipboard(NULL);
}

static void ReadForm(const std::wstring& p_form, const std::wstring& p_file)
{
	std::string t_data;
	OpenTheClipboard(NULL);
	if (p_form == L"FORMATS")
	{
		for (UINT t_atom = 0; (t_atom = EnumClipboardFormats(t_atom)) != 0;)
			t_data += NameOf(t_atom) + "\n";
	}
	else
	{
		HANDLE t_found = GetClipboardData(AtomOf(p_form));
		if (t_found == NULL)
		{
			CloseClipboard();
			Say("NOTHING");
			return;
		}
		t_data = BytesOf(t_found);
	}
	CloseClipboard();
	WriteWhole(p_file, t_data);
	Say("GOT " + std::to_string(t_data.size()));
}

static void ReadObject(const std::wstring& p_form, const std::wstring& p_file)
{
	IDataObject *t_object = NULL;
	for (int i = 0; i < 1000 && OleGetClipboard(&t_object) != S_OK; i++)
		Sleep(5);
	if (t_object == NULL)
		Fail("getting the object");
	TakeFrom(t_object, p_form, p_file);
	t_object->Release();
}

static void Hold(int p_milliseconds, const std::vector<std::wstring>& p_args)
{
	OpenTheClipboard(NULL);
	Say("READY");
	Sleep(p_milliseconds);
	std::string t_data;
	HANDLE t_found = p_args.size() > 3 ? GetClipboardData(AtomOf(p_args[2])) : NULL;
	if (t_found != NULL)
		t_data = BytesOf(t_found);
	CloseClipboard();
	if (p_args.size() > 3)
		WriteWhole(p_args[3], t_data);
	Say(t_found != NULL ? "GOT " + std::to_string(t_data.size()) : "NOTHING");
}

////////////////////////////////////////////////////////////////////////////////

// The mouse goes to a place of the screen. (As the real one: SetCursorPos sends no
// movement of its own to a program that has captured it.)
static void MoveTo(POINT p_place, DWORD p_button = 0, DWORD p_wait = 40)
{
	INPUT t_input = { 0 };
	t_input.type = INPUT_MOUSE;
	t_input.mi.dx = MulDiv(p_place.x, 65536, GetSystemMetrics(SM_CXSCREEN)) + 32768 / GetSystemMetrics(SM_CXSCREEN);
	t_input.mi.dy = MulDiv(p_place.y, 65536, GetSystemMetrics(SM_CYSCREEN)) + 32768 / GetSystemMetrics(SM_CYSCREEN);
	t_input.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | p_button;
	if (SendInput(1, &t_input, sizeof(t_input)) != 1)
		Fail("moving the mouse");
	Sleep(p_wait);
}

static HWND FindWindowOf(const std::wstring& p_title)
{
	for (int i = 0; i < 500; i++)
	{
		HWND t_window = FindWindowW(NULL, p_title.c_str());
		if (t_window != NULL && IsWindowVisible(t_window))
		{
			// (Another one may lie over it)
			SetWindowPos(t_window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			return t_window;
		}
		Sleep(10);
	}
	Fail("finding " + UTF8(p_title));
}

static POINT PlaceIn(const std::wstring& p_title, const std::wstring& p_place)
{
	POINT t_place = PlaceFrom(p_place);
	if (p_title != L"-")
		ClientToScreen(FindWindowOf(p_title), &t_place);
	return t_place;
}

static void Mouse(const std::vector<std::wstring>& p_args)
{
	for (size_t i = 2; i < p_args.size(); i++)
	{
		size_t t_colon = p_args[i].find(L':');
		POINT t_place = PlaceIn(p_args[1], p_args[i]);
		MoveTo(t_place);
		if (t_colon != std::wstring::npos)
			MoveTo(t_place, p_args[i].substr(t_colon) == L":down" ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP);
	}
}

static volatile bool s_cancel = false;

class Source : public Counted<IDropSource>
{
public:
	STDMETHODIMP QueryContinueDrag(BOOL p_escape, DWORD p_keys) override
	{
		if (p_escape || s_cancel)
			return DRAGDROP_S_CANCEL;
		return (p_keys & MK_LBUTTON) != 0 ? S_OK : DRAGDROP_S_DROP;
	}
	STDMETHODIMP GiveFeedback(DWORD) override
	{
		return DRAGDROP_S_USEDEFAULTCURSORS;
	}
};

static bool s_pressed = false;

static LRESULT CALLBACK SourceProc(HWND p_window, UINT p_message, WPARAM p_wparam, LPARAM p_lparam)
{
	if (p_message == WM_LBUTTONDOWN)
		s_pressed = true;
	return DefWindowProcW(p_window, p_message, p_wparam, p_lparam);
}

static void Drag(const std::vector<std::wstring>& p_args, bool p_drop)
{
	POINT t_place = PlaceIn(p_args[1], p_args[2]);
	DWORD t_allowed = EffectsFrom(p_args[3]);
	Object *t_object = new Object(FormsFrom(p_args, 4));

	// The mouse is pressed in a window of this program
	POINT t_start = { t_place.x > 150 ? 20 : t_place.x + 120, 20 };
	HWND t_window = OpenWindow(SourceProc, WS_POPUP | WS_VISIBLE, t_start.x, t_start.y, 60, 60);
	t_start.x += 30;
	t_start.y += 30;
	MSG t_message;
	std::thread t_mover([&]()
	{
		MoveTo(t_start);
		MoveTo(t_start, MOUSEEVENTF_LEFTDOWN);
		Sleep(150);
		for (int i = 1; i <= 6; i++)
			MoveTo({ t_start.x + (t_place.x - t_start.x) * i / 6, t_start.y + (t_place.y - t_start.y) * i / 6 });
		MoveTo({ t_place.x + 2, t_place.y + 1 });
		MoveTo({ t_place.x + 3, t_place.y + 2 });
		Sleep(100);
		if (!p_drop)
		{
			MoveTo(t_start);
			MoveTo({ t_start.x + 1, t_start.y + 1 });
			Sleep(100);
			s_cancel = true;
		}
		MoveTo(p_drop ? POINT { t_place.x + 3, t_place.y + 2 } : t_start, MOUSEEVENTF_LEFTUP);
	});
	while (!s_pressed && GetMessageW(&t_message, NULL, 0, 0) > 0)
		DispatchMessageW(&t_message);

	DWORD t_effect = DROPEFFECT_NONE;
	HRESULT t_result = DoDragDrop(t_object, new Source, t_allowed, &t_effect);
	t_mover.join();
	DestroyWindow(t_window);
	Say(t_result == DRAGDROP_S_DROP ? "FINISHED " + NamesOf(t_effect) : t_result == DRAGDROP_S_CANCEL ? "CANCELLED" : "NOTHING");
}

class Target : public Counted<IDropTarget>
{
public:
	Target(DWORD p_effect, const std::wstring& p_form, const std::wstring& p_file)
		: m_effect(p_effect), m_form(p_form), m_file(p_file)
	{
	}

	STDMETHODIMP DragEnter(IDataObject *p_object, DWORD, POINTL, DWORD *x_effect) override
	{
		Say("ENTER " + NamesOf(*x_effect) + " " + FormsOf(p_object));
		*x_effect = m_effect;
		return S_OK;
	}
	STDMETHODIMP DragOver(DWORD, POINTL, DWORD *x_effect) override
	{
		*x_effect = m_effect;
		return S_OK;
	}
	STDMETHODIMP DragLeave() override
	{
		Say("LEAVE");
		return S_OK;
	}
	STDMETHODIMP Drop(IDataObject *p_object, DWORD, POINTL, DWORD *x_effect) override
	{
		TakeFrom(p_object, m_form, m_file);
		*x_effect = m_effect;
		Say("DROPPED " + NamesOf(m_effect));
		return S_OK;
	}

private:
	DWORD m_effect;
	std::wstring m_form, m_file;
};

static void OpenTarget(const std::vector<std::wstring>& p_args)
{
	int t_left, t_top, t_width, t_height;
	if (swscanf(p_args[1].c_str(), L"%d,%d,%d,%d", &t_left, &t_top, &t_width, &t_height) != 4)
		Fail("reading the place");
	HWND t_window = OpenWindow(SourceProc, WS_POPUP | WS_VISIBLE, t_left, t_top, t_width, t_height);
	if (RegisterDragDrop(t_window, new Target(EffectsFrom(p_args[2]), p_args[3], p_args[4])) != S_OK)
		Fail("registering the window");
	Say("READY");
	WaitForTheEnd();
	RevokeDragDrop(t_window);
	DestroyWindow(t_window);
}

////////////////////////////////////////////////////////////////////////////////

// What a keyboard sends for a key of input_check.py, 0xE000 more when 0xE0 comes
// before it. Windows makes the key and its character of it, as the layout of the
// keyboard says: these are the places on an American one.
static WORD ScanCodeOf(const std::string& p_key)
{
	static const struct { const char *name; WORD code; } kKeys[] =
	{
		{ "shift", 0x2A }, { "control", 0x1D }, { "alt", 0x38 }, { "altGr", 0xE038 }, { "command", 0xE05B },
		{ "space", 0x39 }, { "return", 0x1C }, { "enter", 0xE01C }, { "tab", 0x0F }, { "backspace", 0x0E },
		{ "delete", 0xE053 }, { "menu", 0xE05D }, { "escape", 0x01 }, { "insert", 0xE052 }, { "home", 0xE047 }, { "end", 0xE04F },
		{ "pageUp", 0xE049 }, { "pageDown", 0xE051 }, { "left", 0xE04B }, { "right", 0xE04D }, { "up", 0xE048 },
		{ "down", 0xE050 }, { "capsLock", 0x3A }, { "numLock", 0x45 }, { "minus", 0x0C }, { "equals", 0x0D },
		{ "comma", 0x33 }, { "period", 0x34 }, { "keypadPlus", 0x4E }, { "keypadMinus", 0x4A },
		{ "keypadTimes", 0x37 }, { "keypadDivide", 0xE035 }, { "keypadPoint", 0x53 }, { "f10", 0x44 },
		{ "f11", 0x57 }, { "f12", 0x58 },
	};
	static const struct { const char *before; const char *keys; WORD first; } kRows[] =
	{
		{ "", "1234567890", 0x02 }, { "", "qwertyuiop", 0x10 }, { "", "asdfghjkl", 0x1E }, { "", "zxcvbnm", 0x2C },
		{ "keypad", "789", 0x47 }, { "keypad", "456", 0x4B }, { "keypad", "1230", 0x4F }, { "f", "123456789", 0x3B },
	};
	for (const auto& t_key : kKeys)
		if (p_key == t_key.name)
			return t_key.code;
	for (const auto& t_row : kRows)
		for (WORD i = 0; t_row.keys[i] != '\0'; i++)
			if (p_key == std::string(t_row.before) + t_row.keys[i])
				return WORD(t_row.first + i);
	Fail("finding the key " + p_key);
}

static void Send(INPUT p_input)
{
	if (SendInput(1, &p_input, sizeof(p_input)) != 1)
		Fail("typing or clicking");
}

static void SendKey(WORD p_code, DWORD p_flags)
{
	INPUT t_input = { 0 };
	t_input.type = INPUT_KEYBOARD;
	t_input.ki.wScan = p_code;
	t_input.ki.dwFlags = p_flags;
	if ((p_flags & KEYEVENTF_SCANCODE) != 0)
	{
		// (Wine wants the key as well)
		t_input.ki.wVk = WORD(MapVirtualKeyW(p_code, MAPVK_VSC_TO_VK_EX));
		if (p_code > 0xFF)
		{
			t_input.ki.wScan = p_code & 0xFF;
			t_input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
		}
	}
	Send(t_input);
}

static void SendMouse(DWORD p_flags, DWORD p_data = 0)
{
	INPUT t_input = { 0 };
	t_input.type = INPUT_MOUSE;
	t_input.mi.dwFlags = p_flags;
	t_input.mi.mouseData = p_data;
	Send(t_input);
}

// A window of this program has messages too
static void Pump(DWORD p_milliseconds)
{
	ULONGLONG t_end = GetTickCount64() + p_milliseconds;
	do
	{
		MSG t_message;
		while (PeekMessageW(&t_message, NULL, 0, 0, PM_REMOVE))
			DispatchMessageW(&t_message);
		Sleep(5);
	}
	while (GetTickCount64() < t_end);
}

////////////////////////////////////////////////////////////////////////////////

// The windows of a program, and what a taskbar does with them

static DWORD s_program = 0;

static std::string Quoted(const std::wstring& p_text)
{
	std::string t_out = "\"";
	for (char t_char : UTF8(p_text))
	{
		if (t_char == '"' || t_char == '\\')
			t_out += '\\';
		t_out += t_char;
	}
	return t_out + "\"";
}

static std::string Numbers(std::initializer_list<long> p_numbers)
{
	std::string t_out = "[";
	for (long t_number : p_numbers)
		t_out += (t_out.size() > 1 ? ", " : "") + std::to_string(t_number);
	return t_out + "]";
}

static std::wstring TitleOf(HWND p_window)
{
	wchar_t t_text[200] = L"";
	GetWindowTextW(p_window, t_text, 200);
	return t_text;
}

static DWORD ProgramOf(HWND p_window)
{
	DWORD t_program = 0;
	GetWindowThreadProcessId(p_window, &t_program);
	return t_program;
}

// Those of the program that a user can see, the one in front first
static std::vector<HWND> AllWindows()
{
	std::vector<HWND> t_all;
	EnumWindows([](HWND p_window, LPARAM p_all)
	{
		if (ProgramOf(p_window) == s_program && IsWindowVisible(p_window))
			reinterpret_cast<std::vector<HWND> *>(p_all)->push_back(p_window);
		return TRUE;
	}, LPARAM(&t_all));
	return t_all;
}

static HWND WindowOfProgram(const std::string& p_title)
{
	for (HWND t_window : AllWindows())
		if (UTF8(TitleOf(t_window)) == p_title)
			return t_window;
	Fail("finding the window " + p_title);
}

static std::string AboutWindow(HWND p_window)
{
	static const struct { DWORD style; const char *name; } kStyles[] =
	{
		{ WS_POPUP, "popup" }, { WS_CAPTION, "title" }, { WS_SYSMENU, "menu" }, { WS_MINIMIZEBOX, "minimize box" },
		{ WS_MAXIMIZEBOX, "maximize box" }, { WS_THICKFRAME, "can be sized" }, { WS_DISABLED, "disabled" },
	};
	static const struct { DWORD style; const char *name; } kExStyles[] =
	{
		{ WS_EX_TOPMOST, "always in front" }, { WS_EX_TOOLWINDOW, "tool window" }, { WS_EX_DLGMODALFRAME, "frame of a dialog" },
		{ WS_EX_APPWINDOW, "asks for the taskbar" }, { WS_EX_TRANSPARENT, "the mouse goes through" },
	};
	std::vector<std::string> t_words;
	DWORD t_style = DWORD(GetWindowLongW(p_window, GWL_STYLE)), t_ex_style = DWORD(GetWindowLongW(p_window, GWL_EXSTYLE));
	if (IsIconic(p_window))
		t_words.push_back("minimized");
	if (IsZoomed(p_window))
		t_words.push_back("maximized");
	for (const auto& t_kind : kStyles)
		if ((t_style & t_kind.style) == t_kind.style)
			t_words.push_back(t_kind.name);
	if ((t_style & WS_CAPTION) == WS_BORDER || (t_style & WS_CAPTION) == WS_DLGFRAME)
		t_words.push_back((t_style & WS_BORDER) != 0 ? "border" : "thick border");
	if ((t_style & WS_SYSMENU) != 0 && (GetMenuState(GetSystemMenu(p_window, FALSE), SC_CLOSE, MF_BYCOMMAND) & MF_GRAYED) != 0)
		t_words.push_back("cannot be closed");
	for (const auto& t_kind : kExStyles)
		if ((t_ex_style & t_kind.style) == t_kind.style)
			t_words.push_back(t_kind.name);
	HWND t_owner = GetWindow(p_window, GW_OWNER);
	if ((t_ex_style & WS_EX_APPWINDOW) != 0 || (t_owner == NULL && (t_ex_style & WS_EX_TOOLWINDOW) == 0))
		t_words.push_back("is in the taskbar");
	if ((t_ex_style & WS_EX_LAYERED) != 0)
	{
		COLORREF t_key;
		BYTE t_alpha;
		DWORD t_flags;
		if (!GetLayeredWindowAttributes(p_window, &t_key, &t_alpha, &t_flags))
			t_words.push_back("opacity of its own");
		else
			t_words.push_back("opacity " + std::to_string(MulDiv(t_alpha, 100, 255)) + "%");
	}

	RECT t_outer = { 0 }, t_inner = { 0 }, t_cut = { 0 };
	POINT t_at = { 0, 0 };
	GetWindowRect(p_window, &t_outer);
	GetClientRect(p_window, &t_inner);
	ClientToScreen(p_window, &t_at);
	long t_left = t_at.x - t_outer.left, t_top = t_at.y - t_outer.top;
	long t_right = t_outer.right - t_at.x - t_inner.right, t_bottom = t_outer.bottom - t_at.y - t_inner.bottom;
	HRGN t_region = CreateRectRgn(0, 0, 0, 0);
	if (GetWindowRgn(p_window, t_region) != ERROR && GetRgnBox(t_region, &t_cut) != ERROR)
		t_words.push_back("cut to " + std::to_string(t_cut.right - t_cut.left) + "x" + std::to_string(t_cut.bottom - t_cut.top) +
						  " at " + std::to_string(t_cut.left - t_left) + "," + std::to_string(t_cut.top - t_top));
	DeleteObject(t_region);
	if (GetForegroundWindow() == p_window)
		t_words.push_back("active");
	GUITHREADINFO t_info = { sizeof(t_info) };
	if (GetGUIThreadInfo(GetWindowThreadProcessId(p_window, NULL), &t_info) && t_info.hwndFocus == p_window)
		t_words.push_back("has the keyboard");

	std::string t_out = "{\"name\": " + Quoted(TitleOf(p_window)) + ", \"at\": " + Numbers({ t_at.x, t_at.y }) +
		", \"size\": " + Numbers({ t_inner.right, t_inner.bottom });
	if (!IsIconic(p_window))
	{
		if (t_left != 0 || t_top != 0 || t_right != 0 || t_bottom != 0)
			t_out += ", \"frame\": " + Numbers({ t_left, t_top, t_right, t_bottom });
		// (what Windows itself asks the window as somebody begins to size it)
		MINMAXINFO t_limits = { 0 };
		DWORD_PTR t_result;
		if (SendMessageTimeoutW(p_window, WM_GETMINMAXINFO, 0, LPARAM(&t_limits), SMTO_ABORTIFHUNG, 2000, &t_result))
		{
			long t_across = t_left + t_right, t_down = t_top + t_bottom;
			t_out += ", \"limits\": " + Numbers({ t_limits.ptMinTrackSize.x - t_across, t_limits.ptMinTrackSize.y - t_down,
												  t_limits.ptMaxTrackSize.x - t_across, t_limits.ptMaxTrackSize.y - t_down });
		}
	}
	if (t_owner != NULL)
		t_out += ", \"owner\": " + Quoted(TitleOf(t_owner));
	t_out += ", \"is\": [";
	for (size_t i = 0; i < t_words.size(); i++)
		t_out += (i > 0 ? ", \"" : "\"") + t_words[i] + "\"";

	HDC t_screen = GetDC(NULL);
	COLORREF t_colour = GetPixel(t_screen, t_at.x + t_inner.right / 2, t_at.y + t_inner.bottom / 2);
	ReleaseDC(NULL, t_screen);
	return t_out + "], \"looks\": " + (t_colour == CLR_INVALID ? "[]" :
										Numbers({ GetRValue(t_colour), GetGValue(t_colour), GetBValue(t_colour) })) + "}";
}

// The windows of all other programs that can be put away (a console, say), and how long
// after a click or a key only the program that it was for may come to the front
static std::vector<HWND> s_put_away;
static DWORD s_lock = 0;

// None of them is in front of the windows that are looked at then, or gets a click for
// those. And whether a stack that opens is active is no longer up to what was clicked last,
// and when: 200 seconds later any program may come to the front.
static void PutOthersAway()
{
	EnumWindows([](HWND p_window, LPARAM)
	{
		// (what has a title bar, so not the desktop and the taskbar)
		if (ProgramOf(p_window) != s_program && ProgramOf(p_window) != GetCurrentProcessId() && IsWindowVisible(p_window) &&
			!IsIconic(p_window) && (GetWindowLongW(p_window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION)
		{
			s_put_away.push_back(p_window);
			ShowWindowAsync(p_window, SW_SHOWMINNOACTIVE);
		}
		return TRUE;
	}, 0);

	// (Windows lets only the program that is in front change that)
	HWND t_window = OpenWindow(SourceProc, WS_POPUP | WS_VISIBLE, 0, 0, 60, 60);
	Pump(100);
	MoveTo({ 30, 30 });
	MoveTo({ 30, 30 }, MOUSEEVENTF_LEFTDOWN);
	MoveTo({ 30, 30 }, MOUSEEVENTF_LEFTUP);
	Pump(200);
	if (SystemParametersInfoW(SPI_GETFOREGROUNDLOCKTIMEOUT, 0, &s_lock, 0) && s_lock != 0 &&
		!SystemParametersInfoW(SPI_SETFOREGROUNDLOCKTIMEOUT, 0, NULL, 0))
	{
		Say("NOTE a program may not always come to the front");
		s_lock = 0;
	}
	DestroyWindow(t_window);
}

static void BringOthersBack()
{
	for (HWND t_window : s_put_away)
		if (IsWindow(t_window))
			ShowWindowAsync(t_window, SW_SHOWNOACTIVATE);
	if (s_lock != 0)
		SystemParametersInfoW(SPI_SETFOREGROUNDLOCKTIMEOUT, 0, reinterpret_cast<void *>(uintptr_t(s_lock)), 0);
}

static void Taskbar(const std::string& p_what, HWND p_window)
{
	if (p_what != "show" || IsIconic(p_window))
	{
		PostMessageW(p_window, WM_SYSCOMMAND, p_what == "minimize" ? SC_MINIMIZE : p_what == "maximize" ? SC_MAXIMIZE :
					 p_what == "close" ? SC_CLOSE : SC_RESTORE, 0);
		return;
	}
	// (Windows lets only the program in front put another one there)
	DWORD t_thread = GetWindowThreadProcessId(GetForegroundWindow(), NULL);
	AttachThreadInput(GetCurrentThreadId(), t_thread, TRUE);
	SetForegroundWindow(p_window);
	AttachThreadInput(GetCurrentThreadId(), t_thread, FALSE);
}

////////////////////////////////////////////////////////////////////////////////

// The main screen has this size as long as this program runs
static void SizeScreen(const std::string& p_size)
{
	std::string t_sizes;
	DEVMODEW t_mode = {};
	t_mode.dmSize = sizeof(t_mode);
	for (DWORD i = 0; EnumDisplaySettingsW(NULL, i, &t_mode); i++)
	{
		std::string t_size = std::to_string(t_mode.dmPelsWidth) + " " + std::to_string(t_mode.dmPelsHeight);
		if (t_size == p_size)
		{
			if (ChangeDisplaySettingsExW(NULL, &t_mode, NULL, CDS_FULLSCREEN, NULL) != DISP_CHANGE_SUCCESSFUL)
				Fail("making the screen " + p_size);
			return;
		}
		if (t_sizes.find(t_size) == std::string::npos)
			t_sizes += (t_sizes.empty() ? "" : ", ") + t_size;
	}
	Fail("making the screen " + p_size + ": it can be " + t_sizes);
}

// A bar at an edge of the main screen
static HWND OpenPanel(const std::string& p_edge, RECT p_rect)
{
	APPBARDATA t_bar = {};
	t_bar.cbSize = sizeof(t_bar);
	t_bar.hWnd = OpenWindow(DefWindowProcW, WS_POPUP, 0, 0, 0, 0);
	t_bar.uCallbackMessage = WM_APP;
	if (!SHAppBarMessage(ABM_NEW, &t_bar))
		Fail("making a panel");
	t_bar.uEdge = p_edge == "left" ? ABE_LEFT : p_edge == "right" ? ABE_RIGHT : p_edge == "top" ? ABE_TOP : ABE_BOTTOM;
	t_bar.rc = p_rect;
	SHAppBarMessage(ABM_SETPOS, &t_bar);
	SetWindowPos(t_bar.hWnd, HWND_TOPMOST, t_bar.rc.left, t_bar.rc.top, t_bar.rc.right - t_bar.rc.left,
				 t_bar.rc.bottom - t_bar.rc.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
	Pump(200);
	return t_bar.hWnd;
}

static void ClosePanel(HWND p_panel)
{
	APPBARDATA t_bar = {};
	t_bar.cbSize = sizeof(t_bar);
	t_bar.hWnd = p_panel;
	SHAppBarMessage(ABM_REMOVE, &t_bar);
	DestroyWindow(p_panel);
	Pump(200);
}

static void InputLine(const std::string& p_word, const std::string& p_rest)
{
	static HWND s_before = NULL, s_away = NULL, s_panel = NULL;
	if (p_word == "down" || p_word == "up")
		SendKey(ScanCodeOf(p_rest), KEYEVENTF_SCANCODE | (p_word == "up" ? KEYEVENTF_KEYUP : 0));
	else if (p_word == "hold")
	{
		// (what the keyboard itself does)
		for (int i = 0; i < 10; i++)
		{
			SendKey(ScanCodeOf(p_rest), KEYEVENTF_SCANCODE);
			Sleep(40);
		}
	}
	else if (p_word == "type")
	{
		DWORD t_number = strtoul(p_rest.c_str(), NULL, 16);
		std::vector<WORD> t_units;
		if (t_number > 0xFFFF)
			t_units.push_back(WORD(0xD800 + ((t_number - 0x10000) >> 10)));
		t_units.push_back(WORD(t_number > 0xFFFF ? 0xDC00 + ((t_number - 0x10000) & 0x3FF) : t_number));
		for (WORD t_unit : t_units)
		{
			SendKey(t_unit, KEYEVENTF_UNICODE);
			Sleep(10);
			SendKey(t_unit, KEYEVENTF_UNICODE | KEYEVENTF_KEYUP);
			Sleep(10);
		}
	}
	else if (p_word == "move")
	{
		POINT t_place;
		if (sscanf(p_rest.c_str(), "%ld %ld", &t_place.x, &t_place.y) != 2)
			Fail("reading the place");
		MoveTo(t_place);
	}
	else if (p_word == "press" || p_word == "release")
	{
		static const DWORD kDown[] = { MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_XDOWN, MOUSEEVENTF_XDOWN };
		static const DWORD kUp[] = { MOUSEEVENTF_LEFTUP, MOUSEEVENTF_MIDDLEUP, MOUSEEVENTF_RIGHTUP, MOUSEEVENTF_XUP, MOUSEEVENTF_XUP };
		int t_button = atoi(p_rest.c_str()) - 1;
		if (t_button < 0 || t_button > 4)
			Fail("finding the button");
		SendMouse((p_word == "press" ? kDown : kUp)[t_button], t_button == 3 ? XBUTTON1 : t_button == 4 ? XBUTTON2 : 0);
	}
	else if (p_word == "tap")
	{
		POINT t_place;
		if (sscanf(p_rest.c_str(), "%ld %ld", &t_place.x, &t_place.y) != 2)
			Fail("reading the place");
		// (each says where it is: Wine tells the window of a move once more, a little
		// later, and a click after that would be where the mouse was before)
		MoveTo(t_place, 0, 1);
		MoveTo(t_place, MOUSEEVENTF_LEFTDOWN, 0);
		MoveTo(t_place, MOUSEEVENTF_LEFTUP, 0);
	}
	else if (p_word == "wheel")
		SendMouse(p_rest == "up" || p_rest == "down" ? MOUSEEVENTF_WHEEL : MOUSEEVENTF_HWHEEL,
				  DWORD(p_rest == "up" || p_rest == "right" ? WHEEL_DELTA : -WHEEL_DELTA));
	else if (p_word == "layout")
	{
		HKL t_layout = LoadKeyboardLayoutA(p_rest.c_str(), 0);
		if (t_layout == NULL)
			Fail("loading the layout of a keyboard");
		PostMessageW(GetForegroundWindow(), WM_INPUTLANGCHANGEREQUEST, 0, LPARAM(t_layout));
		Sleep(300);
	}
	else if (p_word == "focus")
		FindWindowOf(std::wstring(p_rest.begin(), p_rest.end()));
	else if (p_word == "leave")
	{
		s_before = GetForegroundWindow();
		s_away = OpenWindow(SourceProc, WS_POPUP | WS_VISIBLE, 0, 0, 60, 60);
		MoveTo({ 30, 30 });
		// (an engine looks ten times a second whether the mouse has left its window)
		Pump(300);
		MoveTo({ 30, 30 }, MOUSEEVENTF_LEFTDOWN);
		MoveTo({ 30, 30 }, MOUSEEVENTF_LEFTUP);
		Pump(200);
	}
	else if (p_word == "come")
	{
		SetForegroundWindow(s_before);
		DestroyWindow(s_away);
		Pump(200);
	}
	else if (p_word == "program")
	{
		s_program = ProgramOf(FindWindowW(NULL, std::wstring(p_rest.begin(), p_rest.end()).c_str()));
		PutOthersAway();
	}
	else if (p_word == "windows")
	{
		for (HWND t_window : AllWindows())
			Say("WINDOW " + AboutWindow(t_window));
	}
	else if (p_word == "taskbar")
	{
		size_t t_space = p_rest.find(' ');
		Taskbar(p_rest.substr(0, t_space), WindowOfProgram(p_rest.substr(t_space + 1)));
	}
	else if (p_word == "screen")
		SizeScreen(p_rest);
	else if (p_word == "screens")
		SendMessageTimeoutW(HWND_BROADCAST, WM_DISPLAYCHANGE, 32,
							MAKELPARAM(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)),
							SMTO_ABORTIFHUNG, 2000, NULL);
	else if (p_word == "panel")
	{
		char t_edge[8];
		RECT t_rect;
		if (sscanf(p_rest.c_str(), "%7s %ld %ld %ld %ld", t_edge, &t_rect.left, &t_rect.top, &t_rect.right, &t_rect.bottom) != 5)
			Fail("reading where the panel is");
		t_rect.right += t_rect.left;
		t_rect.bottom += t_rect.top;
		s_panel = OpenPanel(t_edge, t_rect);
	}
	else if (p_word == "no" && p_rest == "panel")
		ClosePanel(s_panel);
	else
		Fail("knowing how to " + p_word);
}

static void Input()
{
	ULONGLONG t_pressed = 0, t_longest = 0;
	char t_buffer[200];
	while (fgets(t_buffer, sizeof(t_buffer), stdin) != NULL)
	{
		std::string t_line(t_buffer, strcspn(t_buffer, "\r\n"));
		size_t t_space = t_line.find(' ');
		std::string t_word = t_line.substr(0, t_space);
		std::string t_rest = t_space == std::string::npos ? "" : t_line.substr(t_space + 1);
		if (t_word == "end")
		{
			Say("DONE " + std::to_string(t_longest));
			t_pressed = t_longest = 0;
			continue;
		}
		if (t_word == "wait")
		{
			Sleep(atoi(t_rest.c_str()));
			t_pressed = 0;
			continue;
		}
		InputLine(t_word, t_rest);
		if (t_word == "press")
		{
			ULONGLONG t_now = GetTickCount64();
			if (t_pressed != 0)
				t_longest = std::max(t_longest, t_now - t_pressed);
			t_pressed = t_now;
		}
		// (as long as a finger is on it, or a script finds that it is up again already)
		Sleep(t_word == "press" || t_word == "down" ? 80 : t_word == "tap" ? 12 : 25);
	}
	BringOthersBack();
}

////////////////////////////////////////////////////////////////////////////////

int main()
{
	int t_count = 0;
	wchar_t **t_args = CommandLineToArgvW(GetCommandLineW(), &t_count);
	std::vector<std::wstring> t_all(t_args + 1, t_args + t_count);
	std::wstring t_command = t_all.empty() ? L"" : t_all[0];
	t_all.resize(std::max<size_t>(t_all.size(), 2));

	OleInitialize(NULL);
	if (t_command == L"offer")
		Offer(FormsFrom(t_all, 1));
	else if (t_command == L"offer-object")
		OfferObject(FormsFrom(t_all, 1));
	else if (t_command == L"read" && t_all.size() == 3)
		ReadForm(t_all[1], t_all[2]);
	else if (t_command == L"read-object" && t_all.size() == 3)
		ReadObject(t_all[1], t_all[2]);
	else if (t_command == L"hold")
		Hold(_wtoi(t_all[1].c_str()), t_all);
	else if ((t_command == L"drag" || t_command == L"over") && t_all.size() > 4)
		Drag(t_all, t_command == L"drag");
	else if (t_command == L"target" && t_all.size() == 5)
		OpenTarget(t_all);
	else if (t_command == L"mouse")
		Mouse(t_all);
	else if (t_command == L"input")
		Input();
	else
		Fail("understanding what to do");
	OleUninitialize();
	return 0;
}
