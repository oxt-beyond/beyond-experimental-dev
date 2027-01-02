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

// OXT-Beyond: what scripts get of whole files and lists of them, of shell() and of the
// programs of a Mac, and which result comes with it. The system here is in memory
// (system_in_memory.h), so that a disk can be full, a file be larger than 4 GB, and a
// Mac answer on every system. What the systems themselves do with a file is in
// tests/lcs/core/files.

#include "gtest/gtest.h"

#include "prefix.h"

#include "system_in_memory.h"

#include "engine-settings.h"
#include "files-settings.h"
#include "scriptresult.h"
#include "securemode.h"
#include "startup.h"

#include <initializer_list>
#include <string>

namespace
{

// (the result when nobody has set it, which scripts see as empty)
const char *kClear = "(clear)";

class system_files : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		ASSERT_TRUE(OXTScriptResultInitialize());
		OXTStartupInitialize();
		OXTSecureModeInitialize();
		m_system = new SystemInMemory;
	}

	void TearDown() override
	{
		EXPECT_EQ(0, m_system->open_count) << "a file was left open";
		delete m_system;
		OXTEngineEndAbort();
		OXTSecureModeInitialize();
		OXTStartupFinalize();
		OXTScriptResultFinalize();
		OXTFinalize();
	}

	static std::string Result(void)
	{
		if (OXTScriptResultIsClear())
			return kClear;
		if (OXTValueGetTypeCode(OXTScriptResultGet()) == kOXTValueTypeCodeNumber)
			return std::to_string(OXTNumberFetchAsInteger((OXTNumberRef)OXTScriptResultGet()));
		OXTAutoStringRef t_text;
		EXPECT_TRUE(OXTStringFormat(&t_text, "%@", OXTScriptResultGet()));
		return SystemInMemory::Text(*t_text);
	}

	static void Give(const char *p_text, OXTAutoStringRef& r_string)
	{
		ASSERT_TRUE(SystemInMemory::Give(p_text, &r_string));
	}

	// "(no) can't open file": whether the engine has it, and the result
	static std::string Answer(bool p_done)
	{
		return std::string(p_done ? "(yes) " : "(no) ") + Result();
	}

	// The same after what was read
	std::string LoadText(const char *p_path)
	{
		OXTAutoStringRef t_path, t_text;
		Give(p_path, t_path);
		bool t_done = OXTS_loadtextfile(*t_path, &t_text);
		return (*t_text == nil ? "" : SystemInMemory::Text(*t_text)) + Answer(t_done);
	}

	std::string LoadBinary(const char *p_path)
	{
		OXTAutoStringRef t_path;
		OXTAutoDataRef t_data;
		Give(p_path, t_path);
		bool t_done = OXTS_loadbinaryfile(*t_path, &t_data);
		std::string t_bytes;
		if (*t_data != nil)
			t_bytes.assign((const char *)OXTDataGetBytePtr(*t_data), OXTDataGetLength(*t_data));
		return t_bytes + Answer(t_done);
	}

	// What a script gets of a write is the result alone
	std::string SaveText(const char *p_path, const char *p_text)
	{
		OXTAutoStringRef t_path, t_text;
		Give(p_path, t_path);
		Give(p_text, t_text);
		OXTS_savetextfile(*t_path, *t_text);
		return Result();
	}

	std::string SaveBinary(const char *p_path, const std::string& p_bytes)
	{
		OXTAutoStringRef t_path;
		OXTAutoDataRef t_data;
		Give(p_path, t_path);
		EXPECT_TRUE(OXTDataCreateWithBytes((const byte_t *)p_bytes.data(), (uindex_t)p_bytes.size(), &t_data));
		return Answer(OXTS_savebinaryfile(*t_path, *t_data));
	}

	static OXTSystemFolderEntry Entry(OXTStringRef p_name, int64_t p_size, bool p_is_folder)
	{
		OXTSystemFolderEntry t_entry;
		memset(&t_entry, 0, sizeof(t_entry));
		t_entry.name = p_name;
		t_entry.data_size = p_size;
		t_entry.resource_size = 5;
		t_entry.creation_time = 1000000001;
		// (after 2038)
		t_entry.modification_time = 5000000002;
		t_entry.access_time = 5000000003;
		t_entry.backup_time = 4;
		t_entry.user_id = 501;
		t_entry.group_id = 20;
		t_entry.permissions = 0644;
		static char s_type[] = "ttxtTEXT";
		t_entry.file_type = s_type;
		t_entry.is_folder = p_is_folder;
		return t_entry;
	}

	static std::string Entries(bool p_files, bool p_detailed, bool p_utf8)
	{
		OXTAutoListRef t_list;
		OXTAutoStringRef t_text;
		if (!OXTS_getentries(nil, p_files, p_detailed, p_utf8, &t_list) || !OXTListCopyAsString(*t_list, &t_text))
			return "(no list)";
		return SystemInMemory::Text(*t_text);
	}

	// shell(): what it gives
	static std::string Run(const char *p_command)
	{
		OXTAutoStringRef t_command, t_output;
		Give(p_command, t_command);
		if (OXTS_runcmd(*t_command, &t_output) != IO_NORMAL)
			return "(not run) " + Result();
		return SystemInMemory::Text(*t_output) + "(run) " + Result();
	}

	SystemInMemory *m_system = nullptr;
};

} // namespace

////////////////////////////////////////////////////////////////////////////////
// url "file:" and "binfile:"

TEST_F(system_files, a_file_is_read)
{
	m_system->files["C:\\folder\\a.txt"] = std::string("one\r\ntwo\rthree\nfour\0five", 23);

	// (the result of an earlier command goes)
	OXTScriptResultSet("earlier");
	EXPECT_EQ(std::string("one\r\ntwo\rthree\nfour\0five", 23) + "(yes) (clear)", LoadBinary("C:/folder/a.txt"));

	// The lines of a text end in the engine's way
	m_system->files["C:\\folder\\a.txt"] = "one\r\ntwo\rthree\nfour";
	OXTScriptResultSet("earlier");
	EXPECT_EQ("one\ntwo\nthree\nfour(yes) (clear)", LoadText("C:/folder/a.txt"));

	m_system->files["C:\\here\\empty"] = "";
	EXPECT_EQ("(yes) (clear)", LoadText("empty"));
	EXPECT_EQ("(yes) (clear)", LoadBinary("empty"));

	EXPECT_EQ("read C:\\folder\\a.txt", m_system->opened[0]);
	EXPECT_EQ("read C:\\here\\empty", m_system->opened[3]);
}

TEST_F(system_files, a_text_says_how_it_is_encoded)
{
	m_system->files["C:\\utf8"] = "\xef\xbb\xbf" "\xc3\xa4\xe2\x82\xac";
	EXPECT_EQ("\xc3\xa4\xe2\x82\xac(yes) (clear)", LoadText("C:/utf8"));
	m_system->files["C:\\utf16le"] = std::string("\xff\xfe\xe4\0\xac\x20", 6);
	EXPECT_EQ("\xc3\xa4\xe2\x82\xac(yes) (clear)", LoadText("C:/utf16le"));
	m_system->files["C:\\utf16be"] = std::string("\xfe\xff\0\xe4\x20\xac", 6);
	EXPECT_EQ("\xc3\xa4\xe2\x82\xac(yes) (clear)", LoadText("C:/utf16be"));
	m_system->files["C:\\utf32le"] = std::string("\xff\xfe\0\0\xe4\0\0\0", 8);
	EXPECT_EQ("\xc3\xa4(yes) (clear)", LoadText("C:/utf32le"));
}

TEST_F(system_files, a_file_that_cannot_be_opened)
{
	EXPECT_EQ("(no) can't open file", LoadText("C:/nofile"));
	EXPECT_EQ("(no) can't open file", LoadBinary("C:/nofile"));

	m_system->refused.push_back("C:\\locked");
	m_system->files["C:\\locked"] = "old";
	EXPECT_EQ("can't open file", SaveText("C:/locked", "new"));
	EXPECT_EQ("(no) can't open file", SaveBinary("C:/locked", "new"));
	EXPECT_EQ("old", m_system->files["C:\\locked"]);
}

TEST_F(system_files, a_file_that_is_shorter_than_it_says)
{
	m_system->files["C:\\short"] = "part";
	m_system->missing_bytes = 10;
	EXPECT_EQ("(no) error reading file", LoadText("C:/short"));
	EXPECT_EQ("(no) error reading file", LoadBinary("C:/short"));
}

// A value has room for less than 4 GB. A file that has more gives its start: as many bytes as
// the low 32 bits of its size say
TEST_F(system_files, a_file_of_more_than_4_GB)
{
	m_system->files["C:\\large"] = "start";
	m_system->missing_bytes = uint64_t(1) << 32;
	EXPECT_EQ("start(yes) error reading file", LoadText("C:/large"));
	EXPECT_EQ("start(yes) error reading file", LoadBinary("C:/large"));
}

TEST_F(system_files, a_file_is_written)
{
	EXPECT_EQ(kClear, SaveText("C:/a.txt", "one\ntwo\xc3\xa4"));
	// (the system's lines and characters)
#ifdef __MACROMAN__
	EXPECT_EQ("one\rtwo\x8a", m_system->files["C:\\a.txt"]);
#elif defined(__CRLF__)
	EXPECT_EQ("one\r\ntwo\xe4", m_system->files["C:\\a.txt"]);
#else
	EXPECT_EQ("one\ntwo\xe4", m_system->files["C:\\a.txt"]);
#endif

	std::string t_bytes("one\ntwo\r\n\0\xe4", 11);
	EXPECT_EQ("(yes) (clear)", SaveBinary("C:/a.txt", t_bytes));
	EXPECT_EQ(t_bytes, m_system->files["C:\\a.txt"]);

	// What an earlier command left is still there: put and export clear it first
	OXTScriptResultSet("earlier");
	EXPECT_EQ("earlier", SaveText("b.txt", ""));
	EXPECT_EQ("(yes) earlier", SaveBinary("b.txt", ""));
	EXPECT_EQ("write C:\\here\\b.txt", m_system->opened.back());
}

TEST_F(system_files, a_disk_that_is_full)
{
	m_system->room = 3;
	EXPECT_EQ("error writing file", SaveText("C:/a.txt", "more"));
	EXPECT_EQ("(no) error writing file", SaveBinary("C:/b.txt", "more"));

	// Most systems tell it only when the rest is written that they held back
#if !defined(_WINDOWS_DESKTOP) && !defined(_WINDOWS_SERVER)
	m_system->room_shows_late = true;
	OXTScriptResultClear();
	EXPECT_EQ("error writing file", SaveText("C:/a.txt", "more"));
	m_system->room = 3;
	OXTScriptResultClear();
	EXPECT_EQ("(no) error writing file", SaveBinary("C:/b.txt", "more"));
	EXPECT_EQ("mor", m_system->files["C:\\b.txt"]);
#endif
}

// Then nothing is asked of the system
TEST_F(system_files, without_the_right_to_the_disk)
{
	m_system->files["C:\\a.txt"] = "old";
	OXTSecureModeRemove(OXT_SECUREMODE_DISK);
	EXPECT_EQ("(no) can't open file", LoadText("C:/a.txt"));
	EXPECT_EQ("(no) can't open file", LoadBinary("C:/a.txt"));
	EXPECT_EQ("can't open file", SaveText("C:/a.txt", "new"));
	EXPECT_EQ("(no) can't open file", SaveBinary("C:/a.txt", "new"));
	EXPECT_EQ("old", m_system->files["C:\\a.txt"]);
	EXPECT_TRUE(m_system->opened.empty());
}

TEST_F(system_files, lines_that_end_as_a_script_has_set)
{
	static const char *s_written[] = { nullptr, "one\ntwo", "one\rtwo", "one\r\ntwo" };
	for (intenum_t i = 1; i < 4; i++)
	{
		OXTFilesChangeTextLineEndings(i);
		EXPECT_EQ(kClear, SaveText("C:/a.txt", "one\ntwo"));
		EXPECT_EQ(s_written[i], m_system->files["C:\\a.txt"]);
	}
	// (not those of a "binfile:")
	EXPECT_EQ("(yes) (clear)", SaveBinary("C:/a.txt", "one\ntwo"));
	EXPECT_EQ("one\ntwo", m_system->files["C:\\a.txt"]);
	OXTFilesChangeTextLineEndings(0);
}

// Nobody says why, and the result stays as it was
TEST_F(system_files, a_path_that_cannot_be_made_whole)
{
	m_system->no_paths = true;
	OXTScriptResultSet("earlier");
	EXPECT_EQ("(no) earlier", LoadText("a.txt"));
	EXPECT_EQ("(no) earlier", LoadBinary("a.txt"));
	EXPECT_EQ("earlier", SaveText("a.txt", "new"));
	EXPECT_EQ("(no) earlier", SaveBinary("a.txt", "new"));
	EXPECT_TRUE(m_system->opened.empty());
}

TEST_F(system_files, scripts_that_are_stopped_read_nothing)
{
	m_system->files["C:\\a.txt"] = "text";
	OXTEngineAbortScripts();
	EXPECT_EQ("(no) error reading file", LoadText("C:/a.txt"));
	EXPECT_EQ("(no) error reading file", LoadBinary("C:/a.txt"));
	// (they write all the same)
	OXTScriptResultClear();
	EXPECT_EQ("(yes) (clear)", SaveBinary("C:/a.txt", "new"));
	OXTEngineEndAbort();
	EXPECT_EQ("new(yes) (clear)", LoadText("C:/a.txt"));
}

////////////////////////////////////////////////////////////////////////////////
// files() and folders()

TEST_F(system_files, a_list_of_files)
{
	OXTAutoStringRef t_plain, t_odd, t_folder, t_up, t_here;
	Give("a.txt", t_plain);
	// (its u with two dots is written as two characters, as a Mac's disk does)
	Give("b, c%u\xcc\x88\xe2\x82\xac", t_odd);
	Give("folder", t_folder);
	Give("..", t_up);
	Give(".", t_here);
	m_system->entries.push_back(Entry(*t_up, 0, true));
	m_system->entries.push_back(Entry(*t_plain, 10, false));
	m_system->entries.push_back(Entry(*t_folder, 0, true));
	m_system->entries.push_back(Entry(*t_odd, int64_t(5) << 30, false));

	EXPECT_EQ("a.txt\nb, c%u\xcc\x88\xe2\x82\xac", Entries(true, false, false));
	EXPECT_EQ("..\nfolder", Entries(false, false, false));

	// (what this system in memory says of an entry is what one with owners and groups says)
	std::string t_times = ",,,5000000002,5000000003,,501,20,644,";
	std::string t_ends[2] = {",10" + t_times, ",5368709120" + t_times};
	// (native text: the euro sign is there on Windows and on a Mac, but not in ISO 8859-1)
#if defined(__WINDOWS_1252__)
	const char *t_native = "b%2C+c%25%FC%80";
#elif defined(__MACROMAN__)
	const char *t_native = "b%2C+c%25%9F%DB";
#else
	const char *t_native = "b%2C+c%25%FC%3F";
#endif
	EXPECT_EQ("a.txt" + t_ends[0] + "\n" + t_native + t_ends[1], Entries(true, true, false));
	EXPECT_EQ("a.txt" + t_ends[0] + "\nb%2C+c%25%C3%BC%E2%82%AC" + t_ends[1], Entries(true, true, true));
}

// The line of "the detailed files" that the system itself writes, for an entry that no
// test file has: larger than 4 GB, with a resource fork and times after 2038
TEST_F(system_files, what_the_system_says_of_a_file)
{
	// (never deleted, as the engine's own is not)
	static OXTSystemInterface *s_system = OXTSystemCreate();
	OXTAutoStringRef t_name, t_line;
	Give("a.txt", t_name);
	ASSERT_TRUE(s_system->DescribeFolderEntry(*t_name, Entry(*t_name, int64_t(5) << 30, false), &t_line));
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	EXPECT_EQ("a.txt,5368709120,,1000000001,5000000002,5000000003,,,,644,", SystemInMemory::Text(*t_line));
#elif defined(_MACOSX)
	EXPECT_EQ("a.txt,5368709120,5,1000000001,5000000002,5000000003,4,501,20,644,ttxtTEXT", SystemInMemory::Text(*t_line));
#else
	EXPECT_EQ("a.txt,5368709120,,,5000000002,5000000003,,501,20,644,", SystemInMemory::Text(*t_line));
#endif
}

////////////////////////////////////////////////////////////////////////////////
// Paths

TEST_F(system_files, a_path_is_made_whole_and_short)
{
	auto t_whole = [](const char *p_path) {
		OXTAutoStringRef t_path, t_whole_path;
		Give(p_path, t_path);
		return OXTS_resolvepath(*t_path, &t_whole_path) ? SystemInMemory::Text(*t_whole_path) : "(none)";
	};
	EXPECT_EQ("C:/here", t_whole(""));
	EXPECT_EQ("C:/here/a.txt", t_whole("a.txt"));
	EXPECT_EQ("C:/here/a.txt", t_whole("./a.txt"));
	EXPECT_EQ("C:/a.txt", t_whole("../a.txt"));
	EXPECT_EQ("C:/one/three", t_whole("C:/one/two/../three"));
	EXPECT_EQ("C:/one/two/three", t_whole("C:/one//two/./three"));
	EXPECT_EQ("C:/one/\xc3\xa4", t_whole("C:/one/two/.././\xc3\xa4"));
	m_system->no_paths = true;
	EXPECT_EQ("(none)", t_whole("a.txt"));
}

////////////////////////////////////////////////////////////////////////////////
// shell()

TEST_F(system_files, a_shell_command)
{
	m_system->output = "one\ntwo\n";
	OXTScriptResultSet("earlier");
	EXPECT_EQ("one\ntwo\n(run) (clear)", Run("dir"));
	EXPECT_EQ("shell dir", m_system->opened.back());

	// The number that a command ends with is the result. (0 leaves it clear)
	m_system->exit_code = 3;
	EXPECT_EQ("one\ntwo\n(run) 3", Run("dir"));
	m_system->exit_code = -1;
	m_system->output = "";
	EXPECT_EQ("(run) -1", Run("dir"));

	// One that is not run leaves the result alone, and shell() throws an error
	m_system->no_commands = true;
	EXPECT_EQ("(not run) -1", Run("dir"));
}

////////////////////////////////////////////////////////////////////////////////
// The functions under those of scripts, which give how it went and know of no result

namespace
{

const char *Name(OXTSWholeFileOutcome p_outcome)
{
	switch (p_outcome)
	{
		case kOXTSWholeFileDone:
			return "done";
		case kOXTSWholeFilePartRead:
			return "part read";
		case kOXTSWholeFileNoPath:
			return "no path";
		case kOXTSWholeFileNotOpened:
			return "not opened";
		case kOXTSWholeFileNotRead:
			return "not read";
		case kOXTSWholeFileNotWritten:
			return "not written";
	}
	return "?";
}

} // namespace

TEST_F(system_files, how_it_went_without_a_result)
{
	// (as text, and as it is)
	auto t_read = [](const char *p_path) {
		OXTAutoStringRef t_path, t_text;
		OXTAutoDataRef t_data;
		Give(p_path, t_path);
		std::string t_as_text = Name(OXTS_readtextfile(*t_path, &t_text));
		return t_as_text + ", " + Name(OXTS_readbinaryfile(*t_path, &t_data));
	};
	auto t_write = [](const char *p_path) {
		OXTAutoStringRef t_path, t_text;
		OXTAutoDataRef t_data;
		Give(p_path, t_path);
		Give("more", t_text);
		EXPECT_TRUE(OXTDataCreateWithBytes((const byte_t *)"more", 4, &t_data));
		std::string t_as_text = Name(OXTS_writetextfile(*t_path, *t_text, kOXTStringLineEndingStyleLF));
		return t_as_text + ", " + Name(OXTS_writebinaryfile(*t_path, *t_data));
	};

	OXTScriptResultSet("earlier");
	m_system->files["C:\\a.txt"] = "text";
	EXPECT_EQ("done, done", t_read("C:/a.txt"));
	EXPECT_EQ("done, done", t_write("C:/b.txt"));
	EXPECT_EQ("more", m_system->files["C:\\b.txt"]);

	m_system->missing_bytes = 10;
	EXPECT_EQ("not read, not read", t_read("C:/a.txt"));
	m_system->missing_bytes = uint64_t(1) << 32;
	EXPECT_EQ("part read, part read", t_read("C:/a.txt"));
	m_system->missing_bytes = 0;

	m_system->room = 3;
	EXPECT_EQ("not written, not written", t_write("C:/b.txt"));
	m_system->room = SIZE_MAX;

	m_system->refused.push_back("C:\\locked");
	EXPECT_EQ("not opened, not opened", t_read("C:/nofile"));
	EXPECT_EQ("not opened, not opened", t_write("C:/locked"));

	m_system->no_paths = true;
	EXPECT_EQ("no path, no path", t_read("a.txt"));
	EXPECT_EQ("no path, no path", t_write("a.txt"));
	m_system->no_paths = false;

	// (the right to the disk is theirs to ask for)
	OXTSecureModeRemove(OXT_SECUREMODE_DISK);
	m_system->opened.clear();
	EXPECT_EQ("not opened, not opened", t_read("C:/a.txt"));
	EXPECT_EQ("not opened, not opened", t_write("C:/b.txt"));
	EXPECT_TRUE(m_system->opened.empty());

	EXPECT_EQ("earlier", Result());
}

TEST_F(system_files, the_line_ending_that_was_asked_for)
{
	OXTAutoStringRef t_path, t_text;
	Give("C:/a.txt", t_path);
	Give("one\ntwo\n", t_text);
	EXPECT_EQ(kOXTSWholeFileDone, OXTS_writetextfile(*t_path, *t_text, kOXTStringLineEndingStyleLF));
	EXPECT_EQ("one\ntwo\n", m_system->files["C:\\a.txt"]);
	EXPECT_EQ(kOXTSWholeFileDone, OXTS_writetextfile(*t_path, *t_text, kOXTStringLineEndingStyleCR));
	EXPECT_EQ("one\rtwo\r", m_system->files["C:\\a.txt"]);
	EXPECT_EQ(kOXTSWholeFileDone, OXTS_writetextfile(*t_path, *t_text, kOXTStringLineEndingStyleCRLF));
	EXPECT_EQ("one\r\ntwo\r\n", m_system->files["C:\\a.txt"]);
}

TEST_F(system_files, a_shell_command_without_a_result)
{
	OXTAutoStringRef t_command, t_output;
	int t_exit_code = 7;
	Give("dir", t_command);
	OXTScriptResultSet("earlier");

	m_system->output = "one\ntwo\n";
	EXPECT_TRUE(OXTS_shell(*t_command, &t_output, t_exit_code));
	EXPECT_EQ("one\ntwo\n", SystemInMemory::Text(*t_output));
	EXPECT_EQ(0, t_exit_code);

	m_system->exit_code = 3;
	t_output.Reset();
	EXPECT_TRUE(OXTS_shell(*t_command, &t_output, t_exit_code));
	EXPECT_EQ(3, t_exit_code);

	m_system->no_commands = true;
	t_output.Reset();
	EXPECT_FALSE(OXTS_shell(*t_command, &t_output, t_exit_code));
	EXPECT_EQ("earlier", Result());
}

////////////////////////////////////////////////////////////////////////////////
// What only a Mac does

namespace
{

// (It writes down what it is asked for)
class MacInMemory : public OXTMacSystemServiceInterface
{
public:
	std::string asked;

	bool SetResource(OXTStringRef, OXTStringRef, OXTStringRef, OXTStringRef, OXTStringRef, OXTStringRef, OXTStringRef&) override { return Not(); }
	bool GetResource(OXTStringRef, OXTStringRef, OXTStringRef, OXTStringRef&, OXTStringRef&) override { return Not(); }
	bool GetResources(OXTStringRef, OXTStringRef, OXTListRef&, OXTStringRef&) override { return Not(); }
	bool CopyResource(OXTStringRef, OXTStringRef, OXTStringRef, OXTStringRef, OXTStringRef, OXTStringRef&) override { return Not(); }
	bool DeleteResource(OXTStringRef, OXTStringRef, OXTStringRef, OXTStringRef&) override { return Not(); }
	void CopyResourceFork(OXTStringRef, OXTStringRef) override { Not(); }

	void LoadResFile(OXTStringRef p_path, OXTStringRef& r_data) override
	{
		asked = "load " + SystemInMemory::Text(p_path);
		r_data = OXTValueRetain(OXTSTR("the fork"));
	}

	void SaveResFile(OXTStringRef p_path, OXTDataRef p_data) override
	{
		asked = "save " + SystemInMemory::Text(p_path) + " " + std::to_string(OXTDataGetLength(p_data));
	}

	bool ProcessTypeIsForeground(void) override { asked = "type"; return false; }

	bool ChangeProcessType(bool p_to_foreground) override
	{
		asked = p_to_foreground ? "to the front" : "to the back";
		return false;
	}

	void Send(OXTStringRef p_message, OXTStringRef p_program, OXTStringRef p_event, Boolean p_reply) override
	{
		asked = "send " + SystemInMemory::Text(p_message) + " to " + SystemInMemory::Text(p_program) + " with " +
				SystemInMemory::Text(p_event) + (p_reply ? " and wait" : "");
		OXTScriptResultSet("sent");
	}

	void Reply(OXTStringRef p_message, OXTStringRef p_keyword, Boolean p_error) override
	{
		asked = "reply " + SystemInMemory::Text(p_message) + " " + SystemInMemory::Text(p_keyword) + (p_error ? " error" : "");
	}

	void RequestAE(OXTStringRef p_message, uint2 p_kind, OXTStringRef& r_value) override
	{
		asked = "request " + SystemInMemory::Text(p_message) + " " + std::to_string(p_kind);
		r_value = OXTValueRetain(OXTSTR("event"));
	}

	bool RequestProgram(OXTStringRef p_message, OXTStringRef p_program, OXTStringRef& r_result) override
	{
		asked = "request " + SystemInMemory::Text(p_message) + " from " + SystemInMemory::Text(p_program);
		r_result = OXTValueRetain(OXTSTR("answer"));
		return false;
	}

private:
	static bool Not(void)
	{
		ADD_FAILURE() << "a Mac in memory cannot do this yet";
		return false;
	}
};

} // namespace

// A system that has none of it says so in the result, and nothing is put into "it"
TEST_F(system_files, what_only_a_mac_does_elsewhere)
{
	OXTAutoStringRef t_a, t_b, t_data, t_value, t_answer;
	Give("a", t_a);
	Give("b", t_b);

	OXTS_send(*t_a, *t_b, nil, False);
	EXPECT_EQ("not supported", Result());
	OXTScriptResultClear();
	OXTS_reply(*t_a, nil, False);
	EXPECT_EQ("not supported", Result());
	OXTScriptResultClear();
	OXTS_request_ae(*t_a, 1, &t_value);
	EXPECT_EQ("not supported", Result());
	EXPECT_TRUE(OXTStringIsEmpty(*t_value));
	OXTScriptResultClear();
	EXPECT_TRUE(OXTS_request_program(*t_a, *t_b, &t_answer));
	EXPECT_EQ("not supported", Result());
	EXPECT_TRUE(OXTStringIsEmpty(*t_answer));

	OXTScriptResultClear();
	EXPECT_TRUE(OXTS_processtypeisforeground());
	EXPECT_EQ("not supported", Result());
	OXTScriptResultClear();
	EXPECT_TRUE(OXTS_changeprocesstype(true));
	EXPECT_EQ("not supported", Result());

	OXTScriptResultClear();
	OXTS_loadresfile(*t_a, &t_data);
	EXPECT_EQ("not supported", Result());
	EXPECT_EQ(nullptr, *t_data);
	OXTScriptResultClear();
	OXTS_saveresfile(*t_a, kOXTEmptyData);
	EXPECT_EQ("not supported", Result());
}

// A Mac sets the result itself
TEST_F(system_files, what_a_mac_does)
{
	MacInMemory t_mac;
	m_system->mac = &t_mac;
	OXTAutoStringRef t_a, t_b, t_path, t_data, t_value, t_answer;
	Give("a", t_a);
	Give("b", t_b);
	Give("C:/folder/fork", t_path);
	OXTScriptResultSet("earlier");

	OXTS_reply(*t_a, *t_b, True);
	EXPECT_EQ("reply a b error", t_mac.asked);
	OXTS_request_ae(*t_a, 2, &t_value);
	EXPECT_EQ("request a 2", t_mac.asked);
	EXPECT_EQ("event", SystemInMemory::Text(*t_value));
	EXPECT_FALSE(OXTS_request_program(*t_a, *t_b, &t_answer));
	EXPECT_EQ("request a from b", t_mac.asked);
	EXPECT_EQ("answer", SystemInMemory::Text(*t_answer));
	EXPECT_FALSE(OXTS_processtypeisforeground());
	EXPECT_EQ("type", t_mac.asked);
	EXPECT_FALSE(OXTS_changeprocesstype(true));
	EXPECT_EQ("to the front", t_mac.asked);
	EXPECT_FALSE(OXTS_changeprocesstype(false));
	EXPECT_EQ("to the back", t_mac.asked);
	OXTS_loadresfile(*t_path, &t_data);
	EXPECT_EQ("load C:\\folder\\fork", t_mac.asked);
	EXPECT_EQ("the fork", SystemInMemory::Text(*t_data));
	OXTS_saveresfile(*t_path, kOXTEmptyData);
	EXPECT_EQ("save C:\\folder\\fork 0", t_mac.asked);
	EXPECT_EQ("earlier", Result());

	OXTS_send(*t_a, *t_b, nil, True);
	EXPECT_EQ("send a to b with (none) and wait", t_mac.asked);
	EXPECT_EQ("sent", Result());

	// (a path that cannot be made whole is not even asked for)
	t_mac.asked = "";
	m_system->no_paths = true;
	OXTAutoStringRef t_no_data;
	OXTS_loadresfile(*t_path, &t_no_data);
	EXPECT_EQ(nullptr, *t_no_data);
	OXTS_saveresfile(*t_path, kOXTEmptyData);
	EXPECT_EQ("", t_mac.asked);
	EXPECT_EQ("sent", Result());
}

////////////////////////////////////////////////////////////////////////////////
// Files that stay open

TEST_F(system_files, a_file_is_opened_at_a_place)
{
	m_system->files["C:\\here\\a"] = "0123456789";
	OXTAutoStringRef t_path;
	Give("a", t_path);

	IO_handle t_file = OXTS_open(*t_path, kOXTOpenFileModeRead, True, False, 4);
	ASSERT_NE(nullptr, t_file);
	EXPECT_EQ(4, OXTS_tell(t_file));
	char t_bytes[4];
	EXPECT_EQ(IO_NORMAL, OXTS_readfixed(t_bytes, 2, t_file));
	EXPECT_EQ("45", std::string(t_bytes, 2));
	uint32_t t_read = 0;
	EXPECT_EQ(IO_NORMAL, OXTS_readall(t_bytes, 4, t_file, t_read));
	EXPECT_EQ("6789", std::string(t_bytes, t_read));
	EXPECT_TRUE(OXTS_eof(t_file));
	EXPECT_EQ(IO_EOF, OXTS_readall(t_bytes, 4, t_file, t_read));
	EXPECT_EQ(0u, t_read);
	EXPECT_EQ(IO_ERROR, OXTS_readfixed(t_bytes, 1, t_file));

	// Scripts that are stopped read nothing more
	EXPECT_EQ(IO_NORMAL, OXTS_seek_set(t_file, 0));
	OXTEngineAbortScripts();
	EXPECT_EQ(IO_ERROR, OXTS_readfixed(t_bytes, 1, t_file));
	EXPECT_EQ(IO_ERROR, OXTS_readall(t_bytes, 1, t_file, t_read));
	OXTEngineEndAbort();
	EXPECT_EQ(IO_NORMAL, OXTS_readfixed(t_bytes, 1, t_file));
	EXPECT_EQ('0', t_bytes[0]);
	OXTS_close(t_file);

	// One that is opened to append to is at its end, whatever place it is told
	t_file = OXTS_open(*t_path, kOXTOpenFileModeAppend, False, False, 4);
	ASSERT_NE(nullptr, t_file);
	EXPECT_EQ(10, OXTS_tell(t_file));
	EXPECT_EQ(IO_NORMAL, OXTS_write("ab", 1, 2, t_file));
	OXTS_close(t_file);
	EXPECT_EQ("0123456789ab", m_system->files["C:\\here\\a"]);

	m_system->no_paths = true;
	EXPECT_EQ(nullptr, OXTS_open(*t_path, kOXTOpenFileModeRead, True, False, 0));
}

TEST_F(system_files, what_is_written_into_a_file)
{
	OXTAutoStringRef t_path;
	Give("a", t_path);
	IO_handle t_file = OXTS_open(*t_path, kOXTOpenFileModeWrite, False, False, 0);
	ASSERT_NE(nullptr, t_file);
	EXPECT_EQ(IO_NORMAL, OXTS_write("0123456789", 2, 5, t_file));
	EXPECT_EQ(IO_NORMAL, OXTS_writeat("ab", 2, 3, t_file));
	EXPECT_EQ(10, OXTS_tell(t_file));
	EXPECT_EQ(IO_NORMAL, OXTS_seek_cur(t_file, -2));
	EXPECT_EQ(IO_NORMAL, OXTS_trunc(t_file));
	EXPECT_EQ(8, OXTS_fsize(t_file));
	EXPECT_EQ(IO_ERROR, OXTS_seek_cur(t_file, -20));
	EXPECT_EQ(IO_NORMAL, OXTS_seek_end(t_file, -1));
	EXPECT_EQ(7, OXTS_tell(t_file));
	m_system->room = 0;
	EXPECT_EQ(IO_ERROR, OXTS_write("x", 1, 1, t_file));
	OXTS_close(t_file);
	EXPECT_EQ("012ab567", m_system->files["C:\\here\\a"]);
}

////////////////////////////////////////////////////////////////////////////////

// (sockets go by it)
TEST_F(system_files, the_time_that_was_given_last)
{
	m_system->now = 5;
	EXPECT_EQ(5, OXTS_time());
	m_system->now = 7.5;
	EXPECT_EQ(5, OXTS_lasttime());
	EXPECT_EQ(7.5, OXTS_time());
	EXPECT_EQ(7.5, OXTS_lasttime());
}

// What is written into memory, such as a picture that is exported into a variable

class MemoryFile : public OXTMemoryFileHandle
{
public:
	size_t Room(void) const
	{
		return m_capacity;
	}
};

TEST(memory_file, makes_room_in_few_steps)
{
	const size_t kPieces = 40000;
	const size_t kPieceSize = 1000;

	MemoryFile *t_file = new MemoryFile;
	char t_piece[kPieceSize];
	size_t t_room = 0;
	int t_steps = 0;
	for (size_t i = 0; i < kPieces; i++)
	{
		memset(t_piece, char(i % 251), kPieceSize);
		ASSERT_TRUE(t_file->Write(t_piece, kPieceSize));
		if (t_file->Room() != t_room)
			t_steps++;
		t_room = t_file->Room();
		ASSERT_GE(t_room, (i + 1) * kPieceSize);
	}
	EXPECT_LT(t_steps, 40);
	EXPECT_LE(t_room, kPieces * kPieceSize / 2 * 3 + 4096);

	void *t_bytes = nullptr;
	size_t t_size = 0;
	ASSERT_TRUE(t_file->TakeBuffer(t_bytes, t_size));
	EXPECT_EQ(kPieces * kPieceSize, t_size);
	size_t t_wrong = 0;
	for (size_t i = 0; i < t_size; i++)
		if (static_cast<char *>(t_bytes)[i] != char(i / kPieceSize % 251))
			t_wrong++;
	EXPECT_EQ(0u, t_wrong);

	free(t_bytes);
	t_file->Close();
}

TEST(memory_file, is_written_over_and_cut_off)
{
	MemoryFile *t_file = new MemoryFile;
	std::string t_text(10000, 'a');
	ASSERT_TRUE(t_file->Write(t_text.data(), (uint32_t)t_text.size()));
	ASSERT_TRUE(t_file->Seek(9000, kOXTSystemFileSeekSet));
	t_text.assign(20000, 'b');
	ASSERT_TRUE(t_file->Write(t_text.data(), (uint32_t)t_text.size()));
	EXPECT_EQ(29000u, t_file->GetFileSize());
	ASSERT_TRUE(t_file->Seek(5000, kOXTSystemFileSeekSet));
	ASSERT_TRUE(t_file->Write("c", 1));
	EXPECT_EQ(29000u, t_file->GetFileSize());
	ASSERT_TRUE(t_file->Seek(9001, kOXTSystemFileSeekSet));
	ASSERT_TRUE(t_file->Truncate());

	void *t_bytes = nullptr;
	size_t t_size = 0;
	ASSERT_TRUE(t_file->TakeBuffer(t_bytes, t_size));
	EXPECT_EQ(std::string(5000, 'a') + "c" + std::string(3999, 'a') + "b",
			  std::string(static_cast<char *>(t_bytes), t_size));

	free(t_bytes);
	t_file->Close();
}
