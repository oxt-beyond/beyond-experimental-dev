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

// OXT-Beyond: how the Windows engine starts a program and reads what it writes
// (dskw32program.h).
//
// Nothing of the engine is used here, so this can be built by itself, for
// example on Linux with MinGW (it runs there with Wine):
//   x86_64-w64-mingw32-g++ -std=c++17 -DWINVER=0x0601 -D_WIN32_WINNT=0x0601
//     -static -iquote engine/src -Ilibcpptest/googletest/googletest/include
//     -Ilibcpptest/googletest/googletest engine/test/test_windows_program.cpp
//     engine/src/dskw32program.cpp engine/src/processoutput.cpp
//     libcpptest/googletest/googletest/src/gtest-all.cc
//     libcpptest/googletest/googletest/src/gtest_main.cc

#include "gtest/gtest.h"

#if defined(_WIN32)

#include <string>
#include <vector>

#include "dskw32program.h"

namespace
{

// Starts "cmd.exe /C <command>"
bool StartCommand(const wchar_t *p_command, MCWindowsProgram& r_program)
{
	std::wstring t_line = std::wstring(L"cmd.exe /C ") + p_command;
	std::vector<wchar_t> t_changed(t_line.begin(), t_line.end());
	t_changed.push_back(L'\0');
	return MCWindowsStartProgram(t_changed.data(), true, r_program);
}

// The exit code, or -1000 when it goes on for 10 seconds (it is ended then)
int WaitFor(const MCWindowsProgram& p_program)
{
	DWORD t_code = 0;
	if (WaitForSingleObject(p_program.process.Get(), 10000) != WAIT_OBJECT_0)
	{
		TerminateProcess(p_program.process.Get(), 0);
		return -1000;
	}
	EXPECT_TRUE(GetExitCodeProcess(p_program.process.Get(), &t_code));
	return int(t_code);
}

// Whether the reader has read all within the time
bool IsDoneWithin(const MCWindowsOutputReader& p_reader, DWORD p_milliseconds)
{
	DWORD t_start = GetTickCount();
	while (!p_reader.IsDone())
	{
		if (GetTickCount() - t_start >= p_milliseconds)
			return false;
		Sleep(1);
	}
	return true;
}

std::string BytesOf(MCWindowsOutputReader& p_reader)
{
	return std::string(p_reader.GetOutput().GetBytes(), p_reader.GetOutput().GetLength());
}

// What the command writes. Its exit code is in r_code.
std::string OutputOf(const wchar_t *p_command, int& r_code)
{
	MCWindowsProgram t_program;
	r_code = -1;
	EXPECT_TRUE(StartCommand(p_command, t_program));
	t_program.input.Close();
	MCWindowsOutputReader t_reader;
	EXPECT_TRUE(t_reader.Start(t_program, nullptr));
	EXPECT_TRUE(IsDoneWithin(t_reader, 20000));
	t_reader.Stop();
	r_code = WaitFor(t_program);
	return BytesOf(t_reader);
}

DWORD CountHandles(void)
{
	DWORD t_count = 0;
	GetProcessHandleCount(GetCurrentProcess(), &t_count);
	return t_count;
}

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST(windowsprogram, handleIsClosedAtTheEnd)
{
	HANDLE t_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	DWORD t_flags;
	{
		MCWindowsHandle t_handle;
		EXPECT_EQ(t_handle.Get(), HANDLE(NULL));
		t_handle.Set(t_event);
		EXPECT_EQ(t_handle.Get(), t_event);
		EXPECT_TRUE(GetHandleInformation(t_event, &t_flags));
		SetLastError(1234);
	}
	EXPECT_EQ(GetLastError(), 1234u);
	EXPECT_FALSE(GetHandleInformation(t_event, &t_flags));
}

TEST(windowsprogram, handleThatIsTaken)
{
	HANDLE t_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	{
		MCWindowsHandle t_handle;
		t_handle.Set(t_event);
		EXPECT_EQ(t_handle.Take(), t_event);
		EXPECT_EQ(t_handle.Get(), HANDLE(NULL));
		EXPECT_EQ(t_handle.Take(), HANDLE(NULL));
	}
	DWORD t_flags;
	EXPECT_TRUE(GetHandleInformation(t_event, &t_flags));
	CloseHandle(t_event);
}

TEST(windowsprogram, outputAndExitCode)
{
	int t_code;
	EXPECT_EQ(OutputOf(L"echo hello& echo there& exit 7", t_code), "hello\r\nthere\r\n");
	EXPECT_EQ(t_code, 7);
	EXPECT_EQ(OutputOf(L"exit 0", t_code), "");
	EXPECT_EQ(t_code, 0);
}

TEST(windowsprogram, errorsAreOutputToo)
{
	int t_code;
	EXPECT_EQ(OutputOf(L"echo out& echo err>&2", t_code), "out\r\nerr\r\n");
	EXPECT_EQ(t_code, 0);
}

// (much more than the pipe holds)
TEST(windowsprogram, muchOutput)
{
	int t_code;
	std::string t_output = OutputOf(L"for /L %i in (1,1,20000) do @echo line %i", t_code);
	EXPECT_EQ(t_code, 0);

	std::string t_expected;
	for (int i = 1; i <= 20000; i++)
		t_expected += "line " + std::to_string(i) + "\r\n";
	EXPECT_EQ(t_output.size(), t_expected.size());
	EXPECT_TRUE(t_output == t_expected);
}

TEST(windowsprogram, programThatIsNotThere)
{
	wchar_t t_line[] = L"no-such-program-here.exe with arguments";
	MCWindowsProgram t_program;
	SetLastError(0);
	EXPECT_FALSE(MCWindowsStartProgram(t_line, true, t_program));
	EXPECT_EQ(GetLastError(), DWORD(ERROR_FILE_NOT_FOUND));
	EXPECT_EQ(t_program.process.Get(), HANDLE(NULL));
}

TEST(windowsprogram, input)
{
	// (findstr gives each line that has an "o" in it)
	MCWindowsProgram t_program;
	ASSERT_TRUE(StartCommand(L"findstr o", t_program));
	MCWindowsOutputReader t_reader;
	ASSERT_TRUE(t_reader.Start(t_program, nullptr));

	DWORD t_written = 0;
	EXPECT_TRUE(WriteFile(t_program.input.Get(), "one\r\nthree\r\ntwo\r\n", 17, &t_written, NULL));
	EXPECT_EQ(t_written, 17u);
	EXPECT_FALSE(IsDoneWithin(t_reader, 300));
	t_program.input.Close();
	EXPECT_TRUE(IsDoneWithin(t_reader, 10000));
	t_reader.Stop();
	std::string t_output = BytesOf(t_reader);
	EXPECT_NE(t_output.find("one"), std::string::npos);
	EXPECT_NE(t_output.find("two"), std::string::npos);
	EXPECT_EQ(t_output.find("three"), std::string::npos);
	EXPECT_EQ(WaitFor(t_program), 0);
}

// A program ends when its input does. It would not if a program that was
// started later had got the engine's end of that too.
TEST(windowsprogram, pipesAreNotInherited)
{
	MCWindowsProgram t_first, t_second;
	ASSERT_TRUE(StartCommand(L"findstr o", t_first));
	ASSERT_TRUE(StartCommand(L"findstr o", t_second));
	t_first.input.Close();
	EXPECT_EQ(WaitFor(t_first), 1);
	EXPECT_EQ(WaitForSingleObject(t_second.process.Get(), 0), DWORD(WAIT_TIMEOUT));
	t_second.input.Close();
	EXPECT_EQ(WaitFor(t_second), 1);
}

// What a command starts with "start" can run on, and has the command's output
// still. The command has ended all the same.
TEST(windowsprogram, programThatRunsOn)
{
	MCWindowsProgram t_program;
	ASSERT_TRUE(StartCommand(L"start /B ping -n 5 127.0.0.1 >&2 & echo started& exit 3", t_program));
	t_program.input.Close();
	MCWindowsOutputReader t_reader;
	DWORD t_start = GetTickCount();
	ASSERT_TRUE(t_reader.Start(t_program, nullptr));
	EXPECT_TRUE(IsDoneWithin(t_reader, 10000));
	EXPECT_LT(GetTickCount() - t_start, 3000u);
	t_reader.Stop();
	EXPECT_NE(BytesOf(t_reader).find("started\r\n"), std::string::npos);
	EXPECT_EQ(WaitFor(t_program), 3);
}

// What a program writes at its very end is not lost
TEST(windowsprogram, lastOutput)
{
	for (int i = 0; i < 25; i++)
	{
		int t_code;
		ASSERT_EQ(OutputOf(L"echo last", t_code), "last\r\n");
		ASSERT_EQ(t_code, 0);
	}
}

TEST(windowsprogram, stop)
{
	MCWindowsProgram t_program;
	ASSERT_TRUE(StartCommand(L"echo first& findstr o", t_program));
	MCWindowsOutputReader t_reader;
	ASSERT_TRUE(t_reader.Start(t_program, nullptr));
	EXPECT_FALSE(IsDoneWithin(t_reader, 500));

	DWORD t_start = GetTickCount();
	t_reader.Stop();
	EXPECT_LT(GetTickCount() - t_start, 1000u);
	EXPECT_TRUE(t_reader.IsDone());
	EXPECT_EQ(BytesOf(t_reader), "first\r\n");
	// (and again, with nothing left to stop)
	t_reader.Stop();

	EXPECT_EQ(WaitForSingleObject(t_program.process.Get(), 0), DWORD(WAIT_TIMEOUT));
	t_program.input.Close();
	EXPECT_EQ(WaitFor(t_program), 1);
}

namespace
{
std::atomic<int> s_told(0);
void Tell(void) { s_told++; }
}

TEST(windowsprogram, tellsWhenDone)
{
	s_told = 0;
	MCWindowsProgram t_program;
	ASSERT_TRUE(StartCommand(L"findstr o", t_program));
	MCWindowsOutputReader t_reader;
	ASSERT_TRUE(t_reader.Start(t_program, Tell));
	EXPECT_FALSE(IsDoneWithin(t_reader, 200));
	EXPECT_EQ(s_told, 0);
	t_program.input.Close();
	EXPECT_TRUE(IsDoneWithin(t_reader, 10000));
	t_reader.Stop();
	EXPECT_EQ(s_told, 1);
	WaitFor(t_program);
}

// A reader that goes away before the program has ended takes its thread along
TEST(windowsprogram, readerThatGoesAway)
{
	s_told = 0;
	MCWindowsProgram t_program;
	ASSERT_TRUE(StartCommand(L"findstr o", t_program));
	{
		MCWindowsOutputReader t_reader;
		ASSERT_TRUE(t_reader.Start(t_program, Tell));
		EXPECT_FALSE(IsDoneWithin(t_reader, 100));
	}
	EXPECT_EQ(s_told, 1);
	t_program.input.Close();
	EXPECT_EQ(WaitFor(t_program), 1);
}

// (The engine once kept a handle for each program that it had started)
TEST(windowsprogram, noHandleIsKept)
{
	int t_code;
	OutputOf(L"exit 0", t_code);
	DWORD t_before = CountHandles();
	for (int i = 0; i < 20; i++)
	{
		OutputOf(L"exit 0", t_code);

		wchar_t t_line[] = L"no-such-program-here.exe";
		MCWindowsProgram t_program;
		EXPECT_FALSE(MCWindowsStartProgram(t_line, true, t_program));
	}
	// (Windows opens and closes some of its own now and then)
	EXPECT_LT(CountHandles(), t_before + 10);
}

#endif
