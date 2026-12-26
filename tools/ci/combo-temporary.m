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

static void draw(CGContextRef ctx, int kind, NSRect frame, BOOL dark, BOOL on, BOOL flipped)
{
	NSAppearance *a = [NSAppearance appearanceNamed:dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
	NSControl *c = control(kind, frame, on);
	[c setAppearance:a];
	NSImage *image = [[NSImage alloc] initWithSize:frame.size];
	if (flipped) [image lockFocusFlipped:YES]; else [image lockFocus];
	NSRect r = NSMakeRect(0, 0, frame.size.width, frame.size.height);
	[a performAsCurrentDrawingAppearance:^{ [[c cell] drawWithFrame:r inView:nil]; }];
	[image unlockFocus];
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

// the pixels in which two contexts differ, and by how much at most
static NSString *differ(CGContextRef a, CGContextRef b)
{
	size_t w = CGBitmapContextGetWidth(a), h = CGBitmapContextGetHeight(a), row = CGBitmapContextGetBytesPerRow(a);
	const unsigned char *p = CGBitmapContextGetData(a), *q = CGBitmapContextGetData(b);
	int n = 0, most = 0;
	for (size_t y = 0; y < h; y++)
		for (size_t x = 0; x < w; x++)
		{
			int d = 0;
			for (int i = 0; i < 3; i++) d = MAX(d, abs(p[y * row + x * 4 + i] - q[y * row + x * 4 + i]));
			if (d) n++;
			most = MAX(most, d);
		}
	return [NSString stringWithFormat:@"%d by at most %d", n, most];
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
		NSMutableString *out = [NSMutableString string];
		[out appendFormat:@"%@, screen scale %g\n", [[NSProcessInfo processInfo] operatingSystemVersionString], [[NSScreen mainScreen] backingScaleFactor]];
		int heights[] = {20, 22, 24, 26, 32};
		for (int s = 1; s <= 2; s++)
			for (int dark = 0; dark < 2; dark++)
			{
				// left lockFocus, right lockFocusFlipped; a row for each height, enabled and disabled
				int W = 2 * 90, H = 0;
				for (int i = 0; i < 5; i++) H += 2 * (heights[i] + 6);
				CGContextRef sheet = context(W, H, s, dark);
				int y = 3;
				for (int i = 0; i < 5; i++)
					for (int on = 1; on >= 0; on--)
					{
						int h = heights[i];
						CGContextRef a = context(90, h + 6, s, dark), b = context(90, h + 6, s, dark);
						draw(a, 0, NSMakeRect(5, 3, 80, h), dark, on, NO);
						draw(b, 0, NSMakeRect(5, 3, 80, h), dark, on, YES);
						[out appendFormat:@"x%d %@ height %d %@: %@\n", s, dark ? @"dark" : @"light", h, on ? @"enabled" : @"disabled", differ(a, b)];
						draw(sheet, 0, NSMakeRect(5, y, 80, h), dark, on, NO);
						draw(sheet, 0, NSMakeRect(95, y, 80, h), dark, on, YES);
						y += h + 6;
					}
				printf("PNG x%d-%s %s\n", s, dark ? "dark" : "light", [png(sheet) UTF8String]);
			}
		// the other two that open a menu, as the engine draws them
		CGContextRef other = context(180, 60, 1, NO);
		draw(other, 1, NSMakeRect(5, 3, 80, 20), NO, YES, NO); draw(other, 1, NSMakeRect(95, 3, 80, 20), NO, YES, YES);
		draw(other, 2, NSMakeRect(5, 30, 80, 22), NO, YES, NO); draw(other, 2, NSMakeRect(95, 30, 80, 22), NO, YES, YES);
		printf("PNG others %s\n", [png(other) UTF8String]);
		printf("TEXT %s\n", [[out stringByReplacingOccurrencesOfString:@"\n" withString:@"%0A"] UTF8String]);
	}
	return 0;
}
