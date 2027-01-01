// The colour panel with OK and Cancel, as "answer color" has it, and what Return does in it. The first argument says what is
// done about who gets the keys, the second whether the field in the panel is clicked first, the third how long to wait
#import <Cocoa/Cocoa.h>
static int way; static NSString *ended;
static void say(NSString *s) { printf("   %s\n", [s UTF8String]); fflush(stdout); }
static NSString *Who(NSResponder *r) { return [r isKindOfClass: [NSText class]] ? [NSString stringWithFormat: @"%@ of %@", [r className], [(id)[(NSText *)r delegate] className]] : [r className]; }
@interface Application: NSApplication
@end
@implementation Application
- (void)sendEvent: (NSEvent *)e
{
	bool key = [e type] == NSEventTypeKeyDown;
	if (key) say([NSString stringWithFormat: @"key %d for %@; key window %@, first responder %@", [e keyCode], [[e window] className], [[NSApp keyWindow] className], Who([[NSApp keyWindow] firstResponder])]);
	[super sendEvent: e];
	if (key) say([NSString stringWithFormat: @"then first responder %@, ended %@", Who([[NSApp keyWindow] firstResponder]), ended]);
}
@end
@interface Front: NSView
@end
@implementation Front
- (BOOL)acceptsFirstResponder { return YES; }
@end
@interface Two: NSObject<NSWindowDelegate>
@end
@implementation Two
- (void)ok { ended = @"OK"; }
- (void)cancel { ended = @"Cancel"; }
- (void)windowDidBecomeKey: (NSNotification *)n { say([NSString stringWithFormat: @"becomes key, first responder %@", Who([[n object] firstResponder])]); if (way == 4) [[n object] makeFirstResponder: nil]; }
@end
static void Run(double s, bool (^until)(void))
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow: s];
	while (!until() && [end timeIntervalSinceNow] > 0) @autoreleasepool { NSEvent *e = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: [NSDate dateWithTimeIntervalSinceNow: 0.05] inMode: NSDefaultRunLoopMode dequeue: YES]; if (e != nil) [NSApp sendEvent: e]; }
}
static NSTextField *Field(NSView *v)
{
	if ([v isKindOfClass: [NSTextField class]] && [(NSTextField *)v isEditable] && ![v isHiddenOrHasHiddenAncestor]) return (NSTextField *)v;
	for (NSView *s in [v subviews]) { NSTextField *f = Field(s); if (f != nil) return f; }
	return nil;
}
int main(int argc, char **argv)
{
	@autoreleasepool {
		way = atoi(argv[1]); bool field = atoi(argv[2]) != 0; [Application sharedApplication]; [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; [NSApp finishLaunching];
		printf("started\n"); fflush(stdout); Run(12, ^{ return (bool)[NSApp isActive]; });
		[NSColorPanel setPickerMask: NSColorPanelAllModesMask]; NSPanel *p = [NSColorPanel sharedColorPanel];
		NSView *picker = [[p contentView] retain], *all = [[(way == 3 ? [Front class] : [NSView class]) alloc] initWithFrame: NSZeroRect]; [p setContentView: nil];
		Two *two = [[Two alloc] init]; NSButton *b[2];
		for (int i = 0; i < 2; i++) { b[i] = [[NSButton alloc] init]; b[i].bezelStyle = NSBezelStyleRounded; b[i].imagePosition = NSNoImage; [b[i] setTitle: i == 0 ? @"OK" : @"Cancel"]; [b[i] setAction: i == 0 ? @selector(ok) : @selector(cancel)]; [b[i] setTarget: two]; }
		[all addSubview: picker]; [all addSubview: b[0]]; [all addSubview: b[1]]; [p setContentView: all]; [p setDefaultButtonCell: [b[0] cell]];
		NSRect r = [all frame]; [b[1] setFrame: NSMakeRect(9, 7, 78, 28)]; [b[0] setFrame: NSMakeRect(92, 7, 78, 28)]; [picker setFrame: NSMakeRect(0, 35, r.size.width, r.size.height - 35)];
		[p setStyleMask: [p styleMask] & ~NSWindowStyleMaskClosable]; [p setDelegate: two];
		if (way == 2) [p setInitialFirstResponder: b[0]];
		if (way == 3 || way == 5) [p setInitialFirstResponder: all];
		if (way == 6) [p setAutorecalculatesKeyViewLoop: NO];
		[p makeKeyAndOrderFront: p]; [p setLevel: kCGPopUpMenuWindowLevel];
		if (way == 1) [p makeFirstResponder: nil];
		say([NSString stringWithFormat: @"active %d, key %d, loop by itself %d, first responder %@, at first %@", [NSApp isActive], [p isKeyWindow], [p autorecalculatesKeyViewLoop], Who([p firstResponder]), Who([p initialFirstResponder])]);
		Run(2, ^{ return false; });
		say([NSString stringWithFormat: @"2 s later: active %d, key %d, first responder %@, at first %@", [NSApp isActive], [p isKeyWindow], Who([p firstResponder]), Who([p initialFirstResponder])]);
		if (field) { NSTextField *f = Field(picker); say([NSString stringWithFormat: @"into the field %@ '%@': %d", [f className], [f stringValue], [p makeFirstResponder: f]]); Run(0.5, ^{ return false; }); }
		printf("ready\n"); fflush(stdout);
		Run(atof(argv[3]), ^{ return (bool)(ended != nil); }); say([NSString stringWithFormat: @"ENDED WITH %@; first responder %@", ended, Who([p firstResponder])]);
	}
	return 0;
}
