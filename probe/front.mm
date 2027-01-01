// A program that comes to the front as the IDE does when it starts, by the older call or by today's (or by none), and then
// opens a window. It writes down whether it is active, which program is in front, and whose windows are seen from the top
#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
static void Run(double s)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow: s];
	while ([end timeIntervalSinceNow] > 0) @autoreleasepool { NSEvent *e = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: [NSDate dateWithTimeIntervalSinceNow: 0.05] inMode: NSDefaultRunLoopMode dequeue: YES]; if (e != nil) [NSApp sendEvent: e]; }
}
static NSString *Seen(void)
{
	NSMutableString *s = [NSMutableString stringWithFormat: @"active %d, in front %@, from the top:", [NSApp isActive], [[[NSWorkspace sharedWorkspace] frontmostApplication] localizedName]];
	NSArray *all = (NSArray *)CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
	for (NSDictionary *w in all) if ([w[(id)kCGWindowLayer] intValue] == 0) [s appendFormat: @" %@", w[(id)kCGWindowOwnerName]];
	return s;
}
int main(int argc, char **argv)
{
	@autoreleasepool {
		int way = atoi(argv[1]), late = atoi(argv[2]); [NSApplication sharedApplication]; [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; [NSApp finishLaunching]; Run(0.3);
		static NSWindow *w[2];
		void (^open)(void) = ^{ for (int i = 0; i < 2; i++) { w[i] = [[NSWindow alloc] initWithContentRect: NSMakeRect(200 + i * 50, 200 + i * 50, 300, 200) styleMask: NSWindowStyleMaskTitled backing: NSBackingStoreBuffered defer: NO]; [w[i] makeKeyAndOrderFront: nil]; } };
		if (late) { open(); Run(1); system("osascript -e 'tell application \"TextEdit\" to activate'"); Run(1.5); }
		NSString *before = Seen();
		if (way == 1) { ProcessSerialNumber n = { 0, kCurrentProcess }; SetFrontProcess(&n); }
		if (way == 2) [NSApp activateIgnoringOtherApps: YES];
		if (way == 3) [[NSRunningApplication currentApplication] activateWithOptions: NSApplicationActivateAllWindows | NSApplicationActivateIgnoringOtherApps];
		if (!late) open();
		Run(1.5);
		FILE *f = fopen(argv[3], "w"); fprintf(f, "%s\n      then %s\n", [before UTF8String], [Seen() UTF8String]); fclose(f);
	}
	return 0;
}
