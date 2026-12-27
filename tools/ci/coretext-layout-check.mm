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

// The text of a PDF that is printed on macOS is laid out by
// engine/src/coretextlayout.mm: which glyphs of which fonts there are, and where
// each one stands. This lays out texts of many scripts with it and says what is
// wrong. cairo, which writes the PDF, takes only clusters that go one way and
// that have every glyph; every character has to be in one piece of the text; and
// the glyphs have to stand where CoreText itself draws them. For the last, each
// text is drawn both ways and the dots are counted that are not the same.
//
// tools/ci/tests/test_text_layout.py builds it with that file and nothing else of
// the engine. (engine/test/test_w32_textlayout.cpp is the same for Windows.)

#include "prefix.h"
#include "textlayout.h"

#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>

#include <stdarg.h>
#include <stdio.h>

#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

namespace
{

struct Text
{
	const char *name;
	const char16_t *text;
};

const Text kTexts[] =
{
	{"latin", u"Plain words, 123, office"},
	{"latin with marks", u"e\u0301 a\u0308x V\u0303\u0302 y\u0323\u0301"},
	{"two hebrew words", u"\u05e9\u05dc\u05d5\u05dd \u05e2\u05d5\u05dc\u05dd"},
	{"a hebrew label with a number", u"\u05e9\u05dc\u05d5\u05dd \u05e2\u05d5\u05dc\u05dd 123 \u05d0\u05d1\u05d2"},
	{"hebrew with points and a number", u"\u05e9\u05c1\u05b8\u05dc\u05d5\u05b9\u05dd 12 \u05d1\u05b0\u05bc\u05e8\u05b5\u05d0"},
	{"hebrew and arabic in latin", u"Abc \u05d0\u05d1\u05d2 def \u0645\u0631 123 ghi"},
	{"an arabic label with a number", u"\u0645\u0631\u062d\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645 123 \u0644\u0627"},
	{"arabic with marks", u"\u0645\u064f\u062d\u064e\u0645\u0651\u064e\u062f 12 \u062b\u064f\u0645\u0651\u064e"},
	{"thai", u"\u0e2a\u0e27\u0e31\u0e2a\u0e14\u0e35 \u0e19\u0e49\u0e33 \u0e17\u0e35\u0e48 \u0e1b\u0e31\u0e49\u0e19"},
	{"devanagari", u"\u0928\u092e\u0938\u094d\u0924\u0947 \u0926\u0941\u0928\u093f\u092f\u093e \u0915\u094d\u0937\u093f"},
	{"tamil", u"\u0b95\u0bca \u0ba4\u0bae\u0bbf\u0bb4\u0bcd"},
	{"emoji", u"a\U0001f600b \U0001f44d\U0001f3fd \u2764\ufe0f c"},
	{"a flag at the end", u"x \U0001f1ec\U0001f1e7"},
	{"a joined emoji at the end", u"x \U0001f469\u200d\U0001f4bb"},
	{"chinese and korean", u"\u4f60\u597d a \ud55c\uae00"},
	{"a round bullet", u"\u2022"},
};

// Fonts of every Mac. What one of them has not comes from another font.
const char *kFonts[] = {"Helvetica", "Times New Roman", "Arial", "Thonburi", "Geeza Pro"};

const CGFloat kSize = 64;

////////////////////////////////////////////////////////////////////////////////

struct Span
{
	size_t first, count;
	std::vector<uint16_t> clusters;
	std::vector<MCTextLayoutGlyph> glyphs;
	CTFontRef font;
};

struct Layout
{
	const unichar_t *text;
	std::vector<Span> spans;
};

bool CollectSpan(void *p_context, const MCTextLayoutSpan *p_span)
{
	Layout *t_layout = static_cast<Layout *>(p_context);
	Span t_span;
	t_span.first = size_t(p_span->chars - t_layout->text);
	t_span.count = p_span->char_count;
	t_span.clusters.assign(p_span->clusters, p_span->clusters + p_span->char_count);
	t_span.glyphs.assign(p_span->glyphs, p_span->glyphs + p_span->glyph_count);
	t_span.font = static_cast<CTFontRef>(p_span->font);
	t_layout->spans.push_back(t_span);
	return true;
}

std::string Say(const char *p_format, ...)
{
	char t_text[400];
	va_list t_args;
	va_start(t_args, p_format);
	vsnprintf(t_text, sizeof(t_text), p_format, t_args);
	va_end(t_args);
	return t_text;
}

// What cairo asks of the clusters, as revpdfprinter hands them on
// (custom_printer_clusters_to_cairo_clusters): empty if it takes them
std::string WrongWithClusters(const Span& p_span)
{
	int t_glyph_count = int(p_span.glyphs.size());
	int t_last = -1;
	bool t_up = false, t_down = false;
	for (uint16_t t_cluster : p_span.clusters)
	{
		if (t_cluster >= t_glyph_count)
			return "a cluster has a glyph that is not there";
		if (t_last >= 0 && t_cluster > t_last)
			t_up = true;
		if (t_last >= 0 && t_cluster < t_last)
			t_down = true;
		t_last = t_cluster;
	}
	if (t_up && t_down)
		return "the clusters go both ways";
	if ((t_down ? p_span.clusters.back() : p_span.clusters.front()) != 0)
		return "the first glyph is in no cluster";
	return "";
}

// Each character is in one of the pieces
std::string WrongWithCharacters(const Layout& p_layout, size_t p_length)
{
	std::vector<int> t_times(p_length);
	for (const Span& t_span : p_layout.spans)
	{
		if (t_span.first + t_span.count > p_length)
			return "a piece has more characters than the text";
		for (size_t i = 0; i < t_span.count; i++)
			t_times[t_span.first + i]++;
	}
	for (size_t i = 0; i < p_length; i++)
		if (t_times[i] != 1)
			return Say("character %zu of %zu is in %d of the pieces", i + 1, p_length, t_times[i]);
	return "";
}

////////////////////////////////////////////////////////////////////////////////

// A white picture that text is drawn on in black
class Picture
{
public:
	Picture(size_t p_width, size_t p_height)
		: dots(p_width * p_height, 0xff)
	{
		CGColorSpaceRef t_grey = CGColorSpaceCreateDeviceGray();
		context = CGBitmapContextCreate(dots.data(), p_width, p_height, 8, p_width, t_grey, kCGImageAlphaNone);
		CGColorSpaceRelease(t_grey);
		CGContextSetShouldAntialias(context, false);
		CGContextSetGrayFillColor(context, 0, 1);
		CGContextSetTextMatrix(context, CGAffineTransformIdentity);
	}
	~Picture() { CGContextRelease(context); }
	Picture(const Picture&) = delete;
	Picture& operator=(const Picture&) = delete;

	bool IsDark(size_t p_dot) const { return dots[p_dot] < 0x80; }

	std::vector<uint8_t> dots;
	CGContextRef context;
};

double s_most_unlike = 0;

std::string WrongWithPlaces(const Text& p_text, size_t p_length, CTFontRef p_font, const Layout& p_layout)
{
	size_t t_width = size_t((p_length + 4) * 2 * kSize), t_height = size_t(4 * kSize);
	CGFloat t_left = 2 * kSize, t_baseline = 2 * kSize;

	// By CoreText. (Its places go up from the bottom of the picture.)
	Picture t_drawn(t_width, t_height);
	{
		CFStringRef t_string = CFStringCreateWithCharacters(NULL, reinterpret_cast<const UniChar *>(p_text.text), CFIndex(p_length));
		const void *t_keys[] = {kCTFontAttributeName}, *t_values[] = {p_font};
		CFDictionaryRef t_attributes = CFDictionaryCreate(NULL, t_keys, t_values, 1, &kCFTypeDictionaryKeyCallBacks,
														  &kCFTypeDictionaryValueCallBacks);
		CFAttributedStringRef t_styled = CFAttributedStringCreate(NULL, t_string, t_attributes);
		CTLineRef t_line = CTLineCreateWithAttributedString(t_styled);
		CGContextSetTextPosition(t_drawn.context, t_left, t_baseline);
		CTLineDraw(t_line, t_drawn.context);
		CFRelease(t_line);
		CFRelease(t_styled);
		CFRelease(t_attributes);
		CFRelease(t_string);
	}

	// By the layout: each glyph at its place, and those go down
	Picture t_layout(t_width, t_height);
	for (const Span& t_span : p_layout.spans)
		for (const MCTextLayoutGlyph& t_glyph : t_span.glyphs)
		{
			CGGlyph t_index = CGGlyph(t_glyph.index);
			CGPoint t_place = CGPointMake(t_left + t_glyph.x, t_baseline - t_glyph.y);
			CTFontDrawGlyphs(t_span.font, &t_index, &t_place, 1, t_layout.context);
		}

	size_t t_all = 0, t_unlike = 0;
	for (size_t i = 0; i < t_width * t_height; i++)
	{
		if (t_drawn.IsDark(i))
			t_all++;
		if (t_drawn.IsDark(i) != t_layout.IsDark(i))
			t_unlike++;
	}
	if (t_all == 0)
		return "CoreText draws nothing";
	double t_share = 100.0 * t_unlike / t_all;
	if (t_share > 1)
		return Say("%zu of %zu dots are not where CoreText draws them", t_unlike, t_all);
	if (t_share > s_most_unlike)
		s_most_unlike = t_share;
	return "";
}

}

////////////////////////////////////////////////////////////////////////////////

int main()
{
	int t_layouts = 0, t_wrong = 0;
	@autoreleasepool
	{
		MCTextLayoutInitialize();
		for (const char *t_name : kFonts)
		{
			CFStringRef t_font_name = CFStringCreateWithCString(NULL, t_name, kCFStringEncodingUTF8);
			CTFontRef t_font = CTFontCreateWithName(t_font_name, kSize, NULL);
			CFStringRef t_family = CTFontCopyFamilyName(t_font);
			if (CFStringCompare(t_family, t_font_name, kCFCompareCaseInsensitive) != kCFCompareEqualTo)
			{
				printf("WRONG there is no font %s\n", t_name);
				t_wrong++;
			}
			for (const Text& t_text : kTexts)
			{
				size_t t_length = std::char_traits<char16_t>::length(t_text.text);
				MCFontStruct t_struct = {};
				t_struct.fid = const_cast<void *>(static_cast<const void *>(t_font));

				Layout t_layout;
				t_layout.text = reinterpret_cast<const unichar_t *>(t_text.text);
				std::vector<std::string> t_found;
				// (CoreText finds the direction of a text by itself, so none is needed)
				if (!MCTextLayout(t_layout.text, uint32_t(t_length), &t_struct, false, CollectSpan, &t_layout))
					t_found.push_back("it is not laid out");
				for (const Span& t_span : t_layout.spans)
					t_found.push_back(WrongWithClusters(t_span));
				t_found.push_back(WrongWithCharacters(t_layout, t_length));
				t_found.push_back(WrongWithPlaces(t_text, t_length, t_font, t_layout));

				t_layouts++;
				bool t_right = true;
				for (const std::string& t_what : t_found)
					if (!t_what.empty())
					{
						printf("WRONG %s in %s: %s\n", t_text.name, t_name, t_what.c_str());
						t_right = false;
					}
				if (!t_right)
					t_wrong++;
			}
			CFRelease(t_family);
			CFRelease(t_font);
			CFRelease(t_font_name);
		}
		MCTextLayoutFinalize();
	}
	printf("%d texts laid out, %d wrong, at most %.2f%% of the dots elsewhere in the others\n", t_layouts, t_wrong, s_most_unlike);
	return t_wrong == 0 ? 0 : 1;
}
