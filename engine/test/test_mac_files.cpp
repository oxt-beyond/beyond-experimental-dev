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

// OXT-Beyond: macOS' own calls for files and folders (dskmacfiles.h) give what
// those of Carbon gave, which the engine called before. Each test asks both.
//
// Nothing of the engine is used here, so this can be built by itself:
//   clang++ -std=c++17 -w -D_MACOSX -iquote engine/src
//     -Ilibcpptest/googletest/googletest/include
//     -Ilibcpptest/googletest/googletest engine/test/test_mac_files.cpp
//     engine/src/dskmacfiles.cpp
//     libcpptest/googletest/googletest/src/gtest-all.cc
//     libcpptest/googletest/googletest/src/gtest_main.cc -framework Carbon

#include "gtest/gtest.h"

#ifdef _MACOSX

#include <Carbon/Carbon.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/xattr.h>
#include <unistd.h>

#include "dskmacfiles.h"

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace
{

////////////////////////////////////////////////////////////////////////////////
// What Carbon gives, as dskmac.cpp asked it

std::string FromUTF16(const UniChar *p_chars, size_t p_length)
{
	CFStringRef t_string = CFStringCreateWithCharacters(NULL, p_chars, p_length);
	char t_buffer[4096];
	t_buffer[0] = '\0';
	CFStringGetCString(t_string, t_buffer, sizeof(t_buffer), kCFStringEncodingUTF8);
	CFRelease(t_string);
	return t_buffer;
}

std::string PathOfRef(const FSRef& p_ref)
{
	UInt8 t_path[PATH_MAX];
	return FSRefMakePath(&p_ref, t_path, sizeof(t_path)) == noErr ? (const char *)t_path : "";
}

double Seconds(const UTCDateTime& p_time)
{
	CFAbsoluteTime t_time;
	UCConvertUTCDateTimeToCFAbsoluteTime(&p_time, &t_time);
	return t_time + kCFAbsoluteTimeIntervalSince1970;
}

// (the engine has whole seconds)
std::string Describe(const std::string& p_name, bool p_is_folder, uint64_t p_data, uint64_t p_resource,
	double p_created, double p_modified, double p_accessed, double p_backed_up,
	uint32_t p_user, uint32_t p_group, uint32_t p_mode, const std::string& p_creator_and_type)
{
	char t_text[4096];
	snprintf(t_text, sizeof(t_text), "%s: %s, %llu and %llu bytes, created %lld, modified %lld, accessed %lld, backed up %lld, user %u, group %u, mode %o, type",
		p_name.c_str(), p_is_folder ? "folder" : "file", p_data, p_resource,
		(long long)p_created, (long long)p_modified, (long long)p_accessed, (long long)p_backed_up,
		p_user, p_group, p_mode & 07777);
	std::string t_result = t_text;
	for(unsigned char c : p_creator_and_type)
	{
		snprintf(t_text, sizeof(t_text), " %02x", c);
		t_result += t_text;
	}
	return t_result;
}

typedef std::vector<std::string> List;

bool CarbonList(const std::string& p_folder, List& r_list)
{
	FSRef t_folder;
	Boolean t_is_folder;
	if (FSPathMakeRef((const UInt8 *)p_folder.c_str(), &t_folder, &t_is_folder) != noErr || !t_is_folder)
		return false;

	FSIterator t_iterator;
	if (FSOpenIterator(&t_folder, kFSIterateFlat, &t_iterator) != noErr)
		return false;

	OSErr t_error;
	do
	{
		ItemCount t_count = 0;
		FSCatalogInfo t_infos[16];
		HFSUniStr255 t_names[16];
		t_error = FSGetCatalogInfoBulk(t_iterator, 16, &t_count, NULL,
			kFSCatInfoAllDates | kFSCatInfoPermissions | kFSCatInfoFinderInfo |
			kFSCatInfoDataSizes | kFSCatInfoRsrcSizes | kFSCatInfoNodeFlags,
			t_infos, NULL, NULL, t_names);
		if (t_error != noErr && t_error != errFSNoMoreItems)
		{
			FSCloseIterator(t_iterator);
			return false;
		}
		for(ItemCount i = 0; i < t_count; i++)
		{
			for(int j = 0; j < t_names[i].length; j++)
				if (t_names[i].unicode[j] == '/')
					t_names[i].unicode[j] = ':';

			bool t_entry_is_folder = (t_infos[i].nodeFlags & kFSNodeIsDirectoryMask) != 0;
			const FSPermissionInfo *t_permissions = (const FSPermissionInfo *)&t_infos[i].permissions;

			std::string t_creator_and_type;
			if (!t_entry_is_folder)
			{
				const FileInfo *t_info = (const FileInfo *)t_infos[i].finderInfo;
				uint32_t t_codes[2] = { htonl(t_info->fileCreator), htonl(t_info->fileType) };
				t_creator_and_type = std::string((const char *)t_codes, 8);
			}

			const UTCDateTime& t_backup = t_infos[i].backupDate;
			bool t_no_backup = t_backup.highSeconds == 0 && t_backup.lowSeconds == 0 && t_backup.fraction == 0;

			r_list.push_back(Describe(FromUTF16(t_names[i].unicode, t_names[i].length), t_entry_is_folder,
				t_infos[i].dataLogicalSize, t_infos[i].rsrcLogicalSize,
				Seconds(t_infos[i].createDate), Seconds(t_infos[i].contentModDate), Seconds(t_infos[i].accessDate),
				t_no_backup ? 0.0 : Seconds(t_backup),
				t_permissions->userID, t_permissions->groupID, t_permissions->mode, t_creator_and_type));
		}
	}
	while(t_error != errFSNoMoreItems);

	FSCloseIterator(t_iterator);
	return true;
}

void AddEntry(void *p_context, const OXTMacFolderEntry& p_entry)
{
	((List *)p_context)->push_back(Describe(p_entry.name, p_entry.is_folder,
		p_entry.data_size, p_entry.resource_size,
		p_entry.creation_time, p_entry.modification_time, p_entry.access_time, p_entry.backup_time,
		p_entry.user_id, p_entry.group_id, p_entry.mode,
		p_entry.is_folder ? std::string() : std::string(p_entry.creator, 4) + std::string(p_entry.type, 4)));
}

// Whether both lists are the same, and if not what differs first. Something
// else may be using the folder, so it is given three goes.
std::string CompareLists(const std::string& p_folder, size_t *r_count = NULL)
{
	std::string t_difference;
	for(int t_try = 0; t_try < 3; t_try++)
	{
		List t_old, t_new;
		bool t_old_worked = CarbonList(p_folder, t_old);
		bool t_new_worked = OXTMacListFolder(p_folder.c_str(), AddEntry, &t_new);
		if (r_count != NULL)
			*r_count = t_new.size();

		if (t_old_worked != t_new_worked)
			t_difference = t_old_worked ? "only Carbon lists it" : "Carbon does not list it";
		else if (t_old == t_new)
			return "";
		else
		{
			t_difference = "Carbon has " + std::to_string(t_old.size()) + ", this " + std::to_string(t_new.size());
			if (t_old.size() == t_new.size() && std::is_permutation(t_old.begin(), t_old.end(), t_new.begin()))
				t_difference += " in another order";
			int t_shown = 0;
			for(size_t i = 0; i < std::max(t_old.size(), t_new.size()) && t_shown < 5; i++)
			{
				std::string t_old_entry = i < t_old.size() ? t_old[i] : "(no more)";
				std::string t_new_entry = i < t_new.size() ? t_new[i] : "(no more)";
				if (t_old_entry == t_new_entry)
					continue;
				t_difference += "\n  Carbon: " + t_old_entry + "\n  this:   " + t_new_entry;
				t_shown++;
			}
		}
	}
	return p_folder + ": " + t_difference;
}

////////////////////////////////////////////////////////////////////////////////

bool Shell(const std::string& p_command)
{
	return system((p_command + " >/dev/null 2>&1").c_str()) == 0;
}

void Write(const std::string& p_path, const std::string& p_text)
{
	FILE *t_file = fopen(p_path.c_str(), "wb");
	ASSERT_TRUE(t_file != NULL) << p_path;
	fwrite(p_text.data(), 1, p_text.size(), t_file);
	fclose(t_file);
}

std::string Read(const std::string& p_path)
{
	std::string t_text;
	FILE *t_file = fopen(p_path.c_str(), "rb");
	if (t_file == NULL)
		return "(no file)";
	int c;
	while((c = fgetc(t_file)) != EOF)
		t_text += (char)c;
	fclose(t_file);
	return t_text;
}

// A folder of the test's own; on a disk image when it is to be on HFS+ or FAT
class MacFiles: public ::testing::Test
{
protected:
	std::string m_folder;
	std::vector<std::string> m_volumes;

	virtual void SetUp()
	{
		char t_template[] = "/private/tmp/oxt-mac-files.XXXXXX";
		ASSERT_TRUE(mkdtemp(t_template) != NULL);
		m_folder = t_template;
	}

	virtual void TearDown()
	{
		for(const std::string& t_volume : m_volumes)
			Detach(t_volume);
		Shell("chmod -R u+rwx '" + m_folder + "'; rm -rf '" + m_folder + "'");
	}

	// Returns the path of the volume, or nothing when it can't be made
	std::string MakeVolume(const char *p_type, const char *p_name)
	{
		std::string t_image = m_folder + "/" + p_name + ".dmg";
		std::string t_volume = m_folder + "/" + p_name;
		// (hdiutil can find the disk busy, for a moment)
		for(int t_try = 0; t_try < 5; t_try++)
		{
			if (Shell("hdiutil create -ov -size 20m -fs '" + std::string(p_type) + "' -volname '" + p_name + "' '" + t_image + "'") &&
				Shell("hdiutil attach -nobrowse -mountpoint '" + t_volume + "' '" + t_image + "'"))
			{
				m_volumes.push_back(t_volume);
				return t_volume;
			}
			sleep(2);
		}
		return "";
	}

	// Takes the volume away. (One that has just come can be busy for a while, as the system
	// looks at what is on it: half a minute is enough on a computer that has much to do. And
	// one that has gone is gone, whatever hdiutil says.)
	bool Detach(const std::string& p_volume)
	{
		struct stat t_info;
		for(int t_try = 0; t_try < 15; t_try++)
		{
			if (Shell("hdiutil detach -force '" + p_volume + "'") || stat(p_volume.c_str(), &t_info) != 0)
				return true;
			sleep(2);
		}
		return false;
	}

	// Files and folders of each kind. (Not one from after 2038: Carbon has a
	// date before 1970 for it.)
	void Fill(const std::string& p_folder)
	{
		std::string f = p_folder + "/";
		Write(f + "plain", "some text");
		Write(f + "empty", "");
		Write(f + ".hidden", "x");
		Write(f + "a:b", "a colon, which the Finder has as a slash");
		Write(f + "caf\xC3\xA9", "one character");
		Write(f + "cafe\xCC\x81s", "two characters");
		Write(f + "\xF0\x9F\x98\x80", "a pair in UTF-16");
		Write(f + "\xE6\x97\xA5\xE6\x9C\xAC", "three bytes each");
		Write(f + std::string(255, 'n'), "a long name");
		mkdir((f + "folder").c_str(), 0755);
		Write(f + "folder/inside", "x");
		mkdir((f + "app.app").c_str(), 0700);
		symlink("plain", (f + "link").c_str());
		symlink("folder", (f + "folderlink").c_str());
		symlink("nothing", (f + "badlink").c_str());
		link((f + "plain").c_str(), (f + "hardlink").c_str());
		mkfifo((f + "fifo").c_str(), 0600);

		Write(f + "fork", "data");
		Write(f + "fork/..namedfork/rsrc", "resources");
		Write(f + "typed", "x");
		uint8_t t_info[32] = { 'T', 'E', 'X', 'T', 't', 't', 'x', 't', 0x40, 0x00 };
		setxattr((f + "typed").c_str(), XATTR_FINDERINFO_NAME, t_info, 32, 0, 0);
		uint8_t t_folder_info[32] = { 1, 2, 3, 4, 5, 6, 7, 8, 0x40, 0x00 };
		setxattr((f + "app.app").c_str(), XATTR_FINDERINFO_NAME, t_folder_info, 32, 0, 0);

		for(int i = 0; i < 8; i++)
		{
			std::string t_path = f + "mode" + std::to_string(i);
			Write(t_path, "x");
			chmod(t_path.c_str(), i * 0111);
		}
		Write(f + "locked", "x");
		chflags((f + "locked").c_str(), UF_IMMUTABLE);

		// Dates: before 1970, before 1904, after 2038, and the very last moment
		// of a second
		SetDates(f + "old", -86400 * 365 * 10, 0);
		SetDates(f + "sixties", -100, 500000000);
		SetDates(f + "far", 2100000000LL, 0);
		SetDates(f + "last", 1700000000, 999999999);
	}

	void SetDates(const std::string& p_path, int64_t p_seconds, long p_nanoseconds)
	{
		Write(p_path, "x");
		struct timespec t_times[2] = { { (time_t)p_seconds, p_nanoseconds }, { (time_t)p_seconds, p_nanoseconds } };
		utimensat(AT_FDCWD, p_path.c_str(), t_times, 0);
	}

	void Unlock(const std::string& p_folder)
	{
		chflags((p_folder + "/locked").c_str(), 0);
	}
};

////////////////////////////////////////////////////////////////////////////////

TEST_F(MacFiles, ListIsLikeCarbons)
{
	Fill(m_folder);
	size_t t_count = 0;
	EXPECT_EQ("", CompareLists(m_folder, &t_count));
	EXPECT_EQ(31u, t_count);
	Unlock(m_folder);
}

TEST_F(MacFiles, ListOnHFSIsLikeCarbons)
{
	std::string t_volume = MakeVolume("HFS+", "hfs");
	ASSERT_NE("", t_volume);
	EXPECT_TRUE(OXTMacFolderHasNativeEntries(t_volume.c_str()));
	Fill(t_volume);
	size_t t_count = 0;
	EXPECT_EQ("", CompareLists(t_volume, &t_count));
	EXPECT_LE(31u, t_count);
	Unlock(t_volume);
}

// The folder that a volume is mounted on
TEST_F(MacFiles, ListWithAVolumeInItIsLikeCarbons)
{
	mkdir((m_folder + "/folder").c_str(), 0755);
	ASSERT_NE("", MakeVolume("HFS+", "one"));
	ASSERT_NE("", MakeVolume("MS-DOS FAT16", "TWO"));
	size_t t_count = 0;
	EXPECT_EQ("", CompareLists(m_folder, &t_count));
	EXPECT_EQ(5u, t_count);
}

TEST_F(MacFiles, DateAfter2038)
{
	SetDates(m_folder + "/far", 2500000000LL, 0);
	List t_new;
	EXPECT_TRUE(OXTMacListFolder(m_folder.c_str(), AddEntry, &t_new));
	ASSERT_EQ(1u, t_new.size());
	EXPECT_NE(std::string::npos, t_new[0].find("modified 2500000000, ")) << t_new[0];
}

TEST_F(MacFiles, ListOnFATIsLeftToCarbon)
{
	std::string t_volume = MakeVolume("MS-DOS FAT16", "FAT");
	ASSERT_NE("", t_volume);
	EXPECT_FALSE(OXTMacFolderHasNativeEntries(t_volume.c_str()));
}

// More than fit in the space for one call
TEST_F(MacFiles, LongListIsLikeCarbons)
{
	std::string t_name(200, 'x');
	for(int i = 0; i < 1000; i++)
		Write(m_folder + "/" + t_name + std::to_string(i), "");
	size_t t_count = 0;
	EXPECT_EQ("", CompareLists(m_folder, &t_count));
	EXPECT_EQ(1000u, t_count);
}

TEST_F(MacFiles, ListOfFoldersThatCannotBeReadIsLikeCarbons)
{
	size_t t_count = 0;
	EXPECT_EQ("", CompareLists(m_folder, &t_count));
	EXPECT_EQ(0u, t_count);
	EXPECT_EQ("", CompareLists(m_folder + "/nothing"));

	Write(m_folder + "/file", "x");
	EXPECT_EQ("", CompareLists(m_folder + "/file"));

	for(int t_mode = 0; t_mode < 8; t_mode++)
	{
		std::string t_folder = m_folder + "/mode" + std::to_string(t_mode);
		mkdir(t_folder.c_str(), 0700);
		Write(t_folder + "/file", "some text");
		mkdir((t_folder + "/folder").c_str(), 0700);
		chmod(t_folder.c_str(), t_mode * 0100);
		EXPECT_EQ("", CompareLists(t_folder));
	}
}

// (these are read-only in macOS, or change seldom)
TEST_F(MacFiles, ListsOfTheSystemsFoldersAreLikeCarbons)
{
	const char *t_folders[] = { "/", "/usr", "/usr/bin", "/usr/lib", "/bin", "/System", "/System/Library",
		"/System/Library/CoreServices", "/System/Library/Fonts", "/System/Library/Extensions",
		"/System/Applications", "/System/Volumes", "/Volumes", "/Applications", "/Library", "/Users" };
	for(const char *t_folder : t_folders)
		EXPECT_EQ("", CompareLists(t_folder));
}

// Carbon can't list this one
TEST_F(MacFiles, ListOfDevices)
{
	List t_old, t_new;
	EXPECT_FALSE(CarbonList("/dev", t_old));
	EXPECT_TRUE(OXTMacListFolder("/dev", AddEntry, &t_new));
	size_t t_null = 0;
	for(const std::string& t_entry : t_new)
		if (t_entry.compare(0, 6, "null: ") == 0)
			t_null++;
	EXPECT_EQ(1u, t_null);
}

////////////////////////////////////////////////////////////////////////////////

void AddVolume(void *p_context, CFStringRef p_name)
{
	char t_name[1024];
	t_name[0] = '\0';
	CFStringGetCString(p_name, t_name, sizeof(t_name), kCFStringEncodingUTF8);
	((List *)p_context)->push_back(t_name);
}

List CarbonVolumes()
{
	List t_volumes;
	OSErr t_error = noErr;
	for(ItemCount i = 1; t_error != nsvErr; i++)
	{
		HFSUniStr255 t_name;
		t_error = FSGetVolumeInfo(kFSInvalidVolumeRefNum, i, NULL, kFSVolInfoNone, NULL, &t_name, NULL);
		if (t_error == noErr)
			t_volumes.push_back(FromUTF16(t_name.unicode, t_name.length));
	}
	return t_volumes;
}

TEST_F(MacFiles, VolumesAreLikeCarbons)
{
	List t_new;
	EXPECT_TRUE(OXTMacListVolumes(AddVolume, &t_new));
	EXPECT_EQ(CarbonVolumes(), t_new);
	EXPECT_LE(1u, t_new.size());

	std::string t_volume = MakeVolume("HFS+", "caf\xC3\xA9 one");
	ASSERT_NE("", t_volume);
	t_new.clear();
	EXPECT_TRUE(OXTMacListVolumes(AddVolume, &t_new));
	EXPECT_EQ(CarbonVolumes(), t_new);
}

double CarbonFreeSpace()
{
	char t_folder[PATH_MAX];
	FSRef t_ref;
	FSCatalogInfo t_catalog;
	FSVolumeInfo t_volume;
	if (getcwd(t_folder, sizeof(t_folder)) == NULL ||
		FSPathMakeRef((const UInt8 *)t_folder, &t_ref, NULL) != noErr ||
		FSGetCatalogInfo(&t_ref, kFSCatInfoVolume, &t_catalog, NULL, NULL, NULL) != noErr ||
		FSGetVolumeInfo(t_catalog.volume, 0, NULL, kFSVolInfoSizes, &t_volume, NULL, NULL) != noErr)
		return -1;
	return (double)t_volume.freeBytes;
}

TEST_F(MacFiles, FreeSpaceIsLikeCarbons)
{
	char t_old_folder[PATH_MAX];
	ASSERT_TRUE(getcwd(t_old_folder, sizeof(t_old_folder)) != NULL);

	for(const char *t_type : { "HFS+", "APFS", "MS-DOS FAT16" })
	{
		std::string t_volume = MakeVolume(t_type, t_type[0] == 'H' ? "one" : t_type[0] == 'A' ? "two" : "THREE");
		ASSERT_NE("", t_volume) << t_type;
		Write(t_volume + "/file", std::string(1000000, 'x'));
		sync();
		ASSERT_EQ(0, chdir(t_volume.c_str()));
		double t_old = -1, t_new = -2;
		for(int t_try = 0; t_try < 5 && t_old != t_new; t_try++)
		{
			t_old = CarbonFreeSpace();
			t_new = OXTMacGetFreeSpace();
		}
		// (Carbon can have 0 for a FAT volume that is new since the program
		// started)
		if (t_type[0] != 'M' || t_old != 0)
			EXPECT_EQ(t_old, t_new) << t_type;
		EXPECT_LT(15000000, t_new) << t_type;
		ASSERT_EQ(0, chdir(t_old_folder));
	}
}

////////////////////////////////////////////////////////////////////////////////

std::string CarbonFolder(uint32_t p_type, bool p_in_user_domain)
{
	FSRef t_ref;
	if (FSFindFolder(p_in_user_domain ? kUserDomain : kOnAppropriateDisk, p_type,
			p_in_user_domain ? kCreateFolder : kDontCreateFolder, &t_ref) != noErr)
		return "(none)";
	return PathOfRef(t_ref);
}

TEST_F(MacFiles, FoldersAreLikeCarbons)
{
	const uint32_t t_types[] = { 'desk', 'docs', 'down', 'pdoc', 'mdoc', (uint32_t)'\265doc', 'pubb', 'cusr', 'trsh', 'empt',
		'pref', 'logs', 'asup', 'cach', 'dlib', 'font', 'macs', 'root', 'dtop', 'usrs', 'sdat', 'apps', 'sprf',
		'csrv', 'fram', 'pfrm', 'klay', 'kext', 'ssnd', 'sync', 'prof', 'temp', 'flnt', 'site', 'xxxx' };

	int t_known = 0;
	for(uint32_t t_type : t_types)
		for(int t_user = 0; t_user < 2; t_user++)
		{
			std::string t_old = CarbonFolder(t_type, t_user != 0);
			char t_path[PATH_MAX];
			if (!OXTMacFindFolder(t_type, t_user != 0, t_path))
				continue;
			t_known++;
			EXPECT_EQ(t_old, t_path) << (char)(t_type >> 24) << (char)(t_type >> 16) << (char)(t_type >> 8) << (char)t_type;
		}
	EXPECT_LE(30, t_known);

	// Those that a script asks for by name
	char t_path[PATH_MAX];
	EXPECT_TRUE(OXTMacFindFolder('cusr', true, t_path));
	EXPECT_TRUE(OXTMacFindFolder('pref', true, t_path));
	EXPECT_TRUE(OXTMacFindFolder('temp', true, t_path));
	EXPECT_TRUE(OXTMacFindFolder('macs', false, t_path));
	EXPECT_TRUE(OXTMacFindFolder('font', false, t_path));
}

// $HOME makes no difference, as it made none
TEST_F(MacFiles, FoldersWithAnotherHomeAreLikeCarbons)
{
	std::string t_home = getenv("HOME") != NULL ? getenv("HOME") : "";
	setenv("HOME", m_folder.c_str(), 1);
	char t_path[PATH_MAX];
	EXPECT_TRUE(OXTMacFindFolder('cusr', true, t_path));
	EXPECT_EQ(CarbonFolder('cusr', true), t_path);
	EXPECT_TRUE(OXTMacFindFolder('pref', true, t_path));
	EXPECT_EQ(CarbonFolder('pref', true), t_path);
	if (t_home.empty())
		unsetenv("HOME");
	else
		setenv("HOME", t_home.c_str(), 1);
}

TEST_F(MacFiles, FoldersInASandboxAreLeftToCarbon)
{
	setenv("CFFIXED_USER_HOME", m_folder.c_str(), 1);
	char t_path[PATH_MAX];
	EXPECT_FALSE(OXTMacFindFolder('cusr', true, t_path));
	EXPECT_FALSE(OXTMacFindFolder('temp', true, t_path));
	unsetenv("CFFIXED_USER_HOME");
}

////////////////////////////////////////////////////////////////////////////////

bool CarbonGetInfo(const std::string& p_path, FSCatalogInfo& r_info)
{
	FSRef t_ref;
	return FSPathMakeRef((const UInt8 *)p_path.c_str(), &t_ref, NULL) == noErr &&
		FSGetCatalogInfo(&t_ref, kFSCatInfoFinderInfo | kFSCatInfoFinderXInfo | kFSCatInfoPermissions, &r_info, NULL, NULL, NULL) == noErr;
}

std::string CarbonTypeAndFlags(const std::string& p_path)
{
	FSCatalogInfo t_info;
	if (!CarbonGetInfo(p_path, t_info))
		return "(no info)";
	const FileInfo *t_file = (const FileInfo *)t_info.finderInfo;
	char t_text[100];
	snprintf(t_text, sizeof(t_text), "%08x %08x %04x", (unsigned)t_file->fileType, (unsigned)t_file->fileCreator, t_file->finderFlags);
	return t_text;
}

void CarbonSetType(const std::string& p_path, OSType p_type, OSType p_creator)
{
	FSRef t_ref;
	FSCatalogInfo t_info;
	ASSERT_EQ(noErr, FSPathMakeRef((const UInt8 *)p_path.c_str(), &t_ref, NULL));
	ASSERT_EQ(noErr, FSGetCatalogInfo(&t_ref, kFSCatInfoFinderInfo, &t_info, NULL, NULL, NULL));
	((FileInfo *)t_info.finderInfo)->fileType = p_type;
	((FileInfo *)t_info.finderInfo)->fileCreator = p_creator;
	ASSERT_EQ(noErr, FSSetCatalogInfo(&t_ref, kFSCatInfoFinderInfo, &t_info));
}

TEST_F(MacFiles, FinderInfoIsLikeCarbons)
{
	std::vector<std::string> t_folders = { m_folder, MakeVolume("HFS+", "hfs"), MakeVolume("MS-DOS FAT16", "FAT") };
	for(const std::string& t_folder : t_folders)
	{
		ASSERT_NE("", t_folder);
		uint8_t t_info[32];

		std::string t_file = t_folder + "/file";
		Write(t_file, "x");
		EXPECT_TRUE(OXTMacGetFinderInfo(t_file.c_str(), t_info)) << t_folder;
		EXPECT_EQ(std::string(32, '\0'), std::string((const char *)t_info, 32)) << t_folder;
		EXPECT_EQ("00000000 00000000 0000", CarbonTypeAndFlags(t_file)) << t_folder;

		CarbonSetType(t_file, 'TEXT', 'ttxt');
		EXPECT_TRUE(OXTMacGetFinderInfo(t_file.c_str(), t_info)) << t_folder;
		EXPECT_EQ("TEXTttxt", std::string((const char *)t_info, 8)) << t_folder;

		memcpy(t_info, "RSTKMCRD", 8);
		t_info[8] = 0x40;
		EXPECT_TRUE(OXTMacSetFinderInfo(t_file.c_str(), t_info)) << t_folder;
		EXPECT_EQ("5253544b 4d435244 4000", CarbonTypeAndFlags(t_file)) << t_folder;

		// (the flags stay)
		CarbonSetType(t_file, 'abcd', 'efgh');
		EXPECT_TRUE(OXTMacGetFinderInfo(t_file.c_str(), t_info)) << t_folder;
		EXPECT_EQ("abcdefgh\x40", std::string((const char *)t_info, 9)) << t_folder;
		EXPECT_EQ("x", Read(t_file)) << t_folder;

		EXPECT_FALSE(OXTMacGetFinderInfo((t_folder + "/nothing").c_str(), t_info)) << t_folder;
	}
}

////////////////////////////////////////////////////////////////////////////////

// What is in the resource fork, or why it can't be had
std::string CarbonReadFork(const std::string& p_path)
{
	FSRef t_ref;
	HFSUniStr255 t_name;
	FSIORefNum t_fork;
	FSGetResourceForkName(&t_name);
	if (FSPathMakeRef((const UInt8 *)p_path.c_str(), &t_ref, NULL) != noErr ||
		FSOpenFork(&t_ref, t_name.length, t_name.unicode, fsRdPerm, &t_fork) != noErr)
		return "(not opened)";
	char t_buffer[100];
	ByteCount t_read = 0;
	FSReadFork(t_fork, fsFromStart, 0, sizeof(t_buffer), t_buffer, &t_read);
	FSCloseFork(t_fork);
	return std::string(t_buffer, t_read);
}

bool CarbonWriteFork(const std::string& p_path, const std::string& p_text)
{
	FSRef t_ref;
	HFSUniStr255 t_name;
	FSIORefNum t_fork;
	FSGetResourceForkName(&t_name);
	if (FSPathMakeRef((const UInt8 *)p_path.c_str(), &t_ref, NULL) != noErr)
		return false;
	OSErr t_error = FSCreateResourceFork(&t_ref, t_name.length, t_name.unicode, 0);
	if ((t_error != noErr && t_error != errFSForkExists) ||
		FSOpenFork(&t_ref, t_name.length, t_name.unicode, fsWrPerm, &t_fork) != noErr)
		return false;
	ByteCount t_written;
	t_error = FSWriteFork(t_fork, fsFromStart, 0, p_text.size(), p_text.data(), &t_written);
	FSSetForkSize(t_fork, fsFromStart, p_text.size());
	FSCloseFork(t_fork);
	return t_error == noErr;
}

std::string ReadFork(const std::string& p_path)
{
	int t_fork = OXTMacOpenResourceFork(p_path.c_str(), false);
	if (t_fork == -1)
		return "(not opened)";
	char t_buffer[100];
	size_t t_read = 0;
	EXPECT_TRUE(OXTMacReadFully(t_fork, t_buffer, sizeof(t_buffer), t_read));
	close(t_fork);
	return std::string(t_buffer, t_read);
}

bool WriteFork(const std::string& p_path, const std::string& p_text)
{
	int t_fork = OXTMacOpenResourceFork(p_path.c_str(), true);
	if (t_fork == -1)
		return false;
	bool t_success = OXTMacWriteFully(t_fork, p_text.data(), p_text.size()) && ftruncate(t_fork, p_text.size()) == 0;
	close(t_fork);
	return t_success;
}

TEST_F(MacFiles, ResourceForkIsLikeCarbons)
{
	std::vector<std::string> t_folders = { m_folder, MakeVolume("HFS+", "hfs"), MakeVolume("MS-DOS FAT16", "FAT") };
	for(const std::string& t_folder : t_folders)
	{
		ASSERT_NE("", t_folder);
		std::string t_old = t_folder + "/old", t_new = t_folder + "/new";
		Write(t_old, "data");
		Write(t_new, "data");

		// None yet
		EXPECT_EQ(CarbonReadFork(t_new), ReadFork(t_new)) << t_folder;
		EXPECT_FALSE(OXTMacHasResourceFork(t_new.c_str())) << t_folder;

		// Written by each, longer and then shorter, and read by both
		for(const char *t_text : { "a resource fork", "fork", "" })
		{
			EXPECT_TRUE(CarbonWriteFork(t_old, t_text)) << t_folder;
			EXPECT_TRUE(WriteFork(t_new, t_text)) << t_folder;
			EXPECT_EQ(CarbonReadFork(t_old), ReadFork(t_old)) << t_folder << " '" << t_text << "'";
			EXPECT_EQ(CarbonReadFork(t_old), CarbonReadFork(t_new)) << t_folder << " '" << t_text << "'";
			EXPECT_EQ(CarbonReadFork(t_new), ReadFork(t_new)) << t_folder << " '" << t_text << "'";
			EXPECT_EQ(OXTMacHasResourceFork(t_old.c_str()), OXTMacHasResourceFork(t_new.c_str())) << t_folder << " '" << t_text << "'";
		}
		EXPECT_EQ("data", Read(t_new)) << t_folder;

		// Where there can be none
		mkdir((t_folder + "/folder").c_str(), 0755);
		for(const char *t_name : { "/folder", "/nothing" })
		{
			EXPECT_EQ(CarbonReadFork(t_folder + t_name), ReadFork(t_folder + t_name)) << t_folder << t_name;
			EXPECT_EQ(CarbonWriteFork(t_folder + t_name, "x"), WriteFork(t_folder + t_name, "x")) << t_folder << t_name;
		}
	}

	// One that may not be written
	std::string t_file = m_folder + "/locked";
	Write(t_file, "data");
	chmod(t_file.c_str(), 0444);
	EXPECT_EQ(CarbonWriteFork(t_file, "x"), WriteFork(t_file, "x"));
	EXPECT_EQ(CarbonReadFork(t_file), ReadFork(t_file));
}

////////////////////////////////////////////////////////////////////////////////

// An alias as the engine made them with Carbon (but for its icon)
bool CarbonCreateAlias(const std::string& p_target, const std::string& p_folder, const std::string& p_name)
{
	FSRef t_target, t_folder, t_alias_ref;
	AliasHandle t_alias;
	HFSUniStr255 t_fork_name;
	FSSpec t_spec;
	ResFileRefNum t_file;
	UniChar t_name[256];
	for(size_t i = 0; i < p_name.size(); i++)
		t_name[i] = p_name[i];
	FSGetResourceForkName(&t_fork_name);
	if (FSPathMakeRef((const UInt8 *)p_target.c_str(), &t_target, NULL) != noErr ||
		FSPathMakeRef((const UInt8 *)p_folder.c_str(), &t_folder, NULL) != noErr ||
		FSNewAlias(NULL, &t_target, &t_alias) != noErr ||
		FSCreateResourceFile(&t_folder, p_name.size(), t_name, kFSCatInfoNone, NULL, t_fork_name.length, t_fork_name.unicode, &t_alias_ref, &t_spec) != noErr ||
		FSOpenResourceFile(&t_alias_ref, t_fork_name.length, t_fork_name.unicode, 3, &t_file) != noErr)
		return false;
	AddResource((Handle)t_alias, rAliasType, 0, (ConstStr255Param)"");
	CloseResFile(t_file);
	FSCatalogInfo t_info;
	FSGetCatalogInfo(&t_alias_ref, kFSCatInfoFinderInfo, &t_info, NULL, NULL, NULL);
	((FileInfo *)&t_info.finderInfo)->finderFlags |= kIsAlias;
	return FSSetCatalogInfo(&t_alias_ref, kFSCatInfoFinderInfo, &t_info) == noErr;
}

std::string CarbonResolveAlias(const std::string& p_path)
{
	FSRef t_ref;
	Boolean t_is_folder, t_is_alias;
	if (FSPathMakeRef((const UInt8 *)p_path.c_str(), &t_ref, NULL) != noErr ||
		FSResolveAliasFile(&t_ref, TRUE, &t_is_folder, &t_is_alias) != noErr || !t_is_alias)
		return "(none)";
	return PathOfRef(t_ref);
}

std::string ResolveAlias(const std::string& p_path)
{
	char t_path[PATH_MAX];
	return OXTMacResolveAlias(p_path.c_str(), t_path) ? t_path : "(none)";
}

// The same for the open panel, where macOS is not to ask the user anything
// (mac-dialog.mm)
std::string CarbonResolveAliasSilently(const std::string& p_path)
{
	FSRef t_ref;
	Boolean t_is_folder, t_is_alias;
	if (FSPathMakeRef((const UInt8 *)p_path.c_str(), &t_ref, NULL) != noErr ||
		FSIsAliasFile(&t_ref, &t_is_alias, &t_is_folder) != noErr || !t_is_alias ||
		FSResolveAliasFileWithMountFlags(&t_ref, TRUE, &t_is_folder, &t_is_alias, kResolveAliasFileNoUI) != noErr)
		return "(none)";
	return PathOfRef(t_ref);
}

std::string ResolveAliasSilently(const std::string& p_path)
{
	char t_path[PATH_MAX];
	return OXTMacResolveAlias(p_path.c_str(), t_path, true) ? t_path : "(none)";
}

TEST_F(MacFiles, AliasesAreLikeCarbons)
{
	std::vector<std::string> t_volumes = { m_folder, MakeVolume("HFS+", "hfs"), MakeVolume("MS-DOS FAT16", "FAT") };
	for(int t_volume = 0; t_volume < 3; t_volume++)
	{
		ASSERT_NE("", t_volumes[t_volume]);

		// (0: made by Carbon, 1: made by this)
		for(int t_new = 0; t_new < 2; t_new++)
		{
			std::string f = t_volumes[t_volume] + (t_new ? "/new" : "/old");
			mkdir(f.c_str(), 0755);
			mkdir((f + "/folder").c_str(), 0755);
			mkdir((f + "/folder2").c_str(), 0755);
			std::string t_where = f + ": ";

			const char *t_names[] = { "same", "cafe\xCC\x81", "renamed", "moved", "replaced", "deleted", "folder", "folder2", "folder2/inside" };
			std::vector<std::string> t_aliases;
			for(const char *t_name : t_names)
			{
				if (strncmp(t_name, "folder", 6) != 0 || strchr(t_name, '/') != NULL)
					Write(f + "/" + t_name, "x");
				std::string t_alias = "alias " + std::to_string(t_aliases.size());
				if (t_new)
					EXPECT_TRUE(OXTMacCreateAlias((f + "/" + t_name).c_str(), (f + "/" + t_alias).c_str())) << t_where << t_name;
				else
					EXPECT_TRUE(CarbonCreateAlias(f + "/" + t_name, f, t_alias)) << t_where << t_name;
				t_aliases.push_back(f + "/" + t_alias);

				EXPECT_EQ(f + "/" + t_name, ResolveAlias(t_aliases.back())) << t_where << t_name;
				EXPECT_EQ(f + "/" + t_name, CarbonResolveAlias(t_aliases.back())) << t_where << t_name;

				// Neither has a type or a creator: with them it would not have
				// the icon of what it is for
				uint8_t t_info[32];
				ASSERT_TRUE(OXTMacGetFinderInfo(t_aliases.back().c_str(), t_info)) << t_where << t_name;
				EXPECT_EQ(std::string(8, '\0'), std::string((char *)t_info, 8)) << t_where << t_name;
				EXPECT_EQ(0x80, t_info[8] & 0x80) << t_where << t_name;
			}

			// One of an alias finds the file itself
			if (t_new)
				EXPECT_TRUE(OXTMacCreateAlias(t_aliases[0].c_str(), (f + "/chain").c_str())) << t_where;
			else
				EXPECT_TRUE(CarbonCreateAlias(t_aliases[0], f, "chain")) << t_where;
			EXPECT_EQ(f + "/same", ResolveAlias(f + "/chain")) << t_where;
			EXPECT_EQ(f + "/same", CarbonResolveAlias(f + "/chain")) << t_where;

			rename((f + "/renamed").c_str(), (f + "/renamed2").c_str());
			rename((f + "/moved").c_str(), (f + "/folder/moved").c_str());
			unlink((f + "/replaced").c_str());
			Write(f + "/replaced", "another");
			unlink((f + "/deleted").c_str());
			rename((f + "/folder2").c_str(), (f + "/folder3").c_str());

			for(size_t i = 0; i < t_aliases.size(); i++)
			{
				EXPECT_EQ(CarbonResolveAlias(t_aliases[i]), ResolveAlias(t_aliases[i])) << t_where << t_names[i];
				EXPECT_EQ(CarbonResolveAliasSilently(t_aliases[i]), ResolveAliasSilently(t_aliases[i])) << t_where << t_names[i];
			}

			// What is new. (On FAT a file has no number to find it by.)
			if (t_volume != 2 && (t_new || t_volume == 1))
			{
				EXPECT_EQ(f + "/renamed2", ResolveAlias(t_aliases[2])) << t_where;
				EXPECT_EQ(f + "/folder/moved", ResolveAlias(t_aliases[3])) << t_where;
				EXPECT_EQ(f + "/folder3", ResolveAlias(t_aliases[7])) << t_where;
				EXPECT_EQ(f + "/folder3/inside", ResolveAlias(t_aliases[8])) << t_where;
			}
			EXPECT_EQ(f + "/replaced", ResolveAlias(t_aliases[4])) << t_where;
			EXPECT_EQ("(none)", ResolveAlias(t_aliases[5])) << t_where;
		}
	}
}

// What an alias is for can be on a disk image that is not connected. macOS connects it on the
// way, and does not when it is to be silent: else a look at the files of a folder would connect
// every disk that has an alias there. (It has to be in /Volumes, where macOS connects it again.)
TEST_F(MacFiles, AliasesToADiskThatIsNotThereAreLikeCarbons)
{
	std::string t_name = "OxtGone" + std::to_string(getpid());
	std::string t_volume = "/Volumes/" + t_name;
	m_volumes.push_back(t_volume);
	ASSERT_TRUE(Shell("for i in 1 2 3 4 5; do hdiutil create -ov -size 8m -fs HFS+ -volname " + t_name + " '" + m_folder + "/gone.dmg' &&"
			" hdiutil attach -nobrowse '" + m_folder + "/gone.dmg' && exit 0; sleep 2; done; exit 1"));
	Write(t_volume + "/there", "x");
	mkdir((t_volume + "/folder").c_str(), 0755);

	const char *t_targets[] = { "/there", "/folder", "" };
	for(int i = 0; i < 3; i++)
	{
		EXPECT_TRUE(CarbonCreateAlias(t_volume + t_targets[i], m_folder, "old" + std::to_string(i))) << t_targets[i];
		EXPECT_TRUE(OXTMacCreateAlias((t_volume + t_targets[i]).c_str(), (m_folder + "/new" + std::to_string(i)).c_str())) << t_targets[i];
	}

	// Whether the disk is there after it says with what the path is
	auto t_resolve = [&](std::string (*p_resolve)(const std::string&), const std::string& p_alias) {
		std::string t_path = p_resolve(m_folder + p_alias);
		struct stat t_info;
		bool t_there = stat((t_volume + "/folder").c_str(), &t_info) == 0;
		if (t_there)
			EXPECT_TRUE(Detach(t_volume));
		return t_path + (t_there ? ", and the disk is there" : ", and no disk");
	};
	ASSERT_TRUE(Detach(t_volume));
	for(const char *t_alias : { "/old0", "/new0", "/old1", "/new1", "/old2", "/new2" })
	{
		EXPECT_EQ("(none), and no disk", t_resolve(CarbonResolveAliasSilently, t_alias)) << t_alias;
		EXPECT_EQ("(none), and no disk", t_resolve(ResolveAliasSilently, t_alias)) << t_alias;
		EXPECT_EQ(t_resolve(CarbonResolveAlias, t_alias), t_resolve(ResolveAlias, t_alias)) << t_alias;
	}
	EXPECT_EQ(t_volume + "/there, and the disk is there", t_resolve(ResolveAlias, "/new0"));

	unlink((m_folder + "/gone.dmg").c_str());
	for(const char *t_alias : { "/old0", "/new0" })
	{
		EXPECT_EQ("(none), and no disk", t_resolve(CarbonResolveAlias, t_alias)) << t_alias;
		EXPECT_EQ("(none), and no disk", t_resolve(ResolveAlias, t_alias)) << t_alias;
	}
}

TEST_F(MacFiles, WhatIsNoAlias)
{
	Write(m_folder + "/file", "x");
	Write(m_folder + "/other", "y");
	symlink("file", (m_folder + "/link").c_str());
	for(const char *t_name : { "/file", "/link", "", "/nothing" })
	{
		EXPECT_EQ("(none)", CarbonResolveAlias(m_folder + t_name)) << t_name;
		EXPECT_EQ("(none)", ResolveAlias(m_folder + t_name)) << t_name;
		EXPECT_EQ("(none)", CarbonResolveAliasSilently(m_folder + t_name)) << t_name;
		EXPECT_EQ("(none)", ResolveAliasSilently(m_folder + t_name)) << t_name;
	}

	// A file that says it is one, and is none
	uint8_t t_info[32] = { 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0 };
	EXPECT_TRUE(OXTMacSetFinderInfo((m_folder + "/other").c_str(), t_info));
	EXPECT_EQ(CarbonResolveAlias(m_folder + "/other"), ResolveAlias(m_folder + "/other"));

	// What can't be made
	EXPECT_FALSE(OXTMacCreateAlias((m_folder + "/nothing").c_str(), (m_folder + "/alias").c_str()));
	EXPECT_FALSE(OXTMacCreateAlias((m_folder + "/file").c_str(), (m_folder + "/other").c_str()));
	EXPECT_FALSE(OXTMacCreateAlias((m_folder + "/file").c_str(), (m_folder + "/nothing/alias").c_str()));
	EXPECT_EQ("y", Read(m_folder + "/other"));
	EXPECT_EQ("(no file)", Read(m_folder + "/alias"));

	// Two that are for each other
	EXPECT_TRUE(OXTMacCreateAlias((m_folder + "/file").c_str(), (m_folder + "/one").c_str()));
	EXPECT_TRUE(OXTMacCreateAlias((m_folder + "/one").c_str(), (m_folder + "/two").c_str()));
	unlink((m_folder + "/one").c_str());
	EXPECT_TRUE(OXTMacCreateAlias((m_folder + "/two").c_str(), (m_folder + "/one").c_str()));
	EXPECT_EQ("(none)", ResolveAlias(m_folder + "/one"));
}

////////////////////////////////////////////////////////////////////////////////

// What dskmac.cpp did with Carbon's calls to keep a copy of a file
bool CarbonBackup(const std::string& p_folder, const std::string& p_name, const std::string& p_backup, OSType p_type, OSType p_creator)
{
	FSRef t_file, t_folder, t_backup;
	FSCatalogInfo t_info;
	if (FSPathMakeRef((const UInt8 *)(p_folder + "/" + p_name).c_str(), &t_file, NULL) != noErr)
		return false;
	if (FSPathMakeRef((const UInt8 *)(p_folder + "/" + p_backup).c_str(), &t_backup, NULL) == noErr)
		FSDeleteObject(&t_backup);
	if (FSPathMakeRef((const UInt8 *)p_folder.c_str(), &t_folder, NULL) != noErr ||
		FSGetCatalogInfo(&t_file, kFSCatInfoFinderInfo, &t_info, NULL, NULL, NULL) != noErr)
		return false;
	((FileInfo *)t_info.finderInfo)->fileType = p_type;
	((FileInfo *)t_info.finderInfo)->fileCreator = p_creator;

	UniChar t_name[256];
	for(size_t i = 0; i < p_backup.size(); i++)
		t_name[i] = p_backup[i];
	if (FSCreateFileUnicode(&t_folder, p_backup.size(), t_name, kFSCatInfoFinderInfo, &t_info, &t_backup, NULL) != noErr)
		return false;
	if (FSExchangeObjects(&t_file, &t_backup) != noErr)
	{
		FSDeleteObject(&t_backup);
		return false;
	}
	return true;
}

bool CarbonUnbackup(const std::string& p_backup, const std::string& p_path)
{
	FSRef t_backup, t_file;
	return FSPathMakeRef((const UInt8 *)p_backup.c_str(), &t_backup, NULL) == noErr &&
		FSPathMakeRef((const UInt8 *)p_path.c_str(), &t_file, NULL) == noErr &&
		FSExchangeObjects(&t_backup, &t_file) == noErr &&
		FSDeleteObject(&t_backup) == noErr;
}

// What there is to tell of a file, but for its number and the time of day
std::string AllOf(const std::string& p_path)
{
	struct stat t_info;
	if (stat(p_path.c_str(), &t_info) != 0)
		return "(no file)";
	uint8_t t_finder[32];
	OXTMacGetFinderInfo(p_path.c_str(), t_finder);
	char t_tag[100];
	ssize_t t_tag_size = getxattr(p_path.c_str(), "org.oxt-beyond.tag", t_tag, sizeof(t_tag), 0, 0);
	char t_text[400];
	snprintf(t_text, sizeof(t_text), "mode %o, user %u, group %u, flags %x, old %d, created long ago %d, resources '%s', tag '%s', finder ",
		t_info.st_mode, t_info.st_uid, t_info.st_gid, t_info.st_flags,
		t_info.st_mtime < 1500000000, t_info.st_birthtime < 1500000000,
		Read(p_path + "/..namedfork/rsrc").c_str(), std::string(t_tag, t_tag_size > 0 ? t_tag_size : 0).c_str());
	std::string t_all = Read(p_path) + ": " + t_text;
	for(uint8_t t_byte : t_finder)
	{
		snprintf(t_text, sizeof(t_text), "%02x", t_byte);
		t_all += t_text;
	}
	return t_all;
}

ino_t NumberOf(const std::string& p_path)
{
	struct stat t_info;
	return stat(p_path.c_str(), &t_info) == 0 ? t_info.st_ino : 0;
}

TEST_F(MacFiles, BackupOnHFSIsLikeCarbons)
{
	std::string t_volume = MakeVolume("HFS+", "hfs");
	ASSERT_NE("", t_volume);

	// One folder for each, with the same files
	std::map<std::string, std::string> t_after[2];
	for(int t_new = 0; t_new < 2; t_new++)
	{
		std::string f = t_volume + (t_new ? "/new" : "/old");
		mkdir(f.c_str(), 0755);
		std::string t_stack = f + "/stack";
		Write(t_stack, "the stack");
		Write(t_stack + "/..namedfork/rsrc", "its resources");
		uint8_t t_info[32] = { 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 0x44, 0x02, 0, 1, 0, 2, 0, 0,
			9, 9, 9, 9, 9, 9, 9, 9, 0, 6, 0, 0, 0, 0, 0, 0 };
		setxattr(t_stack.c_str(), XATTR_FINDERINFO_NAME, t_info, 32, 0, 0);
		setxattr(t_stack.c_str(), "org.oxt-beyond.tag", "red", 3, 0, 0);
		chmod(t_stack.c_str(), 0640);
		struct timeval t_times[2] = { { 1000000000, 0 }, { 1000000000, 0 } };
		utimes(t_stack.c_str(), t_times);
		Write(t_stack + "~", "an older copy");

		ino_t t_number = NumberOf(t_stack);

		if (t_new)
			EXPECT_TRUE(OXTMacBackupFile(t_stack.c_str(), (t_stack + "~").c_str(), "RSTK", "MCRD"));
		else
			EXPECT_TRUE(CarbonBackup(f, "stack", "stack~", 'RSTK', 'MCRD'));
		t_after[t_new]["backed up: the file"] = AllOf(t_stack);
		t_after[t_new]["backed up: the copy"] = AllOf(t_stack + "~");
		t_after[t_new]["backed up: same number"] = NumberOf(t_stack) == t_number ? "yes" : "no";

		// The save fails half way, so what was there is put back
		int t_file = open(t_stack.c_str(), O_WRONLY | O_TRUNC);
		write(t_file, "half", 4);
		close(t_file);
		if (t_new)
			EXPECT_TRUE(OXTMacUnbackupFile((t_stack + "~").c_str(), t_stack.c_str()));
		else
			EXPECT_TRUE(CarbonUnbackup(t_stack + "~", t_stack));
		t_after[t_new]["put back: the file"] = AllOf(t_stack);
		t_after[t_new]["put back: the copy"] = AllOf(t_stack + "~");
		t_after[t_new]["put back: same number"] = NumberOf(t_stack) == t_number ? "yes" : "no";
	}
	for(const auto& t_pair : t_after[0])
		EXPECT_EQ(t_pair.second, t_after[1][t_pair.first]) << t_pair.first;
	EXPECT_EQ("(no file)", t_after[1]["put back: the copy"]);
	EXPECT_EQ("the stack", t_after[1]["put back: the file"].substr(0, 9));
	EXPECT_EQ("the stack", t_after[1]["backed up: the copy"].substr(0, 9));
	EXPECT_EQ("yes", t_after[1]["put back: same number"]);
}

TEST_F(MacFiles, BackupElsewhereDoesNothing)
{
	std::string t_file = m_folder + "/stack";
	Write(t_file, "the stack");
	Write(t_file + "~", "an older copy");
	EXPECT_FALSE(OXTMacBackupFile(t_file.c_str(), (t_file + "~").c_str(), "RSTK", "MCRD"));
	EXPECT_FALSE(OXTMacUnbackupFile((t_file + "~").c_str(), t_file.c_str()));
	EXPECT_EQ("the stack", Read(t_file));
	EXPECT_EQ("an older copy", Read(t_file + "~"));
	EXPECT_FALSE(CarbonBackup(m_folder, "stack", "stack~", 'RSTK', 'MCRD'));
}

////////////////////////////////////////////////////////////////////////////////

} // namespace

#endif
