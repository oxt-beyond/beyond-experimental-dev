/* Copyright (C) 2026 OXT-Beyond contributors.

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

// The paths of Windows (dskw32path.h): what each function gives, with no file
// or folder needed

#include "gtest/gtest.h"

#include <string>

#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"

#include "dskw32path.h"

typedef bool (*PathFunction)(OXTStringRef, OXTStringRef&);

static std::string Text(OXTStringRef p_string)
{
	OXTAutoStringRefAsUTF8String t_text;
	OXTMust(t_text.Lock(p_string));
	return *t_text;
}

static OXTStringRef Path(const std::string& p_path)
{
	OXTStringRef t_path = nil;
	OXTMust(OXTStringCreateWithBytes((const byte_t *)p_path.data(), (uindex_t)p_path.size(),
			kOXTStringEncodingUTF8, false, t_path));
	return t_path;
}

static std::string Call(PathFunction p_function, const std::string& p_path)
{
	OXTAutoStringRef t_path, t_result;
	t_path.Give(Path(p_path));
	if (!p_function(*t_path, &t_result))
		return "(false)";
	return Text(*t_result);
}

class windows_paths: public ::testing::Test
{
protected:
	static void SetUpTestCase(void) { OXTInitialize(); }
	static void TearDownTestCase(void) { OXTFinalize(); }
};

TEST_F(windows_paths, to_native)
// Each / is a \ and the other way round
{
	EXPECT_EQ("", Call(OXTWindowsPathToNative, ""));
	EXPECT_EQ("C:\\a\\b.txt", Call(OXTWindowsPathToNative, "C:/a/b.txt"));
	EXPECT_EQ("a/b", Call(OXTWindowsPathToNative, "a\\b"));
	EXPECT_EQ("\\\\server\\share\\a", Call(OXTWindowsPathToNative, "//server/share/a"));
	EXPECT_EQ("C:\\caf\xC3\xA9\\\xE6\x97\xA5", Call(OXTWindowsPathToNative, "C:/caf\xC3\xA9/\xE6\x97\xA5"));
}

TEST_F(windows_paths, to_native_of_a_long_path)
// From MAX_PATH - 1 characters it has the long form
{
	std::string t_258 = "C:/" + std::string(255, 'a');
	std::string t_259 = "C:/" + std::string(256, 'a');
	EXPECT_EQ("C:\\" + std::string(255, 'a'), Call(OXTWindowsPathToNative, t_258));
	EXPECT_EQ("\\\\?\\C:\\" + std::string(256, 'a'), Call(OXTWindowsPathToNative, t_259));
	EXPECT_EQ("\\\\?\\UNC\\server\\share\\" + std::string(256, 'a'),
			Call(OXTWindowsPathToNative, "//server/share/" + std::string(256, 'a')));
	// One that has it already, and one of a device, stay as they are
	EXPECT_EQ("\\\\?\\C:\\" + std::string(256, 'a'),
			Call(OXTWindowsPathToNative, "//?/C:/" + std::string(256, 'a')));
	EXPECT_EQ("\\\\.\\" + std::string(256, 'a'),
			Call(OXTWindowsPathToNative, "//./" + std::string(256, 'a')));
}

TEST_F(windows_paths, from_native)
{
	EXPECT_EQ("", Call(OXTWindowsPathFromNative, ""));
	EXPECT_EQ("C:/a/b.txt", Call(OXTWindowsPathFromNative, "C:\\a\\b.txt"));
	EXPECT_EQ("a\\b", Call(OXTWindowsPathFromNative, "a/b"));
	EXPECT_EQ("//server/share/a", Call(OXTWindowsPathFromNative, "\\\\server\\share\\a"));
	// The long form goes, whatever the length
	EXPECT_EQ("C:/a", Call(OXTWindowsPathFromNative, "\\\\?\\C:\\a"));
	EXPECT_EQ("//server/share/a", Call(OXTWindowsPathFromNative, "\\\\?\\UNC\\server\\share\\a"));
	EXPECT_EQ("//server/share/a", Call(OXTWindowsPathFromNative, "\\\\?\\unc\\server\\share\\a"));
	EXPECT_EQ("//./COM1", Call(OXTWindowsPathFromNative, "\\\\.\\COM1"));
}

TEST_F(windows_paths, long_form_from_a_length)
{
	OXTAutoStringRef t_path, t_same, t_long, t_back;
	t_path.Give(Path("C:\\12345"));
	OXTWindowsPathToLongForm(*t_path, &t_same, 9);
	EXPECT_EQ("C:\\12345", Text(*t_same));
	OXTWindowsPathToLongForm(*t_path, &t_long, 8);
	EXPECT_EQ("\\\\?\\C:\\12345", Text(*t_long));
	OXTWindowsPathFromLongForm(*t_long, &t_back);
	EXPECT_EQ("C:\\12345", Text(*t_back));
}

TEST_F(windows_paths, to_device)
{
	EXPECT_EQ("\\\\.\\COM1", Call(OXTWindowsPathToDevice, "COM1:"));
	EXPECT_EQ("\\\\.\\com12", Call(OXTWindowsPathToDevice, "com12:"));
	EXPECT_EQ("COM1", Call(OXTWindowsPathToDevice, "COM1"));
	EXPECT_EQ("LPT1:", Call(OXTWindowsPathToDevice, "LPT1:"));
	EXPECT_EQ("C:\\COM1:", Call(OXTWindowsPathToDevice, "C:\\COM1:"));
}

TEST_F(windows_paths, is_serial_port)
{
	struct { const char *path; bool is_port; } t_paths[] =
	{
		{"COM1:", true}, {"com12:", true}, {"LPT2:", true},
		{"CON:", true}, {"nul:", true}, {"PRN:", true}, {"AUX:", true},
		{"COM:", false}, {"COM1", false}, {"COMx:", false}, {"COM1x:", false},
		{"NUL1:", false}, {"NUL", false}, {"C:", false}, {"abcd:", false}, {"", false},
	};
	for (size_t i = 0; i < sizeof(t_paths) / sizeof(t_paths[0]); i++)
	{
		OXTAutoStringRef t_path;
		t_path.Give(Path(t_paths[i].path));
		EXPECT_EQ(t_paths[i].is_port, OXTWindowsPathIsSerialPort(*t_path)) << t_paths[i].path;
	}
}

TEST_F(windows_paths, resolve)
{
	OXTAutoStringRef t_folder_string;
	ASSERT_TRUE(OXTS_getcurdir_native(&t_folder_string));
	std::string t_folder = Text(*t_folder_string);

	// A whole path, and a port, stay as they are
	EXPECT_EQ("C:\\a\\b", Call(OXTWindowsPathResolve, "C:\\a\\b"));
	EXPECT_EQ("C:/a/b", Call(OXTWindowsPathResolve, "C:/a/b"));
	EXPECT_EQ("C:a", Call(OXTWindowsPathResolve, "C:a"));
	EXPECT_EQ("\\\\server\\share", Call(OXTWindowsPathResolve, "\\\\server\\share"));
	EXPECT_EQ("//server/share", Call(OXTWindowsPathResolve, "//server/share"));
	EXPECT_EQ("COM1:", Call(OXTWindowsPathResolve, "COM1:"));

	// Any other is in the current folder, or on its drive
	EXPECT_EQ(t_folder, Call(OXTWindowsPathResolve, ""));
	EXPECT_EQ(t_folder + "\\a\\b", Call(OXTWindowsPathResolve, "a\\b"));
	EXPECT_EQ(t_folder + "\\..\\a", Call(OXTWindowsPathResolve, "..\\a"));
	EXPECT_EQ(t_folder.substr(0, 1) + ":\\a", Call(OXTWindowsPathResolve, "\\a"));
	EXPECT_EQ(t_folder.substr(0, 1) + ":/a", Call(OXTWindowsPathResolve, "/a"));
}

#endif
