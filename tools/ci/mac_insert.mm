/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

// The part of two checks that runs inside an engine on a Mac.
//
// For tools/ci/input_check.py it puts a character into the text as macOS does for its
// palette of characters (Edit > Emoji & Symbols), without a key. mac_peer.mm says which
// one, for "insert NUMBER".
//
// For tools/ci/window_check.py it says what the engine's windows are, which another
// program cannot see, and does with one what a click on its buttons or in the Dock does:
// mac_peer.mm asks for it, for "windows" and "taskbar WHAT TITLE".
//
// input_check.py builds it as a library, which macOS loads into the engine
// (DYLD_INSERT_LIBRARIES).

#import <Cocoa/Cocoa.h>

#include <dlfcn.h>

static void Listen(NSString *p_name, void (^p_do)(NSString *))
{
	[[NSDistributedNotificationCenter defaultCenter]
		addObserverForName:p_name object:nil queue:nil usingBlock:^(NSNotification *p_notification) {
			p_do(p_notification.object);
		}];
}

static void InsertCharacter(NSString *p_character)
{
	[NSTextInputContext.currentInputContext.client insertText:p_character replacementRange:NSMakeRange(NSNotFound, 0)];
}

static NSString *NameOfLevel(NSInteger p_level)
{
	return p_level == NSNormalWindowLevel ? nil :
		p_level == NSFloatingWindowLevel ? @"floats" :
		p_level == NSModalPanelWindowLevel ? @"at the level of dialogs" :
		p_level == NSPopUpMenuWindowLevel ? @"at the level of menus" :
		p_level == NSStatusWindowLevel ? @"at the level of the status bar" :
		[NSString stringWithFormat:@"at level %ld", long(p_level)];
}

// The colour that is on the screen there, counted from its top left. Nil when the user does
// not let the engine see the screen: macOS would ask them, even though a program may always see
// its own windows, and snapshot_check.py looks at when the engine itself makes it ask. (The SDK
// of macOS 15 no longer names the function, which macOS has.)
static NSArray<NSNumber *> *ColourAt(CGFloat p_x, CGFloat p_y)
{
	if (!CGPreflightScreenCaptureAccess())
		return nil;

	typedef CGImageRef (*CreateImage)(CGRect, CGWindowListOption, CGWindowID, CGWindowImageOption);
	static const CreateImage s_create = CreateImage(dlsym(RTLD_DEFAULT, "CGWindowListCreateImage"));
	CGImageRef t_image = s_create == nullptr ? nullptr :
		s_create(CGRectMake(p_x, p_y, 1, 1), kCGWindowListOptionOnScreenOnly, kCGNullWindowID,
				 kCGWindowImageNominalResolution);
	if (t_image == nullptr)
		return nil;
	unsigned char t_pixel[4] = {};
	CGColorSpaceRef t_space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef t_context = CGBitmapContextCreate(t_pixel, 1, 1, 8, sizeof(t_pixel), t_space, kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(t_context, CGRectMake(0, 0, 1, 1), t_image);
	CGContextRelease(t_context);
	CGColorSpaceRelease(t_space);
	CGImageRelease(t_image);
	return @[ @(t_pixel[0]), @(t_pixel[1]), @(t_pixel[2]) ];
}

static NSDictionary *AboutWindow(NSWindow *p_window)
{
	static const struct { NSWindowStyleMask style; NSString *name; } kStyles[] =
	{
		{ NSWindowStyleMaskTitled, @"title" }, { NSWindowStyleMaskClosable, @"close box" },
		{ NSWindowStyleMaskMiniaturizable, @"minimize box" }, { NSWindowStyleMaskResizable, @"can be sized" },
		{ NSWindowStyleMaskUtilityWindow, @"small title" }, { NSWindowStyleMaskDocModalWindow, @"sheet" },
		{ NSWindowStyleMaskFullScreen, @"full screen" }, { NSWindowStyleMaskTexturedBackground, @"metal" },
		{ NSWindowStyleMaskNonactivatingPanel, @"does not activate" },
	};
	NSMutableArray<NSString *> *t_words = [NSMutableArray array];
	if (p_window.miniaturized)
		[t_words addObject:@"minimized"];
	else if (p_window.zoomed)
		[t_words addObject:@"maximized"];
	if ([p_window isKindOfClass:[NSPanel class]])
		[t_words addObject:@"panel"];
	for (const auto& t_kind : kStyles)
		if ((p_window.styleMask & t_kind.style) != 0)
			[t_words addObject:t_kind.name];
	NSButton *t_zoom = [p_window standardWindowButton:NSWindowZoomButton];
	if (t_zoom != nil && t_zoom.enabled && !t_zoom.hidden)
		[t_words addObject:@"maximize box"];
	NSString *t_level = NameOfLevel(p_window.level);
	if (t_level != nil)
		[t_words addObject:t_level];
	if (p_window.hidesOnDeactivate)
		[t_words addObject:@"hidden with the program"];
	if (!p_window.hasShadow)
		[t_words addObject:@"no shadow"];
	if (!p_window.opaque)
		[t_words addObject:@"can be seen through"];
	if (p_window.alphaValue < 1)
		[t_words addObject:[NSString stringWithFormat:@"opacity %.0f%%", p_window.alphaValue * 100]];
	if (p_window.ignoresMouseEvents)
		[t_words addObject:@"the mouse goes through"];
	if (p_window.documentEdited)
		[t_words addObject:@"has a mark for changes"];
	if (p_window.representedFilename.length > 0)
		[t_words addObject:@"has a file"];
	if (p_window.mainWindow)
		[t_words addObject:@"active"];
	if (p_window.keyWindow)
		[t_words addObject:@"has the keyboard"];

	// (macOS counts from the bottom of the first screen)
	CGFloat t_height = NSScreen.screens[0].frame.size.height;
	NSRect t_outer = p_window.frame, t_inner = [p_window contentRectForFrameRect:t_outer];
	NSMutableDictionary *t_about = [NSMutableDictionary dictionaryWithDictionary:@{
		@"name": p_window.title,
		@"at": @[ @(int(NSMinX(t_inner))), @(int(t_height - NSMaxY(t_inner))) ],
		@"size": @[ @(int(NSWidth(t_inner))), @(int(NSHeight(t_inner))) ],
		@"is": t_words,
		@"looks": ColourAt(NSMidX(t_inner), t_height - NSMidY(t_inner)) ?: NSNull.null,
	}];
	if (!NSEqualRects(t_outer, t_inner))
		t_about[@"frame"] = @[ @(int(NSMinX(t_inner) - NSMinX(t_outer))), @(int(NSMaxY(t_outer) - NSMaxY(t_inner))),
							   @(int(NSMaxX(t_outer) - NSMaxX(t_inner))), @(int(NSMinY(t_inner) - NSMinY(t_outer))) ];
	NSSize t_min = p_window.contentMinSize, t_max = p_window.contentMaxSize;
	t_about[@"limits"] = @[ @(int(t_min.width)), @(int(t_min.height)), @(int(fmin(t_max.width, 99999))),
							@(int(fmin(t_max.height, 99999))) ];
	NSWindow *t_owner = p_window.sheetParent ?: p_window.parentWindow;
	if (t_owner != nil)
		t_about[@"owner"] = t_owner.title;
	return t_about;
}

// Those on the screen, the one in front first, and then those that are minimized: a line
// for each, in this file
static void WriteWindows(NSString *p_path)
{
	NSMutableArray<NSWindow *> *t_windows = [NSMutableArray array];
	for (NSNumber *t_number in [NSWindow windowNumbersWithOptions:NSWindowNumberListAllSpaces])
	{
		// (the engine has an empty one behind all others, for what floats above them)
		NSWindow *t_window = [NSApp windowWithWindowNumber:t_number.integerValue];
		if (t_window != nil && t_window.visible && !NSIsEmptyRect(t_window.frame) &&
			![NSStringFromClass(t_window.class) isEqualToString:@"NSStatusBarWindow"])
			[t_windows addObject:t_window];
	}
	for (NSWindow *t_window in NSApp.windows)
		if (t_window.miniaturized && ![t_windows containsObject:t_window])
			[t_windows addObject:t_window];
	NSMutableData *t_lines = [NSMutableData data];
	for (NSWindow *t_window in t_windows)
	{
		[t_lines appendData:[@"WINDOW " dataUsingEncoding:NSUTF8StringEncoding]];
		[t_lines appendData:[NSJSONSerialization dataWithJSONObject:AboutWindow(t_window) options:NSJSONWritingSortedKeys error:nil]];
		[t_lines appendData:[@"\n" dataUsingEncoding:NSUTF8StringEncoding]];
	}
	[t_lines writeToFile:p_path atomically:YES];
}

// WHAT TITLE
static void DoWithWindow(NSString *p_what)
{
	NSRange t_space = [p_what rangeOfString:@" "];
	NSString *t_word = [p_what substringToIndex:t_space.location], *t_title = [p_what substringFromIndex:NSMaxRange(t_space)];
	for (NSWindow *t_window in NSApp.windows)
	{
		if (![t_window.title isEqualToString:t_title] || !(t_window.visible || t_window.miniaturized))
			continue;
		if ([t_word isEqualToString:@"minimize"])
			[t_window performMiniaturize:nil];
		else if ([t_word isEqualToString:@"close"])
			[t_window performClose:nil];
		else if (![t_word isEqualToString:@"show"])
			[t_window performZoom:nil];
		else if (t_window.miniaturized)
			[t_window deminiaturize:nil];
		else
		{
			[NSApp activateIgnoringOtherApps:YES];
			[t_window makeKeyAndOrderFront:nil];
		}
		break;
	}
}

__attribute__((constructor)) static void Start()
{
	Listen(@"OXTInputCheckInsert", ^(NSString *p_character) { InsertCharacter(p_character); });
	Listen(@"OXTWindowCheckList", ^(NSString *p_path) { WriteWindows(p_path); });
	Listen(@"OXTWindowCheckDo", ^(NSString *p_what) { DoWithWindow(p_what); });
}
