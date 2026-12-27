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
	// OXT-Beyond: nil until a printer is chosen or its name is asked for
	MCStringRef printername ;
	
	uint4 copies ;
	bool collate ;
	
	MCPrinterOrientation orientation ;
	
	MCPrinterDuplexMode duplex_mode ;
	
	uint4 paper_size_width ;
	uint4 paper_size_height ;
	
	MCPrinterOutputType printertype ;
	// OXT-Beyond: the file's path, or nil when the pages go to a printer
	MCStringRef outputfilename ;
	MCInterval * page_ranges ;
	int4	page_range_count ;
	
	// OXT-Beyond: what else the user has chosen in the printer dialog, as lp
	// takes it, or nil
	MCStringRef options ;
};

class MCPSPrinter : public MCPrinter
{
public:
	~MCPSPrinter(void);
    
protected:
	void DoInitialize(void);
	void DoFinalize(void);

    bool DoReset(MCStringRef p_name);
	bool DoResetSettings(MCDataRef p_settings);

	void DoFetchSettings(void*& r_buffer, uint4& r_length);
	bool DoFetchName(MCStringRef& r_name);

	void DoResync(void);

	MCPrinterDialogResult DoPrinterSetup(bool p_window_modal, Window p_owner);
	MCPrinterDialogResult DoPageSetup(bool p_window_modal, Window p_owner);

	MCPrinterResult DoBeginPrint(MCStringRef p_document_name, MCPrinterDevice*& r_device);
	MCPrinterResult DoEndPrint(MCPrinterDevice* p_device);
	
private:
	PSPrinterSettings m_printersettings;
    MCCustomPrinter *m_pdf_printer;
    
	// OXT-Beyond: the pages for the printer are written to a file of their own
	// (its path), which goes to the printer under the print job's title
	bool m_to_printer = false;
	MCStringRef m_print_file = nil;
	MCStringRef m_print_title = nil;
	
	MCStringRef PrinterName(void);
	bool CreatePrintFile(void);
	void RemovePrintFile(void);
	bool FormatPrintCommand(MCStringRef& r_command);
	bool SendPrintFile(void);
	void SetDefaults(void);
	
	// This flushes the settings from m_printersettings into the Object's knowledge of them
	void FlushSettings(void);
	void SyncSettings(void);
};

// OXT-Beyond: the names of the printers of this computer, one on each line
bool MCLinuxListPrinters(MCStringRef& r_names);

// OXT-Beyond: adds an option for lp to some others
bool MCLinuxPrintAppendOption(MCStringRef x_options, const char *p_name, const char *p_value);


#endif
