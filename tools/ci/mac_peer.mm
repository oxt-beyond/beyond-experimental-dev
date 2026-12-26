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

// Another program on a Mac, for the checks of the clipboard and of drag and drop
// (mac_exchange_check.py): what an engine gives to it, and what it takes from it.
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
//       drags these forms to that place and drops them there; ACTIONS are what it
//       allows ("copy,move,link")
//   mac_peer over X,Y ACTIONS FORM=FILE[:HOW]...
//       drags them over that place, and away again
//   mac_peer target X,Y,WIDTH,HEIGHT ACTION FORM FILE
//       opens a window that takes this form from what is dropped on it, and says
//       that it did ACTION with it (copy, move, link, none)
//   mac_peer mouse X,Y[:down|:up]...
//       moves the mouse there
//
// Places are on the screen, from its top left.
//
// What happens is written to the output, one line each: "READY", "ASKED form",
// "GOT bytes", "NOTHING", "ENTER actions forms", "LEAVE", "DROPPED action",
// "FINISHED action".
//
// mac_exchange_check.py builds it.

#import <Cocoa/Cocoa.h>

#include <math.h>
#include <stdio.h>
#include <unistd.h>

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
static void OpenWindow(CGRect p_rect, NSView *p_view)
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
	std::thread([=]()
	{
		usleep(300000);
		Post(kCGEventMouseMoved, t_start);
		Post(kCGEventLeftMouseDown, t_start);
		usleep(200000);
		Move(t_start, t_place, true);
		Post(kCGEventLeftMouseDragged, CGPointMake(t_place.x + 2, t_place.y + 1));
		usleep(150000);
		CGPoint t_end = CGPointMake(t_place.x + 3, t_place.y + 2);
		Post(kCGEventLeftMouseDragged, t_end);
		usleep(150000);
		if (!p_drop)
		{
			Move(t_end, t_start, true);
			usleep(150000);
			t_end = t_start;
		}
		Post(kCGEventLeftMouseUp, t_end);

		// (The mouse went nowhere, or no window took what was dragged)
		sleep(10);
		Fail(@"dragging");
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

int main(int argc, const char *argv[])
{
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
		else
			Fail(@"understanding what to do");
	}
	return 0;
}
