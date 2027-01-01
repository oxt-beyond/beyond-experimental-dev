// What the first look left open: a seek without a handler before the item is ready, sheets of windows that are hidden,
// minimized or gone, aliases of a file on a disk that is not there, and who knows the volume of sounds.
#import <Cocoa/Cocoa.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreAudio/CoreAudio.h>
#include <sys/stat.h>
static int s_same, s_other;
static double Now(void) { return [NSDate timeIntervalSinceReferenceDate]; }
static void Same(bool p_same, NSString *p_what) { if (p_same) s_same++; else { s_other++; printf("  OTHER %s\n", [p_what UTF8String]); } }
static void Run(double p_seconds) { NSDate *t_end = [NSDate dateWithTimeIntervalSinceNow: p_seconds]; for(;;) { NSEvent *e = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: t_end inMode: NSDefaultRunLoopMode dequeue: YES]; if (e == nil) break; [NSApp sendEvent: e]; } }
static NSString *Seek(bool p_new, bool p_ready)
{
	AVPlayerItem *i = [AVPlayerItem playerItemWithURL: [NSURL fileURLWithPath: @"/System/Library/Sounds/Submarine.aiff"]];
	AVPlayer *p = [AVPlayer playerWithPlayerItem: i];
	if (p_ready) for(int n = 0; n < 100 && [i status] != AVPlayerItemStatusReadyToPlay; n++) Run(0.05);
	NSMutableString *s = [NSMutableString stringWithFormat: @"status %ld", (long)[i status]];
	@try { if (p_new) [i seekToTime: CMTimeMake(1, 2) toleranceBefore: kCMTimeZero toleranceAfter: kCMTimeZero completionHandler: nil]; else [i seekToTime: CMTimeMake(1, 2) toleranceBefore: kCMTimeZero toleranceAfter: kCMTimeZero]; }
	@catch (NSException *e) { [s appendFormat: @" raised %@", e]; }
	for(int n = 0; n < 100 && [i status] != AVPlayerItemStatusReadyToPlay; n++) Run(0.05);
	Run(0.5); [s appendFormat: @", then %ld at %.3f", (long)[i status], CMTimeGetSeconds([i currentTime])]; [p pause];
	printf("  %s %s\n", p_new ? "new" : "old", [s UTF8String]); return s;
}
static void Seeks(void) { for(int r = 0; r < 2; r++) { NSString *a = Seek(false, r), *b = Seek(true, r); Same([a isEqual: b], [NSString stringWithFormat: @"%@ / %@", a, b]); } }

@interface Ends : NSObject { @public int ended; }
@end
@implementation Ends
- (void)didEndSheet:(NSWindow *)s returnCode:(NSInteger)r contextInfo:(void *)i { ended++; }
@end
enum { kHidden, kMinimized, kMinimizedLater, kHiddenLater, kClosedFirst, kTwo, kAnotherHasOne, kHow };
static const char *s_hows[] = { "hidden parent", "minimized parent", "parent minimized while it has one", "parent hidden while it has one", "parent closed first", "one sheet twice", "parent has another sheet" };
static NSString *Sheet(bool p_new, int p_how)
{
	NSMutableString *l = [NSMutableString string]; Ends *e = [[Ends alloc] init];
	NSWindow *w[3]; for(int i = 0; i < 3; i++) { w[i] = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 100, i ? 300 : 600, i ? 200 : 400) styleMask: NSWindowStyleMaskTitled | NSWindowStyleMaskMiniaturizable backing: NSBackingStoreBuffered defer: NO]; [w[i] setReleasedWhenClosed: NO]; }
	NSWindow *p = w[0], *s = w[1];
	void (^t_state)(const char *) = ^(const char *t) { [l appendFormat: @"\n      %s: attached %d, visible %d%d, sheet %d, of it %d, key %d%d, minimized %d, at %@", t, [p attachedSheet] == s, [p isVisible], [s isVisible], [s isSheet], [s sheetParent] == p, [s isKeyWindow], [p isKeyWindow], [p isMiniaturized], NSStringFromRect([s frame])]; };
	void (^t_begin)(NSWindow *) = ^(NSWindow *x) { if (p_new) [p beginSheet: x completionHandler: nil]; else [NSApp beginSheet: x modalForWindow: p modalDelegate: e didEndSelector: @selector(didEndSheet:returnCode:contextInfo:) contextInfo: nil]; };
	@try {
		if (p_how != kHidden) { [p makeKeyAndOrderFront: nil]; Run(0.3); }
		if (p_how == kMinimized) { [p miniaturize: nil]; Run(1.5); }
		if (p_how == kAnotherHasOne) { t_begin(w[2]); Run(0.5); }
		t_begin(s); t_state("begun"); Run(1); t_state("later");
		if (p_how == kMinimizedLater) { [p miniaturize: nil]; Run(1.5); t_state("minimized"); [p deminiaturize: nil]; Run(1.5); t_state("back"); }
		if (p_how == kHiddenLater) { [p orderOut: nil]; Run(0.5); t_state("hidden"); [p orderFront: nil]; Run(0.5); t_state("shown"); }
		if (p_how == kClosedFirst) { [p close]; Run(0.5); t_state("closed"); }
		if (p_how == kAnotherHasOne) { [NSApp endSheet: w[2]]; [w[2] orderOut: nil]; Run(1); t_state("the first is over"); }
		[NSApp endSheet: s]; [s orderOut: nil]; t_state("ended"); Run(1); t_state("over");
		if (p_how == kTwo) { t_begin(s); Run(0.7); t_state("again"); [NSApp endSheet: s]; [s orderOut: nil]; Run(0.7); t_state("over again"); }
	} @catch (NSException *x) { [l appendFormat: @"\n      raised %@", x]; }
	for(int i = 0; i < 3; i++) [w[i] close];
	Run(0.3); return l;
}
static void Sheets(void)
{
	for(int h = 0; h < kHow; h++) { NSString *a = Sheet(false, h), *b = Sheet(true, h); if ([a isEqual: b]) printf("  %s, both:%s\n", s_hows[h], [a UTF8String]); Same([a isEqual: b], [NSString stringWithFormat: @"%s:\n    old%@\n    new%@", s_hows[h], a, b]); }
}

// (the old calls as mac-dialog.mm and dskmac.cpp had them)
static NSString *Old(NSString *p, bool p_quiet)
{
	FSRef r; Boolean f = false, a = false;
	if (!CFURLGetFSRef((CFURLRef)[NSURL fileURLWithPath: p], &r)) return @"no ref";
	OSErr e = FSIsAliasFile(&r, &a, &f); if (e != noErr || !a) return [NSString stringWithFormat: @"no alias %d", e];
	e = p_quiet ? FSResolveAliasFileWithMountFlags(&r, true, &f, &a, kResolveAliasFileNoUI) : FSResolveAliasFile(&r, TRUE, &f, &a);
	if (e != noErr) return @"not resolved";
	CFURLRef u = CFURLCreateFromFSRef(nil, &r); return [(NSURL *)u path];
}
static NSString *New(NSString *p, bool p_quiet)
{
	CFDataRef d = CFURLCreateBookmarkDataFromFile(NULL, (CFURLRef)[NSURL fileURLWithPath: p], NULL); if (d == NULL) return @"no alias";
	Boolean s; CFURLRef u = CFURLCreateByResolvingBookmarkData(NULL, d, p_quiet ? kCFURLBookmarkResolutionWithoutUIMask : 0, NULL, NULL, &s, NULL);
	return u == NULL ? @"not resolved" : [(NSURL *)u path];
}
static void Aliases(void)
{
	system("cd /tmp && rm -rf oxtdisk && mkdir oxtdisk && cd oxtdisk && hdiutil create -quiet -size 8m -fs HFS+ -volname OxtGone d.dmg && hdiutil attach -quiet -nobrowse d.dmg && echo x > /Volumes/OxtGone/there.txt && mkdir /Volumes/OxtGone/folder");
	for(NSString *n in @[@"there.txt", @"folder", @""])
	{
		NSURL *t = [NSURL fileURLWithPath: [@"/Volumes/OxtGone" stringByAppendingPathComponent: n]], *a = [NSURL fileURLWithPath: [NSString stringWithFormat: @"/tmp/oxtdisk/to %@", n]];
		NSData *d = [t bookmarkDataWithOptions: NSURLBookmarkCreationSuitableForBookmarkFile includingResourceValuesForKeys: nil relativeToURL: nil error: nil];
		[NSURL writeBookmarkData: d toURL: a options: 0 error: nil];
	}
	for(int k = 0; k < 2; k++)
	{
		for(NSString *n in @[@"there.txt", @"folder", @""]) for(int q = 1; q >= 0; q--)
		{
			NSString *p = [NSString stringWithFormat: @"/tmp/oxtdisk/to %@", n]; double t0 = Now(); NSString *a = Old(p, q); bool m1 = access("/Volumes/OxtGone/folder", F_OK) == 0; if (k) system("hdiutil detach -quiet /Volumes/OxtGone 2>/dev/null");
			double t1 = Now(); NSString *b = New(p, q); bool m2 = access("/Volumes/OxtGone/folder", F_OK) == 0; if (k) system("hdiutil detach -quiet /Volumes/OxtGone 2>/dev/null");
			NSString *s = [NSString stringWithFormat: @"%s, %s, \"%@\": old %@ (%.2f s, disk there %d), new %@ (%.2f s, disk there %d)", k ? "disk gone" : "disk there", q ? "silent" : "not silent", n, a, t1 - t0, m1, b, Now() - t1, m2];
			printf("  %s\n", [s UTF8String]); Same([a isEqual: b] && m1 == m2, s);
		}
		if (k == 0) system("hdiutil detach -quiet /Volumes/OxtGone");
	}
	system("rm /tmp/oxtdisk/d.dmg"); for(int q = 1; q >= 0; q--) { double t0 = Now(); NSString *a = Old(@"/tmp/oxtdisk/to there.txt", q); double t1 = Now(); NSString *b = New(@"/tmp/oxtdisk/to there.txt", q); printf("  the image is gone too: old %s (%.2f s), new %s (%.2f s)\n", [a UTF8String], t1 - t0, [b UTF8String], Now() - t1); Same([a isEqual: b], @"the image is gone"); }
}
int main(int argc, char **argv)
{
	@autoreleasepool {
		setvbuf(stdout, NULL, _IONBF, 0); [NSApplication sharedApplication]; [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; [NSApp finishLaunching]; [NSApp activateIgnoringOtherApps: YES]; Run(0.3);
		struct { const char *name; void (*does)(void); } t_all[] = { { "seeks", Seeks }, { "sheetsmore", Sheets }, { "aliases", Aliases } };
		for(auto& s : t_all) if (argc > 1 && strcmp(argv[1], s . name) == 0) { s . does(); printf("%s: %d the same, %d other\n", s . name, s_same, s_other); }
	}
	return 0;
}
