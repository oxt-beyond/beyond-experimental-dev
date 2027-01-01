// The colour panel with OK and Cancel, as "answer color" has it, and what Return does in it. The first argument says how
// Return is told of OK, the second how long to wait for it
#import <Cocoa/Cocoa.h>
static int way; static NSString *ended;
static void say(NSString *s) { printf("   %s\n", [s UTF8String]); fflush(stdout); }
@interface NSView (Tree)
- (NSString *)_subtreeDescription;
@end
@interface Application: NSApplication
@end
@implementation Application
- (void)sendEvent: (NSEvent *)e
{
	bool key = [e type] == NSEventTypeKeyDown;
	if (key) say([NSString stringWithFormat: @"key %d for %@; key window %@, first responder %@", [e keyCode], [[e window] className], [[NSApp keyWindow] className], [[[NSApp keyWindow] firstResponder] className]]);
	[super sendEvent: e];
}
@end
@interface Two: NSObject<NSWindowDelegate>
@end
@implementation Two
- (void)ok { ended = @"OK"; }
- (void)cancel { ended = @"Cancel"; }
@end
static void Run(double s)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow: s];
	while (ended == nil && [end timeIntervalSinceNow] > 0) @autoreleasepool { NSEvent *e = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: [NSDate dateWithTimeIntervalSinceNow: 0.05] inMode: NSDefaultRunLoopMode dequeue: YES]; if (e != nil) [NSApp sendEvent: e]; }
}
static NSString *State(NSPanel *p)
{
	return [NSString stringWithFormat: @"%@ key %d (only if needed %d), default button '%@', its key '%@', first responder %@, style %lx, frame %@", [p className], [p isKeyWindow], [p becomesKeyOnlyIfNeeded], [[p defaultButtonCell] title], [[[p defaultButtonCell] keyEquivalent] stringByAddingPercentEncodingWithAllowedCharacters: [NSCharacterSet alphanumericCharacterSet]], [[p firstResponder] className], (unsigned long)[p styleMask], NSStringFromRect([p frame])];
}
int main(int argc, char **argv)
{
	@autoreleasepool {
		way = atoi(argv[1]); [Application sharedApplication]; [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; [NSApp finishLaunching]; [NSApp activateIgnoringOtherApps: YES]; Run(0.5);
		NSPanel *p;
		if (way == 9) p = [[NSPanel alloc] initWithContentRect: NSMakeRect(200, 200, 300, 300) styleMask: NSWindowStyleMaskTitled | NSWindowStyleMaskUtilityWindow backing: NSBackingStoreBuffered defer: NO];
		else { [NSColorPanel setPickerMask: NSColorPanelAllModesMask]; p = [NSColorPanel sharedColorPanel]; }
		NSView *picker = [[p contentView] retain], *all = [[NSView alloc] initWithFrame: NSZeroRect]; [p setContentView: nil];
		Two *two = [[Two alloc] init]; NSButton *b[2];
		for (int i = 0; i < 2; i++) { b[i] = [[NSButton alloc] init]; b[i].bezelStyle = NSBezelStyleRounded; b[i].imagePosition = NSNoImage; [b[i] setTitle: i == 0 ? @"OK" : @"Cancel"]; [b[i] setAction: i == 0 ? @selector(ok) : @selector(cancel)]; [b[i] setTarget: two]; }
		[all addSubview: picker]; [all addSubview: b[0]]; [all addSubview: b[1]]; [p setContentView: all];
		if (way != 1) [p setDefaultButtonCell: [b[0] cell]];
		if (way == 1 || way == 2) [b[0] setKeyEquivalent: @"\r"];
		NSRect r = [all frame]; [b[1] setFrame: NSMakeRect(9, 7, 78, 28)]; [b[0] setFrame: NSMakeRect(92, 7, 78, 28)]; [picker setFrame: NSMakeRect(0, 35, r.size.width, r.size.height - 35)];
		[p setStyleMask: [p styleMask] & ~NSWindowStyleMaskClosable]; [p setDelegate: two];
		[p makeKeyAndOrderFront: p]; [p setLevel: kCGPopUpMenuWindowLevel];
		if (way == 3) [p setDefaultButtonCell: [b[0] cell]];
		if (way == 4) [p makeFirstResponder: nil];
		say(State(p)); Run(2); say(State(p));
		if (argc > 3) say([@"\n" stringByAppendingString: [[[p contentView] superview] _subtreeDescription]]);
		printf("ready\n"); fflush(stdout);
		Run(atof(argv[2])); say([NSString stringWithFormat: @"ended with %@; %@", ended, State(p)]);
	}
	return 0;
}
