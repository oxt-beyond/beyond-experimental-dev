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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "osspec.h"
#include "image.h"
#include "stack.h"
#include "util.h"
#include "stacklst.h"

#include "globals.h"
#include "notify.h"

#include "w32dc.h"
#include "tooltip-placement.h"
#include "w32printer.h"
#include "resolution.h"
#include "mode.h"

#include "w32compat.h"

#include "mctheme.h"

#include "graphicscontext.h"
#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

static inline POINT MCPointToWin32POINT(const MCPoint &p_point)
{
	POINT t_point;
	t_point.x = p_point.x;
	t_point.y = p_point.y;

	return t_point;
}

////////////////////////////////////////////////////////////////////////////////

MCScreenDC::MCScreenDC()
{
	f_src_dc = NULL;
	f_dst_dc = NULL;

#ifdef FEATURE_TASKBAR_ICON
	f_has_icon = False;
	f_icon_menu = NULL;
#endif

	pendingevents = NULL;
	beeppitch = 440L;                    //440 Hz
	beepduration = 100;                 // 1/100 second
	grabbingclipboard = False;
	exposures = False;
	opened = 0;
	taskbarhidden = False;

	backdrop_active = false;
	backdrop_hard = false;
	backdrop_window = NULL;
	memset(&backdrop_colour, 0, sizeof(MCColor));
	backdrop_pattern = NULL;
	backdrop_badge = NULL;

	m_printer_dc = NULL;
	m_printer_dc_locked = false;
	m_printer_dc_changed = false;

	/* Initialize metrics with sensible defaults. */
	m_metrics_x_dpi = 96;
	m_metrics_y_dpi = 96;
	memset(&m_metrics_non_client, 0, sizeof(m_metrics_non_client));
}

MCScreenDC::~MCScreenDC()
{
	showtaskbar();
	while (opened)
		close(True);
	if (ncolors != 0)
	{
		uint2 i;
		for (i = 0 ; i < ncolors ; i++)
		{
			if (colornames[i] != NULL)
				MCValueRelease(colornames[i]);
		}
		delete colors;
		delete colornames;
		delete allocs;
	}
	while (pendingevents != NULL)
	{
		MCEventnode *tptr =(MCEventnode *)pendingevents->remove(pendingevents);
		delete tptr;
	}
}

bool MCScreenDC::hasfeature(MCPlatformFeature p_feature)
{
	switch(p_feature)
	{
	case PLATFORM_FEATURE_WINDOW_TRANSPARENCY:
		return MCmajorosversion >= MCOSVersionMake(5,0,0);
	break;

	case PLATFORM_FEATURE_OS_COLOR_DIALOGS:
	case PLATFORM_FEATURE_OS_FILE_DIALOGS:
	case PLATFORM_FEATURE_OS_PRINT_DIALOGS:
		return true;
	break;
	
	case PLATFORM_FEATURE_TRANSIENT_SELECTION:
		return false;
	break;

	default:
		assert(false);
	break;
	}

	return false;
}
// TD-2013-07-01 [[ DynamicFonts ]]
bool MCScreenDC::loadfont(MCStringRef p_path, bool p_globally, void*& r_loaded_font_handle)
{
	bool t_success = true;
    DWORD t_private = NULL;
    
    if (!p_globally)
        t_private = FR_PRIVATE;
    
	if (t_success)
		t_success = (MCS_exists(p_path, true) == True);
	
    MCAutoStringRefAsWString t_wide_path;
    if (t_success)
        t_success = t_wide_path . Lock(p_path);
    
	if (t_success)
		t_success = (AddFontResourceExW(*t_wide_path, t_private, 0) != 0);
    
	if (t_success && p_globally)
		PostMessage(HWND_BROADCAST, WM_FONTCHANGE, 0, 0);
    
	if (t_success && !p_globally)
		t_success = MCGFontAddPlatformFileResource(p_path);

	return t_success;
}


bool MCScreenDC::unloadfont(MCStringRef p_path, bool p_globally, void *r_loaded_font_handle)
{
    bool t_success = true;
    DWORD t_private = NULL;
    
    if (!p_globally)
        t_private = FR_PRIVATE;
    
    MCAutoStringRefAsWString t_wide_path;
    if (t_success)
        t_success = t_wide_path . Lock(p_path);
    
    if (t_success)
		t_success = (RemoveFontResourceExW(*t_wide_path, t_private, 0) != 0);
    
	if (t_success && p_globally)
		PostMessage(HWND_BROADCAST, WM_FONTCHANGE, 0, 0);
    
	if (t_success && !p_globally)
		t_success = MCGFontRemovePlatformFileResource(p_path);

	return t_success;
}

///////////////////////////////////////////////////////////////////////////////

LPWSTR MCScreenDC::convertutf8towide(const char *p_utf8_string)
{
	int t_new_length;
	t_new_length = UTF8ToUnicode(p_utf8_string, strlen(p_utf8_string), NULL, 0);

	LPWSTR t_result;
	t_result = new (nothrow) WCHAR[t_new_length + 2];

	t_new_length = UTF8ToUnicode(p_utf8_string, strlen(p_utf8_string), (uint2*)t_result, t_new_length);
	t_result[t_new_length / 2] = 0;

	return t_result;
}

LPCSTR MCScreenDC::convertutf8toansi(const char *p_utf8_string)
{
	LPWSTR t_wide;
	t_wide = convertutf8towide(p_utf8_string);

	int t_length;
	t_length = WideCharToMultiByte(CP_ACP, 0, t_wide, -1, NULL, 0, NULL, NULL);

	LPSTR t_result;
	t_result = new (nothrow) CHAR[t_length];
	WideCharToMultiByte(CP_ACP, 0, t_wide, -1, t_result, t_length, NULL, NULL);

	delete t_wide;

	return t_result;
}

///////////////////////////////////////////////////////////////////////////////

MCPrinter *MCScreenDC::createprinter(void)
{
	return new MCWindowsPrinter;
}

bool MCScreenDC::listprinters(MCStringRef& r_printers)
{
	MCAutoListRef t_list;
	if (!MCListCreateMutable('\n', &t_list))
		return false;

	DWORD t_flags;
	DWORD t_level;
	t_flags = PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS;
	t_level = 4;

	DWORD t_printer_count;
	DWORD t_bytes_needed;
	t_printer_count = 0;
	t_bytes_needed = 0;
	if (EnumPrintersW(t_flags, NULL, t_level, NULL, 0, &t_bytes_needed, &t_printer_count) != 0 || GetLastError() == ERROR_INSUFFICIENT_BUFFER)
	{
		MCAutoMallocPointer<byte_t> t_printers;
		if (!MCMemoryNewArray(t_bytes_needed, &t_printers))
			return false;

		if (EnumPrintersW(t_flags, NULL, t_level, (LPBYTE)*t_printers, t_bytes_needed, &t_bytes_needed, &t_printer_count) != 0)
		{
			for(uint4 i = 0; i < t_printer_count; ++i)
			{
				MCAutoStringRef t_printer_name;
				if (!MCStringCreateWithWString(((PRINTER_INFO_4W *)*t_printers)[i] . pPrinterName, &t_printer_name))
					return false;
				if (!MCListAppend(*t_list, *t_printer_name))
					return false;
			}
		}
	}

	return MCListCopyAsString(*t_list, r_printers);
}

///////////////////////////////////////////////////////////////////////////////

MCStack *MCScreenDC::platform_getstackatpoint(int32_t x, int32_t y)
{
	MCPoint t_loc;
	t_loc = MCPointMake(x, y);

	// IM-2014-01-28: [[ HiDPI ]] Convert logical to screen coordinates
	t_loc = logicaltoscreenpoint(t_loc);

	POINT t_location;
	t_location = MCPointToWin32POINT(t_loc);
	
	HWND t_window;
	t_window = WindowFromPoint(t_location);

	if (t_window == nil)
		return nil;
		
	return MCdispatcher->findstackwindowid((uint32_t)t_window);
}

///////////////////////////////////////////////////////////////////////////////

void MCScreenDC::updatemetrics(void)
{
	/* Get the DC representing the whole 'screen' so we can get default dpi
	 * metrics from it. */
	HDC t_dc;
	t_dc = GetDC(NULL);
	if (t_dc != NULL)
	{
		m_metrics_x_dpi = GetDeviceCaps(t_dc, LOGPIXELSX);
		m_metrics_y_dpi = GetDeviceCaps(t_dc, LOGPIXELSY);
		ReleaseDC(NULL, t_dc);
	}
	else
	{
		m_metrics_x_dpi = 96;
		m_metrics_y_dpi = 96;
	}

	/* Fetch the 'non-client-metrics' which contains the names of fonts to use
	 * which match the current system settings. */
	m_metrics_non_client.cbSize = sizeof(m_metrics_non_client);
	if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(m_metrics_non_client), &m_metrics_non_client, 0))
	{
		memset(&m_metrics_non_client, 0, sizeof(m_metrics_non_client));
	}
}

///////////////////////////////////////////////////////////////////////////////

void *MCScreenDC::GetNativeWindowHandle(Window p_win)
{
	return p_win != nil ? p_win->handle.window : nil;
}

///////////////////////////////////////////////////////////////////////////////

#define NORMAL_DENSITY (96.0)

// IM-2014-01-28: [[ HiDPI ]] Return the DPI scale factor of the main screen.
//   This gives us the pixelscale for system-DPI-aware applications.
MCGFloat MCWin32GetLogicalToScreenScale(void)
{
	// TODO - determine the correct value on Win8.1 - this may depend on the display in question

	// IM-2014-08-08: [[ Bug 12372 ]] If pixel scaling is disabled, then
	// we don't need to scale from logical -> screen.
	if (!MCResGetUsePixelScaling())
		return 1.0;

	uint32_t t_x, t_y;
	t_x = ((MCScreenDC *)MCscreen)->getscreenxdpi();
	t_y = ((MCScreenDC *)MCscreen)->getscreenydpi();

	return (MCGFloat) MCMax(t_x, t_y) / NORMAL_DENSITY;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-28: [[ HiDPI ]] Return the DPI scale factor of the given monitor.
//   For system-DPI-aware applications this will be the global system DPI value.
//   For Per-Monitor-DPI-aware applications, this will be the effective DPI scale of the given monitor
bool MCWin32GetMonitorPixelScale(HMONITOR p_monitor, MCGFloat &r_pixel_scale)
{
	UINT t_xdpi, t_ydpi;
	HRESULT t_result;
	
	// try to get per-monitor DPI setting
	if (!MCWin32GetDpiForMonitor(t_result, p_monitor, kMCWin32MDTDefault, &t_xdpi, &t_ydpi) ||
		t_result != S_OK)
	{
		t_xdpi = ((MCScreenDC *)MCscreen)->getscreenxdpi();
		t_ydpi = ((MCScreenDC *)MCscreen)->getscreenydpi();
	}

	r_pixel_scale = (MCGFloat)MCMax(t_xdpi, t_ydpi) / NORMAL_DENSITY;

	return true;
}

///////////////////////////////////////////////////////////////////////////////

// IM-2014-08-08: [[ Bug 12372 ]] Set up dpi-awareness if pixel scaling is enabled
void MCResPlatformInitPixelScaling()
{
	if (MCModeCanEnablePixelScaling() && MCModeGetPixelScalingEnabled())
	{
		BOOL t_result;
		/* UNCHECKED */ MCWin32SetProcessDPIAware(t_result);
	}
}

// IM-2014-01-27: [[ HiDPI ]] Return whether the application is DPI-aware
bool MCResPlatformSupportsPixelScaling(void)
{
	BOOL t_aware;
	if (!MCWin32IsProcessDPIAware(t_aware) || !t_aware)
		return false;

	// IM-2014-08-08: [[ Bug 12372 ]] Support for pixel scaling depends on
	// whether or not it is enabled for the current environment.
	return MCModeGetPixelScalingEnabled();
}

// IM-2014-01-27: [[ HiDPI ]] On Windows, DPI-awareness can only be set at app startup or in the app manifest
bool MCResPlatformCanChangePixelScaling(void)
{
	return false;
}

// IM-2014-01-30: [[ HiDPI ]] Pixel scale cannot be set on Windows
bool MCResPlatformCanSetPixelScale(void)
{
	return false;
}

// IM-2014-01-30: [[ HiDPI ]] Pixel scale is 1.0 on Windows
MCGFloat MCResPlatformGetDefaultPixelScale(void)
{
	return 1.0;
}

// IM-2014-03-14: [[ HiDPI ]] UI scale is 1.0 on Windows
MCGFloat MCResPlatformGetUIDeviceScale(void)
{
	return 1.0;
}

// IM-2014-01-30: [[ HiDPI ]] No-op as this cannot be modified at runtime on Windows
void MCResPlatformHandleScaleChange(void)
{
}

///////////////////////////////////////////////////////////////////////////////

extern MCGFloat MCWin32GetLogicalToScreenScale(void);

MCPoint MCScreenDC::logicaltoscreenpoint(const MCPoint &p_point)
{
	MCGFloat t_scale;
	t_scale = MCWin32GetLogicalToScreenScale();
	return MCPointTransform(p_point, MCGAffineTransformMakeScale(t_scale, t_scale));
}

MCPoint MCScreenDC::screentologicalpoint(const MCPoint &p_point)
{
	MCGFloat t_scale;
	t_scale = 1 / MCWin32GetLogicalToScreenScale();
	return MCPointTransform(p_point, MCGAffineTransformMakeScale(t_scale, t_scale));
}

MCRectangle MCScreenDC::logicaltoscreenrect(const MCRectangle &p_rect)
{
	// IM-2014-04-21: [[ Bug 12236 ]] Switch to scaled floor function which
	// gives consistent width & height for different x, y values
	return MCRectangleGetScaledFloorRect(p_rect, MCWin32GetLogicalToScreenScale());
}

MCRectangle MCScreenDC::screentologicalrect(const MCRectangle &p_rect)
{
	// IM-2014-04-21: [[ Bug 12236 ]] Switch to scaled ceiling function which
	// gives consistent width & height for different x, y values
	return MCRectangleGetScaledCeilingRect(p_rect, 1 / MCWin32GetLogicalToScreenScale());
}

///////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: how far the cursor now shown reaches below its hot spot, so that
// a tooltip opens clear of it (tooltip-placement.h), as the system's own
// tooltips do. A cursor's image is a square (32 pixels at 100%, and up to 256
// with a larger pointer chosen in the accessibility settings) of which the
// arrow fills only the top left, so the rows that show anything are counted:
// in an alpha cursor those with a pixel that is not transparent, else those
// the AND mask leaves drawn or the XOR mask inverts. The image is in screen
// pixels, the result in logical ones.
int32_t MCScreenDC::getcursorextentbelowhotspot(void)
{
	CURSORINFO t_info;
	t_info . cbSize = sizeof(t_info);
	if (!GetCursorInfo(&t_info) || (t_info . flags & CURSOR_SHOWING) == 0 || t_info . hCursor == NULL)
		return 0;

	ICONINFO t_icon;
	if (!GetIconInfo(t_info . hCursor, &t_icon))
		return 0;

	int32_t t_extent;
	t_extent = 0;

	BITMAP t_mask;
	if (t_icon . hbmMask != NULL && GetObjectW(t_icon . hbmMask, sizeof(t_mask), &t_mask) != 0 &&
		t_mask . bmWidth > 0 && t_mask . bmHeight > 0 && t_mask . bmWidth <= 1024 && t_mask . bmHeight <= 2048)
	{
		bool t_monochrome;
		t_monochrome = t_icon . hbmColor == NULL;
		int32_t t_width, t_height, t_mask_rows;
		t_width = t_mask . bmWidth;
		t_mask_rows = t_mask . bmHeight;
		t_height = t_monochrome ? t_mask_rows / 2 : t_mask_rows;

		HDC t_dc;
		t_dc = GetDC(NULL);

		bool *t_rows;
		t_rows = nil;
		uint8_t *t_mask_bits;
		t_mask_bits = nil;
		uint32_t *t_colour_bits;
		t_colour_bits = nil;
		int32_t t_stride;
		t_stride = ((t_width + 31) / 32) * 4;

		if (t_dc != NULL && t_height > 0 &&
			MCMemoryNewArray(t_height, t_rows) &&
			MCMemoryNewArray(t_stride * t_mask_rows, t_mask_bits))
		{
			struct
			{
				BITMAPINFOHEADER header;
				RGBQUAD colours[2];
			} t_mask_info;
			memset(&t_mask_info, 0, sizeof(t_mask_info));
			t_mask_info . header . biSize = sizeof(BITMAPINFOHEADER);
			t_mask_info . header . biWidth = t_width;
			t_mask_info . header . biHeight = -t_mask_rows; // top row first
			t_mask_info . header . biPlanes = 1;
			t_mask_info . header . biBitCount = 1;
			t_mask_info . header . biCompression = BI_RGB;

			bool t_have_mask;
			t_have_mask = GetDIBits(t_dc, t_icon . hbmMask, 0, t_mask_rows, t_mask_bits, (BITMAPINFO *)&t_mask_info, DIB_RGB_COLORS) == t_mask_rows;

			// An alpha cursor's own alpha says best what shows; its AND mask
			// may leave the whole square drawn.
			bool t_have_alpha;
			t_have_alpha = false;
			if (!t_monochrome && MCMemoryNewArray(t_width * t_height, t_colour_bits))
			{
				BITMAPINFO t_colour_info;
				memset(&t_colour_info, 0, sizeof(t_colour_info));
				t_colour_info . bmiHeader . biSize = sizeof(BITMAPINFOHEADER);
				t_colour_info . bmiHeader . biWidth = t_width;
				t_colour_info . bmiHeader . biHeight = -t_height;
				t_colour_info . bmiHeader . biPlanes = 1;
				t_colour_info . bmiHeader . biBitCount = 32;
				t_colour_info . bmiHeader . biCompression = BI_RGB;
				if (GetDIBits(t_dc, t_icon . hbmColor, 0, t_height, t_colour_bits, &t_colour_info, DIB_RGB_COLORS) == t_height)
					for (int32_t i = 0; i < t_width * t_height && !t_have_alpha; i++)
						t_have_alpha = (t_colour_bits[i] >> 24) != 0;
			}

			if (t_have_alpha || t_have_mask)
			{
				for (int32_t y = 0; y < t_height; y++)
				{
					bool t_visible;
					t_visible = false;
					for (int32_t x = 0; x < t_width && !t_visible; x++)
					{
						if (t_have_alpha)
							t_visible = (t_colour_bits[y * t_width + x] >> 24) != 0;
						else
						{
							bool t_and, t_xor;
							t_and = (t_mask_bits[y * t_stride + x / 8] & (0x80 >> (x % 8))) != 0;
							t_xor = t_monochrome && (t_mask_bits[(y + t_height) * t_stride + x / 8] & (0x80 >> (x % 8))) != 0;
							t_visible = !t_and || t_xor;
						}
					}
					t_rows[y] = t_visible;
				}

				int32_t t_screen_extent;
				t_screen_extent = MCTooltipCursorExtentFromRows(t_rows, t_height, (int32_t)t_icon . yHotspot);
				if (t_screen_extent > 0)
				{
					MCRectangle t_rect;
					MCU_set_rect(t_rect, 0, 0, 1, t_screen_extent);
					t_extent = screentologicalrect(t_rect) . height;
				}
			}
		}

		MCMemoryDeleteArray(t_colour_bits);
		MCMemoryDeleteArray(t_mask_bits);
		MCMemoryDeleteArray(t_rows);
		if (t_dc != NULL)
			ReleaseDC(NULL, t_dc);
	}

	if (t_icon . hbmMask != NULL)
		DeleteObject(t_icon . hbmMask);
	if (t_icon . hbmColor != NULL)
		DeleteObject(t_icon . hbmColor);

	return t_extent;
}

///////////////////////////////////////////////////////////////////////////////

//-- tperry 11th October 2025
// Windows implementation of getsystemappearance - detect dark mode from registry
void MCScreenDC::getsystemappearance(MCSystemAppearance &r_appearance)
{
	// OXT-Beyond: light while a page is printed (forcelightappearance,
	// w32dcs.cpp)
	extern bool MCWin32LightAppearanceIsForced(void);
	if (MCWin32LightAppearanceIsForced())
	{
		r_appearance = kMCSystemAppearanceLight;
		return;
	}

	// Check Windows registry for dark mode setting. Only AppsUseLightTheme is
	// read: it is the "app mode" setting that applications follow;
	// SystemUsesLightTheme is the one for the taskbar and the Start menu.
	bool t_is_dark = false;
	HKEY hKey;
	
	if (RegOpenKeyExW(HKEY_CURRENT_USER, 
		L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
		0, KEY_READ, &hKey) == ERROR_SUCCESS)
	{
		DWORD value = 1; // Default to light mode
		DWORD size = sizeof(DWORD);
		
		// Check AppsUseLightTheme (0 = dark, 1 = light)
		if (RegQueryValueExW(hKey, L"AppsUseLightTheme", NULL, NULL, (LPBYTE)&value, &size) == ERROR_SUCCESS)
		{
			t_is_dark = (value == 0);
		}
		
		RegCloseKey(hKey);
	}
	
	// OXT-Beyond: the colours the engine keeps for the appearance follow
	// what is read here, so that they cannot be for the other one while
	// something is drawn (MCWin32FollowSystemAppearance, w32dcs.cpp)
	extern void MCWin32FollowSystemAppearance(bool p_is_dark);
	MCWin32FollowSystemAppearance(t_is_dark);
	
	r_appearance = t_is_dark ? kMCSystemAppearanceDark : kMCSystemAppearanceLight;
}

///////////////////////////////////////////////////////////////////////////////
