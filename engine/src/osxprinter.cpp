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

// The printers of the Mac: their settings and their jobs. The drawing is in
// osxprinter-drawing.cpp, and the dialogs are in mac-printer.mm.

#include "osxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "exec.h"
#include "stack.h"
#include "currentstacks.h"
#include "card.h"
#include "oxterror.h"
#include "util.h"
#include "globals.h"
#include "printer.h"

#include "osxprinter.h"
#include "osxprinter-drawing.h"
#include "osspec.h"

#include "debug.h"

#include "platform.h"

#include <cups/ppd.h>
#include <pwd.h>

///////////////////////////////////////////////////////////////////////////////

#define PDEBUG(a, b)

///////////////////////////////////////////////////////////////////////////////

// SN-2014-12-22: [[ Bug 14278 ]] Parameter added to choose a UTF-8 string.
extern char *osx_cfstring_to_cstring(CFStringRef p_string, bool p_release = true, bool p_utf8_string = false);
///////////////////////////////////////////////////////////////////////////////

void OXTMacOSXPrinter::DoInitialize(void)
{
	m_valid = false;
	m_only_gray = false;

	m_printer = NULL;
	m_session = NULL;
	m_page_format = NULL;
	m_settings = NULL;
	m_paper = NULL;
	
	Reset(kOXTEmptyString, NULL, NULL);
}

void OXTMacOSXPrinter::DoFinalize(void)
{
	if (m_printer != NULL)
	{
		PMRelease(m_printer);
		m_printer = NULL;
	}

	if (m_settings != NULL)
	{
		PMRelease(m_settings);
		m_settings = NULL;
	}

	if (m_page_format != NULL)
	{
		PMRelease(m_page_format);
		m_page_format = NULL;
	}

	if (m_session != NULL)
	{
		PMRelease(m_session);
		m_session = NULL;
	}
	
	if (m_paper != NULL)
	{
		PMRelease(m_paper);
		m_paper = NULL;
	}

	m_valid = false;
}

bool OXTMacOSXPrinter::DoReset(OXTStringRef p_name)
{
	return Reset(p_name, NULL, NULL);
}

bool OXTMacOSXPrinter::DoResetSettings(OXTDataRef p_settings)
{
	if (OXTDataIsEmpty(p_settings))
		return Reset(kOXTEmptyString, NULL, NULL);

	bool t_success;
	t_success = true;

	OXTDictionary t_dictionary;
	if (t_success)	
		t_success = t_dictionary . Unpickle(OXTDataGetBytePtr(p_settings), OXTDataGetLength(p_settings));

	OXTAutoStringRef t_name;
	if (t_success)
		t_success = OXTPrinterSettingsCopyName(t_dictionary, &t_name);

	OXTString t_settings_data;
	if (t_success)
		t_success = t_dictionary . Get('OSXS', t_settings_data);

	OXTString t_page_format_data;
	if (t_success)
		t_success = t_dictionary . Get('OSXP', t_page_format_data);

	PMPrintSettings t_settings;
	t_settings = NULL;
	if (t_success)
	{
        CFDataRef t_data = CFDataCreate(NULL, (const UInt8*)t_settings_data.getstring(), t_settings_data.getlength());
        if (t_data == nil || noErr != PMPrintSettingsCreateWithDataRepresentation(t_data, &t_settings))
            t_success = false;
        if (t_data != nil)
            CFRelease(t_data);
	}

	PMPageFormat t_page_format;
	t_page_format = NULL;
	if (t_success)
	{
        CFDataRef t_data = CFDataCreate(NULL, (const UInt8*)t_page_format_data.getstring(), t_page_format_data.getlength());
        if (t_data == nil || noErr != PMPageFormatCreateWithDataRepresentation(t_data, &t_page_format))
            t_success = false;
        if (t_data != nil)
            CFRelease(t_data);
	}

	if (t_success)
		t_success = Reset(*t_name, t_settings, t_page_format);
	else
	{
		if (t_settings != NULL)
			PMRelease(t_settings);
		if (t_page_format != NULL)
			PMRelease(t_page_format);
	}

	return t_success;
}

void OXTMacOSXPrinter::DoFetchSettings(void*& r_buffer, uint4& r_length)
{
	OXTDictionary t_dictionary;

	bool t_success;
	t_success = m_valid;

	GetProperties(false);

	if (t_success)
	{
        CFDataRef t_flattened;
        if (PMPageFormatCreateDataRepresentation(m_page_format, &t_flattened, kPMDataFormatXMLDefault) == noErr)
        {
            t_dictionary.Set('OSXP', OXTString((const char*)CFDataGetBytePtr(t_flattened), CFDataGetLength(t_flattened)));
            CFRelease(t_flattened);
        }
        else
            t_success = false;
	}

	if (t_success)
	{
        CFDataRef t_flattened;
        if (PMPrintSettingsCreateDataRepresentation(m_settings, &t_flattened, kPMDataFormatXMLDefault) == noErr)
        {
            t_dictionary.Set('OSXS', OXTString((const char*)CFDataGetBytePtr(t_flattened), CFDataGetLength(t_flattened)));
            CFRelease(t_flattened);
        }
        else
            t_success = false;
	}

	OXTAutoStringRef t_name;
	if (t_success)
		t_success = DoFetchName(&t_name);

	if (t_success)
		t_success = OXTPrinterSettingsSetName(t_dictionary, *t_name);

	if (t_success)
		t_dictionary . Pickle(r_buffer, r_length);
	else
	{
		r_buffer = NULL;
		r_length = 0;
	}
}

bool OXTMacOSXPrinter::DoFetchName(OXTStringRef& r_name)
{
	// (the name belongs to the printer: it isn't released here, Bug 5346)
	CFStringRef t_name;
	t_name = NULL;
	if (m_valid && m_printer != NULL)
		t_name = PMPrinterGetName(m_printer);

	// OXT-Beyond: with no printer at all the system has a general one, whose name
	//   is a space
	if (t_name == NULL || CFStringCompare(t_name, CFSTR(" "), 0) == kCFCompareEqualTo)
		return OXTStringCopy(kOXTEmptyString, r_name);

	return OXTStringCreateWithCFStringRef(t_name, r_name);
}

void OXTMacOSXPrinter::DoResync(void)
{
	if (!m_resync)
		return;

	GetProperties(false);
}

OXTPrinterDialogResult OXTMacOSXPrinter::DoPrinterSetup(bool p_window_modal, Window p_owner)
{
	return DoDialog(p_window_modal, p_owner, true);
}

OXTPrinterDialogResult OXTMacOSXPrinter::DoPageSetup(bool p_window_modal, Window p_owner)
{
	return DoDialog(p_window_modal, p_owner, false);
}

OXTPrinterResult OXTMacOSXPrinter::DoBeginPrint(OXTStringRef p_document_name, OXTPrinterDevice*& r_device)
{
	if (!m_valid)
		return PRINTER_RESULT_ERROR;

	// OXT-Beyond: a file that can't be written (its folder is not there, say) is an
	//   error. (The system leaves the output as it was, and that was the printer.)
	if (!GetProperties(true))
		return PRINTER_RESULT_ERROR;

	OXTMacOSXPrinterDevice *t_device;
	t_device = new (nothrow) OXTMacOSXPrinterDevice;

	OXTPrinterResult t_result;
	t_result = t_device -> Start(m_session, m_settings, m_page_format, GetJobColor());
	r_device = t_device;

	return t_result;
}

OXTPrinterResult OXTMacOSXPrinter::DoEndPrint(OXTPrinterDevice* p_device)
{
	OXTPrinterResult t_result;
	t_result = static_cast<OXTMacOSXPrinterDevice *>(p_device) -> Finish();

	delete static_cast<OXTMacOSXPrinterDevice *>(p_device);

	return t_result;
}

///////////////////////////////////////////////////////////////////////////////

bool OXTMacOSXPrinter::Reset(OXTStringRef p_name, PMPrintSettings p_settings, PMPageFormat p_page_format)
{
	bool t_success;
	t_success = true;

	// Convert the name to a core-foundation string - this is because the
	// PMPrinter object returns names in this form.
	//
	CFStringRef t_name;
	t_name = NULL;
	// OXT-Beyond: (a space was the name when there was no printer, and settings that
	//   were saved then have it)
	if (t_success && !OXTStringIsEmpty(p_name) && !OXTStringIsEqualToCString(p_name, " ", kOXTStringOptionCompareExact))
		t_success = OXTStringConvertToCFStringRef(p_name, t_name);

	// Fetch the list of available PMPrinters on the current system.
	//
	CFArrayRef t_printers;
	t_printers = NULL;
	if (t_success)
	{
		OSErr t_err;
		t_err = PMServerCreatePrinterList(kPMServerLocal, &t_printers);
		if (t_err != noErr)
			t_success = false;
	}

	// Search the list of printers for either:
	//   (a) The default printer if p_name == NULL
	//   (b) The printer with the given name
	//
	PMPrinter t_printer;
	t_printer = NULL;
	if (t_success)
	{
		for(CFIndex i = 0; i < CFArrayGetCount(t_printers); ++i)
		{
			PMPrinter t_printer_to_test;
			t_printer_to_test = (PMPrinter)CFArrayGetValueAtIndex(t_printers, i);
			if (t_name == NULL && PMPrinterIsDefault(t_printer_to_test))
			{
				t_printer = t_printer_to_test;
				break;
			}
			else if (t_name != NULL && CFStringCompare(t_name, PMPrinterGetName(t_printer_to_test), kCFCompareCaseInsensitive) == kCFCompareEqualTo)
			{
				t_printer = t_printer_to_test;
				break;
			}
		}
	}

	// OXT-Beyond: when the printer that is asked for is not there, the default one
	//   takes its place, as ever, and what called this is told.
	bool t_found;
	t_found = t_name == NULL || t_printer != NULL;

	// Create the print session object
	//
	PMPrintSession t_session;
	t_session = NULL;
	if (t_success)
	{
		OSErr t_err;
		t_err = PMCreateSession(&t_session);
		if (t_err != noErr)
			t_success = false;
	}

	// Create the print settings object
	//
	PMPrintSettings t_settings;
	t_settings = p_settings;
	if (t_success && t_settings == NULL)
	{
		OSErr t_err;
		t_err = PMCreatePrintSettings(&t_settings);
		if (t_err != noErr)
			t_success = false;
	}

	// Create the page format object
	//
	PMPageFormat t_page_format;
	t_page_format = p_page_format;
	if (t_success && t_page_format == NULL)
	{
		OSErr t_err;
		t_err = PMCreatePageFormat(&t_page_format);
		if (t_err != noErr)
			t_success = false;
	}

	// Set the session printer
	//   On <  10.3 we use PMSessionSetCurrentPrinter with the printer name
	//   On >= 10.3 we use PMSessionSetCurrentPMPrinter
	if (t_success && t_printer != NULL)
	{
        if (PMSessionSetCurrentPMPrinter(t_session, t_printer) != noErr)
			t_success = false;
	}

	// Default the print settings
	//
	if (t_success)
	{
		OSErr t_err;
		t_err = p_settings != NULL ? PMSessionValidatePrintSettings(t_session, t_settings, NULL) : PMSessionDefaultPrintSettings(t_session, t_settings);
		if (t_err != noErr)
			t_success = false;
	}

	// Default the page setup
	//
	if (t_success)
	{
		OSStatus t_err;
		t_err = p_page_format != NULL ? PMSessionValidatePageFormat(t_session, t_page_format, NULL) : PMSessionDefaultPageFormat(t_session, t_page_format);
		if (t_err != noErr)
			t_success = false;
	}

	PMPaper t_paper;
	t_paper = NULL;
	if (t_success)
	{
		OSStatus t_err;
		t_err = PMGetPageFormatPaper(t_page_format, &t_paper);
		if (t_err != noErr)
			t_success = false;
		else
			PMRetain(t_paper);
	}

	if (t_success)
	{
		if (m_printer != NULL)
			PMRelease(m_printer);
		if (m_session != NULL)
			PMRelease(m_session);
		if (m_settings != NULL)
			PMRelease(m_settings);
		if (m_page_format != NULL)
			PMRelease(m_page_format);
		if (m_paper != NULL)
			PMRelease(m_paper);

		if (t_printer != NULL)
			PMRetain(t_printer);

		m_printer = t_printer;
		m_session = t_session;
		m_settings = t_settings;
		m_page_format = t_page_format;
		m_paper = t_paper;
		m_valid = true;

		SetProperties();
	}
	else
	{
		if (t_page_format != NULL)
			PMRelease(t_page_format);
		if (t_settings != NULL)
			PMRelease(t_settings);
		if (t_session != NULL)
			PMRelease(t_session);
		if (t_paper != NULL)
			PMRelease(t_paper);
	}

	if (t_printers != NULL)
		CFRelease(t_printers);

	if (t_name != NULL)
		CFRelease(t_name);

	return t_success && t_found;
}

// OXT-Beyond: the setting that "Print in Color" in the print dialog makes. Without
//   it the printer prints as it does by itself, which is in colour if it can.
#define COLOR_MODEL_KEY CFSTR("ColorModel")
#define COLOR_MODEL_GRAY CFSTR("Gray")

static bool PrintSettingsAreGray(PMPrintSettings p_settings)
{
	CFTypeRef t_value;
	t_value = NULL;
	if (PMPrintSettingsGetValue(p_settings, COLOR_MODEL_KEY, &t_value) != noErr || t_value == NULL)
		return false;

	return CFGetTypeID(t_value) == CFStringGetTypeID() &&
			CFStringCompare((CFStringRef)t_value, COLOR_MODEL_GRAY, 0) == kCFCompareEqualTo;
}

void OXTMacOSXPrinter::SetProperties(bool p_include_output, bool p_include_job)
{
	double t_page_scale;
	int32_t t_page_width;
	int32_t t_page_height;
	int32_t t_job_copies;
	OXTPrinterDuplexMode t_job_duplex;
	bool t_job_collate;

	OXTPrinterOrientation t_page_orientation;
	PMOrientation t_pm_orientation;
	PDEBUG(stderr, "SetProperties: PMGetOrientation\n");
	if (PMGetOrientation(m_page_format, &t_pm_orientation) == noErr)
	{
		switch(t_pm_orientation)
		{
		case kPMPortrait:
			t_page_orientation = PRINTER_ORIENTATION_PORTRAIT;
		break;
		case kPMReversePortrait:
			t_page_orientation = PRINTER_ORIENTATION_REVERSE_PORTRAIT;
		break;
		case kPMLandscape:
			t_page_orientation = PRINTER_ORIENTATION_LANDSCAPE;
		break;
		case kPMReverseLandscape:
			t_page_orientation = PRINTER_ORIENTATION_REVERSE_LANDSCAPE;
		break;
		}
	}
	else
		t_page_orientation = PRINTER_DEFAULT_PAGE_ORIENTATION;

	PDEBUG(stderr, "SetProperties: PMGetScale\n");
	if (PMGetScale(m_page_format, &t_page_scale) != noErr)
		t_page_scale = 1.0f;

	PDEBUG(stderr, "SetProperties: PMGetPageFormatPaper\n");
	PMRect t_pm_paper_rect;
	PMPaper t_pm_paper;
	if (PMGetPageFormatPaper(m_page_format, &t_pm_paper) == noErr)
	{
		PDEBUG(stderr, "SetProperties: PMPaperGetWidth\n");
		double t_width;
		PMPaperGetWidth(t_pm_paper, &t_width);
		
		PDEBUG(stderr, "SetProperties: PMPaperGetHeight\n");
		double t_height;
		PMPaperGetHeight(t_pm_paper, &t_height);

		t_page_width = ceil(t_width);
		t_page_height = ceil(t_height);

        if (m_paper != nullptr)
            PMRelease(m_paper);
        m_paper = t_pm_paper;
        PMRetain(t_pm_paper);
	}
	else
	{
		PDEBUG(stderr, "SetProperties: PMGetUnadjustedPaperRect\n");
		if (PMGetUnadjustedPaperRect(m_page_format, &t_pm_paper_rect) == noErr)
		{
			t_page_width = ceil(t_pm_paper_rect . right - t_pm_paper_rect . left);
			t_page_height = ceil(t_pm_paper_rect . bottom - t_pm_paper_rect . top);
		}
		else
		{
			t_page_width = PRINTER_DEFAULT_PAGE_WIDTH;
			t_page_height = PRINTER_DEFAULT_PAGE_HEIGHT;
		}
	}

	PDEBUG(stderr, "SetProperties: PMGetCopies\n");
	UInt32 t_pm_copies;
	if (PMGetCopies(m_settings, &t_pm_copies) == noErr)
		t_job_copies = (int32_t)t_pm_copies;
	else
		t_job_copies = PRINTER_DEFAULT_JOB_COPIES;

	PDEBUG(stderr, "SetProperties: PMGetCollate\n");
	Boolean t_pm_collate;
	if (PMGetCollate(m_settings, &t_pm_collate) == noErr)
		t_job_collate = t_pm_collate == true;
	else
		t_job_collate = PRINTER_DEFAULT_JOB_COLLATE;

	PDEBUG(stderr, "SetProperties: PMGetDuplex\n");
	PMDuplexMode t_pm_duplex;
	if (PMGetDuplex(m_settings, &t_pm_duplex) == noErr)
		t_job_duplex = t_pm_duplex == kPMDuplexNone ? PRINTER_DUPLEX_MODE_SIMPLEX : (t_pm_duplex == kPMDuplexNoTumble ? PRINTER_DUPLEX_MODE_LONG_EDGE : PRINTER_DUPLEX_MODE_SHORT_EDGE);
	else
		t_job_duplex = PRINTER_DEFAULT_JOB_DUPLEX;

	PDEBUG(stderr, "SetProperties: PMGetPageRange\n");
	UInt32 t_pm_first_page_range, t_pm_last_page_range;
	if (PMGetPageRange(m_settings, &t_pm_first_page_range, &t_pm_last_page_range) != noErr)
		t_pm_first_page_range = 1, t_pm_last_page_range = 1;

	PDEBUG(stderr, "SetProperties: PMGetFirstPage\n");
	UInt32 t_pm_first_page;
	if (PMGetFirstPage(m_settings, &t_pm_first_page) != noErr)
		t_pm_first_page = 1;

	PDEBUG(stderr, "SetProperties: PMGetLastPage\n");
	UInt32 t_pm_last_page;
	if (PMGetLastPage(m_settings, &t_pm_last_page) != noErr)
		t_pm_last_page = 0xFFFFFFFF;

	PDEBUG(stderr, "SetProperties: SetJobRanges\n");
	if (p_include_job)
	{
		if (t_pm_last_page < 65536)
		{
			OXTInterval t_range;
			t_range . from = t_pm_first_page;
			t_range . to = t_pm_last_page;
			SetJobRanges(1, &t_range);
		}
		else
			SetJobRanges(PRINTER_PAGE_RANGE_ALL, NULL);
	}

	SetPageSize(t_page_width, t_page_height);
	SetPageOrientation(t_page_orientation);
	
	// MW-2008-03-15: [[ Bug 6080 ]] The OXTPrinter objects' page scale is a scale factor,
	//   not a percentage.
	SetPageScale(t_page_scale / 100.0);
	
	SetJobCopies(t_job_copies);
	SetJobDuplex(t_job_duplex);
	SetJobCollate(t_job_collate);

	if (p_include_output)
	{
		PMDestinationType t_type;
		CFURLRef t_output_location_url;
		CFStringRef t_output_format;
		
		t_output_location_url = NULL;
		t_output_format = NULL;
		
		OXTPrinterOutputType t_output_type;
		char *t_output_location;
		if (PMSessionGetDestinationType(m_session, m_settings, &t_type) != noErr ||
			PMSessionCopyDestinationLocation(m_session, m_settings, &t_output_location_url) != noErr ||
			PMSessionCopyDestinationFormat(m_session, m_settings, &t_output_format) != noErr)
		{
			PDEBUG(stderr, "SetProperties: Output location unknown\n");
			t_output_type = PRINTER_OUTPUT_DEVICE;
			t_output_location = NULL;
		}
		else if (t_type == kPMDestinationFile && (t_output_format == NULL || CFStringCompare(t_output_format, kPMDocumentFormatPDF, 0) == 0))
		{
			PDEBUG(stderr, "SetProperties: Output location is file\n");
			t_output_type = PRINTER_OUTPUT_FILE;
            // SN-2014-12-22: [[ Bug 14278 ]] Get a UTF-8-encoded filename
			t_output_location = osx_cfstring_to_cstring(CFURLCopyFileSystemPath(t_output_location_url, kCFURLPOSIXPathStyle), true, true);
		}
		else if (t_type == kPMDestinationPrinter)
		{
			PDEBUG(stderr, "SetProperties: Output location is device\n");
			t_output_type = PRINTER_OUTPUT_DEVICE;
			t_output_location = NULL;
		}
		else
		{
			PDEBUG(stderr, "SetProperties: Output location is system\n");
			t_output_type = PRINTER_OUTPUT_SYSTEM;
			t_output_location = NULL;
		}

        OXTAutoStringRef t_output_location_str;
        // SN-2014-12-22: [[ Bug 14278 ]] We get the output location as a UTF-8 string.
        if (t_output_location != NULL)
            /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)t_output_location, strlen(t_output_location), kOXTStringEncodingUTF8, false, &t_output_location_str);
        else
            t_output_location_str = kOXTEmptyString;
		SetDeviceOutput(t_output_type, *t_output_location_str);

		free(t_output_location);

		if (t_output_location_url != NULL)
			CFRelease(t_output_location_url);
		if (t_output_format != NULL)
			CFRelease(t_output_format);
	}

	if (m_printer != NULL)
	{
		PMRelease(m_printer);
		m_printer = NULL;
	}

	PDEBUG(stderr, "SetProperties: PMSessionGetCurrentPrinter\n");
	PMSessionGetCurrentPrinter(m_session, &m_printer);
	if (m_printer != NULL)
		PMRetain(m_printer);

	// (this asks the printer what it can do)
	SetDerivedProperties();

	// OXT-Beyond: what was chosen in the print dialog, or saved after that, was lost
	if (p_include_job)
		SetJobColor(!m_only_gray && PrintSettingsAreGray(m_settings) ? false : PRINTER_DEFAULT_JOB_COLOR);

	PDEBUG(stderr, "SetProperties: END\n");
}

void OXTMacOSXPrinter::SetDerivedProperties(void)
{
	PMRect t_pm_page_rect, t_pm_paper_rect;
	PDEBUG(stderr, "SetProperties: PMGetAdjustedPaperRect\n");
	if (m_page_format != nullptr &&
        PMGetAdjustedPaperRect(m_page_format, &t_pm_paper_rect) == noErr &&
        PMGetAdjustedPageRect(m_page_format, &t_pm_page_rect) == noErr)
	{
		int4 t_left;
		t_left = (int4)floor(t_pm_page_rect . left - t_pm_paper_rect . left);
		
		int4 t_top;
		t_top = (int4)floor(t_pm_page_rect . top - t_pm_paper_rect . top);
		
		int4 t_right;
		t_right = (int4)ceil(t_pm_page_rect . right - t_pm_paper_rect . left);
		
		int4 t_bottom;
		t_bottom = (int4)ceil(t_pm_page_rect . bottom - t_pm_paper_rect . top);

		OXTRectangle t_rect;
		OXTU_set_rect(t_rect, t_left, t_top, t_right - t_left, t_bottom - t_top);
		
		SetDeviceRectangle(t_rect);
	}

	OXTPrinterFeatureSet t_features;
	t_features = PRINTER_FEATURE_COPIES | PRINTER_FEATURE_COLLATE;

	m_only_gray = false;

	PDEBUG(stderr, "SetProperties: PMPrinterGetDescriptionURL\n");
    CFURLRef t_ppd_url = NULL;
	if (m_printer != nullptr &&
        PMPrinterCopyDescriptionURL(m_printer, kPMPPDDescriptionType, &t_ppd_url) == noErr)
	{
		char *t_ppd_file;
		t_ppd_file = osx_cfstring_to_cstring(CFURLCopyFileSystemPath(t_ppd_url, kCFURLPOSIXPathStyle), true);
		if (t_ppd_file != NULL)
		{
			// (CUPS has called these functions old since 2012. What it has now asks the
			// printer, which may be off, and not the file that macOS keeps of it.)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
			ppd_file_t *t_ppd;
			t_ppd = ppdOpenFile(t_ppd_file);
			if (t_ppd != NULL)
			{
				if (t_ppd -> color_device != 0)
					t_features |= PRINTER_FEATURE_COLOR;

				ppd_option_t *t_color_model;
				t_color_model = ppdFindOption(t_ppd, "ColorModel");
				m_only_gray = t_color_model != NULL && t_color_model -> num_choices < 2;

				ppd_option_t *t_duplex;
				t_duplex = ppdFindOption(t_ppd, "Duplex");
				if (t_duplex == NULL)
					t_duplex = ppdFindOption(t_ppd, "EFDuplex");
				if (t_duplex == NULL)
					t_duplex = ppdFindOption(t_ppd, "EFDuplexing");
				if (t_duplex == NULL)
					t_duplex = ppdFindOption(t_ppd, "KD03Duplex");
				if (t_duplex == NULL)
					t_duplex = ppdFindOption(t_ppd, "JCLDuplex");
					
				if (t_duplex != NULL && t_duplex -> num_choices > 1)
					t_features |= PRINTER_FEATURE_DUPLEX;
				
				ppdClose(t_ppd);
			}
#pragma clang diagnostic pop
			free(t_ppd_file);
		}
		CFRelease(t_ppd_url);
	}
	
	SetDeviceFeatures(t_features);
}

bool OXTMacOSXPrinter::GetProperties(bool p_include_output)
{
	if (!m_valid)
		return false;

	OSStatus t_err;

	bool t_has_output;
	t_has_output = true;

	t_err = PMSetPageRange(m_settings, 1, 0xFFFFFFFF);

	t_err = PMSetCollate(m_settings, GetJobCollate());
	t_err = PMSetCopies(m_settings, GetJobCopies(), False);

	// OXT-Beyond: the print dialog starts with the colours that are set
	if (!m_only_gray && GetJobColor() == PrintSettingsAreGray(m_settings))
		t_err = PMPrintSettingsSetValue(m_settings, COLOR_MODEL_KEY, GetJobColor() ? NULL : COLOR_MODEL_GRAY, false);

	if (&PMSetDuplex != NULL)
		t_err = PMSetDuplex(m_settings, GetJobDuplex() == PRINTER_DUPLEX_MODE_SIMPLEX ? kPMDuplexNone : (GetJobDuplex() == PRINTER_DUPLEX_MODE_LONG_EDGE ? kPMDuplexNoTumble : kPMDuplexTumble));
	
    if (m_page_format != NULL)
    {
        PMRelease(m_page_format);
        m_page_format = NULL;
    }
    
    PMPaper t_paper;
    t_paper = NULL;
    
    if (m_paper != NULL)
    {
        double t_width;
        PMPaperGetWidth(m_paper, &t_width);
        
        double t_height;
        PMPaperGetHeight(m_paper, &t_height);

        if (ceil(t_width) == GetPageWidth() && ceil(t_height) == GetPageHeight())
        {
            t_paper = m_paper;
            PMRetain(t_paper);
        }
    }
    
    if (t_paper == NULL)
    {
        CFArrayRef t_array;
        t_array = NULL;
        if (PMPrinterGetPaperList(m_printer, &t_array) != noErr)
            t_array = NULL;
        for(uint4 i = 0; t_array != NULL && i < CFArrayGetCount(t_array); ++i)
        {
            PMPaper t_paper_to_test;
            t_paper_to_test = (PMPaper)CFArrayGetValueAtIndex(t_array, i);
            
            double t_width;
            PMPaperGetWidth(t_paper_to_test, &t_width);
            
            double t_height;
            PMPaperGetHeight(t_paper_to_test, &t_height);
            
            if (ceil(t_width) == GetPageWidth() && ceil(t_height) == GetPageHeight())
            {
                t_paper = t_paper_to_test;
                PMRetain(t_paper);
                break;
            }
        }
    }
    
    if (t_paper == NULL)
    {
        PMPaperMargins t_margins;
        t_margins . left = 0.0;
        t_margins . top = 0.0;
        t_margins . right = 0.0;
        t_margins . bottom = 0.0;
                
        PMPaperCreateCustom(m_printer, CFSTR("LiveCode"), CFSTR("LiveCode Custom Paper"), GetPageWidth(), GetPageHeight(), &t_margins, &t_paper);
    }
    
    PMCreatePageFormatWithPMPaper(&m_page_format, t_paper);
    PMRelease(t_paper);
	
	t_err = PMSetScale(m_page_format, GetPageScale() * 100.0);
	switch(GetPageOrientation())
	{
	case PRINTER_ORIENTATION_PORTRAIT:
		t_err = PMSetOrientation(m_page_format, kPMPortrait, False);
		break;
	case PRINTER_ORIENTATION_REVERSE_PORTRAIT:
		t_err = PMSetOrientation(m_page_format, kPMReversePortrait, False);
		break;
	case PRINTER_ORIENTATION_LANDSCAPE:
		t_err = PMSetOrientation(m_page_format, kPMLandscape, False);
		break;
	case PRINTER_ORIENTATION_REVERSE_LANDSCAPE:
		t_err = PMSetOrientation(m_page_format, kPMReverseLandscape, False);
		break;
	}

	// Configure the output mode
	if (p_include_output && GetDeviceOutputType() != PRINTER_OUTPUT_SYSTEM)
	{
		PMDestinationType t_output_type;
		CFURLRef t_output_url;
		switch(GetDeviceOutputType())
		{
		case PRINTER_OUTPUT_DEVICE:
			t_output_type = kPMDestinationPrinter;
			t_output_url = NULL;
			break;
		case PRINTER_OUTPUT_PREVIEW:
			t_output_type = kPMDestinationPreview;
			t_output_url = NULL;
			break;
		case PRINTER_OUTPUT_FILE:
		{
			CFStringRef t_output_file;
            // SN-2014-12-22: [[ Bug 14278 ]] Output location now stored as a UTF-8 string
			t_output_file = CFStringCreateWithCString(kCFAllocatorDefault, GetDeviceOutputLocation(), kCFStringEncodingUTF8);
			t_output_url = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, t_output_file, kCFURLPOSIXPathStyle, false);
			CFRelease(t_output_file);
			t_output_type = kPMDestinationFile;
		}
			break;
		case PRINTER_OUTPUT_WORKFLOW:
		case PRINTER_OUTPUT_SYSTEM:
			OXTUnreachable();
			break;
				
		}

		// OXT-Beyond: with a format the system refuses the printer, and leaves the
		//   file of the job before this one as the output
		t_err = PMSessionSetDestination(m_session, m_settings, t_output_type,
				t_output_type == kPMDestinationPrinter ? NULL : kPMDocumentFormatPDF, t_output_url);
		if (t_err != noErr && t_output_type == kPMDestinationFile)
			t_has_output = false;

		if (t_output_url != NULL)
			CFRelease(t_output_url);
	}
	
    OXTAutoStringRef t_document_name_str;
    // SN-2014-11-25: [[ Bug 14006 ]] GetJobName might return NULL, in which case we get an empty string, not an error
    if (GetJobName() == nil || OXTStringIsEmpty(GetJobName()))
        t_document_name_str = OXTDefaultStackGet() -> gettitletext();
    else
        t_document_name_str = GetJobName();
	
	CFStringRef t_cf_document;
	if (OXTStringConvertToCFStringRef(*t_document_name_str, t_cf_document))
	{
        PMPrintSettingsSetJobName(m_settings, t_cf_document);
		CFRelease(t_cf_document);
	}
	
	t_err = PMSessionValidatePrintSettings(m_session, m_settings, kPMDontWantBoolean);
	t_err = PMSessionValidatePageFormat(m_session, m_page_format, kPMDontWantBoolean);

	SetDerivedProperties();
	m_resync = false;

	return t_has_output;
}

void OXTMacOSXPrinter::ResetSession(void)
{
	PMPrintSession t_session;
	PMCreateSession(&t_session);
    PMSessionSetCurrentPMPrinter(t_session, m_printer);

	PMSessionValidatePrintSettings(t_session, m_settings, kPMDontWantBoolean);
	PMSessionValidatePageFormat(t_session, m_page_format, kPMDontWantBoolean);
	
	PMDestinationType t_type;
	
	CFURLRef t_output_location_url;
	t_output_location_url = NULL;
	
	CFStringRef t_output_format;
	t_output_format = NULL;
			
	if (PMSessionGetDestinationType(m_session, m_settings, &t_type) == noErr &&
		PMSessionCopyDestinationLocation(m_session, m_settings, &t_output_location_url) == noErr &&
		PMSessionCopyDestinationFormat(m_session, m_settings, &t_output_format) == noErr)
		PMSessionSetDestination(t_session, m_settings, t_type, t_output_format, t_output_location_url);
	
	if (t_output_format != NULL)
		CFRelease(t_output_format);
		
	if (t_output_location_url != NULL)
		CFRelease(t_output_location_url);
		
	PMRelease(m_session);
	
	m_session = t_session;

}

OXTPrinterDialogResult OXTMacOSXPrinter::DoDialog(bool p_window_modal, Window p_owner, bool p_is_settings)
{
	if (!m_valid)
		return PRINTER_DIALOG_RESULT_ERROR;

	GetProperties();
	
	ResetSession();

	OXTPrinterDialogResult t_err;

    bool t_use_sheets;
    t_use_sheets = false;
    if (p_window_modal && p_owner != NULL)
        t_use_sheets = true;
	
    PDEBUG(stderr, "DoDialog: Showing dialog\n");
    
    OXTPlatformPrintDialogResult t_result;
    if (p_is_settings)
        OXTPlatformBeginPrintSettingsDialog(t_use_sheets ? p_owner : nil, m_session, m_settings, m_page_format);
    else
        OXTPlatformBeginPageSetupDialog(t_use_sheets ? p_owner : nil, m_session, m_settings, m_page_format);
    
    PDEBUG(stderr, "DoDialog: Dialog shown\n");
    
    for(;;)
    {
        t_result = OXTPlatformEndPrintDialog();
        if (t_result != kOXTPlatformPrintDialogResultContinue)
            break;
        
        OXTscreen -> wait(REFRESH_INTERVAL, True, True);
    }
    
    if (t_use_sheets)
    {
        // MW-2009-01-22: [[ Bug 3509 ]] Make sure we force an update to the menubar, just in case
        //   the dialog has messed with our menu item enabled state!
        OXTscreen -> updatemenubar(True);
    }
    
    if (t_result == kOXTPlatformPrintDialogResultError)
    {
        PDEBUG(stderr, "DoDialog: Error occurred\n");
        t_err = PRINTER_DIALOG_RESULT_ERROR;
    }
    else if (t_result == kOXTPlatformPrintDialogResultSuccess)
    {
        PDEBUG(stderr, "DoDialog: SetProperties\n");
        // OXT-Beyond: the page setup dialog has no pages and no colours to
        //   choose, so what a script has set of them stays
        SetProperties(p_is_settings, p_is_settings);
        PDEBUG(stderr, "DoDialog: Returning OKAY\n");
        t_err = PRINTER_DIALOG_RESULT_OKAY;
    }
    else
    {
        PDEBUG(stderr, "DoDialog: Returning Cancel\n");
        t_err = PRINTER_DIALOG_RESULT_CANCEL;
    }
    
    return t_err;
}

///////////////////////////////////////////////////////////////////////////////

OXTMacOSXPrinterDevice::OXTMacOSXPrinterDevice(void)
{
	m_session = NULL;
	m_settings = NULL;
	m_page_format = NULL;

	m_error = NULL;
	m_page_started = false;
	m_has_pages = false;
}

OXTMacOSXPrinterDevice::~OXTMacOSXPrinterDevice(void)
{
	free(m_error);
}

const char *OXTMacOSXPrinterDevice::Error(void) const
{
	return m_error;
}

static OSStatus OSX_PMSessionBeginCGDocument(PMPrintSession p_session, PMPrintSettings p_settings, PMPageFormat p_format)
{
    // AL-2014-01-15: [[ Bug 9940 ]] The dialog that opens here is modal, thereby preventing
    // further action in the debugger. So if we are debugging, use the NoDialog version.
    
#ifdef __64_BIT__
    return PMSessionBeginCGDocumentNoDialog(p_session, p_settings, p_format);
#else
    if (OXTScriptDebugger::IsFollowing())
        return PMSessionBeginCGDocumentNoDialog(p_session, p_settings, p_format);
    else
        return PMSessionBeginCGDocument(p_session, p_settings, p_format);
#endif
}

OXTPrinterResult OXTMacOSXPrinterDevice::Start(PMPrintSession p_session, PMPrintSettings p_settings, PMPageFormat p_page_format, bool p_color)
{
	OSErr t_err;
	t_err = OSX_PMSessionBeginCGDocument(p_session, p_settings, p_page_format);
	if (t_err != noErr)
		return HandleError(t_err, "unable to begin document");

	m_session = p_session;
	m_settings = p_settings;
	m_page_format = p_page_format;
	m_color = p_color;

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTMacOSXPrinterDevice::Finish(void)
{
	if (m_session == NULL)
		return PRINTER_RESULT_SUCCESS;

	// OXT-Beyond: nothing was printed, so nothing comes out, as on Windows. (The
	//   system makes an empty page of a document that has none.)
	if (!m_has_pages)
	{
		HandleError(kPMCancel, NULL);
		return PRINTER_RESULT_SUCCESS;
	}

	if (m_page_started)
	{
		OSStatus t_err;
#ifdef __64_BIT__
        t_err = PMSessionEndPageNoDialog(m_session);
#else
		t_err = PMSessionEndPage(m_session);
#endif
		if (t_err != noErr)
			return HandleError(t_err, "unable to end page");
	}

	OSStatus t_err;
#ifdef __64_BIT__
    t_err = PMSessionEndDocumentNoDialog(m_session);
#else
	t_err = PMSessionEndDocument(m_session);
#endif
	if (t_err != noErr)
		return HandleError(t_err, "unable to end document");

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTMacOSXPrinterDevice::Cancel(void)
{
	if (m_session == NULL)
		return PRINTER_RESULT_SUCCESS;

	return HandleError(kPMCancel, NULL);
}

OXTPrinterResult OXTMacOSXPrinterDevice::Show(void)
{
	if (m_session == NULL)
		return PRINTER_RESULT_SUCCESS;

	if (!m_page_started)
	{
		OSStatus t_err;
#ifdef __64_BIT__
        t_err = PMSessionBeginPageNoDialog(m_session, m_page_format, NULL);
#else
		t_err = PMSessionBeginPage(m_session, m_page_format, NULL);
#endif
		if (t_err != noErr)
			return HandleError(t_err, "unable to begin page");
	}

	OSStatus t_err;
#ifdef __64_BIT__
    t_err = PMSessionEndPageNoDialog(m_session);
#else
	t_err = PMSessionEndPage(m_session);
#endif
	if (t_err != noErr)
		return HandleError(t_err, "unable to end page");

	m_page_started = false;
	m_has_pages = true;

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTMacOSXPrinterDevice::Begin(const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, OXTContext*& r_context)
{
	if (m_session == NULL)
		return PRINTER_RESULT_SUCCESS;

	if (!m_page_started)
	{
		OSStatus t_err;
#ifdef __64_BIT__
        t_err = PMSessionBeginPageNoDialog(m_session, m_page_format, NULL);
#else
		t_err = PMSessionBeginPage(m_session, m_page_format, NULL);
#endif
		if (t_err != noErr)
			return HandleError(t_err, "unable to begin page");

		m_page_started = true;
		m_has_pages = true;
	}

	// Calculate the convex integer hull of the source rectangle.
	//
	// MW-2008-03-18: [[ Bug 5940 ]] Made sure the left and top are the right way round
	//   otherwise strangeness results!
	OXTRectangle t_src_rect_hull;
	t_src_rect_hull . x = (int4)floor(p_src_rect . left);
	t_src_rect_hull . y = (int4)floor(p_src_rect . top);
	t_src_rect_hull . width = (int4)(ceil(p_src_rect . right) - floor(p_src_rect . left));
	t_src_rect_hull . height = (int4)(ceil(p_src_rect . bottom) - floor(p_src_rect . top));

	// Create a QD-based meta context targetting the previously computed
	// rectangle
	//
	// (OXT-Beyond: a job can begin without a page format, and then has the system's own)
	PMRect t_paper_rect;
	if (m_page_format == nullptr || PMGetAdjustedPaperRect(m_page_format, &t_paper_rect) != noErr)
	{
		t_paper_rect . left = t_paper_rect . top = 0;
		t_paper_rect . right = PRINTER_DEFAULT_PAGE_WIDTH;
		t_paper_rect . bottom = PRINTER_DEFAULT_PAGE_HEIGHT;
	}
	
	int t_page_width, t_page_height;
	t_page_width = ceil(t_paper_rect . right - t_paper_rect . left);
	t_page_height = ceil(t_paper_rect . bottom - t_paper_rect . top);
	
	OXTQuartzMetaContext *t_context;
	t_context = new (nothrow) OXTQuartzMetaContext(t_src_rect_hull, t_page_width, t_page_height);
	r_context = t_context;

	m_src_rect = p_src_rect;
	m_dst_rect = p_dst_rect;

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTMacOSXPrinterDevice::End(OXTContext *p_raw_context)
{
	if (m_session == NULL)
		return PRINTER_RESULT_SUCCESS;

	OXTQuartzMetaContext *t_context;
	t_context = static_cast<OXTQuartzMetaContext *>(p_raw_context);
	t_context -> render(m_session, m_src_rect, m_dst_rect, m_color);

	delete t_context;

	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTMacOSXPrinterDevice::Anchor(const char *name, double x, double y)
{
	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTMacOSXPrinterDevice::Link(const char *name, const OXTPrinterRectangle& area, OXTPrinterLinkType type)
{
	return PRINTER_RESULT_SUCCESS;
}

OXTPrinterResult OXTMacOSXPrinterDevice::Bookmark(const char *title, double x, double y, int depth, bool closed)
{
	return PRINTER_RESULT_SUCCESS;
}

///////////////////////////////////////////////////////////////////////////////

OXTPrinterResult OXTMacOSXPrinterDevice::HandleError(OSStatus p_error, const char *p_message)
{
	if (m_session != NULL)
	{
		if (p_error == kPMCancel)
		{
			PMSessionSetError(m_session, p_error);

			// OXT-Beyond: a page that was begun has to end, or the system does not
			//   end the document: it left a file of no bytes, or an empty job in the
			//   queue of the printer, which waited there for more.
			if (m_page_started)
				PMSessionEndPageNoDialog(m_session);
			m_page_started = false;
		}

#ifdef __64_BIT__
        PMSessionEndDocumentNoDialog(m_session);
#else
		PMSessionEndDocument(m_session);
#endif

		// (the next job uses the same session)
		if (p_error == kPMCancel)
			PMSessionSetError(m_session, noErr);

		m_session = NULL;
		m_page_format = NULL;
		m_settings = NULL;
	}

	if (p_message != NULL)
	{
		free(m_error);
		m_error = strdup(p_message);
	}

	return p_error == kPMCancel ? PRINTER_RESULT_CANCEL : PRINTER_RESULT_ERROR;
}

///////////////////////////////////////////////////////////////////////////////

bool OXTListSystemPrinters(OXTStringRef &r_names)
{
    bool t_success;
	CFArrayRef t_printers;
	if (PMServerCreatePrinterList(kPMServerLocal, &t_printers) != noErr)
		return false;
    
    OXTAutoListRef t_names;
    t_success = OXTListCreateMutable('\n', &t_names);

    for(CFIndex i = 0; i < CFArrayGetCount(t_printers) && t_success; ++i)
	{
        OXTAutoStringRef t_name;
        t_success = OXTStringCreateWithCFStringRef(PMPrinterGetName((PMPrinter)CFArrayGetValueAtIndex(t_printers, i)), &t_name)
                        && OXTListAppend(*t_names, *t_name);
	}

	CFRelease(t_printers);
    
    if (t_success)
        t_success = OXTListCopyAsString(*t_names, r_names);
    
    return t_success;
}

OXTPrinter *OXTCreateSystemPrinter(void)
{
	return new OXTMacOSXPrinter;
}

///////////////////////////////////////////////////////////////////////////////
