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

// OXT-Beyond: macOS' newer calls for other programs, their languages and the
// files of Apple events (dskmacprograms.h) give what those of Carbon gave, which
// the engine called before. Each test asks both.
//
// Nothing of the engine is used here, so this can be built by itself:
//   clang++ -std=c++17 -w -D_MACOSX -iquote engine/src
//     -Ilibcpptest/googletest/googletest/include
//     -Ilibcpptest/googletest/googletest engine/test/test_mac_programs.cpp
//     engine/src/dskmacprograms.mm
//     libcpptest/googletest/googletest/src/gtest-all.cc
//     libcpptest/googletest/googletest/src/gtest_main.cc
//     -framework Carbon -framework Cocoa -framework OSAKit

#include "gtest/gtest.h"

#ifdef _MACOSX

#include <Carbon/Carbon.h>
#include <errno.h>

#include <functional>
#include <string>
#include <vector>

#include <libproc.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "dskmacprograms.h"

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace
{

////////////////////////////////////////////////////////////////////////////////
// What Carbon gives, as the engine asked it

std::string PathOfRef(const FSRef& p_ref)
{
	UInt8 t_path[PATH_MAX];
	return FSRefMakePath(&p_ref, t_path, sizeof(t_path)) == noErr ? (const char *)t_path : "";
}

OSStatus CarbonRef(const std::string& p_path, FSRef& r_ref)
{
	memset(&r_ref, 0, sizeof(r_ref));
	return FSPathMakeRef((const UInt8 *)p_path.c_str(), &r_ref, NULL);
}

OSStatus CarbonOpenApp(const std::string& p_app, pid_t& r_pid)
{
	FSRef t_app;
	CarbonRef(p_app, t_app);

	LaunchParamBlockRec t_launch;
	memset(&t_launch, 0, sizeof(t_launch));
	t_launch.launchBlockID = extendedBlock;
	t_launch.launchEPBLength = extendedBlockLen;
	t_launch.launchControlFlags = launchContinue + launchNoFileFlags;
	t_launch.launchAppRef = &t_app;
	OSStatus t_status = LaunchApplication(&t_launch);

	r_pid = -1;
	if (t_status == noErr)
		GetProcessPID(&t_launch.launchProcessSN, &r_pid);
	return t_status;
}

OSStatus CarbonOpenWithApp(const std::string& p_app, const char *p_document)
{
	FSRef t_app, t_document;
	OSStatus t_status = CarbonRef(p_app, t_app);
	if (t_status == noErr && p_document != nullptr)
		t_status = CarbonRef(p_document, t_document);
	if (t_status != noErr)
		return t_status;

	LSLaunchFSRefSpec t_launch;
	memset(&t_launch, 0, sizeof(t_launch));
	t_launch.appRef = &t_app;
	t_launch.numDocs = p_document != nullptr ? 1 : 0;
	t_launch.itemRefs = p_document != nullptr ? &t_document : NULL;
	t_launch.launchFlags = kLSLaunchDefaults;
	return LSOpenFromRefSpec(&t_launch, NULL);
}

OSStatus CarbonOpenDocument(const std::string& p_document)
{
	FSRef t_document;
	OSStatus t_status = CarbonRef(p_document, t_document);
	return t_status != noErr ? t_status : LSOpenFSRef(&t_document, NULL);
}

bool CarbonIsBackgroundProcess(void)
{
	ProcessSerialNumber t_self = { 0, kCurrentProcess };
	CFDictionaryRef t_info = ProcessInformationCopyDictionary(&t_self, kProcessDictionaryIncludeAllInformationMask);
	if (t_info == NULL)
		return false;
	CFBooleanRef t_value = (CFBooleanRef)CFDictionaryGetValue(t_info, CFSTR("LSBackgroundOnly"));
	bool t_result = t_value != NULL && CFBooleanGetValue(t_value);
	CFRelease(t_info);
	return t_result;
}

// The path of a file that an event names, or the error
std::string CarbonEventFile(const AEDescList& p_files, long p_index)
{
	AEKeyword t_keyword;
	DescType t_type;
	Size t_size;
	FSRef t_file;
	OSErr t_error = AEGetNthPtr(&p_files, p_index, typeFSRef, &t_keyword, &t_type, &t_file, sizeof(t_file), &t_size);
	return t_error == noErr ? PathOfRef(t_file) : "error " + std::to_string(t_error);
}

////////////////////////////////////////////////////////////////////////////////

std::string FullPath(const std::string& p_path)
{
	char t_path[PATH_MAX];
	return OXTMacGetFullPath(p_path.c_str(), t_path) ? t_path : "";
}

std::string EventFile(const AEDescList& p_files, long p_index)
{
	AEKeyword t_keyword;
	AEDesc t_file;
	OSErr t_error = AEGetNthDesc(&p_files, p_index, typeWildCard, &t_keyword, &t_file);
	if (t_error != noErr)
		return "error " + std::to_string(t_error);
	char t_path[PATH_MAX];
	t_error = OXTMacGetEventFile(&t_file, t_path);
	AEDisposeDesc(&t_file);
	return t_error == noErr ? t_path : "error " + std::to_string(t_error);
}

class MacPrograms: public ::testing::Test
{
protected:
	std::string m_folder;

	void SetUp(void)
	{
		// (/tmp is a link, and the engine has such paths too)
		char t_folder[] = "/tmp/oxt-programs-XXXXXX";
		ASSERT_NE(mkdtemp(t_folder), nullptr);
		m_folder = t_folder;
	}

	void TearDown(void)
	{
		// (what is still open ends with its program)
		Shell("pkill -9 -f '" + m_folder + "/'");
		Shell("chmod -R u+rwx '" + m_folder + "'");
		Shell("rm -rf '" + m_folder + "'");
	}

	static bool Shell(const std::string& p_command)
	{
		return system((p_command + " >/dev/null 2>&1").c_str()) == 0;
	}

	static void Write(const std::string& p_path, const std::string& p_text)
	{
		FILE *t_file = fopen(p_path.c_str(), "w");
		ASSERT_NE(t_file, nullptr) << p_path;
		fwrite(p_text.data(), 1, p_text.size(), t_file);
		fclose(t_file);
	}

	static std::string Read(const std::string& p_path)
	{
		std::string t_text;
		FILE *t_file = fopen(p_path.c_str(), "r");
		if (t_file != nullptr)
		{
			char t_buffer[4096];
			size_t t_read;
			while ((t_read = fread(t_buffer, 1, sizeof(t_buffer), t_file)) > 0)
				t_text.append(t_buffer, t_read);
			fclose(t_file);
		}
		return t_text;
	}

	static bool WaitFor(std::function<bool()> p_condition, double p_seconds = 20)
	{
		for(int i = 0; i < p_seconds * 20; i++)
		{
			if (p_condition())
				return true;
			usleep(50000);
		}
		return p_condition();
	}

	static void End(pid_t p_pid)
	{
		if (p_pid <= 0)
			return;
		kill(p_pid, SIGKILL);
		EXPECT_TRUE(WaitFor([=] { return OXTMacGetProcessStart(p_pid) == 0; }));
		// (the system's list of apps hears of it a little later)
		usleep(500000);
	}

	static std::string ProgramOf(pid_t p_pid)
	{
		char t_path[PROC_PIDPATHINFO_MAXSIZE];
		int t_length = proc_pidpath(p_pid, t_path, sizeof(t_path));
		return t_length > 0 ? std::string(t_path, t_length) : "";
	}

	// An app that stays open until it is told to quit, and that writes the path
	// of each document it is given into the file "got" beside it
	std::string MakeApp(const std::string& p_name)
	{
		std::string t_app = m_folder + "/" + p_name + ".app";
		Write(m_folder + "/source", "on open theFiles\n"
			"repeat with theFile in theFiles\n"
			"do shell script \"echo \" & quoted form of POSIX path of theFile & \" >> '" + m_folder + "/got'\"\n"
			"end repeat\n"
			"end open\n"
			"on run\n"
			"end run\n");
		EXPECT_TRUE(Shell("osacompile -s -o '" + t_app + "' '" + m_folder + "/source'"));
		return t_app;
	}

	// An app by hand, with p_program as what it runs
	std::string MakeBadApp(const std::string& p_name, const std::string& p_program, int p_mode, const std::string& p_keys = "")
	{
		std::string t_app = m_folder + "/" + p_name + ".app";
		mkdir(t_app.c_str(), 0755);
		mkdir((t_app + "/Contents").c_str(), 0755);
		mkdir((t_app + "/Contents/MacOS").c_str(), 0755);
		Write(t_app + "/Contents/Info.plist",
			"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
			"<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
			"<plist version=\"1.0\"><dict>"
			"<key>CFBundleExecutable</key><string>program</string>"
			"<key>CFBundleIdentifier</key><string>org.openxtalk.test." + p_name + "</string>"
			"<key>CFBundlePackageType</key><string>APPL</string>" + p_keys +
			"</dict></plist>\n");
		if (!p_program.empty())
		{
			Write(t_app + "/Contents/MacOS/program", p_program);
			chmod((t_app + "/Contents/MacOS/program").c_str(), p_mode);
		}
		return t_app;
	}
};

////////////////////////////////////////////////////////////////////////////////
// Files

TEST_F(MacPrograms, FullPathsAreLikeCarbons)
{
	std::string f = m_folder + "/";
	mkdir((f + "folder").c_str(), 0755);
	mkdir((f + "shut").c_str(), 0755);
	Write(f + "folder/inside", "x");
	Write(f + "shut/inside", "x");
	chmod((f + "shut").c_str(), 0);
	std::vector<std::string> t_paths = {
		"plain", "a:b", "caf\xC3\xA9", "cafe\xCC\x81s", "\xF0\x9F\x98\x80", "\xE6\x97\xA5\xE6\x9C\xAC %20 #1?", ".hidden", std::string(255, 'n'),
	};
	for(const std::string& t_name : t_paths)
		Write(f + t_name, "x");
	symlink("plain", (f + "link").c_str());
	symlink("link", (f + "linktolink").c_str());
	symlink("folder", (f + "folderlink").c_str());
	symlink("nothing", (f + "badlink").c_str());
	link((f + "plain").c_str(), (f + "hardlink").c_str());
	for(const char *t_name : { "PLAIN", "cafe\xCC\x81", "caf\xC3\xA9s", "link", "linktolink", "folderlink", "folderlink/inside", "folderlink/../plain",
			"badlink", "hardlink", "folder", "folder/", "folder//inside", "folder/./inside", "folder/../FOLDER/Inside", "shut", "shut/inside",
			"missing", "missing/inside", "plain/inside", "" })
		t_paths.push_back(t_name);
	for(std::string& t_path : t_paths)
		t_path = f + t_path;
	for(const char *t_path : { "/", "/tmp", "/Applications", "/Users", "/System/Volumes/Data/Users", "/System/Volumes/Data", "/Applications/Safari.app",
			"/System/Applications/Calculator.app", "/etc/hosts", "", "relative" })
		t_paths.push_back(t_path);
	t_paths.push_back(f + std::string(256, 'n'));

	int t_found = 0;
	for(const std::string& t_path : t_paths)
	{
		FSRef t_ref;
		bool t_is_there = CarbonRef(t_path, t_ref) == noErr;
		EXPECT_EQ(FullPath(t_path), t_is_there ? PathOfRef(t_ref) : "") << t_path;
		if (t_is_there)
			t_found++;
	}
	EXPECT_GT(t_found, 25);
}

////////////////////////////////////////////////////////////////////////////////
// Programs

TEST_F(MacPrograms, OpenedAppsAreLikeCarbons)
{
	std::string t_app = MakeApp("Stays");
	std::string t_link = m_folder + "/Link.app";
	symlink("Stays.app", t_link.c_str());

	// (started by one, and then found by the other)
	for(int i = 0; i < 2; i++)
	{
		pid_t t_first = -1, t_again = -1, t_other = -1, t_by_link = -1;
		if (i == 0)
		{
			EXPECT_EQ(OXTMacOpenApp(t_app.c_str(), t_first), noErr);
			EXPECT_EQ(CarbonOpenApp(t_app, t_other), noErr);
		}
		else
		{
			EXPECT_EQ(CarbonOpenApp(t_app, t_first), noErr);
			EXPECT_EQ(OXTMacOpenApp(t_app.c_str(), t_other), noErr);
		}
		EXPECT_EQ(OXTMacOpenApp(t_app.c_str(), t_again), noErr);
		EXPECT_EQ(OXTMacOpenApp(t_link.c_str(), t_by_link), noErr);
		EXPECT_GT(t_first, 0);
		EXPECT_EQ(t_other, t_first);
		EXPECT_EQ(t_again, t_first);
		EXPECT_EQ(t_by_link, t_first);
		EXPECT_EQ(ProgramOf(t_first).find("/private" + t_app + "/"), 0u) << ProgramOf(t_first);
		End(t_first);
	}
}

TEST_F(MacPrograms, AppsThatCannotBeOpenedAreLikeCarbons)
{
	std::string t_no_app = m_folder + "/NoApp.app";
	mkdir(t_no_app.c_str(), 0755);
	Write(m_folder + "/File.app", "x");
	symlink("nothing", (m_folder + "/BadLink.app").c_str());
	std::string t_app_elsewhere = MakeApp("Elsewhere");
	for(const char *t_name : { "NoEnding", "Other.bundle", "Upper.APP" })
		Shell("cp -R '" + t_app_elsewhere + "' '" + m_folder + "/" + t_name + "'");
	Shell("cp /usr/bin/true '" + m_folder + "/Tool.app'");
	symlink("/usr/bin", (m_folder + "/Folder.app").c_str());
	std::vector<std::string> t_apps = {
		m_folder + "/NoEnding", m_folder + "/Other.bundle", m_folder + "/Upper.APP", m_folder + "/Tool.app", m_folder + "/Folder.app",
		m_folder + "/Missing.app", m_folder + "/BadLink.app", m_folder + "/File.app", t_no_app, m_folder,
		MakeBadApp("NoProgram", "", 0),
		MakeBadApp("Text", "this is no program\n", 0755),
		MakeBadApp("NotExecutable", "#!/bin/sh\nsleep 5\n", 0644),
		MakeBadApp("EndsAtOnce", "#!/bin/sh\nexit 3\n", 0755),
		MakeBadApp("ForANewerMac", "#!/bin/sh\nexit 0\n", 0755, "<key>LSMinimumSystemVersion</key><string>99.0</string>"),
	};
	for(const std::string& t_app : t_apps)
	{
		pid_t t_old = -1, t_new = -1;
		OSStatus t_expected = CarbonOpenApp(t_app, t_old);
		EXPECT_EQ(OXTMacOpenApp(t_app.c_str(), t_new), t_expected) << t_app;
		// (the number is there for as long as the app runs. For one that ends at
		// once, either call may be too late for it, and then gives -1: the engine
		// has neither for scripts, and sends such an app nothing)
		if (t_app.find("/EndsAtOnce") == std::string::npos)
			EXPECT_EQ(t_new, t_old) << t_app;
		End(t_new);
		if (access(t_app.c_str(), F_OK) != 0)
			EXPECT_EQ(t_expected, errFSBadFSRef) << t_app;

		// (without waiting, and so without hearing of all that goes wrong)
		t_expected = CarbonOpenWithApp(t_app, nullptr);
		EXPECT_EQ(OXTMacOpenWithApp(t_app.c_str(), nullptr), t_expected) << t_app;
	}
}

TEST_F(MacPrograms, DocumentsAreLikeCarbons)
{
	std::string t_app = MakeApp("Opens");
	std::string t_document = m_folder + "/caf\xC3\xA9 %20 #1?.txt";
	std::string t_link = m_folder + "/link.txt";
	Write(t_document, "x");
	symlink(t_document.c_str(), t_link.c_str());

	for(const std::string& t_path : { t_document, t_link, m_folder })
	{
		std::string t_got[2];
		for(int i = 0; i < 2; i++)
		{
			unlink((m_folder + "/got").c_str());
			EXPECT_EQ(i == 0 ? CarbonOpenWithApp(t_app, t_path.c_str()) : OXTMacOpenWithApp(t_app.c_str(), t_path.c_str()), noErr) << t_path;
			EXPECT_TRUE(WaitFor([&] { t_got[i] = Read(m_folder + "/got"); return !t_got[i].empty() && t_got[i].back() == '\n'; })) << t_path;
		}
		EXPECT_EQ(t_got[1], t_got[0]) << t_path;
	}

	std::string t_missing = m_folder + "/missing.txt";
	EXPECT_EQ(OXTMacOpenWithApp(t_app.c_str(), t_missing.c_str()), CarbonOpenWithApp(t_app, t_missing.c_str()));
	EXPECT_EQ(OXTMacOpenWithApp(t_missing.c_str(), t_document.c_str()), CarbonOpenWithApp(t_missing, t_document.c_str()));
}

TEST_F(MacPrograms, DocumentsWithoutAnAppAreLikeCarbons)
{
	std::string t_unknown = m_folder + "/document.oxt-unknown-kind";
	std::string t_link = m_folder + "/link";
	Write(t_unknown, "x");
	symlink(t_unknown.c_str(), t_link.c_str());
	std::string t_app = MakeApp("Document");

	for(const std::string& t_path : { t_unknown, t_link, m_folder + "/missing", t_app })
		EXPECT_EQ(OXTMacOpenDocument(t_path.c_str()), CarbonOpenDocument(t_path)) << t_path;
	EXPECT_EQ(OXTMacOpenDocument(t_unknown.c_str()), kLSApplicationNotFoundErr);
	EXPECT_EQ(OXTMacOpenDocument(t_app.c_str()), noErr);
}

TEST_F(MacPrograms, StartOfAProcess)
{
	uint64_t t_now = (uint64_t)time(NULL) * 1000000;
	uint64_t t_self = OXTMacGetProcessStart(getpid());
	EXPECT_GT(t_self, t_now - 86400ull * 1000000);
	EXPECT_LE(t_self, t_now + 1000000);
	EXPECT_EQ(OXTMacGetProcessStart(getpid()), t_self);

	pid_t t_child = fork();
	if (t_child == 0)
	{
		for(;;)
			pause();
	}
	ASSERT_GT(t_child, 0);
	EXPECT_GT(OXTMacGetProcessStart(t_child), t_self);
	kill(t_child, SIGKILL);
	// (Who hears of its end by a signal is interrupted while it waits for that end)
	while (waitpid(t_child, NULL, 0) == -1 && errno == EINTR)
		;
	EXPECT_EQ(OXTMacGetProcessStart(t_child), 0u);

	EXPECT_EQ(OXTMacGetProcessStart(0), 0u);
	EXPECT_EQ(OXTMacGetProcessStart(-1), 0u);
}

// A standalone that starts in the background asks this, comes to the front, and
// asks again
TEST_F(MacPrograms, BackgroundProcessIsLikeCarbons)
{
	EXPECT_EQ(OXTMacIsBackgroundProcess(), CarbonIsBackgroundProcess());

	ProcessSerialNumber t_self = { 0, kCurrentProcess };
	for(ProcessApplicationTransformState t_to : { kProcessTransformToBackgroundApplication, kProcessTransformToForegroundApplication,
			kProcessTransformToUIElementApplication, kProcessTransformToForegroundApplication, kProcessTransformToBackgroundApplication })
	{
		OSStatus t_status = TransformProcessType(&t_self, t_to);
		EXPECT_EQ(OXTMacIsBackgroundProcess(), CarbonIsBackgroundProcess()) << t_to << " gave " << t_status;
	}
}

////////////////////////////////////////////////////////////////////////////////
// Languages

struct Language
{
	std::string name;
	OSType type;
};

std::vector<Language> CarbonLanguages(void)
{
	std::vector<Language> t_list;
	ComponentDescription t_wanted;
	memset(&t_wanted, 0, sizeof(t_wanted));
	t_wanted.componentType = kOSAComponentType;
	t_wanted.componentFlags = kOSASupportsCompiling;
	t_wanted.componentFlagsMask = kOSASupportsCompiling;
	Handle t_name = NewHandle(0);
	Component t_component = 0;
	while ((t_component = FindNextComponent(t_component, &t_wanted)) != NULL)
	{
		ComponentDescription t_found;
		if (GetComponentInfo(t_component, &t_found, t_name, NULL, NULL) != noErr)
			break;
		if (t_found.componentSubType == kOSAGenericScriptingComponentSubtype)
			continue;
		t_list.push_back({ std::string(*t_name + 1, (unsigned char)**t_name), t_found.componentSubType });
	}
	DisposeHandle(t_name);
	return t_list;
}

void AddLanguage(void *p_context, CFStringRef p_name, OSType p_type)
{
	char t_name[256];
	CFStringGetCString(p_name, t_name, sizeof(t_name), kCFStringEncodingMacRoman);
	((std::vector<Language> *)p_context)->push_back({ t_name, p_type });
}

std::string RunScript(ComponentInstance p_language, const std::string& p_script)
{
	AEDesc t_source;
	AECreateDesc(typeUTF8Text, p_script.data(), p_script.size(), &t_source);
	OSAID t_script = kOSANullScript, t_value = kOSANullScript;
	OSStatus t_status = OSACompile(p_language, &t_source, kOSAModeNull, &t_script);
	AEDisposeDesc(&t_source);
	if (t_status != noErr)
		return "can't be compiled: " + std::to_string(t_status);
	t_status = OSAExecute(p_language, t_script, kOSANullScript, kOSAModeNull, &t_value);
	OSADispose(p_language, t_script);
	if (t_status != noErr)
		return "can't be run: " + std::to_string(t_status);
	AEDesc t_text;
	t_status = OSADisplay(p_language, t_value, typeUTF8Text, kOSAModeNull, &t_text);
	OSADispose(p_language, t_value);
	if (t_status != noErr)
		return "can't be shown: " + std::to_string(t_status);
	std::string t_result(AEGetDescDataSize(&t_text), '\0');
	AEGetDescData(&t_text, &t_result[0], t_result.size());
	AEDisposeDesc(&t_text);
	return t_result;
}

TEST_F(MacPrograms, LanguagesAreLikeCarbons)
{
	std::vector<Language> t_old = CarbonLanguages(), t_new;
	OXTMacListScriptLanguages(AddLanguage, &t_new);
	ASSERT_EQ(t_new.size(), t_old.size());
	ASSERT_GE(t_new.size(), 2u);
	for(size_t i = 0; i < t_old.size(); i++)
	{
		EXPECT_EQ(t_new[i].name, t_old[i].name);
		EXPECT_EQ(t_new[i].type, t_old[i].type);

		ComponentInstance t_carbon = OpenDefaultComponent(kOSAComponentType, t_old[i].type);
		ComponentInstance t_ours = OXTMacGetScriptLanguage(t_new[i].type);
		ASSERT_NE(t_ours, nullptr);
		EXPECT_EQ(OXTMacGetScriptLanguage(t_new[i].type), t_ours);
		for(const char *t_script : { "1 + 1", "1 / 4", "\"caf\xC3\xA9 \xF0\x9F\x98\x80\"", "{1, \"two\", 3.5}", "[1, 'two', 3.5]", "({a: 1})", "{a:1}",
				"missing value", "this is no script (", "error \"no\" number 7", "throw new Error('no')", "", "1 +", "set x to 3\rreturn x * 2",
				"current application", "true" })
			EXPECT_EQ(RunScript(t_ours, t_script), RunScript(t_carbon, t_script)) << t_new[i].name << ": " << t_script;
		CloseComponent(t_carbon);
	}
	EXPECT_EQ(OXTMacGetScriptLanguage('none'), nullptr);
}

////////////////////////////////////////////////////////////////////////////////
// Apple events

TEST_F(MacPrograms, FilesOfEventsAreLikeCarbons)
{
	std::string f = m_folder + "/";
	mkdir((f + "folder").c_str(), 0755);
	std::vector<std::string> t_names = { "plain", "a:b", "caf\xC3\xA9", "\xF0\x9F\x98\x80", "a %20 #1?" };
	for(const std::string& t_name : t_names)
		Write(f + t_name, "x");
	symlink("plain", (f + "link").c_str());
	t_names.push_back("link");
	t_names.push_back("folder");
	t_names.push_back("missing");

	AEDescList t_files;
	AECreateList(NULL, 0, false, &t_files);
	long t_count = 0;
	for(const std::string& t_name : t_names)
	{
		std::string t_path = f + t_name;
		AEPutPtr(&t_files, 0, typeUTF8Text, t_path.data(), t_path.size());
		t_count++;

		CFURLRef t_url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)t_path.data(), t_path.size(), t_name == "folder");
		CFDataRef t_address = CFURLCreateData(NULL, t_url, kCFStringEncodingUTF8, true);
		AEPutPtr(&t_files, 0, typeFileURL, CFDataGetBytePtr(t_address), CFDataGetLength(t_address));
		t_count++;
		CFRelease(t_address);
		CFDataRef t_bookmark = CFURLCreateBookmarkData(NULL, t_url, 0, NULL, NULL, NULL);
		if (t_bookmark != NULL)
		{
			AEPutPtr(&t_files, 0, typeBookmarkData, CFDataGetBytePtr(t_bookmark), CFDataGetLength(t_bookmark));
			t_count++;
			CFRelease(t_bookmark);
		}
		CFRelease(t_url);

		FSRef t_ref;
		if (CarbonRef(t_path, t_ref) != noErr)
			continue;
		AEPutPtr(&t_files, 0, typeFSRef, &t_ref, sizeof(t_ref));
		t_count++;
		AliasHandle t_alias = NULL;
		FSNewAlias(NULL, &t_ref, &t_alias);
		HLock((Handle)t_alias);
		AEPutPtr(&t_files, 0, typeAlias, *t_alias, GetHandleSize((Handle)t_alias));
		t_count++;
		DisposeHandle((Handle)t_alias);
	}
	SInt32 t_number = 5;
	AEPutPtr(&t_files, 0, typeSInt32, &t_number, sizeof(t_number));
	t_count++;
	AEPutPtr(&t_files, 0, typeNull, NULL, 0);
	t_count++;

	// (the same files, and then those that have gone since)
	for(int t_time = 0; t_time < 2; t_time++)
	{
		for(long i = 0; i <= t_count + 1; i++)
			EXPECT_EQ(EventFile(t_files, i), CarbonEventFile(t_files, i)) << i << " of " << t_count << ", time " << t_time;
		EXPECT_EQ(EventFile(t_files, 2), t_time == 0 ? "/private" + f + "plain" : "error -1700");
		for(const std::string& t_name : t_names)
			remove((f + t_name).c_str());
	}
	AEDisposeDesc(&t_files);
}

std::string FileOfAlias(const void *p_data, Size p_size)
{
	Handle t_alias = NewHandle(p_size);
	memcpy(*t_alias, p_data, p_size);
	FSRef t_file;
	Boolean t_changed;
	OSErr t_error = FSResolveAliasWithMountFlags(NULL, (AliasHandle)t_alias, &t_file, &t_changed, kResolveAliasFileNoUI);
	DisposeHandle(t_alias);
	return t_error == noErr ? PathOfRef(t_file) : "error " + std::to_string(t_error);
}

TEST_F(MacPrograms, FilesForEventsAreLikeCarbons)
{
	std::string f = m_folder + "/";
	mkdir((f + "folder").c_str(), 0755);
	for(const char *t_name : { "plain", "a:b", "caf\xC3\xA9", "\xF0\x9F\x98\x80", "a %20 #1?", "folder" })
	{
		std::string t_path = f + t_name;
		if (strcmp(t_name, "folder") != 0)
			Write(t_path, "x");

		AEDesc t_new;
		ASSERT_EQ(OXTMacCreateEventFile(t_path.c_str(), t_new), noErr) << t_path;
		EXPECT_EQ(t_new.descriptorType, (DescType)typeAlias);
		std::string t_data(AEGetDescDataSize(&t_new), '\0');
		AEGetDescData(&t_new, &t_data[0], t_data.size());
		AEDisposeDesc(&t_new);

		FSRef t_ref;
		ASSERT_EQ(CarbonRef(t_path, t_ref), noErr);
		AliasHandle t_alias = NULL;
		ASSERT_EQ(FSNewAlias(NULL, &t_ref, &t_alias), noErr);
		std::string t_old(*(Handle)t_alias, GetHandleSize((Handle)t_alias));
		DisposeHandle((Handle)t_alias);

		EXPECT_EQ(FileOfAlias(t_data.data(), t_data.size()), "/private" + t_path);
		EXPECT_EQ(FileOfAlias(t_old.data(), t_old.size()), "/private" + t_path);
		// (also when it has another name by the time the event is read)
		rename(t_path.c_str(), (f + "moved").c_str());
		EXPECT_EQ(FileOfAlias(t_data.data(), t_data.size()), FileOfAlias(t_old.data(), t_old.size())) << t_path;
		remove((f + "moved").c_str());
	}

	AEDesc t_none;
	EXPECT_EQ(OXTMacCreateEventFile((f + "missing").c_str(), t_none), fnfErr);
	// (what is in one need not begin where such a thing does, so nothing may refer to it)
	EXPECT_TRUE(t_none.descriptorType == typeNull);
	EXPECT_TRUE(t_none.dataHandle == NULL);
}

////////////////////////////////////////////////////////////////////////////////

// The Script Manager's numbers for the scripts of the world, which the engine had
// in a list (OXTS_langidtocharset), are those of the text encodings
TEST_F(MacPrograms, ScriptsAreEncodings)
{
	EXPECT_EQ((int)kTextEncodingMacRoman, (int)smRoman);
	EXPECT_EQ((int)kTextEncodingMacJapanese, (int)smJapanese);
	EXPECT_EQ((int)kTextEncodingMacChineseTrad, (int)smTradChinese);
	EXPECT_EQ((int)kTextEncodingMacCyrillic, (int)smCyrillic);
	EXPECT_EQ((int)kTextEncodingMacArabic, (int)smArabic);
	EXPECT_EQ((int)kTextEncodingMacHebrew, (int)smHebrew);
	EXPECT_EQ((int)kTextEncodingMacGreek, (int)smGreek);
	EXPECT_EQ((int)kTextEncodingMacKorean, (int)smKorean);
	EXPECT_EQ((int)kTextEncodingMacCentralEurRoman, (int)smCentralEuroRoman);
	EXPECT_EQ((int)kTextEncodingMacVietnamese, (int)smVietnamese);
	EXPECT_EQ((int)kTextEncodingMacThai, (int)smThai);
	EXPECT_EQ((int)kTextEncodingMacChineseSimp, (int)smSimpChinese);
	EXPECT_EQ((int)kTextEncodingMacUnicode, (int)smUnicodeScript);
}

}

#endif
