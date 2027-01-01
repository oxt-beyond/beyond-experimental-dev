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
   Seth Morrow (2026), Emily-Elizabeth Howard (2026) and Tom Perry (2026);
   its Git history and CHANGELOG.md say what changed. */

#ifndef __OXT_PLATFORM__
#define __OXT_PLATFORM__

#ifndef __OXT_GLOBDEFS__
#include "globdefs.h"
#endif

#ifndef __OXT_GRAPHICS__
#include "graphics.h"
#endif

////////////////////////////////////////////////////////////////////////////////

// COCOA-TODO: Remove external declaration.
struct OXTImageBitmap;
struct OXTColorSpaceInfo;
enum OXTSnapshotOutcome : uint32_t;

template<typename T> struct array_t
{
    T *ptr;
    uindex_t count;
};

template <typename T>
inline void OXTPlatformArrayClear(array_t<T> &p_array)
{
	OXTMemoryDeleteArray(p_array.ptr);
	p_array.count = 0;
	p_array.ptr = nil;
}

template <typename T>
inline bool OXTPlatformArrayCopy(const array_t<T> &p_src, array_t<T> &p_dst)
{
	if (!OXTMemoryAllocateCopy(p_src.ptr, p_src.count * sizeof(T), p_dst.ptr))
		return false;

	p_dst.count = p_src.count;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

enum OXTPlatformCallbackType
{
	kOXTPlatformCallbackApplicationStartup,
	kOXTPlatformCallbackApplicationShutdown,
	kOXTPlatformCallbackApplicationShutdownRequest,
	kOXTPlatformCallbackApplicationSuspend,
	kOXTPlatformCallbackApplicationResume,
	kOXTPlatformCallbackApplicationRun,
};

struct OXTPlatformCallback
{
	OXTPlatformCallbackType type;
	union
	{
		union
		{
			struct
			{
				// Incoming fields
				uindex_t argc;
				char **argv;
				char **envp;
				
				// Outgoing fields
				int error_code;
				char *error_message;
			} startup;
			
			struct
			{
				// Incoming fields
				
				// Outgoing fields
				int exit_code;
			} shutdown;
			
			struct
			{
				// Incoming fields
				
				// Outgoing fields
				bool terminate;
			} shutdown_request;
			
		} application;
	};
};

void OXTPlatformProcess(OXTPlatformCallback& event);

////////////////////////////////////////////////////////////////////////////////

enum OXTPlatformPropertyType
{
	kOXTPlatformPropertyTypeUnknown,
	
	kOXTPlatformPropertyTypeBool,
	kOXTPlatformPropertyTypeUInt16,
	kOXTPlatformPropertyTypeInt32,
	kOXTPlatformPropertyTypeUInt32,
	kOXTPlatformPropertyTypeInt64,
	kOXTPlatformPropertyTypeUInt64,
	kOXTPlatformPropertyTypeFloat,
	kOXTPlatformPropertyTypeDouble,
	kOXTPlatformPropertyTypeRectangle,
	kOXTPlatformPropertyTypeColor,
	
	kOXTPlatformPropertyTypeNativeCString,
	kOXTPlatformPropertyTypeOXTString,
	
	kOXTPlatformPropertyTypeWindowStyle,
	kOXTPlatformPropertyTypeWindowMask,
	
	kOXTPlatformPropertyTypeMenuRef,
	kOXTPlatformPropertyTypeAccelerator,
	kOXTPlatformPropertyTypeMenuItemHighlight,
	kOXTPlatformPropertyTypeMenuItemAction,
	kOXTPlatformPropertyTypeCursorImageSupport,
	
	kOXTPlatformPropertyTypePlayerMediaTypes,
	kOXTPlatformPropertyTypePlayerQTVRConstraints,
	
	kOXTPlatformPropertyTypeCursorRef,
    
    kOXTPlatformPropertyTypeUInt32Array,
	kOXTPlatformPropertyTypeUInt64Array,
	
	kOXTPlatformPropertyTypePointer,
    
    kOXTPlatformPropertyType_Last,
};

// The lower 21-bits hold a codepoint, the upper bits hold modifiers. Some
// codepoint values are specific to accelerators and represent non-printing
// keys.
typedef uint32_t OXTPlatformAccelerator;
enum
{
	kOXTPlatformAcceleratorNone,
	
	kOXTPlatformAcceleratorTabKey = 0x0009,
	kOXTPlatformAcceleratorBackspaceKey = 0x0008,
	kOXTPlatformAcceleratorReturnKey = 0x000d,
	kOXTPlatformAcceleratorEnterKey = 0x0003,
	kOXTPlatformAcceleratorBackTabKey = 0x0019,
	kOXTPlatformAcceleratorDeleteKey = 0x007f,
	
	kOXTPlatformAcceleratorUpArrowKey = 0xF700,
	kOXTPlatformAcceleratorDownArrowKey = 0xF701,
	kOXTPlatformAcceleratorLeftArrowKey = 0xF702,
	kOXTPlatformAcceleratorRightArrowKey = 0xF703,
	kOXTPlatformAcceleratorF1Key = 0xF704,
	kOXTPlatformAcceleratorF2Key = 0xF705,
	kOXTPlatformAcceleratorF3Key = 0xF706,
	kOXTPlatformAcceleratorF4Key = 0xF707,
	kOXTPlatformAcceleratorF5Key = 0xF708,
	kOXTPlatformAcceleratorF6Key = 0xF709,
	kOXTPlatformAcceleratorF7Key = 0xF70A,
	kOXTPlatformAcceleratorF8Key = 0xF70B,
	kOXTPlatformAcceleratorF9Key = 0xF70C,
	kOXTPlatformAcceleratorF10Key = 0xF70D,
	kOXTPlatformAcceleratorF11Key = 0xF70E,
	kOXTPlatformAcceleratorF12Key = 0xF70F,
	kOXTPlatformAcceleratorF13Key = 0xF710,
	kOXTPlatformAcceleratorF14Key = 0xF711,
	kOXTPlatformAcceleratorF15Key = 0xF712,
	kOXTPlatformAcceleratorF16Key = 0xF713,
	kOXTPlatformAcceleratorF17Key = 0xF714,
	kOXTPlatformAcceleratorF18Key = 0xF715,
	kOXTPlatformAcceleratorF19Key = 0xF716,
	kOXTPlatformAcceleratorF20Key = 0xF717,
	kOXTPlatformAcceleratorF21Key = 0xF718,
	kOXTPlatformAcceleratorF22Key = 0xF719,
	kOXTPlatformAcceleratorF23Key = 0xF71A,
	kOXTPlatformAcceleratorF24Key = 0xF71B,
	kOXTPlatformAcceleratorF25Key = 0xF71C,
	kOXTPlatformAcceleratorF26Key = 0xF71D,
	kOXTPlatformAcceleratorF27Key = 0xF71E,
	kOXTPlatformAcceleratorF28Key = 0xF71F,
	kOXTPlatformAcceleratorF29Key = 0xF720,
	kOXTPlatformAcceleratorF30Key = 0xF721,
	kOXTPlatformAcceleratorF31Key = 0xF722,
	kOXTPlatformAcceleratorF32Key = 0xF723,
	kOXTPlatformAcceleratorF33Key = 0xF724,
	kOXTPlatformAcceleratorF34Key = 0xF725,
	kOXTPlatformAcceleratorF35Key = 0xF726,
	kOXTPlatformAcceleratorInsertKey = 0xF727,
	//kOXTPlatformAcceleratorDeleteKey = 0xF728,
	kOXTPlatformAcceleratorHomeKey = 0xF729,
	kOXTPlatformAcceleratorBeginKey = 0xF72A,
	kOXTPlatformAcceleratorEndKey = 0xF72B,
	kOXTPlatformAcceleratorPageUpKey = 0xF72C,
	kOXTPlatformAcceleratorPageDownKey = 0xF72D,
	kOXTPlatformAcceleratorPrintScreenKey = 0xF72E,
	kOXTPlatformAcceleratorScrollLockKey = 0xF72F,
	kOXTPlatformAcceleratorPauseKey = 0xF730,
	kOXTPlatformAcceleratorSysReqKey = 0xF731,
	kOXTPlatformAcceleratorBreakKey = 0xF732,
	kOXTPlatformAcceleratorResetKey = 0xF733,
	kOXTPlatformAcceleratorStopKey = 0xF734,
	kOXTPlatformAcceleratorMenuKey = 0xF735,
	kOXTPlatformAcceleratorUserKey = 0xF736,
	kOXTPlatformAcceleratorSystemKey = 0xF737,
	kOXTPlatformAcceleratorPrintKey = 0xF738,
	kOXTPlatformAcceleratorClearLineKey = 0xF739,
	kOXTPlatformAcceleratorClearDisplayKey = 0xF73A,
	kOXTPlatformAcceleratorInsertLineKey = 0xF73B,
	kOXTPlatformAcceleratorDeleteLineKey = 0xF73C,
	kOXTPlatformAcceleratorInsertCharKey = 0xF73D,
	//kOXTPlatformAcceleratorDeleteCharKey = 0xF73E,
	kOXTPlatformAcceleratorPrevKey = 0xF73F,
	kOXTPlatformAcceleratorNextKey = 0xF740,
	kOXTPlatformAcceleratorSelectKey = 0xF741,
	kOXTPlatformAcceleratorExecuteKey = 0xF742,
	kOXTPlatformAcceleratorUndoKey = 0xF743,
	kOXTPlatformAcceleratorRedoKey = 0xF744,
	kOXTPlatformAcceleratorFindKey = 0xF745,
	kOXTPlatformAcceleratorHelpKey = 0xF746,
	kOXTPlatformAcceleratorModeSwitchKey = 0xF747,

	kOXTPlatformAcceleratorKeyMask = 0x1ffff,
	
	kOXTPlatformAcceleratorWithShift = 1 << 22,
	kOXTPlatformAcceleratorWithControl = 1 << 23,
	kOXTPlatformAcceleratorWithAlt = 1 << 24,
	kOXTPlatformAcceleratorWithOption = kOXTPlatformAcceleratorWithAlt,
	kOXTPlatformAcceleratorWithMeta = 1 << 25,
	kOXTPlatformAcceleratorWithCommand = kOXTPlatformAcceleratorWithMeta,
};

typedef uint32_t OXTPlatformModifiers;
enum
{
	kOXTPlatformModifierShift = 1 << 0,
	kOXTPlatformModifierControl = 1 << 1,
	kOXTPlatformModifierAlt = 1 << 2,
	kOXTPlatformModifierOption = kOXTPlatformModifierAlt,
	kOXTPlatformModifierMeta = 1 << 3,
	kOXTPlatformModifierCommand = kOXTPlatformModifierMeta,
	kOXTPlatformModifierCapsLock = 1 << 4,
};

enum OXTPlatformCursorImageSupport
{
	kOXTPlatformCursorImageSupportMonochrome,
	kOXTPlatformCursorImageSupportBilevel,
	kOXTPlatformCursorImageSupportColor,
	kOXTPlatformCursorImageSupportAlpha,
};

typedef uint32_t OXTPlatformEventMask;
enum
{
	kOXTPlatformEventMouseDown = 1 << 0,
	kOXTPlatformEventMouseUp = 1 << 1,
	kOXTPlatformEventKeyDown = 1 << 2,
	kOXTPlatformEventKeyUp = 1 << 3,
};

////////////////////////////////////////////////////////////////////////////////

typedef uint32_t OXTPlatformKeyCode;
enum
{
	kOXTPlatformKeyCodeUndefined		= 0x0000,
	
	kOXTPlatformKeyCodeSpace			= 0x0020,
	kOXTPlatformKeyCodeQuote			= 0x0027,
	kOXTPlatformKeyCodeComma			= 0x002C,
	kOXTPlatformKeyCodeMinus			= 0x002D,
	kOXTPlatformKeyCodePeriod		= 0x002E,
	kOXTPlatformKeyCodeSlash			= 0x002F,
	
	kOXTPlatformKeyCode0				= 0x0030,
	kOXTPlatformKeyCode1				= 0x0031,
	kOXTPlatformKeyCode2				= 0x0032,
	kOXTPlatformKeyCode3				= 0x0033,
	kOXTPlatformKeyCode4				= 0x0034,
	kOXTPlatformKeyCode5				= 0x0035,
	kOXTPlatformKeyCode6				= 0x0036,
	kOXTPlatformKeyCode7				= 0x0037,
	kOXTPlatformKeyCode8				= 0x0038,
	kOXTPlatformKeyCode9				= 0x0039,
	
	kOXTPlatformKeyCodeSemicolon		= 0x003B,
	kOXTPlatformKeyCodeEqual			= 0x003D,
	
	kOXTPlatformKeyCodeA				= 0x0041,
	kOXTPlatformKeyCodeB				= 0x0042,
	kOXTPlatformKeyCodeC				= 0x0043,
	kOXTPlatformKeyCodeD				= 0x0044,
	kOXTPlatformKeyCodeE				= 0x0045,
	kOXTPlatformKeyCodeF				= 0x0046,
	kOXTPlatformKeyCodeG				= 0x0047,
	kOXTPlatformKeyCodeH				= 0x0048,
	kOXTPlatformKeyCodeI				= 0x0049,
	kOXTPlatformKeyCodeJ				= 0x004A,
	kOXTPlatformKeyCodeK				= 0x004B,
	kOXTPlatformKeyCodeL				= 0x004C,
	kOXTPlatformKeyCodeM				= 0x004D,
	kOXTPlatformKeyCodeN				= 0x004E,
	kOXTPlatformKeyCodeO				= 0x004F,
	kOXTPlatformKeyCodeP				= 0x0050,
	kOXTPlatformKeyCodeQ				= 0x0051,
	kOXTPlatformKeyCodeR				= 0x0052,
	kOXTPlatformKeyCodeS				= 0x0053,
	kOXTPlatformKeyCodeT				= 0x0054,
	kOXTPlatformKeyCodeU				= 0x0055,
	kOXTPlatformKeyCodeV				= 0x0056,
	kOXTPlatformKeyCodeW				= 0x0057,
	kOXTPlatformKeyCodeX				= 0x0058,
	kOXTPlatformKeyCodeY				= 0x0059,
	kOXTPlatformKeyCodeZ				= 0x005A,
	
	kOXTPlatformKeyCodeLeftBracket	= 0x005B,
	kOXTPlatformKeyCodeBackslash		= 0x005C,
	kOXTPlatformKeyCodeRightBracket	= 0x005D,
	
	kOXTPlatformKeyCodeGrave			= 0x0060,
	
	kOXTPlatformKeyCodeISOSection	= 0x00A7,
	
	kOXTPlatformKeyCodeBackspace		= 0xff08,
	kOXTPlatformKeyCodeTab			= 0xff09,
	kOXTPlatformKeyCodeLinefeed		= 0xff0a,
	kOXTPlatformKeyCodeClear			= 0xff0b,
	
	kOXTPlatformKeyCodeReturn		= 0xff0d,
	
	kOXTPlatformKeyCodePause			= 0xff13,
	kOXTPlatformKeyCodeScrollLock	= 0xff14,
	kOXTPlatformKeyCodeSysReq		= 0xff15,
	kOXTPlatformKeyCodeEscape		= 0xff1b,
	
	kOXTPlatformKeyCodeHome			= 0xff50,
	kOXTPlatformKeyCodeLeft			= 0xff51,
	kOXTPlatformKeyCodeUp			= 0xff52,
	kOXTPlatformKeyCodeRight			= 0xff53,
	kOXTPlatformKeyCodeDown			= 0xff54,
	kOXTPlatformKeyCodePrevious		= 0xff55,
	kOXTPlatformKeyCodeNext			= 0xff56,
	kOXTPlatformKeyCodeEnd			= 0xff57,
	kOXTPlatformKeyCodeBegin			= 0xff58, 
	
	kOXTPlatformKeyCodeSelect		= 0xff60,
	kOXTPlatformKeyCodePrint			= 0xff61,
	kOXTPlatformKeyCodeExecute		= 0xff62,
	kOXTPlatformKeyCodeInsert		= 0xff63,
	
	kOXTPlatformKeyCodeUndo			= 0xff65,
	kOXTPlatformKeyCodeRedo			= 0xff66,
	kOXTPlatformKeyCodeMenu			= 0xff67,
	kOXTPlatformKeyCodeFind			= 0xff68,
	kOXTPlatformKeyCodeCancel		= 0xff69,
	kOXTPlatformKeyCodeHelp			= 0xff6a,
	kOXTPlatformKeyCodeBreak			= 0xff6b,
	
	kOXTPlatformKeyCodeModeSwitch	= 0xff7e,
	kOXTPlatformKeyCodeNumLock		= 0xff7f,
	
	kOXTPlatformKeyCodeKeypadSpace	= 0xff80,
	kOXTPlatformKeyCodeKeypadTab		= 0xff89,
	kOXTPlatformKeyCodeKeypadEnter	= 0xff8D,
	kOXTPlatformKeyCodeKeypadF1		= 0xff91,
	kOXTPlatformKeyCodeKeypadF2		= 0xff92,
	kOXTPlatformKeyCodeKeypadMultiply	= 0xFFAA,
	kOXTPlatformKeyCodeKeypadAdd		= 0xFFAB,
	kOXTPlatformKeyCodeKeypadSeparator	= 0xFFAC,
	kOXTPlatformKeyCodeKeypadSubtract	= 0xFFAD,
	kOXTPlatformKeyCodeKeypadDecimal	= 0xFFAE,
	kOXTPlatformKeyCodeKeypadDivide	= 0xFFAF,
	kOXTPlatformKeyCodeKeypad0		= 0xFFB0,
	kOXTPlatformKeyCodeKeypad1		= 0xFFB1,
	kOXTPlatformKeyCodeKeypad2		= 0xFFB2,
	kOXTPlatformKeyCodeKeypad3		= 0xFFB3,
	kOXTPlatformKeyCodeKeypad4		= 0xFFB4,
	kOXTPlatformKeyCodeKeypad5		= 0xFFB5,
	kOXTPlatformKeyCodeKeypad6		= 0xFFB6,
	kOXTPlatformKeyCodeKeypad7		= 0xFFB7,
	kOXTPlatformKeyCodeKeypad8		= 0xFFB8,
	kOXTPlatformKeyCodeKeypad9		= 0xFFB9,
	kOXTPlatformKeyCodeKeypadEqual	= 0xFFBD,
	
	kOXTPlatformKeyCodeF1			= 0xFFBE,
	kOXTPlatformKeyCodeF2			= 0xFFBF,
	kOXTPlatformKeyCodeF3			= 0xFFC0,
	kOXTPlatformKeyCodeF4			= 0xFFC1,
	kOXTPlatformKeyCodeF5			= 0xFFC2,
	kOXTPlatformKeyCodeF6			= 0xFFC3,
	kOXTPlatformKeyCodeF7			= 0xFFC4,
	kOXTPlatformKeyCodeF8			= 0xFFC5,
	kOXTPlatformKeyCodeF9			= 0xFFC6,
	kOXTPlatformKeyCodeF10			= 0xFFC7,
	kOXTPlatformKeyCodeF11			= 0xFFC8,
	kOXTPlatformKeyCodeF12			= 0xFFC9,
	kOXTPlatformKeyCodeF13			= 0xFFCA,
	kOXTPlatformKeyCodeF14			= 0xFFCB,
	kOXTPlatformKeyCodeF15			= 0xFFCC,
	kOXTPlatformKeyCodeF16			= 0xFFCD,
	kOXTPlatformKeyCodeF17			= 0xFFCE,
	kOXTPlatformKeyCodeF18			= 0xFFCF,
	kOXTPlatformKeyCodeF19			= 0xFFD0,
	kOXTPlatformKeyCodeF20			= 0xFFD1,
	kOXTPlatformKeyCodeF21			= 0xFFD2,
	kOXTPlatformKeyCodeF22			= 0xFFD3,
	kOXTPlatformKeyCodeF23			= 0xFFD4,
	kOXTPlatformKeyCodeF24			= 0xFFD5,
	kOXTPlatformKeyCodeF25			= 0xFFD6,
	kOXTPlatformKeyCodeF26			= 0xFFD7,
	kOXTPlatformKeyCodeF27			= 0xFFD8,
	kOXTPlatformKeyCodeF28			= 0xFFD9,
	kOXTPlatformKeyCodeF29			= 0xFFDA,
	kOXTPlatformKeyCodeF30			= 0xFFDB,
	kOXTPlatformKeyCodeF31			= 0xFFDC,
	kOXTPlatformKeyCodeF32			= 0xFFDD,
	kOXTPlatformKeyCodeF33			= 0xFFDE,
	kOXTPlatformKeyCodeF34			= 0xFFDF,
	kOXTPlatformKeyCodeF35			= 0xFFE0,
	
	kOXTPlatformKeyCodeLeftShift		= 0xffe1,
	kOXTPlatformKeyCodeRightShift	= 0xffe2,
	kOXTPlatformKeyCodeLeftControl	= 0xffe3,
	kOXTPlatformKeyCodeRightControl	= 0xffe4,
	kOXTPlatformKeyCodeCapsLock		= 0xffe5,
	kOXTPlatformKeyCodeShiftLock		= 0xffe6,
	kOXTPlatformKeyCodeLeftMeta		= 0xffe7, // Command key on mac
	kOXTPlatformKeyCodeLeftCommand	= kOXTPlatformKeyCodeLeftMeta,
	kOXTPlatformKeyCodeRightMeta		= 0xffe8, // Command key on mac
	kOXTPlatformKeyCodeRightCommand	= kOXTPlatformKeyCodeRightMeta,
	kOXTPlatformKeyCodeLeftAlt		= 0xffe9, // Option key on mac
	kOXTPlatformKeyCodeLeftOption	= kOXTPlatformKeyCodeLeftAlt,
	kOXTPlatformKeyCodeRightAlt		= 0xffea, // Option key on mac
	kOXTPlatformKeyCodeRightOption	= kOXTPlatformKeyCodeRightAlt,
	
	// COCOA-TODO: Do these key codes need to be mapped?
	kOXTPlatformKeyCodeVolumeUp		= 0xfffe,
	kOXTPlatformKeyCodeVolumeDown	= 0xfffe,
	kOXTPlatformKeyCodeMute			= 0xfffe,
	kOXTPlatformKeyCodeJISYen		= 0xfffe,
	kOXTPlatformKeyCodeJISUnderscore	= 0xfffe,
	kOXTPlatformKeyCodeJISKeypadComma= 0xfffe,
	kOXTPlatformKeyCodeJISEisu		= 0xfffe,
	kOXTPlatformKeyCodeJISKana		= 0xfffe,
	kOXTPlatformKeyCodeFunction		= 0xfffe,
	
	kOXTPlatformKeyCodeDelete		= 0xffff,
};

////////////////////////////////////////////////////////////////////////////////

// System properties are settings that can be queried from the system.
//
// TODO-REVIEW: Perhaps these would be better classed as metrics?
//   Or perhaps OXTPlatformQuery(...)

enum OXTPlatformSystemProperty
{
	kOXTPlatformSystemPropertyUnknown,
	
	kOXTPlatformSystemPropertyDoubleClickInterval,
	kOXTPlatformSystemPropertyCaretBlinkInterval,
	
	kOXTPlatformSystemPropertyHiliteColor,
	kOXTPlatformSystemPropertyAccentColor,
	
	kOXTPlatformSystemPropertyMaximumCursorSize,
	kOXTPlatformSystemPropertyCursorImageSupport,
    
    kOXTPlatformSystemPropertyVolume,

	kOXTPlatformSystemPropertySystemAppearance,
};

void OXTPlatformGetSystemProperty(OXTPlatformSystemProperty property, OXTPlatformPropertyType type, void *value);
void OXTPlatformSetSystemProperty(OXTPlatformSystemProperty property, OXTPlatformPropertyType type, void *value);

enum OXTPlatformSystemAppearance
{
	kOXTPlatformSystemAppearanceLight = 0,
	kOXTPlatformSystemAppearanceDark = 1,
};

// OXT-Beyond: while p_force is true the appearance is light, whatever the
// app's is: for a page that is printed (OXTUIDC::forcelightappearance).
// Returns whether it was forced before. The second one is true while that
// changes anything: the app's appearance is dark. macOS only (mac-core.mm)
bool OXTPlatformForceLightAppearance(bool p_force);
bool OXTPlatformLightAppearanceIsForced(void);

////////////////////////////////////////////////////////////////////////////////

// Break the current WaitForEvent which is progress.
void OXTPlatformBreakWait(void);

// Put the program's windows in front of those of the other programs.
void OXTPlatformBringProgramToFront(void);

// Wait for any event for at most duration seconds. If blocking is true then
// no events which cause a dispatch should be processed. If an event is processed
// during duration, true is returned; otherwise false is.
bool OXTPlatformWaitForEvent(double duration, bool blocking);

// What the system lends (autoreleases) while there is one of these it gets back when that
// goes, and not only when the main loop's turn is over.
class OXTPlatformAutoreleasePool
{
public:
	OXTPlatformAutoreleasePool(void);
	~OXTPlatformAutoreleasePool(void);

	OXTPlatformAutoreleasePool(const OXTPlatformAutoreleasePool&) = delete;
	OXTPlatformAutoreleasePool& operator = (const OXTPlatformAutoreleasePool&) = delete;

private:
	void *m_pool;
};

// Return true if the abort key has been pressed since the last check.
bool OXTPlatformGetAbortKeyPressed(void);

// Get the current (right now!) state of the mouse button.
bool OXTPlatformGetMouseButtonState(uindex_t button);

// Returns an array of all the currently pressed keys.
bool OXTPlatformGetKeyState(OXTPlatformKeyCode*& r_codes, uindex_t& r_code_count);

// Get the current (right now!) state of the modifier keys.
OXTPlatformModifiers OXTPlatformGetModifiersState(void);

// Peek into the event queue and pull out a mouse click event (down then up)
// for the given button. If button is 0, then any button click will do.
bool OXTPlatformGetMouseClick(uindex_t button, OXTPoint& r_location);

// Get the position of the mouse in global coords.
void OXTPlatformGetMousePosition(OXTPoint& r_location);
// Set the position of the mouse in global coords.
void OXTPlatformSetMousePosition(OXTPoint location);

// Make the given window grab the pointer (if possible).
void OXTPlatformGrabPointer(OXTPlatformWindowRef window);

// Release the pointer from a grab.
void OXTPlatformUngrabPointer(void);

// Get the window (that we know about) at the given co-ords.
void OXTPlatformGetWindowAtPoint(OXTPoint location, OXTPlatformWindowRef& r_window);

bool OXTPlatformGetWindowWithId(uint32_t p_window_id, OXTPlatformWindowRef& r_window);

// Return the 'time' of the last event.
uint32_t OXTPlatformGetEventTime(void);

// Flush events of the specified types in mask.
void OXTPlatformFlushEvents(OXTPlatformEventMask mask);

// Produce a system beep.
void OXTPlatformBeep(void);

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformGetScreenCount(uindex_t& r_count);
void OXTPlatformGetScreenPixelScale(uindex_t index, float& r_scale);
void OXTPlatformGetScreenViewport(uindex_t index, OXTRectangle& r_viewport);
void OXTPlatformGetScreenWorkarea(uindex_t index, OXTRectangle& r_workarea);

void OXTPlatformScreenSnapshotOfUserArea(OXTPoint *p_size, OXTSnapshotOutcome& r_outcome, OXTImageBitmap*& r_bitmap);
void OXTPlatformScreenSnapshot(OXTRectangle area, OXTPoint *p_size, OXTSnapshotOutcome& r_outcome, OXTImageBitmap*& r_bitmap);
void OXTPlatformScreenSnapshotOfWindow(uint32_t window_id, OXTPoint *p_size, OXTImageBitmap*& r_bitmap);
void OXTPlatformScreenSnapshotOfWindowArea(uint32_t window_id, OXTRectangle p_area, OXTPoint *p_size, OXTImageBitmap*& r_bitmap);

////////////////////////////////////////////////////////////////////////////////

typedef class OXTPlatformLoadedFont *OXTPlatformLoadedFontRef;

bool OXTPlatformLoadFont(OXTStringRef p_path, bool globally, OXTPlatformLoadedFontRef& r_loaded_font);
bool OXTPlatformUnloadFont(OXTStringRef p_path, bool globally, OXTPlatformLoadedFontRef loaded_font);

////////////////////////////////////////////////////////////////////////////////

typedef struct OXTPlatformColorTransform *OXTPlatformColorTransformRef;

void OXTPlatformCreateColorTransform(const OXTColorSpaceInfo& info, OXTPlatformColorTransformRef& r_transform);
void OXTPlatformReleaseColorTransform(OXTPlatformColorTransformRef transform);

bool OXTPlatformApplyColorTransform(OXTPlatformColorTransformRef transform, OXTImageBitmap *image);

////////////////////////////////////////////////////////////////////////////////

typedef class OXTPlatformWindowMask *OXTPlatformWindowMaskRef;

void OXTPlatformWindowMaskCreate(int32_t width, int32_t height, int32_t stride, void *bits, OXTPlatformWindowMaskRef& r_mask);
void OXTPlatformWindowMaskCreateWithAlphaAndRelease(int32_t width, int32_t height, int32_t stride, void *bits, OXTPlatformWindowMaskRef& r_mask);
void OXTPlatformWindowMaskRetain(OXTPlatformWindowMaskRef mask);
void OXTPlatformWindowMaskRelease(OXTPlatformWindowMaskRef mask);

////////////////////////////////////////////////////////////////////////////////

typedef struct OXTPlatformMenu *OXTPlatformMenuRef;

enum OXTPlatformMenuItemProperty
{
	kOXTPlatformMenuItemPropertyUnknown,
	
	kOXTPlatformMenuItemPropertyTitle,
	kOXTPlatformMenuItemPropertyTag,
	kOXTPlatformMenuItemPropertyAction,
	kOXTPlatformMenuItemPropertyAccelerator,
	kOXTPlatformMenuItemPropertyEnabled,
	kOXTPlatformMenuItemPropertySubmenu,
	kOXTPlatformMenuItemPropertyHighlight,
};

enum OXTPlatformMenuItemHighlight
{
	kOXTPlatformMenuItemHighlightNone,
	kOXTPlatformMenuItemHighlightTick,
	kOXTPlatformMenuItemHighlightDiamond,
	kOXTPlatformMenuItemHighlightBar,
};

enum OXTPlatformMenuItemAction
{
	kOXTPlatformMenuItemActionNone,
	
	kOXTPlatformMenuItemActionQuit,
	kOXTPlatformMenuItemActionAbout,
	kOXTPlatformMenuItemActionPreferences,
	
	kOXTPlatformMenuItemActionUndo,
	kOXTPlatformMenuItemActionRedo,
	kOXTPlatformMenuItemActionCut,
	kOXTPlatformMenuItemActionCopy,
	kOXTPlatformMenuItemActionPaste,
	kOXTPlatformMenuItemActionClear,
	kOXTPlatformMenuItemActionSelectAll,
};

void OXTPlatformCreateMenu(OXTPlatformMenuRef& r_menu);
void OXTPlatformRetainMenu(OXTPlatformMenuRef menu);
void OXTPlatformReleaseMenu(OXTPlatformMenuRef menu);

void OXTPlatformSetMenuTitle(OXTPlatformMenuRef menu, OXTStringRef title);

void OXTPlatformCountMenuItems(OXTPlatformMenuRef menu, uindex_t& r_count);

void OXTPlatformAddMenuItem(OXTPlatformMenuRef menu, uindex_t where);
void OXTPlatformAddMenuSeparatorItem(OXTPlatformMenuRef menu, uindex_t where);
void OXTPlatformRemoveAllMenuItems(OXTPlatformMenuRef menu);

void OXTPlatformGetMenuParent(OXTPlatformMenuRef menu, OXTPlatformMenuRef& r_parent, uindex_t& r_index);

void OXTPlatformGetMenuItemProperty(OXTPlatformMenuRef menu, uindex_t index, OXTPlatformMenuItemProperty property, OXTPlatformPropertyType type, void *r_value);
void OXTPlatformSetMenuItemProperty(OXTPlatformMenuRef menu, uindex_t index, OXTPlatformMenuItemProperty property, OXTPlatformPropertyType type, const void *value);

//////////

bool OXTPlatformPopUpMenu(OXTPlatformMenuRef menu, OXTPlatformWindowRef window, OXTPoint location, uindex_t item);

//////////

void OXTPlatformSetIconMenu(OXTPlatformMenuRef menu);

//////////

void OXTPlatformShowMenubar(void);
void OXTPlatformHideMenubar(void);

void OXTPlatformSetMenubar(OXTPlatformMenuRef menu);

////////////////////////////////////////////////////////////////////////////////

typedef class OXTPlatformCursor *OXTPlatformCursorRef;

// SN-2015-06-16: [[ Bug 14056 ]] Add hidden cursor as part of the standard ones
enum OXTPlatformStandardCursor
{
	kOXTPlatformStandardCursorUnknown,
    
    kOXTPlatformStandardCursorNone,
	kOXTPlatformStandardCursorArrow,
	kOXTPlatformStandardCursorWatch,
	kOXTPlatformStandardCursorCross,
	kOXTPlatformStandardCursorIBeam,
};

void OXTPlatformCreateStandardCursor(OXTPlatformStandardCursor standard_cusor, OXTPlatformCursorRef& r_cursor);
void OXTPlatformCreateCustomCursor(OXTImageBitmap *image, OXTPoint hot_spot, OXTPlatformCursorRef& r_cursor);
void OXTPlatformRetainCursor(OXTPlatformCursorRef cursor);
void OXTPlatformReleaseCursor(OXTPlatformCursorRef cursor);

void OXTPlatformSetCursor(OXTPlatformCursorRef cursor);
void OXTPlatformHideCursorUntilMouseMoves(void);
// OXT-Beyond: how far, in points, the cursor now shown reaches below its hot
// spot, as drawn (the accessibility pointer size included); 0 if unknown.
// For placing tooltips clear of it (tooltip-placement.h).
int32_t OXTPlatformGetCursorExtentBelowHotSpot(void);

////////////////////////////////////////////////////////////////////////////////

typedef class OXTPlatformPasteboard *OXTPlatformPasteboardRef;

typedef uint32_t OXTPlatformAllowedDragOperations;

enum OXTPlatformDragOperation
{
	kOXTPlatformDragOperationNone = 0,
	kOXTPlatformDragOperationCopy = 1 << 0,
	kOXTPlatformDragOperationLink = 1 << 1,
	kOXTPlatformDragOperationMove = 1 << 2,
	
	// COCOA-TODO: Add other drag operation types.
};

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformDoDragDrop(OXTPlatformWindowRef window, OXTPlatformAllowedDragOperations allowed_operations, OXTImageBitmap *image, const OXTPoint *image_loc, OXTPlatformDragOperation& r_operation);

////////////////////////////////////////////////////////////////////////////////

typedef class OXTPlatformWindow *OXTPlatformWindowRef;

enum OXTPlatformWindowStyle
{
	kOXTPlatformWindowStyleNone,
	kOXTPlatformWindowStyleDocument,
	kOXTPlatformWindowStylePalette,
	kOXTPlatformWindowStyleDialog,
	kOXTPlatformWindowStyleUtility,
	kOXTPlatformWindowStylePopUp,
	kOXTPlatformWindowStyleToolTip,
};

enum OXTPlatformWindowEdge
{
	kOXTPlatformWindowEdgeNone,
	
	KMCPlatformWindowEdgeTop,
	kOXTPlatformWindowEdgeLeft,
	kOXTPlatformWindowEdgeBottom,
	kOXTPlatformWindowEdgeRight,
};

void OXTPlatformCreateWindow(OXTPlatformWindowRef& r_window);
void OXTPlatformRetainWindow(OXTPlatformWindowRef window);
void OXTPlatformReleaseWindow(OXTPlatformWindowRef window);

void OXTPlatformInvalidateWindow(OXTPlatformWindowRef window, OXTRegionRef region);
void OXTPlatformUpdateWindow(OXTPlatformWindowRef window);
void OXTPlatformFlushWindowPendingDraws(OXTPlatformWindowRef window);

void OXTPlatformShowWindow(OXTPlatformWindowRef window);
void OXTPlatformShowWindowAsSheet(OXTPlatformWindowRef window, OXTPlatformWindowRef parent_window);
void OXTPlatformShowWindowAsDrawer(OXTPlatformWindowRef window, OXTPlatformWindowRef parent_window, OXTPlatformWindowEdge edge);
void OXTPlatformHideWindow(OXTPlatformWindowRef window);
void OXTPlatformFocusWindow(OXTPlatformWindowRef window);
void OXTPlatformRaiseWindow(OXTPlatformWindowRef window);
void OXTPlatformIconifyWindow(OXTPlatformWindowRef window);
void OXTPlatformUniconifyWindow(OXTPlatformWindowRef window);

bool OXTPlatformIsWindowVisible(OXTPlatformWindowRef window);

void OXTPlatformSetWindowContentRect(OXTPlatformWindowRef window, OXTRectangle content_rect);
void OXTPlatformGetWindowContentRect(OXTPlatformWindowRef window, OXTRectangle& r_content_rect);

void OXTPlatformGetWindowFrameRect(OXTPlatformWindowRef window, OXTRectangle& r_frame_rect);

enum OXTPlatformWindowProperty
{
	kOXTPlatformWindowPropertyUnknown,
	
	kOXTPlatformWindowPropertyTitle,
	kOXTPlatformWindowPropertyStyle,
	kOXTPlatformWindowPropertyOpacity,
	kOXTPlatformWindowPropertyMask,
	kOXTPlatformWindowPropertyFrameRect,
	kOXTPlatformWindowPropertyContentRect,
	kOXTPlatformWindowPropertyIsOpaque,
	
	kOXTPlatformWindowPropertyHasTitleWidget,
	kOXTPlatformWindowPropertyHasCloseWidget,
	kOXTPlatformWindowPropertyHasCollapseWidget,
	kOXTPlatformWindowPropertyHasZoomWidget,
	kOXTPlatformWindowPropertyHasSizeWidget,
	
	kOXTPlatformWindowPropertyHasShadow,
	
	kOXTPlatformWindowPropertyHasModifiedMark,

	kOXTPlatformWindowPropertyUseLiveResizing,
	
	kOXTPlatformWindowPropertySystemId,
	kOXTPlatformWindowPropertySystemHandle,
	
	kOXTPlatformWindowPropertyCursor,
    
    kOXTPlatformWindowPropertyHideOnSuspend,
    
    kOXTPlatformWindowPropertyIgnoreMouseEvents,
    
    kOXTPlatformWindowPropertyDocumentFilename,
};

void OXTPlatformSetWindowProperty(OXTPlatformWindowRef window, OXTPlatformWindowProperty property, OXTPlatformPropertyType type, const void *value);
void OXTPlatformGetWindowProperty(OXTPlatformWindowRef window, OXTPlatformWindowProperty property, OXTPlatformPropertyType type, void *value);

void OXTPlatformSetWindowBoolProperty(OXTPlatformWindowRef window, OXTPlatformWindowProperty property, bool value);
void OXTPlatformSetWindowFloatProperty(OXTPlatformWindowRef window, OXTPlatformWindowProperty property, float value);

void OXTPlatformMapPointFromWindowToScreen(OXTPlatformWindowRef window, OXTPoint window_point, OXTPoint& r_screen_point);
void OXTPlatformMapPointFromScreenToWindow(OXTPlatformWindowRef window, OXTPoint screen_point, OXTPoint& r_window_point);

////////////////////////////////////////////////////////////////////////////////

enum OXTPlatformTextInputAction
{
	kOXTPlatformTextInputActionCapitalizeWord,
	kOXTPlatformTextInputActionChangeCaseOfLetter,
	kOXTPlatformTextInputActionDeleteBackward,
	kOXTPlatformTextInputActionDeleteBackwardByDecomposingPreviousCharacter,
	kOXTPlatformTextInputActionDeleteForward,
	kOXTPlatformTextInputActionDeleteToBeginningOfLine,
	kOXTPlatformTextInputActionDeleteToBeginningOfParagraph,
	kOXTPlatformTextInputActionDeleteToEndOfLine,
	kOXTPlatformTextInputActionDeleteToEndOfParagraph,
	kOXTPlatformTextInputActionDeleteWordBackward,
	kOXTPlatformTextInputActionDeleteWordForward,
	kOXTPlatformTextInputActionInsertBacktab,
	kOXTPlatformTextInputActionInsertContainerBreak,
	kOXTPlatformTextInputActionInsertLineBreak,
	kOXTPlatformTextInputActionInsertNewline,
	kOXTPlatformTextInputActionInsertParagraphSeparator,
	kOXTPlatformTextInputActionInsertTab,
	kOXTPlatformTextInputActionLowercaseWord,
	kOXTPlatformTextInputActionMoveBackward,
	kOXTPlatformTextInputActionMoveBackwardAndModifySelection,
	kOXTPlatformTextInputActionMoveParagraphForwardAndModifySelection,
	kOXTPlatformTextInputActionMoveParagraphBackwardAndModifySelection,
	kOXTPlatformTextInputActionMoveToBeginningOfDocumentAndModfySelection,
	kOXTPlatformTextInputActionMoveToEndOfDocumentAndModfySelection,
	kOXTPlatformTextInputActionMoveToBeginningOfLineAndModfySelection,
	kOXTPlatformTextInputActionMoveToEndOfLineAndModfySelection,
	kOXTPlatformTextInputActionMoveToBeginningOfParagraphAndModfySelection,
	kOXTPlatformTextInputActionMoveToEndOfParagraphAndModfySelection,
	kOXTPlatformTextInputActionMoveToLeftEndOfLine,
	kOXTPlatformTextInputActionMoveToLeftEndOfLineAndModfySelection,
	kOXTPlatformTextInputActionMoveToRightEndOfLine,
	kOXTPlatformTextInputActionMoveToRightEndOfLineAndModfySelection,
	kOXTPlatformTextInputActionMoveDown,
	kOXTPlatformTextInputActionMoveDownAndModifySelection,
	kOXTPlatformTextInputActionMoveForward,
	kOXTPlatformTextInputActionMoveForwardAndModifySelection,
	kOXTPlatformTextInputActionMoveLeft,
	kOXTPlatformTextInputActionMoveLeftAndModifySelection,
	kOXTPlatformTextInputActionMoveRight,
	kOXTPlatformTextInputActionMoveRightAndModifySelection,
	kOXTPlatformTextInputActionMoveToBeginningOfDocument,
	kOXTPlatformTextInputActionMoveToBeginningOfLine,
	kOXTPlatformTextInputActionMoveToBeginningOfParagraph,
	kOXTPlatformTextInputActionMoveToEndOfDocument,
	kOXTPlatformTextInputActionMoveToEndOfLine,
	kOXTPlatformTextInputActionMoveToEndOfParagraph,
	kOXTPlatformTextInputActionMoveUp,
	kOXTPlatformTextInputActionMoveUpAndModifySelection,
	kOXTPlatformTextInputActionMoveWordBackward,
	kOXTPlatformTextInputActionMoveWordBackwardAndModifySelection,
	kOXTPlatformTextInputActionMoveWordForward,
	kOXTPlatformTextInputActionMoveWordForwardAndModifySelection,
	kOXTPlatformTextInputActionMoveWordLeft,
	kOXTPlatformTextInputActionMoveWordLeftAndModifySelection,
	kOXTPlatformTextInputActionMoveWordRight,
	kOXTPlatformTextInputActionMoveWordRightAndModifySelection,
	kOXTPlatformTextInputActionPageUp,
	kOXTPlatformTextInputActionPageUpAndModifySelection,
	kOXTPlatformTextInputActionPageDown,
	kOXTPlatformTextInputActionPageDownAndModifySelection,
	kOXTPlatformTextInputActionScrollToBeginningOfDocument,
	kOXTPlatformTextInputActionScrollToEndOfDocument,
	kOXTPlatformTextInputActionScrollLineUp,
	kOXTPlatformTextInputActionScrollLineDown,
	kOXTPlatformTextInputActionScrollPageUp,
	kOXTPlatformTextInputActionScrollPageDown,
	kOXTPlatformTextInputActionSelectAll,
	kOXTPlatformTextInputActionSelectLine,
	kOXTPlatformTextInputActionSelectParagraph,
	kOXTPlatformTextInputActionSelectWord,
	kOXTPlatformTextInputActionTranspose,
	kOXTPlatformTextInputActionTransposeWords,
	kOXTPlatformTextInputActionUppercaseWord,
	kOXTPlatformTextInputActionYank,
	kOXTPlatformTextInputActionCut,
	kOXTPlatformTextInputActionCopy,
	kOXTPlatformTextInputActionPaste,
	kOXTPlatformTextInputActionUndo,
	kOXTPlatformTextInputActionRedo,
	kOXTPlatformTextInputActionDelete,
};

void OXTPlatformConfigureTextInputInWindow(OXTPlatformWindowRef window, bool activate);
void OXTPlatformResetTextInputInWindow(OXTPlatformWindowRef window);

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformConfigureBackdrop(OXTPlatformWindowRef backdrop_window);
// All windows of the program come to the front, the backdrop behind them
void OXTPlatformRaiseWindowsWithBackdrop(void);

////////////////////////////////////////////////////////////////////////////////

typedef class OXTPlatformSurface *OXTPlatformSurfaceRef;

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to match new platform surface API.
bool OXTPlatformSurfaceLockGraphics(OXTPlatformSurfaceRef surface, OXTGIntegerRectangle region, OXTGContextRef& r_context, OXTGRaster& r_raster);
void OXTPlatformSurfaceUnlockGraphics(OXTPlatformSurfaceRef surface, OXTGIntegerRectangle region, OXTGContextRef p_context, OXTGRaster& p_raster);

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to match new platform surface API.
// IM-2014-08-26: [[ Bug 13261 ]] Return the actual locked area covered by the pixels
bool OXTPlatformSurfaceLockPixels(OXTPlatformSurfaceRef surface, OXTGIntegerRectangle region, OXTGRaster& r_raster, OXTGIntegerRectangle &r_locked_area);
void OXTPlatformSurfaceUnlockPixels(OXTPlatformSurfaceRef surface, OXTGIntegerRectangle region, OXTGRaster& p_raster);

bool OXTPlatformSurfaceLockSystemContext(OXTPlatformSurfaceRef surface, void*& r_context);
void OXTPlatformSurfaceUnlockSystemContext(OXTPlatformSurfaceRef surface);

OXTGFloat OXTPlatformSurfaceGetBackingScaleFactor(OXTPlatformSurfaceRef surface);

bool OXTPlatformSurfaceComposite(OXTPlatformSurfaceRef surface, OXTGRectangle dst_rect, OXTGImageRef src_image, OXTGRectangle src_rect, OXTGFloat alpha, OXTGBlendMode blend);

////////////////////////////////////////////////////////////////////////////////

typedef class OXTPlatformPrintSession *OXTPlatformPrintSessionRef;

enum OXTPlatformPrintDialogResult
{
	kOXTPlatformPrintDialogResultContinue,
	kOXTPlatformPrintDialogResultError,
	kOXTPlatformPrintDialogResultSuccess,
	kOXTPlatformPrintDialogResultCancel
};

void OXTPlatformBeginPrintSettingsDialog(OXTPlatformWindowRef owner, void *session, void *settings, void *page_format);
void OXTPlatformBeginPageSetupDialog(OXTPlatformWindowRef owner, void *session, void *settings, void *page_format);
OXTPlatformPrintDialogResult OXTPlatformEndPrintDialog(void);

////////////////////////////////////////////////////////////////////////////////

enum OXTPlatformDialogResult
{
	kOXTPlatformDialogResultContinue,
	kOXTPlatformDialogResultError,
	kOXTPlatformDialogResultSuccess,
	kOXTPlatformDialogResultCancel,
};

enum OXTPlatformFileDialogKind
{
	kOXTPlatformFileDialogKindSave,
	kOXTPlatformFileDialogKindOpen,
	kOXTPlatformFileDialogKindOpenMultiple,
    kOXTPlatformFileDialogKindFolder,
};

void OXTPlatformBeginFolderOrFileDialog(OXTPlatformFileDialogKind p_kind, OXTPlatformWindowRef p_owner, OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_initial, OXTStringRef *p_types = nullptr, uint4 p_type_count = 0);
OXTPlatformDialogResult OXTPlatformEndFolderDialog(OXTStringRef & r_selected_folder);


OXTPlatformDialogResult OXTPlatformEndFileDialog(OXTPlatformFileDialogKind p_kind, OXTStringRef& r_paths, OXTStringRef& r_type);

void OXTPlatformBeginColorDialog(OXTStringRef p_title, const OXTColor& p_color);
OXTPlatformDialogResult OXTPlatformEndColorDialog(OXTColor& r_new_color);

////////////////////////////////////////////////////////////////////////////////

typedef class OXTPlatformPlayer *OXTPlatformPlayerRef;

enum OXTPlatformPlayerProperty
{
	kOXTPlatformPlayerPropertyURL,
	kOXTPlatformPlayerPropertyFilename,
    kOXTPlatformPlayerPropertyInvalidFilename,
	
	kOXTPlatformPlayerPropertyOffscreen,
	kOXTPlatformPlayerPropertyRect,
	kOXTPlatformPlayerPropertyMovieRect,
	kOXTPlatformPlayerPropertyVisible,
	kOXTPlatformPlayerPropertyMediaTypes,
	
	kOXTPlatformPlayerPropertyDuration,
	kOXTPlatformPlayerPropertyTimescale,
	kOXTPlatformPlayerPropertyCurrentTime,
	kOXTPlatformPlayerPropertyStartTime,
	kOXTPlatformPlayerPropertyFinishTime,
	kOXTPlatformPlayerPropertyPlayRate,
	kOXTPlatformPlayerPropertyVolume,
    kOXTPlatformPlayerPropertyMarkers,
    kOXTPlatformPlayerPropertyLoadedTime,
	
    kOXTPlatformPlayerPropertyLeftBalance,
    kOXTPlatformPlayerPropertyRightBalance,
    kOXTPlatformPlayerPropertyPan,
    
    kOXTPlatformPlayerPropertyShowSelection,
	kOXTPlatformPlayerPropertyOnlyPlaySelection,
	
	kOXTPlatformPlayerPropertyLoop,
    kOXTPlatformPlayerPropertyMirrored,
	kOXTPlatformPlayerPropertyScalefactor,
    	
	kOXTPlatformPlayerPropertyQTVRNode,
	kOXTPlatformPlayerPropertyQTVRPan,
	kOXTPlatformPlayerPropertyQTVRTilt,
	kOXTPlatformPlayerPropertyQTVRZoom,
	kOXTPlatformPlayerPropertyQTVRConstraints,
};

typedef uint32_t OXTPlatformPlayerMediaTypes;
enum OXTPlatformPlayerMediaType
{
	kOXTPlatformPlayerMediaTypeVideoBit,
	kOXTPlatformPlayerMediaTypeAudioBit,
	kOXTPlatformPlayerMediaTypeTextBit,
	kOXTPlatformPlayerMediaTypeQTVRBit,
	kOXTPlatformPlayerMediaTypeSpriteBit,
	kOXTPlatformPlayerMediaTypeFlashBit,

	kOXTPlatformPlayerMediaTypeVideo = 1 << kOXTPlatformPlayerMediaTypeVideoBit,
	kOXTPlatformPlayerMediaTypeAudio = 1 << kOXTPlatformPlayerMediaTypeAudioBit,
	kOXTPlatformPlayerMediaTypeText = 1 << kOXTPlatformPlayerMediaTypeTextBit,
	kOXTPlatformPlayerMediaTypeQTVR = 1 << kOXTPlatformPlayerMediaTypeQTVRBit,
	kOXTPlatformPlayerMediaTypeSprite = 1 << kOXTPlatformPlayerMediaTypeSpriteBit,
	kOXTPlatformPlayerMediaTypeFlash = 1 << kOXTPlatformPlayerMediaTypeFlashBit,
};

enum OXTPlatformPlayerTrackProperty
{
	kOXTPlatformPlayerTrackPropertyId,
	kOXTPlatformPlayerTrackPropertyMediaTypeName,
	kOXTPlatformPlayerTrackPropertyOffset,
	kOXTPlatformPlayerTrackPropertyDuration,
	kOXTPlatformPlayerTrackPropertyEnabled,
};

enum OXTPlatformPlayerNodeProperty
{
};

enum OXTPlatformPlayerHotSpotProperty
{
};

// SN-2014-06-25 [[ PlatformPlayer ]]
// OXTPlatformPlayerQTVRConstraints must follow the definition of OXTMultimediaQTVRConstraints
struct OXTPlatformPlayerQTVRConstraints
{
	double x_min, x_max;
	double y_min, y_max;
	double z_min, z_max;
};

typedef uint64_t OXTPlatformPlayerDuration;
typedef array_t<OXTPlatformPlayerDuration> OXTPlatformPlayerDurationArray;
#define kOXTPlatformPropertyTypePlayerDuration kOXTPlatformPropertyTypeUInt64
#define kOXTPlatformPropertyTypePlayerDurationArray kOXTPlatformPropertyTypeUInt64Array
#define OXTPlatformPlayerDurationMax UINT64_MAX

// The engine, as the players of the system know it: whom they tell what happens. They tell it
// on the main thread
class OXTPlatformPlayerHost
{
public:
	virtual void FrameChanged(OXTPlatformPlayerRef p_player) = 0;
	virtual void MarkerChanged(OXTPlatformPlayerRef p_player, OXTPlatformPlayerDuration p_time) = 0;
	virtual void CurrentTimeChanged(OXTPlatformPlayerRef p_player) = 0;
	virtual void Finished(OXTPlatformPlayerRef p_player) = 0;
	virtual void BufferUpdated(OXTPlatformPlayerRef p_player) = 0;

	// Waits until something has happened, or for a minute. A player that has to wait for its
	// film does so again and again
	virtual void WaitForEvent(void) = 0;

protected:
	~OXTPlatformPlayerHost(void) = default;
};

// The host is the caller's, and is there before the first player
void OXTPlatformPlayerSetHost(OXTPlatformPlayerHost *p_host);

void OXTPlatformCreatePlayer(bool dontuseqt, OXTPlatformPlayerRef& r_player);

void OXTPlatformPlayerRelease(OXTPlatformPlayerRef player);

void *OXTPlatformPlayerGetNativeView(OXTPlatformPlayerRef player);
bool OXTPlatformPlayerSetNativeParentView(OXTPlatformPlayerRef p_player, void *p_parent_view);

bool OXTPlatformPlayerIsPlaying(OXTPlatformPlayerRef player);

void OXTPlatformStepPlayer(OXTPlatformPlayerRef player, int amount);
void OXTPlatformStartPlayer(OXTPlatformPlayerRef player, double rate);
//void OXTPlatformFastPlayer(OXTPlatformPlayerRef player, Boolean forward);
//void OXTPlatformFastForwardPlayer(OXTPlatformPlayerRef player);
//void OXTPlatformFastBackPlayer(OXTPlatformPlayerRef player);
void OXTPlatformStopPlayer(OXTPlatformPlayerRef player);

bool OXTPlatformLockPlayerBitmap(OXTPlatformPlayerRef player, const OXTGIntegerSize &p_size, OXTImageBitmap*& r_bitmap);
void OXTPlatformUnlockPlayerBitmap(OXTPlatformPlayerRef player, OXTImageBitmap *bitmap);

void OXTPlatformSetPlayerProperty(OXTPlatformPlayerRef player, OXTPlatformPlayerProperty property, OXTPlatformPropertyType type, void *value);
void OXTPlatformGetPlayerProperty(OXTPlatformPlayerRef player, OXTPlatformPlayerProperty property, OXTPlatformPropertyType type, void *value);

void OXTPlatformCountPlayerTracks(OXTPlatformPlayerRef player, uindex_t& r_track_count);
void OXTPlatformGetPlayerTrackProperty(OXTPlatformPlayerRef player, uindex_t index, OXTPlatformPlayerTrackProperty property, OXTPlatformPropertyType type, void *value);
void OXTPlatformSetPlayerTrackProperty(OXTPlatformPlayerRef player, uindex_t index, OXTPlatformPlayerTrackProperty property, OXTPlatformPropertyType type, void *value);
bool OXTPlatformFindPlayerTrackWithId(OXTPlatformPlayerRef player, uint32_t id, uindex_t& r_index);

////////////////////////////////////////////////////////////////////////////////

typedef class OXTPlatformScriptEnvironment *OXTPlatformScriptEnvironmentRef;

typedef char *(*OXTPlatformScriptEnvironmentCallback)(const char * const *arguments, uindex_t argument_count);

// SN-2014-07-23: [[ Bug 12907 ]]
//  Update as well OXTSreenDC::createscriptenvironment (and callees)
void OXTPlatformScriptEnvironmentCreate(OXTStringRef language, OXTPlatformScriptEnvironmentRef& r_env);
void OXTPlatformScriptEnvironmentRelease(OXTPlatformScriptEnvironmentRef env);
bool OXTPlatformScriptEnvironmentDefine(OXTPlatformScriptEnvironmentRef env, const char *function, OXTPlatformScriptEnvironmentCallback callback);
void OXTPlatformScriptEnvironmentRun(OXTPlatformScriptEnvironmentRef env, OXTStringRef script, OXTStringRef& r_result);
void OXTPlatformScriptEnvironmentCall(OXTPlatformScriptEnvironmentRef env, const char *method, const char **arguments, uindex_t argument_count, char*& r_result);

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformSwitchFocusToView(OXTPlatformWindowRef window, uint32_t id);

////////////////////////////////////////////////////////////////////////////////

enum OXTPlatformControlType
{
    kOXTPlatformControlTypeGeneric = 0,  // Global theming (i.e the theme inherited by all controls)
    kOXTPlatformControlTypeButton,       // Buttons not covered more specifically
    kOXTPlatformControlTypeCheckbox,     // On-off tick box
    kOXTPlatformControlTypeRadioButton,  // One-of-many selection button
    kOXTPlatformControlTypeTabButton,    // Selector buttons on a tab control
    kOXTPlatformControlTypeTabPane,      // Pane area of a tab control
    kOXTPlatformControlTypeLabel,        // Non-modifiable text
    kOXTPlatformControlTypeInputField,   // Standard text entry box
    kOXTPlatformControlTypeList,         // Itemised text box
    kOXTPlatformControlTypeMenu,         // Menus not covered more specifically
    kOXTPlatformControlTypeMenuItem,     // Item within a menu
    kOXTPlatformControlTypeOptionMenu,   // Select a single item
    kOXTPlatformControlTypePulldownMenu, // Menu as found in menubars
    kOXTPlatformControlTypeComboBox,     // Input field/option menu combination
    kOXTPlatformControlTypePopupMenu,    // Menu as appears when right-clicking
    kOXTPlatformControlTypeProgressBar,  // Visual indicator of progress
    kOXTPlatformControlTypeRichText,     // Text editing with user formatting control
    kOXTPlatformControlTypeScrollBar,    // For scrolling, apparently
    kOXTPlatformControlTypeSlider,       // Selects a value between two extremes
    kOXTPlatformControlTypeSpinArrows,   // Up-down arrows for value adjustment
    kOXTPlatformControlTypeTooltip,      // Tooltip popups
    kOXTPlatformControlTypeWindow,       // Windows can have theming props too
    kOXTPlatformControlTypeMessageBox    // Pop-up alert dialogue
};

typedef unsigned int OXTPlatformControlState;
enum
{
    kOXTPlatformControlStateDisabled         = (1<<0),   // Control is disabled
    kOXTPlatformControlStateOn               = (1<<1),   // Control is "on" (e.g. ticked checkbox)
    kOXTPlatformControlStateMouseOver        = (1<<2),   // Mouse is within the control's bounds
    kOXTPlatformControlStateMouseFocus       = (1<<3),   // Control has mouse focus
    kOXTPlatformControlStatePressed          = (1<<5),   // Mouse is down (and this control has mouse focus)
    kOXTPlatformControlStateDefault          = (1<<6),   // Control is the default action
    kOXTPlatformControlStateReadOnly         = (1<<7),   // Control is not modifiable
    kOXTPlatformControlStateSelected         = (1<<8),   // Control is selected
    kOXTPlatformControlStateWindowActive     = (1<<9),   // Control is in focused window
    
    // OXT-Beyond: the colours of the light appearance, whatever the
    // system's (macOS: a stack or card printed in the dark appearance)
    kOXTPlatformControlStateLightAppearance  = (1<<10),
    
    kOXTPlatformControlStateCompatibility    = (1<<31),   // Use backwards-compatible theming
    
    kOXTPlatformControlStateNormal           = 0
};

enum OXTPlatformControlPart
{
    kOXTPlatformControlPartNone              // No sub-part of the control
};

enum OXTPlatformThemeProperty
{
    // These properties may vary by control type
    kOXTPlatformThemePropertyTextFont,               // [Font]       Font for text drawing
    kOXTPlatformThemePropertyTextColor,              // [Color]      Text color
    kOXTPlatformThemePropertyTextSize,               // [Integer]    Text point size
    kOXTPlatformThemePropertyBackgroundColor,        // [Color]      Background color
    kOXTPlatformThemePropertyAlpha,                  // [Integer]    Whole-control transparency
    kOXTPlatformThemePropertyShadowColor,            // [Color]      Color for control shadow
    kOXTPlatformThemePropertyBorderColor,            // [Color]      Color for control borders
    kOXTPlatformThemePropertyFocusColor,             // [Color]      Color for keyboard focus indicator
    kOXTPlatformThemePropertyTopEdgeColor,           // [Color]      Color for the top edge of 3D controls
    kOXTPlatformThemePropertyBottomEdgeColor,        // [Color]      Color for the bottom edge of 3D controls
    kOXTPlatformThemePropertyLeftEdgeColor,          // [Color]      Color for the left edge of 3D controls
    kOXTPlatformThemePropertyRightEdgeColor          // [Color]      Color for the right edge of 3D controls
};

enum OXTPlatformThemePropertyType
{
    kOXTPlatformThemePropertyTypeFont,
    kOXTPlatformThemePropertyTypeColor,
    kOXTPlatformThemePropertyTypeInteger
};

bool OXTPlatformGetControlThemePropInteger(OXTPlatformControlType, OXTPlatformControlPart, OXTPlatformControlState, OXTPlatformThemeProperty, int&);
bool OXTPlatformGetControlThemePropColor(OXTPlatformControlType, OXTPlatformControlPart, OXTPlatformControlState, OXTPlatformThemeProperty, OXTColor&);
bool OXTPlatformGetControlThemePropFont(OXTPlatformControlType, OXTPlatformControlPart, OXTPlatformControlState, OXTPlatformThemeProperty, OXTFontRef&);
bool OXTPlatformGetControlThemePropString(OXTPlatformControlType, OXTPlatformControlPart, OXTPlatformControlState, OXTPlatformThemeProperty, OXTStringRef&);

////////////////////////////////////////////////////////////////////////////////

#endif
