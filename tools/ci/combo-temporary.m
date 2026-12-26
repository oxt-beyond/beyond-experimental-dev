// For one run only: how a Mac draws the cell of a combo box into a picture
// that was locked with lockFocus and with lockFocusFlipped:YES, as
// engine/src/osxtheme.mm does it (THEME_DRAW_TYPE_BUTTON).
#import <AppKit/AppKit.h>

static CGContextRef context(int w, int h, CGFloat s, BOOL dark)
{
	CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
	CGContextRef c = CGBitmapContextCreate(NULL, w * s, h * s, 8, 0, cs, kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(cs);
	if (dark) CGContextSetRGBFillColor(c, 37 / 255.0, 37 / 255.0, 37 / 255.0, 1);
	else CGContextSetRGBFillColor(c, 1, 1, 1, 1);
	CGContextFillRect(c, CGRectMake(0, 0, w * s, h * s));
	CGContextScaleCTM(c, s, s);
	// the engine's context has its origin at the top left
	CGContextTranslateCTM(c, 0, h);
	CGContextScaleCTM(c, 1, -1);
	return c;
}

static NSControl *control(int kind, NSRect f, BOOL on)
{
	NSControl *r;
	if (kind == 0) { NSComboBox *c = [[NSComboBox alloc] initWithFrame:f]; [c setStringValue:@""]; r = c; }
	else { NSPopUpButton *p = [[NSPopUpButton alloc] initWithFrame:f pullsDown:kind == 2]; [p addItemWithTitle:@""]; r = p; }
	[r setEnabled:on];
	return r;
}

// the ways to draw a cell: 0 lockFocus, no view (the engine's), 1 lockFocusFlipped,
// no view, 2 lockFocus, the control as the view, 3 lockFocusFlipped, the control as
// the view, 4 the control draws itself (drawRect:) flipped, 5 the view cached to a bitmap
static void draw(CGContextRef ctx, int kind, NSRect frame, BOOL dark, BOOL on, int way)
{
	NSAppearance *a = [NSAppearance appearanceNamed:dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
	NSControl *c = control(kind, frame, on);
	[c setAppearance:a];
	NSRect r = NSMakeRect(0, 0, frame.size.width, frame.size.height);
	NSImage *image = [[NSImage alloc] initWithSize:frame.size];
	if (way == 5)
	{
		NSBitmapImageRep *rep = [c bitmapImageRepForCachingDisplayInRect:r];
		if (rep != nil)
		{
			[c cacheDisplayInRect:r toBitmapImageRep:rep];
			[image addRepresentation:rep];
		}
	}
	else
	{
		if (way == 1 || way == 3 || way == 4) [image lockFocusFlipped:YES]; else [image lockFocus];
		[a performAsCurrentDrawingAppearance:^{
			if (way == 4) [c drawRect:r];
			else [[c cell] drawWithFrame:r inView:way >= 2 ? c : nil];
		}];
		[image unlockFocus];
	}
	NSGraphicsContext *ns = [NSGraphicsContext graphicsContextWithCGContext:ctx flipped:NO];
	[NSGraphicsContext saveGraphicsState];
	[NSGraphicsContext setCurrentContext:ns];
	CGContextSaveGState(ctx);
	CGContextTranslateCTM(ctx, 0, frame.origin.y + frame.size.height);
	CGContextScaleCTM(ctx, 1, -1);
	[image drawAtPoint:NSMakePoint(frame.origin.x, 0) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
	CGContextRestoreGState(ctx);
	[NSGraphicsContext restoreGraphicsState];
}

static NSString *png(CGContextRef c)
{
	CGImageRef i = CGBitmapContextCreateImage(c);
	NSBitmapImageRep *r = [[NSBitmapImageRep alloc] initWithCGImage:i];
	return [[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}] base64EncodedStringWithOptions:0];
}

int main(int argc, char **argv)
{
	@autoreleasepool
	{
		[NSApplication sharedApplication];
		NSOperatingSystemVersion v = [[NSProcessInfo processInfo] operatingSystemVersion];
		printf("TEXT macOS %ld.%ld.%ld, screen scale %g\n", (long)v.majorVersion, (long)v.minorVersion, (long)v.patchVersion, [[NSScreen mainScreen] backingScaleFactor]);
		for (int dark = 0; dark < 2; dark++)
			for (int s = 1; s <= 2; s++)
			{
				// a column for each way; rows: enabled at 24 and 20, disabled at 24 points high
				CGContextRef sheet = context(6 * 66, 88, s, dark);
				for (int way = 0; way < 6; way++)
				{
					draw(sheet, 0, NSMakeRect(way * 66 + 3, 2, 60, 24), dark, YES, way);
					draw(sheet, 0, NSMakeRect(way * 66 + 3, 32, 60, 20), dark, YES, way);
					draw(sheet, 0, NSMakeRect(way * 66 + 3, 60, 60, 24), dark, NO, way);
				}
				printf("PNG x%d-%s %s\n", s, dark ? "dark" : "light", [png(sheet) UTF8String]);
			}
	}
	return 0;
}
