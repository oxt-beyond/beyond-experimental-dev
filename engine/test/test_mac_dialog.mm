/* Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

// Which files a panel lets the user choose ("answer file ... with type"), against what
// Carbon's alias calls and the older ones of NSFileManager make of the same files

#include "gtest/gtest.h"

#if defined(TARGET_PLATFORM_MACOS_X) && !defined(MODE_SERVER)

#include <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>

#include "globdefs.h"
#include "dskmacfiles.h"

#include <string>
#include <vector>

#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// (the engine's own class, in mac-dialog.mm)
@interface NSObject (OXTFileDialogAccessoryViewOfTheEngine)
- (id)initWithPanel: (NSSavePanel *)panel;
- (void)setTypes: (OXTStringRef *)types length: (uint32_t)count;
- (void)typeChanged: (id)sender;
- (BOOL)panel: (id)sender shouldEnableURL: (NSURL *)url;
@end

namespace
{

class mac_dialog : public testing::Test
{
protected:
	std::string m_folder;
	NSAutoreleasePool *m_pool = nil;

	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		m_pool = [[NSAutoreleasePool alloc] init];
		[NSApplication sharedApplication];
		char t_folder[] = "/private/tmp/oxt-mac-dialog.XXXXXX";
		ASSERT_NE(nullptr, mkdtemp(t_folder));
		m_folder = t_folder;
	}

	void TearDown() override
	{
		system(("rm -rf '" + m_folder + "'").c_str());
		[m_pool release];
		OXTFinalize();
	}

	void Write(const std::string& p_name, const std::string& p_text, OSType p_type = 0, OSType p_creator = 0)
	{
		FILE *t_file = fopen((m_folder + "/" + p_name).c_str(), "wb");
		ASSERT_NE(nullptr, t_file) << p_name;
		fwrite(p_text.data(), 1, p_text.size(), t_file);
		fclose(t_file);
		if (p_type != 0 || p_creator != 0)
			[[NSFileManager defaultManager] setAttributes: @{ NSFileHFSTypeCode: @(p_type), NSFileHFSCreatorCode: @(p_creator) } ofItemAtPath: @((m_folder + "/" + p_name).c_str()) error: nil];
	}
};

// What an alias is for, as the releases had it from Carbon
NSString *OldResolve(NSString *p_path)
{
	FSRef t_ref;
	Boolean t_is_folder = false, t_is_alias = false;
	if (!CFURLGetFSRef((CFURLRef)[NSURL fileURLWithPath: p_path], &t_ref) ||
		FSIsAliasFile(&t_ref, &t_is_alias, &t_is_folder) != noErr || !t_is_alias ||
		FSResolveAliasFileWithMountFlags(&t_ref, true, &t_is_folder, &t_is_alias, kResolveAliasFileNoUI) != noErr)
		return p_path;
	return [[(NSURL *)CFURLCreateFromFSRef(nil, &t_ref) autorelease] path];
}

std::string CodeOf(NSNumber *p_code)
{
	char t_code[5] = { (char)([p_code unsignedLongLongValue] >> 24), (char)([p_code unsignedLongLongValue] >> 16), (char)([p_code unsignedLongLongValue] >> 8), (char)[p_code unsignedLongLongValue], '\0' };
	return t_code;
}

// Whether the releases let the user choose a file, with one extension or none and one code or none
bool OldEnables(NSString *p_path, NSString *p_extension, NSString *p_code)
{
	NSString *t_path = OldResolve(p_path);
	NSDictionary *t_info = [[NSFileManager defaultManager] fileAttributesAtPath: t_path traverseLink: YES];
	if (t_info == nil)
		return false;
	if ([NSFileTypeDirectory isEqualTo: [t_info objectForKey: NSFileType]] && ![[NSWorkspace sharedWorkspace] isFilePackageAtPath: p_path])
		return true;
	if (p_extension != nil && [[t_path lastPathComponent] rangeOfString: @"."].location != NSNotFound &&
		[[[t_path componentsSeparatedByString: @"."] lastObject] caseInsensitiveCompare: p_extension] == NSOrderedSame)
		return true;
	if (p_code == nil)
		return false;
	NSDictionary *t_bundle = [[NSBundle bundleWithPath: p_path] infoDictionary];
	std::vector<std::string> t_codes = { CodeOf([t_info objectForKey: NSFileHFSTypeCode]), CodeOf([t_info objectForKey: NSFileHFSCreatorCode]) };
	for(NSString *t_key in @[@"CFBundleSignature", @"CFBundlePackageType"])
		t_codes.push_back([t_bundle objectForKey: t_key] == nil ? "????" : [[t_bundle objectForKey: t_key] UTF8String]);
	for(const std::string& t_code : t_codes)
		if (strcasecmp(t_code.c_str(), [p_code UTF8String]) == 0)
			return true;
	return false;
}

} // namespace

TEST_F(mac_dialog, enables_the_files_that_it_always_did)
{
	Class t_class = NSClassFromString(@"OXTFileDialogAccessoryView");
	ASSERT_NE(nil, t_class);

	Write("a.txt", "x");
	Write("B.TXT", "x");
	Write("c.dat", "x");
	Write("plain", "x");
	Write("typed", "x", 'TEXT', 'ttxt');
	Write("typed.dat", "x", 'TEXT', 'ttxt');
	Write("two.txt.dat", "x");
	Write("caf\xC3\xA9.txt", "x");
	mkdir((m_folder + "/folder").c_str(), 0755);
	mkdir((m_folder + "/folder.txt").c_str(), 0755);
	mkdir((m_folder + "/thing.app").c_str(), 0755);
	mkdir((m_folder + "/thing.app/Contents").c_str(), 0755);
	Write("thing.app/Contents/Info.plist", "<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\"><dict><key>CFBundlePackageType</key><string>APPL</string>"
			"<key>CFBundleSignature</key><string>ABCD</string></dict></plist>");
	mkdir((m_folder + "/pages.rtfd").c_str(), 0755);

	// A link and an alias to each of them, and those to these
	std::vector<std::string> t_names = { "a.txt", "B.TXT", "c.dat", "plain", "typed", "typed.dat", "two.txt.dat", "caf\xC3\xA9.txt", "folder", "folder.txt", "thing.app", "pages.rtfd" };
	size_t t_count = t_names.size();
	for(size_t i = 0; i < t_count * 3; i++)
	{
		std::string t_target = t_names[i];
		symlink(t_target.c_str(), (m_folder + "/link to " + t_target).c_str());
		t_names.push_back("link to " + t_target);
		EXPECT_TRUE(OXTMacCreateAlias((m_folder + "/" + t_target).c_str(), (m_folder + "/alias to " + t_target).c_str())) << t_target;
		t_names.push_back("alias to " + t_target);
	}
	symlink("nothing.txt", (m_folder + "/broken link.txt").c_str());
	t_names.push_back("broken link.txt");
	Write("gone.txt", "x");
	EXPECT_TRUE(OXTMacCreateAlias((m_folder + "/gone.txt").c_str(), (m_folder + "/broken alias.txt").c_str()));
	EXPECT_TRUE(OXTMacCreateAlias((m_folder + "/gone.txt").c_str(), (m_folder + "/broken alias").c_str()));
	unlink((m_folder + "/gone.txt").c_str());
	t_names.push_back("broken alias.txt");
	t_names.push_back("broken alias");
	t_names.push_back("nothing.txt");
	t_names.push_back("");

	struct { const char *description; NSString *extension, *code; } t_filters[] = {
		{ "Text|txt", @"txt", nil }, { "Text|TXT|", @"txt", nil }, { "Data|dat|TEXT", @"dat", @"TEXT" }, { "Typed||TEXT", nil, @"TEXT" }, { "Creator||ttxt", nil, @"ttxt" },
		{ "Apps||APPL", nil, @"APPL" }, { "Signed||abcd", nil, @"ABCD" }, { "Apps|app", @"app", nil }, { "Unknown||????", nil, @"????" }, { "Other|zip|ZIP ", @"zip", @"ZIP " },
	};
	for(const auto& t_filter : t_filters)
	{
		NSSavePanel *t_panel = [NSOpenPanel openPanel];
		id t_view = [[t_class alloc] initWithPanel: t_panel];
		OXTAutoStringRef t_description;
		ASSERT_TRUE(OXTStringCreateWithCString(t_filter.description, &t_description));
		OXTStringRef t_type = *t_description;
		[t_view setTypes: &t_type length: 1];
		for(const std::string& t_name : t_names)
		{
			NSString *t_path = @((m_folder + "/" + t_name).c_str());
			EXPECT_EQ(OldEnables(t_path, t_filter.extension, t_filter.code), (bool)[t_view panel: t_panel shouldEnableURL: [NSURL fileURLWithPath: t_path]]) << t_filter.description << ": " << t_name;
		}
		[t_view release];
	}

	// With these there is no file that the user can't choose
	for(const char *t_all : { "All|*", "All|", "All||", "All" })
	{
		id t_view = [[t_class alloc] initWithPanel: [NSOpenPanel openPanel]];
		OXTAutoStringRef t_description;
		ASSERT_TRUE(OXTStringCreateWithCString(t_all, &t_description));
		OXTStringRef t_type = *t_description;
		[t_view setTypes: &t_type length: 1];
		for(const std::string& t_name : t_names)
			EXPECT_TRUE([t_view panel: nil shouldEnableURL: [NSURL fileURLWithPath: @((m_folder + "/" + t_name).c_str())]]) << t_all << ": " << t_name;
		[t_view release];
	}
}

// Below the files is a menu with the types. (The releases looked at the four letters of the one
// that the user had chosen only when the first one had some, too)
TEST_F(mac_dialog, every_type_has_its_own_letters)
{
	Write("a.txt", "x");
	Write("b.dat", "x");
	Write("typed", "x", 'TEXT', 'ttxt');
	Write("drawn", "x", 'PICT', 'ttxt');

	id t_view = [[[NSClassFromString(@"OXTFileDialogAccessoryView") alloc] initWithPanel: [NSOpenPanel openPanel]] autorelease];
	OXTStringRef t_types[] = { OXTSTR("Texts|txt"), OXTSTR("Typed||TEXT"), OXTSTR("Data|dat"), OXTSTR("Drawn|dat|PICT") };
	[t_view setTypes: t_types length: 4];
	NSPopUpButton *t_menu = nil;
	for(NSView *t_part in [t_view subviews])
		if ([t_part isKindOfClass: [NSPopUpButton class]])
			t_menu = (NSPopUpButton *)t_part;
	ASSERT_NE(nil, t_menu);

	const char *t_enabled[] = { "a.txt ", "typed ", "b.dat ", "b.dat drawn " };
	for(int t_type : { 0, 1, 2, 3, 1, 0 })
	{
		[t_menu selectItemAtIndex: t_type];
		[t_view typeChanged: t_menu];
		std::string t_files;
		for(const char *t_name : { "a.txt", "b.dat", "typed", "drawn" })
			if ([t_view panel: nil shouldEnableURL: [NSURL fileURLWithPath: @((m_folder + "/" + t_name).c_str())]])
				t_files += std::string(t_name) + " ";
		EXPECT_EQ(t_enabled[t_type], t_files) << [[t_menu titleOfSelectedItem] UTF8String];
	}
}

#endif
