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

#include <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>

#include "foundation.h"
#include "foundation-objc.h"
#include "typedefs.h"
#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"

////////////////////////////////////////////////////////////////////////////////

// What the Mac itself says and does for the engine: its settings and its appearance, the
// Finder, and a dialog with a message. It needs nothing of the engine's windows.

// Whether the system is set to Dark, read afresh
bool OXTMacPlatformSystemStyleIsDark(void);

////////////////////////////////////////////////////////////////////////////////

OXTPlatformAutoreleasePool::OXTPlatformAutoreleasePool(void)
	: m_pool([[NSAutoreleasePool alloc] init])
{
}

OXTPlatformAutoreleasePool::~OXTPlatformAutoreleasePool(void)
{
	[(NSAutoreleasePool *)m_pool release];
}

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformGetSystemProperty(OXTPlatformSystemProperty p_property, OXTPlatformPropertyType p_type, void *r_value)
{
	// (a colour is asked for with each object that is drawn)
	OXTPlatformAutoreleasePool t_lent;
	
	switch(p_property)
	{
		case kOXTPlatformSystemPropertyDoubleClickInterval:
            // Get the double-click interval, in milliseconds
            *(uint16_t *)r_value = uint16_t([NSEvent doubleClickInterval] * 1000.0);
			break;
			
		case kOXTPlatformSystemPropertyCaretBlinkInterval:
        {
            // Query the user's settings for the cursor blink rate
            NSInteger t_rate_ms = [[NSUserDefaults standardUserDefaults] integerForKey:@"NSTextInsertionPointBlinkPeriod"];
            
            // If the query failed, use the standard value (this seems to be
            // 567ms on OSX, not that this is documented anywhere).
            if (t_rate_ms == 0)
                t_rate_ms = 567;
            
            *(uint16_t *)r_value = uint16_t(t_rate_ms);
			break;
        }
			
		case kOXTPlatformSystemPropertyHiliteColor:
		{
            NSColor *t_color;
            t_color = [[NSColor selectedTextBackgroundColor] colorUsingColorSpace: [NSColorSpace genericRGBColorSpace]];
			((OXTColor *)r_value) -> red = [t_color redComponent] * 65535;
			((OXTColor *)r_value) -> green = [t_color greenComponent] * 65535;
			((OXTColor *)r_value) -> blue = [t_color blueComponent] * 65535;
		}
		break;
			
		case kOXTPlatformSystemPropertyAccentColor:
		{
			//-- tperry 18th October 2025
			// Get the actual system accent color from NSColor
			if (@available(macOS 10.14, *))
			{
				NSColor *t_accent = [NSColor controlAccentColor];
				// Convert to RGB color space
				NSColor *t_rgb = [t_accent colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
				if (t_rgb != nil)
				{
					((OXTColor *)r_value) -> red = [t_rgb redComponent] * 65535;
					((OXTColor *)r_value) -> green = [t_rgb greenComponent] * 65535;
					((OXTColor *)r_value) -> blue = [t_rgb blueComponent] * 65535;
				}
				else
				{
					// Fallback to blue if conversion fails
					((OXTColor *)r_value) -> red = 0x0000;
					((OXTColor *)r_value) -> green = 0x0000;
					((OXTColor *)r_value) -> blue = 0x8080;
				}
			}
			else
			{
				// Pre-Mojave: always blue
				((OXTColor *)r_value) -> red = 0x0000;
				((OXTColor *)r_value) -> green = 0x0000;
				((OXTColor *)r_value) -> blue = 0x8080;
			}
		}
			break;
			
		case kOXTPlatformSystemPropertyMaximumCursorSize:
			*(int32_t *)r_value = 256;
			break;
		
		case kOXTPlatformSystemPropertyCursorImageSupport:
			*(OXTPlatformCursorImageSupport *)r_value = kOXTPlatformCursorImageSupportAlpha; 
			break;
			
        case kOXTPlatformSystemPropertyVolume:
            OXTMacPlatformGetGlobalVolume(*(double *)r_value);
            break;
		
		case kOXTPlatformSystemPropertySystemAppearance:
		{
			// OXT-Beyond: all 32 bits, as the caller asks for an Int32 (an
			// OXTSystemAppearance, desktop-dc.cpp) and Windows writes one.
			// With 16 the other 16 were whatever the caller's stack held,
			// so the systemAppearance could come back empty, and the
			// Tools palette's modern look took its light colours in the
			// dark appearance (CI's IDE tour on Apple silicon)
			// (light while a page is printed: OXTPlatformForceLightAppearance)
			if (OXTPlatformLightAppearanceIsForced() || !OXTMacPlatformSystemStyleIsDark())
			{
				*(int32_t *)r_value = kOXTPlatformSystemAppearanceLight;
			}
			else
			{
				*(int32_t *)r_value = kOXTPlatformSystemAppearanceDark;
			}
		}
			break;
		default:
			assert(false);
			break;
	}
}

void OXTPlatformSetSystemProperty(OXTPlatformSystemProperty p_property, OXTPlatformPropertyType p_type, void *p_value)
{
    switch(p_property)
    {
        case kOXTPlatformSystemPropertyVolume:
            OXTMacPlatformSetGlobalVolume(*(double *)p_value);
            break;
        
        default:
            assert(false);
            break;
    }
}

// OXT-Beyond: true while a page is printed (OXTPrinter::DoPrint)
static bool s_light_appearance_forced = false;

//-- tperry 11th October 2025
// Helper function to check if system is in dark mode
// tperry 7-12-2025 -- Fixed to use effectiveAppearance instead of NSUserDefaults
// NSUserDefaults is cached and doesn't update when appearance changes at runtime
static bool OXTMacPlatformAppAppearanceIsDark(void)
{
	// (each object that is drawn asks this, and the list of names would stay with the handler
	// that has it drawn)
	OXTPlatformAutoreleasePool t_lent;
	
	if (@available(macOS 10.14, *))
	{
		NSAppearance *t_appearance = [NSApp effectiveAppearance];
		NSString *t_name = [t_appearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua, NSAppearanceNameDarkAqua]];
		return [t_name isEqualToString:NSAppearanceNameDarkAqua];
	}
	
	// Fallback for older macOS versions
	return OXTMacPlatformSystemStyleIsDark();
}

// OXT-Beyond: a page that is printed is drawn in the light appearance. All
// that asks whether the appearance is dark is told it is not, and the system's
// colours are resolved in the light one (OXTPlatformGetControlThemePropColor,
// mac-theme.mm). Before, each part of a card that was drawn light on a page
// said so itself: the card and the bezels of buttons did, words and fields
// did not, so that a page printed in the dark appearance had the dark one's
// white words on its white card
bool OXTPlatformForceLightAppearance(bool p_force)
{
	bool t_was_forced = s_light_appearance_forced;
	s_light_appearance_forced = p_force;
	return t_was_forced;
}

bool OXTPlatformLightAppearanceIsForced(void)
{
	return s_light_appearance_forced && OXTMacPlatformAppAppearanceIsDark();
}

bool OXTPlatformGetSystemAppearanceIsDark(void)
{
	return !s_light_appearance_forced && OXTMacPlatformAppAppearanceIsDark();
}

// OXT-Beyond: whether the system is set to Dark (System Settings >
// Appearance), read afresh each time. NSUserDefaults keeps the global
// domain's AppleInterfaceStyle in a cache that cfprefsd updates some time
// after the switch, so when AppleInterfaceThemeChangedNotification arrived
// the cache could still hold the old style: the windows and NSApp were set
// to the appearance being left, NSApp's effectiveAppearance (pinned by
// that) and the systemAppearance stayed on it, and the next switch
// seemed to do nothing (bwmilby, openxtalk.org p=25665, p=25668). The
// argument domain (a launch with -AppleInterfaceStyle Dark) still wins, as
// it did through NSUserDefaults.
bool OXTMacPlatformSystemStyleIsDark(void)
{
	NSString *t_style = nil;
	NSDictionary *t_arguments = [[NSUserDefaults standardUserDefaults] volatileDomainForName: NSArgumentDomain];
	id t_argument = [t_arguments objectForKey: @"AppleInterfaceStyle"];
	if ([t_argument isKindOfClass: [NSString class]])
		t_style = t_argument;
	CFPropertyListRef t_value = NULL;
	if (t_style == nil)
	{
		CFPreferencesAppSynchronize(kCFPreferencesAnyApplication);
		t_value = CFPreferencesCopyAppValue(CFSTR("AppleInterfaceStyle"), kCFPreferencesAnyApplication);
		if (t_value != NULL && CFGetTypeID(t_value) == CFStringGetTypeID())
			t_style = (NSString *)t_value;
	}
	bool t_dark = (t_style != nil && [t_style isEqualToString: @"Dark"]);
	if (t_value != NULL)
		CFRelease(t_value);
	return t_dark;
}

////////////////////////////////////////////////////////////////////////////////

// The mouse may be over another window when a dialog has gone
static void (*s_after_message_dialog)(void) = nullptr;

void OXTMacPlatformAfterMessageDialog(void (*p_callback)(void))
{
	s_after_message_dialog = p_callback;
}

void OXTMacPlatformShowMessageDialog(OXTStringRef p_title,
                                    OXTStringRef p_message)
{
    NSAlert *t_alert = [[NSAlert alloc] init];
    [t_alert addButtonWithTitle:@"OK"];
    [t_alert setMessageText: OXTStringConvertToAutoreleasedNSString(p_title)];
    [t_alert setInformativeText: OXTStringConvertToAutoreleasedNSString(p_message)];
    [t_alert setAlertStyle:NSAlertStyleInformational];
    [t_alert runModal];
    [t_alert release];

    // [[ Bug 525 ]] Resync the mouse window after the modal alert closes.
    if (s_after_message_dialog != nullptr)
        s_after_message_dialog();
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: "move file <path> to trash" and "show <path> in finder", for
// OXTMacDesktop's MoveToTrash and RevealInFileManager (dskmac.cpp). From
// HyperXTalk (Emily-Elizabeth Howard, #538 and #539): the Finder's own Move
// to Trash, which can be put back from the Trash, and its reveal, which
// opens the folder that holds the file with the file selected

bool OXTMacPlatformMoveToTrash(OXTStringRef p_path)
{
    NSAutoreleasePool *t_pool = [[NSAutoreleasePool alloc] init];
    NSURL *t_url = [NSURL fileURLWithPath: OXTStringConvertToAutoreleasedNSString(p_path)];
    NSError *t_error = nil;
    bool t_moved = t_url != nil &&
        [[NSFileManager defaultManager] trashItemAtURL: t_url resultingItemURL: nil error: &t_error];
    [t_pool release];
    return t_moved;
}

bool OXTMacPlatformRevealInFinder(OXTStringRef p_path)
{
    NSAutoreleasePool *t_pool = [[NSAutoreleasePool alloc] init];
    NSURL *t_url = [NSURL fileURLWithPath: OXTStringConvertToAutoreleasedNSString(p_path)];
    bool t_shown = false;
    if (t_url != nil)
    {
        [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs: [NSArray arrayWithObject: t_url]];
        t_shown = true;
    }
    [t_pool release];
    return t_shown;
}

////////////////////////////////////////////////////////////////////////////////
