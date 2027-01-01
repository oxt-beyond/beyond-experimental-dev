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

// What Windows and a printer's driver say of the printer.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "util.h"

#include "w32printer-info.h"

///////////////////////////////////////////////////////////////////////////////

void WindowsGetDefaultPrinter(OXTStringRef &r_printer)
{
	DWORD t_size;
	t_size = 0;
	GetDefaultPrinterW(NULL, &t_size);

	OXTAutoArray<unichar_t> t_buffer;
	if (!t_buffer.New(t_size) ||
	    GetDefaultPrinterW(t_buffer.Ptr(), &t_size) == 0)
		r_printer = OXTValueRetain(kOXTEmptyString);
	else
		// (the size counts the null character at its end)
		OXTMust(OXTStringCreateWithChars(t_buffer.Ptr(), t_size - 1, r_printer));
}

static HANDLE Win32OpenPrinter(OXTStringRef p_name)
{
	HANDLE t_printer;
	PRINTER_DEFAULTSW t_defaults;
	t_defaults . pDatatype = NULL;
	t_defaults . pDevMode = NULL;
	t_defaults . DesiredAccess = PRINTER_ACCESS_USE;

	OXTAutoStringRefAsLPWSTR t_name_wstr;
	if (!t_name_wstr.Lock(p_name) ||
	    OpenPrinterW(*t_name_wstr, &t_printer, &t_defaults) == 0)
		return NULL;

	return t_printer;
}

DEVMODEW *WindowsGetPrinterInfo(OXTStringRef p_printer_name, DEVMODEW *p_indevmode)
{
	bool t_success;
	t_success = true;

	HANDLE t_printer;
	t_printer = NULL;
	if (t_success)
	{
		t_printer = Win32OpenPrinter(p_printer_name);
		if (t_printer == NULL)
			t_success = false;
	}

	LONG t_devmode_size;
	if (t_success)
	{
		t_devmode_size = DocumentPropertiesW(NULL, t_printer, NULL, NULL, NULL, 0);
		if (t_devmode_size < 0)
			t_success = false;
	}

	// SN-2015-03-05: [[ Bug 14160 ]] Ensure that the value returned
	//  has been initialised (otherwise, we are at the risk a non-nil
	//  value is returned, and OXTWindowsPrinter::DoInitialise will not
	//  return false.
	OXTAutoMallocPointer<DEVMODEW> t_devmode;
	if (t_success)
	{
		// NOTE: the memory required for the DEVMODE buffer can be bigger than
		// the DEVMODE structure as the printer driver may append extra data
		t_devmode = (DEVMODEW*)malloc(t_devmode_size);
		if (!t_devmode || DocumentPropertiesW(NULL, t_printer, NULL, t_devmode . Get(), p_indevmode, (p_indevmode != NULL ? DM_IN_BUFFER : 0) | DM_OUT_BUFFER) < 0)
			// OXT-Beyond: nothing was written into it
			t_devmode = nullptr;
		else
		{
			if ((t_devmode -> dmFields & DM_PAPERSIZE) == 0)
			{
				t_devmode -> dmFields |= DM_PAPERSIZE;
				t_devmode -> dmPaperSize = 0;
			}
		}
	}

	if (t_printer != NULL)
		ClosePrinter(t_printer);

	return t_devmode . Release();
}

// OXT-Beyond: DeviceCapabilities answers -1 for what a driver doesn't know. That was
// taken for a large count: four billion paper sizes, and every feature there is.
bool WindowsGetPrinterPaperSize(OXTStringRef p_name, DEVMODEW *p_devmode, POINT& r_point)
{
	OXTAutoStringRefAsWString t_name_wstr;
	if (!t_name_wstr.Lock(p_name))
		return false;
	
	int t_papers_size;
	t_papers_size = DeviceCapabilitiesW(*t_name_wstr, L"", DC_PAPERS, NULL, p_devmode);

	int t_papersizes_size;
	t_papersizes_size = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_PAPERSIZE, NULL, p_devmode);

	if (t_papers_size <= 0 || t_papersizes_size <= 0)
		return false;

	OXTAutoArray<WORD> t_papers;
	OXTAutoArray<POINT> t_papersizes;
	if (!t_papers . New(t_papers_size) || !t_papersizes . New(t_papersizes_size))
		return false;

	int t_papers_count;
	t_papers_count = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_PAPERS, (LPWSTR)t_papers . Ptr(), p_devmode);

	int t_papersizes_count;
	t_papersizes_count = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_PAPERSIZE, (LPWSTR)t_papersizes . Ptr(), p_devmode);

	bool t_success;
	t_success = false;
	if (t_papers_count >= 0 && t_papersizes_count >= 0)
	{
		for(int i = 0; i < t_papers_count && i < t_papersizes_count; ++i)
			if (p_devmode -> dmPaperSize == t_papers[i])
			{
				r_point = t_papersizes[i];
				t_success = true;
				break;
			}
	}

	return t_success;
}

bool WindowsGetPrinterPaperIndex(OXTStringRef p_name, DEVMODEW *p_devmode, uint32_t p_width_pts, uint32_t p_height_pts, uint32_t& r_index)
{
	OXTAutoStringRefAsWString t_name_wstr;
	if (!t_name_wstr.Lock(p_name))
		return false;
	
	int t_papers_size;
	t_papers_size = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_PAPERS, NULL, p_devmode);

	int t_papersizes_size;
	t_papersizes_size = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_PAPERSIZE, NULL, p_devmode);

	if (t_papers_size <= 0 || t_papersizes_size <= 0)
		return false;

	OXTAutoArray<WORD> t_papers;
	OXTAutoArray<POINT> t_papersizes;
	if (!t_papers . New(t_papers_size) || !t_papersizes . New(t_papersizes_size))
		return false;

	int t_papers_count;
	t_papers_count = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_PAPERS, (LPWSTR)t_papers . Ptr(), p_devmode);

	int t_papersizes_count;
	t_papersizes_count = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_PAPERSIZE, (LPWSTR)t_papersizes . Ptr(), p_devmode);

	bool t_success;
	t_success = false;
	if (t_papers_count >= 0 && t_papersizes_count >= 0)
	{
		for(int i = 0; i < t_papers_count && i < t_papersizes_count; ++i)
			if (TenthMillimetresToPoints(t_papersizes[i] . x) == p_width_pts && TenthMillimetresToPoints(t_papersizes[i] . y) == p_height_pts)
			{
				r_index = t_papers[i];
				t_success = true;
				break;
			}
	}

	return t_success;
}

OXTPrinterFeatureSet WindowsGetPrinterFeatures(OXTStringRef p_name, DEVMODEW *p_devmode)
{
	OXTAutoStringRefAsWString t_name_wstr;
	if (!t_name_wstr.Lock(p_name))
		return 0;
	
	OXTPrinterFeatureSet t_features;
	t_features = 0;

	int t_copies;
	t_copies = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_COPIES, NULL, p_devmode);
	if (t_copies > 1)
		t_features |= PRINTER_FEATURE_COPIES;

	int t_collate;
	t_collate = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_COLLATE, NULL, p_devmode);
	if (t_collate > 0)
		t_features |= PRINTER_FEATURE_COLLATE;

	int t_duplex;
	t_duplex = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_DUPLEX, NULL, p_devmode);
	if (t_duplex > 0)
		t_features |= PRINTER_FEATURE_DUPLEX;

	int t_color;
	t_color = DeviceCapabilitiesW(*t_name_wstr, NULL, DC_COLORDEVICE, NULL, p_devmode);
	if (t_color > 0)
		t_features |= PRINTER_FEATURE_COLOR;

	return t_features;
}

OXTRectangle WindowsGetPrinterRectangle(OXTStringRef p_name, DEVMODEW *p_devmode)
{
	OXTRectangle t_rect;
	OXTU_set_rect(t_rect, 0, 0, 0, 0);

	OXTAutoStringRefAsWString t_name_wstr;
	if (!t_name_wstr.Lock(p_name))
		return t_rect;

	// MW-2008-03-26: [[ Bug 5936 ]] Make sure the IC is actually created and
	//   that we don't attempt to divide by 0 if the resolution is returned as
	//   0.
	HDC t_dc;
	t_dc = CreateICW(p_devmode -> dmDeviceName, *t_name_wstr, NULL, p_devmode);
	if (t_dc != NULL)
	{
		int t_physical_width, t_physical_height;
		t_physical_width = GetDeviceCaps(t_dc, PHYSICALWIDTH);
		t_physical_height = GetDeviceCaps(t_dc, PHYSICALHEIGHT);

		int t_offset_x, t_offset_y;
		t_offset_x = GetDeviceCaps(t_dc, PHYSICALOFFSETX);
		t_offset_y = GetDeviceCaps(t_dc, PHYSICALOFFSETY);

		int t_width, t_height;
		t_width = GetDeviceCaps(t_dc, HORZRES);
		t_height = GetDeviceCaps(t_dc, VERTRES);

		int t_scale;
		if (p_devmode != NULL)
			t_scale = p_devmode -> dmScale;
		else
			t_scale = 100;

		if (t_scale == 0)
			t_scale = 100;

		int32_t t_dpi_x, t_dpi_y;
		t_dpi_x = GetDeviceCaps(t_dc, LOGPIXELSX) * t_scale;
		t_dpi_y = GetDeviceCaps(t_dc, LOGPIXELSY) * t_scale;

		DeleteDC(t_dc);

		if (t_dpi_x != 0 && t_dpi_y != 0)
			OXTU_set_rect(t_rect, t_offset_x * 72 * 100 / t_dpi_x, t_offset_y * 72 * 100 / t_dpi_y, t_width * 72 * 100 / t_dpi_x, t_height * 72 * 100 / t_dpi_y);
	}

	return t_rect;
}
