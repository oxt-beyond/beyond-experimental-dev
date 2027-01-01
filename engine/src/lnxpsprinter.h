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

#ifndef __PSPRINTER_H__
#define __PSPRINTER_H__

// This structure will hold all our printer settings.
struct PSPrinterSettings
{
	PSPrinterSettings(void) = default;
	PSPrinterSettings(const PSPrinterSettings&) = delete;
	PSPrinterSettings& operator = (const PSPrinterSettings&) = delete;
	~PSPrinterSettings(void)
	{
		free(page_ranges);
	}

	// OXT-Beyond: nil until a printer is chosen or its name is asked for
	OXTAutoStringRef printername ;
	
	uint4 copies ;
	bool collate ;
	
	OXTPrinterOrientation orientation ;
	
	OXTPrinterDuplexMode duplex_mode ;
	
	uint4 paper_size_width ;
	uint4 paper_size_height ;
	
	OXTPrinterOutputType printertype ;
	// OXT-Beyond: the file's path, or nil when the pages go to a printer
	OXTAutoStringRef outputfilename ;
	// (OXTU_disjointrangeinclude makes it)
	OXTInterval * page_ranges = nullptr ;
	int4	page_range_count ;
	
	// OXT-Beyond: what else the user has chosen in the printer dialog, as lp
	// takes it, or nil
	OXTAutoStringRef options ;
};

class OXTPSPrinter : public OXTPrinter
{
public:
	~OXTPSPrinter(void);
    
protected:
	void DoInitialize(void);
	void DoFinalize(void);

    bool DoReset(OXTStringRef p_name);
	bool DoResetSettings(OXTDataRef p_settings);

	void DoFetchSettings(void*& r_buffer, uint4& r_length);
	bool DoFetchName(OXTStringRef& r_name);

	void DoResync(void);

	OXTPrinterDialogResult DoPrinterSetup(bool p_window_modal, Window p_owner);
	OXTPrinterDialogResult DoPageSetup(bool p_window_modal, Window p_owner);

	OXTPrinterResult DoBeginPrint(OXTStringRef p_document_name, OXTPrinterDevice*& r_device);
	OXTPrinterResult DoEndPrint(OXTPrinterDevice* p_device);
	
private:
	PSPrinterSettings m_printersettings;
    OXTCustomPrinter *m_pdf_printer;
    
	// OXT-Beyond: the pages for the printer are written to a file of their own
	// (its path), which goes to the printer under the print job's title
	bool m_to_printer = false;
	OXTStringRef m_print_file = nil;
	OXTStringRef m_print_title = nil;
	
	OXTStringRef PrinterName(void);
	bool CreatePrintFile(void);
	void RemovePrintFile(void);
	bool FormatPrintCommand(OXTStringRef& r_command);
	bool SendPrintFile(void);
	void SetDefaults(void);
	
	// This flushes the settings from m_printersettings into the Object's knowledge of them
	void FlushSettings(void);
	void SyncSettings(void);
};

// OXT-Beyond: the names of the printers of this computer, one on each line
bool OXTLinuxListPrinters(OXTStringRef& r_names);

// OXT-Beyond: adds a word to a command for the shell, and an option for lp to some others
// (lnxprintcommand.cpp)
bool OXTLinuxPrintAppendWord(OXTStringRef x_command, OXTStringRef p_word);
bool OXTLinuxPrintAppendOption(OXTStringRef x_options, const char *p_name, const char *p_value);


#endif
