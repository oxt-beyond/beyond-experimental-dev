// Whether the mouse pointer is a window, and whether it is in the picture of the screen (temporary)
#import <Cocoa/Cocoa.h>
#include <vector>

static void Run(double seconds)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while ([end timeIntervalSinceNow] > 0)
	{
		NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:end inMode:NSDefaultRunLoopMode dequeue:YES];
		if (e) [NSApp sendEvent:e];
	}
}

static int Dark(CGImageRef image)
{
	if (image == NULL) return -1;
	size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
	std::vector<unsigned char> data(w * h * 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef c = CGBitmapContextCreate(data.data(), w, h, 8, w * 4, space, kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(c, CGRectMake(0, 0, w, h), image);
	int n = 0;
	for (size_t i = 0; i < w * h; i++) if (data[i * 4] < 128) n++;
	CGContextRelease(c); CGColorSpaceRelease(space); CGImageRelease(image);
	return n;
}

static void Move(double x, double y)
{
	CGEventRef e = CGEventCreateMouseEvent(NULL, kCGEventMouseMoved, CGPointMake(x, y), kCGMouseButtonLeft);
	CGEventPost(kCGHIDEventTap, e);
	CFRelease(e);
}

int main()
{
	@autoreleasepool
	{
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
		[NSApp finishLaunching];
		double top = NSScreen.screens[0].frame.size.height;
		NSWindow *w = [[NSWindow alloc] initWithContentRect:NSMakeRect(200, top - 350, 300, 200) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
		w.backgroundColor = NSColor.whiteColor;
		[w makeKeyAndOrderFront:nil];
		[NSApp activateIgnoringOtherApps:YES];
		Run(1.5);
		CGRect area = CGRectMake(200, 150, 300, 200);
		for (int round = 0; round < 12; round++)
		{
			bool cross = round % 3 != 0;
			Move(240, 190); Run(0.2);
			if (cross) [NSCursor.crosshairCursor push];
			Move(300 + round, 220); Run(round % 2 ? 0.05 : 0.4);
			if (cross) [NSCursor pop];
			if (round % 3 == 2) Run(0.05);
			NSArray *list = (NSArray *)CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
			CFMutableArrayRef rest = CFArrayCreateMutable(NULL, 0, NULL);
			printf("POINTER %d%s:", round, cross ? " (crosshairs before)" : "");
			for (NSDictionary *i in list)
			{
				int level = [i[(id)kCGWindowLayer] intValue];
				if (level > 1000)
					printf(" [%s '%s' level %d at %s sharing %d]", [i[(id)kCGWindowOwnerName] UTF8String], [[i[(id)kCGWindowName] description] UTF8String] ?: "", level,
						   [[[i[(id)kCGWindowBounds] description] stringByReplacingOccurrencesOfString:@"\n" withString:@""] UTF8String], [i[(id)kCGWindowSharingState] intValue]);
				else if ([i[(id)kCGWindowSharingState] intValue] != 0)
					CFArrayAppendValue(rest, (const void *)(uintptr_t)[i[(id)kCGWindowNumber] unsignedIntValue]);
			}
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
			int old = Dark(CGWindowListCreateImage(area, kCGWindowListOptionOnScreenOnly, kCGNullWindowID, kCGWindowImageDefault));
			int listed = Dark(CGWindowListCreateImageFromArray(area, rest, kCGWindowImageDefault));
			int own = Dark(CGWindowListCreateImage(area, kCGWindowListOptionIncludingWindow, (CGWindowID)w.windowNumber, kCGWindowImageBoundsIgnoreFraming));
#pragma clang diagnostic pop
			printf(" dark pixels: the screen %d, the windows below 1000 %d, the window %d\n", old, listed, own);
			fflush(stdout);
		}
	}
	return 0;
}
