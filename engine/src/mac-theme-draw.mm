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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

// The pictures of a Mac's controls (osxtheme.mm says which of them, and where)

#include "osxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "util.h"
#include "oxttheme.h"
#include "imagebitmap.h"
#include "context.h"
#include "osxtheme.h"

#include "graphics_util.h"
#include "imagelist.h"
#include "uidc.h"

#import <AppKit/NSAppearance.h>
#import <AppKit/NSGraphicsContext.h>
#import <AppKit/NSImage.h>
#import <AppKit/NSButton.h>
#import <AppKit/NSPopUpButton.h>
#import <AppKit/NSButtonCell.h>
#import <AppKit/NSScroller.h>
#import <AppKit/NSComboBox.h>
#import <AppKit/NSProgressIndicator.h>
#import <AppKit/NSSlider.h>
#import <AppKit/NSBezierPath.h>
#import <AppKit/NSColor.h>

extern CGBitmapInfo OXTGPixelFormatToCGBitmapInfo(uint32_t p_pixel_format, bool p_alpha);
extern bool OXTMacPlatformGetImageColorSpace(CGColorSpaceRef &r_colorspace);
extern bool OXTPlatformGetSystemAppearanceIsDark(void);

////////////////////////////////////////////////////////////////////////////////

static inline bool OXTMacThemeHasState(const OXTThemeDrawInfo& p_info, uint4 p_state)
{
	return (p_info . state & p_state) != 0;
}

// (One that is off is not pressed)
static inline bool OXTMacThemeIsPressed(const OXTThemeDrawInfo& p_info)
{
	return OXTMacThemeHasState(p_info, WTHEME_STATE_PRESSED) && !OXTMacThemeHasState(p_info, WTHEME_STATE_DISABLED);
}

static inline CGRect OXTMacThemeGetCGRect(const OXTRectangle& p_rect)
{
	return CGRectMake(p_rect . x, p_rect . y, p_rect . width, p_rect . height);
}

static inline NSRect OXTMacThemeGetNSRect(const OXTRectangle& p_rect)
{
	return NSMakeRect(p_rect . x, p_rect . y, p_rect . width, p_rect . height);
}

////////////////////////////////////////////////////////////////////////////////

// The appearance is the desktop's, but what is printed is in the light one
static bool OXTMacThemeIsDark(const OXTThemeDrawInfo& p_info)
{
	return !p_info . light_appearance && OXTPlatformGetSystemAppearanceIsDark();
}

static NSAppearance *OXTMacThemeGetAppearance(const OXTThemeDrawInfo& p_info)
{
	return [NSAppearance appearanceNamed: OXTMacThemeIsDark(p_info) ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
}

// AppKit draws from the bottom up, and a picture of the engine goes from the top down. So
// what p_draw draws goes into an image of its own, which is then turned over into the
// picture. The image is as large as p_frame, and goes there.
//
// OXT-Beyond: p_draw runs with the control's appearance as the current drawing
// appearance. A button's cell drawn into an image with no view draws in the
// current drawing appearance, not the one set on its control. In a window's
// drawing that is the window's, so the screen was right; outside one (a
// script's `import snapshot from button` or `export snapshot`) the engine
// found it to be the light one in the dark appearance, so a snapshot of a
// push button had the light appearance's opaque white face under the dark
// appearance's light label, which could not be read (the IDE tour; seen on
// macOS 15 with 0.2.7: the face 255,255,255 at alpha 255 where AppKit,
// asked for the dark appearance, draws white at alpha 64, which on a card
// of 37,37,37 is the screen's 91,91,91).
static void OXTMacThemeDrawTurned(CGContextRef p_context, const OXTThemeDrawInfo& p_info, NSRect p_frame, void (^p_draw)(void), bool p_flipped = false)
{
	// (An image of no size cannot be drawn into)
	if (p_frame . size . width <= 0 || p_frame . size . height <= 0)
		return;

	NSImage *t_image;
	t_image = [[NSImage alloc] initWithSize: p_frame . size];
	[t_image lockFocusFlipped: p_flipped];
	[OXTMacThemeGetAppearance(p_info) performAsCurrentDrawingAppearance: p_draw];
	[t_image unlockFocus];

	[NSGraphicsContext saveGraphicsState];
	[NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithCGContext: p_context flipped: NO]];
	CGContextSaveGState(p_context);
	CGContextTranslateCTM(p_context, 0, p_frame . origin . y + p_frame . size . height);
	CGContextScaleCTM(p_context, 1.0, -1.0);
	[t_image drawAtPoint: NSMakePoint(p_frame . origin . x, 0)
	            fromRect: NSZeroRect
	           operation: NSCompositingOperationSourceOver
	            fraction: 1.0];
	CGContextRestoreGState(p_context);
	[NSGraphicsContext restoreGraphicsState];

	[t_image release];
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: drawn in the whole rect of the control, at the largest size of
// NSSlider that fits across it, and in the middle of it
static void OXTMacThemeDrawSlider(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	NSRect t_frame;
	t_frame = OXTMacThemeGetNSRect(p_info . dest);

	bool t_vertical;
	t_vertical = t_frame . size . height > t_frame . size . width;

	NSSlider *t_slider;
	t_slider = [[NSSlider alloc] initWithFrame: NSMakeRect(0, 0, t_frame . size . width, t_frame . size . height)];
	[t_slider setAppearance: OXTMacThemeGetAppearance(p_info)];
	[t_slider setMinValue: 0];
	[t_slider setMaxValue: p_info . track . length];
	[t_slider setDoubleValue: p_info . track . value];
	[t_slider setEnabled: !OXTMacThemeHasState(p_info, WTHEME_STATE_DISABLED)];
	[t_slider setVertical: t_vertical];

	// The regular size, else the small, else the mini one
	const NSControlSize kSizes[] = { NSControlSizeRegular, NSControlSizeSmall, NSControlSizeMini };
	double t_across, t_thickness;
	t_across = t_vertical ? t_frame . size . width : t_frame . size . height;
	t_thickness = 0;
	for (NSControlSize t_size : kSizes)
	{
		[[t_slider cell] setControlSize: t_size];
		NSSize t_cell_size;
		t_cell_size = [[t_slider cell] cellSize];
		t_thickness = t_vertical ? t_cell_size . width : t_cell_size . height;
		if (t_thickness <= t_across)
			break;
	}
	if (t_thickness <= 0 || t_thickness > t_across)
		t_thickness = t_across;

	double t_side;
	t_side = floor((t_across - t_thickness) / 2);
	NSRect t_rect;
	if (t_vertical)
		t_rect = NSMakeRect(t_side, 0, t_thickness, t_frame . size . height);
	else
		t_rect = NSMakeRect(0, t_side, t_frame . size . width, t_thickness);
	[t_slider setFrame: t_rect];

	// (The cell needs a view to know where its knob is, so it is given its own)
	OXTMacThemeDrawTurned(p_context, p_info, t_frame, ^{
		[[t_slider cell] drawWithFrame: t_rect inView: t_slider];
	});
	[t_slider release];
}

////////////////////////////////////////////////////////////////////////////////

// AppKit has two small arrows only as a stepper of its own size, so these are still drawn by
// HITheme
static void OXTMacThemeDrawArrows(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	HIThemeButtonDrawInfo t_arrows = {};
	t_arrows . kind = kThemeIncDecButton;
	t_arrows . value = kThemeButtonOff;
	t_arrows . adornment = kThemeAdornmentNone;
	if (OXTMacThemeHasState(p_info, WTHEME_STATE_DISABLED))
		t_arrows . state = kThemeStateInactive;
	else if (!OXTMacThemeIsPressed(p_info))
		t_arrows . state = kThemeStateActive;
	else if (p_info . part == WTHEME_PART_ARROW_DEC)
		t_arrows . state = kThemeStatePressedUp;
	else
		t_arrows . state = kThemeStatePressedDown;

	CGRect t_rect;
	t_rect = OXTMacThemeGetCGRect(p_info . dest);
	t_rect . origin . x += 1;
	t_rect . size . width -= 1;
	HIThemeDrawButton(&t_rect, &t_arrows, p_context, kHIThemeOrientationNormal, NULL);
}

// OXT-Beyond: a scrollbar that is off, or that has nothing to scroll, is drawn
// too, as its track with no thumb, as on Windows and Linux; skipping it left
// nothing of a scrollbar control whose thumbSize is its whole range. The
// scrollbars of fields and groups that have nothing to scroll are still left
// out, by OXTScrollbar::draw.
static void OXTMacThemeDrawScrollbar(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	if (OXTThemeMacScrollbarIsShort(p_info . dest))
	{
		OXTMacThemeDrawArrows(p_context, p_info);
		return;
	}

	NSRect t_frame;
	t_frame = OXTMacThemeGetNSRect(p_info . dest);

	bool t_vertical;
	t_vertical = t_frame . size . height > t_frame . size . width;

	// How long the knob is, and how far it has gone, of 1
	bool t_can_scroll;
	double t_share, t_gone;
	t_can_scroll = p_info . track . length > 0 && p_info . track . thumb > 0;
	t_share = 0;
	t_gone = 0;
	if (t_can_scroll)
		t_share = OXTClamp(p_info . track . thumb / (t_vertical ? t_frame . size . height : t_frame . size . width), 0.01, 1.0);
	if (p_info . track . length > 0)
	{
		t_gone = (double)p_info . track . value / p_info . track . length;
		// (A scroller counts from its top, which is at the bottom of an image)
		if (t_vertical)
			t_gone = 1.0 - t_gone;
	}

	NSScroller *t_scroller;
	t_scroller = [[NSScroller alloc] initWithFrame: t_frame];
	[t_scroller setAppearance: OXTMacThemeGetAppearance(p_info)];
	[t_scroller setScrollerStyle: NSScrollerStyleLegacy];
	// (One that is off, too, so that its track is drawn in full)
	[t_scroller setEnabled: YES];
	[t_scroller setKnobProportion: t_share];
	[t_scroller setDoubleValue: t_gone];

	OXTMacThemeDrawTurned(p_context, p_info, t_frame, ^{
		[t_scroller drawKnobSlotInRect: NSMakeRect(0, 0, t_frame . size . width, t_frame . size . height) highlight: NO];
		if (t_can_scroll && !OXTMacThemeHasState(p_info, WTHEME_STATE_DISABLED))
			[t_scroller drawKnob];
	});
	[t_scroller release];
}

////////////////////////////////////////////////////////////////////////////////

static void OXTMacThemeDrawProgressBar(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	NSRect t_frame;
	t_frame = OXTMacThemeGetNSRect(p_info . dest);

	NSProgressIndicator *t_progress;
	t_progress = [[NSProgressIndicator alloc] initWithFrame: t_frame];
	[t_progress setAppearance: OXTMacThemeGetAppearance(p_info)];
	[t_progress setStyle: NSProgressIndicatorStyleBar];
	[t_progress setIndeterminate: NO];
	[t_progress setMinValue: 0];
	[t_progress setMaxValue: p_info . track . length];
	[t_progress setDoubleValue: p_info . track . value];

	OXTMacThemeDrawTurned(p_context, p_info, t_frame, ^{
		[t_progress drawRect: NSMakeRect(0, 0, t_frame . size . width, t_frame . size . height)];
	});
	[t_progress release];
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the tallest standard button, in points, that keeps the Mac's
// push bezel. A push button's rounded bezel is the Mac's own height, about 21
// points, whatever the frame: a standard button made taller kept a 21-point
// bezel in the middle of its rect, the rest of the rect empty (Skids,
// openxtalk.org p=25824). A taller one gets the bezel that AppKit draws at any
// height (NSBezelStyleRegularSquare, which macOS 14's SDK calls
// NSBezelStyleFlexiblePush), with its rounded corners, as Windows and Linux
// draw a tall button its whole height. The usual heights (LiveCode's 23, and
// up to here) keep the push bezel, which nearly fills them
#define kOXTMacFlexiblePushHeight 30

// Where AppKit has to draw a button, so that what is seen of it fills the rect of the control
static NSRect OXTMacThemeGetButtonFrame(const OXTThemeDrawInfo& p_info)
{
	NSRect t_frame;
	t_frame = OXTMacThemeGetNSRect(p_info . dest);
	switch (p_info . type)
	{
	case WTHEME_TYPE_PUSHBUTTON:
		// (The push bezel has 5 points on either side that are empty)
		if (p_info . dest . height <= kOXTMacFlexiblePushHeight)
			t_frame = NSInsetRect(t_frame, -5, 0);
		break;
	case WTHEME_TYPE_CHECKBOX:
	case WTHEME_TYPE_RADIOBUTTON:
		if (p_info . dest . height >= 16)
		{
			t_frame . origin . x -= 1;
			t_frame . size . width += 1;
		}
		break;
	case WTHEME_TYPE_OPTIONBUTTON:
		t_frame . size . height -= 2;
		// IM-2014-02-12: [[ Bug 11785 ]] Constrain option button height to 20 px.
		//   Drawing above this height is not supported on OSX with a retina display.
		if (t_frame . size . height > 20)
		{
			// center within button rect
			t_frame . origin . y += floor((t_frame . size . height - 20) / 2);
			t_frame . size . height = 20;
		}
		break;
	default:
		break;
	}
	return t_frame;
}

// The button of AppKit that looks as the control should
static NSControl *OXTMacThemeCreateButton(const OXTThemeDrawInfo& p_info, NSRect p_frame)
{
	bool t_hilited;
	t_hilited = OXTMacThemeHasState(p_info, WTHEME_STATE_HILITED);

	if (p_info . type == WTHEME_TYPE_COMBO)
	{
		NSComboBox *t_combo;
		t_combo = [[NSComboBox alloc] initWithFrame: p_frame];
		[t_combo setStringValue: @""];
		return t_combo;
	}

	if (p_info . type == WTHEME_TYPE_OPTIONBUTTON || p_info . type == WTHEME_TYPE_PULLDOWN)
	{
		NSPopUpButton *t_popup;
		t_popup = [[NSPopUpButton alloc] initWithFrame: p_frame pullsDown: p_info . type == WTHEME_TYPE_PULLDOWN];
		[t_popup addItemWithTitle: @""];
		return t_popup;
	}

	NSButton *t_button;
	t_button = [[NSButton alloc] initWithFrame: p_frame];
	switch (p_info . type)
	{
	case WTHEME_TYPE_CHECKBOX:
		[t_button setButtonType: NSButtonTypeSwitch];
		[t_button setState: t_hilited ? NSControlStateValueOn : NSControlStateValueOff];
		break;
	case WTHEME_TYPE_RADIOBUTTON:
		// (The mouse being down on it is not its being the chosen one)
		[t_button setButtonType: NSButtonTypeRadio];
		[t_button setState: t_hilited ? NSControlStateValueOn : NSControlStateValueOff];
		if (OXTMacThemeIsPressed(p_info))
			[t_button setHighlighted: YES];
		break;
	case WTHEME_TYPE_PUSHBUTTON:
		[t_button setButtonType: NSButtonTypeMomentaryPushIn];
		[t_button setBezelStyle: p_info . dest . height > kOXTMacFlexiblePushHeight ? NSBezelStyleRegularSquare : NSBezelStyleRounded];
		// (Return makes it the default button)
		if (OXTMacThemeHasState(p_info, WTHEME_STATE_HASDEFAULT) && !OXTMacThemeHasState(p_info, WTHEME_STATE_PRESSED | WTHEME_STATE_SUPPRESSDEFAULT))
			[t_button setKeyEquivalent: @"\r"];
		if (t_hilited || OXTMacThemeIsPressed(p_info))
			[t_button setHighlighted: YES];
		break;
	default:
		[t_button setButtonType: NSButtonTypeMomentaryPushIn];
		[t_button setBezelStyle: NSBezelStyleTexturedSquare];
		break;
	}
	[t_button setTitle: @""];
	return t_button;
}

static void OXTMacThemeDrawButton(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	NSRect t_frame;
	t_frame = OXTMacThemeGetButtonFrame(p_info);

	NSControl *t_button;
	t_button = OXTMacThemeCreateButton(p_info, t_frame);
	[t_button setAppearance: OXTMacThemeGetAppearance(p_info)];
	[t_button setEnabled: !OXTMacThemeHasState(p_info, WTHEME_STATE_DISABLED)];

	// macOS 26 draws a combo box the other way up when its cell is given no view: the
	// arrow pointed up. So it is drawn as in a window, flipped and with its control as the
	// view: the right way up there, and on macOS 15 the same to the pixel
	bool t_as_in_window;
	t_as_in_window = p_info . type == WTHEME_TYPE_COMBO;
	OXTMacThemeDrawTurned(p_context, p_info, t_frame, ^{
		[[t_button cell] drawWithFrame: NSMakeRect(0, 0, t_frame . size . width, t_frame . size . height) inView: t_as_in_window ? t_button : nil];
	}, t_as_in_window);
	[t_button release];
}

////////////////////////////////////////////////////////////////////////////////

static void OXTMacThemeDrawBackground(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	NSRect t_frame;
	t_frame = OXTMacThemeGetNSRect(p_info . bounds);
	OXTMacThemeDrawTurned(p_context, p_info, t_frame, ^{
		[[NSColor windowBackgroundColor] setFill];
		NSRectFill(NSMakeRect(0, 0, t_frame . size . width, t_frame . size . height));
	});
}

// Three points wide, along the inside of the rect. Around a field that is outside of its frame
static void OXTMacThemeDrawFocusRing(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	NSRect t_frame;
	t_frame = OXTMacThemeGetNSRect(p_info . dest);
	if (t_frame . size . width < 6 || t_frame . size . height < 6)
		return;

	OXTMacThemeDrawTurned(p_context, p_info, t_frame, ^{
		NSBezierPath *t_path;
		t_path = [NSBezierPath bezierPathWithRoundedRect: NSMakeRect(1.5, 1.5, t_frame . size . width - 3, t_frame . size . height - 3)
		                                         xRadius: 1.5
		                                         yRadius: 1.5];
		[t_path setLineWidth: 3];
		[[NSColor keyboardFocusIndicatorColor] setStroke];
		[t_path stroke];
	});
}

////////////////////////////////////////////////////////////////////////////////
// OXT-Beyond: the frames of fields and groups, and the tabs and pane of a tabbed button.
// These are drawn with Core Graphics straight into the bitmap that OXTThemeDraw
// makes, whose transform already maps the control's own coordinates, in plain
// colours chosen for the light and the dark appearance, so what they draw does
// not depend on which NSAppearance is current while the engine redraws. (Drawn
// with AppKit's colours, the frame of a field was white in the light one.)

static void OXTMacThemeSetGray(CGContextRef p_context, double p_gray, double p_alpha, bool p_fill)
{
	if (p_fill)
		CGContextSetRGBFillColor(p_context, p_gray, p_gray, p_gray, p_alpha);
	else
		CGContextSetRGBStrokeColor(p_context, p_gray, p_gray, p_gray, p_alpha);
}

// A one point frame along the inside of p_rect, made of four filled strips so
// that it covers whole pixels at any scale.
static void OXTMacThemeFillFrame(CGContextRef p_context, CGRect p_rect)
{
	if (p_rect.size.width < 2 || p_rect.size.height < 2)
	{
		CGContextFillRect(p_context, p_rect);
		return;
	}
	double t_x = p_rect.origin.x, t_y = p_rect.origin.y;
	double t_width = p_rect.size.width, t_height = p_rect.size.height;
	CGContextFillRect(p_context, CGRectMake(t_x, t_y, t_width, 1));
	CGContextFillRect(p_context, CGRectMake(t_x, t_y + t_height - 1, t_width, 1));
	CGContextFillRect(p_context, CGRectMake(t_x, t_y + 1, 1, t_height - 2));
	CGContextFillRect(p_context, CGRectMake(t_x + t_width - 1, t_y + 1, 1, t_height - 2));
}

// The outline of one tab: rounded on the left for the first tab and on the
// right for the last. With p_closed false the left edge is left out, so that
// two tabs side by side share a one point line.
static CGPathRef OXTMacThemeCreateTabPath(CGRect p_rect, double p_radius, bool p_round_left, bool p_round_right, bool p_closed)
{
	double t_left = p_rect.origin.x, t_top = p_rect.origin.y;
	double t_right = t_left + p_rect.size.width, t_bottom = t_top + p_rect.size.height;
	double t_radius = p_radius;
	if (t_radius * 2 > p_rect.size.height)
		t_radius = p_rect.size.height / 2;
	if (t_radius * 2 > p_rect.size.width)
		t_radius = p_rect.size.width / 2;
	
	CGMutablePathRef t_path = CGPathCreateMutable();
	if (p_round_left)
		CGPathMoveToPoint(t_path, NULL, t_left + t_radius, t_bottom);
	else
		CGPathMoveToPoint(t_path, NULL, t_left, t_bottom);
	
	if (p_closed)
	{
		// round the bottom left corner, up the left edge, round the top left
		if (p_round_left)
		{
			CGPathAddArcToPoint(t_path, NULL, t_left, t_bottom, t_left, t_bottom - t_radius, t_radius);
			CGPathAddLineToPoint(t_path, NULL, t_left, t_top + t_radius);
			CGPathAddArcToPoint(t_path, NULL, t_left, t_top, t_left + t_radius, t_top, t_radius);
		}
		else
			CGPathAddLineToPoint(t_path, NULL, t_left, t_top);
	}
	else
		CGPathMoveToPoint(t_path, NULL, t_left, t_top);
	
	if (p_round_right)
	{
		CGPathAddLineToPoint(t_path, NULL, t_right - t_radius, t_top);
		CGPathAddArcToPoint(t_path, NULL, t_right, t_top, t_right, t_top + t_radius, t_radius);
		CGPathAddLineToPoint(t_path, NULL, t_right, t_bottom - t_radius);
		CGPathAddArcToPoint(t_path, NULL, t_right, t_bottom, t_right - t_radius, t_bottom, t_radius);
	}
	else
	{
		CGPathAddLineToPoint(t_path, NULL, t_right, t_top);
		CGPathAddLineToPoint(t_path, NULL, t_right, t_bottom);
	}
	
	if (p_closed)
		CGPathCloseSubpath(t_path);
	else if (p_round_left)
		CGPathAddLineToPoint(t_path, NULL, t_left + t_radius, t_bottom);
	else
		CGPathAddLineToPoint(t_path, NULL, t_left, t_bottom);
	
	return t_path;
}

static void OXTMacThemeSetFrameGray(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	bool t_disabled = OXTMacThemeHasState(p_info, WTHEME_STATE_DISABLED);
	double t_gray;
	if (OXTMacThemeIsDark(p_info))
		t_gray = t_disabled ? 0.30 : 0.42;
	else
		t_gray = t_disabled ? 0.82 : 0.70;
	OXTMacThemeSetGray(p_context, t_gray, 1.0, true);
}

static void OXTMacThemeDrawFrame(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	// (One point in on each side)
	const OXTRectangle& t_dest = p_info . dest;
	OXTMacThemeSetFrameGray(p_context, p_info);
	OXTMacThemeFillFrame(p_context, CGRectMake(t_dest . x + 1, t_dest . y + 1, t_dest . width - 2, t_dest . height - 2));
}

static void OXTMacThemeDrawGroup(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	// (A frame goes over what is in the group, so only a fill has a colour inside)
	if (p_info . type == WTHEME_TYPE_GROUP_FILL || p_info . type == WTHEME_TYPE_SECONDARYGROUP_FILL)
	{
		NSRect t_frame;
		t_frame = OXTMacThemeGetNSRect(p_info . bounds);
		OXTMacThemeDrawTurned(p_context, p_info, t_frame, ^{
			[[NSColor controlBackgroundColor] setFill];
			NSRectFill(NSMakeRect(0, 0, t_frame . size . width, t_frame . size . height));
		});
	}

	OXTMacThemeSetFrameGray(p_context, p_info);
	OXTMacThemeFillFrame(p_context, OXTMacThemeGetCGRect(p_info . bounds));
}

static void OXTMacThemeDrawTabPane(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	bool t_dark = OXTMacThemeIsDark(p_info);

	// One point down from the top (the pane's line runs through the middle of
	// the tabs), and one shorter, so that the bottom edge stays inside the
	// bitmap
	CGRect t_rect = OXTMacThemeGetCGRect(p_info.dest);
	t_rect.origin.y += 1;
	t_rect.size.height -= 1;
	if (t_rect.size.width < 2 || t_rect.size.height < 2)
		return;

	CGPathRef t_path = OXTMacThemeCreateTabPath(CGRectInset(t_rect, 0.5, 0.5), 5.0, true, true, true);

	// Translucent, so that the pane is a little darker (lighter in the dark)
	// than whatever colour the card behind it has
	if (t_dark)
		OXTMacThemeSetGray(p_context, 1.0, 0.05, true);
	else
		OXTMacThemeSetGray(p_context, 0.0, 0.04, true);
	CGContextAddPath(p_context, t_path);
	CGContextFillPath(p_context);

	if (t_dark)
		OXTMacThemeSetGray(p_context, 1.0, 0.20, false);
	else
		OXTMacThemeSetGray(p_context, 0.0, 0.20, false);
	CGContextSetLineWidth(p_context, 1.0);
	CGContextAddPath(p_context, t_path);
	CGContextStrokePath(p_context);

	CGPathRelease(t_path);
}

// The chosen tab is the raised, lighter segment, and all names have the usual
// text colour
static void OXTMacThemeDrawTab(CGContextRef p_context, const OXTThemeDrawInfo& p_info)
{
	bool t_dark = OXTMacThemeIsDark(p_info);
	bool t_selected = OXTMacThemeHasState(p_info, WTHEME_STATE_HILITED);
	bool t_disabled = OXTMacThemeHasState(p_info, WTHEME_STATE_DISABLED);
	bool t_pressed = OXTMacThemeHasState(p_info, WTHEME_STATE_PRESSED);
	bool t_first = (p_info.attributes & WTHEME_ATT_FIRSTTAB) != 0;
	bool t_last = (p_info.attributes & WTHEME_ATT_LASTTAB) != 0;

	CGRect t_rect = OXTMacThemeGetCGRect(p_info.bounds);
	if (t_rect.size.width < 2 || t_rect.size.height < 2)
		return;

	double t_fill;
	if (t_dark)
		t_fill = t_selected ? 0.40 : (t_pressed ? 0.30 : 0.20);
	else
		t_fill = t_selected ? 1.00 : (t_pressed ? 0.82 : 0.93);
	double t_border = t_dark ? 0.46 : 0.70;
	double t_alpha = t_disabled ? 0.5 : 1.0;

	CGRect t_inner = CGRectInset(t_rect, 0.5, 0.5);
	if (!t_first)
	{
		// the line between two tabs is the right edge of the one before
		t_inner.origin.x -= 0.5;
		t_inner.size.width += 0.5;
	}
	CGPathRef t_shape = OXTMacThemeCreateTabPath(t_inner, 5.0, t_first, t_last, true);

	// Opaque under the translucent disabled colours, so that the pane's top
	// line does not show through the tab
	if (t_disabled)
	{
		OXTMacThemeSetGray(p_context, t_dark ? 0.16 : 0.97, 1.0, true);
		CGContextAddPath(p_context, t_shape);
		CGContextFillPath(p_context);
	}

	OXTMacThemeSetGray(p_context, t_fill, t_alpha, true);
	CGContextAddPath(p_context, t_shape);
	CGContextFillPath(p_context);
	CGPathRelease(t_shape);

	CGPathRef t_outline = OXTMacThemeCreateTabPath(t_inner, 5.0, t_first, t_last, t_first);
	OXTMacThemeSetGray(p_context, t_border, t_alpha, false);
	CGContextSetLineWidth(p_context, 1.0);
	CGContextAddPath(p_context, t_outline);
	CGContextStrokePath(p_context);
	CGPathRelease(t_outline);
}

////////////////////////////////////////////////////////////////////////////////

static void OXTMacThemeDraw(CGContextRef p_context, OXTThemeDrawType p_type, const OXTThemeDrawInfo& p_info)
{
	switch (p_type)
	{
	case THEME_DRAW_TYPE_SLIDER:
		OXTMacThemeDrawSlider(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_SCROLLBAR:
		OXTMacThemeDrawScrollbar(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_PROGRESS:
		OXTMacThemeDrawProgressBar(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_BUTTON:
		OXTMacThemeDrawButton(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_FRAME:
		OXTMacThemeDrawFrame(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_GROUP:
		OXTMacThemeDrawGroup(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_TAB:
		OXTMacThemeDrawTab(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_TAB_PANE:
		OXTMacThemeDrawTabPane(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_FOCUS_RECT:
		OXTMacThemeDrawFocusRing(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_BACKGROUND:
		OXTMacThemeDrawBackground(p_context, p_info);
		break;
	case THEME_DRAW_TYPE_MENU:
	case THEME_DRAW_TYPE_GTK:
		OXTUnreachable();
		break;
	}
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-24: [[ HiDPI ]] Factor out creation of CGBitmapContext for OXTImageBitmap
bool OXTOSXCreateCGContextForBitmap(OXTImageBitmap *p_bitmap, CGContextRef &r_context)
{
	r_context = nil;

	CGColorSpaceRef t_colorspace;
	if (!OXTMacPlatformGetImageColorSpace(t_colorspace))
		return false;

	// IM-2013-08-21: [[ RefactorGraphics ]] Refactor CGImage creation code to be pixel-format independent
	r_context = CGBitmapContextCreate(p_bitmap->data, p_bitmap->width, p_bitmap->height, 8, p_bitmap->stride, t_colorspace, OXTGPixelFormatToCGBitmapInfo(kOXTGPixelFormatNative, true));
	CGColorSpaceRelease(t_colorspace);
	return r_context != nil;
}

bool OXTThemeDraw(OXTGContextRef p_context, OXTThemeDrawType p_type, OXTThemeDrawInfo *p_info)
{
	// IM-2014-01-23: [[ HiDPI ]] OSX theme rendering only supports 2x scale transform,
	// so limit transform scale to 1.0 or 2.0
	OXTGAffineTransform t_transform;
	t_transform = OXTGContextGetDeviceTransform(p_context);
	int32_t t_scale;
	t_scale = 1;
	if (OXTGAffineTransformIsRectangular(t_transform) && OXTGAffineTransformGetEffectiveScale(t_transform) > 1.0)
		t_scale = 2;

	// IM-2014-01-20: [[ HiDPI ]] Improve scaled UI appearance by rendering to the temporary bitmap with the scale transform.
	const OXTRectangle& t_dest = p_info -> dest;
	OXTImageBitmap *t_bitmap;
	t_bitmap = nil;
	if (!OXTImageBitmapCreate(t_dest . width * t_scale, t_dest . height * t_scale, t_bitmap))
		return false;
	OXTImageBitmapClear(t_bitmap);

	CGContextRef t_cgcontext;
	if (!OXTOSXCreateCGContextForBitmap(t_bitmap, t_cgcontext))
	{
		OXTImageFreeBitmap(t_bitmap);
		return false;
	}

	// From the top down, and in the coordinates of the control
	CGContextTranslateCTM(t_cgcontext, 0, t_bitmap -> height);
	CGContextScaleCTM(t_cgcontext, t_scale, -t_scale);
	CGContextTranslateCTM(t_cgcontext, -t_dest . x, -t_dest . y);
	// (what AppKit lends for it goes back now, and not only when the handler that has it drawn ends)
	@autoreleasepool
	{
		OXTMacThemeDraw(t_cgcontext, p_type, *p_info);
	}
	CGContextRelease(t_cgcontext);

	OXTGRaster t_raster;
	t_raster.width = t_bitmap->width;
	t_raster.height = t_bitmap->height;
	t_raster.pixels = t_bitmap->data;
	t_raster.stride = t_bitmap->stride;
	t_raster.format = kOXTGRasterFormat_ARGB;

	// MM-2013-12-16: [[ Bug 11567 ]] Use bilinear filter when drawing theme elements.
	// MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was bilinear).
	OXTGContextDrawPixels(p_context, t_raster, OXTRectangleToOXTGRectangle(t_dest), kOXTGImageFilterMedium);

	OXTImageFreeBitmap(t_bitmap);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// What a Mac has behind the controls of a window, as a pattern: the back of a stack without a color
// of its own (OXTObject::getforecolor)
bool OXTMacThemeGetBackgroundPattern(Window_mode p_mode, bool p_active, OXTPatternRef &r_pattern)
{
	bool t_success = true;
	
	static OXTPatternRef s_patterns[8] = {nil, nil, nil, nil, nil, nil, nil, nil};
	
	ThemeBrush t_themebrush = 0;
	uint32_t t_index = 0;
	
	switch (p_mode)
	{
		case WM_TOP_LEVEL:
		case WM_TOP_LEVEL_LOCKED:
			t_themebrush = kThemeBrushDocumentWindowBackground;
			t_index = 0;
			break;
			
		case WM_MODELESS:
			if (p_active)
			{
				t_themebrush = kThemeBrushModelessDialogBackgroundActive;
				t_index = 1;
			}
			else
			{
				t_themebrush = kThemeBrushModelessDialogBackgroundInactive;
				t_index = 2;
			}
			break;
			
		case WM_PALETTE:
			if (p_active)
			{
				t_themebrush = kThemeBrushUtilityWindowBackgroundActive;
				t_index = 3;
			}
			else
			{
				t_themebrush = kThemeBrushUtilityWindowBackgroundInactive;
				t_index = 4;
			}
			break;
			
		case WM_DRAWER:
			t_themebrush = kThemeBrushDrawerBackground;
			t_index = 5;
			break;
			
		case WM_MODAL:
		case WM_SHEET:
		default:
			if (p_active)
			{
				t_themebrush = kThemeBrushDialogBackgroundActive;
				t_index = 6;
			}
			else
			{
				t_themebrush = kThemeBrushDialogBackgroundInactive;
				t_index = 7;
			}
			break;
	}
	
    if (s_patterns[t_index] != nil)
	{
		r_pattern = s_patterns[t_index];
		return true;
	}
    
    CGColorSpaceRef t_colorspace;
    if (!OXTMacPlatformGetImageColorSpace(t_colorspace))
        return false;
    
    CGContextRef t_context;
    t_context = CGBitmapContextCreate(NULL, 64, 64, 8, 64 * 4, t_colorspace, OXTGPixelFormatToCGBitmapInfo(kOXTGPixelFormatNative, true));
    if (t_context == NULL)
    {
        CGColorSpaceRelease(t_colorspace);
        return false;
    }
    
    HIThemeSetFill(t_themebrush, NULL, t_context, kHIThemeOrientationInverted);
	
    CGContextFillRect(t_context, CGRectMake(0, 0, 64, 64));
    
    CGContextFlush(t_context);
    
	OXTGRaster t_raster;
	t_raster.width = CGBitmapContextGetWidth(t_context);
	t_raster.height = CGBitmapContextGetHeight(t_context);
	t_raster.pixels = CGBitmapContextGetData(t_context);
	t_raster.stride = CGBitmapContextGetBytesPerRow(t_context);
	t_raster.format = kOXTGRasterFormat_ARGB;
	
	// IM-2014-05-14: [[ HiResPatterns ]] OXTPatternCreate refactored to work with OXTGRaster
	// IM-2013-08-14: [[ ResIndependence ]] create OXTPattern wrapper
	if (t_success)
		t_success = OXTPatternCreate(t_raster, 1.0, kOXTGImageFilterNone, r_pattern);

	if (t_success)
		s_patterns[t_index] = r_pattern;
	
    CGContextRelease(t_context);
    CGColorSpaceRelease(t_colorspace);
    
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
