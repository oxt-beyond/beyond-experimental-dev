/* Copyright (C) 2015 LiveCode Ltd.
 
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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */


#include "platform.h"

#include "osxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtstring.h"
#include "globals.h"
#include "interface-settings.h"
#include "oxttheme.h"
#include "util.h"
#include "object.h"
#include "stack.h"
#include "font.h"

#import <AppKit/NSColor.h>
#import <AppKit/NSColorSpace.h>
#import <AppKit/NSAppearance.h>
#import <AppKit/NSApplication.h>
#import <AppKit/NSFont.h>
#import <AppKit/NSImageRep.h>
#import <CoreText/CoreText.h>

// The system has this colour, but its headers do not name it
@interface NSColor (OXTToolTipColor)

+ (NSColor *)toolTipColor;

@end

// Returns the name of the legacy font
static NSString* get_legacy_font_name()
{
    if (OXTOSVersionGetCurrent() < OXTOSVersionMake(10,10,0))
        return @"Lucida Grande";
    if (OXTOSVersionGetCurrent() > OXTOSVersionMake(10,11,0))
        return @"San Francisco";
    else
        return @"Helvetica Neue";
}

// Returns the correct font for a control of the given type
static NSFont* font_for_control(OXTPlatformControlType p_type, OXTPlatformControlState p_state, OXTNameRef* r_name = nil)
{
    // Always return the same font regardless of control type in legacy mode
    if (p_state & kOXTPlatformControlStateCompatibility)
    {
        static NSFont* s_legacy_font = nil;
        if (nil == s_legacy_font)
            s_legacy_font = [[NSFont fontWithName:get_legacy_font_name() size:11] retain];
        if (nil == s_legacy_font)
            s_legacy_font = [[NSFont systemFontOfSize:11] retain];

        OXTAssert(nil != s_legacy_font);

        if (r_name)
            *r_name = nil;
        return s_legacy_font;
    }
    
    switch (p_type)
    {
        case kOXTPlatformControlTypeRichText:
        {
            static NSFont* s_user_font = [[NSFont userFontOfSize:-1.0] retain];
            if (r_name)
                *r_name = OXTValueRetain(OXTN_font_usertext);
            return s_user_font;
        }
            
        case kOXTPlatformControlTypeMenu:
        case kOXTPlatformControlTypeMenuItem:
        case kOXTPlatformControlTypePopupMenu:
        case kOXTPlatformControlTypeOptionMenu:
        case kOXTPlatformControlTypePulldownMenu:
        {
            static NSFont* s_menu_font = [[NSFont menuFontOfSize:-1.0] retain];
            if (r_name)
                *r_name = OXTValueRetain(OXTN_font_menutext);
            return s_menu_font;
        }
            
        case kOXTPlatformControlTypeInputField:
        case kOXTPlatformControlTypeComboBox:
        {
            static NSFont* s_content_font = [[NSFont controlContentFontOfSize:-1.0] retain];
            if (r_name)
                *r_name = OXTValueRetain(OXTN_font_content);
            return s_content_font;
        }
            
        case kOXTPlatformControlTypeButton:
        case kOXTPlatformControlTypeCheckbox:
        case kOXTPlatformControlTypeLabel:
        case kOXTPlatformControlTypeRadioButton:
        case kOXTPlatformControlTypeList:
        case kOXTPlatformControlTypeMessageBox:
        case kOXTPlatformControlTypeTabButton:
        case kOXTPlatformControlTypeTabPane:
        {
            static NSFont* s_message_font = [[NSFont messageFontOfSize:-1.0] retain];
            if (r_name)
                *r_name = OXTValueRetain(OXTN_font_message);
            return s_message_font;
        }
            
        case kOXTPlatformControlTypeTooltip:
        {
            static NSFont* s_tooltip_font = [[NSFont toolTipsFontOfSize:-1.0] retain];
            if (r_name)
                *r_name = OXTValueRetain(OXTN_font_tooltip);
            return s_tooltip_font;
        }
            
        default:
        {
            static NSFont* s_system_font = [[NSFont systemFontOfSize:[NSFont systemFontSize]] retain];
            if (r_name)
                *r_name = OXTValueRetain(OXTN_font_system);
            return s_system_font;
        }
    }
}


bool OXTPlatformGetControlThemePropInteger(OXTPlatformControlType p_type, OXTPlatformControlPart p_part, OXTPlatformControlState p_state, OXTPlatformThemeProperty p_which, int& r_int)
{
    bool t_found;
    t_found = false;
    
    switch (p_which)
    {
        case kOXTPlatformThemePropertyTextSize:
        {
            // If in backwards-compatibility mode, all text is size 11
            if (p_state & kOXTPlatformControlStateCompatibility)
                r_int = 11;
            else
                return [font_for_control(p_type, p_state) pointSize];
        }
        
        // Property is not known
        default:
            break;
    }
    
    return t_found;
}

// The appearance that the system's colours are taken in: the app's, or the light one. The
// server's engine has no app, and so no appearance, and every colour was black there.
static NSAppearance *OXTMacThemeGetColorAppearance(bool p_light)
{
    NSAppearance *t_appearance = p_light ? nil : [NSApp effectiveAppearance];
    return t_appearance != nil ? t_appearance : [NSAppearance appearanceNamed: NSAppearanceNameAqua];
}

// OXT-Beyond: [NSColor windowBackgroundColor] as a plain RGB colour, as the
// app's appearance (light or dark) shows it, or nil. It is a dynamic colour,
// which a conversion outside a drawing appearance may not resolve, so it is
// converted inside one.
static NSColor *OXTMacResolveWindowBackgroundColor(void)
{
    __block NSColor *t_resolved = nil;
    if (@available(macOS 11.0, *))
    {
        [OXTMacThemeGetColorAppearance(false) performAsCurrentDrawingAppearance:^{
            t_resolved = [[[NSColor windowBackgroundColor] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]] retain];
        }];
        [t_resolved autorelease];
    }
    else if (@available(macOS 10.14, *))
    {
        NSAppearance *t_old = [NSAppearance currentAppearance];
        [NSAppearance setCurrentAppearance:[NSApp effectiveAppearance]];
        t_resolved = [[NSColor windowBackgroundColor] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
        [NSAppearance setCurrentAppearance:t_old];
    }
    else
        t_resolved = [[NSColor windowBackgroundColor] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
    return t_resolved;
}

// (mac-system.mm: NSApp's effectiveAppearance is dark.) The server engine
// compiles this file too but has no app, nor mac-system.mm: its stacks are
// never in the dark appearance
#ifdef _SERVER
static bool OXTPlatformGetSystemAppearanceIsDark(void)
{
    return false;
}
// (nor does it draw a page in another appearance: platform.h)
bool OXTPlatformLightAppearanceIsForced(void)
{
    return false;
}
#else
extern bool OXTPlatformGetSystemAppearanceIsDark(void);
#endif

// OXT-Beyond: p_color, a system colour, as calibrated RGB as the app's
// appearance (light or dark) shows it now, or nil. A system colour is
// dynamic: converted outside a drawing appearance it took whichever
// appearance the main thread last drew in, so a script reading the
// effective colours of a stack or card after a switch between light and
// dark got the old ones, or some of each (bwmilby, openxtalk.org p=25665,
// p=25668). NSApp's effectiveAppearance is the system's, set afresh on
// every switch (OXTMacPlatformUpdateAllWindowAppearances) before the stacks
// are drawn again and systemAppearanceChanged is sent; every window is set
// to it too, so a colour is drawn as it is read.
// With p_light, as the light appearance shows it (a stack or card printed
// in the dark appearance: kOXTPlatformControlStateLightAppearance).
static NSColor *OXTMacThemeResolveColor(NSColor *p_color, bool p_light)
{
    __block NSColor *t_resolved = nil;
    if (@available(macOS 11.0, *))
    {
        [OXTMacThemeGetColorAppearance(p_light) performAsCurrentDrawingAppearance:^{
            t_resolved = [[p_color colorUsingColorSpace: [NSColorSpace genericRGBColorSpace]] retain];
        }];
        [t_resolved autorelease];
    }
    else if (@available(macOS 10.14, *))
    {
        NSAppearance *t_old = [NSAppearance currentAppearance];
        [NSAppearance setCurrentAppearance:p_light ? [NSAppearance appearanceNamed: NSAppearanceNameAqua] : [NSApp effectiveAppearance]];
        t_resolved = [p_color colorUsingColorSpace: [NSColorSpace genericRGBColorSpace]];
        [NSAppearance setCurrentAppearance:t_old];
    }
    else
        t_resolved = [p_color colorUsingColorSpace: [NSColorSpace genericRGBColorSpace]];
    return t_resolved;
}

// OXT-Beyond: four colours stay that Apple wants nobody to use any more
// (selectedMenuItemColor, controlShadowColor, controlHighlightColor and
// controlLightHighlightColor). Those it names in their place are other ones, and
// scripts read these as the effective colours of their objects.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static NSColor *selected_menu_item_color(void) { return [NSColor selectedMenuItemColor]; }
static NSColor *control_shadow_color(void) { return [NSColor controlShadowColor]; }
static NSColor *control_highlight_color(void) { return [NSColor controlHighlightColor]; }
static NSColor *control_light_highlight_color(void) { return [NSColor controlLightHighlightColor]; }
#pragma clang diagnostic pop

static bool OXTMacThemeGetColor(OXTPlatformControlType p_type, OXTPlatformControlPart p_part, OXTPlatformControlState p_state, OXTPlatformThemeProperty p_which, OXTColor& r_color)
{
    // OXT-Beyond: every colour on a page that is printed is the light
    // appearance's (OXTPlatformForceLightAppearance, mac-core.mm). Only a
    // stack's and a card's were: words were white on them in the dark
    // appearance, and fields nearly black
    if (OXTPlatformLightAppearanceIsForced())
        p_state |= kOXTPlatformControlStateLightAppearance;
    
    bool t_found;
    t_found = false;
    
    NSColor *t_color;
    t_color = nil;
    
    bool t_is_pattern;
    t_is_pattern = false;
    
    switch (p_which)
    {
        case kOXTPlatformThemePropertyTextColor:
        {
            t_found = true;
            if (p_state & kOXTPlatformControlStateDisabled)
            {
                t_color = [NSColor disabledControlTextColor];
            }
            else
            {
                switch (p_type)
                {
                    case kOXTPlatformControlTypeInputField:
                    {
                        if (p_state & kOXTPlatformControlStateSelected)
                            t_color = [NSColor selectedTextColor];
                        else
                            t_color = [NSColor textColor];
                        break;
                    }
                        
                    case kOXTPlatformControlTypeTabPane:
                    case kOXTPlatformControlTypeTabButton:
                    {
						if (OXTOSVersionGetCurrent() < OXTOSVersionMake(10,16,0))
						{
							// These really should update like the other menu types
							// do when the window isn't active but we don't have
							// access to the active-tab-but-inactive-window button
							// appearance used for "real" tabbed controls.
							if (p_state & kOXTPlatformControlStateSelected)
								t_color = [NSColor selectedMenuItemTextColor];
							else
								t_color = [NSColor controlTextColor];
						}
                        else
                            t_color = [NSColor controlTextColor];
                        break;
                    }
                        
                    case kOXTPlatformControlTypeMenu:
                    case kOXTPlatformControlTypeOptionMenu:
                    case kOXTPlatformControlTypePopupMenu:
                    case kOXTPlatformControlTypePulldownMenu:
                    case kOXTPlatformControlTypeList:
                    {
                        if (p_state & kOXTPlatformControlStateSelected
                            && p_state & kOXTPlatformControlStateWindowActive)
                        {
                            if (p_type == kOXTPlatformControlTypeList)
                                t_color = [NSColor alternateSelectedControlTextColor];
                            else
                                t_color = [NSColor selectedMenuItemTextColor];
                            break;
                        }
                        
                        /* FALLTHROUGH */
                    }
                        
                    default:
                        t_color = [NSColor controlTextColor];
                        break;
                }
            }
            break;
        }
            
        case kOXTPlatformThemePropertyBackgroundColor:
        {
            t_found = true;
            if (p_state & kOXTPlatformControlStateSelected)
            {
                switch (p_type)
                {
                    case kOXTPlatformControlTypeInputField:
                        t_color = [NSColor selectedTextBackgroundColor];
                        break;
                        
                    case kOXTPlatformControlTypeMenu:
                    case kOXTPlatformControlTypeOptionMenu:
                    case kOXTPlatformControlTypePopupMenu:
                    case kOXTPlatformControlTypePulldownMenu:
                        t_color = selected_menu_item_color();
                        break;
                        
                    case kOXTPlatformControlTypeList:
                        if (p_state & kOXTPlatformControlStateWindowActive)
                            t_color = [NSColor selectedContentBackgroundColor];
                        else
                            t_color = [NSColor unemphasizedSelectedContentBackgroundColor];
                        break;
                        
                    default:
                        t_color = [NSColor selectedControlColor];
                        break;
                }
            }
            
            // Handle non-selected controls
            if (t_color == nil)
            {
                switch (p_type)
                {
                    case kOXTPlatformControlTypeInputField:
                    case kOXTPlatformControlTypeList:
                        t_color = [NSColor textBackgroundColor];
                        break;
                        
                    case kOXTPlatformControlTypeTooltip:
                        // Undocumented but it works (and other mac apps use it)
                        t_color = [NSColor toolTipColor];
                        t_found = t_color != nil;
                        break;
                        
                    case kOXTPlatformControlTypeWindow:
                        // In compatibility mode, handle window colour the old way
                        if (p_state & kOXTPlatformControlStateCompatibility)
                        {
                            return false;
                        }
                        /* FALLTHROUGH */
                        
                    case kOXTPlatformControlTypeMessageBox:
                        // OXT-Beyond: with the useSystemWindowColor true, the
                        // system's window colour itself (light grey, or dark
                        // in dark mode), resolved in the app's appearance;
                        // otherwise white, as below, as stacks always were.
                        // In the dark appearance it is the system's window
                        // colour whatever the useSystemWindowColor (seth's
                        // choice 1A of 2026-10-31: a stack's and card's
                        // colours follow the Mac's own, live), where the
                        // pattern's stand-in below is a light grey; stacks
                        // and cards are drawn in it (OXTObject::getforecolor)
                        // (not when the light appearance's colours are
                        // asked for: a stack or card printed)
                        if (OXTInterfaceWindowSettings() . use_system_window_color ||
                            ((p_state & kOXTPlatformControlStateLightAppearance) == 0 && OXTPlatformGetSystemAppearanceIsDark()))
                        {
                            if ((p_state & kOXTPlatformControlStateLightAppearance) != 0)
                                t_color = OXTMacThemeResolveColor([NSColor windowBackgroundColor], true);
                            else
                                t_color = OXTMacResolveWindowBackgroundColor();
                            if (t_color != nil)
                                break;
                        }
                        
                        // windowBackgroundColor is a pattern
                        t_is_pattern = true;
                        t_color = [NSColor windowBackgroundColor];
                        break;
                        
                    default:
                        // controlColor is a pattern
                        t_is_pattern = true;
                        t_color = [NSColor controlColor];
                        break;
                }
            }
            
            break;
        }
        
        case kOXTPlatformThemePropertyBorderColor:
        {
            t_found = true;
            t_color = [NSColor blackColor];
            break;
        }
            
        case kOXTPlatformThemePropertyShadowColor:
        {
            t_found = true;
            if (p_type == kOXTPlatformControlTypeWindow || p_type == kOXTPlatformControlTypeMessageBox)
                t_color = [NSColor shadowColor];
            else
                t_color = control_shadow_color();
            break;
        }
            
        case kOXTPlatformThemePropertyFocusColor:
        {
            t_found = true;
            t_color = [NSColor keyboardFocusIndicatorColor];
            break;
        }
            
        case kOXTPlatformThemePropertyTopEdgeColor:
        case kOXTPlatformThemePropertyLeftEdgeColor:
        {
            t_found = true;
            t_color = control_light_highlight_color();
            break;
        }
            
        case kOXTPlatformThemePropertyBottomEdgeColor:
        case kOXTPlatformThemePropertyRightEdgeColor:
        {
            t_found = true;
            t_color = control_shadow_color();
            break;
        }
            
        // Property is not known
        default:
            break;
    }
    
    if (t_found && t_color != nil)
    {
        // OXT-Beyond: converted in the app's appearance, as it is now
        // (OXTMacThemeResolveColor), not in the one last drawn in
        bool t_light = (p_state & kOXTPlatformControlStateLightAppearance) != 0;
        if (t_is_pattern)
        {
            // Patterns not supported at the moment
            t_color = OXTMacThemeResolveColor(control_highlight_color(), t_light);
        }
        else
        {
            t_color = OXTMacThemeResolveColor(t_color, t_light);
        }
        
        r_color.red = [t_color redComponent] * 65535;
        r_color.green = [t_color greenComponent] * 65535;
        r_color.blue = [t_color blueComponent] * 65535;
    }
    
    return t_found;
}

// OXT-Beyond: with a pool of its own. Each control that is drawn asks for some colours, and
// each of them stayed with the handler that had it drawn, until that ended
bool OXTPlatformGetControlThemePropColor(OXTPlatformControlType p_type, OXTPlatformControlPart p_part, OXTPlatformControlState p_state, OXTPlatformThemeProperty p_which, OXTColor& r_color)
{
    @autoreleasepool
    {
        return OXTMacThemeGetColor(p_type, p_part, p_state, p_which, r_color);
    }
}

bool OXTPlatformGetControlThemePropFont(OXTPlatformControlType p_type, OXTPlatformControlPart p_part, OXTPlatformControlState p_state, OXTPlatformThemeProperty p_which, OXTFontRef& r_font)
{
    // Get the font for the given control type
	OXTNewAutoNameRef t_font_name;
    NSFont* t_font = font_for_control(p_type, p_state, &(&t_font_name));
    if (t_font == nil)
        return false;
    
    // Ensure the font is registered and return it
    return OXTFontCreateWithHandle((OXTSysFontHandle)t_font, *t_font_name, r_font);
}
