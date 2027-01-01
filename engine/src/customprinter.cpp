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

// A printer that the engine drives itself (customprinter.h): its settings, its job and
// its pages. A PDF is made by one. What becomes of a drawing is in
// customprinter-context.cpp.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"

#include "globals.h"
#include "exec.h"
#include "printer.h"
#include "customprinter.h"
#include "customprinter-context.h"
#include "textlayout.h"

////////////////////////////////////////////////////////////////////////////////

class OXTCustomPrinterDevice: public OXTPrinterDevice
{
public:
	OXTCustomPrinterDevice(OXTCustomPrintingDevice *device);
	~OXTCustomPrinterDevice(void);

	const char *Error(void) const;

	OXTPrinterResult Start(const char *p_title, const char *p_filename, OXTArrayRef p_options);
	OXTPrinterResult Finish(void);

	OXTPrinterResult Cancel(void);
	OXTPrinterResult Show(void);

	OXTPrinterResult Begin(const OXTPrinterRectangle& src_rect, const OXTPrinterRectangle& dst_rect, OXTContext*& r_context);
	OXTPrinterResult End(OXTContext *context);

	OXTPrinterResult Anchor(const char *name, double x, double y);
	OXTPrinterResult Link(const char *dest, const OXTPrinterRectangle& area, OXTPrinterLinkType type);
	OXTPrinterResult Bookmark(const char *title, double x, double y, int depth, bool closed);

private:
	bool StartPage(void);

	bool m_cancelled;
	OXTCustomPrintingDevice *m_device;

	bool m_page_started;

	OXTPrinterRectangle m_page_rect;
	OXTPrinterRectangle m_src_rect;
	OXTPrinterRectangle m_dst_rect;
};

OXTCustomPrinterDevice::OXTCustomPrinterDevice(OXTCustomPrintingDevice *p_device)
{
	m_cancelled = false;
	m_page_started = false;
	m_device = p_device;
}

OXTCustomPrinterDevice::~OXTCustomPrinterDevice(void)
{
	// Regardless of anything else having happened, make sure we clear out the
	// text layout system.
	OXTTextLayoutFinalize();
}

const char *OXTCustomPrinterDevice::Error(void) const
{
	return m_device -> GetError();
}

struct convert_options_array_t
{
	uindex_t index;
	char **option_keys;
	char **option_values;
};

static bool convert_options_array(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	convert_options_array_t *ctxt;
	ctxt = (convert_options_array_t *)p_context;

	// OXT-Beyond: the texts are UTF-8. (They were native text, so that a title
	//   or an author in another alphabet became question marks.) The values are
	//   strings or names (OXTPrintingExecOpenPrintingToDestination).
	if (!OXTStringConvertToUTF8String(OXTNameGetString(p_key), ctxt -> option_keys[ctxt -> index]))
		return false;
    
    // SN-2014-08-11: [[ Bug 13146 ]] Also allow NameRef to be passed as options.
	OXTStringRef t_value;
    if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeName)
        t_value = OXTNameGetString((OXTNameRef)p_value);
    else if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeString)
        t_value = (OXTStringRef)p_value;
    else
        return false;
	
	if (!OXTStringConvertToUTF8String(t_value, ctxt -> option_values[ctxt -> index]))
		return false;
	
	ctxt -> index += 1;
	return true;
}

OXTPrinterResult OXTCustomPrinterDevice::Start(const char *p_title, const char *p_filename, OXTArrayRef p_options)
{
	OXTPrinterResult t_result;
	t_result = PRINTER_RESULT_SUCCESS;

	// Make sure the text system will initialize
	if (!OXTTextLayoutInitialize())
		return PRINTER_RESULT_FAILURE;

	// Now begin the document.
	OXTCustomPrinterDocument t_document;
	t_document . title = p_title;
	t_document . filename = p_filename;

	// Extract the option strings
	char **t_option_keys, **t_option_values;
	uint32_t t_option_count;
	t_option_keys = t_option_values = nil;
	t_option_count = 0;
	if (t_result == PRINTER_RESULT_SUCCESS && p_options != nil)
	{
		t_option_count = OXTArrayGetCount(p_options);
		if (!OXTMemoryNewArray(t_option_count, t_option_keys) ||
			!OXTMemoryNewArray(t_option_count, t_option_values))
			t_result = PRINTER_RESULT_ERROR;
	}
	
	if (t_result == PRINTER_RESULT_SUCCESS)
	{
		convert_options_array_t ctxt;
		ctxt . index = 0;
		ctxt . option_keys = t_option_keys;
		ctxt . option_values = t_option_values;
        
        // FG-2014-05-23: [[ Bugfix 12502 ]] Don't try to convert empty options
        if (p_options != nil && !OXTArrayIsEmpty(p_options))
        {
            if (!OXTArrayApply(p_options, convert_options_array, &ctxt))
                t_result = PRINTER_RESULT_ERROR;
        }
	}

	if (t_result == PRINTER_RESULT_SUCCESS)
	{
		t_document . option_count = t_option_count;
		t_document . option_keys = t_option_keys;
		t_document . option_values = t_option_values;
		if (!m_device -> BeginDocument(t_document))
			t_result = PRINTER_RESULT_ERROR;
	}

	// OXT-Beyond: the strings are made with malloc, so they are freed with
	//   OXTMemoryDeallocate, and whether or not the document could begin. (They
	//   were freed with delete, and not at all if an option's value could not
	//   be converted.)
	if (t_option_keys != nil && t_option_values != nil)
		for(uint32_t i = 0; i < t_option_count; i++)
		{
			OXTMemoryDeallocate(t_option_keys[i]);
			OXTMemoryDeallocate(t_option_values[i]);
		}

	OXTMemoryDeleteArray(t_option_values);
	OXTMemoryDeleteArray(t_option_keys);

	// No page has been started yet.
	m_page_started = false;

	return t_result;
}

OXTPrinterResult OXTCustomPrinterDevice::Finish(void)
{
	// If we are cancelled, do nothing
	if (m_cancelled)
		return PRINTER_RESULT_CANCEL;

	// If we are in an error state, do nothing
	if (m_device -> GetError() != nil)
		return PRINTER_RESULT_ERROR;

	// Finish the current page, if we are inside one
	if (m_page_started &&
		!m_device -> EndPage())
		return PRINTER_RESULT_ERROR;

	// Now finish the document
	if (!m_device -> EndDocument())
		return PRINTER_RESULT_ERROR;

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTCustomPrinterDevice::Cancel(void)
{
	// If we are cancelled, do nothing
	if (m_cancelled)
		return PRINTER_RESULT_CANCEL;

	// If we are in an error state, do nothing
	if (m_device -> GetError() != nil)
		return PRINTER_RESULT_ERROR;

	m_device -> AbortDocument();

	// Make sure don't call any more methods on the device
	m_cancelled = true;

	return PRINTER_RESULT_CANCEL;
}

OXTPrinterResult OXTCustomPrinterDevice::Show(void)
{
	// If we are cancelled, do nothing
	if (m_cancelled)
		return PRINTER_RESULT_CANCEL;

	// If we are in an error state, do nothing
	if (m_device -> GetError() != nil)
		return PRINTER_RESULT_ERROR;

	// If we aren't currently in a page, start one
	if (!m_page_started &&
		!StartPage())
		return PRINTER_RESULT_ERROR;

	// End the current page.
	if (!m_device -> EndPage())
		return PRINTER_RESULT_ERROR;

	m_page_started = false;

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTCustomPrinterDevice::Begin(const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, OXTContext*& r_context)
{
	// If we are cancelled, do nothing
	if (m_cancelled)
		return PRINTER_RESULT_CANCEL;

	// If we are in an error state, do nothing
	if (m_device -> GetError() != nil)
		return PRINTER_RESULT_ERROR;

	// Start a page if we aren't already in one
	if (!m_page_started)
		if (!StartPage())
			return PRINTER_RESULT_ERROR;

    // MW-2014-07-30: [[ Bug 12804 ]] Make sure we get left / top round the right way else clipping
    //   is wrong.
	// Calculate the convex integer hull of the source rectangle.
	OXTRectangle t_src_rect_hull;
	t_src_rect_hull . x = OXTRealToInteger<int2>(floor(p_src_rect . left));
	t_src_rect_hull . y = OXTRealToInteger<int2>(floor(p_src_rect . top));
	t_src_rect_hull . width = OXTRealToInteger<uint2>(ceil(p_src_rect . right) - floor(p_src_rect . left));
	t_src_rect_hull . height = OXTRealToInteger<uint2>(ceil(p_src_rect . bottom) - floor(p_src_rect . top));

	// Now create a custom meta context, targeting our device
	OXTCustomMetaContext *t_context;
	t_context = new (nothrow) OXTCustomMetaContext(t_src_rect_hull);
	if (t_context == nil)
		return PRINTER_RESULT_ERROR;

	m_src_rect = p_src_rect;
	m_dst_rect = p_dst_rect;

	// MW-2010-09-27: [[ Bug 8999 ]] Make sure we use the correct rectangle.
	OXTRectangle t_page_rect;
	t_page_rect = OXTPrintingGetPrinter() -> GetPageRectangle();
	m_page_rect . left = t_page_rect . x;
	m_page_rect . top = t_page_rect . y;
	m_page_rect . right = t_page_rect . x + t_page_rect . width;
	m_page_rect . bottom = t_page_rect . y + t_page_rect . height;

	r_context = t_context;

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTCustomPrinterDevice::End(OXTContext *p_raw_context)
{
	OXTCustomMetaContext *t_context;
	t_context = static_cast<OXTCustomMetaContext *>(p_raw_context);

	OXTPrinterResult t_result;
	t_result = PRINTER_RESULT_SUCCESS;

	// If we are in an error state, do nothing
	if (t_result == PRINTER_RESULT_SUCCESS &&
		m_cancelled)
		t_result = PRINTER_RESULT_CANCEL;

	if (t_result == PRINTER_RESULT_SUCCESS &&
		m_device -> GetError() != nil)
		t_result = PRINTER_RESULT_ERROR;

	// Attempt to render the meta surface
	if (t_result == PRINTER_RESULT_SUCCESS &&
		!t_context -> render(m_device, m_src_rect, m_dst_rect, m_page_rect))
		t_result = PRINTER_RESULT_ERROR;

	// Delete the context (since we 'own' it by virtue of creating it
	// in ::Begin)
	delete t_context;

	// Return the result
	return t_result;
}

OXTPrinterResult OXTCustomPrinterDevice::Anchor(const char *p_name, double p_x, double p_y)
{
	// If we are cancelled, do nothing
	if (m_cancelled)
		return PRINTER_RESULT_CANCEL;

	// If we are in an error state, do nothing
	if (m_device -> GetError() != nil)
		return PRINTER_RESULT_ERROR;

	// Start a page if we aren't already in one
	if (!m_page_started)
		if (!StartPage())
			return PRINTER_RESULT_ERROR;

	OXTCustomPrinterPoint t_location;
	t_location . x = p_x;
	t_location . y = p_y;
	if (!m_device -> MakeAnchor(t_location, p_name))
		return PRINTER_RESULT_ERROR;

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTCustomPrinterDevice::Link(const char *p_dest, const OXTPrinterRectangle& p_area, OXTPrinterLinkType p_type)
{
	// If we are cancelled, do nothing
	if (m_cancelled)
		return PRINTER_RESULT_CANCEL;

	// If we are in an error state, do nothing
	if (m_device -> GetError() != nil)
		return PRINTER_RESULT_ERROR;

	// Start a page if we aren't already in one
	if (!m_page_started)
		if (!StartPage())
			return PRINTER_RESULT_ERROR;

	OXTCustomPrinterRectangle t_rect;
	t_rect . left = p_area . left;
	t_rect . top = p_area . top;
	t_rect . right = p_area . right;
	t_rect . bottom = p_area . bottom;
	if (!m_device -> MakeLink(t_rect, p_dest, (OXTCustomPrinterLinkType)p_type))
		return PRINTER_RESULT_ERROR;

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTCustomPrinterDevice::Bookmark(const char *p_title, double p_x, double p_y, int p_depth, bool p_closed)
{
	// If we are cancelled, do nothing
	if (m_cancelled)
		return PRINTER_RESULT_CANCEL;

	// If we are in an error state, do nothing
	if (m_device -> GetError() != nil)
		return PRINTER_RESULT_ERROR;

	// Start a page if we aren't already in one
	if (!m_page_started)
		if (!StartPage())
			return PRINTER_RESULT_ERROR;

	OXTCustomPrinterPoint t_location;
	t_location . x = p_x;
	t_location . y = p_y;
	if (!m_device -> MakeBookmark(t_location, p_title, p_depth, p_closed))
		return PRINTER_RESULT_ERROR;

	return PRINTER_RESULT_SUCCESS;
}

bool OXTCustomPrinterDevice::StartPage(void)
{
	OXTCustomPrinterPage t_page;

	// MW-2010-06-07: [[ Bug 8662 ]] If the page is meant to be landscape, switch
	//   the width and height appropriately.
	if (OXTPrintingGetPrinter() -> GetPageOrientation() == PRINTER_ORIENTATION_LANDSCAPE ||
		OXTPrintingGetPrinter() -> GetPageOrientation() == PRINTER_ORIENTATION_REVERSE_LANDSCAPE)
	{
		t_page . width = OXTPrintingGetPrinter() -> GetPageHeight();
		t_page . height = OXTPrintingGetPrinter() -> GetPageWidth();
	}
	else
	{
		t_page . width = OXTPrintingGetPrinter() -> GetPageWidth();
		t_page . height = OXTPrintingGetPrinter() -> GetPageHeight();
	}

	t_page . scale = OXTPrintingGetPrinter() -> GetPageScale();
	
	if (!m_device -> BeginPage(t_page))
		return false;

	m_page_started = true;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTCustomPrinter::OXTCustomPrinter(OXTStringRef p_name, OXTCustomPrintingDevice *p_device)
{
	m_device_options = nil;
	m_device_name = OXTValueRetain(p_name);
	m_device = p_device;
}

OXTCustomPrinter::~OXTCustomPrinter(void)
{
	m_device -> Destroy();

	// We do this here since the OXTCustomPrinter instance has a limited lifetime - the
	// scope of a single print loop.
	Finalize();

	OXTValueRelease(m_device_name);
	OXTValueRelease(m_device_options);
}

void OXTCustomPrinter::SetDeviceOptions(OXTArrayRef p_options)
{
	OXTValueRelease(m_device_options);
	m_device_options = nil;

	if (p_options != nil)
		/* UNCHECKED */ OXTArrayCopy(p_options, m_device_options);
}

void OXTCustomPrinter::DoInitialize(void)
{
}

void OXTCustomPrinter::DoFinalize(void)
{
}

bool OXTCustomPrinter::DoReset(OXTStringRef p_name)
{
	return OXTStringIsEqualTo(p_name, m_device_name, kOXTStringOptionCompareCaseless);
}

bool OXTCustomPrinter::DoResetSettings(OXTDataRef p_settings)
{
	return OXTDataIsEmpty(p_settings);
}

bool OXTCustomPrinter::DoFetchName(OXTStringRef& r_name)
{
    return OXTStringCopy(m_device_name, r_name);
}

void OXTCustomPrinter::DoResync(void)
{
}

void OXTCustomPrinter::DoFetchSettings(void*& r_buffer, uint4& r_length)
{
	r_buffer = nil;
	r_length = 0;
}

OXTPrinterDialogResult OXTCustomPrinter::DoPrinterSetup(bool p_window_modal, Window p_owner)
{
	return PRINTER_DIALOG_RESULT_ERROR;
}

OXTPrinterDialogResult OXTCustomPrinter::DoPageSetup(bool p_window_modal, Window p_owner)
{
	return PRINTER_DIALOG_RESULT_ERROR;
}

OXTPrinterResult OXTCustomPrinter::DoBeginPrint(OXTStringRef p_document, OXTPrinterDevice*& r_device)
{
	OXTPrinterResult t_result;
	t_result = PRINTER_RESULT_SUCCESS;

	OXTCustomPrinterDevice *t_printer_device;
	t_printer_device = nil;
	if (t_result == PRINTER_RESULT_SUCCESS)
	{
		t_printer_device = new (nothrow) OXTCustomPrinterDevice(m_device);
		if (t_printer_device == nil)
			t_result = PRINTER_RESULT_ERROR;
	}
	
	if (t_result == PRINTER_RESULT_SUCCESS)
    {
        OXTAutoStringRefAsUTF8String t_doc;
        /* UNCHECKED */ t_doc . Lock(p_document);
        // OXT-Beyond: the file is this printer's own. (It was that of the script's
        //   printer, which is another when Linux's has its pages made by this one)
        t_result = t_printer_device -> Start(*t_doc, GetDeviceOutputLocation(), m_device_options);
    }

	if (t_result == PRINTER_RESULT_SUCCESS)
		r_device = t_printer_device;
	else
		delete t_printer_device;

	return t_result;
}

OXTPrinterResult OXTCustomPrinter::DoEndPrint(OXTPrinterDevice* p_device)
{
	OXTCustomPrinterDevice *t_device;
	t_device = static_cast<OXTCustomPrinterDevice *>(p_device);

	OXTPrinterResult t_result;
	t_result = t_device -> Finish();

	delete t_device;

	return t_result;
}

////////////////////////////////////////////////////////////////////////////////

typedef OXTCustomPrintingDevice *(*OXTCustomPrinterCreateProc)(void);

bool MCCustomPrinterCreate(OXTStringRef p_destination, OXTStringRef p_filename, OXTArrayRef p_options, OXTCustomPrinter*& r_printer)
{
	OXTCustomPrintingDevice *t_device;
	t_device = nil;
	if (OXTStringIsEqualToCString(p_destination, "pdf", kOXTCompareCaseless))
	{
		// To generalize/improve in the future if we open up the custom printing
		// device interface :o)
		static OXTCustomPrinterCreateProc s_revpdfprinter_create = nil;
        
        static OXTSAutoLibraryRef s_revpdfprinter;
		if (!s_revpdfprinter.IsSet())
		{
            &s_revpdfprinter = OXTU_library_load(OXTSTR("./revpdfprinter"));
            
			if (s_revpdfprinter.IsSet())
			{
				s_revpdfprinter_create = (OXTCustomPrinterCreateProc)OXTU_library_lookup(*s_revpdfprinter,
                                                                                       OXTSTR("MCCustomPrinterCreate"));
			}
		}

		if (s_revpdfprinter_create != nil)
			t_device = s_revpdfprinter_create();
		else
			t_device = nil;
	}

	if (t_device == nil)
    {
        return false;
    }

	// OXT-Beyond: the file's path is resolved as an opened file's is
	// (OXTS_open), so that "~" names the home folder on Linux and macOS:
	// "open printing to pdf" took it for a folder named "~" in the default
	// folder, and printing to "~/Documents/x.pdf" failed. A relative path
	// names the file it did, in the default folder, and an empty one is
	// left empty (resolved, it would name the default folder itself)
	OXTAutoStringRef t_resolved_path, t_native_path;
	if (p_filename != nil)
	{
		if (OXTStringIsEmpty(p_filename) ||
			!OXTS_resolvepath(p_filename, &t_resolved_path))
			t_resolved_path = p_filename;
		/* UNCHECKED */ OXTS_pathtonative(*t_resolved_path, &t_native_path);
	}

	OXTCustomPrinter *t_printer;
	t_printer = new (nothrow) OXTCustomPrinter(p_destination, t_device);
	t_printer -> Initialize();
	t_printer -> SetDeviceName(p_destination);
	t_printer -> SetDeviceOutput(PRINTER_OUTPUT_FILE, *t_native_path);
	t_printer -> SetDeviceOptions(p_options);

	// (the pages are as they are set for the printer)
	OXTPrinter *t_current;
	t_current = OXTPrintingGetPrinter();
	t_printer -> SetPageSize(t_current -> GetPageWidth(), t_current -> GetPageHeight());
	t_printer -> SetPageOrientation(t_current -> GetPageOrientation());
	t_printer -> SetPageMargins(t_current -> GetPageLeftMargin(), t_current -> GetPageTopMargin(), t_current -> GetPageRightMargin(), t_current -> GetPageBottomMargin());
	t_printer -> SetPageScale(t_current -> GetPageScale());
	t_printer -> SetLayoutShowBorders(t_current -> GetLayoutShowBorders());
	t_printer -> SetLayoutSpacing(t_current -> GetLayoutRowSpacing(), t_current -> GetLayoutColumnSpacing());
	t_printer -> SetLayoutRowsFirst(t_current -> GetLayoutRowsFirst());
	t_printer -> SetLayoutScale(t_current -> GetLayoutScale());
	
	// MW-2010-09-27: [[ Bug 8999 ]] Make sure the device rectangle reflects the page rectangle.
	t_printer -> SetDeviceRectangle(t_printer -> GetPageRectangle());

	r_printer = t_printer;

	return true;
}
