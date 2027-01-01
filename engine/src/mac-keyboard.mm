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

// The keyboard on macOS: what its keys are called, which of them are down, and what the
// system, with its input methods, says about typing in a window

#include <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>

#include "globdefs.h"
#include "unicode.h"
#include "globals.h"
#include "interface-settings.h"

#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"
#include "mac-modifier-keys.h"

// OXT-Beyond: mac-modifier-keys.h names the engine's key codes without
// platform.h, so that its C++ test builds anywhere; they must agree
static_assert(kOXTMacModifierRawKeyLeftShift == kOXTPlatformKeyCodeLeftShift, "key code");
static_assert(kOXTMacModifierRawKeyRightShift == kOXTPlatformKeyCodeRightShift, "key code");
static_assert(kOXTMacModifierRawKeyLeftControl == kOXTPlatformKeyCodeLeftControl, "key code");
static_assert(kOXTMacModifierRawKeyRightControl == kOXTPlatformKeyCodeRightControl, "key code");
static_assert(kOXTMacModifierRawKeyCapsLock == kOXTPlatformKeyCodeCapsLock, "key code");
static_assert(kOXTMacModifierRawKeyLeftCommand == kOXTPlatformKeyCodeLeftCommand, "key code");
static_assert(kOXTMacModifierRawKeyRightCommand == kOXTPlatformKeyCodeRightCommand, "key code");
static_assert(kOXTMacModifierRawKeyLeftOption == kOXTPlatformKeyCodeLeftOption, "key code");
static_assert(kOXTMacModifierRawKeyRightOption == kOXTPlatformKeyCodeRightOption, "key code");

////////////////////////////////////////////////////////////////////////////////

// These tables are taken from the Carbon implementation - as keysDown takes into
// account shift states. I'm not sure this is entirely correct, but we must keep
// backwards compat.

static uint4 keysyms[] = {
	0x61, 0x73, 0x64, 0x66, 0x68, 0x67, 0x7A, 0x78, 0x63, 0x76, 0, 0x62,
	0x71, 0x77, 0x65, 0x72, 0x79, 0x74, 0x31, 0x32, 0x33, 0x34, 0x36,
	0x35, 0x3D, 0x39, 0x37, 0x2D, 0x38, 0x30, 0x5D, 0x6F, 0x75, 0x5B,
	0x69, 0x70, 0xFF0D, 0x6C, 0x6A, 0x27, 0x6B, 0x3B, 0x5C, 0x2C, 0x2F,
	0x6E, 0x6D, 0x2E, 0xFF09, 0x20, 0x60, 0xFF08, 0xFF8D, 0xFF1B, 0, 0,
	0xFFE1, 0xFFE5, 0, 0xFFE3, 0, 0, 0, 0, 0, 0xFF9F, 0, 0xFFAA, 0,
	0xFFAB, 0, 0xFF7F, 0, 0, 0, 0xFFAF, 0xFF8D, 0, 0xFFAD, 0, 0, 0xFFBD,
	0xFF9E, 0xFF9C, 0xFF99, 0xFF9B, 0xFF96, 0xFF9D, 0xFF98, 0xFF95, 0,
	0xFF97, 0xFF9A, 0, 0, 0, 0xFFC2, 0xFFC3, 0xFFC4, 0xFFC0, 0xFFC5,
	0xFFC6, 0, 0xFFC8, 0, 0xFFCA, 0xFFCD, 0xFF14, 0, 0xFFC7, 0, 0xFFC9, 0,
	0xFF13, 0xFF6A, 0xFF50, 0xFF55, 0xFFFF, 0xFFC1, 0xFF57, 0xFFBF,
	0xFF56, 0xFFBE, 0xFF51, 0xFF53, 0xFF54, 0xFF52, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

static uint4 shift_keysyms[] = {
	0x41, 0x53, 0x44, 0x46, 0x48, 0x47, 0x5A, 0x58, 0x43, 0x56, 0, 0x42,
	0x51, 0x57, 0x45, 0x52, 0x59, 0x54, 0x21, 0x40, 0x23, 0x24, 0x5E,
	0x25, 0x2B, 0x28, 0x26, 0x5F, 0x2A, 0x29, 0x7D, 0x4F, 0x55, 0x7B,
	0x49, 0x50, 0xFF0D, 0x4C, 0x4A, 0x22, 0x4B, 0x3A, 0x7C, 0x3C, 0x3F,
	0x4E, 0x4D, 0x3E, 0xFF09, 0x20, 0x7E, 0xFF08, 0xFF8D, 0xFF1B, 0, 0,
	0xFFE1, 0xFFE5, 0, 0xFFE3, 0, 0, 0, 0, 0, 0xFFAE, 0, 0xFFAA, 0,
	0xFFAB, 0, 0xFF7F, 0, 0, 0, 0xFFAF, 0xFF8D, 0, 0xFFAD, 0, 0, 0xFFBD,
	0xFFB0, 0xFFB1, 0xFFB2, 0xFFB3, 0xFFB4, 0xFFB5, 0xFFB6, 0xFFB7, 0,
	0xFFB8, 0xFFB9, 0, 0, 0, 0xFFC2, 0xFFC3, 0xFFC4, 0xFFC0, 0xFFC5,
	0xFFC6, 0, 0xFFC8, 0, 0xFF62, 0, 0xFF20, 0, 0xFFC7, 0, 0xFFC9, 0,
	0xFF6B, 0xFF6A, 0xFF50, 0xFF55, 0xFFFF, 0xFFC1, 0xFF57, 0xFFBF,
	0xFF56, 0xFFBE, 0xFF51, 0xFF53, 0xFF54, 0xFF52, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

static OXTPlatformKeyCode s_mac_keycode_map[] =
{
	/* 0x00 */ kOXTPlatformKeyCodeA,
	/* 0x01 */ kOXTPlatformKeyCodeS,
	/* 0x02 */ kOXTPlatformKeyCodeD,
	/* 0x03 */ kOXTPlatformKeyCodeF,
	/* 0x04 */ kOXTPlatformKeyCodeH,
	/* 0x05 */ kOXTPlatformKeyCodeG,
	/* 0x06 */ kOXTPlatformKeyCodeZ,
	/* 0x07 */ kOXTPlatformKeyCodeX,
	/* 0x08 */ kOXTPlatformKeyCodeC,
	/* 0x09 */ kOXTPlatformKeyCodeV,
	/* 0x0A */ kOXTPlatformKeyCodeISOSection,
	/* 0x0B */ kOXTPlatformKeyCodeB,
	/* 0x0C */ kOXTPlatformKeyCodeQ,
	/* 0x0D */ kOXTPlatformKeyCodeW,
	/* 0x0E */ kOXTPlatformKeyCodeE,
	/* 0x0F */ kOXTPlatformKeyCodeR,
	/* 0x10 */ kOXTPlatformKeyCodeY,
	/* 0x11 */ kOXTPlatformKeyCodeT,
	/* 0x12 */ kOXTPlatformKeyCode1,
	/* 0x13 */ kOXTPlatformKeyCode2,
	/* 0x14 */ kOXTPlatformKeyCode3,
	/* 0x15 */ kOXTPlatformKeyCode4,
	/* 0x16 */ kOXTPlatformKeyCode6,
	/* 0x17 */ kOXTPlatformKeyCode5,
	/* 0x18 */ kOXTPlatformKeyCodeEqual,
	/* 0x19 */ kOXTPlatformKeyCode9,
	/* 0x1A */ kOXTPlatformKeyCode7,
	/* 0x1B */ kOXTPlatformKeyCodeMinus,
	/* 0x1C */ kOXTPlatformKeyCode8,
	/* 0x1D */ kOXTPlatformKeyCode0,
	/* 0x1E */ kOXTPlatformKeyCodeRightBracket,
	/* 0x1F */ kOXTPlatformKeyCodeO,
	/* 0x20 */ kOXTPlatformKeyCodeU,
	/* 0x21 */ kOXTPlatformKeyCodeLeftBracket,
	/* 0x22 */ kOXTPlatformKeyCodeI,
	/* 0x23 */ kOXTPlatformKeyCodeP,
	/* 0x24 */ kOXTPlatformKeyCodeReturn,
	/* 0x25 */ kOXTPlatformKeyCodeL,
	/* 0x26 */ kOXTPlatformKeyCodeJ,
	/* 0x27 */ kOXTPlatformKeyCodeQuote,
	/* 0x28 */ kOXTPlatformKeyCodeK,
	/* 0x29 */ kOXTPlatformKeyCodeSemicolon,
	/* 0x2A */ kOXTPlatformKeyCodeBackslash,
	/* 0x2B */ kOXTPlatformKeyCodeComma,
	/* 0x2C */ kOXTPlatformKeyCodeSlash,
	/* 0x2D */ kOXTPlatformKeyCodeN,
	/* 0x2E */ kOXTPlatformKeyCodeM,
	/* 0x2F */ kOXTPlatformKeyCodePeriod,
	/* 0x30 */ kOXTPlatformKeyCodeTab,
	/* 0x31 */ kOXTPlatformKeyCodeSpace,
	/* 0x32 */ kOXTPlatformKeyCodeGrave,
	/* 0x33 */ kOXTPlatformKeyCodeBackspace,
	/* 0x34 */ kOXTPlatformKeyCodeUndefined,
	/* 0x35 */ kOXTPlatformKeyCodeEscape,
	/* 0x36 */ kOXTPlatformKeyCodeRightCommand,
	/* 0x37 */ kOXTPlatformKeyCodeLeftCommand,
	/* 0x38 */ kOXTPlatformKeyCodeLeftShift,
	/* 0x39 */ kOXTPlatformKeyCodeCapsLock,
	/* 0x3A */ kOXTPlatformKeyCodeLeftOption,
	/* 0x3B */ kOXTPlatformKeyCodeLeftControl,
	/* 0x3C */ kOXTPlatformKeyCodeRightShift,
	/* 0x3D */ kOXTPlatformKeyCodeRightOption,
	/* 0x3E */ kOXTPlatformKeyCodeRightControl,
	/* 0x3F */ kOXTPlatformKeyCodeFunction,
	/* 0x40 */ kOXTPlatformKeyCodeF17,
	/* 0x41 */ kOXTPlatformKeyCodeKeypadDecimal,
	/* 0x42 */ kOXTPlatformKeyCodeUndefined,
	/* 0x43 */ kOXTPlatformKeyCodeKeypadMultiply,
	/* 0x44 */ kOXTPlatformKeyCodeUndefined,
	/* 0x45 */ kOXTPlatformKeyCodeKeypadAdd,
	/* 0x46 */ kOXTPlatformKeyCodeUndefined,
	/* 0x47 */ kOXTPlatformKeyCodeNumLock, // COCO-TODO: This should be keypad-clear - double-check!
	/* 0x48 */ kOXTPlatformKeyCodeVolumeUp,
	/* 0x49 */ kOXTPlatformKeyCodeVolumeDown,
	/* 0x4A */ kOXTPlatformKeyCodeMute,
	/* 0x4B */ kOXTPlatformKeyCodeKeypadDivide,
	/* 0x4C */ kOXTPlatformKeyCodeKeypadEnter,
	/* 0x4D */ kOXTPlatformKeyCodeUndefined,
	/* 0x4E */ kOXTPlatformKeyCodeKeypadSubtract,
	/* 0x4F */ kOXTPlatformKeyCodeF18,
	/* 0x50 */ kOXTPlatformKeyCodeF19,
	/* 0x51 */ kOXTPlatformKeyCodeKeypadEqual,
	/* 0x52 */ kOXTPlatformKeyCodeKeypad0,
	/* 0x53 */ kOXTPlatformKeyCodeKeypad1,
	/* 0x54 */ kOXTPlatformKeyCodeKeypad2,
	/* 0x55 */ kOXTPlatformKeyCodeKeypad3,
	/* 0x56 */ kOXTPlatformKeyCodeKeypad4,
	/* 0x57 */ kOXTPlatformKeyCodeKeypad5,
	/* 0x58 */ kOXTPlatformKeyCodeKeypad6,
	/* 0x59 */ kOXTPlatformKeyCodeKeypad7,
	/* 0x5A */ kOXTPlatformKeyCodeF20,
	/* 0x5B */ kOXTPlatformKeyCodeKeypad8,
	/* 0x5C */ kOXTPlatformKeyCodeKeypad9,
	/* 0x5D */ kOXTPlatformKeyCodeJISYen,
	/* 0x5E */ kOXTPlatformKeyCodeJISUnderscore,
	/* 0x5F */ kOXTPlatformKeyCodeJISKeypadComma,
	/* 0x60 */ kOXTPlatformKeyCodeF5,
	/* 0x61 */ kOXTPlatformKeyCodeF6,
	/* 0x62 */ kOXTPlatformKeyCodeF7,
	/* 0x63 */ kOXTPlatformKeyCodeF3,
	/* 0x64 */ kOXTPlatformKeyCodeF8,
	/* 0x65 */ kOXTPlatformKeyCodeF9,
	/* 0x66 */ kOXTPlatformKeyCodeJISEisu,
	/* 0x67 */ kOXTPlatformKeyCodeF11,
	/* 0x68 */ kOXTPlatformKeyCodeJISKana,
	/* 0x69 */ kOXTPlatformKeyCodeF13,
	/* 0x6A */ kOXTPlatformKeyCodeF16,
	/* 0x6B */ kOXTPlatformKeyCodeF14,
	/* 0x6C */ kOXTPlatformKeyCodeUndefined,
	/* 0x6D */ kOXTPlatformKeyCodeF10,
	/* 0x6E */ kOXTPlatformKeyCodeMenu,
	/* 0x6F */ kOXTPlatformKeyCodeF12,
	/* 0x70 */ kOXTPlatformKeyCodeUndefined,
	/* 0x71 */ kOXTPlatformKeyCodeF15,
	/* 0x72 */ kOXTPlatformKeyCodeHelp,
	/* 0x73 */ kOXTPlatformKeyCodeBegin,
	/* 0x74 */ kOXTPlatformKeyCodePrevious,
	/* 0x75 */ kOXTPlatformKeyCodeDelete,
	/* 0x76 */ kOXTPlatformKeyCodeF4,
	/* 0x77 */ kOXTPlatformKeyCodeEnd,
	/* 0x78 */ kOXTPlatformKeyCodeF2,
	/* 0x79 */ kOXTPlatformKeyCodeNext,
	/* 0x7A */ kOXTPlatformKeyCodeF1,
	/* 0x7B */ kOXTPlatformKeyCodeLeft,
	/* 0x7C */ kOXTPlatformKeyCodeRight,
	/* 0x7D */ kOXTPlatformKeyCodeDown,
	/* 0x7E */ kOXTPlatformKeyCodeUp,
	/* 0x7F */ kOXTPlatformKeyCodeUndefined,
};

bool OXTMacPlatformMapKeyCode(uint32_t p_mac_keycode, uint32_t p_modifier_flags, OXTPlatformKeyCode& r_keycode)
{
	if (p_mac_keycode > 0x7f)
		return false;
    
	if (s_mac_keycode_map[p_mac_keycode] == kOXTPlatformKeyCodeUndefined)
		return false;
    
    // PLATFORM-TODO: Shifted keysym handling should be in the engine rather than
    //   here.
    bool t_is_shift;
    t_is_shift = (p_modifier_flags & (NSEventModifierFlagShift | NSEventModifierFlagCapsLock)) != 0;
    if (t_is_shift)
        r_keycode = shift_keysyms[p_mac_keycode];
    else
        r_keycode = keysyms[p_mac_keycode];
    
    /* The keysyms and shift_keysyms arrays don't have entries for everything. If
     * we get 0 here we fall back to the underlying list's entries. This means
     * that modifier keys are correctly handled */
    if (r_keycode == 0)
        r_keycode = s_mac_keycode_map[p_mac_keycode];
    
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTPlatformModifiers OXTMacPlatformMapNSModifiersToModifiers(NSUInteger p_modifiers)
{
	OXTPlatformModifiers t_modifiers;
	t_modifiers = 0;
	
	if ((p_modifiers & NSEventModifierFlagShift) != 0)
		t_modifiers |= kOXTPlatformModifierShift;
	if ((p_modifiers & NSEventModifierFlagOption) != 0)
		t_modifiers |= kOXTPlatformModifierOption;
	
	// COCOA-TODO: Abstract Command/Control switching.
	if ((p_modifiers & NSEventModifierFlagControl) != 0)
		t_modifiers |= kOXTPlatformModifierCommand;
	if ((p_modifiers & NSEventModifierFlagCommand) != 0)
		t_modifiers |= kOXTPlatformModifierControl;
	
	if ((p_modifiers & NSEventModifierFlagCapsLock) != 0)
		t_modifiers |= kOXTPlatformModifierCapsLock;

	return t_modifiers;
}

OXTPlatformModifiers OXTPlatformGetModifiersState(void)
{
	return OXTMacPlatformMapNSModifiersToModifiers([NSEvent modifierFlags]);
}

bool OXTPlatformGetKeyState(OXTPlatformKeyCode*& r_codes, uindex_t& r_code_count)
{
	OXTPlatformKeyCode *t_codes;
	if (!OXTMemoryNewArray(128, t_codes))
		return false;
	
	uindex_t t_code_count;
	t_code_count = 0;
	for(uindex_t i = 0; i < 127; i++)
	{
		if (!CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, i))
			continue;
		
		// (What the key types without Shift, whether Shift is down or not: that is what
		// the keysDown has on this platform.)
		OXTPlatformKeyCode t_code;
        if (OXTMacPlatformMapKeyCode(i, 0, t_code))
			t_codes[t_code_count++] = t_code;
	}
	
	r_codes = t_codes;
	r_code_count = t_code_count;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// The modifier keys as the engine has them: from the last event that said
static OXTPlatformModifiers s_last_modifiers = 0;

void OXTMacPlatformHandleModifiersChanged(OXTPlatformModifiers p_modifiers)
{
	if (s_last_modifiers != p_modifiers)
	{
		s_last_modifiers = p_modifiers;
		OXTPlatformCallbackSendModifiersChanged(p_modifiers);
	}
}

OXTPlatformModifiers OXTMacPlatformGetLastModifiers(void)
{
	return s_last_modifiers;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMacMapNSStringToCodepoint(NSString *p_string, codepoint_t& r_codepoint)
{
	// If the length of the string is zero, do nothing.
	if ([p_string length] == 0)
		return false;
	
	// If it is more than one character then do nothing.
	if ([p_string length] > 2)
		return false;
	
	// If the length of the string is one, its easy.
	if ([p_string length] == 1)
	{
		r_codepoint = [p_string characterAtIndex: 0];
		return true;
	}
	
	// Otherwise check for surrogate pairs.
	unichar t_high, t_low;
	t_high = [p_string characterAtIndex: 0];
	t_low = [p_string characterAtIndex: 1];
	
	// If we don't have a high then a low, do nothing.
	if (!OXTUnicodeCodepointIsHighSurrogate(t_high) ||
		!OXTUnicodeCodepointIsLowSurrogate(t_low))
		return false;
	
	// We have a valid surrogate pair so return its value!
	r_codepoint = OXTStringSurrogatesToCodepoint(t_high, t_low);
	
	return true;
}

bool OXTMacMapCodepointToNSString(codepoint_t p_codepoint, NSString*& r_string)
{
	unichar_t t_chars[2];
	unsigned int t_char_count;
	t_char_count = OXTStringCodepointToSurrogates(p_codepoint, t_chars);
	r_string = [[NSString alloc] initWithCharacters: t_chars length: t_char_count];
	return true;
}

////////////////////////////////////////////////////////////////////////////////

static struct { SEL selector; OXTPlatformTextInputAction action; } s_mac_input_action_map[] =
{
	{ @selector(capitalizeWord:), kOXTPlatformTextInputActionCapitalizeWord },
	{ @selector(changeCaseOfLetter:), kOXTPlatformTextInputActionChangeCaseOfLetter },
	{ @selector(deleteBackward:), kOXTPlatformTextInputActionDeleteBackward },
	{ @selector(deleteBackwardByDecomposingPreviousCharacter:), kOXTPlatformTextInputActionDeleteBackwardByDecomposingPreviousCharacter },
	{ @selector(deleteForward:), kOXTPlatformTextInputActionDeleteForward },
	{ @selector(deleteToBeginningOfLine:), kOXTPlatformTextInputActionDeleteToBeginningOfLine },
	{ @selector(deleteToBeginningOfParagraph:), kOXTPlatformTextInputActionDeleteToBeginningOfParagraph },
	{ @selector(deleteToEndOfLine:), kOXTPlatformTextInputActionDeleteToEndOfLine },
	{ @selector(deleteToEndOfParagraph:), kOXTPlatformTextInputActionDeleteToEndOfParagraph },
	{ @selector(deleteWordBackward:), kOXTPlatformTextInputActionDeleteWordBackward },
	{ @selector(deleteWordForward:), kOXTPlatformTextInputActionDeleteWordForward },
	{ @selector(insertBacktab:), kOXTPlatformTextInputActionInsertBacktab },
	{ @selector(insertContainerBreak:), kOXTPlatformTextInputActionInsertContainerBreak },
	{ @selector(insertLineBreak:), kOXTPlatformTextInputActionInsertLineBreak },
	{ @selector(insertNewline:), kOXTPlatformTextInputActionInsertNewline },
	{ @selector(insertParagraphSeparator:), kOXTPlatformTextInputActionInsertParagraphSeparator },
	{ @selector(insertTab:), kOXTPlatformTextInputActionInsertTab },
	{ @selector(lowercaseWord:), kOXTPlatformTextInputActionLowercaseWord },
	{ @selector(moveBackward:), kOXTPlatformTextInputActionMoveBackward },
	{ @selector(moveBackwardAndModifySelection:), kOXTPlatformTextInputActionMoveBackwardAndModifySelection },
	{ @selector(moveParagraphForwardAndModifySelection:), kOXTPlatformTextInputActionMoveParagraphForwardAndModifySelection },
	{ @selector(moveParagraphBackwardAndModifySelection:), kOXTPlatformTextInputActionMoveParagraphBackwardAndModifySelection },
	{ @selector(moveToBeginningOfDocumentAndModfySelection:), kOXTPlatformTextInputActionMoveToBeginningOfDocumentAndModfySelection },
	{ @selector(moveToEndOfDocumentAndModfySelection:), kOXTPlatformTextInputActionMoveToEndOfDocumentAndModfySelection },
	{ @selector(moveToBeginningOfLineAndModfySelection:), kOXTPlatformTextInputActionMoveToBeginningOfLineAndModfySelection },
	{ @selector(moveToEndOfLineAndModfySelection:), kOXTPlatformTextInputActionMoveToEndOfLineAndModfySelection },
	{ @selector(moveToBeginningOfParagraphAndModfySelection:), kOXTPlatformTextInputActionMoveToBeginningOfParagraphAndModfySelection },
	{ @selector(moveToEndOfParagraphAndModfySelection:), kOXTPlatformTextInputActionMoveToEndOfParagraphAndModfySelection },
	{ @selector(moveToLeftEndOfLine:), kOXTPlatformTextInputActionMoveToLeftEndOfLine },
	{ @selector(moveToLeftEndOfLineAndModfySelection:), kOXTPlatformTextInputActionMoveToLeftEndOfLineAndModfySelection },
	{ @selector(moveToRightEndOfLine:), kOXTPlatformTextInputActionMoveToRightEndOfLine },
	{ @selector(moveToRightEndOfLineAndModfySelection:), kOXTPlatformTextInputActionMoveToRightEndOfLineAndModfySelection },
	{ @selector(moveDown:), kOXTPlatformTextInputActionMoveDown },
	{ @selector(moveDownAndModifySelection:), kOXTPlatformTextInputActionMoveDownAndModifySelection },
	{ @selector(moveForward:), kOXTPlatformTextInputActionMoveForward },
	{ @selector(moveForwardAndModifySelection:), kOXTPlatformTextInputActionMoveForwardAndModifySelection },
	{ @selector(moveLeft:), kOXTPlatformTextInputActionMoveLeft },
	{ @selector(moveLeftAndModifySelection:), kOXTPlatformTextInputActionMoveLeftAndModifySelection },
	{ @selector(moveRight:), kOXTPlatformTextInputActionMoveRight },
	{ @selector(moveRightAndModifySelection:), kOXTPlatformTextInputActionMoveRightAndModifySelection },
	{ @selector(moveToBeginningOfDocument:), kOXTPlatformTextInputActionMoveToBeginningOfDocument },
	{ @selector(moveToBeginningOfLine:), kOXTPlatformTextInputActionMoveToBeginningOfLine },
	{ @selector(moveToBeginningOfParagraph:), kOXTPlatformTextInputActionMoveToBeginningOfParagraph },
	{ @selector(moveToEndOfDocument:), kOXTPlatformTextInputActionMoveToEndOfDocument },
	{ @selector(moveToEndOfLine:), kOXTPlatformTextInputActionMoveToEndOfLine },
	{ @selector(moveToEndOfParagraph:), kOXTPlatformTextInputActionMoveToEndOfParagraph },
	{ @selector(moveUp:), kOXTPlatformTextInputActionMoveUp },
	{ @selector(moveUpAndModifySelection:), kOXTPlatformTextInputActionMoveUpAndModifySelection },
	{ @selector(moveWordBackward:), kOXTPlatformTextInputActionMoveWordBackward },
	{ @selector(moveWordBackwardAndModifySelection:), kOXTPlatformTextInputActionMoveWordBackwardAndModifySelection },
	{ @selector(moveWordForward:), kOXTPlatformTextInputActionMoveWordForward },
	{ @selector(moveWordForwardAndModifySelection:), kOXTPlatformTextInputActionMoveWordForwardAndModifySelection },
	{ @selector(moveWordLeft:), kOXTPlatformTextInputActionMoveWordLeft },
	{ @selector(moveWordLeftAndModifySelection:), kOXTPlatformTextInputActionMoveWordLeftAndModifySelection },
	{ @selector(moveWordRight:), kOXTPlatformTextInputActionMoveWordRight },
	{ @selector(moveWordRightAndModifySelection:), kOXTPlatformTextInputActionMoveWordRightAndModifySelection },
	{ @selector(pageUp:), kOXTPlatformTextInputActionPageUp },
	{ @selector(pageUpAndModifySelection:), kOXTPlatformTextInputActionPageUpAndModifySelection },
	{ @selector(pageDown:), kOXTPlatformTextInputActionPageDown },
	{ @selector(pageDownAndModifySelection:), kOXTPlatformTextInputActionPageDownAndModifySelection },
	{ @selector(scrollToBeginningOfDocument:), kOXTPlatformTextInputActionScrollToBeginningOfDocument },
	{ @selector(scrollToEndOfDocument:), kOXTPlatformTextInputActionScrollToEndOfDocument },
	{ @selector(scrollLineUp:), kOXTPlatformTextInputActionScrollLineUp },
	{ @selector(scrollLineDown:), kOXTPlatformTextInputActionScrollLineDown },
	{ @selector(scrollPageUp:), kOXTPlatformTextInputActionScrollPageUp },
	{ @selector(scrollPageDown:), kOXTPlatformTextInputActionScrollPageDown },
	{ @selector(selectAll:), kOXTPlatformTextInputActionSelectAll },
	{ @selector(selectLine:), kOXTPlatformTextInputActionSelectLine },
	{ @selector(selectParagraph:), kOXTPlatformTextInputActionSelectParagraph },
	{ @selector(selectWord:), kOXTPlatformTextInputActionSelectWord },
	{ @selector(transpose:), kOXTPlatformTextInputActionTranspose },
	{ @selector(transposeWords:), kOXTPlatformTextInputActionTransposeWords },
	{ @selector(uppercaseWord:), kOXTPlatformTextInputActionUppercaseWord },
	{ @selector(yank:), kOXTPlatformTextInputActionYank },
	{ @selector(cut:), kOXTPlatformTextInputActionCut },
	{ @selector(copy:), kOXTPlatformTextInputActionCopy },
	{ @selector(paste:), kOXTPlatformTextInputActionPaste },
	{ @selector(undo:), kOXTPlatformTextInputActionUndo },
	{ @selector(redo:), kOXTPlatformTextInputActionRedo },
	{ @selector(delete:), kOXTPlatformTextInputActionDelete },
};

bool OXTMacMapSelectorToTextInputAction(SEL p_selector, OXTPlatformTextInputAction& r_action)
{
	for(uindex_t i = 0; i < sizeof(s_mac_input_action_map) / sizeof(s_mac_input_action_map[0]); i++)
		if (p_selector == s_mac_input_action_map[i] . selector)
		{
			r_action = s_mac_input_action_map[i] . action;
			return true;
		}
	
	return false;
}

////////////////////////////////////////////////////////////////////////////////

@implementation OXTWindowView (Keyboard)

- (void)flagsChanged: (NSEvent *)event
{
	OXTMacPlatformHandleModifiersChanged(OXTMacPlatformMapNSModifiersToModifiers([event modifierFlags]));

	// OXT-Beyond: with the modifierRawKeys true, a modifier key pressed or
	// let go of alone sends rawKeyDown or rawKeyUp, as on Windows and Linux
	// (richmond62, openxtalk.org). macOS gives no key event for it, only this
	// change of the flags; mac-modifier-keys.h says which key and which way.
	if (OXTInterfaceControlSettings() . modifier_raw_keys)
		[self handleModifierKey: event];
}

- (void)handleModifierKey: (NSEvent *)event
{
	if (OXTMacPlatformApplicationPseudoModalFor() != nil)
		return;

	uint32_t t_key_code;
	OXTMacModifierKeyAction t_action;
	if (!OXTMacModifierKeyFromFlagsChanged([event keyCode], [event modifierFlags], t_key_code, t_action))
		return;

	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;

	if (t_action == kOXTMacModifierKeyDown || t_action == kOXTMacModifierKeyDownUp)
		t_window -> ProcessModifierKey((OXTPlatformKeyCode)t_key_code, true);
	if (t_action == kOXTMacModifierKeyUp || t_action == kOXTMacModifierKeyDownUp)
		t_window -> ProcessModifierKey((OXTPlatformKeyCode)t_key_code, false);
}

// MW-2014-06-25: [[ Bug 12370 ]] Factor out key mapping code so it can be used by both
//   IME and direct key events.
void OXTMacPlatformMapKeyEvent(NSEvent *event, OXTPlatformKeyCode& r_key_code, codepoint_t& r_mapped, codepoint_t& r_unmapped)
{
	// (the engine does not know them all)
	if (!OXTMacPlatformMapKeyCode([event keyCode], [event modifierFlags], r_key_code))
		r_key_code = kOXTPlatformKeyCodeUndefined;
    
    // SN-2014-12-08: [[ Bug 14067 ]] If the key pressed was a numpad key, then we
    // do not produce a mapped char. That will allow a different treatment, as we
    // do not want to use the numeric value of the native char to get the rawKeyDown
    // parameter.
    if (([event modifierFlags] & NSEventModifierFlagNumericPad) != 0)
    {
        // (after an accent that does not go with it, it types the accent as well)
        if (!OXTMacMapNSStringToCodepoint([event characters], r_unmapped) &&
            !OXTMacMapNSStringToCodepoint([event charactersIgnoringModifiers], r_unmapped))
            r_unmapped = 0xffffffffU;
        r_mapped = r_unmapped;
        return;
    }
    
    if (r_key_code > 0xff00 && r_key_code <= 0xffff)
    {
        r_mapped = r_unmapped = 0xffffffffU;
        return;
    }
    
    // MW-2014-07-17: [[ Bug 12747 ]] For reasons currently unknown to me, if Cmd is in the modifier
    //   flags, the characters / charactersIgnoringModifiers fields seem to be inverted.
    if (([event modifierFlags] & NSEventModifierFlagCommand) == 0)
    {
        if (!OXTMacMapNSStringToCodepoint([event characters], r_mapped))
            r_mapped = 0xffffffffU;
        
        if (!OXTMacMapNSStringToCodepoint([event charactersIgnoringModifiers], r_unmapped))
            r_unmapped = 0xffffffffU;
        
        // MW-2014-08-26: [[ Bug 13279 ]] If Ctrl is used, then Space onwards gets mapped to 0 onwards,
        //   so undo this.
        if (([event modifierFlags] & NSEventModifierFlagControl) != 0 &&
            r_mapped < 32)
        {
            r_mapped = r_unmapped;
        }
    }
    else
    {
        if (!OXTMacMapNSStringToCodepoint([event charactersIgnoringModifiers], r_mapped))
            r_mapped = 0xffffffffU;
        
        if (!OXTMacMapNSStringToCodepoint([event characters], r_unmapped))
            r_unmapped = 0xffffffffU;
    }
    
	// The unicode range 0xF700 - 0xF8FF is reserved by the system to indicate
	// keys which have no printable value, but represent an action (such as F11,
	// PageUp etc.). We don't want this mapping as we do it ourselves from the
	// keycode, so if the mapped codepoint is in this range we reset it.
	if (r_mapped >= 0xf700 && r_mapped < 0xf8ff)
		r_mapped = r_unmapped = 0xffffffffU;
	
	// Now, if we have an unmapped codepoint, but no mapped codepoint then we
	// propagate the unmapped codepoint as the mapped codepoint. This is so that
	// dead-keys (when input methods are turned off) propagate an appropriate
	// char (e.g. alt-e generates no mapped codepoint, but we want an e).
	if (r_mapped == 0xffffffffU)
		r_mapped = r_unmapped;
}

- (void)keyDown: (NSEvent *)event
{
	if ([self platformWindow] == nil)
		return;
	
	OXTMacPlatformHandleModifiersChanged(OXTMacPlatformMapNSModifiersToModifiers([event modifierFlags]));
	
    // Make the event key code to a platform keycode and codepoints.
    OXTPlatformKeyCode t_key_code;
    codepoint_t t_mapped_codepoint, t_unmapped_codepoint;
    OXTMacPlatformMapKeyEvent(event, t_key_code, t_mapped_codepoint, t_unmapped_codepoint);
    
    // Notify the host that a keyDown event has been received - this is to work around the
    // issue with IME not playing nice with rawKey messages. Eventually this should work
    // by completely separating rawKey messages from text input messages.
    OXTPlatformCallbackSendRawKeyDown([self platformWindow], t_key_code, t_mapped_codepoint, t_unmapped_codepoint);
    
	if ([self useTextInput])
	{
		// Store the event being processed, if it results in a doCommandBySelector,
		// then dispatch as a key event.
		m_input_method_event = event;
		if ([[self inputContext] handleEvent: event])
		{
			m_input_method_event = nil;
			return;
		}
		m_input_method_event = nil;
	}
	[self handleKeyPress: event isDown: YES];
}

- (void)keyUp: (NSEvent *)event
{
	OXTMacPlatformHandleModifiersChanged(OXTMacPlatformMapNSModifiersToModifiers([event modifierFlags]));
	
    // SN-2014-10-31: [[ Bug 13832 ]] We want the rawKeyUp and keyUp messages to be sent in their due course when
    //  useTextInput is true, since the key messages have been enqueued appropriately
	[self handleKeyPress: event isDown: NO];
}

//////////

- (BOOL)useTextInput
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return NO;
	
	return t_window -> IsTextInputActive();
}

- (void)insertText:(id)aString replacementRange:(NSRange)replacementRange
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	
	// It seems that if replacementRange is NSNotFound then we should
	// take the marked range if any, otherwise take the selected range.
	if (replacementRange . location == NSNotFound)
	{
		OXTRange t_marked_range, t_selected_range;
		OXTPlatformCallbackSendTextInputQueryTextRanges([self platformWindow], t_marked_range, t_selected_range);
		if (t_marked_range . offset != UINDEX_MAX)
			replacementRange = NSMakeRange(t_marked_range . offset, t_marked_range . length);
		else
			replacementRange = NSMakeRange(t_selected_range . offset, t_selected_range . length);
	}
	
	NSString *t_string;
	if ([aString isKindOfClass: [NSAttributedString class]])
		t_string = [aString string];
	else
		t_string = aString;
	
	NSUInteger t_length;
	t_length = [t_string length];
	
	// (What there is no memory for is not typed)
	OXTAutoArray<unichar_t> t_chars;
	if (!t_chars . New(t_length))
		return;
	
	[t_string getCharacters: t_chars . Ptr() range: NSMakeRange(0, t_length)];
	
	// Insert the text replacing the given range and setting the selection after
	// it... (It isn't clear what should - if anything - be selected after insert!).
	OXTPlatformCallbackSendTextInputInsertText(t_window,
											  t_chars . Ptr(), t_length,
											  OXTRangeMake(replacementRange . location, replacementRange . length),
											  OXTRangeMake(replacementRange . location + t_length, 0),
											  false);
	
	// It appears that 'insert' is a commit operation - we've already told the input field to
	// not mark text, so now we just need to tell the input context.
	[[self inputContext] discardMarkedText];
	[[self inputContext] invalidateCharacterCoordinates];
}

- (void)doCommandBySelector:(SEL)aSelector
{
    //OXTLog("doCommandBySelector:", 0);
	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	
	// If the event came about as a result of a keyDown input method event
	// then process the key directly.
	if (m_input_method_event != nil)
	{
		[self handleKeyPress: m_input_method_event isDown: YES];
        // SN-2014-11-03: [[ Bug 13832 ]] keyUp will be called, and the message will have been queued.
//		[self handleKeyPress: m_input_method_event isDown: NO];
        
        // PM-2014-09-15: [[ Bug 13442 ]] Set m_input_method_event to nil to prevent rawKeyDown from firing twice when altKey is down
        m_input_method_event = nil;
	}
	else
	{
		OXTPlatformTextInputAction t_action;
		if (OXTMacMapSelectorToTextInputAction(aSelector, t_action))
		{
			OXTPlatformCallbackSendTextInputAction([self platformWindow], t_action);
			return;
		}
		
		[super doCommandBySelector: aSelector];
	}
}

- (void)setMarkedText:(id)aString selectedRange:(NSRange)newSelection replacementRange:(NSRange)replacementRange
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	
	// It seems that if replacementRange is NSNotFound then we should
	// take the marked range if any, otherwise take the selected range.
	if (replacementRange . location == NSNotFound)
	{
		OXTRange t_marked_range, t_selected_range;
		OXTPlatformCallbackSendTextInputQueryTextRanges(t_window, t_marked_range, t_selected_range);
		if (t_marked_range . offset != UINDEX_MAX)
			replacementRange = NSMakeRange(t_marked_range . offset, t_marked_range . length);
		else
			replacementRange = NSMakeRange(t_selected_range . offset, t_selected_range . length);
	}
	
	NSString *t_string;
	if ([aString isKindOfClass: [NSAttributedString class]])
		t_string = [aString string];
	else
		t_string = aString;
	
	NSUInteger t_length;
	t_length = [t_string length];
	
	// (What there is no memory for is not typed)
	OXTAutoArray<unichar_t> t_chars;
	if (!t_chars . New(t_length))
		return;
	
	[t_string getCharacters: t_chars . Ptr() range: NSMakeRange(0, t_length)];

	OXTPlatformCallbackSendTextInputInsertText(t_window,
											  t_chars . Ptr(), t_length,
											  OXTRangeMake(replacementRange . location, replacementRange . length),
											  OXTRangeMake(replacementRange . location + newSelection . location, newSelection . length),
											  true);

	// If the operation had a zero length string, it means remove markedText
	// (it seems!).
	if (t_length == 0)
		[[self inputContext] discardMarkedText];
	
	// We've inserted something, so tell the context to invalidate its caches.
	[[self inputContext] invalidateCharacterCoordinates];
}

- (void)unmarkText
{
    //OXTLog("unmarkText", 0);
	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	
	// This is the 'commit' operation, any marked text currently in the buffer should be accepted.
	// We do this by inserting an empty string, leaving the current selection untouched.
	// OXT-Beyond: the nil is how OXTPlatformHandleTextInputInsertText (desktop-keyboard.cpp) tells a
	// commit from an insert; it used to read the first of these no characters, and crashed.

	OXTRange t_marked_range, t_selected_range;
	OXTPlatformCallbackSendTextInputQueryTextRanges(t_window, t_marked_range, t_selected_range);
	
	OXTPlatformCallbackSendTextInputInsertText(t_window, nil, 0, OXTRangeMake(0, 0), t_selected_range, false);
	
	[[self inputContext] discardMarkedText];
}

- (NSRange)selectedRange
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return NSMakeRange(NSNotFound, 0);
	
	OXTRange t_marked_range, t_selected_range;
	OXTPlatformCallbackSendTextInputQueryTextRanges(t_window, t_marked_range, t_selected_range);
    //OXTLog("selectedRange() = (%d, %d)", t_selected_range . offset, t_selected_range . length);
	return NSMakeRange(t_selected_range . offset, t_selected_range . length);
}

- (NSRange)markedRange
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return NSMakeRange(NSNotFound, 0);
	
	OXTRange t_marked_range, t_selected_range;
	OXTPlatformCallbackSendTextInputQueryTextRanges(t_window, t_marked_range, t_selected_range);
    //OXTLog("markedRange() = (%d, %d)", t_marked_range . offset, t_marked_range . length);
	return NSMakeRange(t_marked_range . offset, t_marked_range . length);
}

- (BOOL)hasMarkedText
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return NO;
	
	OXTRange t_marked_range, t_selected_range;
	OXTPlatformCallbackSendTextInputQueryTextRanges(t_window, t_marked_range, t_selected_range);
    //OXTLog("hasMarkedText() = %d", t_marked_range . offset != UINDEX_MAX);
	return t_marked_range . offset != UINDEX_MAX;
}

- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)aRange actualRange:(NSRangePointer)actualRange
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return nil;
	
	// (the text is ours, or there is none)
	OXTAutoMallocPointer<unichar_t> t_chars;
	uindex_t t_char_count;
	OXTRange t_actual_range;
	OXTPlatformCallbackSendTextInputQueryText(t_window,
											 OXTRangeMake(aRange . location, aRange . length),
											 &t_chars, t_char_count,
											 t_actual_range);
	if (!t_chars)
		return nil;
	
	NSString *t_string;
	NSAttributedString *t_attr_string;
	t_string = [[NSString alloc] initWithCharacters: *t_chars length: t_char_count];
	t_attr_string = [[[NSAttributedString alloc] initWithString: t_string] autorelease];
	[t_string release];
	
	if (actualRange != nil)
		*actualRange = NSMakeRange(t_actual_range . offset, t_actual_range . length);
	
	return t_attr_string;
}

- (NSArray*)validAttributesForMarkedText
{
    //OXTLog("validAttributesForMarkedText() = []", nil);
	return [NSArray array];
}

- (NSRect)firstRectForCharacterRange:(NSRange)aRange actualRange:(NSRangePointer)actualRange
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return NSZeroRect;
	
	OXTRange t_actual_range;
	OXTRectangle t_rect;
	OXTPlatformCallbackSendTextInputQueryTextRect(t_window,
												 OXTRangeMake(aRange . location, aRange . length),
												 t_rect,
												 t_actual_range);
	
	NSRect t_ns_rect;
	t_ns_rect = [self mapOXTRectangleToNSRect: t_rect];
	
	if (actualRange != nil)
		*actualRange = NSMakeRange(t_actual_range . offset, t_actual_range . length);
	
    //OXTLog("firstRectForCharacterRange(%d, %d -> %d, %d) = [%d, %d, %d, %d]", aRange . location, aRange . length, t_actual_range . offset, t_actual_range . length, t_rect . x, t_rect . y, t_rect . width, t_rect . height);
	
	t_ns_rect . origin = [[self window] convertPointToScreen: t_ns_rect . origin];
	
	return t_ns_rect;
}

- (NSUInteger)characterIndexForPoint:(NSPoint)aPoint
{
	aPoint = [[self window] convertPointFromScreen: aPoint];
	
	OXTPoint t_location;
	t_location = [self mapNSPointToOXTPoint: aPoint];
	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return 0;
	
	uindex_t t_index;
	OXTPlatformCallbackSendTextInputQueryTextIndex(t_window, t_location, t_index);
	
    //OXTLog("characterIndexForPoint(%d, %d) = %d", t_location . x, t_location . y, t_index);
	
	return t_index;
}

//////////

// MW-2014-08-06: [[ Bug 13114 ]] It seems Cmd+Ctrl+Arrow by-passes the input system and various
//   other mechanisms for no apparant reason. Therefore if we get these selectors we dispatch
//   directly.
- (void)synthesizeKeyPress: (uint32_t)p_key_code
{
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
    
    t_window -> ProcessKeyDown(p_key_code, 0xffffffffU, 0xffffffffU);
    t_window -> ProcessKeyUp(p_key_code, 0xffffffffU, 0xffffffffU);
}

- (void)moveLeft:(id)sender
{
    [self synthesizeKeyPress: 0xff51];
}

- (void)moveRight:(id)sender
{
    [self synthesizeKeyPress: 0xff53];
}

- (void)moveUp:(id)sender
{
    [self synthesizeKeyPress: 0xff52];
}

- (void)moveDown:(id)sender
{
    [self synthesizeKeyPress: 0xff54];
}

//////////

- (void)handleKeyPress: (NSEvent *)event isDown: (BOOL)pressed
{
	OXTPlatformKeyCode t_key_code;
	codepoint_t t_mapped_codepoint;
	codepoint_t t_unmapped_codepoint;
    OXTMacPlatformMapKeyEvent(event, t_key_code, t_mapped_codepoint, t_unmapped_codepoint);
    
	// Finally we process.
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	
	if (pressed)
		t_window -> ProcessKeyDown(t_key_code, t_mapped_codepoint, t_unmapped_codepoint);
	else
		t_window -> ProcessKeyUp(t_key_code, t_mapped_codepoint, t_unmapped_codepoint);
}

@end

////////////////////////////////////////////////////////////////////////////////
