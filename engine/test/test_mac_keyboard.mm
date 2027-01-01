/* Copyright (C) 2026 OXT-Beyond contributors.
 
 This file is part of OXT-Beyond.
 
 OXT-Beyond is free software; you can redistribute it and/or modify it under
 the terms of the GNU General Public License v3 as published by the Free
 Software Foundation.
 
 OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
 WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 details.
 
 You should have received a copy of the GNU General Public License
 along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "gtest/gtest.h"

#include "prefix.h"

// (the engine of a server has no windows, and with that no keyboard)
#if defined(TARGET_PLATFORM_MACOS_X) && !defined(MODE_SERVER)

#include <Cocoa/Cocoa.h>
#include <CoreServices/CoreServices.h>

#include "globdefs.h"

#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

////////////////////////////////////////////////////////////////////////////////

// What the Mac's key events are to the engine. What scripts get for them is for
// tools/ci/input_check.py, with real keys.

namespace
{

// What stands for no character at all
const codepoint_t kNoCharacter = 0xffffffffU;

// The Mac's numbers of some keys
const unsigned short kKeyOfV = 0x09;
const unsigned short kKeyOfKeypad7 = 0x59;
const unsigned short kKeyOfF1 = 0x7a;
const unsigned short kKeyOfTheMenu = 0x6e;
const unsigned short kKeyOfNothing = 0x6c;

struct Key
{
	OXTPlatformKeyCode code;
	codepoint_t mapped;
	codepoint_t unmapped;
};

// What the engine takes a key for
Key KeyOf(unsigned short p_key, NSString *p_characters, NSString *p_without_modifiers, NSUInteger p_modifiers = 0)
{
	// (something that no key gives, for what is not set)
	Key t_key = {0x12345678, 0x12345678, 0x12345678};
	OXTMacPlatformMapKeyEvent([NSEvent keyEventWithType:NSEventTypeKeyDown
											   location:NSZeroPoint
										  modifierFlags:p_modifiers
											  timestamp:0
										   windowNumber:0
												context:nil
											 characters:p_characters
							charactersIgnoringModifiers:p_without_modifiers
											  isARepeat:NO
												keyCode:p_key],
							 t_key.code, t_key.mapped, t_key.unmapped);
	return t_key;
}

} // namespace

TEST(mac_keyboard, a_string_as_one_character)
//
// A character beyond 16 bits is one character too.
//
{
	@autoreleasepool
	{
		codepoint_t t_codepoint = 0;
		EXPECT_TRUE(OXTMacMapNSStringToCodepoint(@"a", t_codepoint));
		EXPECT_EQ((codepoint_t)'a', t_codepoint);
		EXPECT_TRUE(OXTMacMapNSStringToCodepoint(@"\u20ac", t_codepoint));
		EXPECT_EQ(0x20acU, t_codepoint);
		EXPECT_TRUE(OXTMacMapNSStringToCodepoint(@"\U0001f600", t_codepoint));
		EXPECT_EQ(0x1f600U, t_codepoint);
		EXPECT_TRUE(OXTMacMapNSStringToCodepoint(@"\U0010ffff", t_codepoint));
		EXPECT_EQ(0x10ffffU, t_codepoint);

		EXPECT_FALSE(OXTMacMapNSStringToCodepoint(@"", t_codepoint));
		EXPECT_FALSE(OXTMacMapNSStringToCodepoint(@"\u00b47", t_codepoint));
		EXPECT_FALSE(OXTMacMapNSStringToCodepoint(@"abc", t_codepoint));
	}
}

TEST(mac_keyboard, a_character_as_a_string)
{
	@autoreleasepool
	{
		const codepoint_t kCodepoints[] = {'a', 0xe9, 0x20ac, 0xffff, 0x10000, 0x1f600, 0x10ffff};
		for (codepoint_t t_codepoint : kCodepoints)
		{
			SCOPED_TRACE(t_codepoint);

			NSString *t_string = nil;
			ASSERT_TRUE(OXTMacMapCodepointToNSString(t_codepoint, t_string));
			EXPECT_EQ(t_codepoint < 0x10000 ? 1U : 2U, [t_string length]);

			codepoint_t t_again = 0;
			EXPECT_TRUE(OXTMacMapNSStringToCodepoint(t_string, t_again));
			EXPECT_EQ(t_codepoint, t_again);
			[t_string release];
		}
	}
}

TEST(mac_keyboard, a_letter)
{
	@autoreleasepool
	{
		Key t_key = KeyOf(kKeyOfV, @"v", @"v");
		EXPECT_EQ((codepoint_t)'v', t_key.mapped);
		EXPECT_EQ((codepoint_t)'v', t_key.unmapped);

		// with Command as well
		t_key = KeyOf(kKeyOfV, @"v", @"v", NSEventModifierFlagCommand);
		EXPECT_EQ((codepoint_t)'v', t_key.mapped);
		EXPECT_EQ((codepoint_t)'v', t_key.unmapped);

		// Control makes it a character that means nothing here
		t_key = KeyOf(kKeyOfV, @"\x16", @"v", NSEventModifierFlagControl);
		EXPECT_EQ((codepoint_t)'v', t_key.mapped);
		EXPECT_EQ((codepoint_t)'v', t_key.unmapped);
	}
}

TEST(mac_keyboard, a_key_that_types_a_character_beyond_16_bits)
{
	@autoreleasepool
	{
		Key t_key = KeyOf(kKeyOfV, @"\U0001f600", @"\U0001f600");
		EXPECT_EQ(0x1f600U, t_key.mapped);
		EXPECT_EQ(0x1f600U, t_key.unmapped);
	}
}

TEST(mac_keyboard, a_key_of_the_keypad)
//
// After an accent that does not go with a digit, the key types them both: it is
// still the key of the digit, not whatever was in memory.
//
{
	@autoreleasepool
	{
		Key t_key = KeyOf(kKeyOfKeypad7, @"7", @"7", NSEventModifierFlagNumericPad);
		OXTPlatformKeyCode t_code = t_key.code;
		EXPECT_EQ((codepoint_t)'7', t_key.mapped);
		EXPECT_EQ((codepoint_t)'7', t_key.unmapped);

		t_key = KeyOf(kKeyOfKeypad7, @"\u00b47", @"7", NSEventModifierFlagNumericPad);
		EXPECT_EQ(t_code, t_key.code);
		EXPECT_EQ((codepoint_t)'7', t_key.mapped);
		EXPECT_EQ((codepoint_t)'7', t_key.unmapped);

		t_key = KeyOf(kKeyOfKeypad7, @"", @"", NSEventModifierFlagNumericPad);
		EXPECT_EQ(t_code, t_key.code);
		EXPECT_EQ(kNoCharacter, t_key.mapped);
		EXPECT_EQ(kNoCharacter, t_key.unmapped);
	}
}

TEST(mac_keyboard, a_key_without_a_character)
//
// AppKit has characters of its own for these.
//
{
	@autoreleasepool
	{
		Key t_key = KeyOf(kKeyOfF1, @"\uf704", @"\uf704", NSEventModifierFlagFunction);
		EXPECT_EQ((OXTPlatformKeyCode)kOXTPlatformKeyCodeF1, t_key.code);
		EXPECT_EQ(kNoCharacter, t_key.mapped);
		EXPECT_EQ(kNoCharacter, t_key.unmapped);
	}
}

TEST(mac_keyboard, the_key_for_a_menu)
//
// Keyboards for other computers have it. macOS has a character for it that nobody
// wants in a text.
//
{
	@autoreleasepool
	{
		Key t_key = KeyOf(kKeyOfTheMenu, @"\x10", @"\x10");
		EXPECT_EQ((OXTPlatformKeyCode)kOXTPlatformKeyCodeMenu, t_key.code);
		EXPECT_EQ(kNoCharacter, t_key.mapped);
		EXPECT_EQ(kNoCharacter, t_key.unmapped);
	}
}

TEST(mac_keyboard, a_key_that_the_engine_does_not_know)
{
	@autoreleasepool
	{
		for (unsigned short t_number : {kKeyOfNothing, (unsigned short)0x80, (unsigned short)0xffff})
		{
			SCOPED_TRACE(t_number);

			Key t_key = KeyOf(t_number, @"\uf735", @"\uf735", NSEventModifierFlagFunction);
			EXPECT_EQ((OXTPlatformKeyCode)kOXTPlatformKeyCodeUndefined, t_key.code);
			EXPECT_EQ(kNoCharacter, t_key.mapped);
			EXPECT_EQ(kNoCharacter, t_key.unmapped);
		}
	}
}

#endif
