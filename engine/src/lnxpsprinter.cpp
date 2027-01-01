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

#include "lnxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"

#include "oxtstring.h"
#include "templateobjects.h"
#include "oxttheme.h"
#include "util.h"
#include "object.h"
#include "context.h"

#include "stack.h"
#include "region.h"
#include "osspec.h"
#include "variable.h"
 
#include "card.h"
#include "oxterror.h"
#include "util.h"
#include "font.h"

#include "metacontext.h"

#include "printer.h"
#include "lnxpsprinter.h"
#include "lnxdc.h"

#include "lnxans.h"

#include "graphicscontext.h"

#include "securemode.h"
#include "system.h"
#include "nomemory.h"

#include <stdlib.h>
#include <unistd.h>

///////////////////////////////////////////////////////////////////////////////////////////////
//
//                                P S P R I N T E R  
//
//////////////////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: what lpstat answers to one of its options, or false when it has
// no answer (without a print system, there is no lpstat). It is asked in
// English, whatever the user's language is: the answer is a sentence.
static bool AskPrintSystem(const char *p_option, OXTStringRef& r_answer)
{
    // As for a script's shell(), which this was
    if (!OXTSecureModeCanStartProcesses())
        return false;

    OXTAutoStringRef t_command;
    OXTAutoDataRef t_output;
    int t_exit_code = 0;
    return OXTStringFormat(&t_command, "env LC_ALL=C lpstat %s", p_option) &&
           OXTsystem -> Shell(*t_command, &t_output, t_exit_code) &&
           t_exit_code == 0 &&
           OXTStringCreateWithBytes(OXTDataGetBytePtr(*t_output), OXTDataGetLength(*t_output), kOXTStringEncodingUTF8, false, r_answer);
}

// OXT-Beyond: the name of the default printer, empty when there is none. (It
// was the last word of whatever lpstat wrote: "destination" for "no system
// default destination".)
static bool CopyDefaultPrinter(OXTStringRef& r_name)
{
    OXTAutoStringRef t_answer;
    uindex_t t_start, t_end;
    OXTStringRef t_label = OXTSTR("system default destination: ");
    if (!AskPrintSystem("-d", &t_answer) ||
        !OXTStringFirstIndexOf(*t_answer, t_label, 0, kOXTStringOptionCompareExact, t_start))
        return OXTStringCopy(kOXTEmptyString, r_name);

    t_start += OXTStringGetLength(t_label);
    if (!OXTStringFirstIndexOfChar(*t_answer, '\n', t_start, kOXTStringOptionCompareExact, t_end))
        t_end = OXTStringGetLength(*t_answer);
    return OXTStringCopySubstring(*t_answer, OXTRangeMakeMinMax(t_start, t_end), r_name);
}

// OXT-Beyond: lpstat writes a line for each printer, and one below it with the
// reason when that takes no pages. (The first word of every line was taken for a
// printer, of the reason and of an error message too.)
bool OXTLinuxListPrinters(OXTStringRef& r_names)
{
    OXTAutoStringRef t_answer;
    OXTAutoListRef t_names;
    if (!AskPrintSystem("-a", &t_answer))
        t_answer = kOXTEmptyString;
    if (!OXTListCreateMutable('\n', &t_names))
        return false;

    uindex_t t_start = 0;
    while (t_start < OXTStringGetLength(*t_answer))
    {
        uindex_t t_end, t_space;
        if (!OXTStringFirstIndexOfChar(*t_answer, '\n', t_start, kOXTStringOptionCompareExact, t_end))
            t_end = OXTStringGetLength(*t_answer);

        // "NAME accepting requests since ...", or "NAME not accepting requests
        // since ..." for one that takes nothing now
        if (OXTStringSubstringContains(*t_answer, OXTRangeMakeMinMax(t_start, t_end), OXTSTR(" accepting requests since "), kOXTStringOptionCompareExact) &&
            OXTStringFirstIndexOfChar(*t_answer, ' ', t_start, kOXTStringOptionCompareExact, t_space) &&
            !OXTListAppendSubstring(*t_names, *t_answer, OXTRangeMakeMinMax(t_start, t_space)))
            return false;

        t_start = t_end + 1;
    }

    return OXTListCopyAsString(*t_names, r_names);
}

////////////////////////////////////////////////////////////////////////////////

OXTPSPrinter::~OXTPSPrinter(void)
{
    RemovePrintFile();
    OXTValueRelease(m_print_title);
}

void OXTPSPrinter::SetDefaults(void)
{
	m_printersettings . orientation = PRINTER_DEFAULT_PAGE_ORIENTATION ;
	m_printersettings . copies = PRINTER_DEFAULT_JOB_COPIES ;
	m_printersettings . paper_size_height = PRINTER_DEFAULT_PAGE_HEIGHT ;
	m_printersettings . paper_size_width  = PRINTER_DEFAULT_PAGE_WIDTH ;
	m_printersettings . collate = PRINTER_DEFAULT_JOB_COLLATE ;
	m_printersettings . duplex_mode = PRINTER_DEFAULT_JOB_DUPLEX ;
}

void OXTPSPrinter::DoInitialize(void)
{
    // Set up our settings buffer to some defaults ...
	SetDefaults();
	
	// OXT-Beyond: the print system is asked for the default printer when its
	// name is needed. (It was asked each time an app started.)
	m_printersettings . printername . Reset() ;
	m_printersettings . printertype = PRINTER_OUTPUT_DEVICE ;
	m_printersettings . outputfilename . Reset() ;

	m_printersettings . page_range_count = PRINTER_PAGE_RANGE_ALL ;
	m_printersettings . options . Reset() ;
    
    // We only ever have a (wrapped) PDF Printer temporarily.
    m_pdf_printer = nil;
}

void OXTPSPrinter::DoFinalize(void)
{
    delete m_pdf_printer;
}

// OXT-Beyond: the name of the printer that was chosen, or of the default one
OXTStringRef OXTPSPrinter::PrinterName(void)
{
    if (!m_printersettings . printername . IsSet() &&
        !CopyDefaultPrinter(&m_printersettings . printername))
        m_printersettings . printername . Reset(kOXTEmptyString);

    return *m_printersettings . printername;
}

bool OXTPSPrinter::DoReset(OXTStringRef p_name)
{
    // OXT-Beyond: an empty name is the default printer's. (The printer that
    // was chosen before stayed chosen.)
    m_printersettings . printername . Reset(OXTStringIsEmpty(p_name) ? nil : p_name);
    m_printersettings . options . Reset();
	
	// OXT-Beyond: the settings are the defaults again, also after a print or a
	// dialog. (They were then those of the last print or dialog.)
	SetDefaults();
	FlushSettings();
	
	// MDW-2013-04-16: [[ x64 ]] DoReset needs to return a bool
	return true;
}


bool OXTPSPrinter::DoResetSettings(OXTDataRef p_settings)
{
	bool t_success;
	t_success = true;

	OXTDictionary t_dictionary;
	if (t_success)	
		t_success = t_dictionary . Unpickle(OXTDataGetBytePtr(p_settings), OXTDataGetLength(p_settings));

	OXTString t_name;
	if (t_success)
		t_success = t_dictionary . Get(OXTFourCharCode("NMEA"), t_name);
		
	// (The NUL at the end of the name is among the settings)
	OXTAutoStringRef t_printer;
	if (t_success)
		t_success = OXTStringCreateWithBytes((const byte_t *)t_name . getstring(), strnlen(t_name . getstring(), t_name . getlength()), kOXTStringEncodingUTF8, false, &t_printer);
		
	if ( t_success ) 
	{
		m_printersettings . printername . Reset(*t_printer);
		m_printersettings . options . Reset();
	}
 
	return t_success;
	
}

void OXTPSPrinter::DoFetchSettings(void*& r_buffer, uint4& r_length)
{
	OXTDictionary t_dictionary;
	
	OXTAutoMallocPointer<char> t_name;
	if (OXTStringConvertToUTF8String(PrinterName(), &t_name))
		t_dictionary . Set(OXTFourCharCode("NMEA"), OXTString(*t_name, strlen(*t_name) + 1));

	t_dictionary . Pickle(r_buffer, r_length);
}

bool OXTPSPrinter::DoFetchName(OXTStringRef& r_name)
{
	r_name = OXTValueRetain(PrinterName());
	return true;
}

void OXTPSPrinter::DoResync(void)
{
	// OXT-Beyond: how close to its edges the printer prints isn't known, so the
	// printRectangle is the page. (It was a US Letter page whatever the paper
	// was, and that page on its side once a printer was chosen.)
	SetDeviceRectangle(GetPageRectangle());
	m_resync = false;
}

OXTPrinterDialogResult OXTPSPrinter::DoPrinterSetup(bool p_window_modal, Window p_owner)
{
	SyncSettings () ;
	
	OXTPrinterDialogResult ret ; 
	ret = OXTA_gtk_printer_setup( m_printersettings ) ;
	if ( ret == PRINTER_DIALOG_RESULT_OKAY )
	{
		FlushSettings () ;
		
		// OXT-Beyond: also when it is a printer again, after "Print to File"
		SetDeviceOutput( m_printersettings . printertype, *m_printersettings . outputfilename );
		SetJobRanges ( m_printersettings . page_range_count, m_printersettings . page_ranges ) ;
	}
		
	return ( ret );
}


OXTPrinterDialogResult OXTPSPrinter::DoPageSetup(bool p_window_modal, Window p_owner)
{
	SyncSettings () ;
	
	OXTPrinterDialogResult ret ; 
	ret = OXTA_gtk_page_setup( m_printersettings ) ;
	if ( ret == PRINTER_DIALOG_RESULT_OKAY )
		FlushSettings () ;
	
	return ( ret ) ;
}

void OXTPSPrinter::FlushSettings ( void ) 
{
	SetPageSize ( m_printersettings . paper_size_width, m_printersettings . paper_size_height ) ;
	SetPageOrientation ( m_printersettings . orientation ) ;
	
	SetJobDuplex ( m_printersettings . duplex_mode ) ;
	SetJobCopies ( m_printersettings . copies ) ;
	SetJobCollate ( m_printersettings . collate ) ;
}

void OXTPSPrinter::SyncSettings (void)
{
	m_printersettings . paper_size_width = GetPageWidth ();
	m_printersettings . paper_size_height = GetPageHeight ();
	m_printersettings . orientation = GetPageOrientation ();
	m_printersettings . duplex_mode = GetJobDuplex ();
	m_printersettings . copies = GetJobCopies ();
	m_printersettings . collate = GetJobCollate ();
	
	free(m_printersettings . page_ranges);
	m_printersettings . page_ranges = NULL;
	m_printersettings . page_range_count = PRINTER_PAGE_RANGE_ALL;
	for (int4 i = 0; i < GetJobRangeCount(); i++)
		OXTOrTellScript(OXTU_disjointrangeinclude(m_printersettings . page_ranges, m_printersettings . page_range_count, GetJobRanges()[i] . from, GetJobRanges()[i] . to));
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the pages go to a printer through a file. The file was always
// "/tmp/tmpprintfile.ps", and since LiveCode 8.0.2 it wasn't written at all: the
// PDF printer, which makes the pages since then, took the name of its file from
// this printer (the printerOutput), where a printer's pages have none. lp then
// said that there was no such file, and nobody heard. Now each print has a file
// of its own, which nobody else can read.
bool OXTPSPrinter::CreatePrintFile(void)
{
    RemovePrintFile();

    char t_path[] = "/tmp/oxt-print-XXXXXX.pdf";
    int t_fd = mkstemps(t_path, 4);
    if (t_fd == -1)
        return false;
    close(t_fd);

    return OXTStringCreateWithCString(t_path, m_print_file);
}

void OXTPSPrinter::RemovePrintFile(void)
{
    if (m_print_file == nil)
        return;

    OXTAutoStringRefAsSysString t_path;
    if (t_path . Lock(m_print_file))
        unlink(*t_path);
    OXTValueRelease(m_print_file);
    m_print_file = nil;
}

// A print job's title is one line of at most 255 bytes, which 80 characters are
static bool CopyPrintTitle(OXTStringRef p_title, OXTStringRef& r_title)
{
    uindex_t t_length = OXTMin(OXTStringGetLength(p_title), 80U);
    if (t_length > 0 && OXTUnicodeCodepointIsHighSurrogate(OXTStringGetCharAtIndex(p_title, t_length - 1)))
        t_length -= 1;

    OXTAutoStringRef t_title;
    if (!OXTStringMutableCopySubstring(p_title, OXTRangeMake(0, t_length), &t_title))
        return false;
    for (uindex_t i = 0; i < t_length; i++)
        if (OXTUnicodeIsControl(OXTStringGetCharAtIndex(*t_title, i)) &&
            !OXTStringReplace(*t_title, OXTRangeMake(i, 1), OXTSTR(" ")))
            return false;
    return OXTStringCopy(*t_title, r_title);
}

// The command that prints m_print_file: the script's own (the printCommand), or
// one for lp
bool OXTPSPrinter::FormatPrintCommand(OXTStringRef& r_command)
{
    OXTAutoStringRef t_command;
    if (!OXTStringCreateMutable(0, &t_command))
        return false;

    if (GetDeviceCommand() != NULL)
    {
        // "%s" in it is the file's name, and "%%" a percent sign: it was the
        // format of a sprintf
        OXTAutoStringRef t_format;
        if (!OXTStringCreateWithBytes((const byte_t *)GetDeviceCommand(), strlen(GetDeviceCommand()), kOXTStringEncodingUTF8, false, &t_format))
            return false;
        for (uindex_t i = 0; i < OXTStringGetLength(*t_format); i++)
        {
            unichar_t t_char = OXTStringGetCharAtIndex(*t_format, i);
            unichar_t t_next = i + 1 < OXTStringGetLength(*t_format) ? OXTStringGetCharAtIndex(*t_format, i + 1) : 0;
            bool t_is_file = t_char == '%' && t_next == 's';
            if (t_is_file || (t_char == '%' && t_next == '%'))
                i += 1;
            if (!(t_is_file ? OXTStringAppend(*t_command, m_print_file) : OXTStringAppendChar(*t_command, t_char)))
                return false;
        }
        return OXTStringCopy(*t_command, r_command);
    }

    if (!OXTStringAppendFormat(*t_command, "lp"))
        return false;

    // Without a name, lp takes the default printer
    if (m_printersettings . printername . IsSet() &&
        !OXTStringIsEmpty(*m_printersettings . printername) &&
        (!OXTStringAppendFormat(*t_command, " -d") ||
         !OXTLinuxPrintAppendWord(*t_command, *m_printersettings . printername)))
        return false;

    // (These come first: lp takes the last of two that are the same)
    if (m_printersettings . options . IsSet() &&
        !OXTStringAppend(*t_command, *m_printersettings . options))
        return false;

    if (GetJobCopies() > 1 &&
        !OXTStringAppendFormat(*t_command, " -n %u", GetJobCopies()))
        return false;

    if (GetJobCollate() &&
        !OXTStringAppendFormat(*t_command, " -o collate=true"))
        return false;

    // A landscape page is a wide page in the file, and the print system turns it
    // to fit the paper by itself. All it has to be told is to turn it the other
    // way, or a high one upside down. (This was "-o landscape", for the pages of
    // LiveCode's own PostScript.)
    OXTRectangle t_page = GetPageRectangle();
    if ((GetPageOrientation() == PRINTER_ORIENTATION_REVERSE_PORTRAIT || GetPageOrientation() == PRINTER_ORIENTATION_REVERSE_LANDSCAPE) &&
        !OXTStringAppendFormat(*t_command, " -o orientation-requested=%d", t_page . width > t_page . height ? 5 : 6))
        return false;

    // (These were "-sides=...", which is no option of lp.) "none" is the default,
    // and leaves it to the printer, unless the user has seen it in the dialog
    if (GetJobDuplex() != PRINTER_DUPLEX_MODE_SIMPLEX)
    {
        if (!OXTStringAppendFormat(*t_command, " -o sides=two-sided-%s-edge", GetJobDuplex() == PRINTER_DUPLEX_MODE_SHORT_EDGE ? "short" : "long"))
            return false;
    }
    else if (m_printersettings . options . IsSet() &&
             !OXTStringAppendFormat(*t_command, " -o sides=one-sided"))
        return false;

    OXTAutoStringRef t_title;
    if (!CopyPrintTitle(m_print_title, &t_title))
        return false;
    if (!OXTStringIsEmpty(*t_title) &&
        (!OXTStringAppendFormat(*t_command, " -t") ||
         !OXTLinuxPrintAppendWord(*t_command, *t_title)))
        return false;

    return OXTStringAppendFormat(*t_command, " %@", m_print_file) &&
           OXTStringCopy(*t_command, r_command);
}

// Hands m_print_file to the printer, and answers whether that worked
bool OXTPSPrinter::SendPrintFile(void)
{
    OXTAutoStringRef t_command;
    OXTAutoDataRef t_output;
    int t_exit_code = 0;
    bool t_sent = FormatPrintCommand(&t_command) &&
                  OXTsystem -> Shell(*t_command, &t_output, t_exit_code) &&
                  t_exit_code == 0;

    // lp has copied the file when it ends. A script's own command may have
    // started something that still reads it, such as a viewer, so that file
    // stays until the next one is made, or until the program ends
    if (GetDeviceCommand() == NULL)
        RemovePrintFile();

    return t_sent;
}

OXTPrinterResult OXTPSPrinter::DoBeginPrint(OXTStringRef p_document, OXTPrinterDevice*& r_device)
{
	// OXT-Beyond: the file for the pages: the one that the script or the user
	// has named, or one for the printer. Any other output (a preview, which
	// Linux has not) goes nowhere, as before
    OXTAutoStringRef t_path;
	if (GetDeviceOutputType() == PRINTER_OUTPUT_FILE && GetDeviceOutputLocation() != NULL)
	{
		if (!OXTStringCreateWithBytes((const byte_t *)GetDeviceOutputLocation(), strlen(GetDeviceOutputLocation()), kOXTStringEncodingUTF8, false, &t_path))
			return PRINTER_RESULT_ERROR;
	}
	m_to_printer = GetDeviceOutputType() == PRINTER_OUTPUT_DEVICE;
	if (m_to_printer)
	{
		if (!CreatePrintFile())
			return PRINTER_RESULT_ERROR;
		t_path = m_print_file;
	}
	OXTValueRelease(m_print_title);
	m_print_title = OXTValueRetain(p_document);
    
    // Now attempt to create a PDF printer - creation of the custom printer
    // copies all the existing printer state into itself, so we basically get
    // a custom printer configured just like we are.
    OXTPrinterResult t_result = PRINTER_RESULT_ERROR;
    if (MCCustomPrinterCreate(OXTSTR("pdf"), *t_path, kOXTEmptyArray, m_pdf_printer))
	
		// Now all we need to do is get the PDF printer to begin!
		t_result = m_pdf_printer -> DoBeginPrint(p_document, r_device);
	
	// OXT-Beyond: DoEndPrint isn't called for a print that did not begin
	if (t_result != PRINTER_RESULT_SUCCESS)
	{
		delete m_pdf_printer;
		m_pdf_printer = nil;
		if (m_to_printer)
			RemovePrintFile();
	}
	
	return t_result;
}

OXTPrinterResult OXTPSPrinter::DoEndPrint(OXTPrinterDevice* p_device)
{
    // If we have no PDF printer, then we can't do anything.
    if (m_pdf_printer == nil)
        return PRINTER_RESULT_ERROR;
    
    // Get the PDF printer to finish.
	// OXT-Beyond: when it can't, or when the printer doesn't take the pages, the
	// result says so. (It was empty.)
    OXTPrinterResult t_result = m_pdf_printer -> DoEndPrint(p_device);
    
    delete m_pdf_printer;
    m_pdf_printer = nil;
	
	if (m_to_printer)
	{
		if (t_result != PRINTER_RESULT_SUCCESS)
			RemovePrintFile();
		else if (!SendPrintFile())
			t_result = PRINTER_RESULT_ERROR;
	}
	
	return t_result;
}

////////////////////////////////////////////////////////////////////////////////
