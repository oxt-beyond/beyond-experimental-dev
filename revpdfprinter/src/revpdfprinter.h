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

#ifndef __REVPDFPRINTER_H__
#define __REVPDFPRINTER_H__

#ifndef CAIRO_H
#include <cairo.h>
#endif

#ifndef __MC_CORE__
#include "core.h"
#endif

#ifndef __MC_CUSTOM_PRINTER__
#include "customprinter.h"
#endif

#include <cairo-pdf.h>

////////////////////////////////////////////////////////////////////////////////

class MCPDFPrintingDevice: public MCCustomPrintingDevice
{
public:
	MCPDFPrintingDevice();
	virtual ~MCPDFPrintingDevice() {};

	void Destroy(void);

	const char *GetError(void);

	bool CanRenderPaint(const MCCustomPrinterPaint& paint);
	bool CanRenderImage(const MCCustomPrinterImage& image);
	bool CanRenderGroup(const MCCustomPrinterGroup& group);

	bool BeginDocument(const MCCustomPrinterDocument& document);
	void AbortDocument(void);
	bool EndDocument(void);

	bool BeginPage(const MCCustomPrinterPage& page);
	bool EndPage(void);

	bool BeginGroup(const MCCustomPrinterGroup& group);
	bool EndGroup(void);

	bool FillPath(const MCCustomPrinterPath& path, MCCustomPrinterFillRule rule, const MCCustomPrinterPaint& paint, const MCCustomPrinterTransform& transform, const MCCustomPrinterRectangle& clip);
	bool StrokePath(const MCCustomPrinterPath& path, const MCCustomPrinterStroke& stroke, const MCCustomPrinterPaint& paint, const MCCustomPrinterTransform& transform, const MCCustomPrinterRectangle& clip);
	bool DrawImage(const MCCustomPrinterImage& image, const MCCustomPrinterTransform& transform, const MCCustomPrinterRectangle& clip);
	bool DrawText(const MCCustomPrinterGlyph *glyphs, uint32_t glyph_count, const char *text_bytes, uint32_t text_byte_count, const uint32_t *clusters, const MCCustomPrinterFont& font, const MCCustomPrinterPaint& paint, const MCCustomPrinterTransform& transform, const MCCustomPrinterRectangle& clip);

	bool MakeAnchor(const MCCustomPrinterPoint& position, const char *name);
	bool MakeLink(const MCCustomPrinterRectangle& area, const char *link, MCCustomPrinterLinkType type);
	bool MakeBookmark(const MCCustomPrinterPoint& position, const char *title, uint32_t depth, bool closed);

private:
	bool apply_paint(const MCCustomPrinterPaint &p_paint);
	bool apply_stroke(const MCCustomPrinterStroke &p_stroke);
	bool draw_path(const MCCustomPrinterPath &p_path);
	bool create_surface_from_image(const MCCustomPrinterImage &p_image, cairo_surface_t* &r_surface, bool p_exclude_alpha = true, bool p_premultiply = true);
	bool create_mask_surface_from_image(const MCCustomPrinterImage &p_image, cairo_surface_t* &r_surface);
	bool create_cairo_font_from_custom_printer_font(const MCCustomPrinterFont &p_cp_font, cairo_font_face_t* &r_cairo_font);
	bool add_tag(const char *p_tag, const class MCPDFTagAttributes &p_attributes);
	bool set_document_info(const char *p_key, const char *p_value);

private:
	struct FontCache
	{
		FontCache *next;
		void *handle;
		cairo_font_face_t *cairo_font;
	};

	// The groups that have begun and not ended, the innermost first
	struct GroupState
	{
		GroupState *next;
		cairo_operator_t operation;
		double opacity;
	};

	// The names of the anchors that the document has or links to
	struct DestCache
	{
		DestCache *next;
		char *name;
	};

	bool get_destination_name(const char *p_name, const char *&r_name);
	
	cairo_surface_t *	m_surface;
	cairo_t *			m_context;
	cairo_status_t		m_status;
	// The file's path, in UTF-8
	char *				m_filename;
	// True once cairo has created the PDF file, until the document ends
	bool				m_file_created;
	
	// The number of the page being printed, from 1
	uint32_t			m_page_number;

	FontCache *m_fonts;

	GroupState *m_groups;

	DestCache *m_destinations;

	// The level of the last bookmark (0 when there is none yet), and what cairo calls the last one
	// of each level down to that
	uint32_t m_bookmark_depth;
	int *m_bookmark_ids;
	uindex_t m_bookmark_id_count;
};

// Deletes the file at a path in UTF-8. (Each platform's file has its own.)
void MCPDFPrinterDeleteFile(const char *p_utf8_path);

#endif
