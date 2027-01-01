/* Copyright (C) 2026 OXT-Beyond contributors.
 
 This file is part of OXT-Beyond.
 
 OXT-Beyond is free software; you can redistribute it and/or modify it under
 the terms of the GNU General Public License v3 as published by the Free
 Software Foundation.
 
 OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
 WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 details.
 
 You should have received a copy of the GNU General Public License
 along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

// OXT-Beyond: the calls of AppKit, CoreGraphics and CoreAudio that the engine makes
// (mac-*.mm) give what the older ones gave, which Apple wants nobody to make any
// more. Each test asks both.
//
// Nothing of the engine is used here, so this can be built by itself:
//   clang++ -std=c++17 -w -D_MACOSX -Ilibcpptest/googletest/googletest/include
//     -Ilibcpptest/googletest/googletest engine/test/test_mac_appkit.mm
//     libcpptest/googletest/googletest/src/gtest-all.cc
//     libcpptest/googletest/googletest/src/gtest_main.cc -framework Cocoa
//     -framework AudioToolbox -framework CoreAudio -framework CoreImage

#include "gtest/gtest.h"

// (the engine of a server has no windows, and with that none of these)
#if defined(_MACOSX) && !defined(MODE_SERVER)

#include <Cocoa/Cocoa.h>

#include <AudioToolbox/AudioToolbox.h>
#include <CoreImage/CoreImage.h>

#include <dlfcn.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>
#include <vector>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace
{

class MacAppKit: public testing::Test
{
protected:
	void SetUp() override
	{
		m_pool = [[NSAutoreleasePool alloc] init];
		[NSApplication sharedApplication];
	}

	void TearDown() override
	{
		[m_pool drain];
	}

private:
	NSAutoreleasePool *m_pool = nil;
};

std::string Words(id p_object)
{
	return p_object == nil ? "nil" : [[p_object description] UTF8String];
}

std::string Parts(NSColor *p_color)
{
	if (p_color == nil)
		return "nil";

	char t_text[256];
	snprintf(t_text, sizeof(t_text), "%.17g %.17g %.17g %.17g", [p_color redComponent], [p_color greenComponent], [p_color blueComponent], [p_color alphaComponent]);
	return t_text;
}

// As it is in the light appearance, and in the dark one
void InBothAppearances(void (^p_block)(NSString *))
{
	if (@available(macOS 11.0, *))
		for(NSAppearanceName t_name in @[NSAppearanceNameAqua, NSAppearanceNameDarkAqua])
			[[NSAppearance appearanceNamed: t_name] performAsCurrentDrawingAppearance: ^{ p_block(t_name); }];
}

////////////////////////////////////////////////////////////////////////////////

TEST_F(MacAppKit, PlacesInAWindowAndOnTheScreen)
{
	for(NSWindowStyleMask t_style : { (NSWindowStyleMask)NSWindowStyleMaskBorderless, NSWindowStyleMaskTitled | NSWindowStyleMaskResizable })
		for(NSRect t_rect : { NSMakeRect(0, 0, 200, 150), NSMakeRect(-500.5, 97.25, 300, 20), NSMakeRect(1500, -200, 1, 1) })
		{
			NSWindow *t_window = [[[NSWindow alloc] initWithContentRect: t_rect styleMask: t_style backing: NSBackingStoreBuffered defer: YES] autorelease];
			[t_window setReleasedWhenClosed: NO];
			for(NSPoint t_point : { NSZeroPoint, NSMakePoint(10, 20), NSMakePoint(-3.5, 7.25), NSMakePoint(5000, -5000), NSMakePoint(0.1, 1e-3) })
			{
				EXPECT_TRUE(NSEqualPoints([t_window convertBaseToScreen: t_point], [t_window convertPointToScreen: t_point])) << t_point.x << ", " << t_point.y;
				EXPECT_TRUE(NSEqualPoints([t_window convertScreenToBase: t_point], [t_window convertPointFromScreen: t_point])) << t_point.x << ", " << t_point.y;
			}
		}
}

TEST_F(MacAppKit, ColoursAsCalibratedRGB)
{
	NSMutableArray<NSColor *> *t_colors = [NSMutableArray array];
	for(NSColorList *t_list in [NSColorList availableColorLists])
		for(NSColorListName t_key in [t_list allKeys])
			[t_colors addObject: [t_list colorWithKey: t_key]];
	EXPECT_GT([t_colors count], 50u);

	[t_colors addObjectsFromArray: @[
		[NSColor selectedTextBackgroundColor], [NSColor selectedControlColor], [NSColor keyboardFocusIndicatorColor], [NSColor shadowColor],
		[NSColor controlTextColor], [NSColor disabledControlTextColor], [NSColor textBackgroundColor], [NSColor windowBackgroundColor],
		[NSColor controlBackgroundColor], [NSColor controlColor], [NSColor selectedMenuItemColor], [NSColor controlShadowColor],
		[NSColor controlHighlightColor], [NSColor controlLightHighlightColor], [NSColor clearColor],
		[NSColor colorWithCalibratedRed: 0.1 green: 0.5 blue: 0.9 alpha: 0.3], [NSColor colorWithDeviceRed: 0.1 green: 0.5 blue: 0.9 alpha: 0.3],
		[NSColor colorWithSRGBRed: 0.1 green: 0.5 blue: 0.9 alpha: 0.3], [NSColor colorWithDisplayP3Red: 1 green: 0 blue: 0.2 alpha: 1],
		[NSColor colorWithDeviceCyan: 0.1 magenta: 0.5 yellow: 0.9 black: 0.2 alpha: 1], [NSColor colorWithCalibratedWhite: 0.4 alpha: 0.5],
		[NSColor colorWithDeviceWhite: 0.4 alpha: 1], [NSColor colorWithGenericGamma22White: 0.4 alpha: 1],
		// (this can be none)
		[NSColor colorWithPatternImage: [[[NSImage alloc] initWithSize: NSMakeSize(4, 4)] autorelease]],
	]];

	InBothAppearances(^(NSString *p_appearance) {
		for(NSColor *t_color in t_colors)
			EXPECT_EQ(Parts([t_color colorUsingColorSpaceName: NSCalibratedRGBColorSpace]), Parts([t_color colorUsingColorSpace: [NSColorSpace genericRGBColorSpace]])) << Words(t_color) << " in " << [p_appearance UTF8String];
	});
}

TEST_F(MacAppKit, ColoursOfAList)
{
	InBothAppearances(^(NSString *p_appearance) {
		NSColorSpace *t_space = [NSColorSpace genericRGBColorSpace];
		EXPECT_EQ(Parts([[NSColor alternateSelectedControlColor] colorUsingColorSpace: t_space]), Parts([[NSColor selectedContentBackgroundColor] colorUsingColorSpace: t_space])) << [p_appearance UTF8String];
		EXPECT_EQ(Parts([[NSColor secondarySelectedControlColor] colorUsingColorSpace: t_space]), Parts([[NSColor unemphasizedSelectedContentBackgroundColor] colorUsingColorSpace: t_space])) << [p_appearance UTF8String];
	});
}

TEST_F(MacAppKit, ContextsToDrawIn)
{
	NSImage *t_image = [[[NSImage alloc] initWithSize: NSMakeSize(4, 4)] autorelease];
	[t_image lockFocus];
	EXPECT_NE(nullptr, [[NSGraphicsContext currentContext] CGContext]);
	EXPECT_EQ([[NSGraphicsContext currentContext] graphicsPort], (void *)[[NSGraphicsContext currentContext] CGContext]);
	[t_image unlockFocus];
}

TEST_F(MacAppKit, ColourProfiles)
{
	NSString *t_folder = @"/System/Library/ColorSync/Profiles";
	int t_count = 0;
	for(NSString *t_name in [[NSFileManager defaultManager] enumeratorAtPath: t_folder])
	{
		NSData *t_profile = [NSData dataWithContentsOfFile: [t_folder stringByAppendingPathComponent: t_name]];
		if (![[t_name pathExtension] isEqual: @"icc"] || t_profile == nil)
			continue;
		t_count++;

		// (and with an end that is missing)
		for(NSUInteger t_length : { [t_profile length], [t_profile length] - 1, (NSUInteger)300, (NSUInteger)128, (NSUInteger)1, (NSUInteger)0 })
		{
			NSData *t_data = [t_profile subdataWithRange: NSMakeRange(0, MIN(t_length, [t_profile length]))];
			CGColorSpaceRef t_old = CGColorSpaceCreateWithICCProfile((CFDataRef)t_data);
			CGColorSpaceRef t_new = CGColorSpaceCreateWithICCData((CFDataRef)t_data);
			EXPECT_TRUE(t_old == t_new || (t_old != nil && t_new != nil && CFEqual(t_old, t_new))) << [t_name UTF8String] << ", " << t_length << " bytes";
			EXPECT_EQ(CGColorSpaceGetModel(t_old), CGColorSpaceGetModel(t_new)) << [t_name UTF8String];
			EXPECT_EQ(CGColorSpaceGetNumberOfComponents(t_old), CGColorSpaceGetNumberOfComponents(t_new)) << [t_name UTF8String];
			CGColorSpaceRelease(t_old);
			CGColorSpaceRelease(t_new);
		}
	}
	EXPECT_GT(t_count, 5);
}

// What mac-scripting.mm has of JavaScriptCore
TEST_F(MacAppKit, FunctionsOfALibrary)
{
	const char t_path[] = "/System/Library/Frameworks/JavaScriptCore.framework/Versions/A/JavaScriptCore";
	const mach_header *t_old = NSAddImage(t_path, NSADDIMAGE_OPTION_WITH_SEARCHING | NSADDIMAGE_OPTION_MATCH_FILENAME_BY_INSTALLNAME);
	void *t_new = dlopen(t_path, RTLD_LAZY);
	ASSERT_NE(nullptr, t_old);
	ASSERT_NE(nullptr, t_new);
	for(std::string t_name : { "JSGlobalContextCreate", "JSEvaluateScript", "JSStringCreateWithCFString", "JSValueToStringCopy", "JSObjectMake", "JSObjectCallAsFunction" })
	{
		void *t_function = dlsym(t_new, t_name.c_str());
		EXPECT_NE(nullptr, t_function) << t_name;
		EXPECT_EQ(NSAddressOfSymbol(NSLookupSymbolInImage(t_old, ("_" + t_name).c_str(), NSLOOKUPSYMBOLINIMAGE_OPTION_BIND)), t_function) << t_name;
	}
	dlclose(t_new);
}

// The area that is chosen for "import snapshot", with and without what was set first
TEST_F(MacAppKit, TheLineAroundABox)
{
	for(NSSize t_size : { NSMakeSize(1, 1), NSMakeSize(2, 77), NSMakeSize(133, 20) })
	{
		NSData *t_pictures[2];
		for(int i = 0; i < 2; i++)
		{
			NSRect t_rect = NSMakeRect(0, 0, t_size.width, t_size.height);
			NSBox *t_box = [[[NSBox alloc] initWithFrame: t_rect] autorelease];
			[t_box setTitlePosition: NSNoTitle];
			if (i == 0)
				[t_box setBorderType: NSLineBorder];
			[t_box setBoxType: NSBoxCustom];
			[t_box setBorderWidth: 1];
			[t_box setBorderColor: [NSColor whiteColor]];
			[t_box setFillColor: [NSColor grayColor]];

			NSWindow *t_window = [[[NSWindow alloc] initWithContentRect: t_rect styleMask: NSWindowStyleMaskBorderless backing: NSBackingStoreBuffered defer: NO] autorelease];
			[t_window setReleasedWhenClosed: NO];
			[[t_window contentView] addSubview: t_box];
			NSBitmapImageRep *t_picture = [t_box bitmapImageRepForCachingDisplayInRect: t_rect];
			[t_box cacheDisplayInRect: t_rect toBitmapImageRep: t_picture];
			t_pictures[i] = [t_picture TIFFRepresentation];
		}
		EXPECT_TRUE([t_pictures[0] isEqual: t_pictures[1]]) << t_size.width << " x " << t_size.height;
	}
}

// A step of a visual effect of the Mac's, at the scale of the screen
TEST_F(MacAppKit, PicturesOfAnEffect)
{
	for(CGFloat t_scale : { 1.0, 2.0, 1.5 })
	{
		NSData *t_pixels[2];
		for(int i = 0; i < 2; i++)
		{
			CGColorSpaceRef t_space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
			CGContextRef t_context = CGBitmapContextCreate(NULL, 180, 140, 8, 180 * 4, t_space, kCGImageAlphaPremultipliedFirst | (CGBitmapInfo)kCGBitmapByteOrder32Host);
			CGContextScaleCTM(t_context, t_scale, t_scale);
			CIFilter *t_filter = [CIFilter filterWithName: @"CICheckerboardGenerator"];
			[t_filter setDefaults];
			[t_filter setValue: @7 forKey: @"inputWidth"];
			CIImage *t_image = [t_filter valueForKey: @"outputImage"];
			CIContext *t_drawing = [CIContext contextWithCGContext: t_context options: nil];
			if (i == 0)
				[t_drawing drawImage: t_image atPoint: CGPointMake(11, 25) fromRect: CGRectMake(0, 0, 50, 40)];
			else
				[t_drawing drawImage: t_image inRect: CGRectMake(11, 25, 50, 40) fromRect: CGRectMake(0, 0, 50, 40)];
			CGContextFlush(t_context);
			t_pixels[i] = [NSData dataWithBytes: CGBitmapContextGetData(t_context) length: 180 * 4 * 140];
			CGContextRelease(t_context);
			CGColorSpaceRelease(t_space);
		}
		EXPECT_TRUE([t_pixels[0] isEqual: t_pixels[1]]) << t_scale;
	}
	for(const char *t_name : { "CIDissolveTransition", "swipe", "", "a b" })
		EXPECT_EQ(Words([NSString stringWithCString: t_name]), Words([NSString stringWithCString: t_name encoding: [NSString defaultCStringEncoding]]));
}

// What the open panel asks of a file when it is given types
TEST_F(MacAppKit, WhatAFileIs)
{
	char t_folder[] = "/tmp/oxtXXXXXX";
	ASSERT_NE(nullptr, mkdtemp(t_folder));
	std::string f = t_folder;
	mkdir((f + "/folder").c_str(), 0755);
	fclose(fopen((f + "/file").c_str(), "w"));
	fclose(fopen((f + "/typed").c_str(), "w"));
	[[NSFileManager defaultManager] setAttributes: @{ NSFileHFSTypeCode: @((OSType)'TEXT'), NSFileHFSCreatorCode: @((OSType)'ttxt') } ofItemAtPath: @((f + "/typed").c_str()) error: nil];
	symlink("typed", (f + "/link").c_str());
	symlink("link", (f + "/link2").c_str());
	symlink("folder", (f + "/folderlink").c_str());
	symlink("nothing", (f + "/brokenlink").c_str());
	// (to other links, out of a folder and into one, with the whole path, and to itself)
	symlink("link2", (f + "/link3").c_str());
	symlink("folderlink", (f + "/folderlink2").c_str());
	symlink("brokenlink", (f + "/brokenlink2").c_str());
	symlink("../typed", (f + "/folder/up").c_str());
	symlink("folderlink/up", (f + "/throughlink").c_str());
	symlink("folderlink/", (f + "/slashlink").c_str());
	symlink((f + "/typed").c_str(), (f + "/wholelink").c_str());
	symlink("~", (f + "/tildelink").c_str());
	symlink("selflink", (f + "/selflink").c_str());

	for(std::string t_path : { f, f + "/folder", f + "/file", f + "/typed", f + "/link", f + "/link2", f + "/link3", f + "/folderlink", f + "/folderlink2", f + "/brokenlink", f + "/brokenlink2", f + "/folder/up", f + "/folderlink/up",
			f + "/folderlink2/up", f + "/throughlink", f + "/slashlink", f + "/wholelink", f + "/tildelink", f + "/selflink", f + "/nothing", std::string("/"), std::string("/tmp"), std::string("/etc/hosts"), std::string("/Applications") })
	{
		NSDictionary *t_old = [[NSFileManager defaultManager] fileAttributesAtPath: @(t_path.c_str()) traverseLink: YES];

		NSString *t_file = @(t_path.c_str());
		NSString *t_target = [[NSFileManager defaultManager] destinationOfSymbolicLinkAtPath: t_file error: nil];
		if (t_target != nil)
			t_file = [t_target hasPrefix: @"/"] ? t_target : [[t_file stringByDeletingLastPathComponent] stringByAppendingPathComponent: t_target];
		NSDictionary *t_new = [[NSFileManager defaultManager] attributesOfItemAtPath: t_file error: nil];

		EXPECT_EQ(t_old == nil, t_new == nil) << t_path;
		for(NSFileAttributeKey t_key in @[NSFileType, NSFileHFSTypeCode, NSFileHFSCreatorCode])
			EXPECT_EQ(Words([t_old objectForKey: t_key]), Words([t_new objectForKey: t_key])) << t_path << ": " << [t_key UTF8String];
	}
	system(("rm -r " + f).c_str());
}

// The volume of the Mac, which is a virtual one's on GitHub's machines. (It is read
// here, and not set: what one call sets the other reads, as it is the device's)
TEST_F(MacAppKit, TheVolumeOfSounds)
{
	AudioObjectPropertyAddress t_address = { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0 };
	UInt32 t_size = 0;
	AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &t_address, 0, NULL, &t_size);
	std::vector<AudioObjectID> t_objects(t_size / sizeof(AudioObjectID));
	if (!t_objects.empty())
		AudioObjectGetPropertyData(kAudioObjectSystemObject, &t_address, 0, NULL, &t_size, t_objects.data());
	t_objects.push_back(kAudioObjectSystemObject);
	t_objects.push_back(kAudioObjectUnknown);

	for(AudioObjectID t_object : t_objects)
		for(AudioObjectPropertySelector t_what : std::initializer_list<AudioObjectPropertySelector>{ kAudioHardwareServiceDeviceProperty_VirtualMainVolume, kAudioDevicePropertyMute, kAudioHardwarePropertyDefaultOutputDevice })
			for(AudioObjectPropertyScope t_scope : std::initializer_list<AudioObjectPropertyScope>{ kAudioDevicePropertyScopeOutput, kAudioObjectPropertyScopeGlobal })
			{
				t_address.mSelector = t_what;
				t_address.mScope = t_scope;
				EXPECT_EQ(AudioHardwareServiceHasProperty(t_object, &t_address), AudioObjectHasProperty(t_object, &t_address)) << t_object << " " << t_what;

				Boolean t_settable[2] = { 2, 2 };
				EXPECT_EQ(AudioHardwareServiceIsPropertySettable(t_object, &t_address, &t_settable[0]), AudioObjectIsPropertySettable(t_object, &t_address, &t_settable[1])) << t_object << " " << t_what;
				EXPECT_EQ(t_settable[0], t_settable[1]) << t_object << " " << t_what;

				UInt32 t_values[2] = { 7, 7 }, t_sizes[2] = { 4, 4 };
				EXPECT_EQ(AudioHardwareServiceGetPropertyData(t_object, &t_address, 0, NULL, &t_sizes[0], &t_values[0]), AudioObjectGetPropertyData(t_object, &t_address, 0, NULL, &t_sizes[1], &t_values[1])) << t_object << " " << t_what;
				EXPECT_EQ(t_values[0], t_values[1]) << t_object << " " << t_what;
			}
}

} // namespace

#endif
