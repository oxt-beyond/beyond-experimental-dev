#!/usr/bin/env python3
# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""What a page answers goes to the handler that asked, with CEF (the browser
widget's htmlText, "do ... in widget" and the properties read by a script).

A handler that asks the page something waits while others run, and one of
those can ask it something too. Up to 0.2.9-experimental.1 a browser had one
place for all of a page's answers, with no lock. An htmlText asked for while
another handler ran a script was that script's value. On Windows, where the
answers come on a thread of CEF's, one of them could be freed while the
engine copied it: the engine ended with exit status 3221225477, an access
violation, as the IDE tour opened the Dictionary (main at af5a7037,
2026-12-25, run 51808961727). And a page that went away before it had
answered left its handler waiting for good.

Each request now has a result of its own (libbrowser_cef_result.h).

The behaviour is checked with the engine by the media check
(tools/ci/media_check.py, media-check.livecodescript: checkOverlap and
checkPageGone). Here the class is built and run by itself, with the thread
sanitizer where there is one, and the sources are held to the fix.

    python3 -m unittest discover -s tools/ci/tests -p 'test_cef_page_answers.py'
"""

import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
SOURCES = os.path.join(REPO, 'libbrowser', 'src')

# For a program that is built with CEF's headers and without its library
CEF_STRINGS = r'''
////////////////////////////////////////////////////////////////////////////////
// What CefString uses of libcef, for plain ASCII

template <class T, class S>
static int copy_string(const S *p_from, size_t p_length, T *r_to)
{
	typedef typename std::remove_pointer<decltype(r_to->str)>::type Unit;
	Unit *t_units = (Unit *)malloc((p_length + 1) * sizeof(Unit));
	for (size_t i = 0; i < p_length; i++)
		t_units[i] = (Unit)p_from[i];
	t_units[p_length] = 0;
	r_to->str = t_units;
	r_to->length = p_length;
	r_to->dtor = [](Unit *p_units) { free(p_units); };
	return 1;
}

template <class T>
static void clear_string(T *p_string)
{
	if (p_string->dtor != nullptr && p_string->str != nullptr)
		p_string->dtor(p_string->str);
	memset(p_string, 0, sizeof(*p_string));
}

extern "C" void cef_string_utf16_clear(cef_string_utf16_t *str) { clear_string(str); }
extern "C" void cef_string_utf8_clear(cef_string_utf8_t *str) { clear_string(str); }

extern "C" int cef_string_utf16_set(const char16_t *src, size_t src_len, cef_string_utf16_t *output, int copy)
{
	clear_string(output);
	if (copy)
		return copy_string(src, src_len, output);
	output->str = const_cast<char16_t *>(src);
	output->length = src_len;
	return 1;
}

extern "C" int cef_string_utf16_cmp(const cef_string_utf16_t *str1, const cef_string_utf16_t *str2)
{
	return std::u16string_view(str1->str, str1->length).compare(std::u16string_view(str2->str, str2->length));
}

extern "C" int cef_string_utf8_to_utf16(const char *src, size_t src_len, cef_string_utf16_t *output)
{
	clear_string(output);
	return copy_string(src, src_len, output);
}

extern "C" int cef_string_utf16_to_utf8(const char16_t *src, size_t src_len, cef_string_utf8_t *output)
{
	clear_string(output);
	return copy_string(src, src_len, output);
}

'''

PROGRAM = r'''
#include "libbrowser_cef_result.h"

#include <condition_variable>
#include <deque>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>

''' + CEF_STRINGS + r'''////////////////////////////////////////////////////////////////////////////////

typedef CefRefPtr<OXTCefMessageResult> Result;

static int s_failed = 0;

static void check(bool p_ok, const char *p_what)
{
	if (!p_ok)
	{
		s_failed++;
		printf("FAIL %s\n", p_what);
	}
}
#define CHECK_THAT(x) check(x, #x)

static Result make()
{
	return new OXTCefMessageResult();
}

// The answer as a script sees it, or why it sees none
static std::string text(Result p_result)
{
	CefString t_text;
	if (!p_result->HaveResult())
		return "(waits)";
	if (!p_result->GetResult(t_text))
		return "(failed)";
	return t_text.ToString();
}

static void one_result()
{
	Result t_result = make();
	CHECK_THAT(text(t_result) == "(waits)");
	CefString t_text;
	int t_number = 0;
	CHECK_THAT(!t_result->GetResult(t_text) && !t_result->GetResult(t_number));

	// only the first answer counts
	CHECK_THAT(t_result->SetResult(true, CefString("first")));
	CHECK_THAT(!t_result->SetResult(true, CefString("second")));
	CHECK_THAT(!t_result->SetResult(false, 3));
	CHECK_THAT(text(t_result) == "first");
	CHECK_THAT(!t_result->GetResult(t_number));

	// a number is read as one, or as text
	t_result = make();
	CHECK_THAT(t_result->SetResult(true, -42));
	CHECK_THAT(t_result->GetResult(t_number) && t_number == -42);
	CHECK_THAT(text(t_result) == "-42");

	// what the page could not do has no value
	t_result = make();
	CHECK_THAT(t_result->SetResult(false, CefString("error")));
	CHECK_THAT(text(t_result) == "(failed)");
	t_result = make();
	CHECK_THAT(t_result->SetResult(false, 1));
	CHECK_THAT(text(t_result) == "(failed)" && !t_result->GetResult(t_number));

	// an empty text is an answer
	t_result = make();
	CHECK_THAT(t_result->SetResult(true, CefString()));
	CHECK_THAT(text(t_result) == "");
}

static void overlapping_requests()
{
	// a handler asks, and another meanwhile: each gets its own answer
	OXTCefPendingResults t_pending;
	Result t_outer = make(), t_inner = make();
	int t_outer_number = t_pending.Add("main", t_outer);
	int t_inner_number = t_pending.Add("main", t_inner);
	CHECK_THAT(t_outer_number != t_inner_number && t_outer_number > 0 && t_inner_number > 0);

	t_pending.Take(t_outer_number)->SetResult(true, CefString("for the outer"));
	CHECK_THAT(text(t_outer) == "for the outer" && text(t_inner) == "(waits)");
	t_pending.Take(t_inner_number)->SetResult(true, 7);
	CHECK_THAT(text(t_inner) == "7" && text(t_outer) == "for the outer");

	// an answer is taken once
	CHECK_THAT(t_pending.Take(t_inner_number) == nullptr);
	CHECK_THAT(t_pending.Take(0) == nullptr);

	// one that was passed over is answered no more: it ends without a value
	Result t_first = make(), t_second = make(), t_third = make();
	int t_first_number = t_pending.Add("main", t_first);
	int t_second_number = t_pending.Add("main", t_second);
	t_pending.Add("main", t_third);
	t_pending.Take(t_second_number)->SetResult(true, CefString("the second"));
	CHECK_THAT(text(t_first) == "" && text(t_second) == "the second" && text(t_third) == "(waits)");
	CHECK_THAT(t_pending.Take(t_first_number) == nullptr);
	CHECK_THAT(text(t_first) == "");
}

static void pages_that_go()
{
	OXTCefPendingResults t_pending;
	Result t_old = make(), t_new = make();
	int t_old_number = t_pending.Add("old", t_old);
	int t_new_number = t_pending.Add("new", t_new);

	// the page went: what it was asked ends, without a value and not as an
	// error; the next page's goes on
	CHECK_THAT(!t_pending.EndPage("other"));
	CHECK_THAT(text(t_old) == "(waits)" && !t_pending.IsPageGone("old"));
	CHECK_THAT(t_pending.EndPage("old"));
	CHECK_THAT(text(t_old) == "" && text(t_new) == "(waits)");
	CHECK_THAT(t_pending.IsPageGone("old") && !t_pending.IsPageGone("new"));
	CHECK_THAT(!t_pending.EndPage("old"));
	CHECK_THAT(t_pending.Take(t_old_number) == nullptr);

	// one that crashed stays the browser's page until another is loaded:
	// what it is asked then ends at once
	Result t_late = make(), t_next = make();
	int t_late_number = t_pending.Add("old", t_late);
	CHECK_THAT(text(t_late) == "" && t_pending.Take(t_late_number) == nullptr);
	t_pending.Add("new", t_next);
	CHECK_THAT(text(t_next) == "(waits)");

	// that another comes or goes changes nothing (the next page was starting
	// as this one crashed, and its process ended too)
	t_pending.StartPage("new");
	t_pending.EndPage("third");
	t_pending.EndFrame("third");
	t_late = make();
	t_pending.Add("old", t_late);
	CHECK_THAT(text(t_late) == "" && t_pending.IsPageGone("old") && !t_pending.IsPageGone("third"));

	// a page that comes back answers again
	t_pending.StartPage("old");
	t_late = make();
	t_late_number = t_pending.Add("old", t_late);
	CHECK_THAT(text(t_late) == "(waits)");
	t_pending.Take(t_new_number)->SetResult(true, CefString("new"));
	CHECK_THAT(text(t_new) == "new");
	t_pending.Take(t_late_number)->SetResult(true, CefString("back"));
	CHECK_THAT(text(t_late) == "back");

	// a frame that went with its page is forgotten, after its requests ended
	Result t_one = make(), t_two = make();
	t_pending.Add("old", t_one);
	CHECK_THAT(t_pending.EndFrame("old"));
	CHECK_THAT(text(t_one) == "" && !t_pending.IsPageGone("old"));
	CHECK_THAT(!t_pending.EndFrame("old"));

	// the browser is closed
	t_one = make();
	t_pending.Add("old", t_one);
	t_pending.Add("new", t_two);
	CHECK_THAT(t_pending.EndAll());
	CHECK_THAT(text(t_one) == "" && text(t_two) == "");
	CHECK_THAT(!t_pending.EndAll());
}

////////////////////////////////////////////////////////////////////////////////
// The engine's thread asks, one question inside the wait for another, and a
// thread of CEF's answers. Pages go away now and then.

struct Question
{
	int number;
	int frame;
	std::string answer;
};

static std::string frame_name(int p_frame)
{
	return "frame " + std::to_string(p_frame);
}

static void two_threads()
{
	OXTCefPendingResults t_pending;
	std::mutex t_mutex;
	std::condition_variable t_wake;
	std::deque<Question> t_questions;
	bool t_done = false;
	int t_page = 1;

	std::thread t_cef([&]()
	{
		int t_answered = 0;
		std::unique_lock<std::mutex> t_lock(t_mutex);
		for (;;)
		{
			t_wake.wait(t_lock, [&]() { return t_done || !t_questions.empty(); });
			if (t_questions.empty())
				return;
			Question t_question = t_questions.front();
			t_questions.pop_front();
			bool t_goes = ++t_answered % 50 == 0;
			if (t_goes)
				t_page++;
			t_lock.unlock();
			if (t_goes)
			{
				t_pending.EndPage(frame_name(t_question.frame));
				t_pending.EndFrame(frame_name(t_question.frame - 1));
			}
			else
			{
				Result t_result = t_pending.Take(t_question.number);
				if (t_result != nullptr)
					t_result->SetResult(true, CefString(t_question.answer));
			}
			t_lock.lock();
		}
	});

	auto t_ask = [&](const std::string &p_answer) -> Result
	{
		Result t_result = make();
		std::lock_guard<std::mutex> t_lock(t_mutex);
		int t_number = t_pending.Add(frame_name(t_page), t_result);
		t_questions.push_back(Question { t_number, t_page, p_answer });
		t_wake.notify_one();
		return t_result;
	};

	int t_wrong = 0, t_ended = 0;
	for (int i = 0; i < 3000; i++)
	{
		std::string t_outer_answer = "the page " + std::to_string(i) + std::string(200, 'x');
		std::string t_inner_answer = "a script " + std::to_string(i);
		Result t_outer = t_ask(t_outer_answer);
		Result t_inner = t_ask(t_inner_answer);
		for (Result t_result : { t_inner, t_outer })
		{
			while (!t_result->HaveResult())
				std::this_thread::yield();
			std::string t_text = text(t_result);
			if (t_text == "")
				t_ended++;
			else if (t_text != (t_result == t_outer ? t_outer_answer : t_inner_answer))
				t_wrong++;
		}
	}
	{
		std::lock_guard<std::mutex> t_lock(t_mutex);
		t_done = true;
		t_wake.notify_one();
	}
	t_cef.join();
	CHECK_THAT(t_wrong == 0);
	CHECK_THAT(t_ended >= 3000 * 2 / 50);
}

int main(void)
{
	one_result();
	overlapping_requests();
	pages_that_go();
	two_threads();
	printf("%s\n", s_failed == 0 ? "all passed" : "failed");
	return s_failed == 0 ? 0 : 1;
}
'''


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


def code(text):
    """text without its comments."""
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def method(source, signature):
    """The body of the first method whose line has signature, to its closing
    brace at the method's own indentation."""
    start = source.index(signature)
    line_start = source.rindex('\n', 0, start) + 1
    indent = re.match(r'\s*', source[line_start:]).group(0)
    end = source.index('\n' + indent + '}\n', start)
    return source[start:end]


@unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('g++'), 'needs Linux and g++')
class Answers(unittest.TestCase):
    """libbrowser_cef_result.h itself, built and run."""

    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp(prefix='oxt-page-answers-')
        cls.source = os.path.join(cls.work, 'answers.cpp')
        with open(cls.source, 'w') as f:
            f.write(PROGRAM)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def build(self, name, *flags):
        program = os.path.join(self.work, name)
        subprocess.run(['g++', '-std=c++20', '-O1', '-g', '-Wall', '-Werror', '-DNDEBUG', '-pthread', *flags,
                        '-isystem', os.path.join(REPO, 'thirdparty', 'libcef'), '-I', SOURCES, self.source, '-o', program],
                       check=True)
        return program

    def check_run(self, command):
        run = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, timeout=120)
        self.assertEqual((run.returncode, run.stdout.strip()), (0, 'all passed'), run.stdout[-4000:])

    def test_each_request_gets_its_own_answer(self):
        self.check_run([self.build('answers')])

    def test_the_threads_do_not_race(self):
        # (the sanitizer cannot start under some kernels' address layouts:
        # then without address randomisation, or not at all)
        probe = os.path.join(self.work, 'probe')
        with open(probe + '.cpp', 'w') as f:
            f.write('int main() { return 0; }\n')
        if subprocess.run(['g++', '-fsanitize=thread', probe + '.cpp', '-o', probe], stderr=subprocess.DEVNULL).returncode != 0:
            self.skipTest('g++ has no thread sanitizer')
        for prefix in ([], ['setarch', platform.machine(), '-R']):
            if prefix and not shutil.which(prefix[0]):
                continue
            if all(subprocess.run(prefix + [probe], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0
                   for _ in range(5)):
                break
        else:
            self.skipTest('the thread sanitizer does not run here')
        self.check_run(prefix + [self.build('answers-tsan', '-fsanitize=thread')])


class BrowserProcess(unittest.TestCase):
    def setUp(self):
        self.source = code(read('libbrowser', 'src', 'libbrowser_cef.cpp'))

    def test_a_browser_keeps_no_answer_that_requests_share(self):
        self.assertNotIn('m_message_result', self.source)
        self.assertIn('OXTCefPendingResults m_pending_results;', self.source)
        # no result but one of its own for each request
        self.assertEqual(re.findall(r'^\s*OXTCefMessageResult [^;]*;', self.source, re.M), [])
        self.assertEqual(self.source.count('new (nothrow) OXTCefMessageResult()'), 2)
        for body in (method(self.source, 'bool OXTCefBrowserBase::GetMessageResult('),
                     method(self.source, 'bool OXTCefBrowserBase::GetSource(char *&r_source)')):
            self.assertIn('new (nothrow) OXTCefMessageResult()', body)

    def test_a_request_takes_its_number_along_and_the_answer_brings_it_back(self):
        send = method(self.source, 'void SendRequest(')
        self.assertIn('t_args->SetInt(t_args->GetSize(), m_pending_results.Add(t_frame_id, p_result));', send)
        self.assertLess(send.index('m_pending_results.Add('), send.index('SendProcessMessage('))
        received = method(self.source, 'virtual bool OnProcessMessageReceived(')
        self.assertIn('t_result = m_pending_results.Take(t_args->GetInt(2));', received)

    def test_a_page_that_went_ends_its_requests(self):
        for signature, end in (('virtual void OnFrameDetached(', 'm_pending_results.EndPage(p_frame->GetIdentifier())'),
                               ('virtual void OnFrameDestroyed(', 'm_pending_results.EndFrame(p_frame->GetIdentifier())'),
                               # (a process that ended before its frame was attached: OnFrameDetached does not come)
                               ('virtual void OnRenderProcessTerminated(', 'm_pending_results.EndPage(t_frame->GetIdentifier())'),
                               ('void OnOwnerClosed(void)', 'm_pending_results.EndAll()')):
            body = method(self.source, signature)
            self.assertIn(end, body, signature)
            self.assertIn('OXTBrowserRunloopBreakWait();', body, signature)
        self.assertIn('m_pending_results.StartPage(p_frame->GetIdentifier())', method(self.source, 'virtual void OnFrameAttached('))
        self.assertIn('return this;', re.search(r'GetFrameHandler\(\) override \{([^}]*)\}', self.source).group(1))
        # and the wait for an html that never comes
        self.assertIn('SetResult(false, CefString())', method(self.source, '~OXTStringVisitor() override'))
        self.assertIn('!m_pending_results.IsPageGone(p_frame_id)', method(self.source, 'void WaitForSource('))

    def test_the_browser_is_not_used_after_a_wait(self):
        # a handler that ran meanwhile can have closed it, which deletes it
        for signature, wait in (('bool OXTCefBrowserBase::GetMessageResult(', 'OXTCefWaitOnResult('),
                                ('bool OXTCefBrowserBase::GetSource(char *&r_source)', 'WaitForSource('),
                                ('bool OXTCefBrowserBase::GetMessageResultString(', 'GetMessageResult('),
                                ('bool OXTCefBrowserBase::EvalJavaScript(const CefString &p_script, CefString &r_value)',
                                 'EvalJavaScript(p_script, t_result)'),
                                ('bool OXTCefBrowserBase::EvalJavaScript(const CefString &p_script, int &r_value)',
                                 'EvalJavaScript(p_script, t_result)')):
            body = method(self.source, signature)
            after = body[body.rindex(wait) + len(wait):]
            self.assertEqual(re.findall(r'\bm_\w+|\bthis\b', after), [], signature)
        # (the html is asked for again after a wait, in a loop)
        loop = method(self.source, 'bool OXTCefBrowserBase::GetSource(char *&r_source)')
        loop = loop[loop.index('while (t_frame != nil)'):]
        self.assertEqual(re.findall(r'\bm_\w+|\bthis\b', loop), [])


class RenderProcess(unittest.TestCase):
    def test_every_answer_brings_its_request_s_number_back(self):
        source = code(read('libbrowser', 'src', 'libbrowser_cefprocess.cpp'))
        calls = re.findall(r'(?<!bool )OXTCefSend(?:String|Int)Result\(([^\n]*)', source)
        self.assertEqual(len(calls), 5)
        for call in calls:
            self.assertTrue(call.startswith('p_browser, GetRequestNumber(p_message), '), call)
        self.assertEqual(source.count('t_args->SetInt(2, p_request)'), 2)
        self.assertIn('t_args->GetInt(t_args->GetSize() - 1)', method(source, 'static int GetRequestNumber('))


class Check(unittest.TestCase):
    def test_the_engine_is_checked_with_cef(self):
        script = read('tools', 'ci', 'media-check.livecodescript')
        start = script.index('if the platform is "Win32" or $OXT_BROWSER_BACKEND is "cef" then')
        block = [line.strip() for line in script[start:script.index('\n   end if\n', start)].split('\n')]
        self.assertIn('checkOverlap', block)
        self.assertIn('checkPageGone pUrl', block)


if __name__ == '__main__':
    unittest.main()
