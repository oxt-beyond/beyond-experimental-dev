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

// Another program on a Mac, for the checks of the clipboard, of drag and drop
// (mac_exchange_check.py), of the keys and the mouse (input_check.py) and of the windows
// (window_check.py): what an engine gives to it, and what it takes from it.
//
//   mac_peer offer FORM=FILE[:HOW]... [+ FORM=FILE[:HOW]...]...
//       copies an item with these forms, and another one after each "+", until its
//       input ends. Each form is made when somebody asks for it, as many programs do
//       ("now": at once; "refuse": never).
//   mac_peer offer-old FORM=FILE[:HOW]...
//       the same as programs did before Mac OS X 10.6, and some still do: the forms
//       are those of the whole pasteboard, and have names of any kind
//   mac_peer read FORM FILE
//       reads one form into FILE ("FORMATS": the names of the forms, "FILES": the
//       paths of the files)
//   mac_peer drag X,Y ACTIONS FORM=FILE[:HOW]...
//       drags these forms to that place, says "THERE", and drops them when its input
//       has a line; ACTIONS are what it allows ("copy,move,link")
//   mac_peer over X,Y ACTIONS FORM=FILE[:HOW]...
//       drags them over that place, and away again
//   mac_peer target X,Y,WIDTH,HEIGHT ACTION FORM FILE
//       opens a window that takes this form from what is dropped on it, and says
//       that it did ACTION with it (copy, move, link, none)
//   mac_peer mouse X,Y[:down|:up]...
//       moves the mouse there
//   mac_peer input
//       types and clicks, as the lines of its input say: "down KEY", "up KEY", "hold
//       KEY" (one that is down comes again and again), "type NUMBER" (a character),
//       "insert NUMBER" (one without a key: mac_insert.mm puts it into the text), "move X
//       Y", "press N", "release N", "tap X Y" (all three in one go, and never the second
//       click of two, for many clicks: theme_check.py), "wheel DIRECTION" (or two:
//       "down+left"), "wait MILLISECONDS", "leave" (a window of this program is clicked)
//       and "come back" (to where the mouse was, with a click). input_check.py has the
//       names of the keys. At "end" it writes "DONE" and the longest time, in
//       milliseconds, from one "press" to the next with no "wait" between them.
//       "windows" says which windows the engine has on the screen, and "taskbar WHAT
//       TITLE" does with one what its buttons and the Dock do ("show", "minimize",
//       "maximize", "restore", "close"; window_check.py): mac_insert.mm does both, in the
//       engine. "screens WIDTH,HEIGHT,X,Y..." gives the main screen that size and puts
//       others beside it, which nobody can see, until this program ends (screen_check.py).
//       "desktop FILE" shows this picture behind the windows of all programs, and "panel none X
//       Y WIDTH HEIGHT" a black window in front of them, until "no desktop" and "no panel"
//       (snapshot_check.py)
//   mac_peer alone PROGRAM WORD...
//       becomes this program, as if a user had started it: macOS lets it do what they have
//       allowed it, and not what they have allowed the program that runs the check
//
// Places are on the screen, from its top left.
//
// What happens is written to the output, one line each: "READY", "ASKED form",
// "GOT bytes", "NOTHING", "ENTER actions forms", "LEAVE", "DROPPED action",
// "THERE", "FINISHED action", "WINDOW" and what is known of it (JSON).
//
// mac_exchange_check.py builds it.

#import <Cocoa/Cocoa.h>

#include <crt_externs.h>
#include <dlfcn.h>
#include <math.h>
#include <spawn.h>
#include <stdio.h>
#include <unistd.h>

#include <atomic>
#include <thread>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

static void Say(NSString *p_line)
{
	NSData *t_bytes = [[p_line stringByAppendingString:@"\n"] dataUsingEncoding:NSUTF8StringEncoding];
	fwrite(t_bytes.bytes, 1, t_bytes.length, stdout);
	fflush(stdout);
}

[[noreturn]] static void Fail(NSString *p_what)
{
	Say([@"FAILED " stringByAppendingString:p_what]);
	exit(2);
}

// Does this when the input ends
static void WhenInputEnds(dispatch_block_t p_what)
{
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
		char t_buffer[64];
		while (read(0, t_buffer, sizeof(t_buffer)) > 0)
			;
		dispatch_async(dispatch_get_main_queue(), p_what);
	});
}

static const struct { NSDragOperation operation; NSString *name; } kActions[] =
{
	{ NSDragOperationCopy, @"copy" }, { NSDragOperationMove, @"move" }, { NSDragOperationLink, @"link" },
};

static NSDragOperation OperationsFrom(NSString *p_names)
{
	NSDragOperation t_operations = NSDragOperationNone;
	for (const auto& t_action : kActions)
		if ([p_names containsString:t_action.name])
			t_operations |= t_action.operation;
	return t_operations;
}

static NSString *NamesOf(NSDragOperation p_operations)
{
	NSMutableArray *t_names = [NSMutableArray array];
	for (const auto& t_action : kActions)
		if ((p_operations & t_action.operation) != 0)
			[t_names addObject:t_action.name];
	return t_names.count == 0 ? @"none" : [t_names componentsJoinedByString:@","];
}

////////////////////////////////////////////////////////////////////////////////

@interface Form : NSObject
@property (copy) NSString *type;
@property (copy) NSString *how;
@property (strong) NSData *data;
@end

@implementation Form
@end

// FORM=FILE[:HOW]
static Form *FormFrom(NSString *p_text)
{
	NSRange t_equals = [p_text rangeOfString:@"="];
	if (t_equals.location == NSNotFound)
		Fail([@"understanding " stringByAppendingString:p_text]);
	Form *t_form = [[Form alloc] init];
	t_form.type = [p_text substringToIndex:t_equals.location];
	NSArray *t_parts = [[p_text substringFromIndex:NSMaxRange(t_equals)] componentsSeparatedByString:@":"];
	t_form.how = t_parts.count > 1 ? t_parts[1] : @"";
	t_form.data = [NSData dataWithContentsOfFile:t_parts[0]];
	if (t_form.data == nil)
		Fail([@"reading " stringByAppendingString:t_parts[0]]);
	return t_form;
}

// Makes the forms when they are asked for
@interface Provider : NSObject <NSPasteboardItemDataProvider>
@property (strong) NSMutableArray<Form *> *forms;
@end

@implementation Provider

- (instancetype)init
{
	if ((self = [super init]) != nil)
		_forms = [NSMutableArray array];
	return self;
}

- (Form *)asked:(NSString *)type
{
	for (Form *t_form in self.forms)
		if ([t_form.type isEqualToString:type])
		{
			Say([@"ASKED " stringByAppendingString:type]);
			return [t_form.how isEqualToString:@"refuse"] ? nil : t_form;
		}
	return nil;
}

- (void)pasteboard:(NSPasteboard *)pasteboard item:(NSPasteboardItem *)item provideDataForType:(NSString *)type
{
	Form *t_form = [self asked:type];
	if (t_form != nil)
		[item setData:t_form.data forType:type];
}

// (As the owner of a pasteboard, for "offer-old")
- (void)pasteboard:(NSPasteboard *)sender provideDataForType:(NSString *)type
{
	Form *t_form = [self asked:type];
	if (t_form != nil)
		[sender setData:t_form.data forType:type];
}

@end

// (Nothing else keeps these)
static NSMutableArray *s_providers = nil;

static NSArray<NSPasteboardItem *> *ItemsFrom(NSArray<NSString *> *p_args, NSUInteger p_first)
{
	NSMutableArray *t_items = [NSMutableArray array];
	Provider *t_provider = nil;
	for (NSUInteger i = p_first; i <= p_args.count; i++)
	{
		if (i < p_args.count && ![p_args[i] isEqualToString:@"+"])
		{
			if (t_provider == nil)
				t_provider = [[Provider alloc] init];
			[t_provider.forms addObject:FormFrom(p_args[i])];
			continue;
		}
		if (t_provider == nil)
			continue;

		NSPasteboardItem *t_item = [[NSPasteboardItem alloc] init];
		NSMutableArray *t_later = [NSMutableArray array];
		for (Form *t_form in t_provider.forms)
			if (![t_form.how isEqualToString:@"now"])
				[t_later addObject:t_form.type];
		if (t_later.count > 0)
			[t_item setDataProvider:t_provider forTypes:t_later];
		for (Form *t_form in t_provider.forms)
			if ([t_form.how isEqualToString:@"now"])
				[t_item setData:t_form.data forType:t_form.type];
		[t_items addObject:t_item];
		[s_providers addObject:t_provider];
		t_provider = nil;
	}
	return t_items;
}

////////////////////////////////////////////////////////////////////////////////

static void KeepOffering(NSPasteboard *p_board)
{
	NSInteger t_count = p_board.changeCount;
	Say(@"READY");
	WhenInputEnds(^{
		if (p_board.changeCount == t_count)
			[p_board clearContents];
		exit(0);
	});
	[NSApp run];
}

static void Offer(NSArray<NSString *> *p_args)
{
	NSPasteboard *t_board = [NSPasteboard generalPasteboard];
	[t_board clearContents];
	if (![t_board writeObjects:ItemsFrom(p_args, 1)])
		Fail(@"copying");
	KeepOffering(t_board);
}

static void OfferOld(NSArray<NSString *> *p_args)
{
	Provider *t_provider = [[Provider alloc] init];
	NSMutableArray *t_types = [NSMutableArray array];
	for (NSUInteger i = 1; i < p_args.count; i++)
	{
		Form *t_form = FormFrom(p_args[i]);
		[t_provider.forms addObject:t_form];
		[t_types addObject:t_form.type];
	}
	[s_providers addObject:t_provider];

	NSPasteboard *t_board = [NSPasteboard generalPasteboard];
	[t_board declareTypes:t_types owner:t_provider];
	for (Form *t_form in t_provider.forms)
		if ([t_form.how isEqualToString:@"now"])
			[t_board setData:t_form.data forType:t_form.type];
	KeepOffering(t_board);
}

static NSData *TakeFrom(NSPasteboard *p_board, NSString *p_form)
{
	if ([p_form isEqualToString:@"FORMATS"])
	{
		NSMutableString *t_types = [NSMutableString string];
		for (NSPasteboardItem *t_item in p_board.pasteboardItems)
			for (NSString *t_type in t_item.types)
				[t_types appendFormat:@"%@\n", t_type];
		return [t_types dataUsingEncoding:NSUTF8StringEncoding];
	}
	if ([p_form isEqualToString:@"FILES"])
	{
		NSMutableString *t_paths = [NSMutableString string];
		for (NSURL *t_url in [p_board readObjectsForClasses:@[ [NSURL class] ] options:nil])
			[t_paths appendFormat:@"%@\n", t_url.path];
		return [t_paths dataUsingEncoding:NSUTF8StringEncoding];
	}
	return [p_board dataForType:p_form];
}

static void Take(NSPasteboard *p_board, NSString *p_form, NSString *p_file)
{
	NSData *t_data = TakeFrom(p_board, p_form);
	if (t_data == nil)
	{
		Say(@"NOTHING");
		return;
	}
	if (![t_data writeToFile:p_file atomically:YES])
		Fail([@"writing " stringByAppendingString:p_file]);
	Say([NSString stringWithFormat:@"GOT %lu", (unsigned long)t_data.length]);
}

////////////////////////////////////////////////////////////////////////////////

static CGPoint PlaceFrom(NSString *p_text)
{
	NSArray *t_parts = [[p_text componentsSeparatedByString:@":"][0] componentsSeparatedByString:@","];
	if (t_parts.count < 2)
		Fail([@"understanding the place " stringByAppendingString:p_text]);
	return CGPointMake([t_parts[0] doubleValue], [t_parts[1] doubleValue]);
}

static void Post(CGEventType p_type, CGPoint p_place)
{
	CGEventRef t_event = CGEventCreateMouseEvent(NULL, p_type, p_place, kCGMouseButtonLeft);
	if (t_event == NULL)
		Fail(@"making an event of the mouse");
	if (p_type == kCGEventLeftMouseDown || p_type == kCGEventLeftMouseUp)
		CGEventSetIntegerValueField(t_event, kCGMouseEventClickState, 1);
	CGEventPost(kCGHIDEventTap, t_event);
	CFRelease(t_event);
	usleep(50000);
}

static void Move(CGPoint p_from, CGPoint p_to, bool p_is_down)
{
	for (int i = 1; i <= 8; i++)
		Post(p_is_down ? kCGEventLeftMouseDragged : kCGEventMouseMoved,
			 CGPointMake(round(p_from.x + (p_to.x - p_from.x) * i / 8), round(p_from.y + (p_to.y - p_from.y) * i / 8)));
}

static void Mouse(NSArray<NSString *> *p_args)
{
	bool t_is_down = CGEventSourceButtonState(kCGEventSourceStateCombinedSessionState, kCGMouseButtonLeft);
	for (NSUInteger i = 1; i < p_args.count; i++)
	{
		CGPoint t_place = PlaceFrom(p_args[i]);
		Post(t_is_down ? kCGEventLeftMouseDragged : kCGEventMouseMoved, t_place);
		if ([p_args[i] hasSuffix:@":down"] || [p_args[i] hasSuffix:@":up"])
		{
			t_is_down = [p_args[i] hasSuffix:@":down"];
			Post(t_is_down ? kCGEventLeftMouseDown : kCGEventLeftMouseUp, t_place);
		}
	}
	usleep(200000);
}

// A window at this place of the screen, over all others
static NSWindow *OpenWindow(CGRect p_rect, NSView *p_view)
{
	CGFloat t_height = NSScreen.screens[0].frame.size.height;
	NSRect t_rect = NSMakeRect(p_rect.origin.x, t_height - CGRectGetMaxY(p_rect), p_rect.size.width, p_rect.size.height);
	NSWindow *t_window = [[NSWindow alloc] initWithContentRect:t_rect styleMask:NSWindowStyleMaskBorderless
													   backing:NSBackingStoreBuffered defer:NO];
	t_window.releasedWhenClosed = NO;
	t_window.level = NSStatusWindowLevel;
	t_window.backgroundColor = [NSColor whiteColor];
	t_window.contentView = p_view;
	[t_window orderFrontRegardless];
	// (Nothing else keeps it)
	[s_providers addObject:t_window];
	return t_window;
}

// How far it is with what is dragged, for the thread that has the mouse. The place where
// it is dragged to is from the bottom left of the screen, as the dragging session has it
static std::atomic<bool> s_drag_has_begun{false}, s_drag_is_there{false};
static NSPoint s_drag_end;

// Waits for this, at most five seconds
static void WaitFor(const std::atomic<bool>& p_what)
{
	for (int i = 0; i < 500 && !p_what; i++)
		usleep(10000);
}

@interface SourceView : NSView <NSDraggingSource>
@property (strong) NSArray<NSPasteboardItem *> *items;
@property NSDragOperation allowed;
@end

@implementation SourceView

- (BOOL)acceptsFirstMouse:(NSEvent *)event
{
	return YES;
}

- (void)mouseDown:(NSEvent *)event
{
	NSImage *t_image = [[NSImage alloc] initWithSize:NSMakeSize(16, 16)];
	[t_image lockFocus];
	[[NSColor grayColor] set];
	NSRectFill(NSMakeRect(0, 0, 16, 16));
	[t_image unlockFocus];

	NSPoint t_place = [self convertPoint:event.locationInWindow fromView:nil];
	NSMutableArray *t_dragged = [NSMutableArray array];
	for (NSPasteboardItem *t_item in self.items)
	{
		NSDraggingItem *t_one = [[NSDraggingItem alloc] initWithPasteboardWriter:t_item];
		[t_one setDraggingFrame:NSMakeRect(t_place.x, t_place.y, 16, 16) contents:t_image];
		[t_dragged addObject:t_one];
	}
	NSDraggingSession *t_session = [self beginDraggingSessionWithItems:t_dragged event:event source:self];
	t_session.animatesToStartingPositionsOnCancelOrFail = NO;
}

- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context
{
	return self.allowed;
}

- (void)draggingSession:(NSDraggingSession *)session willBeginAtPoint:(NSPoint)point
{
	s_drag_has_begun = true;
}

- (void)draggingSession:(NSDraggingSession *)session movedToPoint:(NSPoint)point
{
	NSPoint t_place = session.draggingLocation;
	if (hypot(t_place.x - s_drag_end.x, t_place.y - s_drag_end.y) < 3)
		s_drag_is_there = true;
}

- (void)draggingSession:(NSDraggingSession *)session endedAtPoint:(NSPoint)point operation:(NSDragOperation)operation
{
	Say([@"FINISHED " stringByAppendingString:NamesOf(operation)]);
	dispatch_async(dispatch_get_main_queue(), ^{ exit(0); });
}

@end

static void Drag(NSArray<NSString *> *p_args, bool p_drop)
{
	CGPoint t_place = PlaceFrom(p_args[1]);
	SourceView *t_view = [[SourceView alloc] init];
	t_view.allowed = OperationsFrom(p_args[2]);
	t_view.items = ItemsFrom(p_args, 3);

	// The mouse is pressed in a window of this program
	CGRect t_rect = CGRectMake(700, 550, 80, 80);
	OpenWindow(t_rect, t_view);
	CGPoint t_start = CGPointMake(CGRectGetMidX(t_rect), CGRectGetMidY(t_rect));
	CGPoint t_end = CGPointMake(t_place.x + 3, t_place.y + 2);
	s_drag_end = NSMakePoint(t_end.x, NSScreen.screens[0].frame.size.height - t_end.y);
	std::thread([=]()
	{
		usleep(300000);
		Post(kCGEventMouseMoved, t_start);
		Post(kCGEventLeftMouseDown, t_start);
		// (On a busy computer that takes a while, and so does the rest: the mouse
		// was up again before the window under it had said what it takes)
		WaitFor(s_drag_has_begun);
		usleep(50000);
		Move(t_start, t_place, true);
		Post(kCGEventLeftMouseDragged, CGPointMake(t_place.x + 2, t_place.y + 1));
		usleep(150000);
		Post(kCGEventLeftMouseDragged, t_end);
		WaitFor(s_drag_is_there);
		usleep(150000);
		Say(@"THERE");
		if (p_drop)
		{
			char t_line[64];
			fgets(t_line, sizeof(t_line), stdin);
		}
		else
			Move(t_end, t_start, true);
		usleep(150000);
		CGPoint t_let_go = p_drop ? t_end : t_start;
		Post(kCGEventLeftMouseUp, t_let_go);

		// The system says at once that the drag is over, and this program ends (endedAtPoint).
		// Once in a hundred runs on GitHub's Macs it had not in ten seconds, for a window that
		// closed itself as it was dragged across it, and later for a text that was dropped. What
		// the system knows of the button says more then: if it is still down, letting it go was
		// lost. If it is up, the drag did not hear of it. It is let go again for both
		sleep(10);
		bool t_is_down = CGEventSourceButtonState(kCGEventSourceStateCombinedSessionState, kCGMouseButtonLeft);
		Say(t_is_down ? @"LATE the button is still down" : @"LATE the button is up");
		Post(kCGEventLeftMouseUp, t_let_go);
		sleep(10);

		// (The mouse went nowhere, or no window took what was dragged)
		Fail([NSString stringWithFormat:@"dragging: it %s, and the mouse %s", s_drag_has_begun ? "has begun" : "has not begun",
								s_drag_is_there ? "got there" : "did not get there"]);
	}).detach();
	[NSApp run];
}

@interface TargetView : NSView
@property NSDragOperation action;
@property (copy) NSString *form;
@property (copy) NSString *file;
@end

@implementation TargetView

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender
{
	Say([NSString stringWithFormat:@"ENTER %@ %@", NamesOf(sender.draggingSourceOperationMask),
								   [sender.draggingPasteboard.types componentsJoinedByString:@"|"]]);
	return self.action;
}

- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender
{
	return self.action;
}

- (void)draggingExited:(id<NSDraggingInfo>)sender
{
	Say(@"LEAVE");
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender
{
	Take(sender.draggingPasteboard, self.form, self.file);
	Say([@"DROPPED " stringByAppendingString:NamesOf(self.action)]);
	return YES;
}

@end

static void OpenTarget(NSArray<NSString *> *p_args)
{
	NSArray *t_place = [p_args[1] componentsSeparatedByString:@","];
	if (t_place.count != 4)
		Fail(@"reading the place");
	TargetView *t_view = [[TargetView alloc] init];
	t_view.action = OperationsFrom(p_args[2]);
	t_view.form = p_args[3];
	t_view.file = p_args[4];
	[t_view registerForDraggedTypes:@[ @"public.data", @"public.item", @"com.runrev.livecode.private" ]];
	OpenWindow(CGRectMake([t_place[0] doubleValue], [t_place[1] doubleValue], [t_place[2] doubleValue], [t_place[3] doubleValue]), t_view);
	dispatch_async(dispatch_get_main_queue(), ^{ Say(@"READY"); });
	WhenInputEnds(^{ exit(0); });
	[NSApp run];
}

////////////////////////////////////////////////////////////////////////////////

// The numbers of the keys of input_check.py, which are places on an American keyboard
// (HIToolbox/Events.h)
static const struct { const char *name; CGKeyCode code; CGEventFlags modifier; } kKeys[] =
{
	{ "a", 0 }, { "s", 1 }, { "d", 2 }, { "f", 3 }, { "h", 4 }, { "g", 5 }, { "z", 6 }, { "x", 7 }, { "c", 8 },
	{ "v", 9 }, { "b", 11 }, { "q", 12 }, { "w", 13 }, { "e", 14 }, { "r", 15 }, { "y", 16 }, { "t", 17 },
	{ "1", 18 }, { "2", 19 }, { "3", 20 }, { "4", 21 }, { "6", 22 }, { "5", 23 }, { "equals", 24 }, { "9", 25 },
	{ "7", 26 }, { "minus", 27 }, { "8", 28 }, { "0", 29 }, { "o", 31 }, { "u", 32 }, { "i", 34 }, { "p", 35 },
	{ "return", 36 }, { "l", 37 }, { "j", 38 }, { "k", 40 }, { "comma", 43 }, { "n", 45 }, { "m", 46 },
	{ "period", 47 }, { "tab", 48 }, { "space", 49 }, { "backspace", 51 }, { "escape", 53 },
	{ "command", 55, kCGEventFlagMaskCommand }, { "shift", 56, kCGEventFlagMaskShift },
	{ "capsLock", 57, kCGEventFlagMaskAlphaShift }, { "alt", 58, kCGEventFlagMaskAlternate },
	{ "control", 59, kCGEventFlagMaskControl }, { "keypadPoint", 65 }, { "keypadTimes", 67 }, { "keypadPlus", 69 },
	{ "keypadDivide", 75 }, { "enter", 76 }, { "keypadMinus", 78 }, { "keypad0", 82 }, { "keypad1", 83 },
	{ "keypad2", 84 }, { "keypad3", 85 }, { "keypad4", 86 }, { "keypad5", 87 }, { "keypad6", 88 }, { "keypad7", 89 },
	{ "keypad8", 91 }, { "keypad9", 92 }, { "f5", 96 }, { "f6", 97 }, { "f7", 98 }, { "f3", 99 }, { "f8", 100 },
	{ "f9", 101 }, { "f11", 103 }, { "f10", 109 }, { "menu", 110 }, { "f12", 111 }, { "insert", 114 }, { "home", 115 },
	{ "pageUp", 116 }, { "delete", 117 }, { "f4", 118 }, { "end", 119 }, { "f2", 120 }, { "pageDown", 121 },
	{ "f1", 122 }, { "left", 123 }, { "right", 124 }, { "down", 125 }, { "up", 126 },
};
// (a new event also has those of the keys before it, and so could each of these be left over)
static const CGEventFlags kAllFlags = kCGEventFlagMaskCommand | kCGEventFlagMaskShift | kCGEventFlagMaskAlphaShift |
	kCGEventFlagMaskAlternate | kCGEventFlagMaskControl | kCGEventFlagMaskNumericPad | kCGEventFlagMaskSecondaryFn;

// What a keyboard says of a key beside the modifiers: that it is on the keypad, or one that
// a small keyboard has only with Fn. An arrow is both
static CGEventFlags FlagsOf(CGKeyCode p_code)
{
	if (p_code >= 123 && p_code <= 126)
		return kCGEventFlagMaskNumericPad | kCGEventFlagMaskSecondaryFn;
	if (p_code >= 65 && p_code <= 92)
		return kCGEventFlagMaskNumericPad;
	return p_code >= 96 ? kCGEventFlagMaskSecondaryFn : 0;
}

// What is down, and where the mouse is
static CGEventFlags s_flags = 0;
static int s_button = 0;
static CGPoint s_place;

static void PostEvent(CGEventRef p_event, CGEventFlags p_flags = 0)
{
	if (p_event == NULL)
		Fail(@"making an event");
	CGEventSetFlags(p_event, (CGEventGetFlags(p_event) & ~kAllFlags) | s_flags | p_flags);
	CGEventPost(kCGHIDEventTap, p_event);
	CFRelease(p_event);
}

static void PostKey(NSString *p_key, bool p_is_down, bool p_is_again)
{
	for (const auto& t_key : kKeys)
	{
		if (![p_key isEqualToString:@(t_key.name)])
			continue;
		// (it locks when it is pressed, and nothing comes when it is let go)
		bool t_locks = t_key.modifier == kCGEventFlagMaskAlphaShift;
		if (t_locks && !p_is_down)
			return;
		if (t_locks)
			s_flags ^= t_key.modifier;
		else if (p_is_down)
			s_flags |= t_key.modifier;
		else
			s_flags &= ~t_key.modifier;
		CGEventRef t_event = CGEventCreateKeyboardEvent(NULL, t_key.code, p_is_down);
		if (t_event != NULL && t_key.modifier != 0)
			CGEventSetType(t_event, kCGEventFlagsChanged);
		if (t_event != NULL && p_is_again)
			CGEventSetIntegerValueField(t_event, kCGKeyboardEventAutorepeat, 1);
		PostEvent(t_event, FlagsOf(t_key.code));
		return;
	}
	Fail([@"finding the key " stringByAppendingString:p_key]);
}

// The mouse moves (0), or a button is pressed (1) or let go (-1)
static void PostMouse(int p_what, int p_button, bool p_alone = false)
{
	static const CGEventType kTypes[3][3] =
	{
		{ kCGEventLeftMouseUp, kCGEventOtherMouseUp, kCGEventRightMouseUp },
		{ kCGEventLeftMouseDragged, kCGEventOtherMouseDragged, kCGEventRightMouseDragged },
		{ kCGEventLeftMouseDown, kCGEventOtherMouseDown, kCGEventRightMouseDown },
	};
	// (macOS counts from 0, and the right one before the middle one)
	static const int kButtons[] = { kCGMouseButtonLeft, kCGMouseButtonCenter, kCGMouseButtonRight, 3, 4 };
	static int s_clicks = 0, s_last_button = 0;
	static CGPoint s_last_place;
	static NSTimeInterval s_last_time = 0;

	if (p_button == 0)
		PostEvent(CGEventCreateMouseEvent(NULL, kCGEventMouseMoved, s_place, kCGMouseButtonLeft));
	if (p_button == 0)
		return;
	if (p_what == 1)
	{
		// (a mouse's driver counts the clicks)
		NSTimeInterval t_now = NSProcessInfo.processInfo.systemUptime;
		bool t_is_next = !p_alone && p_button == s_last_button && t_now - s_last_time < NSEvent.doubleClickInterval &&
			fabs(s_place.x - s_last_place.x) < 5 && fabs(s_place.y - s_last_place.y) < 5;
		s_clicks = t_is_next ? s_clicks + 1 : 1;
		s_last_button = p_button;
		s_last_place = s_place;
		s_last_time = t_now;
	}
	int t_column = p_button == 1 ? 0 : p_button == 3 ? 2 : 1;
	CGEventRef t_event = CGEventCreateMouseEvent(NULL, kTypes[p_what + 1][t_column], s_place, CGMouseButton(kButtons[p_button - 1]));
	if (t_event != NULL && p_what != 0)
		CGEventSetIntegerValueField(t_event, kCGMouseEventClickState, s_clicks);
	PostEvent(t_event);
}

// The character with this number, as input_check.py writes it
static NSString *CharacterFrom(NSString *p_number)
{
	UTF32Char t_number = NSSwapHostIntToLittle(uint32_t(strtoul(p_number.UTF8String, NULL, 16)));
	return [[NSString alloc] initWithBytes:&t_number length:sizeof(t_number) encoding:NSUTF32LittleEndianStringEncoding];
}

// Asks mac_insert.mm, which is in the engine
static void AskEngine(NSString *p_name, NSString *p_what)
{
	[[NSDistributedNotificationCenter defaultCenter] postNotificationName:p_name object:p_what userInfo:nil
														deliverImmediately:YES];
}

static void SayWindows()
{
	NSString *t_path = [NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
	AskEngine(@"OXTWindowCheckList", t_path);
	NSString *t_lines = nil;
	for (int i = 0; t_lines == nil && i < 1000; i++)
	{
		usleep(5000);
		t_lines = [NSString stringWithContentsOfFile:t_path encoding:NSUTF8StringEncoding error:nil];
	}
	if (t_lines == nil)
		Fail(@"hearing from the engine about its windows");
	unlink(t_path.fileSystemRepresentation);
	for (NSString *t_line in [t_lines componentsSeparatedByString:@"\n"])
		if (t_line.length > 0)
			Say(t_line);
}

// A screen that only macOS sees, with these classes of its own (since macOS 11), which no
// header has
@interface CGVirtualDisplayMode : NSObject
- (instancetype)initWithWidth:(NSUInteger)width height:(NSUInteger)height refreshRate:(double)rate;
@end

@interface CGVirtualDisplaySettings : NSObject
@property(retain) NSArray *modes;
@end

@interface CGVirtualDisplayDescriptor : NSObject
@property(retain) dispatch_queue_t queue;
@property(retain) NSString *name;
@property unsigned int maxPixelsWide, maxPixelsHigh, productID, vendorID, serialNum;
@property CGSize sizeInMillimeters;
@end

@interface CGVirtualDisplay : NSObject
- (instancetype)initWithDescriptor:(CGVirtualDisplayDescriptor *)descriptor;
- (BOOL)applySettings:(CGVirtualDisplaySettings *)settings;
@property(readonly) unsigned int displayID;
@end

// It is there as long as something holds it
static CGVirtualDisplay *MakeScreen(unsigned int p_number)
{
	CGVirtualDisplayDescriptor *t_about = [[NSClassFromString(@"CGVirtualDisplayDescriptor") alloc] init];
	t_about.queue = dispatch_get_main_queue();
	t_about.name = [NSString stringWithFormat:@"Screen %u", p_number];
	t_about.maxPixelsWide = 2560;
	t_about.maxPixelsHigh = 1600;
	t_about.sizeInMillimeters = CGSizeMake(340, 210);
	t_about.vendorID = 0x3456;
	t_about.productID = 0x1234;
	t_about.serialNum = p_number;
	CGVirtualDisplay *t_screen = [[NSClassFromString(@"CGVirtualDisplay") alloc] initWithDescriptor:t_about];

	NSMutableArray *t_modes = [NSMutableArray array];
	const int kSizes[][2] = { { 1024, 768 }, { 1280, 1024 }, { 800, 600 } };
	for (const auto& t_size : kSizes)
		[t_modes addObject:[[NSClassFromString(@"CGVirtualDisplayMode") alloc] initWithWidth:t_size[0] height:t_size[1]
																				refreshRate:60]];
	CGVirtualDisplaySettings *t_settings = [[NSClassFromString(@"CGVirtualDisplaySettings") alloc] init];
	t_settings.modes = t_modes;
	if (t_screen == nil || ![t_screen applySettings:t_settings])
		Fail(@"making another screen");
	return t_screen;
}

static void SizeScreen(CGDisplayConfigRef p_change, CGDirectDisplayID p_screen, size_t p_width, size_t p_height)
{
	NSMutableArray<NSString *> *t_sizes = [NSMutableArray array];
	NSArray *t_modes = CFBridgingRelease(CGDisplayCopyAllDisplayModes(p_screen, NULL));
	for (id t_item in t_modes)
	{
		CGDisplayModeRef t_mode = (__bridge CGDisplayModeRef)t_item;
		if (CGDisplayModeGetWidth(t_mode) == p_width && CGDisplayModeGetHeight(t_mode) == p_height)
		{
			CGConfigureDisplayWithDisplayMode(p_change, p_screen, t_mode, NULL);
			return;
		}
		NSString *t_size = [NSString stringWithFormat:@"%zux%zu", CGDisplayModeGetWidth(t_mode), CGDisplayModeGetHeight(t_mode)];
		if (![t_sizes containsObject:t_size])
			[t_sizes addObject:t_size];
	}
	Fail([NSString stringWithFormat:@"making a screen %zux%zu: it can be %@", p_width, p_height,
			[t_sizes componentsJoinedByString:@", "]]);
}

// The screens are these as long as this program runs, each "WIDTH,HEIGHT,X,Y": the main one
// first, from whose top left macOS counts
static void SetScreens(NSArray<NSString *> *p_screens)
{
	static const CGDirectDisplayID s_main = CGMainDisplayID();
	static NSMutableArray<CGVirtualDisplay *> *s_others = [NSMutableArray array];
	while (s_others.count + 1 > p_screens.count)
		[s_others removeLastObject];
	while (s_others.count + 1 < p_screens.count)
		[s_others addObject:MakeScreen(unsigned(s_others.count + 1))];

	// (one comes or goes a moment later)
	uint32_t t_count = 0;
	for (int i = 0; i < 200; i++)
	{
		if (CGGetActiveDisplayList(0, NULL, &t_count) == kCGErrorSuccess && t_count == p_screens.count)
			break;
		usleep(50000);
	}
	if (t_count != p_screens.count)
		Fail([NSString stringWithFormat:@"having %lu screens: there are %u", (unsigned long)p_screens.count, t_count]);
	// (and what sizes it can have, a moment after that)
	for (CGVirtualDisplay *t_other in s_others)
		for (int i = 0; i < 200; i++)
		{
			NSArray *t_modes = CFBridgingRelease(CGDisplayCopyAllDisplayModes(t_other.displayID, NULL));
			if (t_modes.count != 0)
				break;
			usleep(50000);
		}

	NSMutableArray<NSValue *> *t_wanted = [NSMutableArray array];
	CGDisplayConfigRef t_change;
	CGBeginDisplayConfiguration(&t_change);
	for (NSUInteger i = 0; i < p_screens.count; i++)
	{
		NSArray<NSString *> *t_numbers = [p_screens[i] componentsSeparatedByString:@","];
		if (t_numbers.count != 4)
			Fail([@"understanding the screen " stringByAppendingString:p_screens[i]]);
		CGDirectDisplayID t_screen = i == 0 ? s_main : s_others[i - 1].displayID;
		SizeScreen(t_change, t_screen, size_t(t_numbers[0].intValue), size_t(t_numbers[1].intValue));
		CGConfigureDisplayOrigin(t_change, t_screen, t_numbers[2].intValue, t_numbers[3].intValue);
		[t_wanted addObject:[NSValue valueWithRect:NSMakeRect(t_numbers[2].intValue, t_numbers[3].intValue,
															  t_numbers[0].intValue, t_numbers[1].intValue)]];
	}
	if (CGCompleteDisplayConfiguration(t_change, kCGConfigureForAppOnly) != kCGErrorSuccess)
		Fail([@"placing the screens " stringByAppendingString:[p_screens componentsJoinedByString:@" "]]);

	NSMutableString *t_now = [NSMutableString string];
	for (int i = 0; i < 100; i++)
	{
		bool t_is_so = true;
		[t_now setString:@""];
		for (NSUInteger j = 0; j < p_screens.count; j++)
		{
			NSRect t_rect = NSRectFromCGRect(CGDisplayBounds(j == 0 ? s_main : s_others[j - 1].displayID));
			[t_now appendFormat:@" %@", NSStringFromRect(t_rect)];
			t_is_so = t_is_so && NSEqualRects(t_rect, t_wanted[j].rectValue);
		}
		if (t_is_so)
			return;
		usleep(50000);
	}
	Fail([NSString stringWithFormat:@"placing the screens %@: they are%@", [p_screens componentsJoinedByString:@" "], t_now]);
}

// What a picture of the screen can have in it that is not of the engine
static NSWindow *s_desktop, *s_panel;

static void ShowDesktop(NSString *p_file)
{
	NSImage *t_image = [[NSImage alloc] initWithContentsOfFile:p_file];
	if (t_image.representations.count == 0)
		Fail([@"reading " stringByAppendingString:p_file]);
	// (a pixel of it for each of the screen, whatever the file says)
	t_image.size = NSMakeSize(t_image.representations[0].pixelsWide, t_image.representations[0].pixelsHigh);
	NSImageView *t_view = [NSImageView imageViewWithImage:t_image];
	t_view.imageScaling = NSImageScaleNone;
	s_desktop = OpenWindow(CGRectMake(0, 0, t_image.size.width, t_image.size.height), t_view);
	s_desktop.level = NSNormalWindowLevel - 1;
}

static void ShowPanel(NSArray<NSString *> *p_words)
{
	if (p_words.count != 5 || ![p_words[0] isEqualToString:@"none"])
		Fail(@"understanding where the panel is");
	s_panel = OpenWindow(CGRectMake(p_words[1].intValue, p_words[2].intValue, p_words[3].intValue, p_words[4].intValue), [[NSView alloc] init]);
	s_panel.backgroundColor = [NSColor blackColor];
	s_panel.level = NSNormalWindowLevel;
	[s_panel orderFrontRegardless];
}

static void InputLine(NSString *p_word, NSString *p_rest)
{
	static CGPoint s_before;
	if ([p_word isEqualToString:@"down"] || [p_word isEqualToString:@"up"])
		PostKey(p_rest, [p_word isEqualToString:@"down"], false);
	else if ([p_word isEqualToString:@"hold"])
	{
		// (what the keyboard itself does)
		for (int i = 0; i < 10; i++)
		{
			PostKey(p_rest, true, true);
			usleep(40000);
		}
	}
	else if ([p_word isEqualToString:@"type"])
	{
		// (one beyond 16 bits is two for macOS)
		NSString *t_character = CharacterFrom(p_rest);
		UniChar t_units[2];
		[t_character getCharacters:t_units range:NSMakeRange(0, t_character.length)];
		for (bool t_is_down : { true, false })
		{
			CGEventRef t_event = CGEventCreateKeyboardEvent(NULL, 0, t_is_down);
			if (t_event != NULL)
				CGEventKeyboardSetUnicodeString(t_event, t_character.length, t_units);
			PostEvent(t_event);
		}
	}
	else if ([p_word isEqualToString:@"insert"])
		AskEngine(@"OXTInputCheckInsert", CharacterFrom(p_rest));
	else if ([p_word isEqualToString:@"taskbar"])
		AskEngine(@"OXTWindowCheckDo", p_rest);
	else if ([p_word isEqualToString:@"windows"])
		SayWindows();
	else if ([p_word isEqualToString:@"screens"])
		SetScreens([p_rest componentsSeparatedByString:@" "]);
	else if ([p_word isEqualToString:@"desktop"])
		dispatch_sync(dispatch_get_main_queue(), ^{ ShowDesktop(p_rest); });
	else if ([p_word isEqualToString:@"panel"])
		dispatch_sync(dispatch_get_main_queue(), ^{ ShowPanel([p_rest componentsSeparatedByString:@" "]); });
	else if ([p_word isEqualToString:@"no"])
		dispatch_sync(dispatch_get_main_queue(), ^{ [([p_rest isEqualToString:@"desktop"] ? s_desktop : s_panel) orderOut:nil]; });
	else if ([p_word isEqualToString:@"program"])
		// (mac_insert.mm is in it)
		return;
	else if ([p_word isEqualToString:@"move"])
	{
		s_place = PlaceFrom([p_rest stringByReplacingOccurrencesOfString:@" " withString:@","]);
		PostMouse(0, s_button);
	}
	else if ([p_word isEqualToString:@"press"] || [p_word isEqualToString:@"release"])
	{
		int t_button = p_rest.intValue;
		if (t_button < 1 || t_button > 5)
			Fail([@"finding the button " stringByAppendingString:p_rest]);
		bool t_is_down = [p_word isEqualToString:@"press"];
		PostMouse(t_is_down ? 1 : -1, t_button);
		s_button = t_is_down ? t_button : 0;
	}
	else if ([p_word isEqualToString:@"tap"])
	{
		s_place = PlaceFrom([p_rest stringByReplacingOccurrencesOfString:@" " withString:@","]);
		PostMouse(0, 0);
		PostMouse(1, 1, true);
		PostMouse(-1, 1);
	}
	else if ([p_word isEqualToString:@"wheel"])
	{
		NSArray<NSString *> *t_ways = [p_rest componentsSeparatedByString:@"+"];
		int t_vertical = [t_ways containsObject:@"up"] ? 1 : [t_ways containsObject:@"down"] ? -1 : 0;
		int t_horizontal = [t_ways containsObject:@"left"] ? 1 : [t_ways containsObject:@"right"] ? -1 : 0;
		PostEvent(CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitLine, 2, t_vertical, t_horizontal));
	}
	else if ([p_word isEqualToString:@"leave"] || [p_word isEqualToString:@"come"])
	{
		if ([p_word isEqualToString:@"leave"])
		{
			s_before = s_place;
			s_place = CGPointMake(30, 60);
			dispatch_sync(dispatch_get_main_queue(), ^{ OpenWindow(CGRectMake(0, 30, 60, 60), [[NSView alloc] init]); });
			usleep(200000);
		}
		else
			s_place = s_before;
		PostMouse(0, 0);
		usleep(50000);
		PostMouse(1, 1);
		usleep(50000);
		PostMouse(-1, 1);
		usleep(50000);
		dispatch_sync(dispatch_get_main_queue(), ^{
			if ([p_word isEqualToString:@"leave"])
				[NSApp activateIgnoringOtherApps:YES];
			else
				[NSApp.windows makeObjectsPerformSelector:@selector(orderOut:) withObject:nil];
		});
		usleep(200000);
	}
	else
		Fail([@"knowing how to " stringByAppendingString:p_word]);
}

static void InputLines()
{
	NSTimeInterval t_pressed = 0, t_longest = 0;
	char t_buffer[200];
	while (fgets(t_buffer, sizeof(t_buffer), stdin) != NULL)
	{
		@autoreleasepool
		{
			t_buffer[strcspn(t_buffer, "\r\n")] = '\0';
			NSString *t_line = @(t_buffer);
			NSRange t_space = [t_line rangeOfString:@" "];
			NSString *t_word = t_space.length == 0 ? t_line : [t_line substringToIndex:t_space.location];
			NSString *t_rest = t_space.length == 0 ? @"" : [t_line substringFromIndex:NSMaxRange(t_space)];
			if ([t_word isEqualToString:@"end"])
			{
				Say([NSString stringWithFormat:@"DONE %d", int(t_longest * 1000)]);
				t_pressed = t_longest = 0;
				continue;
			}
			if ([t_word isEqualToString:@"wait"])
			{
				usleep(useconds_t(t_rest.intValue * 1000));
				t_pressed = 0;
				continue;
			}
			InputLine(t_word, t_rest);
			if ([t_word isEqualToString:@"press"])
			{
				NSTimeInterval t_now = NSProcessInfo.processInfo.systemUptime;
				if (t_pressed != 0)
					t_longest = fmax(t_longest, t_now - t_pressed);
				t_pressed = t_now;
			}
			// (as long as a finger is on it, or a script finds that it is up again already)
			bool t_is_down = [t_word isEqualToString:@"press"] || [t_word isEqualToString:@"down"];
			usleep(t_is_down ? 80000 : [t_word isEqualToString:@"tap"] ? 12000 : 25000);
		}
	}
	exit(0);
}

// (the main thread has the messages of this program's own window)
static void Input()
{
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0), ^{ InputLines(); });
	[NSApp run];
}

////////////////////////////////////////////////////////////////////////////////

// Becomes another program. (What macOS keeps of what a user has allowed is about the program that
// they have started, and what that starts is taken for a part of it, unless this is said)
static void BecomeAlone(const char *argv[])
{
	posix_spawnattr_t t_how;
	posix_spawnattr_init(&t_how);
	posix_spawnattr_setflags(&t_how, POSIX_SPAWN_SETEXEC);
	auto t_disclaim = reinterpret_cast<int (*)(posix_spawnattr_t *, int)>(dlsym(RTLD_DEFAULT, "responsibility_spawnattrs_setdisclaim"));
	if (t_disclaim == NULL || t_disclaim(&t_how, 1) != 0)
		Fail(@"starting a program on its own");
	posix_spawn(NULL, argv[0], NULL, &t_how, const_cast<char **>(argv), *_NSGetEnviron());
	Fail([@"starting " stringByAppendingString:@(argv[0])]);
}

int main(int argc, const char *argv[])
{
	if (argc > 2 && strcmp(argv[1], "alone") == 0)
		BecomeAlone(argv + 2);

	@autoreleasepool
	{
		NSMutableArray<NSString *> *t_args = [NSMutableArray array];
		for (int i = 1; i < argc; i++)
			[t_args addObject:[NSString stringWithUTF8String:argv[i]]];
		NSString *t_command = t_args.count > 0 ? t_args[0] : @"";
		s_providers = [NSMutableArray array];

		[NSApplication sharedApplication];
		[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
		if ([t_command isEqualToString:@"offer"])
			Offer(t_args);
		else if ([t_command isEqualToString:@"offer-old"])
			OfferOld(t_args);
		else if ([t_command isEqualToString:@"read"] && t_args.count == 3)
			Take([NSPasteboard generalPasteboard], t_args[1], t_args[2]);
		else if ([t_command isEqualToString:@"drag"] && t_args.count > 3)
			Drag(t_args, true);
		else if ([t_command isEqualToString:@"over"] && t_args.count > 3)
			Drag(t_args, false);
		else if ([t_command isEqualToString:@"target"] && t_args.count == 5)
			OpenTarget(t_args);
		else if ([t_command isEqualToString:@"mouse"])
			Mouse(t_args);
		else if ([t_command isEqualToString:@"input"])
			Input();
		else
			Fail(@"understanding what to do");
	}
	return 0;
}
