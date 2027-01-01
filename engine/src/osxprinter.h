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

#ifndef __OXT_OSXPRINTER__
#define __OXT_OSXPRINTER__

#ifndef __OXT_PRINTER__
#include "printer.h"
#endif

class OXTMacOSXPrinterDevice: public OXTPrinterDevice
{
public:
	OXTMacOSXPrinterDevice(void);
	~OXTMacOSXPrinterDevice(void);

	OXTPrinterResult Start(PMPrintSession p_session, PMPrintSettings p_settings, PMPageFormat p_page_format, bool p_color);
	OXTPrinterResult Finish(void);

	const char *Error(void) const;

	OXTPrinterResult Cancel(void);

	OXTPrinterResult Show(void);

	OXTPrinterResult Begin(const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, OXTContext*& r_context);
	OXTPrinterResult End(OXTContext *p_context);

	OXTPrinterResult Anchor(const char *name, double x, double y);
	OXTPrinterResult Link(const char *dest, const OXTPrinterRectangle& area, OXTPrinterLinkType type);
	OXTPrinterResult Bookmark(const char *title, double x, double y, int depth, bool closed);

private:
	OXTPrinterResult BeginPage(void);

	OXTPrinterResult HandleError(OSStatus p_error, const char *p_message);

	PMPrintSession m_session;
	PMPrintSettings m_settings;
	PMPageFormat m_page_format;
	OXTAutoMallocPointer<char> m_error;
	bool m_page_started;
	bool m_has_pages;
	bool m_color;

	OXTPrinterRectangle m_src_rect, m_dst_rect;
};

class OXTMacOSXPrinter: public OXTPrinter
{
public:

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

	OXTPrinterResult DoBeginPrint(OXTStringRef p_document, OXTPrinterDevice*& r_device);
	OXTPrinterResult DoEndPrint(OXTPrinterDevice* p_device);

private:
	bool Reset(OXTStringRef p_name, PMPrintSettings p_settings, PMPageFormat p_page_format);

	void ResetSession(void);

	// (false when the output that is set can't be used)
	bool GetProperties(bool p_include_output = false);
	// (p_include_job: the page ranges and the colours too)
	void SetProperties(bool p_include_output = false, bool p_include_job = true);

	// This call updates the device rect and device features props.
	void SetDerivedProperties(void);
	
	OXTPrinterDialogResult DoDialog(bool p_window_modal, Window p_owner, bool p_is_settings);

	//

	bool m_valid;
	// The printer has no colours to choose
	bool m_only_gray;
	PMPrinter m_printer;
	PMPaper m_paper;
	PMPrintSettings m_settings;
	PMPageFormat m_page_format;
	PMPrintSession m_session;
};

#endif
