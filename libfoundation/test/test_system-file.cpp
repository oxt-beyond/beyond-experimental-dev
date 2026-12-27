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

// Files and folders as LiveCode Builder's com.livecode.file has them, and streams
// of files. All of it happens in a folder that each test makes and deletes.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"
#include "foundation-system.h"

#include <stdio.h>

#include <set>
#include <string>

#if !defined(__WINDOWS__)
#include <sys/stat.h>
#include <unistd.h>
#endif

typedef std::string Bytes;

static MCStringRef Text(const Bytes& p_utf8)
{
	MCStringRef t_text = nullptr;
	EXPECT_TRUE(MCStringCreateWithBytes(reinterpret_cast<const byte_t *>(p_utf8.data()), uindex_t(p_utf8.size()), kMCStringEncodingUTF8, false, t_text));
	return t_text;
}

static Bytes Utf8(MCStringRef p_text)
{
	MCAutoStringRefAsUTF8String t_utf8;
	EXPECT_TRUE(t_utf8.Lock(p_text));
	return Bytes(*t_utf8, t_utf8.Size());
}

// What went wrong, as the name of the error, and "none"
static Bytes Error()
{
	MCAutoErrorRef t_error;
	if (!MCErrorCatch(&t_error))
		return "none";
	EXPECT_FALSE(MCStringIsEmpty(MCErrorGetMessage(*t_error)));
	return Utf8(MCNameGetString(MCNamedTypeInfoGetName(MCValueGetTypeInfo(*t_error))));
}

static const char kIOError[] = "livecode.lang.FileIOError";
static const char kPathError[] = "livecode.lang.InvalidFilenameError";

class Folder
{
public:
	Folder()
	{
		MCAutoStringRef t_current;
		EXPECT_TRUE(MCSFileGetCurrentDirectory(&t_current));
		do
			m_path = Utf8(*t_current) + "/_test-files-" + std::to_string(++s_number);
		while (Make("") != "none");
	}

	~Folder()
	{
		for (const Bytes& t_name : Entries())
			if (DeleteFile(t_name) != "none")
				EXPECT_EQ(DeleteFolder(t_name), "none") << t_name;
		EXPECT_EQ(DeleteFolder(""), "none");
	}

	Bytes Path(const Bytes& p_name) const
	{
		return p_name.empty() ? m_path : m_path + "/" + p_name;
	}

	Bytes Make(const Bytes& p_name) { return With(MCSFileCreateDirectory, p_name); }
	Bytes DeleteFile(const Bytes& p_name) { return With(MCSFileDelete, p_name); }
	Bytes DeleteFolder(const Bytes& p_name) { return With(MCSFileDeleteDirectory, p_name); }

	Bytes Write(const Bytes& p_name, const Bytes& p_bytes)
	{
		MCAutoStringRef t_path;
		MCAutoDataRef t_data;
		t_path.Give(Text(Path(p_name)));
		EXPECT_TRUE(MCDataCreateWithBytes(reinterpret_cast<const byte_t *>(p_bytes.data()), uindex_t(p_bytes.size()), &t_data));
		return MCSFileSetContents(*t_path, *t_data) ? "none" : Error();
	}

	// What is in it, or the error
	Bytes Read(const Bytes& p_name)
	{
		MCAutoStringRef t_path;
		MCAutoDataRef t_data;
		t_path.Give(Text(Path(p_name)));
		if (!MCSFileGetContents(*t_path, &t_data))
			return Error();
		return Bytes(reinterpret_cast<const char *>(MCDataGetBytePtr(*t_data)), MCDataGetLength(*t_data));
	}

	std::set<Bytes> Entries()
	{
		MCAutoStringRef t_path;
		MCAutoProperListRef t_list;
		std::set<Bytes> t_names;
		t_path.Give(Text(m_path));
		EXPECT_TRUE(MCSFileGetDirectoryEntries(*t_path, &t_list));
		for (uindex_t i = 0; i < MCProperListGetLength(*t_list); i++)
			EXPECT_TRUE(t_names.insert(Utf8(static_cast<MCStringRef>(MCProperListFetchElementAtIndex(*t_list, i)))).second);
		return t_names;
	}

	MCSFileType Type(const Bytes& p_name, bool p_follow = true)
	{
		MCAutoStringRef t_path;
		MCSFileType t_type = MCSFileType(0);
		t_path.Give(Text(Path(p_name)));
		if (!MCSFileGetType(*t_path, p_follow, t_type))
			EXPECT_EQ(Error(), kIOError);
		return t_type;
	}

	bool Open(const Bytes& p_name, intenum_t p_mode, MCStreamRef& r_stream)
	{
		MCAutoStringRef t_path;
		t_path.Give(Text(Path(p_name)));
		return MCSFileCreateStream(*t_path, p_mode, r_stream);
	}

private:
	Bytes With(bool (*p_do)(MCStringRef), const Bytes& p_name)
	{
		MCAutoStringRef t_path;
		t_path.Give(Text(Path(p_name)));
		return p_do(*t_path) ? "none" : Error();
	}

	Bytes m_path;
	static int s_number;
};

int Folder::s_number;

////////////////////////////////////////////////////////////////////////////////

TEST(system_file, contents)
{
	Folder t_folder;
	Bytes t_bytes;
	for (int i = 0; i < 100003; i++)
		t_bytes.push_back(char(i * 7 + i / 256));
	for (size_t t_length : { 0, 1, 2, 4095, 4096, 4097, 100003, 3, 0 })
	{
		ASSERT_EQ(t_folder.Write("file", t_bytes.substr(0, t_length)), "none") << t_length;
		ASSERT_TRUE(t_folder.Read("file") == t_bytes.substr(0, t_length)) << t_length;
		// nothing else is left there
		ASSERT_EQ(t_folder.Entries(), std::set<Bytes>({ "file" })) << t_length;
	}
	EXPECT_EQ(t_folder.Type("file"), kMCSFileTypeRegular);

	EXPECT_EQ(t_folder.Read("no such file"), kIOError);
	EXPECT_EQ(t_folder.Read(""), kIOError);
	EXPECT_EQ(t_folder.Write("no such folder/file", "abc"), kIOError);
	EXPECT_EQ(t_folder.Make("folder"), "none");
	EXPECT_EQ(t_folder.Write("folder", "abc"), kIOError);
	EXPECT_EQ(t_folder.Entries(), std::set<Bytes>({ "file", "folder" }));
	EXPECT_EQ(t_folder.Entries().size(), 2u);
}

TEST(system_file, folders)
{
	Folder t_folder;
	EXPECT_EQ(t_folder.Entries().size(), 0u);

	std::set<Bytes> t_names;
	for (int i = 0; i < 300; i++)
	{
		Bytes t_name = "a file with a name that is somewhat longer " + std::to_string(i);
		ASSERT_EQ(t_folder.Write(t_name, "x"), "none");
		t_names.insert(t_name);
	}
	EXPECT_EQ(t_folder.Entries(), t_names);
	EXPECT_EQ(t_folder.DeleteFolder(""), kIOError);

	EXPECT_EQ(t_folder.Make("in it"), "none");
	EXPECT_EQ(t_folder.Make("in it"), kIOError);
	EXPECT_EQ(t_folder.Make("not there/in it"), kIOError);
	EXPECT_EQ(t_folder.Type("in it"), kMCSFileTypeDirectory);
	EXPECT_EQ(t_folder.DeleteFolder("in it"), "none");
	EXPECT_EQ(t_folder.DeleteFolder("in it"), kIOError);
	EXPECT_EQ(t_folder.DeleteFile("in it"), kIOError);
	EXPECT_EQ(int(t_folder.Type("in it")), 0);
	EXPECT_EQ(t_folder.Entries(), t_names);
}

TEST(system_file, names_that_are_none)
{
	MCAutoDataRef t_data;
	MCAutoProperListRef t_list;
	const unichar_t t_chars[] = { 'a', 0, 'b' };
	MCAutoStringRef t_with_null;
	ASSERT_TRUE(MCStringCreateWithChars(t_chars, 3, &t_with_null));
	MCSFileType t_type;
	for (MCStringRef t_path : { MCStringRef(kMCEmptyString), *t_with_null })
	{
		EXPECT_FALSE(MCSFileGetContents(t_path, &t_data));
		EXPECT_EQ(Error(), kPathError);
		EXPECT_FALSE(MCSFileSetContents(t_path, kMCEmptyData));
		EXPECT_EQ(Error(), kPathError);
		EXPECT_FALSE(MCSFileDelete(t_path));
		EXPECT_EQ(Error(), kPathError);
		EXPECT_FALSE(MCSFileCreateDirectory(t_path));
		EXPECT_EQ(Error(), kPathError);
		EXPECT_FALSE(MCSFileDeleteDirectory(t_path));
		EXPECT_EQ(Error(), kPathError);
		EXPECT_FALSE(MCSFileGetDirectoryEntries(t_path, &t_list));
		EXPECT_EQ(Error(), kPathError);
		EXPECT_FALSE(MCSFileGetType(t_path, true, t_type));
		EXPECT_EQ(Error(), kPathError);
	}

	MCAutoStringRef t_current;
	ASSERT_TRUE(MCSFileGetCurrentDirectory(&t_current));
	EXPECT_TRUE(MCSFilePathIsAbsolute(*t_current));
	EXPECT_FALSE(MCSFilePathIsAbsolute(MCSTR("a/b")));
	EXPECT_EQ(Error(), "none");
}

////////////////////////////////////////////////////////////////////////////////

// Reading went to the end of the file first, so there was never anything there.
TEST(system_file, streams)
{
	Folder t_folder;
	ASSERT_EQ(t_folder.Write("file", "0123456789"), "none");
	char t_bytes[8] = {};
	filepos_t t_position;
	{
		MCAutoValueRefBase<MCStreamRef> t_stream;
		ASSERT_TRUE(t_folder.Open("file", kMCSFileOpenModeRead, &t_stream));
		ASSERT_TRUE(MCStreamRead(*t_stream, t_bytes, 3));
		EXPECT_EQ(Bytes(t_bytes, 3), "012");
		ASSERT_TRUE(MCStreamRead(*t_stream, t_bytes, 1));
		EXPECT_EQ(t_bytes[0], '3');
		ASSERT_TRUE(MCStreamTell(*t_stream, t_position));
		EXPECT_EQ(t_position, 4);
		ASSERT_TRUE(MCStreamSeek(*t_stream, 8));
		ASSERT_TRUE(MCStreamRead(*t_stream, t_bytes, 2));
		EXPECT_EQ(Bytes(t_bytes, 2), "89");
		// at the end there is an error, and the buffer stays as it was
		EXPECT_FALSE(MCStreamRead(*t_stream, t_bytes, 1));
		EXPECT_EQ(Error(), "com.livecode.stream.EndOfFileError");
		ASSERT_TRUE(MCStreamSeek(*t_stream, 9));
		EXPECT_FALSE(MCStreamRead(*t_stream, t_bytes, 2));
		EXPECT_EQ(Error(), "com.livecode.stream.EndOfFileError");
		EXPECT_EQ(Bytes(t_bytes, 2), "89");
		EXPECT_FALSE(MCStreamSeek(*t_stream, -1));
		EXPECT_EQ(Error(), "com.livecode.stream.IOError");
	}
	{
		// what is written goes to the end, wherever it is
		MCAutoValueRefBase<MCStreamRef> t_stream;
		ASSERT_TRUE(t_folder.Open("file", kMCSFileOpenModeUpdate, &t_stream));
		ASSERT_TRUE(MCStreamRead(*t_stream, t_bytes, 2));
		ASSERT_TRUE(MCStreamWrite(*t_stream, "abc", 3));
		ASSERT_TRUE(MCStreamSeek(*t_stream, 11));
		ASSERT_TRUE(MCStreamRead(*t_stream, t_bytes, 1));
		EXPECT_EQ(t_bytes[0], 'b');
		ASSERT_TRUE(MCStreamWrite(*t_stream, "d", 1));
	}
	EXPECT_EQ(t_folder.Read("file"), "0123456789abcd");
	{
		MCAutoValueRefBase<MCStreamRef> t_stream;
		ASSERT_TRUE(t_folder.Open("file", kMCSFileOpenModeWrite | kMCSFileOpenModeAppend, &t_stream));
		ASSERT_TRUE(MCStreamWrite(*t_stream, "e", 1));
	}
	EXPECT_EQ(t_folder.Read("file"), "0123456789abcde");
	{
		MCAutoValueRefBase<MCStreamRef> t_stream;
		ASSERT_TRUE(t_folder.Open("file", kMCSFileOpenModeWrite, &t_stream));
		ASSERT_TRUE(MCStreamWrite(*t_stream, "new", 3));
	}
	EXPECT_EQ(t_folder.Read("file"), "new");

	MCAutoValueRefBase<MCStreamRef> t_none, t_new;
	EXPECT_FALSE(t_folder.Open("file", kMCSFileOpenModeWrite | kMCSFileOpenModeCreate, &t_none));
	EXPECT_EQ(Error(), kIOError);
	EXPECT_FALSE(t_folder.Open("other", kMCSFileOpenModeRead, &t_none));
	EXPECT_EQ(Error(), kIOError);
	EXPECT_FALSE(t_folder.Open("file", 0, &t_none));
	EXPECT_EQ(Error(), kIOError);
	EXPECT_TRUE(t_folder.Open("other", kMCSFileOpenModeWrite | kMCSFileOpenModeCreate, &t_new));
}

////////////////////////////////////////////////////////////////////////////////

#if !defined(__WINDOWS__)

TEST(system_file, links_and_permissions)
{
	Folder t_folder;
	ASSERT_EQ(t_folder.Write("file", "abc"), "none");
	ASSERT_EQ(0, symlink("file", t_folder.Path("link").c_str()));
	ASSERT_EQ(0, symlink("nothing", t_folder.Path("broken").c_str()));
	EXPECT_EQ(t_folder.Type("link"), kMCSFileTypeRegular);
	EXPECT_EQ(t_folder.Type("link", false), kMCSFileTypeSymbolicLink);
	EXPECT_EQ(int(t_folder.Type("broken")), 0);
	EXPECT_EQ(t_folder.Type("broken", false), kMCSFileTypeSymbolicLink);
	EXPECT_EQ(t_folder.Read("link"), "abc");

	// a new file is one that the others can read, as any program's are
	mode_t t_umask = umask(022);
	EXPECT_EQ(t_folder.Write("file", "def"), "none");
	EXPECT_EQ(umask(t_umask), mode_t(022));
	struct stat t_stat;
	ASSERT_EQ(0, stat(t_folder.Path("file").c_str(), &t_stat));
	EXPECT_EQ(t_stat.st_mode & 0777, mode_t(0644));
}

TEST(system_file, what_has_no_size)
{
	MCAutoDataRef t_data;
	ASSERT_TRUE(MCSFileGetContents(MCSTR("/dev/null"), &t_data));
	EXPECT_EQ(MCDataGetLength(*t_data), 0u);

	// more than one buffer full comes through a pipe
	int t_pipe[2];
	ASSERT_EQ(0, pipe(t_pipe));
	Bytes t_bytes(9001, 'x');
	ASSERT_EQ(ssize_t(t_bytes.size()), write(t_pipe[1], t_bytes.data(), t_bytes.size()));
	close(t_pipe[1]);
	MCAutoStringRef t_path;
	MCAutoDataRef t_from_pipe;
	t_path.Give(Text("/dev/fd/" + std::to_string(t_pipe[0])));
	ASSERT_TRUE(MCSFileGetContents(*t_path, &t_from_pipe)) << Error();
	EXPECT_EQ(Bytes(reinterpret_cast<const char *>(MCDataGetBytePtr(*t_from_pipe)), MCDataGetLength(*t_from_pipe)), t_bytes);
	close(t_pipe[0]);
}

#endif

#if defined(__LINUX__)

// Data can't hold 4 gigabytes. It was what is left when they are taken off. (The
// file has a size, and nothing in it.)
TEST(system_file, too_large_a_file)
{
	Folder t_folder;
	ASSERT_EQ(t_folder.Write("file", "abc"), "none");
	if (truncate64(t_folder.Path("file").c_str(), (off64_t(1) << 32) + 5) != 0)
		return;
	EXPECT_EQ(t_folder.Read("file"), kIOError);
}

#endif

#if defined(__WINDOWS__)

// A device can have no size to ask for
TEST(system_file, what_has_no_size)
{
	for (const char *t_name : { "NUL", "CON", "\\\\.\\NUL" })
	{
		MCAutoStringRef t_path;
		MCAutoDataRef t_data;
		t_path.Give(Text(t_name));
		if (MCSFileGetContents(*t_path, &t_data))
			EXPECT_EQ(MCDataGetLength(*t_data), 0u) << t_name;
		else
			EXPECT_NE(Error(), "none") << t_name;
	}
}

#endif

////////////////////////////////////////////////////////////////////////////////

TEST(system_error, describes_the_code_it_is_given)
{
	MCSErrorReset();
	EXPECT_EQ(MCSErrorGetCode(), 0u);
	// (2 is a file that is not there, and 5 something else, on each of them)
	MCAutoStringRef t_missing, t_other;
	ASSERT_TRUE(MCSErrorGetDescription(2, &t_missing));
	ASSERT_TRUE(MCSErrorGetDescription(5, &t_other));
	EXPECT_FALSE(MCStringIsEmpty(*t_missing));
	EXPECT_FALSE(MCStringIsEmpty(*t_other));
	EXPECT_FALSE(MCStringIsEqualTo(*t_missing, *t_other, kMCStringOptionCompareExact));
}

TEST(system_commandline, keeps_what_it_is_given)
{
	MCAutoStringRef t_name, t_filename;
	MCAutoProperListRef t_arguments;
	ASSERT_TRUE(MCSCommandLineGetName(&t_name));
	ASSERT_TRUE(MCSCommandLineGetFilename(&t_filename));
	ASSERT_TRUE(MCSCommandLineGetArguments(&t_arguments));

	const char *t_words[] = { "program", "one", "", "two words", "caf\xc3\xa9" };
	for (uindex_t t_count : { 5, 1, 0, 3 })
	{
		MCAutoStringRef t_new_name;
		MCAutoProperListRef t_new_arguments;
		ASSERT_TRUE(MCSCommandLineCapture(t_count, t_words));
		ASSERT_TRUE(MCSCommandLineGetName(&t_new_name));
		EXPECT_EQ(Utf8(*t_new_name), t_count == 0 ? "" : "program");
		ASSERT_TRUE(MCSCommandLineGetArguments(&t_new_arguments));
		ASSERT_EQ(MCProperListGetLength(*t_new_arguments), t_count < 2 ? 0 : t_count - 1);
		// (Linux reads a letter with an accent as the locale has it)
		for (uindex_t i = 1; i < MCMin(t_count, uindex_t(4)); i++)
			EXPECT_EQ(Utf8(static_cast<MCStringRef>(MCProperListFetchElementAtIndex(*t_new_arguments, i - 1))), t_words[i]);
	}

	ASSERT_TRUE(MCSCommandLineSetFilename(MCSTR("a/file")));
	MCAutoStringRef t_new_filename;
	ASSERT_TRUE(MCSCommandLineGetFilename(&t_new_filename));
	EXPECT_EQ(Utf8(*t_new_filename), "a/file");

	ASSERT_TRUE(MCSCommandLineSetName(*t_name));
	ASSERT_TRUE(MCSCommandLineSetFilename(*t_filename));
	ASSERT_TRUE(MCSCommandLineSetArguments(*t_arguments));
}
