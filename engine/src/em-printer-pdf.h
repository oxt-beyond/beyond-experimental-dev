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

#ifndef __OXT_EMSCRIPTEN_PRINTER_PDF_H__
#define __OXT_EMSCRIPTEN_PRINTER_PDF_H__

#include <string>
#include <vector>

/* A PDF whose pages are pictures: each page is an image (8-bit RGB,
 * compressed with zlib) over the whole page, and the links, anchors and
 * bookmarks made on it. Its coordinates are points from the page's bottom
 * left. The writer keeps the file in memory until Close() writes it, so
 * printing that is cancelled or fails leaves no file (and sends no
 * download). */
class OXTEmscriptenPDFWriter
{
public:
	OXTEmscriptenPDFWriter(void);

	/* The number of pages added */
	uint32_t GetPageCount(void) const;

	/* Adds a page: its picture, <p_rgba> (opaque), <p_width> by
	 * <p_height> pixels, on paper <p_width_pt> by <p_height_pt> points */
	bool AddPage(const uint8_t *p_rgba, uint32_t p_width, uint32_t p_height, double p_width_pt, double p_height_pt);

	/* These go on the page that AddPage() adds next. Their texts are
	 * UTF-8. A link goes to a URI, or to the anchor of its name; anchors'
	 * names are compared without case, as by the desktop's PDF printer.
	 * <p_depth> 0 puts a bookmark at the level of the one before it. */
	void AddAnchor(const char *p_name, double p_x, double p_y);
	void AddLink(const char *p_destination, bool p_is_uri, double p_left, double p_bottom, double p_right, double p_top);
	void AddBookmark(const char *p_title, double p_x, double p_y, uint32_t p_depth, bool p_closed);

	/* Writes the file to <p_path>, with the entries of <p_info> (an array,
	 * or nil) in its document information */
	bool Close(OXTStringRef p_path, OXTArrayRef p_info);

private:
	struct Destination
	{
		uint32_t page;
		double x;
		double y;
	};

	struct Anchor
	{
		std::string name;
		Destination destination;
	};

	struct Link
	{
		std::string destination;
		bool is_uri;
		double rect[4];
	};

	struct Bookmark
	{
		std::string title;
		Destination destination;
		uint32_t depth;
		bool closed;
		int32_t parent;
		int32_t prev;
		int32_t next;
		int32_t first;
		int32_t last;
		int32_t count;
		uint32_t object;
	};

	void AppendBytes(const void *p_bytes, size_t p_length);
	void AppendByte(char p_byte);
	void Append(const char *p_text);
	void Append(const std::string &p_text);
	void Appendf(const char *p_format, ...);
	void AppendNumber(double p_number);
	void AppendHex(const void *p_bytes, size_t p_length);
	void AppendTextString(const char *p_utf8);
	void AppendTextString(OXTStringRef p_string);
	void AppendName(const char *p_name);
	void AppendDestination(const Destination &p_destination);

	uint32_t NewObject(void);
	void BeginObject(uint32_t p_object);
	void EndObject(void);

	std::string DestinationName(const char *p_name);
	int32_t CountBookmarks(int32_t p_first);

	size_t GetSize(void) const;

	static bool AppendInfo(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value);

	/* The file, as far as it is written. A long document is a large one: where
	 * there is no memory for the next piece of it, m_failed is set, and the
	 * document is not written. (A std::string would end the engine.) */
	OXTAutoDataRef m_data;
	std::vector<size_t> m_offsets;
	uint32_t m_catalog;
	uint32_t m_page_tree;
	std::vector<uint32_t> m_pages;
	std::vector<std::string> m_destination_names;
	std::vector<Anchor> m_anchors;
	std::vector<Link> m_links;
	std::vector<Bookmark> m_bookmarks;
	uint32_t m_bookmark_depth;
	bool m_failed;
	bool m_has_creation_date;
};

#endif /* ! __OXT_EMSCRIPTEN_PRINTER_PDF_H__ */
