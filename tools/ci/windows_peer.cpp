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

// Another program on Windows, for the checks of the clipboard and of drag and drop
// (windows_exchange_check.py): what an engine gives to it, and what it takes from it.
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
//
// HOW is "now", "refuse", "stream" (gives a stream, 1000 bytes at a time) or "older"
// (says 0 for the index in the list and wants -1, as engines up to 0.2.9 do).
//
// What happens is written to the output, one line each: "READY", "ASKED form",
// "LOST" (another program copied something), "GOT bytes", "NOTHING", "ENTER actions
// forms", "LEAVE", "DROPPED action", "FINISHED action", "CANCELLED".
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
static void MoveTo(POINT p_place, DWORD p_button = 0)
{
	INPUT t_input = { 0 };
	t_input.type = INPUT_MOUSE;
	t_input.mi.dx = MulDiv(p_place.x, 65536, GetSystemMetrics(SM_CXSCREEN)) + 32768 / GetSystemMetrics(SM_CXSCREEN);
	t_input.mi.dy = MulDiv(p_place.y, 65536, GetSystemMetrics(SM_CYSCREEN)) + 32768 / GetSystemMetrics(SM_CYSCREEN);
	t_input.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | p_button;
	if (SendInput(1, &t_input, sizeof(t_input)) != 1)
		Fail("moving the mouse");
	Sleep(40);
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
	else
		Fail("understanding what to do");
	OleUninitialize();
	return 0;
}
