// Temporary: the engine's own code that draws a Mac's buttons, before and after,
// cut out of engine/src/osxtheme.mm, each kind drawn by both. Not for merging.
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#include <stdio.h>
#include <stdint.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

struct MCRectangle { int16_t x, y, width, height; };
enum Widget_Type { WTHEME_TYPE_OTHER, WTHEME_TYPE_BEVELBUTTON, WTHEME_TYPE_PULLDOWN };
struct MCThemeDrawInfo
{
	MCRectangle dest;
	bool light_appearance;
	struct { HIRect bounds; HIThemeButtonDrawInfo info; Widget_Type widget_type; } button;
};
#define kMCMacFlexiblePushHeight 30
static bool s_dark = false;
bool MCPlatformGetSystemAppearanceIsDark(void) { return s_dark; }
static void convertmctocgrect(MCRectangle r, CGRect& r_cg)
{
	r_cg = CGRectMake(r.x, r.y, r.width, r.height);
}
static void MCMacThemeDrawInAppearance(NSAppearance *p_appearance, void (^p_draw)(void))
{
	if (p_appearance == nil)
	{
		p_draw();
		return;
	}
	if (@available(macOS 11.0, *))
		[p_appearance performAsCurrentDrawingAppearance:p_draw];
	else if (@available(macOS 10.14, *))
	{
		NSAppearance *t_old = [NSAppearance currentAppearance];
		[NSAppearance setCurrentAppearance:p_appearance];
		p_draw();
		[NSAppearance setCurrentAppearance:t_old];
	}
	else
		p_draw();
}

static void draw_before(MCThemeDrawInfo& p_info, CGContextRef t_context)
{
			bool t_use_modern = false;
			if (@available(macOS 10.14, *))
			{
				t_use_modern = true;
				
				// tperry 2nd November 2025
				// For push buttons, use the original destination rect (p_info.dest) instead of
				// HITheme-adjusted bounds. NSButton handles its own sizing, antialiasing, and shadows.
				// HITheme adjustments (insets/offsets) were causing incorrect sizing.
				NSRect t_frame;
				bool t_is_push_button = (p_info.button.info.kind == kThemePushButton);
				if (t_is_push_button)
				{
					CGRect t_dest_rect;
					convertmctocgrect(p_info.dest, t_dest_rect);
					t_frame = NSRectFromCGRect(t_dest_rect);
					
					// Adjust frame width to fill container properly:
					// - Expand width by 5px on each side (10px total)
					t_frame.origin.x -= 5;
					t_frame.size.width += 10;
				}
				else
				{
					// For other button types (checkboxes, radio, popups), use adjusted bounds
					t_frame = NSRectFromCGRect(p_info.button.bounds);
				}
				
				// Set appearance (the light one for a printer: light_appearance)
				extern bool MCPlatformGetSystemAppearanceIsDark(void);
				NSAppearance *t_appearance = MCPlatformGetSystemAppearanceIsDark() && !p_info.light_appearance ?
					[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua] :
					[NSAppearance appearanceNamed:NSAppearanceNameAqua];
				
				NSControl *t_control = nil;
				
				// Create appropriate control based on button kind
				if (p_info.button.info.kind == kThemeComboBox)
				{
					// Combo box
					NSComboBox *t_combo = [[NSComboBox alloc] initWithFrame:t_frame];
					[t_combo setStringValue:@""];
					t_control = t_combo;
				}
				else if (p_info.button.info.kind == kThemePopupButton)
				{
					// Option/Popup menu (shows popup arrow)
					NSPopUpButton *t_popup = [[NSPopUpButton alloc] initWithFrame:t_frame pullsDown:NO];
					[t_popup addItemWithTitle:@""];
					t_control = t_popup;
				}
				else if (p_info.button.info.kind == kThemeBevelButton && p_info.button.widget_type == WTHEME_TYPE_PULLDOWN)
				{
					// Pulldown menu (shows pulldown arrow)
					// Only WTHEME_TYPE_PULLDOWN should show the arrow, not WTHEME_TYPE_BEVELBUTTON (rectangle buttons)
					NSPopUpButton *t_popup = [[NSPopUpButton alloc] initWithFrame:t_frame pullsDown:YES];
					[t_popup addItemWithTitle:@""];
					t_control = t_popup;
				}
				else if (p_info.button.info.kind == kThemeBevelButton && p_info.button.widget_type == WTHEME_TYPE_BEVELBUTTON)
				{
					// Rectangle button (no arrow)
					// Use a regular NSButton with textured square bezel style
					NSButton *t_button = [[NSButton alloc] initWithFrame:t_frame];
					[t_button setButtonType:NSMomentaryPushInButton];
					[t_button setBezelStyle:NSBezelStyleTexturedSquare];
					[t_button setTitle:@""];
					t_control = t_button;
				}
				else if (p_info.button.info.kind == kThemeCheckBox || p_info.button.info.kind == kThemeSmallCheckBox)
				{
					// Checkbox
					NSButton *t_button = [[NSButton alloc] initWithFrame:t_frame];
					[t_button setButtonType:NSSwitchButton];
					[t_button setTitle:@""];  // No title, just the checkbox
					
					// Set state
					if (p_info.button.info.value == kThemeButtonOn)
						[t_button setState:NSOnState];
					else if (p_info.button.info.value == kThemeButtonMixed)
						[t_button setState:NSMixedState];
					else
						[t_button setState:NSOffState];
					
					t_control = t_button;
				}
				else if (p_info.button.info.kind == kThemeRadioButton || p_info.button.info.kind == kThemeSmallRadioButton)
				{
					// Radio button
					NSButton *t_button = [[NSButton alloc] initWithFrame:t_frame];
					[t_button setButtonType:NSRadioButton];
					[t_button setTitle:@""];  // No title, just the radio
					
					// tperry 7-12-2025 -- Set state based on value (ON/OFF), not pressed state
					// The pressed state (mouse down) should be handled by highlighted property
					if (p_info.button.info.value == kThemeButtonOn)
						[t_button setState:NSOnState];
					else
						[t_button setState:NSOffState];
					
					// tperry 7-12-2025 -- Handle pressed state (mouse down) separately from selected state
					// This fixes autohilite radio buttons showing as always hilited
					if (p_info.button.info.state == kThemeStatePressed)
						[t_button setHighlighted:YES];
					
					t_control = t_button;
				}
				else if (p_info.button.info.kind == kThemePushButton)
				{
					// Push button
					// OXT-Beyond: a push button's rounded bezel is the Mac's
					// own height, about 21 points, whatever the frame: a
					// standard button made taller kept a 21-point bezel in
					// the middle of its rect, the rest of the rect empty
					// (Skids, openxtalk.org p=25824). One taller than
					// kMCMacFlexiblePushHeight gets the bezel that AppKit
					// draws at any height (NSBezelStyleRegularSquare, which
					// macOS 14's SDK calls NSBezelStyleFlexiblePush), with
					// its rounded corners, as Windows and Linux draw a tall
					// button its whole height. It is drawn in the button's
					// own rect: the 5 points either side are the push
					// bezel's (above). From macOS 11: before, that style is
					// a square bevel. A button of the usual height, up to
					// kMCMacFlexiblePushHeight, keeps the push bezel, as
					// before
					bool t_flexible = false;
					if (@available(macOS 11.0, *))
						t_flexible = p_info.dest.height > kMCMacFlexiblePushHeight;
					if (t_flexible)
					{
						t_frame.origin.x += 5;
						t_frame.size.width -= 10;
					}
					
					NSButton *t_button = [[NSButton alloc] initWithFrame:t_frame];
					[t_button setButtonType:NSMomentaryPushInButton];
					[t_button setBezelStyle:t_flexible ? NSBezelStyleRegularSquare : NSRoundedBezelStyle];
					[t_button setTitle:@""];
					
					// Check if this is a default button (has default adornment)
					if (p_info.button.info.adornment == kThemeAdornmentDefault)
					{
						[t_button setKeyEquivalent:@"\r"];  // Makes it the default button
					}
					
					// tperry 17-01-2026 -- Handle hilite/pressed state for standard buttons
					// When hilite is true (kThemeButtonOn) or button is pressed, show highlighted state
					// This makes the button slightly lighter (RGB 116,119,121 vs 93,96,96)
					if (p_info.button.info.value == kThemeButtonOn || 
					    p_info.button.info.state == kThemeStatePressed)
					{
						[t_button setHighlighted:YES];
					}
					
					t_control = t_button;
				}
				else
				{
					// Fallback to HITheme for unknown types
					t_use_modern = false;
				}
				
				if (t_use_modern && t_control != nil)
				{
					// Set common properties
					[t_control setAppearance:t_appearance];
					[t_control setEnabled:(p_info.button.info.state != kThemeStateInactive)];
					
					// Create a flipped image to draw the control correctly
					NSImage *t_image = [[NSImage alloc] initWithSize:t_frame.size];
					[t_image lockFocus];
					
					// Draw into the image with correct orientation
					NSRect t_draw_rect = NSMakeRect(0, 0, t_frame.size.width, t_frame.size.height);
					MCMacThemeDrawInAppearance(t_appearance, ^{
						[[t_control cell] drawWithFrame:t_draw_rect inView:nil];
					});
					
					[t_image unlockFocus];
					
					// Now draw the image into the context (flipped)
					NSGraphicsContext *t_ns_context = [NSGraphicsContext graphicsContextWithCGContext:t_context flipped:NO];
					[NSGraphicsContext saveGraphicsState];
					[NSGraphicsContext setCurrentContext:t_ns_context];
					
					// Flip and draw
					CGContextSaveGState(t_context);
					CGContextTranslateCTM(t_context, 0, t_frame.origin.y + t_frame.size.height);
					CGContextScaleCTM(t_context, 1.0, -1.0);
					
					[t_image drawAtPoint:NSMakePoint(t_frame.origin.x, 0) 
					            fromRect:NSZeroRect 
					           operation:NSCompositingOperationSourceOver 
					            fraction:1.0];
					
					CGContextRestoreGState(t_context);
					[NSGraphicsContext restoreGraphicsState];
					[t_image release];
					[t_control release];
				}
			}
			
}

static void draw_after(MCThemeDrawInfo& p_info, CGContextRef t_context)
{
			bool t_use_modern = false;
			if (@available(macOS 10.14, *))
			{
				t_use_modern = true;
				
				// tperry 2nd November 2025
				// For push buttons, use the original destination rect (p_info.dest) instead of
				// HITheme-adjusted bounds. NSButton handles its own sizing, antialiasing, and shadows.
				// HITheme adjustments (insets/offsets) were causing incorrect sizing.
				NSRect t_frame;
				bool t_is_push_button = (p_info.button.info.kind == kThemePushButton);
				if (t_is_push_button)
				{
					CGRect t_dest_rect;
					convertmctocgrect(p_info.dest, t_dest_rect);
					t_frame = NSRectFromCGRect(t_dest_rect);
					
					// Adjust frame width to fill container properly:
					// - Expand width by 5px on each side (10px total)
					t_frame.origin.x -= 5;
					t_frame.size.width += 10;
				}
				else
				{
					// For other button types (checkboxes, radio, popups), use adjusted bounds
					t_frame = NSRectFromCGRect(p_info.button.bounds);
				}
				
				// Set appearance (the light one for a printer: light_appearance)
				extern bool MCPlatformGetSystemAppearanceIsDark(void);
				NSAppearance *t_appearance = MCPlatformGetSystemAppearanceIsDark() && !p_info.light_appearance ?
					[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua] :
					[NSAppearance appearanceNamed:NSAppearanceNameAqua];
				
				NSControl *t_control = nil;
				
				// Create appropriate control based on button kind
				if (p_info.button.info.kind == kThemeComboBox)
				{
					// Combo box
					NSComboBox *t_combo = [[NSComboBox alloc] initWithFrame:t_frame];
					[t_combo setStringValue:@""];
					t_control = t_combo;
				}
				else if (p_info.button.info.kind == kThemePopupButton)
				{
					// Option/Popup menu (shows popup arrow)
					NSPopUpButton *t_popup = [[NSPopUpButton alloc] initWithFrame:t_frame pullsDown:NO];
					[t_popup addItemWithTitle:@""];
					t_control = t_popup;
				}
				else if (p_info.button.info.kind == kThemeBevelButton && p_info.button.widget_type == WTHEME_TYPE_PULLDOWN)
				{
					// Pulldown menu (shows pulldown arrow)
					// Only WTHEME_TYPE_PULLDOWN should show the arrow, not WTHEME_TYPE_BEVELBUTTON (rectangle buttons)
					NSPopUpButton *t_popup = [[NSPopUpButton alloc] initWithFrame:t_frame pullsDown:YES];
					[t_popup addItemWithTitle:@""];
					t_control = t_popup;
				}
				else if (p_info.button.info.kind == kThemeBevelButton && p_info.button.widget_type == WTHEME_TYPE_BEVELBUTTON)
				{
					// Rectangle button (no arrow)
					// Use a regular NSButton with textured square bezel style
					NSButton *t_button = [[NSButton alloc] initWithFrame:t_frame];
					[t_button setButtonType:NSMomentaryPushInButton];
					[t_button setBezelStyle:NSBezelStyleTexturedSquare];
					[t_button setTitle:@""];
					t_control = t_button;
				}
				else if (p_info.button.info.kind == kThemeCheckBox || p_info.button.info.kind == kThemeSmallCheckBox)
				{
					// Checkbox
					NSButton *t_button = [[NSButton alloc] initWithFrame:t_frame];
					[t_button setButtonType:NSSwitchButton];
					[t_button setTitle:@""];  // No title, just the checkbox
					
					// Set state
					if (p_info.button.info.value == kThemeButtonOn)
						[t_button setState:NSOnState];
					else if (p_info.button.info.value == kThemeButtonMixed)
						[t_button setState:NSMixedState];
					else
						[t_button setState:NSOffState];
					
					t_control = t_button;
				}
				else if (p_info.button.info.kind == kThemeRadioButton || p_info.button.info.kind == kThemeSmallRadioButton)
				{
					// Radio button
					NSButton *t_button = [[NSButton alloc] initWithFrame:t_frame];
					[t_button setButtonType:NSRadioButton];
					[t_button setTitle:@""];  // No title, just the radio
					
					// tperry 7-12-2025 -- Set state based on value (ON/OFF), not pressed state
					// The pressed state (mouse down) should be handled by highlighted property
					if (p_info.button.info.value == kThemeButtonOn)
						[t_button setState:NSOnState];
					else
						[t_button setState:NSOffState];
					
					// tperry 7-12-2025 -- Handle pressed state (mouse down) separately from selected state
					// This fixes autohilite radio buttons showing as always hilited
					if (p_info.button.info.state == kThemeStatePressed)
						[t_button setHighlighted:YES];
					
					t_control = t_button;
				}
				else if (p_info.button.info.kind == kThemePushButton)
				{
					// Push button
					// OXT-Beyond: a push button's rounded bezel is the Mac's
					// own height, about 21 points, whatever the frame: a
					// standard button made taller kept a 21-point bezel in
					// the middle of its rect, the rest of the rect empty
					// (Skids, openxtalk.org p=25824). One taller than
					// kMCMacFlexiblePushHeight gets the bezel that AppKit
					// draws at any height (NSBezelStyleRegularSquare, which
					// macOS 14's SDK calls NSBezelStyleFlexiblePush), with
					// its rounded corners, as Windows and Linux draw a tall
					// button its whole height. It is drawn in the button's
					// own rect: the 5 points either side are the push
					// bezel's (above). From macOS 11: before, that style is
					// a square bevel. A button of the usual height, up to
					// kMCMacFlexiblePushHeight, keeps the push bezel, as
					// before
					bool t_flexible = false;
					if (@available(macOS 11.0, *))
						t_flexible = p_info.dest.height > kMCMacFlexiblePushHeight;
					if (t_flexible)
					{
						t_frame.origin.x += 5;
						t_frame.size.width -= 10;
					}
					
					NSButton *t_button = [[NSButton alloc] initWithFrame:t_frame];
					[t_button setButtonType:NSMomentaryPushInButton];
					[t_button setBezelStyle:t_flexible ? NSBezelStyleRegularSquare : NSRoundedBezelStyle];
					[t_button setTitle:@""];
					
					// Check if this is a default button (has default adornment)
					if (p_info.button.info.adornment == kThemeAdornmentDefault)
					{
						[t_button setKeyEquivalent:@"\r"];  // Makes it the default button
					}
					
					// tperry 17-01-2026 -- Handle hilite/pressed state for standard buttons
					// When hilite is true (kThemeButtonOn) or button is pressed, show highlighted state
					// This makes the button slightly lighter (RGB 116,119,121 vs 93,96,96)
					if (p_info.button.info.value == kThemeButtonOn || 
					    p_info.button.info.state == kThemeStatePressed)
					{
						[t_button setHighlighted:YES];
					}
					
					t_control = t_button;
				}
				else
				{
					// Fallback to HITheme for unknown types
					t_use_modern = false;
				}
				
				if (t_use_modern && t_control != nil)
				{
					// Set common properties
					[t_control setAppearance:t_appearance];
					[t_control setEnabled:(p_info.button.info.state != kThemeStateInactive)];
					
					// Create a flipped image to draw the control correctly
					NSImage *t_image = [[NSImage alloc] initWithSize:t_frame.size];
					
					// OXT-Beyond: macOS 26 draws a combo box the other way up
					// when its cell is given no view: the arrow pointed up. It
					// is drawn as in a window, flipped and with its control as
					// the view: the right way up there, and on macOS 15 the
					// same to the pixel as before
					bool t_as_in_window = p_info.button.info.kind == kThemeComboBox;
					if (t_as_in_window)
						[t_image lockFocusFlipped:YES];
					else
						[t_image lockFocus];
					
					// Draw into the image with correct orientation
					NSRect t_draw_rect = NSMakeRect(0, 0, t_frame.size.width, t_frame.size.height);
					MCMacThemeDrawInAppearance(t_appearance, ^{
						[[t_control cell] drawWithFrame:t_draw_rect inView:t_as_in_window ? t_control : nil];
					});
					
					[t_image unlockFocus];
					
					// Now draw the image into the context (flipped)
					NSGraphicsContext *t_ns_context = [NSGraphicsContext graphicsContextWithCGContext:t_context flipped:NO];
					[NSGraphicsContext saveGraphicsState];
					[NSGraphicsContext setCurrentContext:t_ns_context];
					
					// Flip and draw
					CGContextSaveGState(t_context);
					CGContextTranslateCTM(t_context, 0, t_frame.origin.y + t_frame.size.height);
					CGContextScaleCTM(t_context, 1.0, -1.0);
					
					[t_image drawAtPoint:NSMakePoint(t_frame.origin.x, 0) 
					            fromRect:NSZeroRect 
					           operation:NSCompositingOperationSourceOver 
					            fraction:1.0];
					
					CGContextRestoreGState(t_context);
					[NSGraphicsContext restoreGraphicsState];
					[t_image release];
					[t_control release];
				}
			}
			
}

// a context as the engine draws into: the first row at the top, y going down
static CGContextRef context(int w, int h, int scale, BOOL dark)
{
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef c = CGBitmapContextCreate(NULL, w * scale, h * scale, 8, w * scale * 4, space, (uint32_t)kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	CGFloat g = dark ? 0.15 : 1;
	CGContextSetRGBFillColor(c, g, g, g, 1);
	CGContextFillRect(c, CGRectMake(0, 0, w * scale, h * scale));
	CGContextScaleCTM(c, scale, scale);
	CGContextTranslateCTM(c, 0, h);
	CGContextScaleCTM(c, 1, -1);
	return c;
}

static NSString *png(CGContextRef c)
{
	CGImageRef i = CGBitmapContextCreateImage(c);
	NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithCGImage:i];
	return [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] base64EncodedStringWithOptions:0];
}

static uint32_t hash(CGContextRef c)
{
	const uint8_t *p = (const uint8_t *)CGBitmapContextGetData(c);
	size_t n = CGBitmapContextGetBytesPerRow(c) * CGBitmapContextGetHeight(c);
	uint32_t h = 2166136261u;
	for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
	return h;
}

struct Kind { const char *name; int kind; Widget_Type type; int height; int value; int adornment; };
static const Kind k_kinds[] =
{
	{ "combo24", kThemeComboBox, WTHEME_TYPE_OTHER, 24, 0, 0 },
	{ "combo19", kThemeComboBox, WTHEME_TYPE_OTHER, 19, 0, 0 },
	{ "combo40", kThemeComboBox, WTHEME_TYPE_OTHER, 40, 0, 0 },
	{ "option", kThemePopupButton, WTHEME_TYPE_OTHER, 24, 0, 0 },
	{ "pulldown", kThemeBevelButton, WTHEME_TYPE_PULLDOWN, 24, 0, 0 },
	{ "bevel", kThemeBevelButton, WTHEME_TYPE_BEVELBUTTON, 24, 0, 0 },
	{ "check", kThemeCheckBox, WTHEME_TYPE_OTHER, 20, kThemeButtonOn, 0 },
	{ "checkoff", kThemeCheckBox, WTHEME_TYPE_OTHER, 20, kThemeButtonOff, 0 },
	{ "radio", kThemeRadioButton, WTHEME_TYPE_OTHER, 20, kThemeButtonOn, 0 },
	{ "push", kThemePushButton, WTHEME_TYPE_OTHER, 24, 0, 0 },
	{ "default", kThemePushButton, WTHEME_TYPE_OTHER, 24, 0, kThemeAdornmentDefault },
	{ "tallpush", kThemePushButton, WTHEME_TYPE_OTHER, 40, 0, 0 },
};

int main(int argc, char **argv)
{
	@autoreleasepool
	{
		[NSApplication sharedApplication];
		NSOperatingSystemVersion v = [[NSProcessInfo processInfo] operatingSystemVersion];
		printf("TEXT macOS %ld.%ld.%ld", (long)v.majorVersion, (long)v.minorVersion, (long)v.patchVersion);
		int n = sizeof(k_kinds) / sizeof(k_kinds[0]);
		for (int dark = 0; dark < 2; dark++)
		{
			s_dark = dark != 0;
			for (int s = 1; s <= 2; s++)
			{
				CGContextRef sheet = context(4 * 90, 3 * 88, s, dark);
				for (int k = 0; k < n; k++)
					for (int on = 0; on < 2; on++)
					{
						uint32_t h[2];
						for (int way = 0; way < 2; way++)
						{
							CGContextRef c = context(90, 44, s, dark);
							MCThemeDrawInfo info;
							memset(&info, 0, sizeof info);
							info.dest = (MCRectangle){ 8, 2, 74, (int16_t)k_kinds[k].height };
							info.button.bounds = CGRectMake(8, 2, 74, k_kinds[k].height);
							info.button.info.kind = k_kinds[k].kind;
							info.button.info.state = on ? kThemeStateActive : kThemeStateInactive;
							info.button.info.value = k_kinds[k].value;
							info.button.info.adornment = k_kinds[k].adornment;
							info.button.widget_type = k_kinds[k].type;
							if (way == 0) draw_before(info, c); else draw_after(info, c);
							h[way] = hash(c);
							if (on)
							{
								CGImageRef i = CGBitmapContextCreateImage(c);
								CGContextSaveGState(sheet);
								CGFloat x = (k % 4) * 90, y = (k / 4) * 88 + way * 44;
								CGContextTranslateCTM(sheet, x, y + 44);
								CGContextScaleCTM(sheet, 1, -1);
								CGContextDrawImage(sheet, CGRectMake(0, 0, 90, 44), i);
								CGContextRestoreGState(sheet);
								CGImageRelease(i);
							}
							CGContextRelease(c);
						}
						printf(" | %s %s x%d %s %08x %08x", k_kinds[k].name, dark ? "dark" : "light", s, on ? "on" : "off", h[0], h[1]);
					}
				printf("%s", "");
				if (s == 2) fprintf(stderr, "PNG x2-%s %s\n", dark ? "dark" : "light", [png(sheet) UTF8String]);
			}
		}
		printf("\n");
	}
	return 0;
}
