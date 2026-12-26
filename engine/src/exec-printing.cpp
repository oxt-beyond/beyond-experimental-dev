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
#include "mcio.h"

#include "globals.h"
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

#if defined(__EMSCRIPTEN__)
#include "em-printer.h"
#endif

////////////////////////////////////////////////////////////////////////////////

static MCExecSetTypeElementInfo _kMCPrintingPrinterFeaturesElementInfo[] =
{
	{ "collate", PRINTER_FEATURE_COLLATE_BIT },
	{ "copies", PRINTER_FEATURE_COPIES_BIT },
	{ "color", PRINTER_FEATURE_COLOR_BIT },
	{ "duplex", PRINTER_FEATURE_DUPLEX_BIT },
};

static MCExecSetTypeInfo _kMCPrintingPrinterFeaturesTypeInfo =
{
	"Printing.PrinterFeatures",
	sizeof(_kMCPrintingPrinterFeaturesElementInfo) / sizeof(MCExecSetTypeElementInfo),
	_kMCPrintingPrinterFeaturesElementInfo
};

//////////

static MCExecEnumTypeElementInfo _kMCPrintingPrinterOrientationElementInfo[] =
{
	{ "portrait", PRINTER_ORIENTATION_PORTRAIT, false },
	{ "reverse portrait", PRINTER_ORIENTATION_REVERSE_PORTRAIT, false },
	{ "landscape", PRINTER_ORIENTATION_LANDSCAPE, false },
	{ "reverse landscape", PRINTER_ORIENTATION_REVERSE_LANDSCAPE, false },
};

static MCExecEnumTypeInfo _kMCPrintingPrinterOrientationTypeInfo =
{
	"Printing.PrinterOrientation",
	sizeof(_kMCPrintingPrinterOrientationElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCPrintingPrinterOrientationElementInfo
};

//////////

static MCExecEnumTypeElementInfo _kMCPrintingDuplexJobElementInfo[] =
{
	{ "none", PRINTER_DUPLEX_MODE_SIMPLEX, false },
	{ "short edge", PRINTER_DUPLEX_MODE_SHORT_EDGE, false },
	{ "long edge", PRINTER_DUPLEX_MODE_LONG_EDGE, false },
};

static MCExecEnumTypeInfo _kMCPrintingPrintJobDuplexTypeInfo =
{
	"Printing.PrintJobDuplex",
	sizeof(_kMCPrintingDuplexJobElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCPrintingDuplexJobElementInfo
};

//////////

static MCExecEnumTypeElementInfo _kMCPrintingPrinterLinkTypeElementInfo[] =
{
	{ "", kMCPrinterLinkUnspecified, false },
	{ "anchor", kMCPrinterLinkAnchor, false },
	{ "url", kMCPrinterLinkURI, false },
};

static MCExecEnumTypeInfo _kMCPrintingPrinterLinkTypeInfo =
{
	"Printing.PrinterLinkType",
	sizeof(_kMCPrintingPrinterLinkTypeElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCPrintingPrinterLinkTypeElementInfo
};

//////////

static MCExecEnumTypeElementInfo _kMCPrintingPrinterBookmarkInitialStateTypeElementInfo[] =
{
	{ "open", 0, false },
	{ "closed", 1, false },
};

static MCExecEnumTypeInfo _kMCPrintingPrinterBookmarkInitialStateTypeInfo =
{
	"Printing.PrinterBookmarkInitialState",
	sizeof(_kMCPrintingPrinterBookmarkInitialStateTypeElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCPrintingPrinterBookmarkInitialStateTypeElementInfo
};

//////////

struct MCPrintingPrintDeviceOutput
{
	MCPrinterOutputType type;
	MCStringRef location;
};

static void MCPrintingPrintDeviceOutputParse(MCExecContext& ctxt, MCStringRef p_input, MCPrintingPrintDeviceOutput *r_output)
{
	if (MCStringIsEqualToCString(p_input, "preview", kMCCompareCaseless))
	{
		r_output -> type = PRINTER_OUTPUT_PREVIEW;
		r_output -> location = nil;
		return;
	}
	
	if (MCStringIsEqualToCString(p_input, "device", kMCCompareCaseless))
	{
		r_output -> type = PRINTER_OUTPUT_DEVICE;
		r_output -> location = nil;
		return;
	}
	
	MCAutoStringRef t_head, t_tail;
	if (MCStringDivideAtChar(p_input, ':', kMCCompareExact, &t_head, &t_tail))
	{
		if (MCStringIsEqualToCString(*t_head, "file", kMCCompareCaseless))
		{
			r_output -> type = PRINTER_OUTPUT_FILE;
			r_output -> location = MCValueRetain(*t_tail);
			return;
		}
		
		ctxt . LegacyThrow(EE_PROPERTY_BADPRINTPROP, p_input);
		return;
	}
	
	ctxt . Throw();
}

static void MCPrintingPrintDeviceOutputFormat(MCExecContext& ctxt, const MCPrintingPrintDeviceOutput *p_input, MCStringRef& r_output)
{
	switch(p_input -> type)
	{
		case PRINTER_OUTPUT_DEVICE:
			if (MCStringCreateWithCString("device", r_output))
				return;
			break;
		case PRINTER_OUTPUT_PREVIEW:
			if (MCStringCreateWithCString("preview", r_output))
				return;
			break;
		case PRINTER_OUTPUT_SYSTEM:
			if (MCStringCreateWithCString("system", r_output))
				return;
			break;
		case PRINTER_OUTPUT_FILE:
			if (MCStringFormat(r_output, "file:%@", p_input -> location))
				return;
			break;
		default:
			MCAssert(false);
			break;
	}
	
	ctxt . Throw();
}

static void MCPrintingPrintDeviceOutputFree(MCExecContext& ctxt, MCPrintingPrintDeviceOutput *p_input)
{
	MCValueRelease(p_input -> location);
}

static MCExecCustomTypeInfo _kMCPrintingPrintDeviceOutputTypeInfo =
{
	"Printer.PrintDeviceOutput",
	sizeof(MCPrintingPrintDeviceOutput),
	(void *)MCPrintingPrintDeviceOutputParse,
	(void *)MCPrintingPrintDeviceOutputFormat,
	(void *)MCPrintingPrintDeviceOutputFree,
};

//////////

struct MCPrintingPrinterPageRange
{
	MCPrinterPageRangeCount count;
	MCInterval *ranges;
};

static void MCPrintingPrinterPageRangeParse(MCExecContext& ctxt, MCStringRef p_input, MCPrintingPrinterPageRange& r_output)
{
	if (MCStringIsEqualToCString(p_input, "all", kMCCompareCaseless) ||
		MCStringIsEmpty(p_input))
	{
		r_output . count = PRINTER_PAGE_RANGE_ALL;
		r_output . ranges = nil;
		return;
	}
	
	if (MCStringIsEqualToCString(p_input, "current", kMCCompareCaseless))
	{
		r_output . count = PRINTER_PAGE_RANGE_CURRENT;
		r_output . ranges = nil;
		return;
	}
	
	if (MCStringIsEqualToCString(p_input, "selection", kMCCompareCaseless))
	{
		r_output . count = PRINTER_PAGE_RANGE_SELECTION;
		r_output . ranges = nil;
		return;
	}
	
	bool t_error;
	t_error = false;
	
	MCInterval *t_ranges;
	int t_range_count;
	t_ranges = NULL;
	///////////////////////////////////////////
	uindex_t t_pos = 0;
	uindex_t t_comma, t_dash;
	t_range_count = 0;
	while (t_pos != MCStringGetLength(p_input) && !t_error)
	{
		// OXT-Beyond: "x-3" is taken as "-3" is, from 0. The number that "x"
		// does not give was whatever was in memory.
		int t_from = 0, t_to = 0;
		bool t_found_comma;
		t_found_comma = MCStringFirstIndexOfChar(p_input, ',', t_pos, kMCCompareExact, t_comma);
		if (t_found_comma)
		{
			if (MCStringSubstringContains(p_input, MCRangeMakeMinMax(t_pos, t_comma), MCSTR("-"), kMCCompareExact))
			{
				/* UNCHECKED */ MCStringFirstIndexOfChar(p_input, '-', t_pos, kMCCompareExact, t_dash);

				MCAutoStringRef t_substring_from;
				/* UNCHECKED */ MCStringCopySubstring(p_input, MCRangeMakeMinMax(t_pos, t_dash), &t_substring_from);
				t_error = !ctxt . ConvertToInteger(*t_substring_from, t_from);
				t_pos = t_dash + 1;

				MCAutoStringRef t_substring_to;
				/* UNCHECKED */ MCStringCopySubstring(p_input, MCRangeMakeMinMax(t_pos, t_comma), &t_substring_to);
				t_error = !ctxt . ConvertToInteger(*t_substring_to, t_to);
				t_pos = t_comma;
			}
			//case of no dash found before comma
			else
			{
				MCAutoStringRef t_substring;
				/* UNCHECKED */ MCStringCopySubstring(p_input, MCRangeMakeMinMax(t_pos, t_comma), &t_substring);
				t_error = !ctxt . ConvertToInteger(*t_substring, t_from);
				t_to = t_from;
				t_pos = t_comma;
			}
		}
		//case no comma exists after t_pos
		else
		{
			//case dash found after t_pos
			if (MCStringSubstringContains(p_input, MCRangeMakeMinMax(t_pos, MCStringGetLength(p_input)), MCSTR("-"), kMCCompareExact))
			{
				/* UNCHECKED */ MCStringFirstIndexOfChar(p_input, '-', t_pos, kMCCompareExact, t_dash);

				MCAutoStringRef t_substring_from;
				/* UNCHECKED */ MCStringCopySubstring(p_input, MCRangeMakeMinMax(t_pos, t_dash), &t_substring_from);
				t_error =  !ctxt . ConvertToInteger(*t_substring_from, t_from);
				t_pos = t_dash + 1;

				MCAutoStringRef t_substring_to;
				/* UNCHECKED */ MCStringCopySubstring(p_input, MCRangeMakeMinMax(t_pos, MCStringGetLength(p_input)), &t_substring_to);
				t_error = !ctxt . ConvertToInteger(*t_substring_to, t_to);
				t_pos = MCStringGetLength(p_input);
			}
			//case no dash after t_pos
			else
			{
				MCAutoStringRef t_substring;
				/* UNCHECKED */ MCStringCopySubstring(p_input, MCRangeMakeMinMax(t_pos, MCStringGetLength(p_input)), &t_substring);
				t_error = !ctxt . ConvertToInteger(*t_substring, t_from);
				t_to = t_from;
				// OXT-Beyond: the end of the list, not the comma before this
				// number, from which it was read again, for ever ("1,2")
				t_pos = MCStringGetLength(p_input);
			}
		}

		if (!t_error)
		{
			MCU_disjointrangeinclude(t_ranges, t_range_count, t_from, t_to);
			
			//t_pos index should contain a comma, or t_pos equals the length of the p_input string 
			if (MCStringGetNativeCharAtIndex(p_input, t_pos) == ',')
				t_pos = t_comma + 1;
			else if (t_pos != MCStringGetLength(p_input))
				t_error = true;
		}
	}

	if (!t_error)
	{
		r_output . count = t_range_count;
		r_output . ranges = t_ranges;
		return;
	}
	
    if (t_ranges != nil)
        MCMemoryDeallocate(t_ranges);
    
	ctxt . LegacyThrow(EE_PROPERTY_BADPRINTPROP);
}

static void MCPrintingPrinterPageRangeFormat(MCExecContext& ctxt, const MCPrintingPrinterPageRange& p_input, MCStringRef& r_output)
{
	switch(p_input . count)
	{
		case PRINTER_PAGE_RANGE_CURRENT:
			if (MCStringCreateWithCString("current", r_output))
				return;
			break;
		case PRINTER_PAGE_RANGE_SELECTION:
			if (MCStringCreateWithCString("selection", r_output))
				return;
			break;
		case PRINTER_PAGE_RANGE_ALL:
			if (MCStringCreateWithCString("all", r_output))
				return;
			break;
		default:
		{
			const MCInterval *t_ranges;
			t_ranges = MCPrintingGetPrinter() -> GetJobRanges();

            MCAutoListRef t_list;
            if (!MCListCreateMutable(',', &t_list))
                break;
            for (index_t i = 0; i < p_input . count; ++i)
            {
                if (t_ranges[i].from == t_ranges[i].to)
                {
                    if (!MCListAppendFormat(*t_list, "%d", t_ranges[i].from))
                        break;
                }
                else
                {
                    if (!MCListAppendFormat(*t_list, "%d-%d",
                                            t_ranges[i].from, t_ranges[i].to))
                        break;
                }
            }
            if (MCListCopyAsString(*t_list, r_output))
                return;
		}
		break;
	}
	
	ctxt . Throw();
}

static void MCPrintingPrinterPageRangeFree(MCExecContext& ctxt, MCPrintingPrinterPageRange& p_input)
{
	MCMemoryDeleteArray(p_input . ranges);
}

static MCExecCustomTypeInfo _kMCPrintingPrinterPageRangeTypeInfo =
{
	"Printing.PrinterPageRange",
	sizeof(MCPrintingPrinterPageRange),
	(void *)MCPrintingPrinterPageRangeParse,
	(void *)MCPrintingPrinterPageRangeFormat,
	(void *)MCPrintingPrinterPageRangeFree,
};

//////////

MCExecSetTypeInfo *kMCPrintingPrinterFeaturesTypeInfo = &_kMCPrintingPrinterFeaturesTypeInfo;
MCExecEnumTypeInfo *kMCPrintingPrinterOrientationTypeInfo = &_kMCPrintingPrinterOrientationTypeInfo;
MCExecEnumTypeInfo *kMCPrintingPrintJobDuplexTypeInfo = &_kMCPrintingPrintJobDuplexTypeInfo;
MCExecEnumTypeInfo *kMCPrintingPrinterLinkTypeInfo = &_kMCPrintingPrinterLinkTypeInfo;
MCExecEnumTypeInfo *kMCPrintingPrinterBookmarkInitialStateTypeInfo = &_kMCPrintingPrinterBookmarkInitialStateTypeInfo;
MCExecCustomTypeInfo *kMCPrintingPrintDeviceOutputTypeInfo = &_kMCPrintingPrintDeviceOutputTypeInfo;
MCExecCustomTypeInfo *kMCPrintingPrinterPageRangeTypeInfo = &_kMCPrintingPrinterPageRangeTypeInfo;

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the printer that scripts print with and ask about is the system's,
// except from 'open printing to pdf' until that job ends, when it is a printer
// that the job owns.
static MCPrinter *s_system_printer = nil;
static MCPrinter *s_job_printer = nil;

// The system's printer is made when a script first needs it. It then asks the
// default printer for its paper and what it can do, and Windows keeps a program
// waiting for a printer of the network that is asleep. (The engine did this as it
// started, also for an app that never prints.)
MCPrinter *MCPrintingGetPrinter(void)
{
	if (s_job_printer != nil)
		return s_job_printer;

	if (s_system_printer == nil)
	{
		// A handler may run while Windows waits, and has to find it here
		s_system_printer = MCscreen -> createprinter();
		s_system_printer -> Initialize();
	}

	return s_system_printer;
}

// Whether a script has needed one yet. Before that nothing is open and nothing is
// set, so to close, cancel or reset the printing is no reason to ask for it: the
// IDE closes the printing before it shows a script's error.
static bool MCPrintingHasPrinter(void)
{
	return s_job_printer != nil || s_system_printer != nil;
}

static void MCPrintingDropJobPrinter(void)
{
	delete s_job_printer;
	s_job_printer = nil;
}

void MCPrintingFinalize(void)
{
	// A job is still open when a script quits before it closes the printing
	if (s_job_printer != nil)
	{
		s_job_printer -> Finalize();
		MCPrintingDropJobPrinter();
	}

	if (s_system_printer != nil)
	{
		s_system_printer -> Finalize();
		delete s_system_printer;
		s_system_printer = nil;
	}
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingExecCancelPrinting(MCExecContext& ctxt) 
{
	if (!MCPrintingHasPrinter())
		return;

	MCPrintingGetPrinter() -> Cancel();
	MCPrintingDropJobPrinter();
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingExecResetPrinting(MCExecContext& ctxt)
{
	if (!MCPrintingHasPrinter())
	{
		// (the printer has its own settings when it is made)
		ctxt . SetTheResultToEmpty();
		return;
	}

	MCPrintingGetPrinter() -> Reset();
	MCPrintingDropJobPrinter();
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingExecPrintAnchor(MCExecContext& ctxt, MCStringRef p_name, MCPoint p_location)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return;

	MCPrintingGetPrinter() -> MakeAnchor(p_name, p_location . x, p_location . y);
}

void MCPrintingExecPrintLink(MCExecContext& ctxt, int p_type, MCStringRef p_target, MCRectangle p_area)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return;
		
	MCPrintingGetPrinter() -> MakeLink(p_target, p_area, (MCPrinterLinkType)p_type);
}

void MCPrintingExecPrintBookmark(MCExecContext& ctxt, MCStringRef p_title, MCPoint p_location, integer_t p_level, bool p_initially_closed)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return;
	
	MCPrintingGetPrinter() -> MakeBookmark(p_title, p_location . x, p_location . y, p_level, p_initially_closed);
}

void MCPrintingExecPrintUnicodeBookmark(MCExecContext& ctxt, MCDataRef p_title, MCPoint p_location, integer_t p_level, bool p_initially_closed)
{
	MCAutoStringRef t_title_string;
	if (MCStringDecode(p_title, kMCStringEncodingUTF16, false, &t_title_string))
	{
		MCPrintingExecPrintBookmark(ctxt, *t_title_string, p_location, p_level, p_initially_closed);
		return;
	}
	
	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

static bool MCPrintingBeginLayout(MCExecContext& ctxt, MCStack *p_stack)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return false;
	
	if (p_stack -> getopened() == 0)
	{
		ctxt . LegacyThrow(EE_PRINT_NOTOPEN);
		return false;
	}

	ctxt . SetTheResultToEmpty();

	MCU_watchcursor(ctxt . GetObject() -> getstack(), True);

	return true;
}

static void MCPrintingEndLayout(MCExecContext& ctxt)
{
	// MW-2007-12-17: [[ Bug 266 ]] The watch cursor must be reset before we
	//   return back to the caller.
	MCU_unwatchcursor(ctxt . GetObject() -> getstack(), True);
}

//////////

void MCPrintingExecPrintBreak(MCExecContext& ctxt)
{
	if (!MCPrintingBeginLayout(ctxt, MCdefaultstackptr))
		return;
		
	MCPrintingGetPrinter() -> Break();

	MCPrintingEndLayout(ctxt);
}

void MCPrintingExecPrintAllCards(MCExecContext& ctxt, MCStack *p_stack, bool p_only_marked)
{
	if (p_stack == nil)
		p_stack = MCdefaultstackptr;

	if (!MCPrintingBeginLayout(ctxt, p_stack))
		return;
		
	MCPrintingGetPrinter() -> LayoutStack(p_stack, p_only_marked, nil);

	MCPrintingEndLayout(ctxt);
}

void MCPrintingExecPrintRectOfAllCards(MCExecContext& ctxt, MCStack *p_stack, bool p_only_marked, MCPoint p_from, MCPoint p_to)
{
	if (p_stack == nil)
		p_stack = MCdefaultstackptr;
		
	if (!MCPrintingBeginLayout(ctxt, p_stack))
		return;
	
	MCRectangle t_src_rect;
	t_src_rect . x = p_from . x;
	t_src_rect . y = p_from . y;
	t_src_rect . width = p_to . x - p_from . x;
	t_src_rect . height = p_to . y - p_from . y;
	
	MCPrintingGetPrinter() -> LayoutStack(p_stack, p_only_marked, &t_src_rect);

	MCPrintingEndLayout(ctxt);
}

void MCPrintingExecPrintCard(MCExecContext& ctxt, MCCard *p_card)
{
	if (p_card == nil)
		p_card = MCdefaultstackptr -> getcurcard();

	if (!MCPrintingBeginLayout(ctxt, p_card -> getstack()))
		return;
		
	MCPrintingGetPrinter() -> LayoutCard(p_card, nil);

	MCPrintingEndLayout(ctxt);
}

void MCPrintingExecPrintRectOfCard(MCExecContext& ctxt, MCCard *p_card, MCPoint p_from, MCPoint p_to)
{
	if (p_card == nil)
		p_card = MCdefaultstackptr -> getcurcard();

	if (!MCPrintingBeginLayout(ctxt, p_card -> getstack()))
		return;
	
	MCRectangle t_src_rect;
	t_src_rect . x = p_from . x;
	t_src_rect . y = p_from . y;
    // SN-2014-11-03: [[ Bug 13913 ]] Use the correct coordinates
    // SN-2014-11-13: [[ Bug 13913 ]] Really, the right coordinates should be used...
    t_src_rect . width = p_to . x - p_from . x;
    t_src_rect . height = p_to . y - p_from . y;
	
	MCPrintingGetPrinter() -> LayoutCard(p_card, &t_src_rect);

	MCPrintingEndLayout(ctxt);
}

void MCPrintingExecPrintSomeCards(MCExecContext& ctxt, integer_t p_count)
{
	if (!MCPrintingBeginLayout(ctxt, MCdefaultstackptr))
		return;

	MCPrintingGetPrinter() -> LayoutCardSequence(MCdefaultstackptr, p_count, nil);

	MCPrintingEndLayout(ctxt);
}

void MCPrintingExecPrintRectOfSomeCards(MCExecContext& ctxt, integer_t p_count, MCPoint p_from, MCPoint p_to)
{
	if (!MCPrintingBeginLayout(ctxt, MCdefaultstackptr))
		return;
	
	MCRectangle t_src_rect;
	t_src_rect . x = p_from . x;
	t_src_rect . y = p_from . y;
    // SN-2015-03-10: [[ Bug 14814 ]] Same fix as for
    //  MCPrintingExecPrintRectOfCardIntoRect
	t_src_rect . width = p_to . x - p_from . x;
	t_src_rect . height = p_to . y - p_from . y;
	
	MCPrintingGetPrinter() -> LayoutCardSequence(MCdefaultstackptr, p_count, &t_src_rect);

	MCPrintingEndLayout(ctxt);
}

void MCPrintingExecPrintRectOfCardIntoRect(MCExecContext& ctxt, MCCard *p_card, MCPoint p_src_from, MCPoint p_src_to, MCRectangle p_dst_rect)
{
	if (p_card == nil)
		p_card = MCdefaultstackptr -> getcurcard();
		
	if (!MCPrintingBeginLayout(ctxt, p_card -> getstack()))
		return;

	MCRectangle t_src_rect;
	t_src_rect . x = p_src_from . x;
	t_src_rect . y = p_src_from . y;
    // SN-2015-03-10: [[ Bug 14814 ]] Use p_src_to - p_src_from coordinates
    //  to compute the width and height (not p_src_to - p_src_to).
	t_src_rect . width = p_src_to . x - p_src_from . x;
	t_src_rect . height = p_src_to. y - p_src_from . y;
	
	MCPrintingGetPrinter() -> Render(p_card, t_src_rect, p_dst_rect);

	MCPrintingEndLayout(ctxt);
}

void MCPrintingExecPrintCardIntoRect(MCExecContext& ctxt, MCCard *p_card, MCRectangle p_dst_rect)
{
	if (p_card == nil)
		p_card = MCdefaultstackptr -> getcurcard();
		
	if (!MCPrintingBeginLayout(ctxt, p_card -> getstack()))
		return;

	MCPrintingGetPrinter() -> Render(p_card, p_card -> getrect(), p_dst_rect);

	MCPrintingEndLayout(ctxt);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a printer takes its options as texts. A value that a script
// computed (a number, true or false, binary data) becomes the text that the
// script would see, and an array, which has none, an empty one. (An option of
// these kinds made the printing fail.)
struct MCPrintingOptionsContext
{
	MCExecContext *context;
	MCArrayRef texts;
};

static bool MCPrintingConvertOption(void *p_context, MCArrayRef p_options, MCNameRef p_key, MCValueRef p_value)
{
	MCPrintingOptionsContext *t_context;
	t_context = static_cast<MCPrintingOptionsContext *>(p_context);

	MCAutoStringRef t_text;
	return t_context -> context -> ConvertToString(p_value, &t_text) &&
			MCArrayStoreValue(t_context -> texts, true, p_key, *t_text);
}

void MCPrintingExecOpenPrintingToDestination(MCExecContext& ctxt, MCStringRef p_destination, MCStringRef p_filename, MCArrayRef p_options)
{
	MCAutoArrayRef t_options;
	if (p_options != nil)
	{
		MCPrintingOptionsContext t_context;
		t_context . context = &ctxt;
		if (!MCArrayCreateMutable(&t_options))
		{
			ctxt . Throw();
			return;
		}
		t_context . texts = *t_options;
		if (!MCArrayApply(p_options, MCPrintingConvertOption, &t_context))
		{
			ctxt . Throw();
			return;
		}
	}

#if defined(__EMSCRIPTEN__)
	// OXT-Beyond: a web standalone has no revpdfprinter library to load: its
	// own printer writes the PDF (em-printer.cpp)
	if (MCStringIsEqualToCString(p_destination, "pdf", kMCCompareCaseless) &&
		MCEmscriptenPDFPrinterCreate(p_filename, *t_options, s_job_printer))
	{
		MCPrintingExecOpenPrinting(ctxt);
		return;
	}
#endif

	MCCustomPrinter *t_printer;
	if (MCCustomPrinterCreate(p_destination, p_filename, *t_options, t_printer))
    {
		s_job_printer = t_printer;
		MCPrintingExecOpenPrinting(ctxt);
        return;
    }
    
    ctxt . LegacyThrow(EE_PRINT_UNKNOWNDST);
}

void MCPrintingExecOpenPrinting(MCExecContext& ctxt)
{
	if (ctxt . EnsurePrintingIsAllowed())
		MCPrintingGetPrinter() ->Open(false);
}

void MCPrintingExecOpenPrintingWithDialog(MCExecContext& ctxt, bool p_as_sheet)
{
	MCAutoStringRef t_result;
	if (MCPrintingGetPrinter()->ChoosePrinter(p_as_sheet, &t_result))
	{
        // PM-2014-11-04: [[ Bug 13915 ]] Make sure we do not print if user cancels        
        if (MCStringGetLength(*t_result) > 0)
            ctxt.SetTheResultToValue(MCN_cancel);
        else
        {
            ctxt.SetTheResultToEmpty();
            MCPrintingExecOpenPrinting(ctxt);
        }

		return;
	}

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingExecClosePrinting(MCExecContext& ctxt)
{
	if (!MCPrintingHasPrinter())
		return;

	MCPrintingGetPrinter() -> Close();
	// OXT-Beyond: 'open printing' nests (MCPrinter counts the opens), so the
	// 'close printing' that answers an inner 'open printing' only steps the
	// count down. A PDF (or other destination) printer is the job itself:
	// dropping it there threw the job away before its file was written, with
	// no error, and the outer 'close printing' then closed nothing. That is
	// what 'revPrintField' and 'revPrintText' did inside 'open printing to
	// pdf', since both open and close printing themselves. Only the close
	// that ends the job (GetJobPageNumber is -1 once no job is open) gives
	// the destination printer back.
	if (s_job_printer != nil && s_job_printer -> GetJobPageNumber() == -1)
		MCPrintingDropJobPrinter();
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingExecAnswerPageSetup(MCExecContext &ctxt, bool p_is_sheet)
{
	if (!MCSecureModeCanAccessPrinter())
	{
		ctxt.LegacyThrow(EE_PRINT_NOPERM);
		return;
	}

	MCAutoStringRef t_result;
	if (MCInterfaceWindowSettings() . system_print_selector && MCscreen->hasfeature(PLATFORM_FEATURE_OS_PRINT_DIALOGS))
	{
		if (!MCPrintingGetPrinter()->ChoosePaper(p_is_sheet, &t_result))
		{
			ctxt.Throw();
			return;
		}
	}
	else
	{
		MCDialogExecCustomAnswerDialog(ctxt, MCN_page_setup_dialog, MCN_pagesetup, p_is_sheet, nil, 0, &t_result);
		if (ctxt.HasError())
			return;
	}

	ctxt.SetItToValue(*t_result);

	if (MCStringGetLength(*t_result) > 0)
		ctxt.SetTheResultToValue(MCN_cancel);
	else
		ctxt.SetTheResultToEmpty();
}

//////////

void MCPrintingExecAnswerPrinter(MCExecContext &ctxt, bool p_is_sheet)
{
	if (!MCSecureModeCanAccessPrinter())
	{
		ctxt.LegacyThrow(EE_PRINT_NOPERM);
		return;
	}

	MCAutoStringRef t_result;
	if (MCInterfaceWindowSettings() . system_print_selector && MCscreen->hasfeature(PLATFORM_FEATURE_OS_PRINT_DIALOGS))
	{
		if (!MCPrintingGetPrinter()->ChoosePrinter(p_is_sheet, &t_result))
		{
			ctxt.Throw();
			return;
		}
	}
	else
	{
		MCDialogExecCustomAnswerDialog(ctxt, MCN_print_dialog, MCN_printer,
			p_is_sheet, nil, 0, &t_result);
		if (ctxt.HasError())
			return;
	}

	ctxt.SetItToValue(*t_result);

	if (MCStringGetLength(*t_result) > 0)
		ctxt.SetTheResultToValue(MCN_cancel);
	else
		ctxt.SetTheResultToEmpty();
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingGetPrintDeviceFeatures(MCExecContext& ctxt, unsigned int& r_features)
{
	r_features = MCPrintingGetPrinter() -> GetDeviceFeatures();
}

void MCPrintingSetPrintDeviceOutput(MCExecContext& ctxt, const MCPrintingPrintDeviceOutput& p_output)
{
	MCPrintingGetPrinter() -> SetDeviceOutput(p_output . type, p_output . location);
}

void MCPrintingGetPrintDeviceOutput(MCExecContext& ctxt, MCPrintingPrintDeviceOutput& r_output)
{
	MCPrinterOutputType t_output_type;
	t_output_type = MCPrintingGetPrinter() -> GetDeviceOutputType();
	
	if (t_output_type == PRINTER_OUTPUT_FILE)
	{
        // SN-2014-12-22: [[ Bug 14278 ]] Output location now stored as a UTF-8 string.
		if (!MCStringCreateWithBytes((byte_t*)MCPrintingGetPrinter() -> GetDeviceOutputLocation(), strlen(MCPrintingGetPrinter()->GetDeviceOutputLocation()), kMCStringEncodingUTF8, false, r_output . location))
		{
			ctxt . Throw();
			return;
		}
	}
	else
		r_output . location = nil;
	
	r_output . type = t_output_type;
}

void MCPrintingSetPrintPageOrientation(MCExecContext& ctxt, int p_orientation)
{
	MCPrintingGetPrinter() -> SetPageOrientation((MCPrinterOrientation)p_orientation);
}

void MCPrintingGetPrintPageOrientation(MCExecContext& ctxt, int& r_orientation)
{
	r_orientation = (int)MCPrintingGetPrinter() -> GetPageOrientation();
}

void MCPrintingSetPrintJobRanges(MCExecContext& ctxt, const MCPrintingPrinterPageRange& p_ranges)
{
	MCPrintingGetPrinter() -> SetJobRanges(p_ranges . count, p_ranges . ranges);
}

void MCPrintingGetPrintJobRanges(MCExecContext& ctxt, MCPrintingPrinterPageRange& r_ranges)
{
	MCPrinterPageRangeCount t_count;
	t_count = MCPrintingGetPrinter() -> GetJobRangeCount();
	
	if (t_count > 0)
	{
		if (MCMemoryNewArray(t_count, r_ranges . ranges))
		{
			MCMemoryCopy(r_ranges . ranges, MCPrintingGetPrinter() -> GetJobRanges(), sizeof(MCInterval) * t_count);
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

void MCPrintingSetPrintPageSize(MCExecContext& ctxt, integer_t p_value[2])
{
	MCPrintingGetPrinter() -> SetPageSize(p_value[0], p_value[1]);
}

void MCPrintingGetPrintPageSize(MCExecContext& ctxt, integer_t r_value[2])
{
	r_value[0] = MCPrintingGetPrinter()->GetPageWidth();
	r_value[1] = MCPrintingGetPrinter()->GetPageHeight();
}

void MCPrintingSetPrintPageScale(MCExecContext& ctxt, double p_value)
{
	MCPrintingGetPrinter() -> SetPageScale(p_value);
}

void MCPrintingGetPrintPageScale(MCExecContext& ctxt, double &r_value)
{
	r_value = MCPrintingGetPrinter() -> GetPageScale();
}

void MCPrintingGetPrintPageRectangle(MCExecContext& ctxt, MCRectangle &r_value)
{
	r_value = MCPrintingGetPrinter() -> GetPageRectangle();
}

void MCPrintingGetPrintJobName(MCExecContext& ctxt, MCStringRef &r_value)
{
	MCStringRef t_name;
	t_name = MCPrintingGetPrinter() -> GetJobName();
	r_value = MCValueRetain(t_name != nil ? t_name : kMCEmptyString);
}

void MCPrintingSetPrintJobName(MCExecContext& ctxt, MCStringRef p_value)
{
	MCPrintingGetPrinter() -> SetJobName(p_value);
}

void MCPrintingGetPrintJobCopies(MCExecContext& ctxt, integer_t &r_value)
{
	r_value = MCPrintingGetPrinter() -> GetJobCopies();
}

void MCPrintingSetPrintJobCopies(MCExecContext& ctxt, integer_t p_value)
{
	MCPrintingGetPrinter() -> SetJobCopies(p_value);
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingGetPrintJobCollate(MCExecContext& ctxt, bool &r_value)
{
	r_value = MCPrintingGetPrinter() -> GetJobCollate();
}

void MCPrintingSetPrintJobCollate(MCExecContext& ctxt, bool p_value)
{
	MCPrintingGetPrinter() -> SetJobCollate(p_value);
}

void MCPrintingGetPrintJobColor(MCExecContext& ctxt, bool &r_value)
{
	r_value = MCPrintingGetPrinter() -> GetJobColor();
}

void MCPrintingSetPrintJobColor(MCExecContext& ctxt, bool p_value)
{
	MCPrintingGetPrinter() -> SetJobColor(p_value);
}

// SN-2014-09-17: [[ Bug 13467 ]] When -1 is returned by the printer, we should get empty instead
void MCPrintingGetPrintJobPage(MCExecContext& ctxt, integer_t *&r_value)
{
    integer_t t_value;
	t_value = MCPrintingGetPrinter() -> GetJobPageNumber();
    if (t_value == -1)
        r_value = nil;
    else
        *r_value = t_value;
}

void MCPrintingGetPrintJobDuplex(MCExecContext& ctxt, intenum_t &r_value)
{
	r_value = (integer_t)MCPrintingGetPrinter() -> GetJobDuplex();
}

void MCPrintingSetPrintJobDuplex(MCExecContext& ctxt, intenum_t p_value)
{
	MCPrintingGetPrinter() -> SetJobDuplex((MCPrinterDuplexMode)p_value);
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingGetPrintDeviceRectangle(MCExecContext& ctxt, MCRectangle &r_rectangle)
{
	r_rectangle = MCPrintingGetPrinter() -> GetDeviceRectangle();
}

void MCPrintingGetPrintDeviceSettings(MCExecContext& ctxt, MCDataRef &r_settings)
{
	if (MCPrintingGetPrinter() -> CopyDeviceSettings(r_settings))
		return;

	ctxt . Throw();
}

void MCPrintingSetPrintDeviceSettings(MCExecContext& ctxt, MCDataRef p_settings)
{
	MCPrintingGetPrinter() -> SetDeviceSettings(p_settings);
}

void MCPrintingGetPrintDeviceName(MCExecContext& ctxt, MCStringRef &r_name)
{
	if (MCPrintingGetPrinter() -> CopyDeviceName(r_name))
		return;

	ctxt . Throw();
}

void MCPrintingSetPrintDeviceName(MCExecContext& ctxt, MCStringRef p_name)
{
	MCPrintingGetPrinter() -> SetDeviceName(p_name);
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingGetPrintCardBorders(MCExecContext& ctxt, bool &r_card_borders)
{
	r_card_borders = MCPrintingGetPrinter() -> GetLayoutShowBorders();
}

void MCPrintingSetPrintCardBorders(MCExecContext& ctxt, bool p_card_borders)
{
	MCPrintingGetPrinter() -> SetLayoutShowBorders(p_card_borders);
}

void MCPrintingGetPrintGutters(MCExecContext& ctxt, integer_t r_gutters[2])
{
	r_gutters[0] = MCPrintingGetPrinter() -> GetLayoutRowSpacing();
	r_gutters[1] = MCPrintingGetPrinter() -> GetLayoutColumnSpacing();
}

void MCPrintingSetPrintGutters(MCExecContext& ctxt, integer_t p_gutters[2])
{
	MCPrintingGetPrinter() -> SetLayoutSpacing(p_gutters[0], p_gutters[1]);
}

void MCPrintingGetPrintMargins(MCExecContext& ctxt, integer_t r_margins[4])
{
	r_margins[0] = MCPrintingGetPrinter() -> GetPageLeftMargin();
	r_margins[1] = MCPrintingGetPrinter() -> GetPageTopMargin();
	r_margins[2] = MCPrintingGetPrinter() -> GetPageRightMargin();
	r_margins[3] = MCPrintingGetPrinter() -> GetPageBottomMargin();
}

void MCPrintingSetPrintMargins(MCExecContext& ctxt, integer_t p_margins[4])
{
	MCPrintingGetPrinter() -> SetPageMargins(p_margins[0], p_margins[1], p_margins[2], p_margins[3]);
}

void MCPrintingGetPrintRowsFirst(MCExecContext& ctxt, bool &r_rows_first)
{
	r_rows_first = MCPrintingGetPrinter() -> GetLayoutRowsFirst();
}

void MCPrintingSetPrintRowsFirst(MCExecContext& ctxt, bool p_rows_first)
{
	MCPrintingGetPrinter() -> SetLayoutRowsFirst(p_rows_first);
}

void MCPrintingGetPrintScale(MCExecContext& ctxt, double &r_scale)
{
	// MW-2007-09-10: [[ Bug 5343 ]] Without this we get a crash :oD
	r_scale = MCPrintingGetPrinter() -> GetLayoutScale();
}

void MCPrintingSetPrintScale(MCExecContext& ctxt, double p_scale)
{
	MCPrintingGetPrinter() -> SetLayoutScale(p_scale);
}

void MCPrintingGetPrintRotated(MCExecContext& ctxt, bool &r_rotated)
{
	switch(MCPrintingGetPrinter() -> GetPageOrientation())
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

void MCPrintingSetPrintRotated(MCExecContext& ctxt, bool p_rotated)
{
	MCPrintingGetPrinter() -> SetPageOrientation(p_rotated ? PRINTER_ORIENTATION_LANDSCAPE : PRINTER_ORIENTATION_PORTRAIT);	
}

void MCPrintingGetPrintCommand(MCExecContext& ctxt, MCStringRef &r_command)
{	
	if (MCPrintingGetPrinter() -> GetDeviceCommand() == NULL)
		r_command = (MCStringRef)MCValueRetain(kMCEmptyString);
	else if (!MCStringCreateWithBytes((const byte_t *)MCPrintingGetPrinter() -> GetDeviceCommand(), strlen(MCPrintingGetPrinter() -> GetDeviceCommand()), kMCStringEncodingUTF8, false, r_command))
		ctxt . Throw();
}

void MCPrintingSetPrintCommand(MCExecContext& ctxt, MCStringRef p_command)
{
	MCPrintingGetPrinter() -> SetDeviceCommand(p_command);
}

void MCPrintingGetPrintFontTable(MCExecContext& ctxt, MCStringRef &r_table)
{
	// OK-2008-11-25: [[Bug 7475]] Null check needed to avoid crash
	const char *t_device_font_table;
	t_device_font_table = MCPrintingGetPrinter() -> GetDeviceFontTable();
	if (t_device_font_table == NULL)
		r_table = (MCStringRef)MCValueRetain(kMCEmptyString);
	else if (!MCStringCreateWithCString(t_device_font_table, r_table))
		ctxt . Throw();
}

void MCPrintingSetPrintFontTable(MCExecContext& ctxt, MCStringRef p_table)
{
	MCPrintingGetPrinter() -> SetDeviceFontTable(p_table);
}

////////////////////////////////////////////////////////////////////////////////

void MCPrintingGetPrinterNames(MCExecContext& ctxt, MCStringRef &r_names)
{
	if (!ctxt . EnsurePrintingIsAllowed())
		return;

	if (MCscreen -> listprinters(r_names))
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////
