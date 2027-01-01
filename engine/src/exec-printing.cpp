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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "globals.h"
#include "currentstacks.h"
#include "interface-settings.h"
#include "scriptpt.h"
#include "mode.h"
#include "handler.h"
#include "osspec.h"
#include "uidc.h"
#include "license.h"
#include "field.h"
#include "stack.h"
#include "card.h"
#include "printer.h"
#include "securemode.h"

#include "exec.h"

#include <vector>

#if defined(__EMSCRIPTEN__)
#include "em-printer.h"
#endif

////////////////////////////////////////////////////////////////////////////////

static OXTExecSetTypeElementInfo _kOXTPrintingPrinterFeaturesElementInfo[] =
{
	{ "collate", PRINTER_FEATURE_COLLATE_BIT },
	{ "copies", PRINTER_FEATURE_COPIES_BIT },
	{ "color", PRINTER_FEATURE_COLOR_BIT },
	{ "duplex", PRINTER_FEATURE_DUPLEX_BIT },
};

static OXTExecSetTypeInfo _kOXTPrintingPrinterFeaturesTypeInfo =
{
	"Printing.PrinterFeatures",
	sizeof(_kOXTPrintingPrinterFeaturesElementInfo) / sizeof(OXTExecSetTypeElementInfo),
	_kOXTPrintingPrinterFeaturesElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTPrintingPrinterOrientationElementInfo[] =
{
	{ "portrait", PRINTER_ORIENTATION_PORTRAIT, false },
	{ "reverse portrait", PRINTER_ORIENTATION_REVERSE_PORTRAIT, false },
	{ "landscape", PRINTER_ORIENTATION_LANDSCAPE, false },
	{ "reverse landscape", PRINTER_ORIENTATION_REVERSE_LANDSCAPE, false },
};

static OXTExecEnumTypeInfo _kOXTPrintingPrinterOrientationTypeInfo =
{
	"Printing.PrinterOrientation",
	sizeof(_kOXTPrintingPrinterOrientationElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTPrintingPrinterOrientationElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTPrintingDuplexJobElementInfo[] =
{
	{ "none", PRINTER_DUPLEX_MODE_SIMPLEX, false },
	{ "short edge", PRINTER_DUPLEX_MODE_SHORT_EDGE, false },
	{ "long edge", PRINTER_DUPLEX_MODE_LONG_EDGE, false },
};

static OXTExecEnumTypeInfo _kOXTPrintingPrintJobDuplexTypeInfo =
{
	"Printing.PrintJobDuplex",
	sizeof(_kOXTPrintingDuplexJobElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTPrintingDuplexJobElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTPrintingPrinterLinkTypeElementInfo[] =
{
	{ "", kOXTPrinterLinkUnspecified, false },
	{ "anchor", kOXTPrinterLinkAnchor, false },
	{ "url", kOXTPrinterLinkURI, false },
};

static OXTExecEnumTypeInfo _kOXTPrintingPrinterLinkTypeInfo =
{
	"Printing.PrinterLinkType",
	sizeof(_kOXTPrintingPrinterLinkTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTPrintingPrinterLinkTypeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTPrintingPrinterBookmarkInitialStateTypeElementInfo[] =
{
	{ "open", 0, false },
	{ "closed", 1, false },
};

static OXTExecEnumTypeInfo _kOXTPrintingPrinterBookmarkInitialStateTypeInfo =
{
	"Printing.PrinterBookmarkInitialState",
	sizeof(_kOXTPrintingPrinterBookmarkInitialStateTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTPrintingPrinterBookmarkInitialStateTypeElementInfo
};

//////////

struct OXTPrintingPrintDeviceOutput
{
	OXTPrinterOutputType type;
	OXTStringRef location;
};

static void OXTPrintingPrintDeviceOutputParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTPrintingPrintDeviceOutput *r_output)
{
	if (OXTStringIsEqualToCString(p_input, "preview", kOXTCompareCaseless))
	{
		r_output -> type = PRINTER_OUTPUT_PREVIEW;
		r_output -> location = nil;
		return;
	}
	
	if (OXTStringIsEqualToCString(p_input, "device", kOXTCompareCaseless))
	{
		r_output -> type = PRINTER_OUTPUT_DEVICE;
		r_output -> location = nil;
		return;
	}
	
	OXTAutoStringRef t_head, t_tail;
	if (OXTStringDivideAtChar(p_input, ':', kOXTCompareExact, &t_head, &t_tail))
	{
		if (OXTStringIsEqualToCString(*t_head, "file", kOXTCompareCaseless))
		{
			r_output -> type = PRINTER_OUTPUT_FILE;
			r_output -> location = OXTValueRetain(*t_tail);
			return;
		}
		
		ctxt . LegacyThrow(EE_PROPERTY_BADPRINTPROP, p_input);
		return;
	}
	
	ctxt . Throw();
}

static void OXTPrintingPrintDeviceOutputFormat(OXTExecContext& ctxt, const OXTPrintingPrintDeviceOutput *p_input, OXTStringRef& r_output)
{
	switch(p_input -> type)
	{
		case PRINTER_OUTPUT_DEVICE:
			if (OXTStringCreateWithCString("device", r_output))
				return;
			break;
		case PRINTER_OUTPUT_PREVIEW:
			if (OXTStringCreateWithCString("preview", r_output))
				return;
			break;
		case PRINTER_OUTPUT_SYSTEM:
			if (OXTStringCreateWithCString("system", r_output))
				return;
			break;
		case PRINTER_OUTPUT_FILE:
			if (OXTStringFormat(r_output, "file:%@", p_input -> location))
				return;
			break;
		default:
			OXTAssert(false);
			break;
	}
	
	ctxt . Throw();
}

static void OXTPrintingPrintDeviceOutputFree(OXTExecContext& ctxt, OXTPrintingPrintDeviceOutput *p_input)
{
	OXTValueRelease(p_input -> location);
}

static OXTExecCustomTypeInfo _kOXTPrintingPrintDeviceOutputTypeInfo =
{
	"Printer.PrintDeviceOutput",
	sizeof(OXTPrintingPrintDeviceOutput),
	(void *)OXTPrintingPrintDeviceOutputParse,
	(void *)OXTPrintingPrintDeviceOutputFormat,
	(void *)OXTPrintingPrintDeviceOutputFree,
};

//////////

struct OXTPrintingPrinterPageRange
{
	OXTPrinterPageRangeCount count;
	OXTInterval *ranges;
};

static void OXTPrintingPrinterPageRangeParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTPrintingPrinterPageRange& r_output)
{
	if (OXTStringIsEqualToCString(p_input, "all", kOXTCompareCaseless) ||
		OXTStringIsEmpty(p_input))
	{
		r_output . count = PRINTER_PAGE_RANGE_ALL;
		r_output . ranges = nil;
		return;
	}
	
	if (OXTStringIsEqualToCString(p_input, "current", kOXTCompareCaseless))
	{
		r_output . count = PRINTER_PAGE_RANGE_CURRENT;
		r_output . ranges = nil;
		return;
	}
	
	if (OXTStringIsEqualToCString(p_input, "selection", kOXTCompareCaseless))
	{
		r_output . count = PRINTER_PAGE_RANGE_SELECTION;
		r_output . ranges = nil;
		return;
	}
	
	bool t_error;
	t_error = false;
	
	bool t_no_memory;
	t_no_memory = false;
	
	OXTAutoMallocPointer<OXTInterval> t_ranges;
	int t_range_count;
	///////////////////////////////////////////
	uindex_t t_pos = 0;
	t_range_count = 0;
	while (t_pos != OXTStringGetLength(p_input) && !t_error)
	{
		// What is up to the next comma, or to the end, is a page or a range of them
		uindex_t t_end;
		if (!OXTStringFirstIndexOfChar(p_input, ',', t_pos, kOXTCompareExact, t_end))
			t_end = OXTStringGetLength(p_input);

		int t_from = 0, t_to = 0;
		uindex_t t_dash;
		if (OXTStringFirstIndexOfChar(p_input, '-', t_pos, kOXTCompareExact, t_dash) && t_dash < t_end)
		{
			OXTAutoStringRef t_substring_from, t_substring_to;
			if (!OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_pos, t_dash), &t_substring_from) ||
				!OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_dash + 1, t_end), &t_substring_to))
			{
				t_no_memory = true;
				break;
			}

			// OXT-Beyond: "x-3" is taken as "-3" is, from 0. The number that "x"
			// does not give was whatever was in memory.
			if (!ctxt . ConvertToInteger(*t_substring_from, t_from))
				t_from = 0;
			t_error = !ctxt . ConvertToInteger(*t_substring_to, t_to);
		}
		else
		{
			OXTAutoStringRef t_substring;
			if (!OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_pos, t_end), &t_substring))
			{
				t_no_memory = true;
				break;
			}
			t_error = !ctxt . ConvertToInteger(*t_substring, t_from);
			t_to = t_from;
		}

		if (!t_error)
		{
			OXTInterval *t_new_ranges;
			t_new_ranges = t_ranges . Release();
			t_no_memory = !OXTU_disjointrangeinclude(t_new_ranges, t_range_count, t_from, t_to);
			t_ranges . Reset(t_new_ranges);
			if (t_no_memory)
				break;
		}

		// (A comma is at the end if there is more)
		t_pos = t_end == OXTStringGetLength(p_input) ? t_end : t_end + 1;
	}

	if (t_no_memory)
	{
		ctxt . Throw();
		return;
	}

	if (!t_error)
	{
		r_output . count = t_range_count;
		r_output . ranges = t_ranges . Release();
		return;
	}
	
	ctxt . LegacyThrow(EE_PROPERTY_BADPRINTPROP);
}

static void OXTPrintingPrinterPageRangeFormat(OXTExecContext& ctxt, const OXTPrintingPrinterPageRange& p_input, OXTStringRef& r_output)
{
	switch(p_input . count)
	{
		case PRINTER_PAGE_RANGE_CURRENT:
			if (OXTStringCreateWithCString("current", r_output))
				return;
			break;
		case PRINTER_PAGE_RANGE_SELECTION:
			if (OXTStringCreateWithCString("selection", r_output))
				return;
			break;
		case PRINTER_PAGE_RANGE_ALL:
			if (OXTStringCreateWithCString("all", r_output))
				return;
			break;
		default:
		{
			const OXTInterval *t_ranges;
			t_ranges = OXTPrintingGetPrinter() -> GetJobRanges();

            OXTAutoListRef t_list;
            bool t_success;
            t_success = OXTListCreateMutable(',', &t_list);
            for (index_t i = 0; t_success && i < p_input . count; ++i)
            {
                if (t_ranges[i].from == t_ranges[i].to)
                    t_success = OXTListAppendFormat(*t_list, "%d", t_ranges[i].from);
                else
                    t_success = OXTListAppendFormat(*t_list, "%d-%d",
                                                    t_ranges[i].from, t_ranges[i].to);
            }
            if (t_success && OXTListCopyAsString(*t_list, r_output))
                return;
		}
		break;
	}
	
	ctxt . Throw();
}

static void OXTPrintingPrinterPageRangeFree(OXTExecContext& ctxt, OXTPrintingPrinterPageRange& p_input)
{
	OXTMemoryDeleteArray(p_input . ranges);
}

static OXTExecCustomTypeInfo _kOXTPrintingPrinterPageRangeTypeInfo =
{
	"Printing.PrinterPageRange",
	sizeof(OXTPrintingPrinterPageRange),
	(void *)OXTPrintingPrinterPageRangeParse,
	(void *)OXTPrintingPrinterPageRangeFormat,
	(void *)OXTPrintingPrinterPageRangeFree,
};

//////////

OXTExecSetTypeInfo *kOXTPrintingPrinterFeaturesTypeInfo = &_kOXTPrintingPrinterFeaturesTypeInfo;
OXTExecEnumTypeInfo *kOXTPrintingPrinterOrientationTypeInfo = &_kOXTPrintingPrinterOrientationTypeInfo;
OXTExecEnumTypeInfo *kOXTPrintingPrintJobDuplexTypeInfo = &_kOXTPrintingPrintJobDuplexTypeInfo;
OXTExecEnumTypeInfo *kOXTPrintingPrinterLinkTypeInfo = &_kOXTPrintingPrinterLinkTypeInfo;
OXTExecEnumTypeInfo *kOXTPrintingPrinterBookmarkInitialStateTypeInfo = &_kOXTPrintingPrinterBookmarkInitialStateTypeInfo;
OXTExecCustomTypeInfo *kOXTPrintingPrintDeviceOutputTypeInfo = &_kOXTPrintingPrintDeviceOutputTypeInfo;
OXTExecCustomTypeInfo *kOXTPrintingPrinterPageRangeTypeInfo = &_kOXTPrintingPrinterPageRangeTypeInfo;

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the printer that scripts print with and ask about is the system's,
// except from 'open printing to pdf' until that job ends, when it is a printer
// that the job owns.
static OXTPrinter *s_system_printer = nil;
static OXTPrinter *s_job_printer = nil;

// How many statements lay out cards at the moment, and the printers of the jobs that
// ended meanwhile (a widget that the card opens can run a handler): they are deleted
// when the last of these statements is done with them.
static uindex_t s_layouts = 0;
static std::vector<OXTPrinter *> s_ended;

// The system's printer is made when a script first needs it. It then asks the
// default printer for its paper and what it can do, and Windows keeps a program
// waiting for a printer of the network that is asleep. (The engine did this as it
// started, also for an app that never prints.)
OXTPrinter *OXTPrintingGetPrinter(void)
{
	if (s_job_printer != nil)
		return s_job_printer;

	if (s_system_printer == nil)
	{
		// A handler may run while Windows waits, and has to find it here
		s_system_printer = OXTscreen -> createprinter();
		s_system_printer -> Initialize();
	}

	return s_system_printer;
}

// Whether a script has needed one yet. Before that nothing is open and nothing is
// set, so to close, cancel or reset the printing is no reason to ask for it: the
// IDE closes the printing before it shows a script's error.
static bool OXTPrintingHasPrinter(void)
{
	return s_job_printer != nil || s_system_printer != nil;
}

static void OXTPrintingDeletePrinter(OXTPrinter *p_printer)
{
	p_printer -> Finalize();
	delete p_printer;
}

// If there is a job with a printer of its own, scripts print with the system's again
static void OXTPrintingDropJobPrinter(void)
{
	if (s_job_printer == nil)
		return;

	if (s_layouts > 0)
		s_ended . push_back(s_job_printer);
	else
		OXTPrintingDeletePrinter(s_job_printer);
	s_job_printer = nil;
}

static void OXTPrintingDeleteEnded(void)
{
	for (OXTPrinter *t_printer : s_ended)
		OXTPrintingDeletePrinter(t_printer);
	s_ended . clear();
}

void OXTPrintingFinalize(void)
{
	// A job is still open when a script quits before it closes the printing, also as a
	// card is printed
	s_layouts = 0;
	OXTPrintingDropJobPrinter();
	OXTPrintingDeleteEnded();

	if (s_system_printer != nil)
	{
		OXTPrintingDeletePrinter(s_system_printer);
		s_system_printer = nil;
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingExecCancelPrinting(OXTExecContext& ctxt) 
{
	if (!OXTPrintingHasPrinter())
		return;

	OXTPrintingGetPrinter() -> Cancel();
	OXTPrintingDropJobPrinter();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingExecResetPrinting(OXTExecContext& ctxt)
{
	if (!OXTPrintingHasPrinter())
	{
		// (the printer has its own settings when it is made)
		ctxt . SetTheResultToEmpty();
		return;
	}

	OXTPrintingGetPrinter() -> Reset();
	OXTPrintingDropJobPrinter();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingExecPrintAnchor(OXTExecContext& ctxt, OXTStringRef p_name, OXTPoint p_location)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return;

	OXTPrintingGetPrinter() -> MakeAnchor(p_name, p_location . x, p_location . y);
}

void OXTPrintingExecPrintLink(OXTExecContext& ctxt, int p_type, OXTStringRef p_target, OXTRectangle p_area)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return;
		
	OXTPrintingGetPrinter() -> MakeLink(p_target, p_area, (OXTPrinterLinkType)p_type);
}

void OXTPrintingExecPrintBookmark(OXTExecContext& ctxt, OXTStringRef p_title, OXTPoint p_location, integer_t p_level, bool p_initially_closed)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return;
	
	OXTPrintingGetPrinter() -> MakeBookmark(p_title, p_location . x, p_location . y, p_level, p_initially_closed);
}

void OXTPrintingExecPrintUnicodeBookmark(OXTExecContext& ctxt, OXTDataRef p_title, OXTPoint p_location, integer_t p_level, bool p_initially_closed)
{
	OXTAutoStringRef t_title_string;
	if (OXTStringDecode(p_title, kOXTStringEncodingUTF16, false, &t_title_string))
	{
		OXTPrintingExecPrintBookmark(ctxt, *t_title_string, p_location, p_level, p_initially_closed);
		return;
	}
	
	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTPrintingBeginLayout(OXTExecContext& ctxt, OXTStack *p_stack)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return false;
	
	if (p_stack -> getopened() == 0)
	{
		ctxt . LegacyThrow(EE_PRINT_NOTOPEN);
		return false;
	}

	ctxt . SetTheResultToEmpty();

	OXTU_watchcursor(ctxt . GetObject() -> getstack(), True);

	s_layouts++;
	return true;
}

static void OXTPrintingEndLayout(OXTExecContext& ctxt)
{
	s_layouts--;
	if (s_layouts == 0)
	{
		// (As when "close printing" was one of the things that happened meanwhile)
		if (s_job_printer != nil && s_job_printer -> GetJobPageNumber() == -1)
			OXTPrintingDropJobPrinter();
		OXTPrintingDeleteEnded();
	}

	// MW-2007-12-17: [[ Bug 266 ]] The watch cursor must be reset before we
	//   return back to the caller.
	OXTU_unwatchcursor(ctxt . GetObject() -> getstack(), True);
}

//////////

void OXTPrintingExecPrintBreak(OXTExecContext& ctxt)
{
	if (!OXTPrintingBeginLayout(ctxt, OXTDefaultStackGet()))
		return;
		
	OXTPrintingGetPrinter() -> Break();

	OXTPrintingEndLayout(ctxt);
}

void OXTPrintingExecPrintAllCards(OXTExecContext& ctxt, OXTStack *p_stack, bool p_only_marked)
{
	if (p_stack == nil)
		p_stack = OXTDefaultStackGet();

	if (!OXTPrintingBeginLayout(ctxt, p_stack))
		return;
		
	OXTPrintingGetPrinter() -> LayoutStack(p_stack, p_only_marked, nil);

	OXTPrintingEndLayout(ctxt);
}

void OXTPrintingExecPrintRectOfAllCards(OXTExecContext& ctxt, OXTStack *p_stack, bool p_only_marked, OXTPoint p_from, OXTPoint p_to)
{
	if (p_stack == nil)
		p_stack = OXTDefaultStackGet();
		
	if (!OXTPrintingBeginLayout(ctxt, p_stack))
		return;
	
	OXTRectangle t_src_rect;
	t_src_rect . x = p_from . x;
	t_src_rect . y = p_from . y;
	t_src_rect . width = p_to . x - p_from . x;
	t_src_rect . height = p_to . y - p_from . y;
	
	OXTPrintingGetPrinter() -> LayoutStack(p_stack, p_only_marked, &t_src_rect);

	OXTPrintingEndLayout(ctxt);
}

void OXTPrintingExecPrintCard(OXTExecContext& ctxt, OXTCard *p_card)
{
	if (p_card == nil)
		p_card = OXTDefaultStackGet() -> getcurcard();

	if (!OXTPrintingBeginLayout(ctxt, p_card -> getstack()))
		return;
		
	OXTPrintingGetPrinter() -> LayoutCard(p_card, nil);

	OXTPrintingEndLayout(ctxt);
}

void OXTPrintingExecPrintRectOfCard(OXTExecContext& ctxt, OXTCard *p_card, OXTPoint p_from, OXTPoint p_to)
{
	if (p_card == nil)
		p_card = OXTDefaultStackGet() -> getcurcard();

	if (!OXTPrintingBeginLayout(ctxt, p_card -> getstack()))
		return;
	
	OXTRectangle t_src_rect;
	t_src_rect . x = p_from . x;
	t_src_rect . y = p_from . y;
    // SN-2014-11-03: [[ Bug 13913 ]] Use the correct coordinates
    // SN-2014-11-13: [[ Bug 13913 ]] Really, the right coordinates should be used...
    t_src_rect . width = p_to . x - p_from . x;
    t_src_rect . height = p_to . y - p_from . y;
	
	OXTPrintingGetPrinter() -> LayoutCard(p_card, &t_src_rect);

	OXTPrintingEndLayout(ctxt);
}

void OXTPrintingExecPrintSomeCards(OXTExecContext& ctxt, integer_t p_count)
{
	if (!OXTPrintingBeginLayout(ctxt, OXTDefaultStackGet()))
		return;

	// (Fewer than none are none)
	OXTPrintingGetPrinter() -> LayoutCardSequence(OXTDefaultStackGet(), OXTMax(p_count, 0), nil);

	OXTPrintingEndLayout(ctxt);
}

void OXTPrintingExecPrintRectOfSomeCards(OXTExecContext& ctxt, integer_t p_count, OXTPoint p_from, OXTPoint p_to)
{
	if (!OXTPrintingBeginLayout(ctxt, OXTDefaultStackGet()))
		return;
	
	OXTRectangle t_src_rect;
	t_src_rect . x = p_from . x;
	t_src_rect . y = p_from . y;
    // SN-2015-03-10: [[ Bug 14814 ]] Same fix as for
    //  OXTPrintingExecPrintRectOfCardIntoRect
	t_src_rect . width = p_to . x - p_from . x;
	t_src_rect . height = p_to . y - p_from . y;
	
	OXTPrintingGetPrinter() -> LayoutCardSequence(OXTDefaultStackGet(), OXTMax(p_count, 0), &t_src_rect);

	OXTPrintingEndLayout(ctxt);
}

void OXTPrintingExecPrintRectOfCardIntoRect(OXTExecContext& ctxt, OXTCard *p_card, OXTPoint p_src_from, OXTPoint p_src_to, OXTRectangle p_dst_rect)
{
	if (p_card == nil)
		p_card = OXTDefaultStackGet() -> getcurcard();
		
	if (!OXTPrintingBeginLayout(ctxt, p_card -> getstack()))
		return;

	OXTRectangle t_src_rect;
	t_src_rect . x = p_src_from . x;
	t_src_rect . y = p_src_from . y;
    // SN-2015-03-10: [[ Bug 14814 ]] Use p_src_to - p_src_from coordinates
    //  to compute the width and height (not p_src_to - p_src_to).
	t_src_rect . width = p_src_to . x - p_src_from . x;
	t_src_rect . height = p_src_to. y - p_src_from . y;
	
	OXTPrintingGetPrinter() -> Render(p_card, t_src_rect, p_dst_rect);

	OXTPrintingEndLayout(ctxt);
}

void OXTPrintingExecPrintCardIntoRect(OXTExecContext& ctxt, OXTCard *p_card, OXTRectangle p_dst_rect)
{
	if (p_card == nil)
		p_card = OXTDefaultStackGet() -> getcurcard();
		
	if (!OXTPrintingBeginLayout(ctxt, p_card -> getstack()))
		return;

	OXTPrintingGetPrinter() -> Render(p_card, p_card -> getrect(), p_dst_rect);

	OXTPrintingEndLayout(ctxt);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a printer takes its options as texts. A value that a script
// computed (a number, true or false, binary data) becomes the text that the
// script would see, and an array, which has none, an empty one. (An option of
// these kinds made the printing fail.)
struct OXTPrintingOptionsContext
{
	OXTExecContext *context;
	OXTArrayRef texts;
};

static bool OXTPrintingConvertOption(void *p_context, OXTArrayRef p_options, OXTNameRef p_key, OXTValueRef p_value)
{
	OXTPrintingOptionsContext *t_context;
	t_context = static_cast<OXTPrintingOptionsContext *>(p_context);

	OXTAutoStringRef t_text;
	return t_context -> context -> ConvertToString(p_value, &t_text) &&
			OXTArrayStoreValue(t_context -> texts, true, p_key, *t_text);
}

void OXTPrintingExecOpenPrintingToDestination(OXTExecContext& ctxt, OXTStringRef p_destination, OXTStringRef p_filename, OXTArrayRef p_options)
{
	OXTAutoArrayRef t_options;
	if (p_options != nil)
	{
		OXTPrintingOptionsContext t_context;
		t_context . context = &ctxt;
		if (!OXTArrayCreateMutable(&t_options))
		{
			ctxt . Throw();
			return;
		}
		t_context . texts = *t_options;
		if (!OXTArrayApply(p_options, OXTPrintingConvertOption, &t_context))
		{
			ctxt . Throw();
			return;
		}
	}

	OXTPrinter *t_printer = nil;
#if defined(__EMSCRIPTEN__)
	// OXT-Beyond: a web standalone has no revpdfprinter library to load: its
	// own printer writes the PDF (em-printer.cpp)
	// (Without the name of a file there is none, and the destination is unknown)
	if (OXTStringIsEqualToCString(p_destination, "pdf", kOXTCompareCaseless) &&
		!OXTEmscriptenPDFPrinterCreate(p_filename, *t_options, t_printer))
		t_printer = nil;
#endif

	OXTCustomPrinter *t_custom_printer = nil;
	if (t_printer == nil &&
		MCCustomPrinterCreate(p_destination, p_filename, *t_options, t_custom_printer))
		t_printer = t_custom_printer;

	if (t_printer == nil)
	{
		ctxt . LegacyThrow(EE_PRINT_UNKNOWNDST);
		return;
	}

	// The job before it that is still open ends here, and its file has its pages. (The file
	// stayed empty, as nothing could close that job any more)
	while (s_job_printer != nil && s_job_printer -> GetJobPageNumber() != -1)
		s_job_printer -> Close();
	OXTPrintingDropJobPrinter();

	s_job_printer = t_printer;
	OXTPrintingExecOpenPrinting(ctxt);
}

void OXTPrintingExecOpenPrinting(OXTExecContext& ctxt)
{
	if (ctxt . EnsurePrintingIsAllowed())
		OXTPrintingGetPrinter() ->Open(false);
}

void OXTPrintingExecOpenPrintingWithDialog(OXTExecContext& ctxt, bool p_as_sheet)
{
	OXTAutoStringRef t_result;
	if (OXTPrintingGetPrinter()->ChoosePrinter(p_as_sheet, &t_result))
	{
        // PM-2014-11-04: [[ Bug 13915 ]] Make sure we do not print if user cancels        
        if (OXTStringGetLength(*t_result) > 0)
            ctxt.SetTheResultToValue(OXTN_cancel);
        else
        {
            ctxt.SetTheResultToEmpty();
            OXTPrintingExecOpenPrinting(ctxt);
        }

		return;
	}

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingExecClosePrinting(OXTExecContext& ctxt)
{
	if (!OXTPrintingHasPrinter())
		return;

	OXTPrintingGetPrinter() -> Close();
	// OXT-Beyond: 'open printing' nests (OXTPrinter counts the opens), so the
	// 'close printing' that answers an inner 'open printing' only steps the
	// count down. A PDF (or other destination) printer is the job itself:
	// dropping it there threw the job away before its file was written, with
	// no error, and the outer 'close printing' then closed nothing. That is
	// what 'revPrintField' and 'revPrintText' did inside 'open printing to
	// pdf', since both open and close printing themselves. Only the close
	// that ends the job (GetJobPageNumber is -1 once no job is open) gives
	// the destination printer back.
	if (s_job_printer != nil && s_job_printer -> GetJobPageNumber() == -1)
		OXTPrintingDropJobPrinter();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingExecAnswerPageSetup(OXTExecContext &ctxt, bool p_is_sheet)
{
	if (!OXTSecureModeCanAccessPrinter())
	{
		ctxt.LegacyThrow(EE_PRINT_NOPERM);
		return;
	}

	OXTAutoStringRef t_result;
	if (OXTInterfaceWindowSettings() . system_print_selector && OXTscreen->hasfeature(PLATFORM_FEATURE_OS_PRINT_DIALOGS))
	{
		if (!OXTPrintingGetPrinter()->ChoosePaper(p_is_sheet, &t_result))
		{
			ctxt.Throw();
			return;
		}
	}
	else
	{
		OXTDialogExecCustomAnswerDialog(ctxt, OXTN_page_setup_dialog, OXTN_pagesetup, p_is_sheet, nil, 0, &t_result);
		if (ctxt.HasError())
			return;
	}

	ctxt.SetItToValue(*t_result);

	if (OXTStringGetLength(*t_result) > 0)
		ctxt.SetTheResultToValue(OXTN_cancel);
	else
		ctxt.SetTheResultToEmpty();
}

//////////

void OXTPrintingExecAnswerPrinter(OXTExecContext &ctxt, bool p_is_sheet)
{
	if (!OXTSecureModeCanAccessPrinter())
	{
		ctxt.LegacyThrow(EE_PRINT_NOPERM);
		return;
	}

	OXTAutoStringRef t_result;
	if (OXTInterfaceWindowSettings() . system_print_selector && OXTscreen->hasfeature(PLATFORM_FEATURE_OS_PRINT_DIALOGS))
	{
		if (!OXTPrintingGetPrinter()->ChoosePrinter(p_is_sheet, &t_result))
		{
			ctxt.Throw();
			return;
		}
	}
	else
	{
		OXTDialogExecCustomAnswerDialog(ctxt, OXTN_print_dialog, OXTN_printer,
			p_is_sheet, nil, 0, &t_result);
		if (ctxt.HasError())
			return;
	}

	ctxt.SetItToValue(*t_result);

	if (OXTStringGetLength(*t_result) > 0)
		ctxt.SetTheResultToValue(OXTN_cancel);
	else
		ctxt.SetTheResultToEmpty();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingGetPrintDeviceFeatures(OXTExecContext& ctxt, unsigned int& r_features)
{
	r_features = OXTPrintingGetPrinter() -> GetDeviceFeatures();
}

void OXTPrintingSetPrintDeviceOutput(OXTExecContext& ctxt, const OXTPrintingPrintDeviceOutput& p_output)
{
	OXTPrintingGetPrinter() -> SetDeviceOutput(p_output . type, p_output . location);
}

void OXTPrintingGetPrintDeviceOutput(OXTExecContext& ctxt, OXTPrintingPrintDeviceOutput& r_output)
{
	OXTPrinterOutputType t_output_type;
	t_output_type = OXTPrintingGetPrinter() -> GetDeviceOutputType();
	
	if (t_output_type == PRINTER_OUTPUT_FILE)
	{
        // SN-2014-12-22: [[ Bug 14278 ]] Output location now stored as a UTF-8 string.
		if (!OXTStringCreateWithBytes((byte_t*)OXTPrintingGetPrinter() -> GetDeviceOutputLocation(), OXTCStringLength(OXTPrintingGetPrinter()->GetDeviceOutputLocation()), kOXTStringEncodingUTF8, false, r_output . location))
		{
			ctxt . Throw();
			return;
		}
	}
	else
		r_output . location = nil;
	
	r_output . type = t_output_type;
}

void OXTPrintingSetPrintPageOrientation(OXTExecContext& ctxt, int p_orientation)
{
	OXTPrintingGetPrinter() -> SetPageOrientation((OXTPrinterOrientation)p_orientation);
}

void OXTPrintingGetPrintPageOrientation(OXTExecContext& ctxt, int& r_orientation)
{
	r_orientation = (int)OXTPrintingGetPrinter() -> GetPageOrientation();
}

void OXTPrintingSetPrintJobRanges(OXTExecContext& ctxt, const OXTPrintingPrinterPageRange& p_ranges)
{
	OXTPrintingGetPrinter() -> SetJobRanges(p_ranges . count, p_ranges . ranges);
}

void OXTPrintingGetPrintJobRanges(OXTExecContext& ctxt, OXTPrintingPrinterPageRange& r_ranges)
{
	OXTPrinterPageRangeCount t_count;
	t_count = OXTPrintingGetPrinter() -> GetJobRangeCount();
	
	if (t_count > 0)
	{
		if (OXTMemoryNewArray(t_count, r_ranges . ranges))
		{
			OXTMemoryCopy(r_ranges . ranges, OXTPrintingGetPrinter() -> GetJobRanges(), sizeof(OXTInterval) * t_count);
			r_ranges . count = t_count;
			return;
		}
	}
	else
	{
		r_ranges . count = t_count;
		r_ranges . ranges = nil;
		return;
	}
	
	ctxt . Throw();

}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingSetPrintPageSize(OXTExecContext& ctxt, integer_t p_value[2])
{
	OXTPrintingGetPrinter() -> SetPageSize(p_value[0], p_value[1]);
}

void OXTPrintingGetPrintPageSize(OXTExecContext& ctxt, integer_t r_value[2])
{
	r_value[0] = OXTPrintingGetPrinter()->GetPageWidth();
	r_value[1] = OXTPrintingGetPrinter()->GetPageHeight();
}

void OXTPrintingSetPrintPageScale(OXTExecContext& ctxt, double p_value)
{
	OXTPrintingGetPrinter() -> SetPageScale(p_value);
}

void OXTPrintingGetPrintPageScale(OXTExecContext& ctxt, double &r_value)
{
	r_value = OXTPrintingGetPrinter() -> GetPageScale();
}

void OXTPrintingGetPrintPageRectangle(OXTExecContext& ctxt, OXTRectangle &r_value)
{
	r_value = OXTPrintingGetPrinter() -> GetPageRectangle();
}

void OXTPrintingGetPrintJobName(OXTExecContext& ctxt, OXTStringRef &r_value)
{
	OXTStringRef t_name;
	t_name = OXTPrintingGetPrinter() -> GetJobName();
	r_value = OXTValueRetain(t_name != nil ? t_name : kOXTEmptyString);
}

void OXTPrintingSetPrintJobName(OXTExecContext& ctxt, OXTStringRef p_value)
{
	OXTPrintingGetPrinter() -> SetJobName(p_value);
}

void OXTPrintingGetPrintJobCopies(OXTExecContext& ctxt, integer_t &r_value)
{
	r_value = OXTPrintingGetPrinter() -> GetJobCopies();
}

void OXTPrintingSetPrintJobCopies(OXTExecContext& ctxt, integer_t p_value)
{
	OXTPrintingGetPrinter() -> SetJobCopies(p_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingGetPrintJobCollate(OXTExecContext& ctxt, bool &r_value)
{
	r_value = OXTPrintingGetPrinter() -> GetJobCollate();
}

void OXTPrintingSetPrintJobCollate(OXTExecContext& ctxt, bool p_value)
{
	OXTPrintingGetPrinter() -> SetJobCollate(p_value);
}

void OXTPrintingGetPrintJobColor(OXTExecContext& ctxt, bool &r_value)
{
	r_value = OXTPrintingGetPrinter() -> GetJobColor();
}

void OXTPrintingSetPrintJobColor(OXTExecContext& ctxt, bool p_value)
{
	OXTPrintingGetPrinter() -> SetJobColor(p_value);
}

// SN-2014-09-17: [[ Bug 13467 ]] When -1 is returned by the printer, we should get empty instead
void OXTPrintingGetPrintJobPage(OXTExecContext& ctxt, integer_t *&r_value)
{
    integer_t t_value;
	t_value = OXTPrintingGetPrinter() -> GetJobPageNumber();
    if (t_value == -1)
        r_value = nil;
    else
        *r_value = t_value;
}

void OXTPrintingGetPrintJobDuplex(OXTExecContext& ctxt, intenum_t &r_value)
{
	r_value = (integer_t)OXTPrintingGetPrinter() -> GetJobDuplex();
}

void OXTPrintingSetPrintJobDuplex(OXTExecContext& ctxt, intenum_t p_value)
{
	OXTPrintingGetPrinter() -> SetJobDuplex((OXTPrinterDuplexMode)p_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingGetPrintDeviceRectangle(OXTExecContext& ctxt, OXTRectangle &r_rectangle)
{
	r_rectangle = OXTPrintingGetPrinter() -> GetDeviceRectangle();
}

void OXTPrintingGetPrintDeviceSettings(OXTExecContext& ctxt, OXTDataRef &r_settings)
{
	if (OXTPrintingGetPrinter() -> CopyDeviceSettings(r_settings))
		return;

	ctxt . Throw();
}

void OXTPrintingSetPrintDeviceSettings(OXTExecContext& ctxt, OXTDataRef p_settings)
{
	OXTPrintingGetPrinter() -> SetDeviceSettings(p_settings);
}

void OXTPrintingGetPrintDeviceName(OXTExecContext& ctxt, OXTStringRef &r_name)
{
	if (OXTPrintingGetPrinter() -> CopyDeviceName(r_name))
		return;

	ctxt . Throw();
}

void OXTPrintingSetPrintDeviceName(OXTExecContext& ctxt, OXTStringRef p_name)
{
	OXTPrintingGetPrinter() -> SetDeviceName(p_name);
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingGetPrintCardBorders(OXTExecContext& ctxt, bool &r_card_borders)
{
	r_card_borders = OXTPrintingGetPrinter() -> GetLayoutShowBorders();
}

void OXTPrintingSetPrintCardBorders(OXTExecContext& ctxt, bool p_card_borders)
{
	OXTPrintingGetPrinter() -> SetLayoutShowBorders(p_card_borders);
}

void OXTPrintingGetPrintGutters(OXTExecContext& ctxt, integer_t r_gutters[2])
{
	r_gutters[0] = OXTPrintingGetPrinter() -> GetLayoutRowSpacing();
	r_gutters[1] = OXTPrintingGetPrinter() -> GetLayoutColumnSpacing();
}

void OXTPrintingSetPrintGutters(OXTExecContext& ctxt, integer_t p_gutters[2])
{
	OXTPrintingGetPrinter() -> SetLayoutSpacing(p_gutters[0], p_gutters[1]);
}

void OXTPrintingGetPrintMargins(OXTExecContext& ctxt, integer_t r_margins[4])
{
	r_margins[0] = OXTPrintingGetPrinter() -> GetPageLeftMargin();
	r_margins[1] = OXTPrintingGetPrinter() -> GetPageTopMargin();
	r_margins[2] = OXTPrintingGetPrinter() -> GetPageRightMargin();
	r_margins[3] = OXTPrintingGetPrinter() -> GetPageBottomMargin();
}

void OXTPrintingSetPrintMargins(OXTExecContext& ctxt, integer_t p_margins[4])
{
	OXTPrintingGetPrinter() -> SetPageMargins(p_margins[0], p_margins[1], p_margins[2], p_margins[3]);
}

void OXTPrintingGetPrintRowsFirst(OXTExecContext& ctxt, bool &r_rows_first)
{
	r_rows_first = OXTPrintingGetPrinter() -> GetLayoutRowsFirst();
}

void OXTPrintingSetPrintRowsFirst(OXTExecContext& ctxt, bool p_rows_first)
{
	OXTPrintingGetPrinter() -> SetLayoutRowsFirst(p_rows_first);
}

void OXTPrintingGetPrintScale(OXTExecContext& ctxt, double &r_scale)
{
	// MW-2007-09-10: [[ Bug 5343 ]] Without this we get a crash :oD
	r_scale = OXTPrintingGetPrinter() -> GetLayoutScale();
}

void OXTPrintingSetPrintScale(OXTExecContext& ctxt, double p_scale)
{
	OXTPrintingGetPrinter() -> SetLayoutScale(p_scale);
}

void OXTPrintingGetPrintRotated(OXTExecContext& ctxt, bool &r_rotated)
{
	switch(OXTPrintingGetPrinter() -> GetPageOrientation())
	{
	case PRINTER_ORIENTATION_PORTRAIT:
	case PRINTER_ORIENTATION_REVERSE_PORTRAIT:
		r_rotated = false;
		break;
	case PRINTER_ORIENTATION_LANDSCAPE:
	case PRINTER_ORIENTATION_REVERSE_LANDSCAPE:
		r_rotated = true;
		break;
	}
}

void OXTPrintingSetPrintRotated(OXTExecContext& ctxt, bool p_rotated)
{
	OXTPrintingGetPrinter() -> SetPageOrientation(p_rotated ? PRINTER_ORIENTATION_LANDSCAPE : PRINTER_ORIENTATION_PORTRAIT);	
}

void OXTPrintingGetPrintCommand(OXTExecContext& ctxt, OXTStringRef &r_command)
{	
	if (OXTPrintingGetPrinter() -> GetDeviceCommand() == NULL)
		r_command = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
	else if (!OXTStringCreateWithBytes((const byte_t *)OXTPrintingGetPrinter() -> GetDeviceCommand(), OXTCStringLength(OXTPrintingGetPrinter() -> GetDeviceCommand()), kOXTStringEncodingUTF8, false, r_command))
		ctxt . Throw();
}

void OXTPrintingSetPrintCommand(OXTExecContext& ctxt, OXTStringRef p_command)
{
	OXTPrintingGetPrinter() -> SetDeviceCommand(p_command);
}

void OXTPrintingGetPrintFontTable(OXTExecContext& ctxt, OXTStringRef &r_table)
{
	// OK-2008-11-25: [[Bug 7475]] Null check needed to avoid crash
	const char *t_device_font_table;
	t_device_font_table = OXTPrintingGetPrinter() -> GetDeviceFontTable();
	if (t_device_font_table == NULL)
		r_table = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
	else if (!OXTStringCreateWithCString(t_device_font_table, r_table))
		ctxt . Throw();
}

void OXTPrintingSetPrintFontTable(OXTExecContext& ctxt, OXTStringRef p_table)
{
	OXTPrintingGetPrinter() -> SetDeviceFontTable(p_table);
}

////////////////////////////////////////////////////////////////////////////////

void OXTPrintingGetPrinterNames(OXTExecContext& ctxt, OXTStringRef &r_names)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return;

	if (OXTscreen -> listprinters(r_names))
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////
