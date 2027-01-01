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

#include "revpdfprinter.h"

#include <cairo-pdf.h>
#include <stdlib.h>
#include <stdio.h>
#include <float.h>
#include <math.h>

////////////////////////////////////////////////////////////////////////////////


bool custom_printer_blend_to_cairo_operator(OXTCustomPrinterBlendMode p_blend, cairo_operator_t &r_operator);
bool custom_printer_glyphs_to_cairo_glyphs(const OXTCustomPrinterGlyph *p_cp_glyphs, uint32_t p_glyph_count,  cairo_glyph_t* &r_cairo_glyphs);
bool custom_printer_clusters_to_cairo_clusters(const uint32_t *p_cp_clusters, uint32_t p_count, uint32_t p_glyph_count, cairo_text_cluster_t*& r_clusters, uint32_t& r_cluster_count, bool& r_reverse_clusters);
void init_matrix(cairo_matrix_t &r_matrix, const OXTCustomPrinterTransform &p_transform);

typedef struct
{
	const OXTCustomPrinterImage *m_image;
	uint32_t m_offset;
} image_stream_data;

typedef struct
{
	OXTCustomPrinterBlendMode blend;
	cairo_operator_t op;
} blend_to_op;

static blend_to_op blend_to_op_lt[] =
{
	{kOXTCustomPrinterBlendSrc,			CAIRO_OPERATOR_SOURCE},
	{kOXTCustomPrinterBlendDst,			CAIRO_OPERATOR_DEST},
	{kOXTCustomPrinterBlendSrcOver,		CAIRO_OPERATOR_OVER},
	{kOXTCustomPrinterBlendDstOver,		CAIRO_OPERATOR_DEST_OVER},
	{kOXTCustomPrinterBlendSrcIn,		CAIRO_OPERATOR_IN},
	{kOXTCustomPrinterBlendDstIn,		CAIRO_OPERATOR_DEST_IN},
	{kOXTCustomPrinterBlendSrcOut,		CAIRO_OPERATOR_OUT},
	// (as every LiveCode has printed it. CAIRO_OPERATOR_DEST_OUT would make a picture of the page's
	// text, and for a graphic that nothing shows through not print what the screen has there either)
	{kOXTCustomPrinterBlendDstOut,		CAIRO_OPERATOR_COLOR_DODGE},
	{kOXTCustomPrinterBlendSrcAtop,		CAIRO_OPERATOR_ATOP},
	{kOXTCustomPrinterBlendDstAtop,		CAIRO_OPERATOR_DEST_ATOP},
	{kOXTCustomPrinterBlendXor,			CAIRO_OPERATOR_XOR},
	{kOXTCustomPrinterBlendPlus,			CAIRO_OPERATOR_ADD},
	{kOXTCustomPrinterBlendMultiply,		CAIRO_OPERATOR_MULTIPLY},
	{kOXTCustomPrinterBlendScreen,		CAIRO_OPERATOR_SCREEN},
	{kOXTCustomPrinterBlendOverlay,		CAIRO_OPERATOR_OVERLAY},
	{kOXTCustomPrinterBlendDarken,		CAIRO_OPERATOR_DARKEN},
	{kOXTCustomPrinterBlendLighten,		CAIRO_OPERATOR_LIGHTEN},
	{kOXTCustomPrinterBlendDodge,		CAIRO_OPERATOR_COLOR_DODGE},
	{kOXTCustomPrinterBlendBurn,			CAIRO_OPERATOR_COLOR_BURN},
	{kOXTCustomPrinterBlendHardLight,	CAIRO_OPERATOR_HARD_LIGHT},
	{kOXTCustomPrinterBlendSoftLight,	CAIRO_OPERATOR_SOFT_LIGHT},
	{kOXTCustomPrinterBlendDifference,	CAIRO_OPERATOR_DIFFERENCE},
	{kOXTCustomPrinterBlendExclusion,	CAIRO_OPERATOR_EXCLUSION},
};

// The entries of the document's information that cairo has a name for
static const struct
{
	const char *key;
	cairo_pdf_metadata_t metadata;
}
s_document_info[] =
{
	{"Title", CAIRO_PDF_METADATA_TITLE},
	{"Author", CAIRO_PDF_METADATA_AUTHOR},
	{"Subject", CAIRO_PDF_METADATA_SUBJECT},
	{"Keywords", CAIRO_PDF_METADATA_KEYWORDS},
	{"Creator", CAIRO_PDF_METADATA_CREATOR},
};

////////////////////////////////////////////////////////////////////////////////

// The number of bytes of the UTF-8 character that a text starts with, or 0 if it starts with
// none: then the text is not UTF-8.
static uint32_t utf8_char_length(const char *p_text)
{
	const uint8_t *t_bytes;
	t_bytes = (const uint8_t *)p_text;

	uint32_t t_length, t_codepoint;
	if (t_bytes[0] < 0x80)
		return 1;
	else if (t_bytes[0] >= 0xC2 && t_bytes[0] <= 0xDF)
		t_length = 2, t_codepoint = t_bytes[0] & 0x1F;
	else if (t_bytes[0] >= 0xE0 && t_bytes[0] <= 0xEF)
		t_length = 3, t_codepoint = t_bytes[0] & 0x0F;
	else if (t_bytes[0] >= 0xF0 && t_bytes[0] <= 0xF4)
		t_length = 4, t_codepoint = t_bytes[0] & 0x07;
	else
		return 0;

	for (uint32_t i = 1; i < t_length; i++)
	{
		if ((t_bytes[i] & 0xC0) != 0x80)
			return 0;
		t_codepoint = (t_codepoint << 6) | (t_bytes[i] & 0x3F);
	}

	// Neither longer than it need be, nor half of a UTF-16 pair, nor past the last character
	if ((t_length == 3 && t_codepoint < 0x800) ||
		(t_length == 4 && (t_codepoint < 0x10000 || t_codepoint > 0x10FFFF)) ||
		(t_codepoint >= 0xD800 && t_codepoint <= 0xDFFF))
		return 0;

	return t_length;
}

// A copy of a text as UTF-8, which is what the engine gives. cairo takes no other text, and one
// that isn't would make the whole document fail: its bytes are taken as ISO-8859-1 characters.
static bool copy_as_utf8(const char *p_text, char *&r_utf8)
{
	const char *t_char;
	uint32_t t_length;
	t_char = p_text;
	while (*t_char != '\0' && (t_length = utf8_char_length(t_char)) != 0)
		t_char += t_length;

	if (*t_char == '\0')
		return OXTCStringClone(p_text, r_utf8);

	char *t_utf8;
	if (!OXTMemoryNewArray(OXTCStringLength(p_text) * 2 + 1, t_utf8))
		return false;

	char *t_out;
	t_out = t_utf8;
	for (const uint8_t *t_byte = (const uint8_t *)p_text; *t_byte != 0; t_byte++)
	{
		if (*t_byte >= 0x80)
		{
			*t_out++ = (char)(0xC0 | (*t_byte >> 6));
			*t_out++ = (char)(0x80 | (*t_byte & 0x3F));
		}
		else
			*t_out++ = (char)*t_byte;
	}

	r_utf8 = t_utf8;
	return true;
}

// What an anchor or a link says about itself, as the text that cairo_tag_begin takes
class OXTPDFTagAttributes
{
public:
	OXTPDFTagAttributes(void)
	{
		m_text = nil;
		m_length = 0;
		m_capacity = 0;
		m_failed = false;
	}

	~OXTPDFTagAttributes(void)
	{
		OXTMemoryDeleteArray(m_text);
	}

	void Append(const char *p_text)
	{
		while (*p_text != '\0')
			AppendChar(*p_text++);
	}

	// Thousandths of a point. (Not with printf's %f: it writes the decimal comma of a system that
	// is set to one, and cairo reads a point.)
	void AppendNumber(double p_number)
	{
		double t_thousandths;
		t_thousandths = floor(fabs(p_number) * 1000.0 + 0.5);
		if (!(t_thousandths < 1.0e12))
			t_thousandths = 0.0;

		uint32_t t_whole;
		t_whole = (uint32_t)(t_thousandths / 1000.0);

		char t_number[32];
		snprintf(t_number, sizeof(t_number), "%s%u.%03u", p_number < 0.0 ? "-" : "", t_whole, (uint32_t)(t_thousandths - t_whole * 1000.0));
		Append(t_number);
	}

	void AppendQuoted(const char *p_text)
	{
		AppendChar('\'');
		for (; *p_text != '\0'; p_text++)
		{
			if (*p_text == '\'' || *p_text == '\\')
				AppendChar('\\');
			AppendChar(*p_text);
		}
		AppendChar('\'');
	}

	// An address has ASCII characters only, and any other is written as its UTF-8 bytes, each
	// as %XX, as web browsers do. Control characters are written so too: no address has one.
	void AppendQuotedURI(const char *p_uri)
	{
		AppendChar('\'');
		for (; *p_uri != '\0'; p_uri++)
		{
			uint8_t t_byte;
			t_byte = (uint8_t)*p_uri;
			if (t_byte < 0x20 || t_byte > 0x7E)
			{
				char t_escape[4];
				snprintf(t_escape, sizeof(t_escape), "%%%02X", t_byte);
				Append(t_escape);
				continue;
			}
			if (*p_uri == '\'' || *p_uri == '\\')
				AppendChar('\\');
			AppendChar(*p_uri);
		}
		AppendChar('\'');
	}

	// nil if there was no memory for it
	const char *GetText(void) const
	{
		return m_failed ? nil : m_text;
	}

private:
	void AppendChar(char p_char)
	{
		// (new memory is zeros, so the text always ends with one)
		if (!m_failed && m_length + 2 > m_capacity)
			m_failed = !OXTMemoryResizeArray(m_capacity * 2 + 64, m_text, m_capacity);
		if (!m_failed)
			m_text[m_length++] = p_char;
	}

	char *m_text;
	uindex_t m_length;
	uindex_t m_capacity;
	bool m_failed;
};

////////////////////////////////////////////////////////////////////////////////

OXTPDFPrintingDevice::OXTPDFPrintingDevice()
{
	m_surface = nil;
	m_context = nil;
	m_status = CAIRO_STATUS_SUCCESS;
	m_filename = nil;
	m_file_created = false;
	m_page_number = 0;
	
	// MW-2009-12-23: Font cache list
	m_fonts = nil;

	m_groups = nil;

	m_destinations = nil;

	m_bookmark_depth = 0;
	m_bookmark_ids = nil;
	m_bookmark_id_count = 0;
}

//////////

void OXTPDFPrintingDevice::Destroy(void)
{
	// MW-2009-12-23: Free the font cache list
	while(m_fonts != nil)
	{
		FontCache *t_font;
		t_font = OXTListPopFront(m_fonts);
		cairo_font_face_destroy(t_font -> cairo_font);
		OXTMemoryDelete(t_font);
	}

	if (m_context != nil)
	{
		cairo_destroy(m_context);
		m_context = nil;
	}

	if (m_surface != nil)
	{
		// The document didn't end (it failed or was cancelled), so destroying
		// the surface writes an incomplete PDF. Remove it.
		cairo_surface_destroy(m_surface);
		m_surface = nil;
		if (m_file_created && m_filename != nil)
			OXTPDFPrinterDeleteFile(m_filename);
	}
	m_file_created = false;

	while (m_groups != nil)
	{
		GroupState *t_group;
		t_group = OXTListPopFront(m_groups);
		OXTMemoryDelete(t_group);
	}

	OXTMemoryDeleteArray(m_bookmark_ids);

	while (m_destinations != nil)
	{
		DestCache *t_dest;
		t_dest = OXTListPopFront(m_destinations);
		OXTCStringFree(t_dest->name);
		OXTMemoryDelete(t_dest);
	}

	if (m_filename != nil)
	{
		OXTCStringFree(m_filename);
		m_filename = nil;
	}

	// Reset cairo to its virgin state - we need to do this to ensure that the
	// internal font map that cairo has gets emptied thus unlocking all our
	// PangoFcFont's FT_Faces.
	cairo_debug_reset_static_data();

	delete this;
}

//////////

const char *OXTPDFPrintingDevice::GetError(void)
{
	if (m_status == CAIRO_STATUS_SUCCESS)
		return nil;
	else
		return cairo_status_to_string(m_status);
}

//////////

bool OXTPDFPrintingDevice::CanRenderPaint(const OXTCustomPrinterPaint& p_paint)
{
	switch (p_paint.type)
	{
	case kOXTCustomPrinterPaintSolid:
		return true;
		break;
	case kOXTCustomPrinterPaintPattern:
		return CanRenderImage(p_paint.pattern.image);
		break;
	case kOXTCustomPrinterPaintGradient:
		return p_paint.gradient.type == kOXTCustomPrinterGradientLinear ||
			p_paint.gradient.type == kOXTCustomPrinterGradientRadial;
		break;
	case kOXTCustomPrinterPaintNone:
	default:
		return false;
	}
}

bool OXTPDFPrintingDevice::CanRenderImage(const OXTCustomPrinterImage& p_image)
{
	return p_image.type == kOXTCustomPrinterImageJPEG ||
		p_image.type == kOXTCustomPrinterImageRawARGB ||
		p_image.type == kOXTCustomPrinterImageRawMRGB ||
		p_image.type == kOXTCustomPrinterImageRawXRGB;
}

bool OXTPDFPrintingDevice::CanRenderGroup(const OXTCustomPrinterGroup& p_group)
{
	return true;
}

//////////

// Puts what a script says about the document into it. Any key is taken, and those that PDF readers
// know in any case (MW-2011-01-28: [[ Bug 9311 ]]).
bool OXTPDFPrintingDevice::set_document_info(const char *p_key, const char *p_value)
{
	// When the document was made is for cairo to say, and an entry must have a name.
	if (*p_key == '\0' || OXTCStringEqual(p_key, "CreationDate"))
		return true;

	char *t_key, *t_value;
	t_key = t_value = nil;

	bool t_success;
	t_success = copy_as_utf8(p_key, t_key) && copy_as_utf8(p_value, t_value);

	if (t_success)
	{
		bool t_known;
		t_known = false;
		for (uint32_t i = 0; i < sizeof(s_document_info) / sizeof(s_document_info[0]) && !t_known; i++)
			if (OXTCStringEqualCaseless(t_key, s_document_info[i] . key))
			{
				cairo_pdf_surface_set_metadata(m_surface, s_document_info[i] . metadata, t_value);
				t_known = true;
			}

		if (!t_known)
			cairo_pdf_surface_set_custom_metadata(m_surface, OXTCStringEqualCaseless(t_key, "Producer") ? "Producer" : t_key, t_value);

		t_success = (m_status = cairo_surface_status(m_surface)) == CAIRO_STATUS_SUCCESS;
	}

	OXTCStringFree(t_key);
	OXTCStringFree(t_value);

	return t_success;
}

bool OXTPDFPrintingDevice::BeginDocument(const OXTCustomPrinterDocument& p_document)
{
	bool t_success = true;

    // SN-2014-12-22: [[ Bug 14278 ]] p_document.filename is now a UTF-8 string.
	t_success = OXTCStringClone(p_document.filename, m_filename);

	if (t_success)
	{
		// Create a surface with a large area to begin with. Failure to do this seems to
		// cause cairo to clip the first page to the size specified here, rather than
		// that set by the 'set_page_size' call that occurs subsequently.
		m_surface = cairo_pdf_surface_create(m_filename, 1000.0 * 72.0, 1000.0 * 72.0);
		m_status = cairo_surface_status(m_surface);
		if (m_status != CAIRO_STATUS_SUCCESS)
			t_success = false;
		else
			m_file_created = true;
	}

	if (t_success)
	{
		// From version 1.6 on, our cairo packs all but the drawing of a PDF away compressed. Scripts
		// that look into the file (for its pages, or for a link's address) find them in the open.
		// Below 1.5 the text behind a letter that several characters make would be lost, and with
		// it what a reader copies and searches for in Thai or Hindi, and in emoji.
		cairo_pdf_surface_restrict_to_version(m_surface, CAIRO_PDF_VERSION_1_5);

		for (uint32_t i = 0; i < p_document . option_count && t_success; i++)
			t_success = set_document_info(p_document . option_keys[i], p_document . option_values[i]);
	}

	if (t_success)
		t_success = (m_status = cairo_surface_status(m_surface)) == CAIRO_STATUS_SUCCESS;

	if (t_success)
	{
		m_context = cairo_create(m_surface);
		t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
	}

	return t_success;
}

void OXTPDFPrintingDevice::AbortDocument(void)
{
	// Do nothing on abort since the next thing called will just be 'Destroy'.
}

bool OXTPDFPrintingDevice::EndDocument(void)
{
	bool t_success = true;
	// Destroy the graphics context associated with the PDF surface
	cairo_destroy(m_context);
	m_context = nil;

	// call finish on the surface explicitly so we can query the status
	// (the PDF surface may attempt to write to the file on finish)
	cairo_surface_finish(m_surface);
	t_success = (m_status = cairo_surface_status(m_surface)) == CAIRO_STATUS_SUCCESS;

	// Destroy the surface and set it to nil - this will stop the default
	// behavior in 'Destroy' of deleting the file.
	cairo_surface_destroy(m_surface);
	m_surface = nil;
	m_file_created = false;

	return t_success;
}

/////////

bool OXTPDFPrintingDevice::BeginPage(const OXTCustomPrinterPage& p_page)
{
	bool t_success = true;
	m_page_number += 1;
	cairo_pdf_surface_set_size(m_surface, p_page.width, p_page.height);

	t_success = (m_status = cairo_surface_status(m_surface)) == CAIRO_STATUS_SUCCESS;
	return t_success;
}

bool OXTPDFPrintingDevice::EndPage(void)
{
	bool t_success = true;
	cairo_surface_show_page(m_surface);

	t_success = (m_status = cairo_surface_status(m_surface)) == CAIRO_STATUS_SUCCESS;
	return t_success;
}

//////////

void OXTPDFPrintingDevice::clip_to(const OXTCustomPrinterRectangle& p_clip)
{
	cairo_rectangle(m_context, p_clip.left, p_clip.top, p_clip.right - p_clip.left, p_clip.bottom - p_clip.top);
	cairo_clip(m_context);
}

bool OXTPDFPrintingDevice::BeginGroup(const OXTCustomPrinterGroup& p_group)
{
	bool t_success = true;

	// we need to save the blend mode & opacity, then when the group ends, use
	// those values to paint the created pattern object
	GroupState *t_group;
	if (!OXTMemoryNew(t_group))
		return false;

	custom_printer_blend_to_cairo_operator(p_group.blend_mode, t_group -> operation);
	t_group -> opacity = p_group.opacity;
	t_group -> region = p_group.region;
	OXTListPushFront(m_groups, t_group);

	cairo_push_group(m_context);
	clip_to(p_group.region);

	t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;

	return t_success;
}

bool OXTPDFPrintingDevice::EndGroup(void)
{
	if (m_groups == nil)
		return false;

	GroupState *t_group;
	t_group = OXTListPopFront(m_groups);

	cairo_pop_group_to_source(m_context);

	// (some inks change what is under the group also where the group has nothing)
	cairo_save(m_context);
	clip_to(t_group -> region);
	if (t_group -> operation == CAIRO_OPERATOR_SOURCE && t_group -> opacity == 1.0 && m_groups == nil)
	{
		// (what this does is to take away all that is under the group and to draw the group. Told so
		// in two steps cairo writes what the group and the rest of the page have as it is, as it did
		// up to 1.15.2; in one step it makes a picture of the whole page, with its text)
		cairo_set_operator(m_context, CAIRO_OPERATOR_CLEAR);
		cairo_paint(m_context);
		t_group -> operation = CAIRO_OPERATOR_OVER;
	}
	cairo_set_operator(m_context, t_group -> operation);
	cairo_paint_with_alpha(m_context, t_group -> opacity);
	cairo_restore(m_context);

	OXTMemoryDelete(t_group);

	return (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
}

/////////

bool OXTPDFPrintingDevice::FillPath(const OXTCustomPrinterPath& path, OXTCustomPrinterFillRule rule, const OXTCustomPrinterPaint& paint, const OXTCustomPrinterTransform& transform, const OXTCustomPrinterRectangle& clip)
{
	bool t_success = true;
	cairo_save(m_context);
	cairo_set_fill_rule(m_context, rule == kOXTCustomPrinterFillNonZero ? CAIRO_FILL_RULE_WINDING : CAIRO_FILL_RULE_EVEN_ODD);

	cairo_matrix_t t_transform;
	init_matrix(t_transform, transform);

	clip_to(clip);

	cairo_transform(m_context, &t_transform);

	t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
	if (t_success)
		t_success = apply_paint(paint);

	if (t_success)
		t_success = draw_path(path);

	if (t_success)
	{
		cairo_fill(m_context);
		cairo_restore(m_context);
		t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
	}
	return t_success;
}

bool OXTPDFPrintingDevice::StrokePath(const OXTCustomPrinterPath& path, const OXTCustomPrinterStroke& stroke, const OXTCustomPrinterPaint& paint, const OXTCustomPrinterTransform& transform, const OXTCustomPrinterRectangle& clip)
{
	bool t_success = true;
	cairo_save(m_context);

	cairo_matrix_t t_transform;
	init_matrix(t_transform, transform);

	clip_to(clip);

	cairo_transform(m_context, &t_transform);

	t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
	if (t_success)
		t_success = apply_paint(paint);
	if (t_success)
		t_success = apply_stroke(stroke);

	draw_path(path);

	if (t_success)
	{
		cairo_stroke(m_context);
		cairo_restore(m_context);
		t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
	}
	return t_success;
}

bool OXTPDFPrintingDevice::DrawImage(const OXTCustomPrinterImage& image, const OXTCustomPrinterTransform& transform, const OXTCustomPrinterRectangle& clip)
{
	bool t_success;

	cairo_save(m_context);
	clip_to(clip);

	cairo_matrix_t t_matrix;
	init_matrix(t_matrix, transform);

	cairo_transform(m_context, &t_matrix);

	t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;

	cairo_surface_t *t_img_surface = nil;
	if (t_success)
		t_success = create_surface_from_image(image, t_img_surface);

	if (t_success)
	{
		cairo_set_source_surface(m_context, t_img_surface, 0, 0);

		cairo_paint(m_context);

		cairo_restore(m_context);
		t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
	}

	cairo_surface_destroy(t_img_surface);

	return t_success;
}

bool OXTPDFPrintingDevice::DrawText(const OXTCustomPrinterGlyph *glyphs, uint32_t glyph_count, const char *text_bytes, uint32_t text_byte_count, const uint32_t *clusters, const OXTCustomPrinterFont& font, const OXTCustomPrinterPaint& paint, const OXTCustomPrinterTransform& transform, const OXTCustomPrinterRectangle& clip)
{
	bool t_success = true;
	cairo_save(m_context);
	clip_to(clip);

	cairo_matrix_t t_matrix;
	init_matrix(t_matrix, transform);
	cairo_transform(m_context, &t_matrix);

	t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
	
	// MW-2009-12-23: Check the font cache for the font first - probably should be refactored
	//   into separate routine :o)
	cairo_font_face_t *t_font = nil;
	if (t_success)
	{
		for(FontCache *t_cached_font = m_fonts; t_cached_font != nil; t_cached_font = t_cached_font -> next)
			if (t_cached_font -> handle == font . handle)
			{
				t_font = t_cached_font -> cairo_font;
				break;
			}
		
		if (t_font == nil)
		{
			FontCache *t_cached_font = nil;
			t_success = OXTMemoryNew(t_cached_font);
			
			if (t_success)
				t_success = create_cairo_font_from_custom_printer_font(font, t_font);
			
			if (t_success)
			{
				t_cached_font -> handle = font . handle;
				t_cached_font -> cairo_font = t_font;
				
				OXTListPushFront(m_fonts, t_cached_font);
			}
			else
				OXTMemoryDelete(t_cached_font);
		}
	}

	cairo_glyph_t *t_glyphs = nil;
	if (t_success)
		t_success = custom_printer_glyphs_to_cairo_glyphs(glyphs, glyph_count, t_glyphs);

	cairo_text_cluster_t *t_clusters = nil;
	uint32_t t_cluster_count;
	bool t_reverse_clusters;
	if (t_success)
		t_success = custom_printer_clusters_to_cairo_clusters(clusters, text_byte_count, glyph_count, t_clusters, t_cluster_count, t_reverse_clusters);
	
	if (t_success)
		t_success = apply_paint(paint);
	
	if (t_success)
	{
		cairo_set_font_face(m_context, t_font);
		cairo_set_font_size(m_context, font . size);

		cairo_show_text_glyphs(m_context, text_bytes, text_byte_count, t_glyphs, glyph_count, t_clusters, t_cluster_count, t_reverse_clusters ? CAIRO_TEXT_CLUSTER_FLAG_BACKWARD : (cairo_text_cluster_flags_t)0);
		cairo_restore(m_context);
		t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
	}

	OXTMemoryDeleteArray(t_clusters);
	OXTMemoryDeleteArray(t_glyphs);

	return t_success;
}

/////////

static bool dest_is_url(const char *p_dest)
{
	const char *t_ptr = p_dest;

	while (*t_ptr != '\0')
	{
		if (*t_ptr == ':')
			return t_ptr != p_dest;

		if ((*t_ptr < 'a' || *t_ptr > 'z') && (*t_ptr < 'A' || *t_ptr > 'Z'))
			return false;
		t_ptr++;
	}

	return false;
}

// The document's name for an anchor: the first of those given that differ only in case, since PDF
// readers tell them apart and scripts don't
bool OXTPDFPrintingDevice::get_destination_name(const char *p_name, const char *&r_name)
{
	char *t_name;
	if (!copy_as_utf8(p_name, t_name))
		return false;

	for (DestCache *t_dest = m_destinations; t_dest != nil; t_dest = t_dest -> next)
		if (OXTCStringEqualCaseless(t_dest -> name, t_name))
		{
			OXTCStringFree(t_name);
			r_name = t_dest -> name;
			return true;
		}

	DestCache *t_dest;
	if (!OXTMemoryNew(t_dest))
	{
		OXTCStringFree(t_name);
		return false;
	}

	t_dest -> name = t_name;
	OXTListPushFront(m_destinations, t_dest);

	r_name = t_name;
	return true;
}

// An anchor or a link is to cairo a tag around a part of what is drawn. These are around nothing and
// say themselves where they are. They go straight onto the page, through a context of their own: the
// document's may be in the middle of a group, which is drawn apart from the page.
bool OXTPDFPrintingDevice::add_tag(const char *p_tag, const OXTPDFTagAttributes &p_attributes)
{
	if (p_attributes . GetText() == nil)
		return false;

	cairo_t *t_context;
	t_context = cairo_create(m_surface);
	cairo_tag_begin(t_context, p_tag, p_attributes . GetText());
	cairo_tag_end(t_context, p_tag);
	m_status = cairo_status(t_context);
	cairo_destroy(t_context);

	if (m_status == CAIRO_STATUS_SUCCESS)
		m_status = cairo_surface_status(m_surface);

	return m_status == CAIRO_STATUS_SUCCESS;
}

bool OXTPDFPrintingDevice::MakeAnchor(const OXTCustomPrinterPoint& position, const char *name)
{
	const char *t_name;
	if (!get_destination_name(name, t_name))
		return false;

	OXTPDFTagAttributes t_attributes;
	t_attributes . Append("name=");
	t_attributes . AppendQuoted(t_name);
	t_attributes . Append(" x=");
	t_attributes . AppendNumber(position . x);
	t_attributes . Append(" y=");
	t_attributes . AppendNumber(position . y);

	return add_tag(CAIRO_TAG_DEST, t_attributes);
}

bool OXTPDFPrintingDevice::MakeLink(const OXTCustomPrinterRectangle& area, const char *link, OXTCustomPrinterLinkType p_type)
{
	OXTPDFTagAttributes t_attributes;
	t_attributes . Append("rect=[");
	t_attributes . AppendNumber(area . left);
	t_attributes . Append(" ");
	t_attributes . AppendNumber(area . top);
	t_attributes . Append(" ");
	t_attributes . AppendNumber(area . right - area . left);
	t_attributes . Append(" ");
	t_attributes . AppendNumber(area . bottom - area . top);
	t_attributes . Append("] ");

	if (p_type == kOXTCustomPrinterLinkUnspecified)
		p_type = dest_is_url(link) ? kOXTCustomPrinterLinkURI : kOXTCustomPrinterLinkAnchor;

	if (p_type == kOXTCustomPrinterLinkURI)
	{
		char *t_uri;
		if (!copy_as_utf8(link, t_uri))
			return false;

		t_attributes . Append("uri=");
		t_attributes . AppendQuotedURI(t_uri);
		OXTCStringFree(t_uri);
	}
	else
	{
		const char *t_name;
		if (!get_destination_name(link, t_name))
			return false;

		t_attributes . Append("dest=");
		t_attributes . AppendQuoted(t_name);
	}

	return add_tag(CAIRO_TAG_LINK, t_attributes);
}

bool OXTPDFPrintingDevice::MakeBookmark(const OXTCustomPrinterPoint &position, const char *title, uint32_t depth, bool closed)
{
	// A bookmark with no level (0) is at the level of the one before it, and none can be more than one
	// level deeper than that: one that asks for more is one deeper.
	if ((int32_t)depth <= 0)
		depth = OXTMax(m_bookmark_depth, 1u);
	else
		depth = OXTMin(depth, m_bookmark_depth + 1);

	if (depth > m_bookmark_id_count &&
		!OXTMemoryResizeArray(depth, m_bookmark_ids, m_bookmark_id_count))
		return false;

	char *t_title;
	if (!copy_as_utf8(title, t_title))
		return false;

	char t_page[32];
	snprintf(t_page, sizeof(t_page), "page=%u pos=[", m_page_number);

	OXTPDFTagAttributes t_attributes;
	t_attributes . Append(t_page);
	t_attributes . AppendNumber(position . x);
	t_attributes . Append(" ");
	t_attributes . AppendNumber(position . y);
	t_attributes . Append("]");

	bool t_success;
	t_success = t_attributes . GetText() != nil;
	if (t_success)
	{
		m_bookmark_ids[depth - 1] = cairo_pdf_surface_add_outline(m_surface,
			depth == 1 ? CAIRO_PDF_OUTLINE_ROOT : m_bookmark_ids[depth - 2],
			t_title, t_attributes . GetText(),
			closed ? (cairo_pdf_outline_flags_t)0 : CAIRO_PDF_OUTLINE_FLAG_OPEN);
		m_bookmark_depth = depth;

		t_success = (m_status = cairo_surface_status(m_surface)) == CAIRO_STATUS_SUCCESS;
	}

	OXTCStringFree(t_title);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

#ifdef _WINDOWS
#define _EXPORT __declspec(dllexport)
#else
#define _EXPORT
extern "C" OXTCustomPrintingDevice *MCCustomPrinterCreate(void) __attribute__((visibility("default")));
#endif

extern "C" OXTCustomPrintingDevice _EXPORT *MCCustomPrinterCreate(void)
{
	return new OXTPDFPrintingDevice;
}

////////////////////////////////////////////////////////////////////////////////

void transform_point(double &x, double &y, const OXTCustomPrinterTransform &p_transform)
{
	double t_x;
	t_x = p_transform.scale_x * x + p_transform.skew_x * y + p_transform.translate_x;
	y = p_transform.skew_y * x + p_transform.scale_y * y + p_transform.translate_y;
	x = t_x;
}

// MW-2014-08-19: [[ Bug 13220 ]] It seems Cairo doesn't like (M p) (L _)* (L p) (C)
//   as it ends up treating it is as a degenerate point. Therefore we clean up this
//   case - if there is a lineTo which returns to the original moveTo then a close
//   it ignores the final lineTo.
bool OXTPDFPrintingDevice::draw_path(const OXTCustomPrinterPath &p_path)
{
	bool t_success = true;
	
	OXTCustomPrinterPathCommand *t_commands = p_path.commands;
	OXTCustomPrinterPoint *t_points = p_path.coords;

    double t_first_x, t_first_y;
    t_first_x = t_first_y = DBL_MAX;
    
    double t_last_x, t_last_y;
    t_last_x = t_last_y = DBL_MAX;
    
	while (t_success && *t_commands != kOXTCustomPrinterPathEnd)
	{
		switch (*t_commands++)
		{
		case kOXTCustomPrinterPathMoveTo:
			{
				cairo_move_to(m_context, t_points->x, t_points->y);
                t_first_x = t_points -> x;
                t_first_y = t_points -> y;
				t_points++;
			}
			break;
		case kOXTCustomPrinterPathLineTo:
			{
                if (t_last_x != t_points -> x || t_last_y != t_points -> y)
                {
                    if (*t_commands != kOXTCustomPrinterPathClose ||
                        (t_first_x != t_points -> x || t_first_y != t_points -> y))
                    {
                        cairo_line_to(m_context, t_points->x, t_points->y);
                        t_last_x = t_points -> x;
                        t_last_y = t_points -> y;
                    }
                }
				t_points++;
			}
			break;
		case kOXTCustomPrinterPathClose:
			cairo_close_path(m_context);
			break;
		case kOXTCustomPrinterPathQuadraticTo:
			{
				// Cairo has no quadratic curves, so draw the cubic curve that
				// is the same shape: its control points lie two thirds of the
				// way from each end point to the quadratic's control point.
				double t_x0, t_y0;
				if (cairo_has_current_point(m_context))
					cairo_get_current_point(m_context, &t_x0, &t_y0);
				else
				{
					t_x0 = t_points[0].x;
					t_y0 = t_points[0].y;
				}
				cairo_curve_to(m_context,
					t_x0 + 2.0 / 3.0 * (t_points[0].x - t_x0),
					t_y0 + 2.0 / 3.0 * (t_points[0].y - t_y0),
					t_points[1].x + 2.0 / 3.0 * (t_points[0].x - t_points[1].x),
					t_points[1].y + 2.0 / 3.0 * (t_points[0].y - t_points[1].y),
					t_points[1].x, t_points[1].y);
				t_points += 2;
			}
			break;
		case kOXTCustomPrinterPathCubicTo:
			{
				cairo_curve_to(m_context,
					t_points[0].x, t_points[0].y,
					t_points[1].x, t_points[1].y,
					t_points[2].x, t_points[2].y);
				t_points += 3;
			}
			break;
		case kOXTCustomPrinterPathEnd:
			/* Shouldn't ever be reached */
			abort();
		}
		t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
	}

	return t_success;
}

bool OXTPDFPrintingDevice::apply_paint(const OXTCustomPrinterPaint &p_paint)
{
	cairo_pattern_t *t_paint_pattern = nil;
	cairo_matrix_t t_transform;
	cairo_extend_t t_extend_mode = CAIRO_EXTEND_NONE;
	bool t_success = true;

	switch (p_paint.type)
	{
	case kOXTCustomPrinterPaintSolid:
		cairo_set_source_rgb(m_context, p_paint.solid.red, p_paint.solid.green, p_paint.solid.blue);
		t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
		break;
	case kOXTCustomPrinterPaintPattern:
		{
			cairo_surface_t *t_surface;
			t_success = create_surface_from_image(p_paint.pattern.image, t_surface);
			if (t_success)
			{
				t_paint_pattern = cairo_pattern_create_for_surface(t_surface);
				cairo_surface_destroy(t_surface);
				t_success = (m_status = cairo_pattern_status(t_paint_pattern)) == CAIRO_STATUS_SUCCESS;
				if (!t_success)
					cairo_pattern_destroy(t_paint_pattern);
			}
			init_matrix(t_transform, p_paint.pattern.transform);
			t_extend_mode = CAIRO_EXTEND_REPEAT;
		}
		break;
	case kOXTCustomPrinterPaintGradient:
		{
			double t_extent = 1.0;

			t_extend_mode = CAIRO_EXTEND_PAD;
			if (p_paint.gradient.wrap)
			{
				t_extent /= p_paint.gradient.repeat;
				if (p_paint.gradient.mirror)
					t_extend_mode = CAIRO_EXTEND_REFLECT;
				else
					t_extend_mode = CAIRO_EXTEND_REPEAT;
			}

			switch (p_paint.gradient.type)
			{
			case kOXTCustomPrinterGradientLinear:
				t_paint_pattern = cairo_pattern_create_linear(0, 0, t_extent, 0);
				break;
			case kOXTCustomPrinterGradientRadial:
				t_paint_pattern = cairo_pattern_create_radial(0, 0, 0, 0, 0, t_extent);
				break;
			default:
				break;
			}
			if (p_paint.gradient.repeat > 1 && !p_paint.gradient.wrap)
			{
				bool t_reverse = false;
				for (uint32_t r=0; r<p_paint.gradient.repeat; r++)
				{
					int32_t t_stops, t_direction, t_index, t_base_offset;
					t_stops = p_paint.gradient.stop_count;
					if (!t_reverse)
					{
						t_index = 0;
						t_base_offset = 0;
						t_direction = 1;
					}
					else
					{
						t_index = t_stops - 1;
						t_base_offset = 1;
						t_direction = -1;
					}
					// we need to ensure that gradient stops start at 0 and end at 1
					if (p_paint.gradient.stops[t_index].offset != t_base_offset)
					{
						if (r == 0 || !p_paint.gradient.mirror)
						{
							cairo_pattern_add_color_stop_rgba(t_paint_pattern, (double)r / p_paint.gradient.repeat,
								p_paint.gradient.stops[t_index].color.red,
								p_paint.gradient.stops[t_index].color.green,
								p_paint.gradient.stops[t_index].color.blue,
								p_paint.gradient.stops[t_index].alpha);
						}
					}
					else
					{
						// skip first stop if following reversed stop list
						if (r > 0 && p_paint.gradient.mirror)
						{
							t_index += t_direction;
							t_stops -= 1;
						}
					}
					while (t_stops--)
					{
						double t_offset = (r + t_base_offset + p_paint.gradient.stops[t_index].offset * t_direction) / p_paint.gradient.repeat;
						cairo_pattern_add_color_stop_rgba(t_paint_pattern, t_offset,
							p_paint.gradient.stops[t_index].color.red,
							p_paint.gradient.stops[t_index].color.green,
							p_paint.gradient.stops[t_index].color.blue,
							p_paint.gradient.stops[t_index].alpha);
						t_index += t_direction;
					}
					if (p_paint.gradient.stops[t_index - t_direction].offset != 1 - t_base_offset)
					{
						double t_offset = (double)(r + 1) / p_paint.gradient.repeat;
						cairo_pattern_add_color_stop_rgba(t_paint_pattern, t_offset,
							p_paint.gradient.stops[t_index - t_direction].color.red,
							p_paint.gradient.stops[t_index - t_direction].color.green,
							p_paint.gradient.stops[t_index - t_direction].color.blue,
							p_paint.gradient.stops[t_index - t_direction].alpha);
					}
					if (p_paint.gradient.mirror)
						t_reverse = !t_reverse;
				}
			}
			else
			{
				if (p_paint.gradient.stops[0].offset != 0.0)
				{
					cairo_pattern_add_color_stop_rgba(t_paint_pattern, 0.0,
						p_paint.gradient.stops[0].color.red, p_paint.gradient.stops[0].color.green, p_paint.gradient.stops[0].color.blue,
						p_paint.gradient.stops[0].alpha);
				}
				for (uint32_t i=0; i<p_paint.gradient.stop_count; i++)
				{
					cairo_pattern_add_color_stop_rgba(t_paint_pattern, p_paint.gradient.stops[i].offset,
						p_paint.gradient.stops[i].color.red, p_paint.gradient.stops[i].color.green, p_paint.gradient.stops[i].color.blue,
						p_paint.gradient.stops[i].alpha);
				}
				if (p_paint.gradient.stops[p_paint.gradient.stop_count - 1].offset != 1.0)
				{
					cairo_pattern_add_color_stop_rgba(t_paint_pattern, 1.0,
						p_paint.gradient.stops[p_paint.gradient.stop_count - 1].color.red,
						p_paint.gradient.stops[p_paint.gradient.stop_count - 1].color.green,
						p_paint.gradient.stops[p_paint.gradient.stop_count - 1].color.blue,
						p_paint.gradient.stops[p_paint.gradient.stop_count - 1].alpha);
				}
			}

			init_matrix(t_transform, p_paint.gradient.transform);
		}
		break;
	case kOXTCustomPrinterPaintNone:
		break;
	}
	if (t_paint_pattern != nil && t_success)
	{
		t_success = (m_status = cairo_matrix_invert(&t_transform)) == CAIRO_STATUS_SUCCESS;
		if (t_success)
		{
			cairo_pattern_set_matrix(t_paint_pattern, &t_transform);
			cairo_pattern_set_extend(t_paint_pattern, t_extend_mode);

			t_success = (m_status = cairo_pattern_status(t_paint_pattern)) == CAIRO_STATUS_SUCCESS;
		}
		if (t_success)
		{
			cairo_set_source(m_context, t_paint_pattern);
			t_success = (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
		}
		cairo_pattern_destroy(t_paint_pattern);
	}

	return t_success;
}

bool OXTPDFPrintingDevice::apply_stroke(const OXTCustomPrinterStroke &p_stroke)
{
	cairo_set_line_width(m_context, p_stroke.thickness);
	switch (p_stroke.cap_style)
	{
	case kOXTCustomPrinterCapButt:
		cairo_set_line_cap(m_context, CAIRO_LINE_CAP_BUTT);
		break;
	case kOXTCustomPrinterCapRound:
		cairo_set_line_cap(m_context, CAIRO_LINE_CAP_ROUND);
		break;
	case kOXTCustomPrinterCapSquare:
		cairo_set_line_cap(m_context, CAIRO_LINE_CAP_SQUARE);
		break;
	}

	switch (p_stroke.join_style)
	{
	case kOXTCustomPrinterJoinBevel:
		cairo_set_line_join(m_context, CAIRO_LINE_JOIN_BEVEL);
		break;
	case kOXTCustomPrinterJoinRound:
		cairo_set_line_join(m_context, CAIRO_LINE_JOIN_ROUND);
		break;
	case kOXTCustomPrinterJoinMiter:
		cairo_set_line_join(m_context, CAIRO_LINE_JOIN_MITER);
		break;
	}

	cairo_set_miter_limit(m_context, p_stroke.miter_limit);

	cairo_set_dash(m_context, p_stroke.dashes, p_stroke.dash_count, p_stroke.dash_offset);
	return (m_status = cairo_status(m_context)) == CAIRO_STATUS_SUCCESS;
}

bool custom_printer_blend_to_cairo_operator(OXTCustomPrinterBlendMode p_blend, cairo_operator_t &r_ref)
{
	for (uint32_t i=0; i<(sizeof(blend_to_op_lt) / sizeof(blend_to_op)); i++)
	{
		if (blend_to_op_lt[i].blend == p_blend)
		{
			r_ref = blend_to_op_lt[i].op;
			return true;
		}
	}
	return false;
}

bool OXTPDFPrintingDevice::create_surface_from_image(const OXTCustomPrinterImage &p_image, cairo_surface_t* &r_surface)
{
	bool t_success = true;
	cairo_surface_t *t_image_surface = nil;
	switch (p_image.type)
	{
	// Raw 32-bit RGB image data, no mask
	case kOXTCustomPrinterImageRawXRGB:
		t_image_surface = cairo_image_surface_create_for_data((unsigned char *)p_image.data, CAIRO_FORMAT_RGB24, p_image.width, p_image.height, p_image.data_size / p_image . height);
		break;

	// Raw 32-bit RGB image data with a mask: sharp, or soft with colours that are multiplied by
	// it, as cairo's own are. (OXT-Beyond: they were multiplied by it once more, so what is
	// partly clear was too dark, and a pattern was black where it is clear.)
	case kOXTCustomPrinterImageRawMRGB:
	case kOXTCustomPrinterImageRawARGB:
		t_image_surface = cairo_image_surface_create_for_data((unsigned char *)p_image.data, CAIRO_FORMAT_ARGB32, p_image.width, p_image.height, p_image.data_size / p_image.height);
		break;

	// GIF image data
	case kOXTCustomPrinterImageGIF:
		t_success = false;
		break;

	// JPEG image data
	case kOXTCustomPrinterImageJPEG:
		{
			t_image_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, p_image.width, p_image.height);

			// MW-2012-11-29: [[ Bug 10574 ]] Copy the JPEG data to pass to cairo as the pointer we get is only
			//   guaranteed to be valid for this invocation.
			void *t_data;
			if (OXTMemoryAllocate(p_image . data_size, t_data))
			{
				OXTMemoryCopy(t_data, p_image . data, p_image . data_size);
				cairo_surface_set_mime_data(t_image_surface, "image/jpeg", (uint8_t*)t_data, p_image.data_size, OXTMemoryDeallocate, t_data);
			}
		}
		break;

	// PNG image data
	case kOXTCustomPrinterImagePNG:
		t_success = false;
		break;
			
	// [[ Bug 12699 ]] Handle unrecognised image type
	default:
		t_success = false;
		break;
	}

	if (t_image_surface != nil)
	{
		m_status = cairo_surface_status(t_image_surface);
		if (m_status != CAIRO_STATUS_SUCCESS)
			t_success = false;
	}

	if (t_success)
		r_surface = t_image_surface;
	else
		cairo_surface_destroy(t_image_surface);

	return t_success;
}

void init_matrix(cairo_matrix_t &r_matrix, const OXTCustomPrinterTransform &p_transform)
{
	cairo_matrix_init(&r_matrix, p_transform.scale_x, p_transform.skew_y,
		p_transform.skew_x, p_transform.scale_y,
		p_transform.translate_x, p_transform.translate_y);
}

bool custom_printer_glyphs_to_cairo_glyphs(const OXTCustomPrinterGlyph *p_cp_glyphs, uint32_t p_glyph_count,  cairo_glyph_t* &r_cairo_glyphs)
{
	bool t_success = true;

	cairo_glyph_t *t_glyphs;
	t_success = OXTMemoryNewArray<cairo_glyph_t>(p_glyph_count, t_glyphs);

	if (t_success)
	{
		// OXT-Beyond: On Linux, Pango gives a letter that no font of the
		//   computer has a number that is no glyph's: the letter's own, with a
		//   mark above it (PANGO_GLYPH_UNKNOWN_FLAG). cairo keeps the lower 24
		//   bits of a glyph's number, and would draw the glyph that has the
		//   letter's number, which is another letter. No font has a glyph with
		//   the number that is given here instead, as a font has 65535 of them
		//   at most. For such a glyph cairo draws nothing, so that the place of
		//   the letter is empty, as it always was.
		const uint32_t kNoGlyph = 0xFFFF;

		for (uint32_t i = 0; i < p_glyph_count; i++)
		{
			t_glyphs[i].index = p_cp_glyphs[i].id < kNoGlyph ? p_cp_glyphs[i].id : kNoGlyph;
			t_glyphs[i].x = p_cp_glyphs[i].x;
			t_glyphs[i].y = p_cp_glyphs[i].y;
		}
		r_cairo_glyphs = t_glyphs;
	}
	return t_success;
}

bool custom_printer_clusters_to_cairo_clusters(const uint32_t *p_cp_clusters, uint32_t p_count, uint32_t p_glyph_count, cairo_text_cluster_t*& r_clusters, uint32_t& r_cluster_count, bool& r_reverse_clusters)
{
	// Slightly different handling depending on whether it is an increasing
	// or decreasing sequence of clusters.
	bool t_reverse;
	t_reverse = false;
	
	// The number of cairo clusters is the number of changes in glyph index
	// in the cp clusters.
	uint32_t t_cluster_count;
	t_cluster_count = 1;
	for(uint32_t i = 1; i < p_count; i++)
		if (p_cp_clusters[i] != p_cp_clusters[i - 1])
		{
			if (p_cp_clusters[i] < p_cp_clusters[i - 1])
				t_reverse = true;
			t_cluster_count += 1;
		}
	
	cairo_text_cluster_t *t_clusters;
	t_clusters = nil;
	if (!OXTMemoryNewArray(t_cluster_count, t_clusters))
		return false;
	
	uint32_t t_index, t_cluster;
	t_index = 0;
	t_cluster = 0;
	while(t_index < p_count)
	{
		uint32_t t_next_index;
		for(t_next_index = t_index; t_next_index < p_count; t_next_index++)
			if (p_cp_clusters[t_next_index] != p_cp_clusters[t_index])
				break;
		
		t_clusters[t_cluster] . num_bytes = t_next_index - t_index;
		if (!t_reverse)
		{
			if (t_next_index < p_count)
				t_clusters[t_cluster] . num_glyphs = p_cp_clusters[t_next_index] - p_cp_clusters[t_index];
			else 
				t_clusters[t_cluster] . num_glyphs = p_glyph_count - p_cp_clusters[t_index];
		}
		else
		{
			if (t_index == 0)
				t_clusters[t_cluster] . num_glyphs = p_glyph_count - p_cp_clusters[t_index];
			else
				t_clusters[t_cluster] . num_glyphs = p_cp_clusters[t_index - 1] - p_cp_clusters[t_index];

		}
		
		t_cluster += 1;
		t_index = t_next_index;
	}
	
	r_clusters = t_clusters;
	r_cluster_count = t_cluster_count;
	r_reverse_clusters = t_reverse;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// The static function export table for iOS external linkage requirements.


////////////////////////////////////////////////////////////////////////////////
