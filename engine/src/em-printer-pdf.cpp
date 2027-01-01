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

/* The PDFs that a web standalone writes (em-printer.cpp): their pages are
 * pictures, with the links, anchors and bookmarks of the page over them. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "osspec.h"

#include "em-printer-pdf.h"

#include "zlib.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <strings.h>
#include <algorithm>

OXTEmscriptenPDFWriter::OXTEmscriptenPDFWriter(void)
	: m_bookmark_depth(1), m_failed(false), m_has_creation_date(false)
{
	m_failed = !OXTDataCreateMutable(0, &m_data);

	/* The comment of bytes above 127 says that the file is binary */
	Append("%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");
	m_catalog = NewObject();
	m_page_tree = NewObject();
}

uint32_t
OXTEmscriptenPDFWriter::GetPageCount(void) const
{
	return uint32_t(m_pages.size());
}

size_t
OXTEmscriptenPDFWriter::GetSize(void) const
{
	return *m_data != nil ? OXTDataGetLength(*m_data) : 0;
}

void
OXTEmscriptenPDFWriter::AppendBytes(const void *p_bytes, size_t p_length)
{
	if (m_failed || p_length == 0)
	{
		return;
	}
	m_failed = p_length > UINDEX_MAX ||
		!OXTDataAppendBytes(*m_data, static_cast<const byte_t *>(p_bytes), uindex_t(p_length));
}

void
OXTEmscriptenPDFWriter::AppendByte(char p_byte)
{
	AppendBytes(&p_byte, 1);
}

void
OXTEmscriptenPDFWriter::Append(const char *p_text)
{
	AppendBytes(p_text, strlen(p_text));
}

void
OXTEmscriptenPDFWriter::Append(const std::string &p_text)
{
	AppendBytes(p_text.data(), p_text.size());
}

void
OXTEmscriptenPDFWriter::Appendf(const char *p_format, ...)
{
	char t_buffer[256];
	va_list t_args;
	va_start(t_args, p_format);
	int t_length = vsnprintf(t_buffer, sizeof(t_buffer), p_format, t_args);
	va_end(t_args);
	if (t_length < 0 || size_t(t_length) >= sizeof(t_buffer))
	{
		m_failed = true;
		return;
	}
	AppendBytes(t_buffer, t_length);
}

/* A PDF number has no exponent: points to a hundredth, with no trailing
 * zeros */
static std::string
OXTEmscriptenPDFNumber(double p_number)
{
	if (!std::isfinite(p_number))
	{
		p_number = 0;
	}
	char t_buffer[64];
	snprintf(t_buffer, sizeof(t_buffer), "%.2f", p_number);
	std::string t_number(t_buffer);
	if (t_number.find('.') != std::string::npos)
	{
		t_number.erase(t_number.find_last_not_of('0') + 1);
		if (t_number.back() == '.')
		{
			t_number.pop_back();
		}
	}
	return t_number == "-0" ? "0" : t_number;
}

void
OXTEmscriptenPDFWriter::AppendNumber(double p_number)
{
	Append(OXTEmscriptenPDFNumber(p_number));
}

/* A string of any bytes, in hexadecimal */
void
OXTEmscriptenPDFWriter::AppendHex(const void *p_bytes, size_t p_length)
{
	static const char s_digits[] = "0123456789ABCDEF";
	const uint8_t *t_bytes = static_cast<const uint8_t *>(p_bytes);
	AppendByte('<');
	for (size_t i = 0; i < p_length; i++)
	{
		AppendByte(s_digits[t_bytes[i] >> 4]);
		AppendByte(s_digits[t_bytes[i] & 15]);
	}
	AppendByte('>');
}

/* The bytes of a text string, for people to read: UTF-16BE after its byte
 * order mark. False if there is no memory for it. */
static bool
OXTEmscriptenPDFText(OXTStringRef p_string, std::string &r_bytes)
{
	r_bytes.clear();
	OXTAutoStringRefAsUTF16String t_chars;
	if (!t_chars.Lock(p_string))
	{
		return false;
	}
	r_bytes.assign("\xFE\xFF", 2);
	for (uindex_t i = 0; i < t_chars.Size(); i++)
	{
		r_bytes.push_back(char(t_chars.Ptr()[i] >> 8));
		r_bytes.push_back(char(t_chars.Ptr()[i] & 0xFF));
	}
	return true;
}

static bool
OXTEmscriptenPDFText(const char *p_utf8, std::string &r_bytes)
{
	r_bytes.clear();
	OXTAutoStringRef t_string;
	return OXTStringCreateWithBytes(reinterpret_cast<const byte_t *>(p_utf8), strlen(p_utf8),
	                               kOXTStringEncodingUTF8, false, &t_string) &&
		OXTEmscriptenPDFText(*t_string, r_bytes);
}

void
OXTEmscriptenPDFWriter::AppendTextString(const char *p_utf8)
{
	std::string t_bytes;
	m_failed = !OXTEmscriptenPDFText(p_utf8, t_bytes) || m_failed;
	AppendHex(t_bytes.data(), t_bytes.size());
}

void
OXTEmscriptenPDFWriter::AppendTextString(OXTStringRef p_string)
{
	std::string t_bytes;
	m_failed = !OXTEmscriptenPDFText(p_string, t_bytes) || m_failed;
	AppendHex(t_bytes.data(), t_bytes.size());
}

/* A name: a byte that is not a regular character is #<hex> */
void
OXTEmscriptenPDFWriter::AppendName(const char *p_name)
{
	AppendByte('/');
	for (const uint8_t *t_char = reinterpret_cast<const uint8_t *>(p_name); *t_char != 0; t_char++)
	{
		if (*t_char > ' ' && *t_char < 127 && strchr("#()<>[]{}/%", *t_char) == nullptr)
		{
			AppendByte(char(*t_char));
		}
		else
		{
			Appendf("#%02X", *t_char);
		}
	}
}

/* A place on a page, where the view goes, at the zoom it had */
void
OXTEmscriptenPDFWriter::AppendDestination(const Destination &p_destination)
{
	Appendf("[%u 0 R /XYZ ", m_pages[p_destination.page]);
	AppendNumber(p_destination.x);
	Append(" ");
	AppendNumber(p_destination.y);
	Append(" null]");
}

uint32_t
OXTEmscriptenPDFWriter::NewObject(void)
{
	m_offsets.push_back(0);
	return uint32_t(m_offsets.size());
}

void
OXTEmscriptenPDFWriter::BeginObject(uint32_t p_object)
{
	m_offsets[p_object - 1] = GetSize();
	Appendf("%u 0 obj\n", p_object);
}

void
OXTEmscriptenPDFWriter::EndObject(void)
{
	Append("endobj\n");
}

/* The bytes of an anchor's name: the first spelling given, of those that
 * differ only in case. A name that is not ASCII is a text string, for the
 * readers that list the anchors. */
std::string
OXTEmscriptenPDFWriter::DestinationName(const char *p_name)
{
	auto t_name = std::find_if(m_destination_names.begin(), m_destination_names.end(), [=](const std::string &p_other) {
		return strcasecmp(p_other.c_str(), p_name) == 0;
	});
	if (t_name == m_destination_names.end())
	{
		t_name = m_destination_names.insert(t_name, p_name);
	}

	if (std::all_of(t_name->begin(), t_name->end(), [](char p_char) { return uint8_t(p_char) < 128; }))
	{
		return *t_name;
	}
	std::string t_bytes;
	m_failed = !OXTEmscriptenPDFText(t_name->c_str(), t_bytes) || m_failed;
	return t_bytes;
}

bool
OXTEmscriptenPDFWriter::AddPage(const uint8_t *p_rgba, uint32_t p_width, uint32_t p_height, double p_width_pt, double p_height_pt)
{
	uint32_t t_image = NewObject();
	uint32_t t_image_length = NewObject();
	uint32_t t_contents = NewObject();
	uint32_t t_page = NewObject();

	/* The picture, a row at a time */
	BeginObject(t_image);
	Appendf("<< /Type /XObject /Subtype /Image /Width %u /Height %u /ColorSpace /DeviceRGB "
	        "/BitsPerComponent 8 /Filter /FlateDecode /Length %u 0 R >>\nstream\n",
	        p_width, p_height, t_image_length);
	size_t t_start = GetSize();

	z_stream t_zip;
	memset(&t_zip, 0, sizeof(t_zip));
	if (deflateInit(&t_zip, Z_DEFAULT_COMPRESSION) != Z_OK)
	{
		return false;
	}
	std::vector<uint8_t> t_row(size_t(p_width) * 3);
	uint8_t t_out[65536];
	int t_status = Z_OK;
	for (uint32_t y = 0; y <= p_height && t_status == Z_OK; y++)
	{
		int t_flush = Z_FINISH;
		if (y < p_height)
		{
			const uint8_t *t_in = p_rgba + size_t(y) * p_width * 4;
			for (uint32_t x = 0; x < p_width; x++)
			{
				t_row[x * 3] = t_in[x * 4];
				t_row[x * 3 + 1] = t_in[x * 4 + 1];
				t_row[x * 3 + 2] = t_in[x * 4 + 2];
			}
			t_zip.next_in = t_row.data();
			t_zip.avail_in = uInt(t_row.size());
			t_flush = Z_NO_FLUSH;
		}
		do
		{
			t_zip.next_out = t_out;
			t_zip.avail_out = sizeof(t_out);
			t_status = deflate(&t_zip, t_flush);
			AppendBytes(t_out, sizeof(t_out) - t_zip.avail_out);
		}
		while (t_status == Z_OK && (t_zip.avail_in > 0 || t_zip.avail_out == 0));
		if (t_flush == Z_NO_FLUSH && t_status == Z_BUF_ERROR)
		{
			/* No progress was possible: the row went in whole */
			t_status = Z_OK;
		}
	}
	deflateEnd(&t_zip);
	if (t_status != Z_STREAM_END)
	{
		return false;
	}
	size_t t_length = GetSize() - t_start;
	Append("\nendstream\n");
	EndObject();

	BeginObject(t_image_length);
	Appendf("%lu\n", (unsigned long)t_length);
	EndObject();

	/* The picture over the whole page */
	std::string t_drawing = "q " + OXTEmscriptenPDFNumber(p_width_pt) + " 0 0 " +
		OXTEmscriptenPDFNumber(p_height_pt) + " 0 0 cm /Im0 Do Q";
	BeginObject(t_contents);
	Appendf("<< /Length %lu >>\nstream\n", (unsigned long)t_drawing.size());
	Append(t_drawing);
	Append("\nendstream\n");
	EndObject();

	/* The page's links */
	std::vector<uint32_t> t_annotations;
	for (const Link &t_link : m_links)
	{
		uint32_t t_annotation = NewObject();
		t_annotations.push_back(t_annotation);
		BeginObject(t_annotation);
		Append("<< /Type /Annot /Subtype /Link /Rect [");
		for (int i = 0; i < 4; i++)
		{
			if (i > 0)
			{
				Append(" ");
			}
			AppendNumber(t_link.rect[i]);
		}
		Append("] /Border [0 0 0] /A << ");
		if (t_link.is_uri)
		{
			Append("/S /URI /URI ");
		}
		else
		{
			Append("/S /GoTo /D ");
		}
		AppendHex(t_link.destination.data(), t_link.destination.size());
		Append(" >> >>\n");
		EndObject();
	}
	m_links.clear();

	BeginObject(t_page);
	Appendf("<< /Type /Page /Parent %u 0 R /MediaBox [0 0 ", m_page_tree);
	AppendNumber(p_width_pt);
	Append(" ");
	AppendNumber(p_height_pt);
	Appendf("] /Resources << /XObject << /Im0 %u 0 R >> >> /Contents %u 0 R", t_image, t_contents);
	if (!t_annotations.empty())
	{
		Append(" /Annots [");
		for (size_t i = 0; i < t_annotations.size(); i++)
		{
			Appendf(i == 0 ? "%u 0 R" : " %u 0 R", t_annotations[i]);
		}
		Append("]");
	}
	Append(" >>\n");
	EndObject();

	m_pages.push_back(t_page);
	return !m_failed;
}

void
OXTEmscriptenPDFWriter::AddAnchor(const char *p_name, double p_x, double p_y)
{
	Anchor t_anchor;
	t_anchor.name = DestinationName(p_name);
	t_anchor.destination.page = uint32_t(m_pages.size());
	t_anchor.destination.x = p_x;
	t_anchor.destination.y = p_y;

	/* An anchor made again moves */
	for (Anchor &t_other : m_anchors)
	{
		if (t_other.name == t_anchor.name)
		{
			t_other = t_anchor;
			return;
		}
	}
	m_anchors.push_back(t_anchor);
}

/* A URI is ASCII: of the characters that are not, each byte is %<hex>, as
 * in a browser's address bar */
static std::string
OXTEmscriptenPDFURI(const char *p_utf8)
{
	static const char s_digits[] = "0123456789ABCDEF";
	std::string t_uri;
	for (const uint8_t *t_char = reinterpret_cast<const uint8_t *>(p_utf8); *t_char != 0; t_char++)
	{
		if (*t_char >= ' ' && *t_char < 127)
		{
			t_uri.push_back(char(*t_char));
		}
		else
		{
			t_uri.push_back('%');
			t_uri.push_back(s_digits[*t_char >> 4]);
			t_uri.push_back(s_digits[*t_char & 15]);
		}
	}
	return t_uri;
}

void
OXTEmscriptenPDFWriter::AddLink(const char *p_destination, bool p_is_uri, double p_left, double p_bottom, double p_right, double p_top)
{
	Link t_link;
	t_link.destination = p_is_uri ? OXTEmscriptenPDFURI(p_destination) : DestinationName(p_destination);
	t_link.is_uri = p_is_uri;
	t_link.rect[0] = p_left;
	t_link.rect[1] = p_bottom;
	t_link.rect[2] = p_right;
	t_link.rect[3] = p_top;
	m_links.push_back(t_link);
}

/* A bookmark is a child of the one before it, if it is one level deeper,
 * or else the next of the last one at its level: a level more than one
 * deeper than the one before is one deeper */
void
OXTEmscriptenPDFWriter::AddBookmark(const char *p_title, double p_x, double p_y, uint32_t p_depth, bool p_closed)
{
	if (p_depth == 0)
	{
		p_depth = m_bookmark_depth;
	}
	if (m_bookmarks.empty())
	{
		p_depth = 1;
	}
	else
	{
		p_depth = std::min(p_depth, m_bookmarks.back().depth + 1);
	}
	m_bookmark_depth = p_depth;

	Bookmark t_bookmark;
	t_bookmark.title = p_title;
	t_bookmark.destination.page = uint32_t(m_pages.size());
	t_bookmark.destination.x = p_x;
	t_bookmark.destination.y = p_y;
	t_bookmark.depth = p_depth;
	t_bookmark.closed = p_closed;
	t_bookmark.parent = -1;
	t_bookmark.prev = -1;
	t_bookmark.next = -1;
	t_bookmark.first = -1;
	t_bookmark.last = -1;
	t_bookmark.count = 0;
	t_bookmark.object = 0;

	int32_t t_index = int32_t(m_bookmarks.size());
	if (t_index > 0)
	{
		int32_t t_before = t_index - 1;
		while (m_bookmarks[t_before].depth > p_depth)
		{
			t_before = m_bookmarks[t_before].parent;
		}
		if (m_bookmarks[t_before].depth == p_depth)
		{
			m_bookmarks[t_before].next = t_index;
			t_bookmark.prev = t_before;
			t_bookmark.parent = m_bookmarks[t_before].parent;
			if (t_bookmark.parent != -1)
			{
				m_bookmarks[t_bookmark.parent].last = t_index;
			}
		}
		else
		{
			m_bookmarks[t_before].first = t_index;
			m_bookmarks[t_before].last = t_index;
			t_bookmark.parent = t_before;
		}
	}
	m_bookmarks.push_back(t_bookmark);
}

/* The number of bookmarks shown in the list that starts at <p_first>,
 * with those of the open ones' lists: a bookmark's count is that of its
 * list, negative if it is closed */
int32_t
OXTEmscriptenPDFWriter::CountBookmarks(int32_t p_first)
{
	int32_t t_shown = 0;
	for (int32_t t_index = p_first; t_index != -1; t_index = m_bookmarks[t_index].next)
	{
		t_shown += 1;
		if (m_bookmarks[t_index].first != -1)
		{
			int32_t t_children = CountBookmarks(m_bookmarks[t_index].first);
			m_bookmarks[t_index].count = m_bookmarks[t_index].closed ? -t_children : t_children;
			if (!m_bookmarks[t_index].closed)
			{
				t_shown += t_children;
			}
		}
	}
	return t_shown;
}

/* An entry of the document information: the keys that a PDF reader knows
 * as it spells them */
bool
OXTEmscriptenPDFWriter::AppendInfo(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	static const char *s_known_keys[] = {"Title", "Author", "Subject", "Keywords", "Creator", "Producer", "CreationDate"};
	OXTEmscriptenPDFWriter *self = static_cast<OXTEmscriptenPDFWriter *>(p_context);

	OXTStringRef t_value;
	if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeName)
	{
		t_value = OXTNameGetString(static_cast<OXTNameRef>(p_value));
	}
	else if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeString)
	{
		t_value = static_cast<OXTStringRef>(p_value);
	}
	else
	{
		return true;
	}

	char *t_key = nullptr;
	if (!OXTStringConvertToUTF8String(OXTNameGetString(p_key), t_key))
	{
		self->m_failed = true;
		return true;
	}

	const char *t_name = t_key;
	for (const char *t_known : s_known_keys)
	{
		if (strcasecmp(t_name, t_known) == 0)
		{
			t_name = t_known;
			break;
		}
	}
	if (strcmp(t_name, "CreationDate") == 0)
	{
		self->m_has_creation_date = true;
	}

	self->Append(" ");
	self->AppendName(t_name);
	self->Append(" ");
	self->AppendTextString(t_value);
	OXTMemoryDeleteArray(t_key);
	return true;
}

bool
OXTEmscriptenPDFWriter::Close(OXTStringRef p_path, OXTArrayRef p_info)
{
	/* The anchors, by name in the order of their bytes */
	uint32_t t_names = 0;
	if (!m_anchors.empty())
	{
		std::sort(m_anchors.begin(), m_anchors.end(), [](const Anchor &a, const Anchor &b) {
			return a.name < b.name;
		});
		t_names = NewObject();
		BeginObject(t_names);
		Append("<< /Names [");
		for (const Anchor &t_anchor : m_anchors)
		{
			Append("\n");
			AppendHex(t_anchor.name.data(), t_anchor.name.size());
			Append(" ");
			AppendDestination(t_anchor.destination);
		}
		Append("\n] >>\n");
		EndObject();
	}

	/* The bookmarks */
	uint32_t t_outlines = 0;
	if (!m_bookmarks.empty())
	{
		int32_t t_shown = CountBookmarks(0);
		t_outlines = NewObject();
		for (Bookmark &t_bookmark : m_bookmarks)
		{
			t_bookmark.object = NewObject();
		}
		int32_t t_last = 0;
		while (m_bookmarks[t_last].next != -1)
		{
			t_last = m_bookmarks[t_last].next;
		}
		BeginObject(t_outlines);
		Appendf("<< /Type /Outlines /First %u 0 R /Last %u 0 R /Count %d >>\n",
		        m_bookmarks[0].object, m_bookmarks[t_last].object, t_shown);
		EndObject();
		for (const Bookmark &t_bookmark : m_bookmarks)
		{
			BeginObject(t_bookmark.object);
			Append("<< /Title ");
			AppendTextString(t_bookmark.title.c_str());
			Appendf(" /Parent %u 0 R", t_bookmark.parent == -1 ? t_outlines : m_bookmarks[t_bookmark.parent].object);
			if (t_bookmark.prev != -1)
			{
				Appendf(" /Prev %u 0 R", m_bookmarks[t_bookmark.prev].object);
			}
			if (t_bookmark.next != -1)
			{
				Appendf(" /Next %u 0 R", m_bookmarks[t_bookmark.next].object);
			}
			if (t_bookmark.first != -1)
			{
				Appendf(" /First %u 0 R /Last %u 0 R /Count %d", m_bookmarks[t_bookmark.first].object,
				        m_bookmarks[t_bookmark.last].object, t_bookmark.count);
			}
			Append(" /Dest ");
			AppendDestination(t_bookmark.destination);
			Append(" >>\n");
			EndObject();
		}
	}

	BeginObject(m_page_tree);
	Append("<< /Type /Pages /Kids [");
	for (size_t i = 0; i < m_pages.size(); i++)
	{
		Appendf(i == 0 ? "%u 0 R" : " %u 0 R", m_pages[i]);
	}
	Appendf("] /Count %lu >>\n", (unsigned long)m_pages.size());
	EndObject();

	BeginObject(m_catalog);
	Appendf("<< /Type /Catalog /Pages %u 0 R", m_page_tree);
	if (t_names != 0)
	{
		Appendf(" /Names << /Dests %u 0 R >>", t_names);
	}
	if (t_outlines != 0)
	{
		Appendf(" /Outlines %u 0 R /PageMode /UseOutlines", t_outlines);
	}
	Append(" >>\n");
	EndObject();

	uint32_t t_info = NewObject();
	BeginObject(t_info);
	Append("<<");
	if (p_info != nil)
	{
		OXTArrayApply(p_info, AppendInfo, this);
	}
	if (!m_has_creation_date)
	{
		time_t t_now = time(nullptr);
		struct tm t_time;
		gmtime_r(&t_now, &t_time);
		Appendf(" /CreationDate (D:%04d%02d%02d%02d%02d%02dZ)", t_time.tm_year + 1900, t_time.tm_mon + 1,
		        t_time.tm_mday, t_time.tm_hour, t_time.tm_min, t_time.tm_sec);
	}
	Append(" >>\n");
	EndObject();

	/* The cross-reference table: each entry is 20 bytes */
	size_t t_xref = GetSize();
	Appendf("xref\n0 %lu\n", (unsigned long)m_offsets.size() + 1);
	Append("0000000000 65535 f \n");
	for (size_t t_offset : m_offsets)
	{
		Appendf("%010lu 00000 n \n", (unsigned long)t_offset);
	}
	Appendf("trailer\n<< /Size %lu /Root %u 0 R /Info %u 0 R >>\nstartxref\n%lu\n%%%%EOF\n",
	        (unsigned long)m_offsets.size() + 1, m_catalog, t_info, (unsigned long)t_xref);

	if (m_failed)
	{
		return false;
	}

	IO_handle t_stream = OXTS_open(p_path, kOXTOpenFileModeWrite, False, False, 0);
	if (t_stream == nil)
	{
		return false;
	}
	bool t_written = IO_write(OXTDataGetBytePtr(*m_data), 1, OXTDataGetLength(*m_data), t_stream) == IO_NORMAL;
	OXTS_close(t_stream);
	return t_written;
}
