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

// What a card draws, for a printer that the engine drives itself (customprinter.h):
// the marks of a drawing (metacontext.h) become the paths, pictures, texts and
// groups of its device. What the device can't do, it gets as a picture.

#ifndef __CUSTOM_PRINTER_CONTEXT_H
#define __CUSTOM_PRINTER_CONTEXT_H

#include "metacontext.h"
#include "printer.h"
#include "customprinter.h"

class OXTCustomMetaContext: public OXTMetaContext
{
public:
	OXTCustomMetaContext(const OXTRectangle& page);
	~OXTCustomMetaContext(void);

	bool render(OXTCustomPrintingDevice *p_device, const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, const OXTPrinterRectangle& p_page_rect);

protected:
	bool candomark(OXTMark *mark);
	void domark(OXTMark *mark);
	bool begincomposite(const OXTRectangle &region, OXTGContextRef &r_context);
	void endcomposite(void);
	bool cancompositeclear(void);

	void dopathmark(OXTMark *mark, OXTPath *path);
	void dorawpathmark(OXTMark *mark, uint1 *commands, uint32_t command_count, int4 *ordinates, uint32_t point_count, bool p_evenodd);
	void dotextmark(OXTMark *mark);
	// Fills a rectangle behind what the mark is, as a shape with that fill
	void dofillbehind(OXTMark *p_mark, const OXTRectangle& p_rect, OXTMarkFill *p_fill);
	void doimagemark(OXTMark *mark);
	void dolinkmark(OXTMark *mark);

private:
	void transform_rect(const OXTRectangle& in_rect, OXTCustomPrinterRectangle& r_out_rect);

	void compute_clip(const OXTRectangle& clip_rect, OXTCustomPrinterRectangle& r_out_rect);

	// The device we are targetting (only valid during the 'render' method).
	OXTCustomPrintingDevice *m_device;

	// These are the transform factors to map the src to dst rect
	double m_scale_x, m_scale_y;
	double m_translate_x, m_translate_y;

	// This is the rectangle that defines the maximum area in device space that
	// can be used.
	OXTPrinterRectangle m_page_rect;

	// If this is true, an error has occurred during execute
	bool m_execute_error;

	// The untransformed rect and scale of current composite region
	OXTRectangle m_composite_rect;
	uint32_t m_composite_scale;

	// The compositing graphics context used to render into
	OXTGContextRef m_composite_context;
};

#endif
