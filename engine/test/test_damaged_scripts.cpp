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

// OXT-Beyond: a script may be anything: half written, or damaged. The script compiler
// has to compile it or to say what is wrong with it, and then to be as it was before.
//
// This gives it scripts that are damaged at random. A test run does 20,000, the same ones
// each time and on each system. Every night tools/ci/fuzz_script.py does some
// millions, made of all the scripts of this repository, in an engine that is built to
// notice any wrong use of memory (.github/workflows/asan.yml). It says what to do with
// these:
//
//   OXT_DAMAGED_SCRIPTS  a file with scripts to damage, a byte 1 between them
//   OXT_DAMAGED_SEED     where the random numbers start
//   OXT_DAMAGED_SECONDS  how long
//   OXT_DAMAGED_LAST     a file that always has the script that is being compiled
//   OXT_DAMAGED_ONLY     a file with one damaged script: compiles that and no other

#include "script_language.h"

#include "engine-settings.h"
#include "scriptpt.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <algorithm>
#include <fstream>
#include <random>
#include <sstream>
#include <vector>

extern const LT * const table_pointers[];
extern const uint4 table_pointers_size;
extern const uint2 table_sizes[];

namespace
{

typedef std::vector<std::string> Strings;

// Something of everything that is read in a way of its own
const char *s_scripts[] =
{
	"on mouseUp pButton\n   global gCount\n   local tText = \"a\", tMore\n   constant kTen = 10, kName = \"b\"\n"
	"   put the short name of the target && pButton into tText\n   add kTen to gCount\n   pass mouseUp\nend mouseUp",
	"private function sumOf @xList, pBy\n   local tSum\n   repeat for each item tItem in xList\n"
	"      if tItem is not a number then next repeat\n      add tItem * pBy to tSum\n   end repeat\n   return tSum for value\nend sumOf",
	"command walk\n   repeat with i = 10 down to 1 step -2\n      if i < 3 then exit repeat\n      else if i is 5 then\n         beep\n      else\n         get i ^ 2 mod 7 div 2\n      end if\n   end repeat\n"
	"   repeat while there is a stack \"x\"\n      wait 1 millisecond with messages\n   end repeat\n   repeat until true\n   end repeat\n   repeat forever\n      exit walk\n   end repeat\nend walk",
	"on pick pWhat\n   switch pWhat\n      case \"a\"\n      case \"b\"\n         answer \"Which?\" with \"One\" or \"Two\" titled \"x\" as sheet\n         break\n      case 3 + 4\n         ask password \"Word?\" with empty\n      default\n         exit to top\n   end switch\nend pick",
	"on careful\n   try\n      throw \"no\"\n   catch tError\n      put line 1 to -1 of tError into tError\n   finally\n      put empty\n   end try\n   do \"get 1\" as \"javascript\"\nend careful",
	"getProp uMine[pKey]\n   return the uMine[pKey] of me\nend uMine\n\nsetProp uMine[pKey] pValue\n   set the uMine[pKey] of card 2 of stack \"a\" to pValue\n   pass uMine\nend uMine",
	"before openCard\n   set the itemDelimiter to tab\n   set the visible of button id 1003 of group \"g\" of me to not the visible of the last field\n   hide image 1 with visual effect dissolve very fast\nend openCard",
	"on text\n   put \"a\" after word 2 to 3 of line 4 of field \"f\" of card 1\n   delete char 1 of token 3 of item 2 of it\n   replace \"a\" with \"b\" in tText\n   filter lines of tText with \"a*\" into tFound\n"
	"   sort lines of tText descending numeric by the last word of each\n   split tText by return and \":\"\n   combine tText using comma\n   convert the date to long time and seconds\nend text",
	"on useFiles\n   open file \"a.txt\" for binary read\n   read from file \"a.txt\" at 3 for 10 lines\n   write tData to file \"a.txt\" at EOF\n   close file \"a.txt\"\n   put URL (\"binfile:\" & \"b\") into URL \"file:c\"\n   rename file \"b\" to \"d\"\n   get shell(\"ls\")\nend useFiles",
	"on messages\n   send \"mouseUp 1, 2\" to button 1 of this card in 200 milliseconds\n   dispatch function \"x\" to me with 1, \"b\", tArray\n   call \"y\" of stack \"z\"\n   go next marked card of background \"b\" in new window\n   cancel item 1 of the result\nend messages",
	"on values\n   put 0x1F + 1e3 - .5 & \"\xC3\xA9 \xC3\xBC\" & quote into tSum\n   if tSum <> 3 and tSum <= 4 or tSum >= 5 && 6 then get ((1 + 2) * (3 - 4)) / 5\n   if \"a\" is among the items of \"a,b\" and it contains \"b\" and 3 is within \"1,2,3,4\" then put 1\n"
	"   get true is not false and (up is \"up\") bitAnd 3 wrap 2\nend values",
	"on arrays\n   put [1, \"two\", [3]] into tList\n   put {\"a\": 1, \"b\": {\"c\": [2]}} into tKeys\n   put tList[1][\"x\"] into tKeys[tList[2]][3]\n   repeat for each key tKey in tKeys\n      delete variable tKeys[tKey]\n   end repeat\nend arrays",
	"on long \\\n      pFirst, \\\n      pSecond   -- a comment\n   # another\n   // and one more\n   /* over\n      two lines */ get pFirst; put it into pSecond\n   get \"\"\"\n   some \"text\"\n   \"\"\"\nend long",
	"on objects\n   create button \"b\" in group 1\n   clone the selectedObject\n   copy card field 1 to card 2\n   group button 1 and field 2\n   place group \"g\" onto card 3\n   find whole \"a b\" in field 1\n   select text of field 2\n   choose browse tool\n   click at 3, 4 with shiftKey\n"
	"   drag from the loc of me to 5, 6\n   move button 1 from 1, 2 to 3, 4 in 2 seconds without waiting\n   type \"abc\" with commandKey\nend objects",
	"on media\n   play audioClip 1 looping\n   import paint from file \"x.png\"\n   export snapshot from rect 1, 2, 3, 4 of card 1 to tData as PNG\n   record sound file \"y\"\n   open printing with dialog\n   print card 1 into 0, 0, 100, 100\n   set the backgroundPattern of me to 1003\nend media",
	"on other\n   lock screen for visual effect in rect 1, 2, 3, 4\n   unlock screen with push left slow\n   open socket to \"localhost:80\" with message \"connected\"\n   read from socket x until crlf with message \"done\"\n   encrypt tData using \"aes256\" with key tKey at 256 bit\n"
	"   start using stack \"lib\"\n   insert script of me into back\n   load URL x with message \"loaded\"\n   put the milliseconds, $HOME, $1, param(2), the paramCount\n   quit 3\nend other",
	"function readings\n   get the number of buttons of card 1 of this stack + the number of words in \"a b\" + number(chars of x)\n   get matchText(it, \"(a)(b)?\", t1, t2) & random(3) & char 2 of \"abc\" & last item of any line of t\n   return baseConvert(the length of it, 10, 16) & max(1, 2, 3) & the ticks\nend readings",
	"alias \"rev*\" for \"oxt*\"\nalias \"copyIt\" for \"oxtCopy\" -- an old name\n\ncommand oxtCopy pFrom\n   revWrite pFrom & oxtRead(pFrom)\nend oxtCopy\n"
	"private command oxtWrite pText\n   put pText\nend oxtWrite\nfunction oxtRead pFrom\n   return the rect of pFrom\nend oxtRead",
	"local sOne, sTwo = 2\nglobal gThree\nconstant kFour = 4\n\nafter keyDown pKey\n   if pKey is \"q\" then\n      if sOne then put 1\n      else put 2\n   else\n      put 3\n   end if\nend keyDown",
};

std::string contents_of(const char *p_path)
{
	std::ifstream t_file(p_path, std::ios::binary);
	std::ostringstream t_contents;
	t_contents << t_file.rdbuf();
	return t_contents.str();
}

Strings split(const std::string& p_string, char p_by)
{
	Strings t_parts;
	std::string t_part;
	std::istringstream t_stream(p_string);
	while (std::getline(t_stream, t_part, p_by))
		t_parts.push_back(t_part);
	return t_parts;
}

// The words, texts, signs and spaces of a script
Strings pieces_of(const std::string& p_script)
{
	Strings t_pieces;
	for (size_t i = 0; i < p_script.size(); )
	{
		size_t t_end = i + 1;
		unsigned char t_first = p_script[i];
		auto t_is_word = [](unsigned char p_char) { return isalnum(p_char) || p_char == '_' || p_char >= 128; };
		if (t_is_word(t_first))
			while (t_end < p_script.size() && t_is_word(p_script[t_end]))
				t_end++;
		else if (t_first == '"')
		{
			while (t_end < p_script.size() && p_script[t_end] != '"' && p_script[t_end] != '\n')
				t_end++;
			t_end = std::min(t_end + 1, p_script.size());
		}
		else if (t_first == ' ')
			while (t_end < p_script.size() && p_script[t_end] == ' ')
				t_end++;
		t_pieces.push_back(p_script.substr(i, t_end - i));
		i = t_end;
	}
	return t_pieces;
}

// Damages scripts at random. The same seed damages them in the same way everywhere:
// the numbers of std::mt19937 are the same on every system
class Damage
{
public:
	Damage(uint32_t p_seed, const Strings& p_scripts)
		: m_random(p_seed), m_scripts(p_scripts)
	{
		for (uint4 i = 0; i < table_pointers_size; i++)
			for (uint2 j = 0; j < table_sizes[i]; j++)
				m_words.push_back(table_pointers[i][j].token);
	}

	std::string next(void)
	{
		Strings t_pieces = pieces_of(part_of(any(m_scripts)));
		size_t t_count = 1 + below(below(4) != 0 ? 4 : 30);
		for (size_t i = 0; i < t_count && !t_pieces.empty(); i++)
			damage(t_pieces);
		std::string t_script;
		for (const auto& t_piece : t_pieces)
			t_script += t_piece;
		return t_script;
	}

private:
	size_t below(size_t p_limit)
	{
		return p_limit != 0 ? m_random() % p_limit : 0;
	}

	const std::string& any(const Strings& p_strings)
	{
		return p_strings[below(p_strings.size())];
	}

	// Some lines of a long script, between its first and its last
	std::string part_of(const std::string& p_script)
	{
		if (p_script.size() <= 1500)
			return p_script;
		Strings t_lines = split(p_script, '\n');
		size_t t_first = 1 + below(t_lines.size() - 1), t_count = 1 + below(25);
		std::string t_part = t_lines[0] + "\n";
		for (size_t i = t_first; i + 1 < t_lines.size() && i < t_first + t_count; i++)
			t_part += t_lines[i] + "\n";
		return t_part + t_lines.back();
	}

	void damage(Strings& x_pieces)
	{
		size_t t_at = below(x_pieces.size());
		auto t_place = x_pieces.begin() + t_at;
		switch (below(12))
		{
		case 0:
			x_pieces.erase(t_place);
			break;
		case 1:
			x_pieces.insert(t_place, std::string(any(x_pieces)));
			break;
		case 2:
			*t_place = any(m_words);
			break;
		case 3:
			x_pieces.insert(t_place, " " + any(m_words) + " ");
			break;
		case 4:
			*t_place = any(s_signs);
			break;
		case 5:
			x_pieces.insert(t_place, any(s_signs));
			break;
		case 6:
			std::swap(*t_place, x_pieces[below(x_pieces.size())]);
			break;
		case 7:
			x_pieces.erase(t_place, x_pieces.begin() + std::min(t_at + below(8), x_pieces.size()));
			break;
		case 8:
		{
			// a part of another script
			Strings t_others = pieces_of(any(m_scripts));
			size_t t_first = below(t_others.size()), t_last = std::min(t_first + below(12), t_others.size());
			x_pieces.insert(t_place, t_others.begin() + t_first, t_others.begin() + t_last);
			break;
		}
		case 9:
			x_pieces.resize(t_at);
			break;
		case 10:
		{
			// the same again and again
			Strings t_same(t_place, x_pieces.begin() + std::min(t_at + 1 + below(5), x_pieces.size()));
			for (size_t i = 1 + below(below(10) != 0 ? 3 : 60); i > 0; i--)
				x_pieces.insert(x_pieces.begin() + t_at, t_same.begin(), t_same.end());
			break;
		}
		case 11:
			if (!t_place->empty())
				(*t_place)[below(t_place->size())] = char(below(256));
			break;
		}
	}

	static const Strings s_signs;

	std::mt19937 m_random;
	const Strings& m_scripts;
	Strings m_words;
};

const Strings Damage::s_signs =
{
	"\"", "(", ")", "[", "]", "{", "}", ",", ":", "&", "&&", "\\", "\n", "\r", "\t", " ", "--", "/*", "*/", "//", "#",
	";", "@", "$1", "$x", "<?", "?>", "<?rev", "\"\"", "\"\"\"", "\"\"\"\n", "\n\"\"\"", "^", "*", "/", "+", "-", "=",
	"<>", "<=", ">=", "<", ">", "0x", "1e", "1e999", "65536", "4294967296", "-1", ".", "..", "|", "!", "?", "~", "`", "'",
	"\x01", "\x7f",
	// an e with an accent, not equal, at most, a character of two UTF-16 units, a space that does not
	// break, the line separator
	"\xC3\xA9", "\xE2\x89\xA0", "\xE2\x89\xA4", "\xF0\x9F\x98\x80", "\xC2\xA0", "\xE2\x80\xA8",
};

class damaged_scripts : public ScriptLanguage
{
protected:
	// Compiles it, or not. Either way nothing may be left behind
	void compile(const std::string& p_script)
	{
		OXTAutoStringRef t_script;
		ASSERT_TRUE(OXTStringCreateWithBytes((const byte_t *)p_script.data(), (uindex_t)p_script.size(), kOXTStringEncodingUTF8, false, &t_script));
		bool t_compiles = m_object->compile(*t_script);
		m_compiled += t_compiles;
		m_count++;
		// The IDE shows what is wrong, and where: there has to be something to show. (An
		// error can be written down for what compiles, too: script_language.
		// notes_an_error_and_compiles)
		if (!t_compiles)
		{
			EXPECT_FALSE(OXTperror->isclear());
		}
		EXPECT_FALSE(OXTErrorsLocked::Any());
		EXPECT_TRUE(OXTeerror->isclear()) << text_of(*OXTeerror);
	}

	unsigned long m_count = 0;
	unsigned long m_compiled = 0;
};

const char *setting(const char *p_name)
{
	const char *t_value = getenv(p_name);
	return t_value != nullptr && *t_value != '\0' ? t_value : nullptr;
}

} // namespace

TEST_F(damaged_scripts, these_are_none)
{
	for (const char *t_script : s_scripts)
	{
		compile(t_script);
		EXPECT_TRUE(OXTperror->isclear()) << t_script << "\n" << text_of(*OXTperror);
	}
}

TEST_F(damaged_scripts, are_compiled_or_refused)
{
	if (const char *t_only = setting("OXT_DAMAGED_ONLY"))
	{
		compile(contents_of(t_only));
		printf("%s\n", m_compiled != 0 ? "compiles" : text_of(*OXTperror).c_str());
		return;
	}

	Strings t_scripts(std::begin(s_scripts), std::end(s_scripts));
	if (const char *t_file = setting("OXT_DAMAGED_SCRIPTS"))
		t_scripts = split(contents_of(t_file), '\x01');
	ASSERT_FALSE(t_scripts.empty());
	const char *t_seed = setting("OXT_DAMAGED_SEED"), *t_seconds = setting("OXT_DAMAGED_SECONDS");
	const char *t_last = setting("OXT_DAMAGED_LAST");
	time_t t_end = time(nullptr) + (t_seconds != nullptr ? atoi(t_seconds) : 0);

	uint32_t t_first = t_seed != nullptr ? uint32_t(strtoul(t_seed, nullptr, 10)) : 1;
	bool t_explicit_variables = OXTEngineScriptSettings().explicit_variables;
	for (uint32_t i = t_first; ; i++)
	{
		// Each other thousand has to declare its variables
		OXTEngineChangeExplicitVariables((i & 1) != 0);
		Damage t_damage(i, t_scripts);
		for (int j = 0; j < 1000 && !HasFailure(); j++)
		{
			std::string t_script = t_damage.next();
			if (t_last != nullptr)
				std::ofstream(t_last, std::ios::binary) << t_script;
			compile(t_script);
			if (HasFailure())
				printf("The script %d of the seed %u:\n%s\n", j, unsigned(i), t_script.c_str());
		}
		if (HasFailure() || (t_seconds != nullptr ? time(nullptr) >= t_end : i - t_first >= 19))
			break;
	}
	OXTEngineChangeExplicitVariables(t_explicit_variables);
	if (t_seconds != nullptr)
		printf("%lu damaged scripts, %lu of them compile\n", m_count, m_compiled);
	// (what is damaged a little is often a script still. If hardly one was, most of the
	// compiler would not have been reached)
	EXPECT_GT(m_compiled, m_count / 20);
}
