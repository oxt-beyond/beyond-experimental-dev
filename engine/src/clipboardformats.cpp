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

#include "prefix.h"

#include "clipboardformats.h"

#include "imagebitmap.h"

#include "foundation-auto.h"

#include <ctype.h>
#include <string.h>

////////////////////////////////////////////////////////////////////////////////

namespace
{

// Some of the bytes of what is read
struct Part
{
	const byte_t *bytes;
	size_t length;

	Part(const byte_t *p_bytes, size_t p_length)
		: bytes(p_bytes), length(p_length)
	{
	}

	explicit Part(MCDataRef p_data)
		: bytes(MCDataGetBytePtr(p_data)), length(MCDataGetLength(p_data))
	{
	}

	// Its bytes from p_from on, and its first ones, as far as they are there
	Part From(size_t p_from) const
	{
		p_from = MCMin(p_from, length);
		return Part(bytes + p_from, length - p_from);
	}

	Part First(size_t p_length) const
	{
		return Part(bytes, MCMin(p_length, length));
	}

	bool BeginsWith(const char *p_text) const
	{
		size_t t_length = strlen(p_text);
		return length >= t_length && memcmp(bytes, p_text, t_length) == 0;
	}

	// (of letters of ASCII, whatever their case)
	bool Is(const char *p_text) const
	{
		size_t i = 0;
		while (i < length && p_text[i] != 0 && tolower(bytes[i]) == tolower((byte_t)p_text[i]))
			i++;
		return i == length && p_text[i] == 0;
	}

	// The number that p_size bytes at p_offset make, the lowest first, or 0 if
	// they are not all there
	uint32_t Number(size_t p_offset, size_t p_size = 4) const
	{
		uint32_t t_number = 0;
		if (p_offset <= length && length - p_offset >= p_size)
			for (size_t i = p_size; i > 0; i--)
				t_number = t_number << 8 | bytes[p_offset + i - 1];
		return t_number;
	}

	bool Copy(MCDataRef& r_data) const
	{
		return MCDataCreateWithBytes(bytes, length, r_data);
	}

	bool CopyAsString(MCStringRef& r_string) const
	{
		return MCStringCreateWithBytes(bytes, length, kMCStringEncodingUTF8, false, r_string);
	}
};

bool Append(MCDataRef x_data, const Part& p_part)
{
	return p_part.length <= UINDEX_MAX && MCDataAppendBytes(x_data, p_part.bytes, p_part.length);
}

bool Append(MCDataRef x_data, const char *p_text)
{
	return MCDataAppendBytes(x_data, (const byte_t *)p_text, strlen(p_text));
}

void WriteNumber(byte_t *p_to, uint32_t p_number, size_t p_size = 4)
{
	for (size_t i = 0; i < p_size; i++, p_number >>= 8)
		p_to[i] = p_number & 0xFF;
}

// Calls p_do(line) for each line that is not empty, until one returns false
template <typename Do>
bool ForEachLine(MCStringRef p_lines, Do p_do)
{
	uindex_t t_length = MCStringGetLength(p_lines);
	for (uindex_t t_start = 0; t_start < t_length;)
	{
		uindex_t t_end;
		if (!MCStringFirstIndexOfChar(p_lines, '\n', t_start, kMCStringOptionCompareExact, t_end))
			t_end = t_length;
		if (t_end > t_start)
		{
			MCAutoStringRef t_line;
			if (!MCStringCopySubstring(p_lines, MCRangeMakeMinMax(t_start, t_end), &t_line) || !p_do(*t_line))
				return false;
		}
		t_start = t_end + 1;
	}
	return true;
}

// The same for bytes, where a line ends with a CR, an LF, or both
template <typename Do>
bool ForEachLine(Part p_lines, Do p_do)
{
	while (p_lines.length > 0)
	{
		size_t t_end = 0;
		while (t_end < p_lines.length && p_lines.bytes[t_end] != '\r' && p_lines.bytes[t_end] != '\n')
			t_end++;
		if (t_end > 0 && !p_do(p_lines.First(t_end)))
			return false;
		p_lines = p_lines.From(t_end + 1);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////

const char kFileScheme[] = "file://";

// "file:///a%20b" for "/a b"
bool AppendFileURL(MCDataRef x_data, MCStringRef p_file)
{
	MCAutoStringRefAsUTF8String t_path;
	if (!t_path.Lock(p_file))
		return false;

	MCAutoByteArray t_url;
	if (!t_url.New(3 * t_path.Size() + 1))
		return false;
	byte_t *t_to = t_url.Bytes();
	for (uindex_t i = 0; i < t_path.Size(); i++)
	{
		byte_t t_byte = (*t_path)[i];
		if ((t_byte >= 'a' && t_byte <= 'z') || (t_byte >= 'A' && t_byte <= 'Z')
			|| (t_byte >= '0' && t_byte <= '9') || (t_byte != 0 && strchr("/-._*", t_byte) != nullptr))
			*t_to++ = t_byte;
		else
		{
			static const char kDigits[] = "0123456789ABCDEF";
			*t_to++ = '%';
			*t_to++ = kDigits[t_byte >> 4];
			*t_to++ = kDigits[t_byte & 15];
		}
	}

	return Append(x_data, kFileScheme) && Append(x_data, Part(t_url.Bytes(), t_to - t_url.Bytes()));
}

int HexDigit(byte_t p_char)
{
	if (p_char >= '0' && p_char <= '9')
		return p_char - '0';
	p_char |= 0x20;
	return p_char >= 'a' && p_char <= 'f' ? p_char - 'a' + 10 : -1;
}

// The bytes that a URI stands for. A "%" with no number behind it is one, as some
// programs do not encode it.
bool DecodeURI(const Part& p_uri, MCDataRef& r_bytes)
{
	MCAutoByteArray t_bytes;
	if (!t_bytes.New(p_uri.length + 1))
		return false;
	byte_t *t_to = t_bytes.Bytes();
	for (size_t i = 0; i < p_uri.length; i++)
	{
		int t_high = -1, t_low = -1;
		if (p_uri.bytes[i] == '%' && p_uri.length - i > 2)
		{
			t_high = HexDigit(p_uri.bytes[i + 1]);
			t_low = HexDigit(p_uri.bytes[i + 2]);
		}
		if (t_high != -1 && t_low != -1)
		{
			*t_to++ = t_high << 4 | t_low;
			i += 2;
		}
		else
			*t_to++ = p_uri.bytes[i];
	}
	t_bytes.Shrink(t_to - t_bytes.Bytes());
	return t_bytes.CreateDataAndRelease(r_bytes);
}

} // namespace

////////////////////////////////////////////////////////////////////////////////

bool MCClipboardFilesToURIList(MCStringRef p_files, MCDataRef& r_data)
{
	MCAutoDataRef t_data;
	if (!MCDataCreateMutable(0, &t_data)
		|| !ForEachLine(p_files, [&](MCStringRef p_file)
			{
				// The name of the computer may stand between the slashes, but
				// hardly any program writes it, and some do not expect it
				return AppendFileURL(*t_data, p_file) && Append(*t_data, "\r\n");
			}))
		return false;
	return MCDataCopy(*t_data, r_data);
}

bool MCClipboardFilesFromURIList(MCDataRef p_data, MCStringRef& r_files)
{
	MCAutoListRef t_files;
	if (!MCListCreateMutable('\n', &t_files)
		|| !ForEachLine(Part(p_data), [&](const Part& p_uri)
			{
				if (p_uri.bytes[0] == '#') // a comment
					return true;

				MCAutoDataRef t_bytes;
				if (!DecodeURI(p_uri, &t_bytes))
					return false;
				Part t_path(*t_bytes);

				// The path starts at the slash behind the computer's name,
				// which is mostly empty. With no slash there is no path.
				if (t_path.BeginsWith(kFileScheme))
				{
					t_path = t_path.From(strlen(kFileScheme));
					while (t_path.length > 0 && t_path.bytes[0] != '/')
						t_path = t_path.From(1);
					if (t_path.length == 0)
						return true;
				}

				MCAutoStringRef t_file;
				return t_path.CopyAsString(&t_file) && MCListAppend(*t_files, *t_file);
			}))
		return false;
	return MCListCopyAsString(*t_files, r_files);
}

bool MCClipboardURIListToCopiedFiles(MCDataRef p_data, MCDataRef& r_data)
{
	// "copy" and each URI on a line of its own, with a NUL at the end
	MCAutoDataRef t_data;
	if (!MCDataCreateMutable(0, &t_data) || !Append(*t_data, "copy")
		|| !ForEachLine(Part(p_data), [&](const Part& p_uri)
			{
				return Append(*t_data, "\n") && Append(*t_data, p_uri);
			})
		|| !MCDataAppendByte(*t_data, 0))
		return false;
	return MCDataCopy(*t_data, r_data);
}

bool MCClipboardFileToURL(MCStringRef p_file, MCDataRef& r_data)
{
	MCAutoDataRef t_data;
	return MCDataCreateMutable(0, &t_data) && AppendFileURL(*t_data, p_file) && MCDataCopy(*t_data, r_data);
}

bool MCClipboardFileFromURL(MCDataRef p_data, MCStringRef& r_file)
{
	Part t_url(p_data);
	if (!t_url.BeginsWith(kFileScheme))
		return t_url.CopyAsString(r_file);

	MCAutoDataRef t_path;
	return DecodeURI(t_url.From(strlen(kFileScheme)), &t_path) && Part(*t_path).CopyAsString(r_file);
}

////////////////////////////////////////////////////////////////////////////////

// The structure DROPFILES: where the paths start in it, a point (x and y),
// whether that is outside the window's contents, and whether the paths are
// UTF-16. Each path ends with a NUL, and another one ends the list.
static const size_t kDropFilesSize = 20;
static const size_t kDropFilesIsUTF16 = 16;

bool MCClipboardFilesToDropFiles(MCStringRef p_files, MCDataRef& r_data)
{
	MCAutoStringRef t_paths;
	if (!MCStringCreateMutable(0, &t_paths)
		|| !ForEachLine(p_files, [&](MCStringRef p_file)
			{
				// (Only its slashes are changed: as a native path, a long one
				// would get the prefix "\\?\", which other programs do not
				// expect, and one that is native already would be turned round)
				MCAutoStringRef t_path;
				return MCStringMutableCopy(p_file, &t_path)
					&& MCStringFindAndReplaceChar(*t_path, '/', '\\', kMCStringOptionCompareExact)
					&& MCStringAppend(*t_paths, *t_path) && MCStringAppendChar(*t_paths, 0);
			}))
		return false;

	// (A list without a path has both of the NULs, too)
	if ((MCStringIsEmpty(*t_paths) && !MCStringAppendChar(*t_paths, 0)) || !MCStringAppendChar(*t_paths, 0))
		return false;

	byte_t t_header[kDropFilesSize] = { 0 };
	WriteNumber(t_header, kDropFilesSize);
	WriteNumber(t_header + kDropFilesIsUTF16, 1);

	MCAutoDataRef t_encoded, t_data;
	return MCStringEncode(*t_paths, kMCStringEncodingUTF16LE, false, &t_encoded)
		&& MCDataCreateMutable(0, &t_data)
		&& Append(*t_data, Part(t_header, sizeof(t_header)))
		&& MCDataAppend(*t_data, *t_encoded)
		&& MCDataCopy(*t_data, r_data);
}

bool MCClipboardFilesFromDropFiles(MCDataRef p_data, MCStringRef& r_files)
{
	Part t_data(p_data);
	bool t_is_utf16 = t_data.Number(kDropFilesIsUTF16) != 0;
	size_t t_unit = t_is_utf16 ? 2 : 1;

	// (Without a whole structure there is no list)
	Part t_paths = t_data.From(t_data.length < kDropFilesSize ? t_data.length : t_data.Number(0));

	MCAutoListRef t_files;
	if (!MCListCreateMutable('\n', &t_files))
		return false;
	for (;;)
	{
		size_t t_length = 0;
		while (t_paths.length - t_length >= t_unit && t_paths.Number(t_length, t_unit) != 0)
			t_length += t_unit;
		if (t_length == 0)
			break;

		MCAutoStringRef t_file;
		if (!MCStringCreateWithBytes(t_paths.bytes, t_length, t_is_utf16 ? kMCStringEncodingUTF16LE : kMCStringEncodingNative, false, &t_file)
			|| !MCListAppend(*t_files, *t_file))
			return false;
		t_paths = t_paths.From(t_length + t_unit);
	}
	return MCListCopyAsString(*t_files, r_files);
}

////////////////////////////////////////////////////////////////////////////////

bool MCClipboardHTMLToWindows(MCDataRef p_html, MCDataRef& r_data)
{
	// Each number is where something starts or ends, in bytes from the start of
	// the whole, with ten digits
	static const char kHeader[] = "Version:0.9\r\nStartHTML:%010u\r\nEndHTML:%010u\r\nStartFragment:%010u\r\nEndFragment:%010u\r\n";
	static const char kBefore[] = "<html><body><!--StartFragment -->";
	static const char kAfter[] = "<!--EndFragment --></body></html>";

	uint32_t t_start = strlen(kHeader) + 4 * (10 - strlen("%010u"));
	uint32_t t_start_fragment = t_start + strlen(kBefore);
	uint32_t t_end_fragment = t_start_fragment + MCDataGetLength(p_html);
	uint32_t t_end = t_end_fragment + strlen(kAfter);

	char t_header[sizeof(kHeader) + 4 * 10];
	snprintf(t_header, sizeof(t_header), kHeader, t_start, t_end, t_start_fragment, t_end_fragment);

	MCAutoDataRef t_data;
	return MCDataCreateMutable(0, &t_data)
		&& Append(*t_data, t_header) && Append(*t_data, kBefore)
		&& MCDataAppend(*t_data, p_html) && Append(*t_data, kAfter)
		&& MCDataCopy(*t_data, r_data);
}

// The number in p_text. False if there is none, or a negative one, which stands
// for something that is not there.
static bool ReadOffset(Part p_text, size_t& r_offset)
{
	while (p_text.length > 0 && p_text.bytes[0] == ' ')
		p_text = p_text.From(1);

	uint64_t t_offset = 0;
	size_t i = 0;
	for (; i < p_text.length && p_text.bytes[i] >= '0' && p_text.bytes[i] <= '9'; i++)
		t_offset = MCMin(t_offset * 10 + (p_text.bytes[i] - '0'), uint64_t(UINDEX_MAX));
	r_offset = t_offset;
	return i > 0;
}

bool MCClipboardHTMLFromWindows(MCDataRef p_data, MCDataRef& r_html)
{
	// The page first, and what was copied of it if there is no page around it
	static const struct { const char *start, *end; } kParts[] =
	{
		{ "StartHTML", "EndHTML" },
		{ "StartFragment", "EndFragment" },
	};
	size_t t_starts[2], t_ends[2];
	bool t_has_start[2] = { false, false }, t_has_end[2] = { false, false };

	// Before them comes the header, lines with a name, a colon and a value
	Part t_data(p_data);
	Part t_rest = t_data;
	for (;;)
	{
		size_t t_colon = 0;
		while (t_colon < t_rest.length && strchr(":\r\n<", t_rest.bytes[t_colon]) == nullptr)
			t_colon++;
		size_t t_end = t_colon;
		while (t_end < t_rest.length && t_rest.bytes[t_end] != '\r' && t_rest.bytes[t_end] != '\n')
			t_end++;
		if (t_end == t_rest.length || t_rest.bytes[t_colon] != ':')
			break;

		Part t_name = t_rest.First(t_colon);
		Part t_value = t_rest.First(t_end).From(t_colon + 1);
		for (int i = 0; i < 2; i++)
			if (t_name.Is(kParts[i].start))
				t_has_start[i] = ReadOffset(t_value, t_starts[i]);
			else if (t_name.Is(kParts[i].end))
				t_has_end[i] = ReadOffset(t_value, t_ends[i]);

		t_rest = t_rest.From(t_end + (t_rest.From(t_end).BeginsWith("\r\n") ? 2 : 1));
	}

	for (int i = 0; i < 2; i++)
		if (t_has_start[i] && t_has_end[i] && t_starts[i] < MCMin(t_ends[i], t_data.length))
			return t_data.First(t_ends[i]).From(t_starts[i]).Copy(r_html);

	// A header that says nothing of use is followed by the page all the same
	while (t_rest.length > 0 && t_rest.bytes[t_rest.length - 1] == 0)
		t_rest = t_rest.First(t_rest.length - 1);
	return t_rest.Copy(r_html);
}

bool MCClipboardHTMLToUTF8(MCDataRef p_html, MCDataRef& r_html)
{
	// UTF-16 starts with a byte order mark, or is known by the zero byte of its
	// first character, which UTF-8 never has. (Chromium drags it so, and Firefox
	// did for years.)
	Part t_html(p_html);
	uint32_t t_first = t_html.Number(0, 2);
	bool t_is_marked = t_first == 0xFEFF || t_first == 0xFFFE;
	MCStringEncoding t_encoding;
	if (t_html.length < 2)
		return MCDataCopy(p_html, r_html);
	else if (t_first == 0xFEFF || (t_first != 0 && t_first < 0x100))
		t_encoding = kMCStringEncodingUTF16LE;
	else if (t_first == 0xFFFE || (t_first != 0 && (t_first & 0xFF) == 0))
		t_encoding = kMCStringEncodingUTF16BE;
	else
		return MCDataCopy(p_html, r_html);

	if (t_is_marked)
		t_html = t_html.From(2);
	MCAutoStringRef t_string;
	return MCStringCreateWithBytes(t_html.bytes, t_html.length & ~size_t(1), t_encoding, false, &t_string)
		&& MCStringEncode(*t_string, kMCStringEncodingUTF8, false, r_html);
}

////////////////////////////////////////////////////////////////////////////////

// A BMP file starts with "BM", its size, four bytes that nothing uses and where
// its pixels are
static const size_t kFileHeaderSize = 14;
static const size_t kFileHeaderPixels = 10;

// Behind that, or on the clipboard without it, comes the bitmap: a header, which
// starts with its own size (40 bytes, or more of them with more in it; 12 in
// OS/2's), and has the masks of the colours if it is large enough
static const uint32_t kOS2HeaderSize = 12;
static const uint32_t kInfoHeaderSize = 40;
static const uint32_t kHeaderSizeWithMasks = 52;
static const uint32_t kV5HeaderSize = 124;

enum
{
	kHeaderWidth = 4,
	kHeaderHeight = 8,
	kHeaderPlanes = 12,
	kHeaderBits = 14,
	kHeaderCompression = 16,
	kHeaderColourCount = 32,
	kHeaderMasks = 40,
	kHeaderColourSpace = 56,
};

static const uint32_t kCompressionBitfields = 3;
static const uint32_t kCompressionAlphaBitfields = 6;

// What is between a bitmap's header and its pixels: the masks, if they are not in
// the header, and the colours of the palette. False if it is no bitmap.
static bool ReadBitmapHeader(const Part& p_bitmap, size_t& r_header_size, size_t& r_table_size)
{
	r_header_size = p_bitmap.Number(0);
	uint64_t t_table_size = 0;
	if (r_header_size == kOS2HeaderSize)
	{
		uint32_t t_bits = p_bitmap.Number(10, 2);
		if (t_bits <= 8)
			t_table_size = 3 << t_bits;
	}
	else if (r_header_size >= kInfoHeaderSize)
	{
		uint32_t t_bits = p_bitmap.Number(kHeaderBits, 2);
		uint32_t t_compression = p_bitmap.Number(kHeaderCompression);
		uint32_t t_colours = p_bitmap.Number(kHeaderColourCount);
		if (t_colours == 0 && t_bits <= 8)
			t_colours = 1 << t_bits;
		t_table_size = uint64_t(t_colours) * 4;
		if (r_header_size < kHeaderSizeWithMasks)
			t_table_size += t_compression == kCompressionBitfields ? 12 : t_compression == kCompressionAlphaBitfields ? 16 : 0;
	}
	else
		return false;

	r_table_size = t_table_size;
	return r_header_size <= p_bitmap.length && t_table_size <= p_bitmap.length - r_header_size;
}

bool MCClipboardBitmapFromBMP(MCDataRef p_bmp, MCDataRef& r_data)
{
	Part t_bmp(p_bmp);
	if (!t_bmp.BeginsWith("BM") || t_bmp.length < kFileHeaderSize)
		return false;
	return t_bmp.From(kFileHeaderSize).Copy(r_data);
}

bool MCClipboardBitmapToBMP(MCDataRef p_data, MCDataRef& r_bmp)
{
	Part t_bitmap(p_data);
	size_t t_header_size, t_table_size;
	if (!ReadBitmapHeader(t_bitmap, t_header_size, t_table_size) || t_bitmap.length > UINDEX_MAX - kFileHeaderSize)
		return false;

	// Windows writes the masks once more behind a header that has them. Read as
	// pixels they move the picture, so they are left out.
	Part t_pixels = t_bitmap.From(t_header_size);
	if (t_header_size >= kHeaderSizeWithMasks && t_bitmap.Number(kHeaderCompression) == kCompressionBitfields
		&& t_pixels.length >= 12 && memcmp(t_pixels.bytes, t_bitmap.bytes + kHeaderMasks, 12) == 0)
		t_pixels = t_pixels.From(12);

	byte_t t_header[kFileHeaderSize] = { 'B', 'M' };
	WriteNumber(t_header + 2, kFileHeaderSize + t_header_size + t_pixels.length);
	WriteNumber(t_header + kFileHeaderPixels, kFileHeaderSize + t_header_size + t_table_size);

	MCAutoDataRef t_bmp;
	return MCDataCreateMutable(0, &t_bmp)
		&& Append(*t_bmp, Part(t_header, sizeof(t_header)))
		&& Append(*t_bmp, t_bitmap.First(t_header_size)) && Append(*t_bmp, t_pixels)
		&& MCDataCopy(*t_bmp, r_bmp);
}

bool MCClipboardBitmapFromImage(const MCImageBitmap *p_image, MCDataRef& r_data)
{
	uint64_t t_size = kV5HeaderSize + uint64_t(p_image->width) * p_image->height * 4;
	MCAutoByteArray t_bitmap;
	if (t_size > UINDEX_MAX || !t_bitmap.New(t_size))
		return false;

	byte_t *t_to = t_bitmap.Bytes();
	memset(t_to, 0, kV5HeaderSize);
	WriteNumber(t_to, kV5HeaderSize);
	WriteNumber(t_to + kHeaderWidth, p_image->width);
	WriteNumber(t_to + kHeaderHeight, p_image->height);
	WriteNumber(t_to + kHeaderPlanes, 1, 2);
	WriteNumber(t_to + kHeaderBits, 32, 2);
	WriteNumber(t_to + kHeaderMasks, 0x00FF0000);
	WriteNumber(t_to + kHeaderMasks + 4, 0x0000FF00);
	WriteNumber(t_to + kHeaderMasks + 8, 0x000000FF);
	WriteNumber(t_to + kHeaderMasks + 12, 0xFF000000);
	memcpy(t_to + kHeaderColourSpace, " niW", 4); // LCS_WINDOWS_COLOR_SPACE

	// The lowest row comes first
	t_to += kV5HeaderSize;
	for (uint32_t y = p_image->height; y > 0; y--)
	{
		memcpy(t_to, (const byte_t *)p_image->data + size_t(y - 1) * p_image->stride, size_t(p_image->width) * 4);
		t_to += size_t(p_image->width) * 4;
	}
	return t_bitmap.CreateDataAndRelease(r_data);
}

////////////////////////////////////////////////////////////////////////////////
