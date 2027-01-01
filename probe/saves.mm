// The save panel the old and the new way, each time in a folder that no panel has seen yet; what the old call does inside;
// and who comes to the front when the user is at another program.
#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <objc/runtime.h>
#include <initializer_list>
#include <dlfcn.h>
#include <sys/stat.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static int s_same, s_other;
static double Now(void) { return [NSDate timeIntervalSinceReferenceDate]; }
static void Run(double p_seconds) { NSDate *t_end = [NSDate dateWithTimeIntervalSinceNow: p_seconds]; for(;;) { NSEvent *e = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: t_end inMode: NSDefaultRunLoopMode dequeue: YES]; if (e == nil) break; [NSApp sendEvent: e]; } }
static void Key(CGKeyCode k, unichar p_char = 0) { for(int d = 1; d >= 0; d--) { CGEventRef e = CGEventCreateKeyboardEvent(NULL, k, d); CGEventSetFlags(e, (CGEventFlags)0); if (p_char != 0) CGEventKeyboardSetUnicodeString(e, 1, &p_char); CGEventPost(kCGHIDEventTap, e); CFRelease(e); usleep(8000); } }
static void Type(NSString *p_text) { for(NSUInteger i = 0; i < [p_text length]; i++) Key(0, [p_text characterAtIndex: i]); }
// (letters that are not ASCII, as their numbers: composed and decomposed look the same)
static NSString *Plain(NSString *s) { if (s == nil) return @"nil"; NSMutableString *t = [NSMutableString string]; for(NSUInteger i = 0; i < [s length]; i++) { unichar c = [s characterAtIndex: i]; if (c < 127 && c >= 32) [t appendFormat: @"%C", c]; else [t appendFormat: @"<%x>", c]; } return t; }

@interface Asker : NSObject { @public NSSavePanel *panel; NSMutableString *seen; NSString *typed, *shot; int ended, step; NSInteger code; NSArray *wanted; }
@end
@implementation Asker
- (void)look:(id)p
{
	int s = step++;
	if (panel == nil) return;
	if (s == 0) { [seen appendFormat: @"shows \"%@\", hidden %d, can %d, types %@, other %d, folder %@", Plain([panel nameFieldStringValue]), [panel isExtensionHidden], [panel canSelectHiddenExtension], [[panel allowedFileTypes] componentsJoinedByString: @","], [panel allowsOtherFileTypes], [[panel directoryURL] path]];
		if (shot != nil) system([[NSString stringWithFormat: @"screencapture -x -o -l%ld '%@'", (long)[panel windowNumber], shot] UTF8String]);
		if (typed != nil) Type(typed); }
	else if (s == 1) { if (typed != nil) [seen appendFormat: @", typed \"%@\" shows \"%@\"", typed, Plain([panel nameFieldStringValue])]; Key(36); }
	else if (s == 4) { [seen appendFormat: @", ASKS"]; if (shot != nil) system([[NSString stringWithFormat: @"screencapture -x '%@.asks.png'", shot] UTF8String]); Key(36); }
	else if (s == 7) { [seen appendFormat: @", STAYS"]; [panel cancel: nil]; }
	else if (s > 9) [NSApp abortModal];
	NSTimer *t = [NSTimer timerWithTimeInterval: 0.5 target: self selector: @selector(look:) userInfo: nil repeats: NO];
	for(NSString *m in @[NSModalPanelRunLoopMode, NSDefaultRunLoopMode]) [[NSRunLoop currentRunLoop] addTimer: t forMode: m];
}
- (void)panelDidEnd:(NSSavePanel *)p returnCode:(int)c contextInfo:(void *)i { ended++; code = c; }
@end

enum { kOld, kRaw, kStandard, kHidden, kHiddenAfter, kCan, kDefaults, kNameFirst, kHows };
static const char *s_how[] = { "old", "raw", "standardized", "hidden before", "hidden after", "can hide", "both hide", "name first" };
static void Set(NSSavePanel *p, int p_how, NSString *p_folder, NSString *p_name)
{
	NSURL *u = p_folder == nil ? nil : [NSURL fileURLWithPath: p_how == kStandard ? [p_folder stringByStandardizingPath] : p_folder isDirectory: YES];
	if (p_how == kHidden || p_how == kDefaults) [p setExtensionHidden: YES];
	if (p_how == kCan || p_how == kDefaults) [p setCanSelectHiddenExtension: YES];
	if (p_how == kNameFirst && p_name != nil) [p setNameFieldStringValue: p_name];
	if (u != nil) [p setDirectoryURL: u];
	if (p_how != kNameFirst && p_name != nil && [p_name length] != 0) [p setNameFieldStringValue: p_name];
	if (p_how == kHiddenAfter) [p setExtensionHidden: YES];
}
static NSString *Ask(int p_how, NSString *p_folder, NSString *p_name, NSString *p_typed, bool p_sheet, NSString *p_shot = nil, int p_open = 0)
{
	NSSavePanel *p = p_open ? [NSOpenPanel openPanel] : [NSSavePanel savePanel];
	if (p_open) { [(NSOpenPanel *)p setCanChooseDirectories: YES]; [(NSOpenPanel *)p setCanChooseFiles: NO]; }
	Asker *a = [[Asker alloc] init]; a -> panel = p; a -> seen = [[NSMutableString alloc] init]; a -> typed = p_typed; a -> shot = p_shot; a -> code = -99;
	NSTimer *t = [NSTimer timerWithTimeInterval: 1 target: a selector: @selector(look:) userInfo: nil repeats: NO];
	for(NSString *m in @[NSModalPanelRunLoopMode, NSDefaultRunLoopMode]) [[NSRunLoop currentRunLoop] addTimer: t forMode: m];
	if (![NSApp isActive]) { ProcessSerialNumber n = { 0, kCurrentProcess }; SetFrontProcess(&n); }
	NSInteger r; NSWindow *w = nil;
	if (p_how != kOld) Set(p, p_how, p_folder, p_name);
	if (!p_sheet) { r = p_how == kOld ? [p runModalForDirectory: p_folder file: p_name] : [p runModal]; [p orderOut: nil]; }
	else
	{
		w = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 100, 700, 500) styleMask: NSWindowStyleMaskTitled backing: NSBackingStoreBuffered defer: NO]; [w setReleasedWhenClosed: NO]; [w makeKeyAndOrderFront: nil];
		if (p_how == kOld) [p beginSheetForDirectory: p_folder file: p_name modalForWindow: w modalDelegate: a didEndSelector: @selector(panelDidEnd:returnCode:contextInfo:) contextInfo: nil];
		else [p beginSheetModalForWindow: w completionHandler: ^(NSModalResponse c) { a -> ended++; a -> code = c; }];
		for(int i = 0; i < 160 && a -> ended == 0; i++) Run(0.05);
		r = a -> code;
	}
	a -> panel = nil; NSString *t_got = [NSString stringWithFormat: @"%ld %@ | %@", (long)r, r == 1 ? Plain([[p URL] path]) : @"-", a -> seen];
	[w orderOut: nil]; Run(0.1); return t_got;
}
static NSString *Fresh(NSString *p_in, NSString *p_inner) { char t[1100]; snprintf(t, sizeof(t), "%s/svXXXXXX", [p_in fileSystemRepresentation]); NSString *f = @(mkdtemp(t)); system([[NSString stringWithFormat: @"mkdir -p '%@/%@' && cd '%@' && ln -s Here Link", f, p_inner, f] UTF8String]); return f; }
static NSString *Short(NSString *s, NSString *f) { return [s stringByReplacingOccurrencesOfString: [f lastPathComponent] withString: @"*"]; }
static void Print(const char *p_what, NSString *p_old, NSString *p_new, int p_how) { bool b = [p_old isEqual: p_new]; if (b) s_same++; else s_other++; printf("    %s %-14s %s\n", b ? "same " : "OTHER", s_how[p_how], [p_new UTF8String]); }

// Which folder the file is in: new and old folders, asked in both orders
static void Folders(void)
{
	NSString *t_var = [NSTemporaryDirectory() stringByStandardizingPath], *t_home = NSHomeDirectory();
	struct { const char *what; NSString *in, *before, *inner; } t_places[] = { { "/private/tmp", @"/private/tmp", @"", @"Here" }, { "/tmp", @"/tmp", @"", @"Here" }, { "/var", t_var, @"", @"Here" }, { "/private/var", t_var, @"/private", @"Here" }, { "home", t_home, @"", @"Here" }, { "a link", @"/private/tmp", @"", @"Link" }, { "letters", @"/private/tmp", @"", @"caf\u00e9 \u00fc" }, { "dots", @"/private/tmp", @"", @"./Here/../Here" }, { "a slash", @"/tmp", @"", @"Here/" } };
	for(auto& l : t_places) for(int o = 0; o < 2; o++)
	{
		printf("  %s, %s\n", l . what, o ? "a folder file" : "a file");
		NSString *t_old[2] = { nil, nil };
		int t_hows[] = { kOld, kRaw, kStandard, kOld, kRaw };
		for(int i = 0; i < (o ? 2 : 5); i++)
		{
			NSString *f = Fresh(l . in, [l . inner isEqual: @"Link"] ? @"Here" : l . inner), *d = [NSString stringWithFormat: @"%@%@/%@", l . before, f, l . inner];
			NSMutableString *s = [NSMutableString string];
			for(int n = 0; n < 2; n++) [s appendFormat: @"%s%@", n ? " / again: " : "", [[Short(Ask(t_hows[i], d, o ? nil : @"name.txt", nil, false, nil, o), f) componentsSeparatedByString: @" | "] objectAtIndex: 0]];
			if (t_old[0] == nil) t_old[0] = [s retain];
			Print("", t_old[0], s, t_hows[i]);
		}
	}
}
// What the name is, as it is shown, and as it comes out when something is typed
static void Names(void)
{
	NSString *t_names[] = { @"name.txt", @"name", @"na.me.txt", @"name.tar.gz", @"name.oxtscript", @"name.app", @"no suffix.", @"n\u00e4me.txt", @"a:b.txt", @"" };
	NSString *t_typed[] = { nil, @"other", @"other.txt", @"other.dat" };
	for(int n = 0; n < 10; n++) for(int y = 0; y < (n == 0 || n == 1 || n == 4 || n == 9 ? 4 : 1); y++)
	{
		printf("  \"%s\", typed %s\n", [t_names[n] UTF8String], t_typed[y] == nil ? "nothing" : [t_typed[y] UTF8String]);
		NSString *t_old = nil;
		for(int h = 0; h < kHows; h++)
		{
			if (h == kStandard || (n == 9 && h != kOld && h != kRaw) || (y != 0 && h == kNameFirst)) continue;
			NSString *f = Fresh(@"/tmp", @"Here"), *s = Short(Ask(h, [f stringByAppendingPathComponent: @"Here"], t_names[n], t_typed[y], false, n == 0 && y == 0 ? [NSString stringWithFormat: @"/tmp/w/shots/save%d.png", h] : nil), f);
			if (h == kOld) t_old = [s retain];
			Print("", t_old, s, h);
		}
	}
	for(int n = 0; n < 2; n++) { printf("  as a sheet, \"%s\"\n", [t_names[n] UTF8String]); NSString *t_old = nil; for(int h = 0; h < kDefaults; h++) { NSString *f = Fresh(@"/tmp", @"Here"), *s = Short(Ask(h, [f stringByAppendingPathComponent: @"Here"], t_names[n], nil, true), f); if (h == kOld) t_old = [s retain]; Print("", t_old, s, h); } }
}
// What the old calls send to the panel
static void Calls(void)
{
	void (*t_instrument)(BOOL) = (void (*)(BOOL))dlsym(RTLD_DEFAULT, "instrumentObjcMessageSends"); printf("  instrument %d\n", t_instrument != NULL); if (t_instrument == NULL) return;
	NSString *f = Fresh(@"/tmp", @"Here"), *d = [f stringByAppendingPathComponent: @"Here"], *t_log = [NSString stringWithFormat: @"/tmp/msgSends-%d", getpid()];
	Ask(kOld, d, @"name.txt", nil, false);
	for(int i = 0; i < 4; i++)
	{
		unlink([t_log UTF8String]);
		NSSavePanel *p = i == 2 ? [NSOpenPanel openPanel] : [NSSavePanel savePanel];
		NSTimer *t = [NSTimer timerWithTimeInterval: 1 target: p selector: @selector(cancel:) userInfo: nil repeats: NO]; for(NSString *m in @[NSModalPanelRunLoopMode, NSDefaultRunLoopMode]) [[NSRunLoop currentRunLoop] addTimer: t forMode: m];
		if (i == 3) { t_instrument(YES); Set(p, kRaw, d, @"name.txt"); [p runModal]; }
		else { t_instrument(YES); [p runModalForDirectory: d file: i == 1 ? @"" : i == 2 ? nil : @"name.txt"]; }
		t_instrument(NO); [p orderOut: nil];
		printf("  -- %s\n", i == 0 ? "old, name.txt" : i == 1 ? "old, no name" : i == 2 ? "old, open panel" : "new"); system([[NSString stringWithFormat: @"wc -l < %@; grep -n 'SavePanel\\|OpenPanel' %@ | head -n 70", t_log, t_log] UTF8String]);
	}
}

static NSString *Front(void) { return [[[NSWorkspace sharedWorkspace] frontmostApplication] localizedName]; }
static void ToFront(int p_how)
{
	if (p_how == 0) { ProcessSerialNumber n = { 0, kCurrentProcess }; SetFrontProcess(&n); }
	if (p_how == 1) [NSApp activateIgnoringOtherApps: YES];
	if (p_how == 2) [[NSRunningApplication currentApplication] activateWithOptions: NSApplicationActivateAllWindows | NSApplicationActivateIgnoringOtherApps];
}
static const char *s_fronts[] = { "SetFrontProcess", "activateIgnoringOtherApps", "activateWithOptions" };
static bool Click(void)
{
	NSArray *l = (NSArray *)CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
	for(NSDictionary *w in l) if ([[w objectForKey: @"kCGWindowOwnerName"] isEqual: @"TextEdit"] && [[w objectForKey: @"kCGWindowLayer"] intValue] == 0)
	{
		CGRect r; CGRectMakeWithDictionaryRepresentation((CFDictionaryRef)[w objectForKey: @"kCGWindowBounds"], &r); CGPoint c = CGPointMake(CGRectGetMidX(r), CGRectGetMaxY(r) - 20);
		for(int k : { kCGEventMouseMoved, kCGEventLeftMouseDown, kCGEventLeftMouseUp }) { CGEventRef e = CGEventCreateMouseEvent(NULL, (CGEventType)k, c, kCGMouseButtonLeft); CGEventPost(kCGHIDEventTap, e); CFRelease(e); usleep(60000); }
		return true;
	}
	return false;
}
static void Fronts(void)
{
	NSWindow *w = [[NSWindow alloc] initWithContentRect: NSMakeRect(20, 20, 200, 100) styleMask: NSWindowStyleMaskTitled backing: NSBackingStoreBuffered defer: NO]; [w setReleasedWhenClosed: NO]; [w orderFront: nil];
	system("echo x > /tmp/w/text.txt; open -a TextEdit /tmp/w/text.txt"); Run(3);
	for(int r = 0; r < 2; r++) for(int b = 0; b < 2; b++) for(int h = 0; h < 3; h++)
	{
		bool t_clicked = true;
		if (b == 0) system("osascript -e 'tell application \"TextEdit\" to activate'"); else t_clicked = Click();
		Run(1.5); NSString *t_before = Front(); BOOL t_active = [NSApp isActive];
		ToFront(h); Run(1.5);
		printf("  %s (%d): %s in front (active %d), %s: %s in front, active %d\n", b ? "a click" : "a script", t_clicked, [t_before UTF8String], t_active, s_fronts[h], [Front() UTF8String], [NSApp isActive]);
		if (![NSApp isActive]) { ToFront(0); Run(1); }
	}
}
@interface Starter : NSObject <NSApplicationDelegate> { @public int how; }
@end
@implementation Starter
- (void)applicationDidFinishLaunching:(NSNotification *)n
{
	NSWindow *w = [[NSWindow alloc] initWithContentRect: NSMakeRect(20, 20, 200, 100) styleMask: NSWindowStyleMaskTitled backing: NSBackingStoreBuffered defer: NO]; [w setReleasedWhenClosed: NO];
	NSString *b = [Front() retain]; if (how < 3) ToFront(how); [w makeKeyAndOrderFront: nil];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ printf("  started with %s in front, %s: %s in front, active %d, key %d\n", [b UTF8String], how < 3 ? s_fronts[how] : "nothing", [Front() UTF8String], [NSApp isActive], [w isKeyWindow]); exit(0); });
}
@end
int main(int argc, char **argv)
{
	@autoreleasepool {
		setvbuf(stdout, NULL, _IONBF, 0);
		[NSApplication sharedApplication];
		const char *s = argc > 1 ? argv[1] : "";
		if (!strcmp(s, "click")) return Click() ? 0 : 1;
		if (!strcmp(s, "start")) { Starter *d = [[Starter alloc] init]; d -> how = atoi(argv[2]); [NSApp setDelegate: d]; [NSApp run]; return 0; }
		[NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; [NSApp finishLaunching]; Run(0.3);
		struct { const char *name; void (*does)(void); } t_all[] = { { "folders", Folders }, { "names", Names }, { "calls", Calls }, { "fronts", Fronts } };
		for(auto& x : t_all) if (strcmp(s, x . name) == 0) { x . does(); printf("%s: %d the same, %d other\n", s, s_same, s_other); }
	}
	return 0;
}
