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

#include "gtest/gtest.h"

#include "prefix.h"

#if defined(_WIN32)

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "clipboard.h"
#include "globals.h"

#include "w32dc.h"
#include "w32-clipboard.h"
#include "w32dnd.h"

#include <process.h>
#include <shlobj.h>
#include <stdlib.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

// Windows' clipboard, and what is dragged there: what this engine gives to other
// programs (MCWin32DataObject), and what it takes from them. The other program is
// an object of this test's, which does what programs were seen to do.
//
// The tests at the end use the clipboard of the computer. They run only where
// OXT_TEST_CLIPBOARD is set, since they replace what somebody has copied there.

namespace
{

const std::string kNothing = "(nothing)";

std::string Text(const wchar_t *p_text, bool p_with_end)
{
	return std::string((const char *)p_text, (wcslen(p_text) + (p_with_end ? 1 : 0)) * sizeof(wchar_t));
}

FORMATETC Format(UINT p_atom, LONG p_index = -1, DWORD p_medium = TYMED_HGLOBAL)
{
	FORMATETC t_format = { CLIPFORMAT(p_atom), NULL, DVASPECT_CONTENT, p_index, p_medium };
	return t_format;
}

HGLOBAL MemoryWith(const std::string& p_data)
{
	HGLOBAL t_memory = GlobalAlloc(GMEM_MOVEABLE, p_data.size());
	if (!p_data.empty())
	{
		memcpy(GlobalLock(t_memory), p_data.data(), p_data.size());
		GlobalUnlock(t_memory);
	}
	return t_memory;
}

std::string BytesOf(HGLOBAL p_memory)
{
	std::string t_bytes((const char *)GlobalLock(p_memory), GlobalSize(p_memory));
	GlobalUnlock(p_memory);
	return t_bytes;
}

UINT AtomFor(const char *p_type)
{
	MCAutoStringRef t_type;
	EXPECT_TRUE(MCStringCreateWithCString(p_type, &t_type));
	return MCWin32RawClipboardCommon::CopyAtomForType(*t_type);
}

////////////////////////////////////////////////////////////////////////////////

// Counts who holds on to it
template <typename Interface>
class Counted : public Interface
{
public:
	STDMETHODIMP_(ULONG) AddRef() override { return ++refs; }
	STDMETHODIMP_(ULONG) Release() override { return --refs; }
	STDMETHODIMP QueryInterface(REFIID p_id, void **r_object) override
	{
		if (p_id != IID_IUnknown && p_id != __uuidof(Interface))
		{
			*r_object = NULL;
			return E_NOINTERFACE;
		}
		*r_object = this;
		AddRef();
		return S_OK;
	}

	ULONG refs = 1;
};

// What another program lets one read
class OtherStream : public Counted<IStream>
{
public:
	std::string data;
	size_t position = 0;
	// The most that it gives at once, and what it answers then
	size_t part = SIZE_MAX;
	HRESULT answer_for_part = S_OK;
	// Where it fails
	size_t broken_at = SIZE_MAX;
	bool knows_size = true;
	bool can_go_back = true;

	STDMETHODIMP Read(void *p_buffer, ULONG p_count, ULONG *r_read) override
	{
		if (position >= broken_at)
			return STG_E_READFAULT;

		size_t t_count = std::min(size_t(p_count), std::min(part, data.size() - position));
		memcpy(p_buffer, data.data() + position, t_count);
		position += t_count;
		if (r_read != NULL)
			*r_read = ULONG(t_count);
		return t_count == p_count ? S_OK : answer_for_part;
	}

	STDMETHODIMP Seek(LARGE_INTEGER p_offset, DWORD p_origin, ULARGE_INTEGER *) override
	{
		if (!can_go_back)
			return E_NOTIMPL;
		EXPECT_EQ(DWORD(STREAM_SEEK_SET), p_origin);
		position = size_t(p_offset.QuadPart);
		return S_OK;
	}

	STDMETHODIMP Stat(STATSTG *r_info, DWORD) override
	{
		if (!knows_size)
			return E_NOTIMPL;
		memset(r_info, 0, sizeof(*r_info));
		r_info->type = STGTY_STREAM;
		r_info->cbSize.QuadPart = data.size();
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
};

// What another program has copied, or drags
class OtherObject : public Counted<IDataObject>
{
public:
	// One form of it: in memory, or in a stream if there is one
	struct Form
	{
		UINT atom;
		std::string data;
		OtherStream *stream;
		// The index that is said when it is listed, and the one that it is given for
		LONG listed;
		LONG given;
	};

	std::vector<Form> forms;
	bool has_list = true;

	int lists = 0;
	int gets = 0;

	void Add(UINT p_atom, const std::string& p_data, LONG p_listed = -1, LONG p_given = -1)
	{
		forms.push_back({ p_atom, p_data, NULL, p_listed, p_given });
	}

	void Add(UINT p_atom, OtherStream& p_stream)
	{
		forms.push_back({ p_atom, "", &p_stream, -1, -1 });
	}

	static DWORD Medium(const Form& p_form)
	{
		return p_form.stream != NULL ? TYMED_ISTREAM : TYMED_HGLOBAL;
	}

	STDMETHODIMP EnumFormatEtc(DWORD p_direction, IEnumFORMATETC **r_list) override
	{
		lists++;
		*r_list = NULL;
		if (!has_list || p_direction != DATADIR_GET)
			return E_NOTIMPL;

		std::vector<FORMATETC> t_formats;
		for (const Form& t_form : forms)
			t_formats.push_back(Format(t_form.atom, t_form.listed, Medium(t_form)));
		return SHCreateStdEnumFmtEtc(UINT(t_formats.size()), t_formats.data(), r_list);
	}

	STDMETHODIMP GetData(FORMATETC *p_format, STGMEDIUM *r_medium) override
	{
		gets++;
		for (const Form& t_form : forms)
		{
			if (t_form.atom != p_format->cfFormat || t_form.given != p_format->lindex)
				continue;
			if ((p_format->tymed & Medium(t_form)) == 0)
				return DV_E_TYMED;

			memset(r_medium, 0, sizeof(*r_medium));
			if (t_form.stream != NULL)
			{
				r_medium->tymed = TYMED_ISTREAM;
				r_medium->pstm = t_form.stream;
				t_form.stream->AddRef();
			}
			else
			{
				r_medium->tymed = TYMED_HGLOBAL;
				r_medium->hGlobal = MemoryWith(t_form.data);
			}
			return S_OK;
		}
		return DV_E_FORMATETC;
	}

	STDMETHODIMP QueryGetData(FORMATETC *) override { return E_NOTIMPL; }
	STDMETHODIMP GetDataHere(FORMATETC *, STGMEDIUM *) override { return E_NOTIMPL; }
	STDMETHODIMP GetCanonicalFormatEtc(FORMATETC *, FORMATETC *) override { return E_NOTIMPL; }
	STDMETHODIMP SetData(FORMATETC *, STGMEDIUM *, BOOL) override { return E_NOTIMPL; }
	STDMETHODIMP DAdvise(FORMATETC *, DWORD, IAdviseSink *, DWORD *) override { return OLE_E_ADVISENOTSUPPORTED; }
	STDMETHODIMP DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
	STDMETHODIMP EnumDAdvise(IEnumSTATDATA **) override { return OLE_E_ADVISENOTSUPPORTED; }
};

////////////////////////////////////////////////////////////////////////////////

// The bytes that the engine finds for a type
std::string Read(const MCRawClipboard *p_clipboard, const char *p_type)
{
	MCAutoRefcounted<const MCRawClipboardItem> t_item = p_clipboard->GetItemAtIndex(0);
	if (t_item == NULL)
		return kNothing;

	MCAutoStringRef t_type;
	EXPECT_TRUE(MCStringCreateWithCString(p_type, &t_type));
	const MCRawClipboardItemRep *t_rep = t_item->FetchRepresentationByType(*t_type);
	if (t_rep == NULL)
		return kNothing;

	MCAutoDataRef t_data;
	t_data.Give(t_rep->CopyData());
	if (!t_data.IsSet())
		return kNothing;
	return std::string((const char *)MCDataGetBytePtr(*t_data), MCDataGetLength(*t_data));
}

bool Add(MCRawClipboardItem *p_item, const char *p_type, const std::string& p_data)
{
	MCAutoStringRef t_type;
	MCAutoDataRef t_data;
	return MCStringCreateWithCString(p_type, &t_type)
		&& MCDataCreateWithBytes((const byte_t *)p_data.data(), uindex_t(p_data.size()), &t_data)
		&& p_item->AddRepresentation(*t_type, *t_data);
}

class Foundation : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
	}

	void TearDown() override
	{
		MCFinalize();
	}
};

// What is dragged across the engine's windows
class w32_dragboard : public Foundation
{
protected:
	void SetUp() override
	{
		Foundation::SetUp();
		m_dragboard = static_cast<MCWin32RawClipboardCommon *>(MCRawClipboard::CreateSystemDragboard());
		ASSERT_NE(nullptr, m_dragboard);
	}

	void TearDown() override
	{
		m_dragboard->Release();
		// Nothing of the other program's was forgotten
		EXPECT_EQ(1u, m_other.refs);
		Foundation::TearDown();
	}

	std::string ReadStream(OtherStream& p_stream)
	{
		OtherObject t_object;
		t_object.Add(AtomFor("in a stream"), p_stream);
		EXPECT_TRUE(m_dragboard->SetToIDataObject(&t_object));
		std::string t_found = Read(m_dragboard, "in a stream");
		EXPECT_TRUE(m_dragboard->SetToIDataObject(NULL));
		EXPECT_EQ(1u, t_object.refs);
		EXPECT_EQ(1u, p_stream.refs);
		return t_found;
	}

	std::string ReadForm(UINT p_atom, const char *p_type, const std::string& p_data)
	{
		OtherObject t_object;
		t_object.Add(p_atom, p_data);
		EXPECT_TRUE(m_dragboard->SetToIDataObject(&t_object));
		std::string t_found = Read(m_dragboard, p_type);
		EXPECT_TRUE(m_dragboard->SetToIDataObject(NULL));
		return t_found;
	}

	MCWin32RawClipboardCommon *m_dragboard = nullptr;
	OtherObject m_other;
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST_F(w32_dragboard, reads_what_another_program_has)
{
	m_other.Add(CF_UNICODETEXT, Text(L"h\u00e9llo", true));
	m_other.Add(AtomFor("Of its own"), std::string("a\0b", 3));
	ASSERT_TRUE(m_dragboard->SetToIDataObject(&m_other));

	EXPECT_TRUE(m_dragboard->IsExternalData());
	EXPECT_EQ(1u, m_dragboard->GetItemCount());
	EXPECT_EQ(Text(L"h\u00e9llo", false), Read(m_dragboard, "CF_UNICODETEXT"));
	EXPECT_EQ(std::string("a\0b", 3), Read(m_dragboard, "Of its own"));
	EXPECT_EQ(kNothing, Read(m_dragboard, "CF_HDROP"));
}

// The engines up to LiveCode 9.6.3 and OXT-Beyond 0.2.9 say 0 when they are asked
// for the list, and give nothing for a 0
TEST_F(w32_dragboard, reads_what_an_older_engine_has)
{
	m_other.Add(CF_UNICODETEXT, Text(L"older", true), 0, -1);
	ASSERT_TRUE(m_dragboard->SetToIDataObject(&m_other));
	EXPECT_EQ(Text(L"older", false), Read(m_dragboard, "CF_UNICODETEXT"));
}

TEST_F(w32_dragboard, asks_for_what_was_listed)
{
	// (A list of what is in a virtual folder, for example, has one for each)
	m_other.Add(AtomFor("Contents"), "the first", 0, 0);
	ASSERT_TRUE(m_dragboard->SetToIDataObject(&m_other));
	EXPECT_EQ("the first", Read(m_dragboard, "Contents"));
	EXPECT_EQ(1, m_other.gets);
}

TEST_F(w32_dragboard, removes_the_end_of_a_text_once)
{
	EXPECT_EQ("abc", ReadForm(CF_TEXT, "CF_TEXT", std::string("abc\0", 4)));
	EXPECT_EQ("abc", ReadForm(CF_TEXT, "CF_TEXT", "abc"));
	EXPECT_EQ(std::string("abc\0", 4), ReadForm(CF_TEXT, "CF_TEXT", std::string("abc\0\0", 5)));
	EXPECT_EQ("", ReadForm(CF_TEXT, "CF_TEXT", std::string("\0", 1)));
	EXPECT_EQ("abc", ReadForm(CF_OEMTEXT, "CF_OEMTEXT", std::string("abc\0", 4)));

	EXPECT_EQ(Text(L"abc", false), ReadForm(CF_UNICODETEXT, "CF_UNICODETEXT", Text(L"abc", true)));
	EXPECT_EQ(Text(L"abc", false), ReadForm(CF_UNICODETEXT, "CF_UNICODETEXT", Text(L"abc", false)));
	EXPECT_EQ("", ReadForm(CF_UNICODETEXT, "CF_UNICODETEXT", Text(L"", true)));
	// (The last letter is U+0100, half of which is a 0)
	EXPECT_EQ(Text(L"ab\u0100", false), ReadForm(CF_UNICODETEXT, "CF_UNICODETEXT", Text(L"ab\u0100", false)));
	EXPECT_EQ("x", ReadForm(CF_UNICODETEXT, "CF_UNICODETEXT", "x"));

	// Only texts have one
	EXPECT_EQ(std::string("abc\0", 4), ReadForm(AtomFor("No text"), "No text", std::string("abc\0", 4)));
}

TEST_F(w32_dragboard, reads_a_stream_whatever_its_parts)
{
	std::string t_data;
	for (int i = 0; i < 300000; i++)
		t_data += char(i * 7 + i / 251);

	for (HRESULT t_answer : { S_OK, S_FALSE })
		for (size_t t_part : { size_t(SIZE_MAX), size_t(100000), size_t(4096), size_t(999) })
			for (int t_missing = 0; t_missing < 4; t_missing++)
			{
				OtherStream t_stream;
				t_stream.data = t_data;
				t_stream.part = t_part;
				t_stream.answer_for_part = t_answer;
				t_stream.knows_size = (t_missing & 1) == 0;
				t_stream.can_go_back = (t_missing & 2) == 0;
				EXPECT_TRUE(ReadStream(t_stream) == t_data)
					<< "parts of " << t_part << ", answer " << t_answer << ", without " << t_missing;
			}
}

TEST_F(w32_dragboard, reads_a_stream_from_its_start)
{
	OtherStream t_stream;
	t_stream.data = "0123456789";
	t_stream.position = 7;
	EXPECT_EQ("0123456789", ReadStream(t_stream));

	OtherStream t_empty;
	EXPECT_EQ("", ReadStream(t_empty));
}

TEST_F(w32_dragboard, has_nothing_of_a_stream_that_breaks)
{
	OtherStream t_stream;
	t_stream.data = std::string(10000, 'x');
	t_stream.part = 3000;
	t_stream.broken_at = 6000;
	EXPECT_EQ(kNothing, ReadStream(t_stream));
}

TEST_F(w32_dragboard, takes_an_object_without_a_list_for_an_empty_one)
{
	m_other.Add(CF_UNICODETEXT, Text(L"abc", true));
	m_other.has_list = false;
	ASSERT_TRUE(m_dragboard->SetToIDataObject(&m_other));
	{
		MCAutoRefcounted<const MCRawClipboardItem> t_item = m_dragboard->GetItemAtIndex(0);
		ASSERT_TRUE(t_item != NULL);
		EXPECT_EQ(0u, t_item->GetRepresentationCount());
		// (This one is used once more: the item was freed here)
		EXPECT_EQ(0u, t_item->GetRepresentationCount());
	}
	EXPECT_EQ(kNothing, Read(m_dragboard, "CF_UNICODETEXT"));
	EXPECT_EQ(1, m_other.lists);
}

TEST_F(w32_dragboard, is_empty_without_an_object)
{
	ASSERT_TRUE(m_dragboard->SetToIDataObject(&m_other));
	EXPECT_EQ(1u, m_dragboard->GetItemCount());
	ASSERT_TRUE(m_dragboard->SetToIDataObject(NULL));
	EXPECT_EQ(0u, m_dragboard->GetItemCount());
	EXPECT_FALSE(m_dragboard->IsExternalData());
	EXPECT_EQ(1u, m_other.refs);
}

// What is dragged from here stays here when it comes across a window of the
// engine's, and when it leaves that
TEST_F(w32_dragboard, keeps_what_is_its_own)
{
	MCAutoRefcounted<MCWin32RawClipboardItem> t_item = m_dragboard->CreateNewItem();
	ASSERT_TRUE(t_item != NULL);
	ASSERT_TRUE(Add(t_item, "CF_UNICODETEXT", Text(L"mine", false)));

	ASSERT_TRUE(m_dragboard->SetToIDataObject(t_item->GetIDataObject()));
	EXPECT_FALSE(m_dragboard->IsExternalData());
	EXPECT_EQ(Text(L"mine", false), Read(m_dragboard, "CF_UNICODETEXT"));
	ASSERT_TRUE(m_dragboard->SetToIDataObject(NULL));
	EXPECT_EQ(Text(L"mine", false), Read(m_dragboard, "CF_UNICODETEXT"));
}

////////////////////////////////////////////////////////////////////////////////

namespace
{

// What the engine gives to another program
class w32_data_object : public Foundation
{
protected:
	void SetUp() override
	{
		Foundation::SetUp();
		m_object = new MCWin32DataObject;
	}

	void TearDown() override
	{
		if (m_object != nullptr)
			m_object->Release();
		Foundation::TearDown();
	}

	void Give(const char *p_type, const std::string& p_data)
	{
		MCAutoStringRef t_type;
		MCAutoDataRef t_data;
		ASSERT_TRUE(MCStringCreateWithCString(p_type, &t_type));
		ASSERT_TRUE(MCDataCreateWithBytes((const byte_t *)p_data.data(), uindex_t(p_data.size()), &t_data));
		ASSERT_TRUE(m_object->AddRepresentation(*t_type, *t_data));
	}

	// What another program gets
	std::string Get(FORMATETC p_format)
	{
		STGMEDIUM t_medium = { 0 };
		HRESULT t_can = m_object->QueryGetData(&p_format);
		HRESULT t_result = m_object->GetData(&p_format, &t_medium);
		EXPECT_EQ(t_can, t_result);
		if (t_result != S_OK)
			return kNothing;

		std::string t_bytes = "(no memory)";
		if (t_medium.tymed == TYMED_HGLOBAL)
			t_bytes = BytesOf(t_medium.hGlobal);
		ReleaseStgMedium(&t_medium);
		return t_bytes;
	}

	std::vector<FORMATETC> List()
	{
		std::vector<FORMATETC> t_all;
		IEnumFORMATETC *t_list = NULL;
		EXPECT_EQ(S_OK, m_object->EnumFormatEtc(DATADIR_GET, &t_list));
		FORMATETC t_format;
		while (t_list->Next(1, &t_format, NULL) == S_OK)
			t_all.push_back(t_format);
		t_list->Release();
		return t_all;
	}

	MCWin32DataObject *m_object = nullptr;
};

} // namespace

// It said 0 for the index of each, and refused that when it was asked for it: a
// program that asks for just what is in the list got nothing
TEST_F(w32_data_object, gives_what_it_lists)
{
	Give("CF_UNICODETEXT", Text(L"text", false));
	Give("Of its own", "data");

	std::vector<FORMATETC> t_all = List();
	ASSERT_EQ(2u, t_all.size());
	EXPECT_EQ(CF_UNICODETEXT, t_all[0].cfFormat);
	EXPECT_EQ(AtomFor("Of its own"), t_all[1].cfFormat);
	for (const FORMATETC& t_format : t_all)
	{
		EXPECT_EQ(-1, t_format.lindex);
		EXPECT_EQ(DWORD(DVASPECT_CONTENT), t_format.dwAspect);
		EXPECT_EQ(DWORD(TYMED_HGLOBAL), t_format.tymed);
		EXPECT_EQ(nullptr, t_format.ptd);
	}

	EXPECT_EQ(Text(L"text", true), Get(t_all[0]));
	EXPECT_EQ("data", Get(t_all[1]));
}

TEST_F(w32_data_object, refuses_what_it_has_not)
{
	Give("CF_UNICODETEXT", Text(L"text", false));
	EXPECT_EQ(kNothing, Get(Format(CF_HDROP)));
	EXPECT_EQ(kNothing, Get(Format(CF_UNICODETEXT, 0)));
	EXPECT_EQ(kNothing, Get(Format(CF_UNICODETEXT, -1, TYMED_ISTREAM)));
	EXPECT_EQ(E_INVALIDARG, m_object->QueryGetData(NULL));

	IEnumFORMATETC *t_list = (IEnumFORMATETC *)1;
	EXPECT_EQ(E_NOTIMPL, m_object->EnumFormatEtc(DATADIR_SET, &t_list));
	EXPECT_EQ(nullptr, t_list);
	EXPECT_EQ(E_INVALIDARG, m_object->EnumFormatEtc(DATADIR_GET, NULL));
}

TEST_F(w32_data_object, lists_as_many_as_one_asks_for)
{
	Give("One", "1");
	Give("Two", "2");
	Give("Three", "3");

	IEnumFORMATETC *t_list = NULL;
	ASSERT_EQ(S_OK, m_object->EnumFormatEtc(DATADIR_GET, &t_list));
	FORMATETC t_formats[5];
	ULONG t_count = 99;
	EXPECT_EQ(S_OK, t_list->Next(2, t_formats, &t_count));
	EXPECT_EQ(2u, t_count);
	EXPECT_EQ(AtomFor("Two"), t_formats[1].cfFormat);

	// A copy goes on from here by itself
	IEnumFORMATETC *t_copy = NULL;
	ASSERT_EQ(S_OK, t_list->Clone(&t_copy));

	// Fewer than one asks for
	t_count = 99;
	EXPECT_EQ(S_FALSE, t_list->Next(5, t_formats, &t_count));
	EXPECT_EQ(1u, t_count);
	EXPECT_EQ(AtomFor("Three"), t_formats[0].cfFormat);

	// None
	t_count = 99;
	EXPECT_EQ(S_FALSE, t_list->Next(1, t_formats, &t_count));
	EXPECT_EQ(0u, t_count);
	EXPECT_EQ(S_FALSE, t_list->Next(1, t_formats, NULL));

	EXPECT_EQ(S_OK, t_copy->Next(1, t_formats, NULL));
	EXPECT_EQ(AtomFor("Three"), t_formats[0].cfFormat);

	EXPECT_EQ(S_OK, t_list->Reset());
	EXPECT_EQ(S_OK, t_list->Skip(1));
	EXPECT_EQ(S_OK, t_list->Next(1, t_formats, NULL));
	EXPECT_EQ(AtomFor("Two"), t_formats[0].cfFormat);
	EXPECT_EQ(S_FALSE, t_list->Skip(2));
	EXPECT_EQ(S_FALSE, t_list->Next(1, t_formats, NULL));

	// One has to say where the number goes if it can be another
	EXPECT_EQ(E_INVALIDARG, t_list->Next(2, t_formats, NULL));
	EXPECT_EQ(E_INVALIDARG, t_list->Next(1, NULL, &t_count));
	EXPECT_EQ(E_INVALIDARG, t_list->Clone(NULL));

	t_copy->Release();
	t_list->Release();
}

// Windows keeps the image of what is dragged in the object that is dragged. It
// shows none if it can't.
TEST_F(w32_data_object, keeps_what_windows_puts_there)
{
	Give("CF_UNICODETEXT", Text(L"text", false));

	FORMATETC t_format = Format(AtomFor("DragImageBits"));
	STGMEDIUM t_medium = { 0 };
	t_medium.tymed = TYMED_HGLOBAL;
	t_medium.hGlobal = MemoryWith("the image");
	ASSERT_EQ(S_OK, m_object->SetData(&t_format, &t_medium, TRUE));
	EXPECT_EQ("the image", Get(t_format));
	EXPECT_EQ("the image", Get(t_format));
	EXPECT_EQ(kNothing, Get(Format(AtomFor("DragImageBits"), 0)));

	// Another one takes its place
	t_medium.hGlobal = MemoryWith("another image");
	ASSERT_EQ(S_OK, m_object->SetData(&t_format, &t_medium, TRUE));
	EXPECT_EQ("another image", Get(t_format));

	// What stays the caller's is copied
	t_medium.hGlobal = MemoryWith("the caller's");
	ASSERT_EQ(S_OK, m_object->SetData(&t_format, &t_medium, FALSE));
	memset(GlobalLock(t_medium.hGlobal), '-', 5);
	GlobalUnlock(t_medium.hGlobal);
	EXPECT_EQ("the caller's", Get(t_format));
	ReleaseStgMedium(&t_medium);
	EXPECT_EQ("the caller's", Get(t_format));

	// It is in no list, and what the engine has given is not replaced by it
	EXPECT_EQ(1u, List().size());
	FORMATETC t_text = Format(CF_UNICODETEXT);
	t_medium.tymed = TYMED_HGLOBAL;
	t_medium.pUnkForRelease = NULL;
	t_medium.hGlobal = MemoryWith("no text");
	ASSERT_EQ(S_OK, m_object->SetData(&t_text, &t_medium, TRUE));
	EXPECT_EQ(Text(L"text", true), Get(t_text));

	EXPECT_EQ(E_INVALIDARG, m_object->SetData(NULL, &t_medium, TRUE));
	EXPECT_EQ(E_INVALIDARG, m_object->SetData(&t_format, NULL, TRUE));
}

TEST_F(w32_data_object, lets_go_of_what_it_keeps)
{
	OtherStream t_stream;
	t_stream.data = "in a stream";
	FORMATETC t_format = Format(AtomFor("A stream"), -1, TYMED_ISTREAM);
	STGMEDIUM t_medium = { 0 };
	t_medium.tymed = TYMED_ISTREAM;
	t_medium.pstm = &t_stream;
	ASSERT_EQ(S_OK, m_object->SetData(&t_format, &t_medium, FALSE));
	EXPECT_EQ(2u, t_stream.refs);

	// One who asks for it gets it too
	STGMEDIUM t_given = { 0 };
	ASSERT_EQ(S_OK, m_object->GetData(&t_format, &t_given));
	EXPECT_EQ(&t_stream, t_given.pstm);
	EXPECT_EQ(3u, t_stream.refs);
	ReleaseStgMedium(&t_given);
	EXPECT_EQ(2u, t_stream.refs);

	// Memory that belongs to somebody else
	Counted<IUnknown> t_owner;
	FORMATETC t_memory_format = Format(AtomFor("Memory"));
	STGMEDIUM t_memory = { 0 };
	t_memory.tymed = TYMED_HGLOBAL;
	t_memory.hGlobal = MemoryWith("somebody else's");
	t_memory.pUnkForRelease = &t_owner;
	ASSERT_EQ(S_OK, m_object->SetData(&t_memory_format, &t_memory, FALSE));
	EXPECT_EQ(2u, t_owner.refs);
	EXPECT_EQ("somebody else's", Get(t_memory_format));
	EXPECT_EQ(2u, t_owner.refs);

	m_object->Release();
	m_object = nullptr;
	EXPECT_EQ(1u, t_stream.refs);
	EXPECT_EQ(1u, t_owner.refs);
	GlobalFree(t_memory.hGlobal);
}

// One may put back what it has got from here. The object held on to itself then.
TEST_F(w32_data_object, does_not_keep_itself)
{
	OtherStream t_stream;
	FORMATETC t_stream_format = Format(AtomFor("A stream"), -1, TYMED_ISTREAM);
	STGMEDIUM t_medium = { 0 };
	t_medium.tymed = TYMED_ISTREAM;
	t_medium.pstm = &t_stream;
	ASSERT_EQ(S_OK, m_object->SetData(&t_stream_format, &t_medium, FALSE));

	FORMATETC t_format = Format(AtomFor("DragContext"));
	STGMEDIUM t_memory = { 0 };
	t_memory.tymed = TYMED_HGLOBAL;
	t_memory.hGlobal = MemoryWith("kept");
	ASSERT_EQ(S_OK, m_object->SetData(&t_format, &t_memory, TRUE));

	STGMEDIUM t_given = { 0 };
	FORMATETC t_other_format = Format(AtomFor("DragContext once more"));
	ASSERT_EQ(S_OK, m_object->GetData(&t_format, &t_given));
	EXPECT_NE(nullptr, t_given.pUnkForRelease);
	ASSERT_EQ(S_OK, m_object->SetData(&t_other_format, &t_given, FALSE));
	EXPECT_EQ("kept", Get(t_other_format));
	ReleaseStgMedium(&t_given);
	EXPECT_EQ("kept", Get(t_other_format));

	m_object->Release();
	m_object = nullptr;
	EXPECT_EQ(1u, t_stream.refs);
}

////////////////////////////////////////////////////////////////////////////////

// (The engine of a server has no windows, and with that no drag and drop)
#if !defined(MODE_SERVER)

// "the dragAction" was "move" when the other program had copied, and "copy" when
// it had moved
TEST(w32_drag_action, is_what_the_other_program_did)
{
	EXPECT_EQ(MCDragAction(DRAG_ACTION_NONE), MCWin32DragActionFromEffect(DROPEFFECT_NONE));
	EXPECT_EQ(MCDragAction(DRAG_ACTION_COPY), MCWin32DragActionFromEffect(DROPEFFECT_COPY));
	EXPECT_EQ(MCDragAction(DRAG_ACTION_MOVE), MCWin32DragActionFromEffect(DROPEFFECT_MOVE));
	EXPECT_EQ(MCDragAction(DRAG_ACTION_LINK), MCWin32DragActionFromEffect(DROPEFFECT_LINK));
	EXPECT_EQ(MCDragAction(DRAG_ACTION_COPY), MCWin32DragActionFromEffect(DROPEFFECT_COPY | DROPEFFECT_SCROLL));
	EXPECT_EQ(MCDragAction(DRAG_ACTION_NONE), MCWin32DragActionFromEffect(DROPEFFECT_SCROLL));
}

TEST(w32_drag_action, is_one_that_the_source_allows)
{
	const DWORD t_all = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK;
	EXPECT_EQ(DWORD(DROPEFFECT_NONE), MCWin32DragEffectFromAction(DRAG_ACTION_NONE, t_all));
	EXPECT_EQ(DWORD(DROPEFFECT_COPY), MCWin32DragEffectFromAction(DRAG_ACTION_COPY, t_all));
	EXPECT_EQ(DWORD(DROPEFFECT_MOVE), MCWin32DragEffectFromAction(DRAG_ACTION_MOVE, t_all));
	EXPECT_EQ(DWORD(DROPEFFECT_LINK), MCWin32DragEffectFromAction(DRAG_ACTION_LINK, t_all));
	EXPECT_EQ(DWORD(DROPEFFECT_COPY), MCWin32DragEffectFromAction(DRAG_ACTION_MOVE, DROPEFFECT_COPY));
	EXPECT_EQ(DWORD(DROPEFFECT_COPY), MCWin32DragEffectFromAction(DRAG_ACTION_LINK, DROPEFFECT_COPY | DROPEFFECT_MOVE));
}

#endif

////////////////////////////////////////////////////////////////////////////////

namespace
{

// The computer's clipboard, and another program there: a thread, which uses
// Windows' own functions
class w32_clipboard : public Foundation
{
protected:
	void SetUp() override
	{
		Foundation::SetUp();
		OleInitialize(NULL);
		// The test programs of the kinds of engine may run at the same time
		m_turn = CreateMutexW(NULL, FALSE, L"OXT-Beyond: tests of the clipboard");
		WaitForSingleObject(m_turn, INFINITE);
		m_is_open = CreateEventW(NULL, TRUE, FALSE, NULL);
		m_clipboard = MCRawClipboard::CreateSystemClipboard();
	}

	void TearDown() override
	{
		if (IsWanted())
		{
			m_clipboard->Clear();
			EXPECT_TRUE(m_clipboard->PushUpdates());
		}
		m_clipboard->Release();
		CloseHandle(m_is_open);
		ReleaseMutex(m_turn);
		CloseHandle(m_turn);
		OleUninitialize();
		Foundation::TearDown();
	}

	static bool IsWanted()
	{
		return getenv("OXT_TEST_CLIPBOARD") != NULL;
	}

	void Start(std::function<void()> p_work)
	{
		m_work = p_work;
		ResetEvent(m_is_open);
		m_thread = (HANDLE)_beginthreadex(NULL, 0, Run, this, 0, NULL);
		ASSERT_NE(HANDLE(NULL), m_thread);
	}

	// The engine answers messages while it waits
	void WaitUntil(HANDLE p_event)
	{
		while (MsgWaitForMultipleObjects(1, &p_event, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
		{
			MSG t_message;
			while (PeekMessageW(&t_message, NULL, 0, 0, PM_REMOVE))
				DispatchMessageW(&t_message);
		}
	}

	void Finish()
	{
		WaitUntil(m_thread);
		CloseHandle(m_thread);
		m_thread = NULL;
	}

	// In the other program. (It tries for as long as it takes, as a program would.)
	void Open()
	{
		while (!OpenClipboard(NULL))
			Sleep(2);
		SetEvent(m_is_open);
	}

	std::string Get(UINT p_atom)
	{
		HANDLE t_data = GetClipboardData(p_atom);
		return t_data == NULL ? kNothing : BytesOf(t_data);
	}

	std::string OtherReads(UINT p_atom)
	{
		std::string t_found;
		Start([&]() { Open(); t_found = Get(p_atom); CloseClipboard(); });
		Finish();
		return t_found;
	}

	void OtherCopies(UINT p_atom, const std::string& p_data)
	{
		Start([&]()
		{
			Open();
			EmptyClipboard();
			SetClipboardData(p_atom, MemoryWith(p_data));
			CloseClipboard();
		});
		Finish();
	}

	// Copies a text here
	bool Copy(const wchar_t *p_text)
	{
		m_clipboard->Clear();
		MCAutoRefcounted<MCRawClipboardItem> t_item = m_clipboard->CreateNewItem();
		return t_item != NULL
			&& Add(t_item, "CF_UNICODETEXT", Text(p_text, false))
			&& m_clipboard->AddItem(t_item)
			&& m_clipboard->PushUpdates();
	}

	MCRawClipboard *m_clipboard = nullptr;
	HANDLE m_is_open = NULL;

private:
	static unsigned __stdcall Run(void *p_self)
	{
		static_cast<w32_clipboard *>(p_self)->m_work();
		return 0;
	}

	std::function<void()> m_work;
	HANDLE m_thread = NULL;
	HANDLE m_turn = NULL;
};

} // namespace

TEST_F(w32_clipboard, goes_from_program_to_program)
{
	if (!IsWanted())
		return;

	ASSERT_TRUE(Copy(L"from here"));
	EXPECT_TRUE(m_clipboard->IsOwned());
	EXPECT_EQ(Text(L"from here", true), OtherReads(CF_UNICODETEXT));
	EXPECT_TRUE(m_clipboard->IsOwned());

	OtherCopies(CF_UNICODETEXT, Text(L"from there", true));
	EXPECT_FALSE(m_clipboard->IsOwned());
	ASSERT_TRUE(m_clipboard->PullUpdates());
	EXPECT_TRUE(m_clipboard->IsExternalData());
	EXPECT_EQ(Text(L"from there", false), Read(m_clipboard, "CF_UNICODETEXT"));
}

TEST_F(w32_clipboard, stays_when_the_engine_has_gone)
{
	if (!IsWanted())
		return;

	ASSERT_TRUE(Copy(L"stays"));
	EXPECT_TRUE(m_clipboard->FlushData());
	m_clipboard->Release();
	m_clipboard = MCRawClipboard::CreateSystemClipboard();
	EXPECT_EQ(Text(L"stays", true), OtherReads(CF_UNICODETEXT));
}

// Another program has it open for a moment, as many have it right after something
// was copied
TEST_F(w32_clipboard, waits_for_a_program_that_has_it_open)
{
	if (!IsWanted())
		return;

	ASSERT_TRUE(Copy(L"first"));

	Start([&]() { Open(); Sleep(200); CloseClipboard(); });
	WaitUntil(m_is_open);
	EXPECT_TRUE(Copy(L"second"));
	Finish();
	EXPECT_EQ(Text(L"second", true), OtherReads(CF_UNICODETEXT));

	OtherCopies(CF_UNICODETEXT, Text(L"third", true));
	Start([&]() { Open(); Sleep(200); CloseClipboard(); });
	WaitUntil(m_is_open);
	EXPECT_TRUE(m_clipboard->PullUpdates());
	Finish();
	EXPECT_EQ(Text(L"third", false), Read(m_clipboard, "CF_UNICODETEXT"));
}

// It has it open and asks for what was copied here: it waits for the engine, which
// waits for it
TEST_F(w32_clipboard, answers_the_program_that_it_waits_for)
{
	if (!IsWanted())
		return;

	ASSERT_TRUE(Copy(L"first"));

	std::string t_found;
	Start([&]() { Open(); Sleep(50); t_found = Get(CF_UNICODETEXT); CloseClipboard(); });
	WaitUntil(m_is_open);
	DWORD t_start = GetTickCount();
	EXPECT_TRUE(Copy(L"second"));
	EXPECT_LT(GetTickCount() - t_start, 700u);
	Finish();
	EXPECT_EQ(Text(L"first", true), t_found);
	EXPECT_EQ(Text(L"second", true), OtherReads(CF_UNICODETEXT));
}

// A program that does not let go of it holds the engine up for about a second, and
// what was copied goes there later
TEST_F(w32_clipboard, gives_up_and_loses_nothing)
{
	if (!IsWanted())
		return;

	ASSERT_TRUE(Copy(L"first"));

	HANDLE t_done = CreateEventW(NULL, TRUE, FALSE, NULL);
	Start([&]() { Open(); WaitForSingleObject(t_done, 20000); CloseClipboard(); });
	WaitUntil(m_is_open);
	DWORD t_start = GetTickCount();
	EXPECT_FALSE(Copy(L"second"));
	DWORD t_time = GetTickCount() - t_start;
	EXPECT_GE(t_time, 500u);
	EXPECT_LT(t_time, 3000u);
	SetEvent(t_done);
	Finish();
	CloseHandle(t_done);

	EXPECT_TRUE(m_clipboard->PushUpdates());
	EXPECT_EQ(Text(L"second", true), OtherReads(CF_UNICODETEXT));
}

// What only this engine can read (a copied button, for example) is not in the item.
// It still tells whether another program has copied something since.
TEST_F(w32_clipboard, is_owned_when_nothing_can_be_read_by_others)
{
	if (!IsWanted())
		return;

	OtherCopies(CF_UNICODETEXT, Text(L"before", true));

	m_clipboard->Clear();
	{
		MCAutoRefcounted<MCRawClipboardItem> t_item = m_clipboard->CreateNewItem();
		ASSERT_TRUE(t_item != NULL);
		ASSERT_TRUE(m_clipboard->AddItem(t_item));
	}
	ASSERT_TRUE(m_clipboard->PushUpdates());
	EXPECT_TRUE(m_clipboard->IsOwned());
	EXPECT_EQ(kNothing, OtherReads(CF_UNICODETEXT));
	EXPECT_TRUE(m_clipboard->IsOwned());

	OtherCopies(CF_UNICODETEXT, Text(L"after", true));
	EXPECT_FALSE(m_clipboard->IsOwned());
}

#endif
