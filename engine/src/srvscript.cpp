/* Copyright (C) 2003-2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026), Mark Wieder (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "exec.h"
#include "scriptpt.h"
#include "newobj.h"
#include "oxterror.h"
#include "oxtstring.h"
#include "scriptflow.h"
#include "hndlrlst.h"
#include "handler.h"
#include "keywords.h"
#include "debug.h"
#include "stack.h"
#include "cmds.h"
#include "variable.h"


#include "system.h"
#include "srvscript.h"

////////////////////////////////////////////////////////////////////////////////

OXTServerScript::OXTServerScript(void)
{
	m_files = NULL;
	m_ctxt = NULL;
	m_include_depth = 0;
	m_current_file = nil;
	
	// MW-2013-11-08: [[ RefactorIt ]] This varref is created when hlist is.
	m_it = nil;
}

OXTServerScript::~OXTServerScript(void)
{
	while(m_files != NULL)
	{
		File *t_file;
		t_file = m_files;
		m_files = m_files -> next;

        // Closing a OXTMemoryMappedFileHandle calls unmap()
        // and thus deallocates the memory mapped - which is what's stored in t_file -> script
        if (t_file -> handle != NULL)
            t_file -> handle -> Close();
        else
            delete [] t_file -> script;

		delete t_file;
	}
	
	// MW-2013-11-08: [[ RefactorIt ]] Dispose of the it varref.
	delete m_it;
}

////////////////////////////////////////////////////////////////////////////////

void OXTServerScript::ListFiles(OXTStringRef &r_string)
{
	OXTListRef t_list;
	OXTMust(OXTListCreateMutable('\n', t_list));
	for(File *t_file = m_files; t_file != NULL; t_file = t_file -> next)
		OXTMust(OXTListAppend(t_list, *t_file->filename));
	
	OXTMust(OXTListCopyAsStringAndRelease(t_list, r_string));
}

// SN-2014-09-05: [[ Bug 13378 ]] Added forgotten function GetIt
OXTVarref* OXTServerScript::GetIt()
{
    return m_it;
}

OXTServerScript::File *OXTServerScript::FindFile(OXTStringRef p_filename, bool p_add)
{
	// First resolve the filename.

	OXTAutoStringRef t_resolved_filename;
	if (!OXTsystem -> ResolvePath(p_filename, &t_resolved_filename))
		return NULL;
	
	// Look through the file list...
	File *t_file;
	for(t_file = m_files; t_file != NULL; t_file = t_file -> next)
        if (OXTStringIsEqualTo(*t_file -> filename, *t_resolved_filename, kOXTStringOptionCompareExact))
			break;
	
	// If we are here the file doesn't exist (yet). If we aren't in
	// adding mode, then just return nil.
	if (t_file != NULL || !p_add)
	{
		return t_file;
	}

	// Create a new entry.
	t_file = new (nothrow) File;
	OXTMust(t_file != nullptr);
	t_file -> next = m_files;
    t_file -> filename = OXTValueRetain(*t_resolved_filename);
	t_file -> index = m_files == NULL ? 1 : m_files -> index + 1;
	t_file -> script = NULL;
	t_file -> handle = NULL;
	
	return t_file;
}

// OXT-Beyond: the statements of a line of a server script's top level, as
// a chain, from the one whose first token sp has just read (of type p_type)
// to the last that starts on the line. A statement can end before its line
// does ("get tText matches wildcard tPattern" was "get tText", then a
// statement "matches wildcard tPattern"), and ParseNextStatement then reads
// the rest of the line as the next statement: here, a next statement that
// starts on the line is read with the first, the same way, and anything
// else is left to ParseNextStatement, as before.
static Parse_stat OXTServerScriptParseLine(OXTScriptPoint& sp, Symbol_type p_type, OXTStatement*& r_statements)
{
	r_statements = NULL;
	OXTStatement *t_last = NULL;
	Symbol_type t_type;
	t_type = p_type;
	for(;;)
	{
		Parse_stat t_stat;
		t_stat = PS_NORMAL;

		OXTStatement *t_statement;
		t_statement = NULL;

		const LT *t_symbol;
		if (sp . lookup(SP_COMMAND, t_symbol) == PS_NORMAL)
		{
			// It's a statement
			if (t_symbol -> type == TT_STATEMENT)
			{
				t_statement = OXTN_new_statement(t_symbol -> which);
				
				if (t_statement -> parse(sp) != PS_NORMAL)
				{
					sp.adderror(PE_SCRIPT_BADSTATEMENT);
					t_stat = PS_ERROR;
				}
			}
			else
			{
				sp.adderror(PE_SCRIPT_NOTSTATEMENT);
				t_stat = PS_ERROR;
			}
		}
		else if (t_type == ST_ID)
		{
			// Treat it as a call
			t_statement = new (nothrow) OXTComref(sp . gettoken_nameref());
			if (t_statement -> parse(sp) != PS_NORMAL)
			{
				sp.adderror(PE_SCRIPT_BADCOMMAND);
				t_stat = PS_ERROR;
			}
		}
		else
		{
			sp.adderror(PE_SCRIPT_NOTCOMMAND);
			t_stat = PS_ERROR;
		}

		if (t_stat != PS_NORMAL)
		{
			delete t_statement;
			return t_stat;
		}

		if (t_last != NULL)
			t_last -> setnext(t_statement);
		else
			r_statements = t_statement;
		t_last = t_statement;

		// Whether a statement starts next on the line (a copy looks, so that
		// sp is as it was whatever comes)
		OXTScriptPoint t_next(sp);
		const LT *t_next_symbol;
		if (t_next . next(t_type) != PS_NORMAL || t_type == ST_DATA ||
			t_next . lookup(SP_HANDLER, t_next_symbol) == PS_NORMAL ||
			(t_next . lookup(SP_COMMAND, t_next_symbol) != PS_NORMAL && t_type != ST_ID))
			return PS_NORMAL;
		sp . next(t_type);
	}
}

// A line of a server script's top level that parses without the syntax
// from HyperXTalk parses as it did; only one that does not is read again
// with it (OXTNewSyntaxRetry). As with a handler, but a line, not a
// statement: the statements on a line that held "get tText matches wildcard
// tPattern" parsed (and so does "get tText") until the one that started
// with "matches" failed
static void OXTServerScriptDeleteLine(OXTStatement*& x_statements)
{
	if (x_statements != NULL)
		x_statements -> deletestatements(x_statements);
	x_statements = NULL;
}

static Parse_stat OXTServerScriptParseLineAgain(OXTScriptPoint& sp, Symbol_type p_type, OXTStatement*& r_statements)
{
	OXTNewSyntaxRetry t_retry(sp);
	Parse_stat t_stat;
	t_stat = OXTServerScriptParseLine(sp, p_type, r_statements);
	if (t_retry . Failed(t_stat) && t_retry . Again())
	{
		OXTServerScriptDeleteLine(r_statements);
		t_stat = OXTServerScriptParseLine(sp, p_type, r_statements);
		if (t_retry . Failed(t_stat))
		{
			OXTServerScriptDeleteLine(r_statements);
			t_retry . Undo();
			t_stat = OXTServerScriptParseLine(sp, p_type, r_statements);
			t_retry . Finish(t_stat);
		}
	}

	if (t_stat != PS_NORMAL)
		OXTServerScriptDeleteLine(r_statements);

	return t_stat;
}

Parse_stat OXTServerScript::ParseNextStatement(OXTScriptPoint& sp, OXTStatement*& r_statement)
{
	Parse_stat t_stat;
	t_stat = PS_NORMAL;

	// The next token type/symbol.
	Symbol_type t_type;
	const LT *t_symbol;
	
	// If we end up parsing a statement, it will be stored here.
	OXTStatement *t_statement;
	t_statement = NULL;

	// Loop until we either encounter a non-normal parse state, or have a statement
	// to return.
	while(t_stat == PS_NORMAL && t_statement == NULL)
	{
		t_stat = sp . next(t_type);
		if (t_stat == PS_NORMAL)
		{
			if (t_type == ST_DATA)
			{
				// A data token turns into an Echo command.
				t_statement = new (nothrow) OXTEcho;
				if (t_statement != NULL && t_statement -> parse(sp) != PS_NORMAL)
				{
					sp.adderror(PE_SCRIPT_BADECHO);
					t_stat = PS_ERROR;
				}
			}
			else if (sp . lookup(SP_HANDLER, t_symbol) == PS_NORMAL)
			{
				// Its a handler or variable definition
				if (t_symbol -> type == TT_HANDLER)
				{
					bool t_is_private;
					t_is_private = false;
					
					if (t_symbol -> which == HT_PRIVATE)
					{
						t_is_private = true;
						
						sp . next(t_type);
						if (sp . lookup(SP_HANDLER, t_symbol) != PS_NORMAL)
							t_symbol = nil;
							
					}
					if (t_symbol != nil && (t_symbol -> which == HT_MESSAGE || t_symbol -> which == HT_FUNCTION))
					{
						OXTHandler *t_new_handler;
						t_new_handler = new (nothrow) OXTHandler((uint1)t_symbol -> which, t_is_private);
						t_new_handler -> setfileindex(m_current_file -> index);

						// OXT-Beyond: as in OXTHandlerlist::parse, a handler
						// that compiles without the syntax from HyperXTalk
						// compiles as it did (OXTNewSyntaxRetry)
						OXTNewSyntaxRetry t_retry(sp);
						Parse_stat t_parsed;
						t_parsed = t_new_handler -> parse(sp, false);
						if (t_retry . Failed(t_parsed) && t_retry . Again())
						{
							delete t_new_handler;
							t_new_handler = new (nothrow) OXTHandler((uint1)t_symbol -> which, t_is_private);
							t_new_handler -> setfileindex(m_current_file -> index);
							t_parsed = t_new_handler -> parse(sp, false);

							// (One whose name is taken fails, as below, so is
							// read as before too)
							if (t_retry . Failed(t_parsed) ||
								gethandlers() -> hashandler((Handler_type)t_symbol -> which, t_new_handler -> getname()))
							{
								sp . sethandler(NULL);
								delete t_new_handler;
								t_retry . Undo();
								t_new_handler = new (nothrow) OXTHandler((uint1)t_symbol -> which, t_is_private);
								t_new_handler -> setfileindex(m_current_file -> index);
								t_parsed = t_new_handler -> parse(sp, false);
								t_retry . Finish(t_parsed);
							}
						}

						if (t_parsed == PS_NORMAL && !gethandlers() -> hashandler((Handler_type)t_symbol -> which, t_new_handler -> getname()))
						{
							sp . sethandler(NULL);
							gethandlers() -> addhandler((Handler_type)t_symbol -> which, t_new_handler);
						}
						else
						{
							sp . sethandler(NULL);
							delete t_new_handler;
							sp.adderror(PE_SCRIPT_BADHANDLER);
							t_stat = PS_ERROR;
						}
					}
					else
					{
						sp.adderror(PE_SCRIPT_BADHANDLERTYPE);
						t_stat = PS_ERROR;
					}
				}
				else if (t_symbol -> type == TT_VARIABLE)
				{
					sp.sethandler(NULL);
					switch (t_symbol -> which)
					{
						case S_GLOBAL:
							t_statement = new (nothrow) OXTGlobal;
							break;
						case S_LOCAL:
							t_statement = new (nothrow) OXTLocalVariable;
							break;
						case S_CONSTANT:
							t_statement = new (nothrow) OXTLocalConstant;
							break;
						default:
							t_statement = NULL;
							break;
					}
					
					if (t_statement != NULL && t_statement->parse(sp) != PS_NORMAL)
					{
						sp.adderror(PE_SCRIPT_BADVAR);
						t_stat = PS_ERROR;
					}
				}
			}
			else
			{
				// A statement, or a call; OXT-Beyond: and those that follow
				// it on its line (OXTServerScriptParseLine)
				t_stat = OXTServerScriptParseLineAgain(sp, t_type, t_statement);
			}
		}
		else if (t_stat == PS_EOF)
		{
			// Nothing to do - end of input.
		}
		else if (t_stat == PS_EOL)
		{
			t_stat = sp . skip_eol();
			if (t_stat != PS_NORMAL)
			{
				sp.adderror(PE_SCRIPT_BADEOL);
				t_stat = PS_ERROR;
			}
		}
		else
		{
			sp.adderror(PE_SCRIPT_BADCHAR);
			t_stat = PS_ERROR;
		}
	}

	if (t_stat == PS_NORMAL)
		r_statement = t_statement;
	else
		delete t_statement;

	return t_stat;
}

// MW-2009-06-02: Add support for 'require' style includes.
bool OXTServerScript::Include(OXTExecContext& ctxt, OXTStringRef p_filename, bool p_require)
{
	if (OXTStringIsEmpty(p_filename))
	{
		OXTeerror->add(EE_INCLUDE_BADFILENAME, 0, 0, p_filename);
		return false;
	}

	OXTHandlerlist *t_handlers;
	t_handlers = m_script . EnsureHandlers();
	
	if (m_ctxt == NULL)
	{
		m_ctxt = new (nothrow) OXTExecContext(this, t_handlers, NULL);
		// MW-2013-11-08: [[ RefactorIt ]] Make sure we have an 'it' var in global context.
		OXTMust(t_handlers -> newvar(OXTN_it, nil, &m_it, False));
	}

	// Save the old default folder
	// OXT-Beyond: there may be none, or none that has a name in the system's encoding. Every
	// page that was asked for in such a folder ended the engine with a crash.
	OXTAutoStringRef t_old_folder;
	bool t_has_old_folder;
	t_has_old_folder = OXTsystem->GetCurrentFolder(&t_old_folder);

	if (m_current_file != nil)
    {
		// Set the default folder to the folder containing the current script
		OXTAutoStringRef t_full_path;
		
		uindex_t t_last_separator;
		if (OXTsystem->LongFilePath(*m_current_file -> filename, &t_full_path) &&
			OXTStringLastIndexOfChar(*t_full_path, '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_last_separator))
		{
			OXTAutoStringRef t_folder;
			OXTMust(OXTStringCopySubstring(*t_full_path, OXTRangeMake(0, t_last_separator), &t_folder));
			OXTsystem->SetCurrentFolder(*t_folder);
		}
	}

	// Look for the file
	File *t_file;
	t_file = FindFile(p_filename, true);
	if (t_file != NULL && t_file -> index == 1)
	{
		setfilename(*t_file -> filename);
	}

	// Set back the old default folder
	if (t_has_old_folder)
		OXTsystem->SetCurrentFolder(*t_old_folder);

	if (t_file == NULL)
	{
		OXTeerror -> add(EE_INCLUDE_FILENOTFOUND, 0, 0, p_filename);
		return false;
	}

	// If we are 'requiring' and the script is already loaded, we are done.
	// OXT-Beyond: without deleting t_file. A file whose script is loaded is
	// one of m_files (the load below links it in), so the delete that was
	// here freed a node of that list, and the engine crashed on its next
	// walk of it: the second "require" of a file ended every page that did
	// it (LiveCode Community 9.6.3's server engine crashes the same way).
	if (t_file -> script != NULL && p_require)
		return true;
	
	// If the file isn't open yet, open it
	if (t_file -> script == NULL)
	{
		OXTAutoDataRef t_file_contents;

		if (!OXTS_loadbinaryfile (*t_file->filename,
								 &t_file_contents))
		{
			OXTeerror -> add(EE_INCLUDE_FILENOTFOUND, 0, 0, *t_file -> filename);
			delete t_file;
			return false;
		}

		uindex_t t_length;
		t_length = OXTDataGetLength (*t_file_contents);
		t_file -> script = new (nothrow) char[t_length + 1];
		if (t_file -> script == nullptr)
		{
			OXTeerror -> add(EE_NO_MEMORY, 0, 0);
			delete t_file;
			return false;
		}

		OXTMemoryCopy (t_file -> script,
					  OXTDataGetBytePtr (*t_file_contents),
					  t_length);
		/* Ensure trailing nul */
		t_file -> script[t_length] = 0;

		m_files = t_file;
	}
	
	// Save the old file index
	File *t_old_file;
	t_old_file = m_current_file;
	
	// Set the current one.
	m_current_file = t_file;
	
    // MERG 2013-12-24: [[ Shebang ]] Don't use tagged mode in script files
    bool t_is_script_file;
    t_is_script_file = false;
    if (t_file -> script[0] == '#' && t_file -> script[1] == '!')
        t_is_script_file = true;
    
    // MW-2014-10-24: [[ Bug 13730 ]] When in script file mode, we check the second
    //   line for a match to the RE "coding[=:]\s*([-\w.]+)" and take this to be the
    //   source encoding.
    OXTStringEncoding t_encoding;
    t_encoding = kOXTStringEncodingNative;
    if (t_is_script_file)
    {
        char *t_end_of_first_line;
        t_end_of_first_line = strchr(t_file -> script, '\n');
        if (t_end_of_first_line != NULL)
        {
            t_end_of_first_line += 1;
            if (t_end_of_first_line[0] == '\r')
                t_end_of_first_line += 1;
            if (t_end_of_first_line[0] == '#')
            {
                const char *t_end_of_second_line;
                t_end_of_second_line = strchr(t_end_of_first_line, '\n');
                if (t_end_of_second_line == NULL)
                    t_end_of_second_line = t_end_of_first_line + strlen(t_end_of_first_line);
                
                OXTAutoStringRef t_line;
                OXTMust(OXTStringCreateWithNativeChars((const char_t *)t_end_of_first_line, t_end_of_second_line - t_end_of_first_line, &t_line));

                OXTAutoStringRef t_encoding_str;
                
                regexp *t_regexp;
                t_regexp = OXTR_compile(OXTSTR("coding[=:]\\s*([-\\w.]+)"), false);
                if (t_regexp != NULL)
                {
                    if (OXTR_exec(t_regexp, *t_line, OXTRangeMake(0, OXTStringGetLength(*t_line))) != 0 &&
                        t_regexp -> matchinfo[1] . rm_so != -1)
                    {
                        uindex_t t_start, t_length;
                        t_start = t_regexp->matchinfo[1].rm_so;
                        t_length = t_regexp->matchinfo[1].rm_eo - t_start;
                        OXTMust(OXTStringCopySubstring(*t_line, OXTRangeMake(t_start, t_length), &t_encoding_str));
                    }
                }
                
                if (*t_encoding_str != NULL)
                    OXTStringsEvalTextEncoding(*t_encoding_str, t_encoding);
            }
        }
    }
    
    OXTAutoStringRef t_file_script;
    if (!OXTStringCreateWithBytes((const byte_t *)t_file -> script, OXTCStringLength(t_file -> script), t_encoding, false, &t_file_script))
	{
		OXTeerror -> add(EE_NO_MEMORY, 0, 0);
		m_current_file = t_old_file;
		return false;
	}
	OXTScriptPoint sp(this, t_handlers, *t_file_script);

    if (!t_is_script_file)
        sp . allowtags(True);
	
	// The statement chain that will executed.
	OXTStatement *t_statements, *t_last_statement;
	t_statements = t_last_statement = nil;

	// Clear any parse errors
	OXTperror -> clear();

	// Parse the statements
	Parse_stat t_stat;
	for(;;)
	{	
		// If we end up parsing a statement, it will be stored here.
		OXTStatement *t_statement;
		t_statement = NULL;

		// Fetch the next statement (if any).
		t_stat = ParseNextStatement(sp, t_statement);
	
		// If we got a statement, append it to the chain.
		// OXT-Beyond: or the statements of a line (ParseNextStatement)
		if (t_statement != nil)
		{
			if (t_last_statement != nil)
				t_last_statement -> setnext(t_statement);
			else
				t_statements = t_statement;

			t_last_statement = t_statement;
			while (t_last_statement -> getnext() != nil)
				t_last_statement = t_last_statement -> getnext();
		}
		else if (t_stat == PS_EOF)
		{
			t_stat = PS_NORMAL;
			break;
		}
		else
			break;
	}

	////
	
	// We are about to start execution from a new file so increase the include
	// depth.
	m_include_depth += 1;	
	
	// Execute any statements
	if (t_stat == PS_NORMAL && t_statements != nil)
	{
		OXTStatement *t_statement;
		t_statement = t_statements;
		while(t_stat == PS_NORMAL && !OXTExitToTop::IsAsked() && t_statement != nil)
		{
			if (OXTScriptDebugger::IsFollowing())
				OXTB_trace(*m_ctxt, t_statement -> getline(), t_statement -> getpos());
			
			if (!OXTExitToTop::IsAsked())
			{
				m_ctxt -> SetLineAndPos(t_statement -> getline(), t_statement -> getpos());
				
				Exec_stat t_exec_stat;
				t_statement -> exec_ctxt(*m_ctxt);
				t_exec_stat = m_ctxt -> GetExecStat();
				m_ctxt -> IgnoreLastError();
				
				// Throw an error in the debugger
				if (t_exec_stat != ES_NORMAL)
					t_exec_stat = OXTB_retrystatement(*m_ctxt, t_statement, EE_HANDLER_BADSTATEMENT);
				
				if (t_exec_stat != ES_NORMAL)
				{
					// Flag an error.
					t_stat = PS_ERROR;
					
					break;
				}
			}

			t_statement = t_statement -> getnext();
		}

		t_statements -> deletestatements(t_statements);
	}
	
	// Reduce the include depth.
	m_include_depth -= 1;
	
	////

	// Report a parse error, if any. Otherwise append a file index.
	if (t_stat == PS_ERROR && !OXTperror -> isempty())
	{
		char t_buffer[U4L];
		snprintf(t_buffer, sizeof(t_buffer), "%u", t_file -> index);
		OXTeerror -> add(EE_SCRIPT_SYNTAXERROR, 0, 0, t_buffer);
		OXTeerror -> append(*OXTperror);
		OXTeerror -> add(EE_SCRIPT_SYNTAXERROR, 0, 0);
		OXTperror -> clear();
		
		// Throw an error in the debugger
		if (OXTB_wantserror())
			OXTB_error(*m_ctxt, 0, 0, EE_SCRIPT_SYNTAXERROR);
	}
	else
	{
		char t_buffer[U4L];
		snprintf(t_buffer, sizeof(t_buffer), "%u", t_file -> index);
		OXTeerror -> add(EE_SCRIPT_FILEINDEX, 0, 0, t_buffer);
	}

	////


	// Set back the old file index.
	m_current_file = t_old_file;
	
	return t_stat == PS_NORMAL;
}

uint32_t OXTServerScript::GetIncludeDepth(void)
{
	return m_include_depth;
}

////////////////////////////////////////////////////////////////////////////////
