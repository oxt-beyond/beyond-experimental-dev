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
#include "mcio.h"

#include "mcstring.h"
#include "globals.h"
#include "mctheme.h"
#include "util.h"
#include "object.h"
#include "context.h"
#include "globals.h"

#include "stack.h"
#include "region.h"
#include "osspec.h"
#include "variable.h"
 
#include "card.h"
#include "mcerror.h"
#include "util.h"
#include "font.h"

#include "metacontext.h"

#include "lnxflst.h"
#include "printer.h"
#include "lnxpsprinter.h"
#include "lnxdc.h"

#include "lnxans.h"

#include "graphicscontext.h"

#include "securemode.h"
#include "system.h"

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
static bool AskPrintSystem(const char *p_option, MCStringRef& r_answer)
{
    // As for a script's shell(), which this was
    if ((MCsecuremode & MC_SECUREMODE_PROCESS) != 0)
        return false;

    MCAutoStringRef t_command;
    MCAutoDataRef t_output;
    int t_exit_code = 0;
    return MCStringFormat(&t_command, "env LC_ALL=C lpstat %s", p_option) &&
           MCsystem -> Shell(*t_command, &t_output, t_exit_code) &&
           t_exit_code == 0 &&
           MCStringCreateWithBytes(MCDataGetBytePtr(*t_output), MCDataGetLength(*t_output), kMCStringEncodingUTF8, false, r_answer);
}

// OXT-Beyond: the name of the default printer, empty when there is none. (It
// was the last word of whatever lpstat wrote: "destination" for "no system
// default destination".)
static bool CopyDefaultPrinter(MCStringRef& r_name)
{
    MCAutoStringRef t_answer;
    uindex_t t_start, t_end;
    MCStringRef t_label = MCSTR("system default destination: ");
    if (!AskPrintSystem("-d", &t_answer) ||
        !MCStringFirstIndexOf(*t_answer, t_label, 0, kMCStringOptionCompareExact, t_start))
        return MCStringCopy(kMCEmptyString, r_name);

    t_start += MCStringGetLength(t_label);
    if (!MCStringFirstIndexOfChar(*t_answer, '\n', t_start, kMCStringOptionCompareExact, t_end))
        t_end = MCStringGetLength(*t_answer);
    return MCStringCopySubstring(*t_answer, MCRangeMakeMinMax(t_start, t_end), r_name);
}

// OXT-Beyond: lpstat writes a line for each printer, and one below it with the
// reason when that takes no pages. (The first word of every line was taken for a
// printer, of the reason and of an error message too.)
bool MCLinuxListPrinters(MCStringRef& r_names)
{
    MCAutoStringRef t_answer;
    MCAutoListRef t_names;
    if (!AskPrintSystem("-a", &t_answer))
        t_answer = kMCEmptyString;
    if (!MCListCreateMutable('\n', &t_names))
        return false;

    uindex_t t_start = 0;
    while (t_start < MCStringGetLength(*t_answer))
    {
        uindex_t t_end, t_space;
        if (!MCStringFirstIndexOfChar(*t_answer, '\n', t_start, kMCStringOptionCompareExact, t_end))
            t_end = MCStringGetLength(*t_answer);

        // "NAME accepting requests since ...", or "NAME not accepting requests
        // since ..." for one that takes nothing now
        if (MCStringSubstringContains(*t_answer, MCRangeMakeMinMax(t_start, t_end), MCSTR(" accepting requests since "), kMCStringOptionCompareExact) &&
            MCStringFirstIndexOfChar(*t_answer, ' ', t_start, kMCStringOptionCompareExact, t_space) &&
            !MCListAppendSubstring(*t_names, *t_answer, MCRangeMakeMinMax(t_start, t_space)))
            return false;

        t_start = t_end + 1;
    }

    return MCListCopyAsString(*t_names, r_names);
}

////////////////////////////////////////////////////////////////////////////////

MCPSPrinter::~MCPSPrinter(void)
{
    RemovePrintFile();
    MCValueRelease(m_print_title);
}

void MCPSPrinter::SetDefaults(void)
{
	m_printersettings . orientation = PRINTER_DEFAULT_PAGE_ORIENTATION ;
	m_printersettings . copies = PRINTER_DEFAULT_JOB_COPIES ;
	m_printersettings . paper_size_height = PRINTER_DEFAULT_PAGE_HEIGHT ;
	m_printersettings . paper_size_width  = PRINTER_DEFAULT_PAGE_WIDTH ;
	m_printersettings . collate = PRINTER_DEFAULT_JOB_COLLATE ;
	m_printersettings . duplex_mode = PRINTER_DEFAULT_JOB_DUPLEX ;
}

void MCPSPrinter::DoInitialize(void)
{
    // Set up our settings buffer to some defaults ...
	SetDefaults();
	
	// OXT-Beyond: the print system is asked for the default printer when its
	// name is needed. (It was asked each time an app started.)
	m_printersettings . printername = nil ;
	m_printersettings . printertype = PRINTER_OUTPUT_DEVICE ;
	m_printersettings . outputfilename = nil ;

	m_printersettings . page_ranges = NULL ;
	m_printersettings . page_range_count = PRINTER_PAGE_RANGE_ALL ;
	m_printersettings . options = nil ;
    
    // We only ever have a (wrapped) PDF Printer temporarily.
    m_pdf_printer = nil;
}

void MCPSPrinter::DoFinalize(void)
{
    delete m_pdf_printer;

	MCValueRelease(m_printersettings . printername);
	MCValueRelease(m_printersettings . outputfilename);
	MCValueRelease(m_printersettings . options);
	free(m_printersettings . page_ranges);
}

// OXT-Beyond: the name of the printer that was chosen, or of the default one
MCStringRef MCPSPrinter::PrinterName(void)
{
    if (m_printersettings . printername == nil &&
        !CopyDefaultPrinter(m_printersettings . printername))
        m_printersettings . printername = MCValueRetain(kMCEmptyString);

    return m_printersettings . printername;
}

bool MCPSPrinter::DoReset(MCStringRef p_name)
{
    // OXT-Beyond: an empty name is the default printer's. (The printer that
    // was chosen before stayed chosen.)
    MCValueRelease(m_printersettings . printername);
    m_printersettings . printername = MCStringIsEmpty(p_name) ? nil : MCValueRetain(p_name);
    MCValueRelease(m_printersettings . options);
    m_printersettings . options = nil;
	
	// OXT-Beyond: the settings are the defaults again, also after a print or a
	// dialog. (They were then those of the last print or dialog.)
	SetDefaults();
	FlushSettings();
	
	// MDW-2013-04-16: [[ x64 ]] DoReset needs to return a bool
	return true;
}


bool MCPSPrinter::DoResetSettings(MCDataRef p_settings)
{
	bool t_success;
	t_success = true;

	MCDictionary t_dictionary;
	if (t_success)	
		t_success = t_dictionary . Unpickle(MCDataGetBytePtr(p_settings), MCDataGetLength(p_settings));

	MCString t_name;
	if (t_success)
		t_success = t_dictionary . Get('NMEA', t_name);
		
	// (The NUL at the end of the name is among the settings)
	MCAutoStringRef t_printer;
	if (t_success)
		t_success = MCStringCreateWithBytes((const byte_t *)t_name . getstring(), strnlen(t_name . getstring(), t_name . getlength()), kMCStringEncodingUTF8, false, &t_printer);
		
	if ( t_success ) 
	{
		MCValueRelease(m_printersettings . printername);
		m_printersettings . printername = t_printer . Take();
		MCValueRelease(m_printersettings . options);
		m_printersettings . options = nil;
	}
 
	return t_success;
	
}

void MCPSPrinter::DoFetchSettings(void*& r_buffer, uint4& r_length)
{
	MCDictionary t_dictionary;
	
	MCAutoMallocPointer<char> t_name;
	if (MCStringConvertToUTF8String(PrinterName(), &t_name))
		t_dictionary . Set('NMEA', MCString(*t_name, strlen(*t_name) + 1));

	t_dictionary . Pickle(r_buffer, r_length);
}

bool MCPSPrinter::DoFetchName(MCStringRef& r_name)
{
	r_name = MCValueRetain(PrinterName());
	return true;
}

void MCPSPrinter::DoResync(void)
{
	// OXT-Beyond: how close to its edges the printer prints isn't known, so the
	// printRectangle is the page. (It was a US Letter page whatever the paper
	// was, and that page on its side once a printer was chosen.)
	SetDeviceRectangle(GetPageRectangle());
	m_resync = false;
}

MCPrinterDialogResult MCPSPrinter::DoPrinterSetup(bool p_window_modal, Window p_owner)
{
	SyncSettings () ;
	
	MCPrinterDialogResult ret ; 
	ret = MCA_gtk_printer_setup( m_printersettings ) ;
	if ( ret == PRINTER_DIALOG_RESULT_OKAY )
	{
		FlushSettings () ;
		
		// OXT-Beyond: also when it is a printer again, after "Print to File"
		SetDeviceOutput( m_printersettings . printertype, m_printersettings . outputfilename );
		SetJobRanges ( m_printersettings . page_range_count, m_printersettings . page_ranges ) ;
	}
		
	return ( ret );
}


MCPrinterDialogResult MCPSPrinter::DoPageSetup(bool p_window_modal, Window p_owner)
{
	SyncSettings () ;
	
	MCPrinterDialogResult ret ; 
	ret = MCA_gtk_page_setup( m_printersettings ) ;
	if ( ret == PRINTER_DIALOG_RESULT_OKAY )
		FlushSettings () ;
	
	return ( ret ) ;
}

void MCPSPrinter::FlushSettings ( void ) 
{
	SetPageSize ( m_printersettings . paper_size_width, m_printersettings . paper_size_height ) ;
	SetPageOrientation ( m_printersettings . orientation ) ;
	
	SetJobDuplex ( m_printersettings . duplex_mode ) ;
	SetJobCopies ( m_printersettings . copies ) ;
	SetJobCollate ( m_printersettings . collate ) ;
}

void MCPSPrinter::SyncSettings (void)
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
		MCU_disjointrangeinclude(m_printersettings . page_ranges, m_printersettings . page_range_count, GetJobRanges()[i] . from, GetJobRanges()[i] . to);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the pages go to a printer through a file. The file was always
// "/tmp/tmpprintfile.ps", and since LiveCode 8.0.2 it wasn't written at all: the
// PDF printer, which makes the pages since then, took the name of its file from
// this printer (the printerOutput), where a printer's pages have none. lp then
// said that there was no such file, and nobody heard. Now each print has a file
// of its own, which nobody else can read.
bool MCPSPrinter::CreatePrintFile(void)
{
    RemovePrintFile();

    char t_path[] = "/tmp/oxt-print-XXXXXX.pdf";
    int t_fd = mkstemps(t_path, 4);
    if (t_fd == -1)
        return false;
    close(t_fd);

    return MCStringCreateWithCString(t_path, m_print_file);
}

void MCPSPrinter::RemovePrintFile(void)
{
    if (m_print_file == nil)
        return;

    MCAutoStringRefAsSysString t_path;
    if (t_path . Lock(m_print_file))
        unlink(*t_path);
    MCValueRelease(m_print_file);
    m_print_file = nil;
}

// Adds a word to a command for the shell, whatever is in the word
static bool AppendWord(MCStringRef x_command, MCStringRef p_word)
{
    MCAutoStringRef t_word;
    return MCStringMutableCopy(p_word, &t_word) &&
           MCStringFindAndReplace(*t_word, MCSTR("'"), MCSTR("'\\''"), kMCStringOptionCompareExact) &&
           MCStringAppendFormat(x_command, " '%@'", *t_word);
}

bool MCLinuxPrintAppendOption(MCStringRef x_options, const char *p_name, const char *p_value)
{
    MCAutoStringRef t_value, t_option;
    if (!MCStringCreateWithBytes((const byte_t *)p_value, strlen(p_value), kMCStringEncodingUTF8, false, &t_value) ||
        !MCStringCreateMutable(0, &t_option) ||
        !MCStringAppendFormat(*t_option, "%s=", p_name))
        return false;

    // lp takes a space for the start of another option, and reads quotes
    for (uindex_t i = 0; i < MCStringGetLength(*t_value); i++)
    {
        unichar_t t_char = MCStringGetCharAtIndex(*t_value, i);
        if ((t_char == ' ' || t_char == '\'' || t_char == '"' || t_char == '\\' || t_char == '{') &&
            !MCStringAppendChar(*t_option, '\\'))
            return false;
        if (!MCStringAppendChar(*t_option, t_char))
            return false;
    }

    return MCStringAppendFormat(x_options, " -o") &&
           AppendWord(x_options, *t_option);
}

// A print job's title is one line of at most 255 bytes, which 80 characters are
static bool CopyPrintTitle(MCStringRef p_title, MCStringRef& r_title)
{
    uindex_t t_length = MCMin(MCStringGetLength(p_title), 80U);
    if (t_length > 0 && MCUnicodeCodepointIsHighSurrogate(MCStringGetCharAtIndex(p_title, t_length - 1)))
        t_length -= 1;

    MCAutoStringRef t_title;
    if (!MCStringMutableCopySubstring(p_title, MCRangeMake(0, t_length), &t_title))
        return false;
    for (uindex_t i = 0; i < t_length; i++)
        if (MCUnicodeIsControl(MCStringGetCharAtIndex(*t_title, i)) &&
            !MCStringReplace(*t_title, MCRangeMake(i, 1), MCSTR(" ")))
            return false;
    return MCStringCopy(*t_title, r_title);
}

// The command that prints m_print_file: the script's own (the printCommand), or
// one for lp
bool MCPSPrinter::FormatPrintCommand(MCStringRef& r_command)
{
    MCAutoStringRef t_command;
    if (!MCStringCreateMutable(0, &t_command))
        return false;

    if (GetDeviceCommand() != NULL)
    {
        // "%s" in it is the file's name, and "%%" a percent sign: it was the
        // format of a sprintf
        MCAutoStringRef t_format;
        if (!MCStringCreateWithBytes((const byte_t *)GetDeviceCommand(), strlen(GetDeviceCommand()), kMCStringEncodingUTF8, false, &t_format))
            return false;
        for (uindex_t i = 0; i < MCStringGetLength(*t_format); i++)
        {
            unichar_t t_char = MCStringGetCharAtIndex(*t_format, i);
            unichar_t t_next = i + 1 < MCStringGetLength(*t_format) ? MCStringGetCharAtIndex(*t_format, i + 1) : 0;
            bool t_is_file = t_char == '%' && t_next == 's';
            if (t_is_file || (t_char == '%' && t_next == '%'))
                i += 1;
            if (!(t_is_file ? MCStringAppend(*t_command, m_print_file) : MCStringAppendChar(*t_command, t_char)))
                return false;
        }
        return MCStringCopy(*t_command, r_command);
    }

    if (!MCStringAppendFormat(*t_command, "lp"))
        return false;

    // Without a name, lp takes the default printer
    if (m_printersettings . printername != nil &&
        !MCStringIsEmpty(m_printersettings . printername) &&
        (!MCStringAppendFormat(*t_command, " -d") ||
         !AppendWord(*t_command, m_printersettings . printername)))
        return false;

    // (These come first: lp takes the last of two that are the same)
    if (m_printersettings . options != nil &&
        !MCStringAppend(*t_command, m_printersettings . options))
        return false;

    if (GetJobCopies() > 1 &&
        !MCStringAppendFormat(*t_command, " -n %u", GetJobCopies()))
        return false;

    if (GetJobCollate() &&
        !MCStringAppendFormat(*t_command, " -o collate=true"))
        return false;

    // A landscape page is a wide page in the file, and the print system turns it
    // to fit the paper by itself. All it has to be told is to turn it the other
    // way, or a high one upside down. (This was "-o landscape", for the pages of
    // LiveCode's own PostScript.)
    MCRectangle t_page = GetPageRectangle();
    if ((GetPageOrientation() == PRINTER_ORIENTATION_REVERSE_PORTRAIT || GetPageOrientation() == PRINTER_ORIENTATION_REVERSE_LANDSCAPE) &&
        !MCStringAppendFormat(*t_command, " -o orientation-requested=%d", t_page . width > t_page . height ? 5 : 6))
        return false;

    // (These were "-sides=...", which is no option of lp.) "none" is the default,
    // and leaves it to the printer, unless the user has seen it in the dialog
    if (GetJobDuplex() != PRINTER_DUPLEX_MODE_SIMPLEX)
    {
        if (!MCStringAppendFormat(*t_command, " -o sides=two-sided-%s-edge", GetJobDuplex() == PRINTER_DUPLEX_MODE_SHORT_EDGE ? "short" : "long"))
            return false;
    }
    else if (m_printersettings . options != nil &&
             !MCStringAppendFormat(*t_command, " -o sides=one-sided"))
        return false;

    MCAutoStringRef t_title;
    if (!CopyPrintTitle(m_print_title, &t_title))
        return false;
    if (!MCStringIsEmpty(*t_title) &&
        (!MCStringAppendFormat(*t_command, " -t") ||
         !AppendWord(*t_command, *t_title)))
        return false;

    return MCStringAppendFormat(*t_command, " %@", m_print_file) &&
           MCStringCopy(*t_command, r_command);
}

// Hands m_print_file to the printer, and answers whether that worked
bool MCPSPrinter::SendPrintFile(void)
{
    MCAutoStringRef t_command;
    MCAutoDataRef t_output;
    int t_exit_code = 0;
    bool t_sent = FormatPrintCommand(&t_command) &&
                  MCsystem -> Shell(*t_command, &t_output, t_exit_code) &&
                  t_exit_code == 0;

    // lp has copied the file when it ends. A script's own command may have
    // started something that still reads it, such as a viewer, so that file
    // stays until the next one is made, or until the program ends
    if (GetDeviceCommand() == NULL)
        RemovePrintFile();

    return t_sent;
}

MCPrinterResult MCPSPrinter::DoBeginPrint(MCStringRef p_document, MCPrinterDevice*& r_device)
{
	// OXT-Beyond: the file for the pages: the one that the script or the user
	// has named, or one for the printer. Any other output (a preview, which
	// Linux has not) goes nowhere, as before
    MCAutoStringRef t_path;
	if (GetDeviceOutputType() == PRINTER_OUTPUT_FILE && GetDeviceOutputLocation() != NULL)
	{
		if (!MCStringCreateWithBytes((const byte_t *)GetDeviceOutputLocation(), strlen(GetDeviceOutputLocation()), kMCStringEncodingUTF8, false, &t_path))
			return PRINTER_RESULT_ERROR;
	}
	m_to_printer = GetDeviceOutputType() == PRINTER_OUTPUT_DEVICE;
	if (m_to_printer)
	{
		if (!CreatePrintFile())
			return PRINTER_RESULT_ERROR;
		t_path = m_print_file;
	}
	MCValueRelease(m_print_title);
	m_print_title = MCValueRetain(p_document);
    
    // Now attempt to create a PDF printer - creation of the custom printer
    // copies all the existing printer state into itself, so we basically get
    // a custom printer configured just like we are.
    MCPrinterResult t_result = PRINTER_RESULT_ERROR;
    if (MCCustomPrinterCreate(MCSTR("pdf"), *t_path, kMCEmptyArray, m_pdf_printer))
	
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

MCPrinterResult MCPSPrinter::DoEndPrint(MCPrinterDevice* p_device)
{
    // If we have no PDF printer, then we can't do anything.
    if (m_pdf_printer == nil)
        return PRINTER_RESULT_ERROR;
    
    // Get the PDF printer to finish.
	// OXT-Beyond: when it can't, or when the printer doesn't take the pages, the
	// result says so. (It was empty.)
    MCPrinterResult t_result = m_pdf_printer -> DoEndPrint(p_device);
    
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
