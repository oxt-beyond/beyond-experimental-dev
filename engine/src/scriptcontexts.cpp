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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "scriptcontexts.h"

////////////////////////////////////////////////////////////////////////////////

MCExecContext *MCScriptContexts::s_contexts[MCScriptContexts::kMost];
uindex_t MCScriptContexts::s_count = 0;
uindex_t MCScriptContexts::s_debugged = UINDEX_MAX;

MCExecContext *MCScriptCaller::s_caller = nullptr;

////////////////////////////////////////////////////////////////////////////////

MCExecContext *MCScriptContexts::GetDebugged(void)
{
	return s_debugged < s_count ? s_contexts[s_debugged] : nullptr;
}

void MCScriptContexts::SetDebugged(uindex_t p_index)
{
	s_debugged = p_index;
}

void MCScriptContexts::SetNoneDebugged(void)
{
	s_debugged = UINDEX_MAX;
}

////////////////////////////////////////////////////////////////////////////////

bool MCScriptCaller::IsScript(void)
{
	// (A page of the server's has no handler, but it has a list of them)
	return s_caller != nullptr &&
			(s_caller->GetHandler() != nullptr || s_caller->GetHandlerList() != nullptr);
}

MCMessageCaller::MCMessageCaller(MCObject *p_target)
	: m_target(MCScriptCaller::Get() == nullptr ? new MCExecContext(p_target, nullptr, nullptr) : nullptr),
	  m_ctxt(m_target ? **m_target : *MCScriptCaller::Get()),
	  m_caller(m_ctxt)
{
}

////////////////////////////////////////////////////////////////////////////////
