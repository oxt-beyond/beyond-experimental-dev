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

#ifndef __OXT_PRINTER__
#define __OXT_PRINTER__

#include "parsedef.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////

enum OXTPrinterDialogResult
{
	PRINTER_DIALOG_RESULT_OKAY,
	PRINTER_DIALOG_RESULT_CANCEL,
	PRINTER_DIALOG_RESULT_ERROR
};

struct OXTPrinterRectangle
{
	float64_t left;
	float64_t top;
	float64_t right;
	float64_t bottom;
};

/// Whether there is nothing in a rectangle.
inline bool OXTPrinterRectangleIsEmpty(const OXTPrinterRectangle& p_rect)
{
	return !(p_rect . right > p_rect . left && p_rect . bottom > p_rect . top);
}

enum OXTPrinterResult
{
	PRINTER_RESULT_SUCCESS, ///< The operation succeeded
	PRINTER_RESULT_FAILURE, ///< The operation failured due to an avoidable problem (programmer error)
	PRINTER_RESULT_CANCEL, 	///< A cancellation request occurred during the requested (or since the last) operation
	PRINTER_RESULT_ERROR 	///< A printer error occurred during the requested (or since the last) operation
};

enum OXTPrinterLinkType
{
	kOXTPrinterLinkUnspecified = 0,
	kOXTPrinterLinkAnchor = 1,
	kOXTPrinterLinkURI = 2,
};

class OXTPrinterDevice
{
public:
	virtual ~OXTPrinterDevice(void) {};

	// Return a descriptive string of the last printer error that occurred. This
	// call should return NULL if ERROR has not been returned by any method of
	// the object.
	//
	// The pointer returned remains the property of the object, and only needs
	// to be valid up until the next time a method on the object is called.
	//
	virtual const char *Error(void) const = 0;

	// Cancel the current document.
	//
	// If an error has occurred with printing, ERROR should be returned, else
	// CANCEL should be returned.
	//
	virtual OXTPrinterResult Cancel(void) = 0;

	// Show the current page, sending it to the printer.
	//
	// If this call succeeds, SUCCESS should be returned.
	// If the job has been cancelled, CANCEL should be returned.
	// If a printer error has occurred, ERROR should be returned.
	//
	virtual OXTPrinterResult Show(void) = 0;

	// Return a graphics context using p_src_rect as the source co-ordinate
	// system.
	// The p_dst_rect uses points, and the source co-ordinate is mapped into
	// it.
	//
	// If the call succeeds, SUCCESS should be returned and r_context will be
	// a valid graphics context.
	// If the job has been cancelld, CANCEL should be returned.
	// If a printer error has occurred, ERROR should be returned.
	//
	virtual OXTPrinterResult Begin(const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, OXTContext*& r_context) = 0;

	// Finish using the given graphics context for rendering to the printer.
	// After this call, the graphics context ceases to be valid.
	//
	// If the call succeeds, SUCCESS should be returned.
	// If the job has been cancelled, CANCEL should be returned.
	// If a printer error has occurred, ERROR should be returned.
	//
	virtual OXTPrinterResult End(OXTContext *p_context) = 0;

	// The texts that the three methods below take are UTF-8.

	// Make a an anchor with the given name on the page. The location coords
	// are in points. If the device does not support anchors, this should be
	// a no-op.
	//
	// If the call succeeds, SUCCESS should be returned.
	// If the job has been cancelled, CANCEL should be returned.
	// If a printer error has occurred, ERROR should be returned.
	//
	virtual OXTPrinterResult Anchor(const char *name, double x, double y) = 0;

	// Make a link to the given named anchor or URI. The location coords are
	// in points. If the device does not support anchors, this should be
	// a no-op.
	//
	// If the call succeeds, SUCCESS should be returned.
	// If the job has been cancelled, CANCEL should be returned.
	// If a printer error has occurred, ERROR should be returned.
	virtual OXTPrinterResult Link(const char *destination, const OXTPrinterRectangle& area, OXTPrinterLinkType type) = 0;

	// Make a bookmark with the given title, nested at the given depth.
	// The location coords are in points.  If the device does not support
	// bookmarks, this should be a no-op.
	//
	// If the call succeeds, SUCCESS should be returned.
	// If the job has been cancelled, CANCEL should be returned.
	// If a printer error has occurred, ERROR should be returned.
	//
	virtual OXTPrinterResult Bookmark(const char *title, double x, double y, int depth, bool closed) = 0;
};

////////////////////////////////////////////////////////////////////////////////

enum OXTPrinterOrientation
{
	PRINTER_ORIENTATION_PORTRAIT,
	PRINTER_ORIENTATION_REVERSE_PORTRAIT,
	PRINTER_ORIENTATION_LANDSCAPE,
	PRINTER_ORIENTATION_REVERSE_LANDSCAPE
};

enum OXTPrinterDuplexMode
{
	PRINTER_DUPLEX_MODE_SIMPLEX,
	PRINTER_DUPLEX_MODE_SHORT_EDGE,
	PRINTER_DUPLEX_MODE_LONG_EDGE
};

enum OXTPrinterOutputType
{
	PRINTER_OUTPUT_PREVIEW,
	PRINTER_OUTPUT_DEVICE,
	PRINTER_OUTPUT_FILE,
	PRINTER_OUTPUT_WORKFLOW,
	PRINTER_OUTPUT_SYSTEM
};

typedef uint4 OXTPrinterFeatureSet;
enum
{
	PRINTER_FEATURE_COLLATE_BIT = 0,
	PRINTER_FEATURE_COLLATE = 1 << PRINTER_FEATURE_COLLATE_BIT,
	PRINTER_FEATURE_COPIES_BIT = 1,
	PRINTER_FEATURE_COPIES = 1 << PRINTER_FEATURE_COPIES_BIT,
	PRINTER_FEATURE_COLOR_BIT = 2,
	PRINTER_FEATURE_COLOR = 1 << PRINTER_FEATURE_COLOR_BIT,
	PRINTER_FEATURE_DUPLEX_BIT = 3,
	PRINTER_FEATURE_DUPLEX = 1 << PRINTER_FEATURE_DUPLEX_BIT
};

typedef int4 OXTPrinterPageRangeCount;
enum
{
	PRINTER_PAGE_RANGE_SELECTION = -2,
	PRINTER_PAGE_RANGE_CURRENT = -1,
	PRINTER_PAGE_RANGE_ALL = 0
};

#define PRINTER_DEFAULT_PAGE_WIDTH 612
#define	PRINTER_DEFAULT_PAGE_HEIGHT 792
#define PRINTER_DEFAULT_PAGE_ORIENTATION PRINTER_ORIENTATION_PORTRAIT
#define PRINTER_DEFAULT_PAGE_SCALE 1.0f

#define PRINTER_DEFAULT_JOB_COPIES 1
#define PRINTER_DEFAULT_JOB_COLLATE false
#define PRINTER_DEFAULT_JOB_DUPLEX PRINTER_DUPLEX_MODE_SIMPLEX
#define PRINTER_DEFAULT_JOB_COLOR true

// The OXTPrinter object is the interface to the printing subsystem.
//
// It manages all the current print properties, print layout and selection
// of the appropriate printing backend, provided by the screen class.
//
class OXTPrinter
{
public:
	OXTPrinter(void);
	virtual ~OXTPrinter(void);

	void Initialize(void);
	void Finalize(void);

	// Printing loop methods
	void Open(bool p_cancelled = false);
	void Close(void);
	void Cancel(void);
	void Reset(void);
	void Break(void);
	
	void LayoutStack(OXTStack *p_stack, bool p_marked, const OXTRectangle* p_src_rect);
	void LayoutCardSequence(OXTStack *p_stack, uint32_t p_number_cards, const OXTRectangle *p_src_rect);
	void LayoutCard(OXTCard *p_card, const OXTRectangle *p_rect);

	void MakeAnchor(OXTStringRef name, int2 x, int2 y);
	void MakeLink(OXTStringRef destination, const OXTRectangle& area, OXTPrinterLinkType type);
	void MakeBookmark(OXTStringRef title, int2 x, int2 y, uint32_t level, bool closed);

	void Render(OXTCard *p_card, const OXTRectangle& p_src, const OXTRectangle& p_dst);
	
	bool ChoosePrinter(bool p_window_modal, OXTStringRef &r_result);
	bool ChoosePaper(bool p_window_modal, OXTStringRef &r_result);

	// Device configuration properties
	//
	void SetDeviceName(OXTStringRef p_name);
	bool CopyDeviceName(OXTStringRef& r_name);

	void SetDeviceSettings(OXTDataRef p_settings);
	bool CopyDeviceSettings(OXTDataRef &r_settings);

	void SetDeviceOutput(OXTPrinterOutputType p_type, OXTStringRef p_location);
	OXTPrinterOutputType GetDeviceOutputType(void) const;
	const char *GetDeviceOutputLocation(void) const;
	
	void SetDeviceCommand(OXTStringRef p_command);
	const char *GetDeviceCommand(void) const;
	
	void SetDeviceFontTable(OXTStringRef p_font_table);
	const char *GetDeviceFontTable(void) const;
	
	void SetDeviceFeatures(OXTPrinterFeatureSet p_features);
	OXTPrinterFeatureSet GetDeviceFeatures(void);

	void SetDeviceRectangle(const OXTRectangle& p_rectangle);
	OXTRectangle GetDeviceRectangle(void);

	// Page configuration properties
	//
	void SetPageSize(int32_t p_width, int32_t p_height);
	int32_t GetPageWidth(void) const;
	int32_t GetPageHeight(void) const;
	
	void SetPageOrientation(OXTPrinterOrientation p_orientation);
	OXTPrinterOrientation GetPageOrientation(void) const;
	
	void SetPageMargins(int32_t p_left, int32_t p_top, int32_t p_right, int32_t p_bottom);
	int32_t GetPageLeftMargin(void) const;
	int32_t GetPageTopMargin(void) const;
	int32_t GetPageRightMargin(void) const;
	int32_t GetPageBottomMargin(void) const;

	void SetPageScale(float64_t p_scale);
	float64_t GetPageScale(void) const;

	OXTRectangle GetPageRectangle(void) const;

	// Job configuration properties
	//
	void SetJobCopies(uint32_t p_copies);
	uint32_t GetJobCopies(void) const;
	
	void SetJobCollate(bool p_collate);
	bool GetJobCollate(void) const;
	
	void SetJobName(OXTStringRef(p_name));
	// The title that was set for the job, or nil if none was.
	OXTStringRef GetJobName(void) const;
	
	void SetJobDuplex(OXTPrinterDuplexMode p_mode);
	OXTPrinterDuplexMode GetJobDuplex(void) const;
	
	void SetJobColor(bool p_color);
	bool GetJobColor(void) const;

	void SetJobRanges(OXTPrinterPageRangeCount p_count_type, const OXTInterval *p_ranges);
	OXTPrinterPageRangeCount GetJobRangeCount(void) const;
	const OXTInterval* GetJobRanges(void) const;

	int GetJobPageNumber(void) const;

	// Layout configuration properties
	void SetLayoutShowBorders(bool p_show_borders);
	bool GetLayoutShowBorders(void) const;
	
	void SetLayoutSpacing(int32_t p_row, int32_t p_column);
	int32_t GetLayoutRowSpacing(void) const;
	int32_t GetLayoutColumnSpacing(void) const;
	
	void SetLayoutRowsFirst(bool p_rows_first);
	bool GetLayoutRowsFirst(void) const;
	
	void SetLayoutScale(float64_t p_scale);
	float64_t GetLayoutScale(void) const;

protected:
	// Initialize the platform-specific part of the object.
	//
	// This call should clear the state of the system printer and
	// update the printer properties to reflect those of the user's
	// default printer.
	//
	virtual void DoInitialize(void) = 0;

	// Finalize the platform-specific part of the object.
	//
	virtual void DoFinalize(void) = 0;

	// Reset the printer properties to the defaults for the printer named
	// <p_name>.
	// If <p_name> is NULL, reset the printer properties to the defaults
	// for the default system printer.
	// If the printer is unknown or there is no default printer return false
	//
	virtual bool DoReset(OXTStringRef p_name) = 0;

	// Reset the printer properties to those held in the p_settings
	// string.
	// If the printer is unknown, return false.
	//
	virtual bool DoResetSettings(OXTDataRef p_settings) = 0;

	// Return the name of the currently selected printer - this should
	// be stored from a previous call to DoReset/DoResetSettings.
	//
	virtual bool DoFetchName(OXTStringRef& r_name) = 0;

	// Return the printer settings string - this should be computed on
	// demand.
	//
	virtual void DoFetchSettings(void*& r_buffer, uint4& r_length) = 0;

	// Ensure that the device rectangle and features properties are correct.
	//
	virtual void DoResync(void) = 0;

	// Setup and display a printer setup dialogue. If cancel was not 
	// chosen and no error was returned, the printer state should
	// be updated to reflect the user's choice.
	//
	virtual OXTPrinterDialogResult DoPrinterSetup(bool p_window_modal, Window p_owner) = 0;

	// Setup and display a page setup dialogue. If cancel was not 
	// chosen and no error was returned, the printer state should
	// be updated to reflect the user's choice.
	//
	virtual OXTPrinterDialogResult DoPageSetup(bool p_window_modal, Window p_owner) = 0;

	// Start a print job with the given name. The returned device structure will
	// be used for the actual rendering.
	//
	// The return value should reflect the starting state of the device object
	// note that a valid device object must be returned regardless of whether
	// a printer error, or cancellation occurred.
	//
	virtual OXTPrinterResult DoBeginPrint(OXTStringRef p_document, OXTPrinterDevice*& r_device) = 0;

	// End the current print job. This call will be made regardless of the error
	// or cancellation state of the device object.
	//
	// The return value should reflect the ending state of the device object
	// if it had not previously returned a CANCEL or ERROR state.
	//
	virtual OXTPrinterResult DoEndPrint(OXTPrinterDevice* p_device) = 0;

	// This is true if any of the properties affecting the system
	// device have changed. It is used to recaclulate printRect
	// as needed.
	bool m_resync;
private:
	enum
	{
		STATUS_READY,
		STATUS_CANCELLED,
		STATUS_ERROR
	};

	void SetStatus(uint32_t p_status, OXTStringRef p_error = NULL);
	void SetStatusFromResult(OXTPrinterResult p_result);
	void SetResult(void);

	// A job is running, and nothing has gone wrong in it: it has a device as long as that is so.
	// The second says that the page it is at is also one of those to print.
	bool IsPrinting(void) const { return m_loop_nesting > 0 && m_loop_status == STATUS_READY && m_device != NULL; }
	bool IsPageWanted(void) const;

	// Layout methods

	void DoPageBreak(void);
	void DoLayout(OXTCard *p_first_card, uint32_t p_number_of_cards, const OXTRectangle& p_src_rect, bool p_marked);
	void DoPrint(OXTCard *p_card, const OXTRectangle& p_src, const OXTRectangle& p_dst);
	void DoMakeAnchor(OXTStringRef name, int2 x, int2 y);
	void DoMakeLink(OXTStringRef destination, const OXTRectangle& area, OXTPrinterLinkType type);
	void DoMakeBookmark(OXTStringRef title, int2 x, int2 y, uint32_t level, bool closed);
	
	void ResetLayout(void);
	bool CalculateLayout(const OXTRectangle& p_src, OXTRectangle& p_dst);
	void UpdateLayout(const OXTRectangle& p_rect);

	// Property instance variables
	
	OXTPrinterOutputType m_device_output_type;
	OXTAutoMallocPointer<char> m_device_output_location;
	OXTAutoMallocPointer<char> m_device_command;
	OXTAutoMallocPointer<char> m_device_font_table;
	OXTRectangle m_device_rectangle;
	OXTPrinterFeatureSet m_device_features;
	
	int32_t m_page_width;
	int32_t m_page_height;
	OXTPrinterOrientation m_page_orientation;
	int32_t m_page_left_margin;
	int32_t m_page_top_margin;
	int32_t m_page_right_margin;
	int32_t m_page_bottom_margin;
	float64_t m_page_scale;
	
	uint32_t m_job_copies;
	bool m_job_collate;
	OXTAutoStringRef m_job_name;
	OXTPrinterDuplexMode m_job_duplex;
	bool m_job_color;
	OXTPrinterPageRangeCount m_job_range_count;
	OXTAutoPointer<OXTInterval[]> m_job_ranges;
	
	bool m_layout_show_borders;
	int32_t m_layout_row_spacing;
	int32_t m_layout_column_spacing;
	float64_t m_layout_scale;
	bool m_layout_rows_first;
	
	// Printing loop instance variables
	
	uint32_t m_loop_nesting;
	int32_t m_loop_layout_x;
	int32_t m_loop_layout_y;
	int32_t m_loop_layout_delta;
	OXTAutoMallocPointer<char> m_loop_error;
	uint32_t m_loop_status;
	int32_t m_loop_page;
	
	// Printer device instance variables
	
	OXTPrinterDevice *m_device;
};

inline OXTPrinterOutputType OXTPrinter::GetDeviceOutputType(void) const
{
	return m_device_output_type;
}

inline const char *OXTPrinter::GetDeviceOutputLocation(void) const
{
	return *m_device_output_location;
}
	
inline const char *OXTPrinter::GetDeviceCommand(void) const
{
	return *m_device_command;
}
	
inline const char *OXTPrinter::GetDeviceFontTable(void) const
{
	return *m_device_font_table;
}

inline int32_t OXTPrinter::GetPageWidth(void) const
{
	return m_page_width;
}

inline int32_t OXTPrinter::GetPageHeight(void) const
{
	return m_page_height;
}
	
inline OXTPrinterOrientation OXTPrinter::GetPageOrientation(void) const
{
	return m_page_orientation;
}

inline int32_t OXTPrinter::GetPageLeftMargin(void) const
{
	return m_page_left_margin;
}

inline int32_t OXTPrinter::GetPageTopMargin(void) const
{
	return m_page_top_margin;
}

inline int32_t OXTPrinter::GetPageRightMargin(void) const
{
	return m_page_right_margin;
}

inline int32_t OXTPrinter::GetPageBottomMargin(void) const
{
	return m_page_bottom_margin;
}

inline float64_t OXTPrinter::GetPageScale(void) const
{
	return m_page_scale;
}
	
inline uint32_t OXTPrinter::GetJobCopies(void) const
{
	return m_job_copies;
}
	
inline bool OXTPrinter::GetJobCollate(void) const
{
	return m_job_collate;
}

inline OXTStringRef OXTPrinter::GetJobName(void) const
{
	return *m_job_name;
}
	
inline OXTPrinterDuplexMode OXTPrinter::GetJobDuplex(void) const
{
	return m_job_duplex;
}

inline bool OXTPrinter::GetJobColor(void) const
{
	return m_job_color;
}

inline OXTPrinterPageRangeCount OXTPrinter::GetJobRangeCount(void) const
{
	return m_job_range_count;
}

inline const OXTInterval* OXTPrinter::GetJobRanges(void) const
{
	return *m_job_ranges;
}

inline int OXTPrinter::GetJobPageNumber(void) const
{
	return m_loop_nesting > 0 ? m_loop_page : -1;
}

inline bool OXTPrinter::GetLayoutShowBorders(void) const
{
	return m_layout_show_borders;
}

inline int32_t OXTPrinter::GetLayoutRowSpacing(void) const
{
	return m_layout_row_spacing;
}

inline int32_t OXTPrinter::GetLayoutColumnSpacing(void) const
{
	return m_layout_column_spacing;
}

inline bool OXTPrinter::GetLayoutRowsFirst(void) const
{
	return m_layout_rows_first;
}

inline float64_t OXTPrinter::GetLayoutScale(void) const
{
	return m_layout_scale;
}

////////////////////////////////////////////////////////////////////////////////

// The printer that scripts print with and ask about (exec-printing.cpp): the
// system's, or that of 'open printing to pdf' while such a job is open.
OXTPrinter *OXTPrintingGetPrinter(void);

////////////////////////////////////////////////////////////////////////////////

class OXTCustomPrintingDevice;

class OXTCustomPrinter: public OXTPrinter
{
public:
	OXTCustomPrinter(OXTStringRef p_name, OXTCustomPrintingDevice *p_device);
	~OXTCustomPrinter(void);
    
	void SetDeviceOptions(OXTArrayRef p_options);
    
    // We promote these to public in the custom printer so that we can aggregate
    // a normal printer around a custom printer (i.e. on Linux).
	OXTPrinterResult DoBeginPrint(OXTStringRef p_document, OXTPrinterDevice*& r_device);
	OXTPrinterResult DoEndPrint(OXTPrinterDevice* p_device);
    
protected:
	void DoInitialize(void);
	void DoFinalize(void);
    
	bool DoReset(OXTStringRef p_name);
	bool DoResetSettings(OXTDataRef p_settings);
    
	bool DoFetchName(OXTStringRef& r_name);
	void DoFetchSettings(void*& r_bufer, uint4& r_length);
    
	void DoResync(void);
    
	OXTPrinterDialogResult DoPrinterSetup(bool p_window_modal, Window p_owner);
	OXTPrinterDialogResult DoPageSetup(bool p_window_modal, Window p_owner);

private:
	OXTAutoStringRef m_device_name;
	OXTCustomPrintingDevice *m_device;
	OXTAutoArrayRef m_device_options;
};

bool MCCustomPrinterCreate(OXTStringRef p_destination, OXTStringRef p_filename, OXTArrayRef p_options, OXTCustomPrinter*& r_printer);

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the name of a printer in the data that the printerSettings are, on
//   Windows and on macOS. 'NMEA' has it as native text, as every engine reads
//   it. When it has characters that native text has not, it is there with all of
//   them too, as UTF-8 in 'NMEU', which an older engine leaves out.
bool OXTPrinterSettingsSetName(OXTDictionary& x_settings, OXTStringRef p_name);
bool OXTPrinterSettingsCopyName(OXTDictionary& p_settings, OXTStringRef& r_name);

////////////////////////////////////////////////////////////////////////////////

#endif
