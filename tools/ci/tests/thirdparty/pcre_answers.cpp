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

/* Prints what regular expressions give, with the PCRE of thirdparty/ used as
   the engine uses it (engine/src/regex.cpp).

     pcre_answers table FILE         every line of
                                     tests/lcs/core/strings/_regex-patterns.txt,
                                     with this library's answer in the place of
                                     the one it has (that file says what the
                                     answers mean)
     pcre_answers random SEED COUNT  COUNT patterns made at random, the same
                                     ones for the same SEED, each with what it
                                     matches of four subjects

   Built with thirdparty/libpcre2, or with -DPCRE1 and the thirdparty/libpcre
   of 0.2.9, PCRE 1, whose answers are the ones to give. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef PCRE1
#include "pcre.h"
#else
#define PCRE2_CODE_UNIT_WIDTH 16
#include "pcre2.h"
#endif

typedef std::basic_string<char16_t> Text;

/* The groups that a match gives the engine (NSUBEXP in engine/src/regex.h) */
#define GROUPS 50

/* A pattern, compiled as regcomp() does and matched as regexec() does */
class Pattern
{
public:
	Pattern(const Text& p_pattern, bool p_caseless)
	{
#ifdef PCRE1
		const char *t_error;
		int t_offset;
		m_code = pcre16_compile((PCRE_SPTR16)p_pattern.c_str(), p_caseless ? PCRE_CASELESS : 0, &t_error, &t_offset, NULL);
#else
		static pcre2_compile_context *s_context = NULL;
		static pcre2_match_context *s_match_context = NULL;
		if (s_context == NULL)
		{
			s_context = pcre2_compile_context_create(NULL);
			pcre2_set_compile_extra_options(s_context, PCRE2_EXTRA_PCRE1 | PCRE2_EXTRA_ALLOW_LOOKAROUND_BSK);
			s_match_context = pcre2_match_context_create(NULL);
		}
		int t_error;
		PCRE2_SIZE t_offset;
		m_code = pcre2_compile((PCRE2_SPTR)p_pattern.c_str(), PCRE2_ZERO_TERMINATED, p_caseless ? PCRE2_CASELESS : 0, &t_error, &t_offset, s_context);
		m_context = s_match_context;
#endif
	}

	~Pattern()
	{
#ifdef PCRE1
		free(m_code);
#else
		pcre2_code_free(m_code);
#endif
	}

	bool compiled(void) const { return m_code != NULL; }

	/* The offsets of the groups, -1 for one that is not set. A pattern that
	   needs more than p_limit steps matches nothing, as in the engine, whose
	   limit is ten million. */
	bool match(const char16_t *p_subject, size_t p_length, int r_offsets[GROUPS * 2], unsigned long p_limit = 10000000)
	{
		int t_count;
#ifdef PCRE1
		int t_vector[GROUPS * 3];
		pcre16_extra t_extra;
		memset(&t_extra, 0, sizeof(t_extra));
		t_extra.flags = PCRE_EXTRA_MATCH_LIMIT;
		t_extra.match_limit = p_limit;
		memset(t_vector, 0xff, sizeof(t_vector));
		t_count = pcre16_exec(m_code, &t_extra, (PCRE_SPTR16)p_subject, (int)p_length, 0, 0, t_vector, GROUPS * 3);
#else
		static pcre2_match_data *s_data = NULL;
		if (s_data == NULL)
			s_data = pcre2_match_data_create(GROUPS, NULL);
		pcre2_set_match_limit(m_context, (uint32_t)p_limit);
		t_count = pcre2_match(m_code, (PCRE2_SPTR)p_subject, p_length, 0, 0, s_data, m_context);
		PCRE2_SIZE *t_vector = pcre2_get_ovector_pointer(s_data);
#endif
		if (t_count < 0)
			return false;
		if (t_count == 0)
			t_count = GROUPS;
		for (int i = 0; i < GROUPS * 2; i++)
			r_offsets[i] = i < t_count * 2 ? (int)t_vector[i] : -1;
		return true;
	}

private:
	Pattern(const Pattern&);
	Pattern& operator=(const Pattern&);
#ifdef PCRE1
	pcre16 *m_code;
#else
	pcre2_code *m_code;
	pcre2_match_context *m_context;
#endif
};

////////////////////////////////////////////////////////////////////////////////

/* The table's characters: UTF-8, with the pictures of control characters
   (U+2400 + the character) for them, and U+2039, a number in base 16, U+203A
   for others that cannot be seen */

static const unsigned int kHidden[] = { 0x7f, 0x85, 0xa0, 0x300, 0x301, 0x35a, 0x650, 0x2003, 0x2028, 0x2029 };

static Text decoded(const std::string& p_line)
{
	Text t_text;
	for (size_t i = 0; i < p_line.size();)
	{
		unsigned char t_byte = p_line[i];
		int t_more = t_byte < 0x80 ? 0 : t_byte < 0xe0 ? 1 : t_byte < 0xf0 ? 2 : 3;
		uint32_t t_char = t_more == 0 ? t_byte : t_byte & (0x3f >> t_more);
		for (i++; t_more > 0; t_more--)
			t_char = t_char << 6 | (p_line[i++] & 0x3f);
		if (t_char >= 0x2400 && t_char < 0x2420)
			t_char -= 0x2400;
		else if (t_char == 0x2039)
		{
			char *t_end;
			t_char = (uint32_t)strtoul(p_line.c_str() + i, &t_end, 16);
			i = t_end - p_line.c_str() + 3;
		}
		if (t_char < 0x10000)
			t_text += (char16_t)t_char;
		else
		{
			t_text += (char16_t)(0xd800 + ((t_char - 0x10000) >> 10));
			t_text += (char16_t)(0xdc00 + (t_char & 0x3ff));
		}
	}
	return t_text;
}

static std::string encoded(const Text& p_text)
{
	std::string t_line;
	for (size_t i = 0; i < p_text.size(); i++)
	{
		uint32_t t_char = p_text[i];
		if ((t_char & 0xfc00) == 0xd800 && i + 1 < p_text.size() && (p_text[i + 1] & 0xfc00) == 0xdc00)
			t_char = 0x10000 + ((t_char & 0x3ff) << 10) + (p_text[++i] & 0x3ff);
		if (t_char < 0x20)
			t_char += 0x2400;
		bool t_hidden = false;
		for (size_t j = 0; j < sizeof(kHidden) / sizeof(kHidden[0]); j++)
			t_hidden = t_hidden || kHidden[j] == t_char;
		char t_bytes[16];
		if (t_hidden)
			snprintf(t_bytes, sizeof(t_bytes), "\xe2\x80\xb9%X\xe2\x80\xba", (unsigned)t_char);
		else if (t_char < 0x80)
			snprintf(t_bytes, sizeof(t_bytes), "%c", (int)t_char);
		else if (t_char < 0x800)
			snprintf(t_bytes, sizeof(t_bytes), "%c%c", 0xc0 | t_char >> 6, 0x80 | (t_char & 0x3f));
		else if (t_char < 0x10000)
			snprintf(t_bytes, sizeof(t_bytes), "%c%c%c", 0xe0 | t_char >> 12, 0x80 | (t_char >> 6 & 0x3f), 0x80 | (t_char & 0x3f));
		else
			snprintf(t_bytes, sizeof(t_bytes), "%c%c%c%c", 0xf0 | t_char >> 18, 0x80 | (t_char >> 12 & 0x3f), 0x80 | (t_char >> 6 & 0x3f), 0x80 | (t_char & 0x3f));
		t_line += t_bytes;
	}
	return t_line;
}

/* The number of characters, as a script counts them, that begin before an
   offset. (In the table, only half of a surrogate pair and a combining accent
   begin none.) */
static int chars_before(const Text& p_subject, int p_offset)
{
	int t_count = 0;
	for (int i = 0; i < p_offset; i++)
		if ((p_subject[i] & 0xfc00) != 0xdc00 && (p_subject[i] < 0x300 || p_subject[i] >= 0x370))
			t_count++;
	return t_count;
}

/* What matchChunk and then replaceText answer (MCStringsEvalMatchChunk and
   MCStringsEvalReplaceText in engine/src/exec-strings.cpp) */
static std::string answer(const Text& p_pattern, const Text& p_subject)
{
	Pattern t_pattern(p_pattern, false);
	if (!t_pattern.compiled())
		return "error";
	int t_offsets[GROUPS * 2];
	if (!t_pattern.match(p_subject.data(), p_subject.size(), t_offsets))
		return "no";

	std::string t_answer;
	int t_last = 0;
	for (int i = 1; i < GROUPS; i++)
		if (t_offsets[i * 2] != -1)
			t_last = i;
	for (int i = 1; i <= t_last; i++)
	{
		char t_range[32];
		if (t_offsets[i * 2] == -1)
			strcpy(t_range, "-");
		else
			snprintf(t_range, sizeof(t_range), "%d-%d", chars_before(p_subject, t_offsets[i * 2]) + 1, chars_before(p_subject, t_offsets[i * 2 + 1]));
		if (i > 1)
			t_answer += ' ';
		t_answer += t_range;
	}

	Text t_result;
	size_t t_from = 0;
	while (t_from < p_subject.size() && t_pattern.match(p_subject.data() + t_from, p_subject.size() - t_from, t_offsets))
	{
		if (t_offsets[0] == t_offsets[1])
			break;
		t_result += p_subject.substr(t_from, t_offsets[0]);
		t_result += u'#';
		t_from += t_offsets[1];
		if (!p_pattern.empty() && p_pattern[0] == '^')
			break;
	}
	t_result += p_subject.substr(t_from);
	return t_answer + "\t" + encoded(t_result);
}

static int table(const char *p_file)
{
	FILE *t_file = fopen(p_file, "rb");
	if (t_file == NULL)
		return 2;
	std::string t_line;
	int t_char;
	while ((t_char = getc(t_file)) != EOF)
	{
		if (t_char != '\n')
		{
			t_line += (char)t_char;
			continue;
		}
		size_t t_tab = t_line.find('\t');
		if (t_line.compare(0, 3, "-- ") == 0 || t_tab == std::string::npos)
			printf("%s\n", t_line.c_str());
		else
		{
			size_t t_tab_2 = t_line.find('\t', t_tab + 1);
			std::string t_pattern = t_line.substr(0, t_tab);
			std::string t_subject = t_line.substr(t_tab + 1, t_tab_2 == std::string::npos ? t_tab_2 : t_tab_2 - t_tab - 1);
			printf("%s\t%s\t%s\n", t_pattern.c_str(), t_subject.c_str(), answer(decoded(t_pattern), decoded(t_subject)).c_str());
		}
		t_line.clear();
	}
	fclose(t_file);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////

/* Patterns made at random. They are all well formed, and leave out what PCRE 1
   answered wrongly (thirdparty/libpcre2/ORIGIN): an optional group with a plus
   after its quantifier, a condition that is repeated, a condition that is a
   negative assertion, (*THEN), and (*ACCEPT) in a lookbehind. */

static uint64_t s_random;

static unsigned int random_below(unsigned int p_limit)
{
	s_random ^= s_random << 13;
	s_random ^= s_random >> 7;
	s_random ^= s_random << 17;
	return (unsigned int)((s_random >> 11) % p_limit);
}

template<size_t N>
static const char *one_of(const char *const (&p_choices)[N])
{
	return p_choices[random_below(N)];
}

class Maker
{
public:
	Maker() : m_groups(0), m_budget(4 + random_below(14)) {}

	std::string pattern(void)
	{
		if (random_below(8) == 0)
		{
			static const char *const kStart[] = { "(*UCP)", "(*UTF16)", "(*CR)", "(*CRLF)", "(*ANYCRLF)", "(*ANY)", "(*BSR_ANYCRLF)", "(*NO_START_OPT)", "(?s)", "(?m)", "(?U)", "(?J)" };
			m_pattern += one_of(kStart);
		}
		alternatives(0);
		return m_pattern;
	}

private:
	void number(const char *p_format, int p_number)
	{
		char t_text[32];
		snprintf(t_text, sizeof(t_text), p_format, p_number);
		m_pattern += t_text;
	}

	int group(void) { return 1 + (int)random_below(m_groups); }

	/* Adds one item; answers whether it may be repeated */
	bool item(int p_depth)
	{
		static const char *const kLetters[] = { "a", "b", "c", "a", "b", "a", "B", "ab", "0", "1", "\\n", " ", "-", "_", "\\.", "\\xe9", "\\x{101}", "\\r" };
		static const char *const kKinds[] = { ".", ".", "\\w", "\\W", "\\d", "\\D", "\\s", "\\S", "\\h", "\\H", "\\v", "\\V", "\\R", "\\X", "\\N", "\\pL", "\\p{Lu}", "\\P{Ll}", "\\pN", "\\p{Any}" };
		static const char *const kClasses[] = { "[ab]", "[^a]", "[a-c]", "[^ab]", "[\\w]", "[^\\w]", "[\\da]", "[^\\s]", "[[:alpha:]]", "[^[:alnum:]]", "[a\\W]", "[A-Z]", "[\\x{100}a]", "[^\\x{100}a]", "[\\x{100}-\\x{200}]", "[\\H]", "[^\\n]", "[^\\r]", "[\\xe9]", "[\\pL]", "[^\\p{Lu}]", "[^\\pL\\S]", "[aA]", "[[:upper:]]", "[[:space:]]", "[^\\W\\d]", "[\\s\\S]", "[[:^digit:]_]" };
		static const char *const kPlaces[] = { "^", "$", "\\b", "\\B", "\\A", "\\z", "\\Z", "\\G" };
		static const char *const kBehind[] = { "a", "ab", "[ab]", "a|b", "^", "\\b", "aa|bb", ".", "a|bb", "\\w", "(?=a)." };
		static const char *const kVerbs[] = { "(*FAIL)", "(*ACCEPT)", "(*COMMIT)", "(*PRUNE)", "(*SKIP)", "(*MARK:a)", "(*SKIP:a)" };
		static const char *const kOptions[] = { "(?i)", "(?-i)", "(?s)", "(?m)", "(?x)", "(?U)" };

		if (m_budget-- <= 0)
		{
			m_pattern += "a";
			return true;
		}
		unsigned int t_kind = random_below(p_depth > 4 ? 42 : 100);
		if (t_kind < 26)
			m_pattern += random_below(4) != 0 ? kLetters[random_below(5)] : one_of(kLetters);
		else if (t_kind < 34)
			m_pattern += one_of(kKinds);
		else if (t_kind < 40)
			m_pattern += one_of(kClasses);
		else if (t_kind < 42)
			m_pattern += one_of(kPlaces);
		else if (t_kind < 59)
		{
			m_groups++;
			if (random_below(8) == 0)
				number("(?<n%d>", m_groups);
			else
				m_pattern += "(";
			alternatives(p_depth + 1);
			m_pattern += ")";
		}
		else if (t_kind < 69)
		{
			m_pattern += random_below(4) != 0 ? "(?:" : "(?>";
			alternatives(p_depth + 1);
			m_pattern += ")";
		}
		else if (t_kind < 73)
		{
			m_pattern += random_below(2) != 0 ? "(?=" : "(?!";
			alternatives(p_depth + 1);
			m_pattern += ")";
		}
		else if (t_kind < 76)
		{
			m_pattern += random_below(2) != 0 ? "(?<=" : "(?<!";
			m_pattern += one_of(kBehind);
			m_pattern += ")";
		}
		else if (t_kind < 83 && m_groups > 0)
		{
			/* (in this order: compilers differ in which argument of a call
			   they work out first) */
			int t_group = group();
			number(random_below(2) != 0 ? "\\g{%d}" : "(?:\\%d)", t_group);
		}
		else if (t_kind < 87 && m_groups > 0)
		{
			/* (with nothing before it, it could call itself without end) */
			m_pattern += random_below(2) != 0 ? "a" : "b";
			number("(?%d)", random_below(4) != 0 ? group() : 0);
			return false;
		}
		else if (t_kind < 91 && m_groups > 0)
		{
			static const char *const kTests[] = { "(?=a)", "(?=.b)", "(?<=a)", "(?<=ab)", "(R)" };
			if (random_below(2) != 0)
				number("(?(%d)", group());
			else
			{
				m_pattern += "(?";
				m_pattern += one_of(kTests);
			}
			sequence(p_depth + 1);
			if (random_below(3) != 0)
			{
				m_pattern += "|";
				sequence(p_depth + 1);
			}
			m_pattern += ")";
			return false;
		}
		else if (t_kind < 93)
		{
			m_pattern += one_of(kVerbs);
			return false;
		}
		else if (t_kind < 96)
		{
			m_pattern += one_of(kOptions);
			return false;
		}
		else if (t_kind < 98)
		{
			/* the groups of each branch have the same numbers */
			int t_before = m_groups, t_most = m_groups;
			m_pattern += "(?|";
			for (int i = 1 + random_below(3); i > 0; i--)
			{
				m_groups = t_before;
				sequence(p_depth + 1);
				if (m_groups > t_most)
					t_most = m_groups;
				if (i > 1)
					m_pattern += "|";
			}
			m_groups = t_most;
			m_pattern += ")";
		}
		else if (t_kind == 98)
		{
			m_pattern += "\\K";
			return false;
		}
		else
			m_pattern += "b";
		return true;
	}

	void sequence(int p_depth)
	{
		static const char *const kTimes[] = { "*", "+", "?", "*", "+", "?", "{2}", "{1,2}", "{0,2}", "{2,}", "{0}", "{1}", "{0,1}", "{3}" };
		for (int i = random_below(4) != 0 ? 1 + random_below(3) : random_below(2); i > 0; i--)
		{
			size_t t_from = m_pattern.size();
			if (!item(p_depth) || random_below(5) < 3)
				continue;
			std::string t_item = m_pattern.substr(t_from);
			if (t_item.find("(?(") != std::string::npos)
				continue;
			bool t_is_group = t_item[0] == '(';
			std::string t_times = one_of(kTimes);
			m_pattern += t_times;
			bool t_optional = t_times == "*" || t_times == "?" || t_times[1] == '0';
			unsigned int t_how = random_below(6);
			if (t_how == 0)
				m_pattern += "?";
			else if (t_how == 1 && !(t_is_group && t_optional))
				m_pattern += "+";
		}
	}

	void alternatives(int p_depth)
	{
		sequence(p_depth);
		while (random_below(3) == 0)
		{
			m_pattern += "|";
			sequence(p_depth);
		}
	}

	std::string m_pattern;
	int m_groups;
	int m_budget;
};

static Text random_subject(void)
{
	static const char16_t kLetters[] = u"aabbabcAB01 \n-_.\u00e9\u0101\u2028\r";
	Text t_subject;
	int t_mode = random_below(4);
	for (int i = random_below(12); i > 0; i--)
		t_subject += kLetters[random_below(t_mode == 0 ? sizeof(kLetters) / 2 - 1 : t_mode == 1 ? 9 : 6)];
	return t_subject;
}

static int random_patterns(uint64_t p_seed, long p_count)
{
	for (long i = 0; i < p_count; i++)
	{
		s_random = (p_seed * 1000003 + i + 1) * 0x9e3779b97f4a7c15;
		if (s_random == 0)
			s_random = 1;
		std::string t_pattern = Maker().pattern();
		bool t_caseless = random_below(3) == 0;
		Pattern t_compiled(Text(t_pattern.begin(), t_pattern.end()), t_caseless);
		printf("%ld %s%s\n", i, t_pattern.c_str(), t_caseless ? "\ti" : "");
		for (int j = 0; j < 4; j++)
		{
			Text t_subject = random_subject();
			printf("  \"%s\"", encoded(t_subject).c_str());
			int t_offsets[GROUPS * 2];
			if (!t_compiled.compiled())
				printf(" error");
			else if (!t_compiled.match(t_subject.data(), t_subject.size(), t_offsets, 100000))
				printf(" no");
			else
			{
				int t_last = 0;
				for (int k = 0; k < GROUPS; k++)
					if (t_offsets[k * 2] != -1)
						t_last = k;
				for (int k = 0; k <= t_last; k++)
					if (t_offsets[k * 2] == -1)
						printf(" -");
					else
						printf(" %d,%d", t_offsets[k * 2], t_offsets[k * 2 + 1]);
			}
			printf("\n");
		}
	}
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 3 && strcmp(argv[1], "table") == 0)
		return table(argv[2]);
	if (argc == 4 && strcmp(argv[1], "random") == 0)
		return random_patterns(strtoull(argv[2], NULL, 10), atol(argv[3]));
	fprintf(stderr, "usage: pcre_answers table FILE | random SEED COUNT\n");
	return 2;
}
