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

// What a page answers, kept apart for each request
//
// The engine asks a page for its html (CefFrame::GetSource) or sends it a
// script to run (MC_CEFMSG_EXECUTE_SCRIPT), and waits for the answer while
// the stacks go on running. A handler that runs meanwhile can ask the page
// something too, before the first answer is there: the IDE's Dictionary runs
// a script in its page every half second until the page reports.
//
// A browser had one place for all its answers, which each request cleared,
// waited at and read. Two requests that overlapped both took the answer that
// came first, so an htmlText could be the value of the other script. Nor did
// a lock guard the place, though the answers come on threads of CEF's, on
// Windows never the engine's: one of them freed the text of an answer there
// while the engine's thread copied it, and the engine ended with an access
// violation, rarely (the IDE's Dictionary, December 2026).
//
// So each request has a result of its own (MCCefMessageResult), with a lock.
// A script goes to the page with a number that its answer brings back
// (MCCefPendingResults), and the html comes to the visitor that asked for it
// (MCStringVisitor in libbrowser_cef.cpp).
//
// A page that is replaced by one of another site, or crashes or is closed,
// before it has answered never will. Its requests then end without a value,
// or their handlers would wait for good.

#ifndef __LIBBROWSER_CEF_RESULT_H__
#define __LIBBROWSER_CEF_RESULT_H__

#include <include/cef_base.h>
#include <include/internal/cef_types.h>

#include <cstdint>
#include <list>
#include <mutex>
#include <set>
#include <string>

// The answer to one request. The engine's thread waits until there is one, a
// thread of CEF's gives it. Only the first counts, so an answer that was seen
// does not change any more.
class MCCefMessageResult : public CefBaseRefCounted
{
public:
	// Both return whether this was the first answer
	bool SetResult(bool p_success, const CefString &p_result)
	{
		std::lock_guard<std::mutex> t_lock(m_mutex);
		if (m_have_result)
			return false;
		m_success = p_success;
		m_result_string = p_result;
		m_result_type = VTYPE_STRING;
		m_have_result = true;
		return true;
	}

	bool SetResult(bool p_success, int p_result)
	{
		std::lock_guard<std::mutex> t_lock(m_mutex);
		if (m_have_result)
			return false;
		m_success = p_success;
		m_result_int = p_result;
		m_result_type = VTYPE_INT;
		m_have_result = true;
		return true;
	}

	bool HaveResult()
	{
		std::lock_guard<std::mutex> t_lock(m_mutex);
		return m_have_result;
	}

	bool GetResult(CefString &r_result)
	{
		std::lock_guard<std::mutex> t_lock(m_mutex);
		if (!m_have_result || !m_success)
			return false;
		if (m_result_type == VTYPE_INT)
			r_result = std::to_string(m_result_int);
		else
			r_result = m_result_string;
		return true;
	}

	bool GetResult(int &r_result)
	{
		std::lock_guard<std::mutex> t_lock(m_mutex);
		if (!m_have_result || !m_success || m_result_type != VTYPE_INT)
			return false;
		r_result = m_result_int;
		return true;
	}

private:
	std::mutex m_mutex;

	bool m_have_result = false;
	bool m_success = false;
	cef_value_type_t m_result_type = VTYPE_NULL;
	CefString m_result_string;
	int m_result_int = 0;

	IMPLEMENT_REFCOUNTING(MCCefMessageResult);
};

// The requests a browser's page was sent by message and has not answered yet,
// in the order they were sent. The engine's thread adds them, CEF's UI thread
// takes them off.
class MCCefPendingResults
{
public:
	// p_frame is the identifier of the frame the request goes to. Returns the
	// number to send with it.
	int Add(const CefString &p_frame, CefRefPtr<MCCefMessageResult> p_result)
	{
		std::list<Request> t_unanswered;
		int t_number;
		{
			std::lock_guard<std::mutex> t_lock(m_mutex);
			m_last_number = m_last_number == INT32_MAX ? 1 : m_last_number + 1;
			t_number = m_last_number;
			std::list<Request> &t_requests = m_gone_pages.count(p_frame) != 0 ? t_unanswered : m_requests;
			t_requests.push_back(Request { t_number, p_frame, p_result });
		}
		End(t_unanswered);
		return t_number;
	}

	// The result that waits for the answer with this number, or nil if none
	// does any more. A page answers in the order it is asked, so a request
	// from before that one that still waits gets no answer: it ends too, as it
	// did when all requests shared one.
	CefRefPtr<MCCefMessageResult> Take(int p_number)
	{
		CefRefPtr<MCCefMessageResult> t_result;
		std::list<Request> t_unanswered;
		{
			std::lock_guard<std::mutex> t_lock(m_mutex);
			std::list<Request>::iterator t_iter = m_requests.begin();
			while (t_iter != m_requests.end() && t_iter->number != p_number)
				++t_iter;
			if (t_iter == m_requests.end())
				return nullptr;
			t_result = t_iter->result;
			t_unanswered.splice(t_unanswered.end(), m_requests, m_requests.begin(), t_iter);
			m_requests.erase(t_iter);
		}
		End(t_unanswered);
		return t_result;
	}

	// The page of this frame is gone: ends the requests it was sent, and those
	// still to come (the frame of a page that crashed stays the browser's until
	// another page is loaded). Returns whether any waited.
	bool EndPage(const CefString &p_frame)
	{
		return EndRequests(p_frame, true);
	}

	// The frame is gone too: nothing can be sent to it any more
	bool EndFrame(const CefString &p_frame)
	{
		return EndRequests(p_frame, false);
	}

	// This frame has a page, for the first time or again
	void StartPage(const CefString &p_frame)
	{
		std::lock_guard<std::mutex> t_lock(m_mutex);
		m_gone_pages.erase(p_frame);
	}

	bool IsPageGone(const CefString &p_frame)
	{
		std::lock_guard<std::mutex> t_lock(m_mutex);
		return m_gone_pages.count(p_frame) != 0;
	}

	// The browser is closed: ends them all
	bool EndAll()
	{
		std::list<Request> t_unanswered;
		{
			std::lock_guard<std::mutex> t_lock(m_mutex);
			t_unanswered.swap(m_requests);
		}
		return End(t_unanswered);
	}

private:
	struct Request
	{
		int number;
		CefString frame;
		CefRefPtr<MCCefMessageResult> result;
	};

	bool EndRequests(const CefString &p_frame, bool p_frame_stays)
	{
		std::list<Request> t_unanswered;
		{
			std::lock_guard<std::mutex> t_lock(m_mutex);
			if (p_frame_stays)
				m_gone_pages.insert(p_frame);
			else
				m_gone_pages.erase(p_frame);
			std::list<Request>::iterator t_iter = m_requests.begin();
			while (t_iter != m_requests.end())
			{
				std::list<Request>::iterator t_this = t_iter++;
				if (t_this->frame == p_frame)
					t_unanswered.splice(t_unanswered.end(), m_requests, t_this);
			}
		}
		return End(t_unanswered);
	}

	// Without a value, and not as an error: a script whose page went away did
	// nothing wrong, and most often it did run
	static bool End(std::list<Request> &p_requests)
	{
		for (std::list<Request>::iterator t_iter = p_requests.begin(); t_iter != p_requests.end(); ++t_iter)
			t_iter->result->SetResult(true, CefString());
		return !p_requests.empty();
	}

	std::mutex m_mutex;
	std::list<Request> m_requests;
	int m_last_number = 0;

	// The frames that are still there, but without a page
	std::set<CefString> m_gone_pages;
};

#endif
