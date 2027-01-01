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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

// MM-2014-02-04: [[ Sqlite382 ]] Define string cmp functions for Windows.
#ifdef _WINDOWS
#define strncasecmp _strnicmp
#define strcasecmp _stricmp
#endif

#include "dbsqlite.h"
#include <sqlitedataset/sqlitedataset.h>

#include <sqlitedecode.h>

#include <assert.h>
#include <errno.h>
#include <stdint.h>

#include <revolution/support.h>

// (The SQLite library throws on an error, and so does the C++ library without memory: what isn't
// caught ends the program)
DBConnection_SQLITE::DBConnection_SQLITE() :
	mIsError(false)
{
	connectionType = CT_SQLITE;
	
	// MW-2014-01-29: [[ Sqlite382 ]] Make sure options are set to defaults (false).
	m_enable_binary = false;
	m_enable_extensions = false;
}

DBConnection_SQLITE::~DBConnection_SQLITE()
{
	disconnect();
}

bool DBConnection_SQLITE::IsBinaryEnabled(void)
{
	return m_enable_binary;
}

static int CountQuestionMarks(const char *p_string)
{
	int t_count = 0;
	for (; *p_string != '\0'; p_string++)
		if (*p_string == '?')
			t_count++;
	return t_count;
}

// Which of two names the database's file has: p_file, or p_old_file, which is what the native
// encoding leaves of it, and was all that older versions had. A letter that the encoding hasn't is a
// "?" there, and one that is written as a letter and an accent is the one letter of both. They made
// databases under such names, which go on working: when only that file is there, it is the one.
static bool IsInOldFile(const char *p_file, const char *p_old_file, bool p_is_uri)
{
	if (strcmp(p_file, p_old_file) == 0)
		return true;

	// (What comes after a "?" is no part of a URI's path, so there is no such file then)
	if (p_is_uri)
		return CountQuestionMarks(p_file) == CountQuestionMarks(p_old_file);

	return !os_file_exists_utf8(p_file) && os_file_exists_utf8(p_old_file);
}

// The database's file as SQLite takes it, in UTF-8. The '/' of a URI are its own, on Windows too
static char *CopyFileFromNative(const char *p_file, bool p_is_uri)
{
	return p_is_uri ? string_to_utf8(p_file) : os_path_to_native_utf8(p_file);
}

static char *CopyFileFromUTF8(const char *p_file, bool p_is_uri)
{
	return p_is_uri ? strdup(p_file) : os_path_utf8_to_native_utf8(p_file);
}

// Only 1 arguments are expected.
//  args[0]: --unused--
//  args[1]: filename of database
//  args[2]: --unused--
//  args[..]: --unused--

Bool DBConnection_SQLITE::connect(char **args, int numargs)
{
	return connectToFile(NULL, args, numargs);
}

Bool DBConnection_SQLITE::connectToFile(const char *p_utf8_file, char **args, int numargs)
{
	Bool ret = False;


	// MW-2014-01-29: [[ Sqlite382 ]] We only need a minimum of one argument.
	if(!isConnected && numargs >= 1) {
        bool t_use_uri = false;
        
		// MW-2014-01-29: [[ Sqlite382 ]] If there's a second argument, then interpret
		//   it as an options string.
		if (numargs >= 2)
		{
			const char *t_start;
			t_start = args[1];
			for(;;)
			{
				// Find the end of the item (delimited by ',').
				const char *t_end;
				t_end = strchr(t_start, ',');
				if (t_end == NULL)
					t_end = t_start + strlen(t_start);
				
				// Check to see if we recognise the option (ignoring ones we don't know
				// anything about).
				if ((t_end - t_start) == 6 && strncasecmp(t_start, "binary", 6) == 0)
					m_enable_binary = true;
				if ((t_end - t_start) == 10 && strncasecmp(t_start, "extensions", 10) == 0)
					m_enable_extensions = true;
                if ((t_end - t_start) == 3 && strncasecmp(t_start, "uri", 3) == 0)
                    t_use_uri = true;
				
				// If the end points to NUL we are done.
				if (*t_end == '\0')
					break;
				
				// Start is the char after the separating ','.
				t_start = t_end + 1;
			}
		}

		// MW-2008-07-29: [[ Bug 6429 ]] Can't connect to databases with accents in the path.
		//   This occurs because the SQLite functions expect UTF-8 and we are currently passing
		//   then native encoded strings.
		bool t_is_uri = t_use_uri && strncmp(args[0], "file:", 5) == 0;
		ExternalOwned<char> fname(CopyFileFromNative(args[0], t_is_uri)), t_utf8_file;
		if (fname && p_utf8_file != NULL) // (A revDB of an older version has none)
			t_utf8_file.reset(CopyFileFromUTF8(p_utf8_file, t_is_uri));
		if (!fname || (p_utf8_file != NULL && !t_utf8_file))
		{
			setNoMemory();
			return False;
		}
		if (t_utf8_file && !IsInOldFile(t_utf8_file.get(), fname.get(), t_is_uri))
			fname = std::move(t_utf8_file);

		try
		{
			mDB.setDatabase(fname.get());
			if(mDB.connect(t_use_uri) == DB_CONNECTION_NONE)
			{
				ret = False;
			}
			else
			{
				ret = True;
				isConnected = True;
				
				// MW-2014-01-29: [[ Sqlite382 ]] Now we have a handle, configure extension
				//   loading.
				sqlite3_enable_load_extension(mDB . getHandle(), m_enable_extensions ? 1 : 0);
			}
		}
		catch(DbErrors &e)
		{
			mIsError = true;
			setErrorStr(e.getMsg());
		}
		catch(...) // (DbNoMemory, or C++'s own)
		{
			setNoMemory();
		}
	}
	return ret;
}

const char *DBConnection_SQLITE::getconnectionstring()
{
	return DB_SQLITE_STRING;
}

void DBConnection_SQLITE::disconnect()
{
	MDEBUG0("SQLite::disconnect\n");
	if(isConnected) {
		//close all open cursors from this connection
		closeCursors();

		//close mysql connection
		mDB.disconnect();
		isConnected = False;
	}
}

/*Method to execute quick and fast sql statements like UPDATE and INSERT
Inputs:
query- string containing sql query
qlength - length of query (for binary data). if 0 then assume null terminated.
affectedrows - will recieve number of rows updated or inserted
Output: False on error
*/
Bool DBConnection_SQLITE::sqlExecute(char *query, DBString *args, int numargs, unsigned int &affectedrows)
{
	MDEBUG0("SQLite::sqlExecute\n");
	Bool ret = True;

	if (!isConnected)
		return ret;
	else
	{
		char *newquery = query;
		int qlength = (int)strlen(query);

		MDEBUG("args=%d, numargs=%d\n", args != 0);

		ExternalOwned<char> t_made_query;
		if(numargs > 0)
		{
			int newsize;
			t_made_query.reset(BindVariables(query, qlength, args, numargs, newsize));
			newquery = t_made_query.get();
			if (newquery == NULL)
				return False;
		}

		int rv = basicExec(newquery, &affectedrows);

		if(rv != SQLITE_OK)
		{
			// MW-2008-07-29: [[ Bug 6639 ]] Executing a query doesn't return meaningful error messages.
			//   Make sure we only use a generic string if an error hasn't been set.
			if (!mIsError)
			{
				mIsError = true;
				setErrorStr("Unable to execute query");
			}
			ret = False;
		}
		else
			mIsError = false;
	}
	
	return ret;
}


/*Method to execute sql statements like SELECT and return Cursor
Inputs:
query- string containing sql query
qlength - length of query (for binary data). if 0 then assume null terminated.
Output: NULL cursor on error
*/
DBCursor *DBConnection_SQLITE::sqlQuery(char *query, DBString *args, int numargs, int p_rows)
{
	DBCursor_SQLITE *ret = 0;
	unsigned int qlength;
	char *newquery = (char *)query;

#ifndef NDEBUG
	MDEBUG0("SQLite::sqlQuery\n");
	MDEBUG("Numargs=[%d]\n", numargs);
	MDEBUG("Query=[%s]\n", query);
	
	for(int i = 0; i < numargs; i++) {
		MDEBUG("Args[%d]=[%s]\n", i);
	}
#endif
	
	if (!isConnected)
		return NULL;

	//if null terminated (qlength = 0) then calculate length of query
	qlength = (unsigned int)strlen(query);
	//execute query and check for error

	ExternalOwned<char> t_made_query;
	if(numargs) {
		int newsize;
		t_made_query.reset(BindVariables(query, qlength, args, numargs, newsize));
		newquery = t_made_query.get();
		if (newquery == NULL)
			return NULL;
	}

	try {
		ret = new DBCursor_SQLITE(mDB, m_enable_binary);
		Dataset *ds = ret->getDataset();

		ds->query(newquery);
		//try to open cursor..on error delete invalid cursor object and exit with error
		if(!ret->open((DBConnection *)this)) {
			if (ret->isOutOfMemory())
				setNoMemory();
			else
			{
				mIsError = true;
				setErrorStr("Unable to open query");
			}
			delete ret;
			ret = 0;
		} else
			addCursor(ret); //add to cursor list

	} catch(DbErrors &e) {
		MDEBUG0("\n\n --- CAUGHT ERROR --- \n");
		mIsError = true;
		setErrorStr(e.getMsg());
		delete ret;
		ret = 0;
	} catch(...) { // (DbNoMemory, or C++'s own)
		setNoMemory();
		delete ret;
		ret = 0;
	}

	return ret;
}

/*IsError-True on error*/
Bool DBConnection_SQLITE::IsError()
{
	return mIsError;
}

/*getErrorMessage- return error string*/
char *DBConnection_SQLITE::getErrorMessage(Bool p_last)
{
    // AL-2013-11-08 [[ Bug 11149 ]] Make sure most recent error string is available to revDatabaseConnectResult
	if(p_last || mIsError)
    {
        if (m_error != 0)
        {
            if (p_last != kDBErrorStaysUnread)
                mIsError = false;
            return m_error;
        }
    }
    
    return (char*)DBNullValue;
}

static char num2nibble(int p_nibble)
{
	if (p_nibble < 10)
		return '0' + p_nibble;
	return 'A' + (p_nibble - 10);
}

bool queryCallback(void *p_context, int p_placeholder, DBBuffer& p_output)
{
	QueryMetadata *t_query_metadata;
	t_query_metadata = (QueryMetadata *)p_context;
    
    
    // SN-2015-06-01: [[ Bug 15416 ]] Make sure that we don't access an out-of-
    //  bounds placeholder. (A number too large for an int can be negative here.)
    if (p_placeholder < 1 || p_placeholder > t_query_metadata -> argument_count)
        return false;

	DBString t_parameter_value;
	t_parameter_value = t_query_metadata -> arguments[p_placeholder - 1];

	// MW-2014-01-29: [[ Sqlite382 ]] A binary value is a BLOB literal, X'<hex>', if the connection
	//   was opened so. Otherwise it is encoded, and quoted as a text is.
	bool t_is_blob;
	t_is_blob = t_parameter_value . isbinary &&
		((DBConnection_SQLITE *)t_query_metadata -> connection) -> IsBinaryEnabled();

	if (!p_output . append(t_is_blob ? "X'" : "'", t_is_blob ? 2 : 1))
		return false;

	if (t_is_blob)
	{
		if (!p_output . ensure(2 * (size_t)t_parameter_value . length))
			return false;

		char *t_buffer;
		t_buffer = p_output . getFrontier();
		for(int i = 0; i < t_parameter_value . length; i++)
		{
			*t_buffer++ = num2nibble(((unsigned)t_parameter_value . sptr[i] & 0xff) >> 4);
			*t_buffer++ = num2nibble(((unsigned)t_parameter_value . sptr[i]) & 0xf);
		}
		p_output . advance(2 * t_parameter_value . length);
	}
	else if (t_parameter_value . isbinary)
	{
		// According to documentation in sqlitedecode.cpp, this is the required size of output buffer
		if (!p_output . ensure((size_t)(2 + (257 * (int64_t)t_parameter_value . length) / 254)))
			return false;
		p_output . advance(sqlite_encode_binary((const unsigned char *)t_parameter_value . sptr, t_parameter_value . length, (unsigned char *)p_output . getFrontier()));
	}
	else
	{
		// A text goes as far as its first null char, and each quote in it is doubled
		const char *t_start, *t_end, *t_quote;
		t_start = t_parameter_value . sptr;
		t_end = (const char *)memchr(t_start, '\0', t_parameter_value . length);
		if (t_end == NULL)
			t_end = t_start + t_parameter_value . length;
		while ((t_quote = (const char *)memchr(t_start, '\'', t_end - t_start)) != NULL)
		{
			if (!p_output . append(t_start, t_quote + 1 - t_start) ||
				!p_output . append("'", 1))
				return false;
			t_start = t_quote + 1;
		}
		if (!p_output . append(t_start, t_end - t_start))
			return false;
	}

	return p_output . append("'", 1);
}


/*BindVariables-parses querystring and binds variables*/
char *DBConnection_SQLITE::BindVariables(char *p_query, int p_query_length, DBString *p_arguments, int p_argument_count, int &r_new_query_length)
{
	char *t_parsed_query;
	t_parsed_query = p_query;

	int t_parsed_query_length;
	t_parsed_query_length = p_query_length;

	if (p_argument_count != 0)
	{
		QueryMetadata t_query_metadata;
		t_query_metadata . argument_count = p_argument_count;
		t_query_metadata . arguments = p_arguments;
		t_query_metadata . connection = this;

		DBBuffer t_query_buffer(t_parsed_query_length + 1);

		// (A placeholder that has no value is left out, which SQLite gives an error for)
		if (!processQuery(p_query, t_query_buffer, queryCallback, &t_query_metadata) ||
			!t_query_buffer . append("\0", 1))
		{
			setNoMemory();
			return NULL;
		}

		t_parsed_query_length = t_query_buffer . getSize();
		t_parsed_query = t_query_buffer . grab();
	}

	r_new_query_length = t_parsed_query_length;
	return t_parsed_query;
}

void DBConnection_SQLITE::getTables(char *buffer, int *bufsize)
{
	int rowseplen = 1;
	char rowsep[] = "\n";
	char **result;
	int rows;
	int rv;
	char *errmsg = NULL;
	int maxlen = *bufsize;
	int usedlen = 0;
	char *bufptr = buffer;
	
	// OK-2010-02-18: [[Bug 8620]] - Calculate the buffer size properly...
	if (buffer)
		memset(buffer,0,*bufsize);

	rv = sqlite3_get_table(mDB.getHandle(),
		"SELECT name FROM sqlite_master "
		"WHERE type IN ('table','view') "
		"UNION ALL "
		"SELECT name FROM sqlite_temp_master "
		"WHERE type IN ('table','view') "
		"ORDER BY 1",
		&result, &rows, 0, &errmsg);

	if (errmsg)
	{
		mIsError = true;
		setErrorStr(errmsg);
		sqlite3_free(errmsg);
	}

	
	if (rv == SQLITE_OK)
	{
		for(int i = 1; i <= rows; i++)
		{
			if (result[i] == 0) 
				i = rows + 1; // break
			else
			{
				int l = (int)strlen(result[i]);
				if (buffer && ((l + usedlen + rowseplen + 1) > maxlen))
					i = rows + 1; // break
				else
				{
					if (!buffer)
					{
						usedlen = usedlen + l + rowseplen;
					}
					else
					{
						memcpy(bufptr, result[i], l);
						bufptr += l;
						usedlen += l;

						memcpy(bufptr, rowsep, rowseplen);
						bufptr += rowseplen;
						usedlen += rowseplen;
					}
				}
			}
		}

		// OK-2010-02-18: [[Bug 8621]] - Replace trailing return with null.
		if ((rows != 0) && buffer && (usedlen < maxlen))
			*(bufptr - 1) = '\0';
	}
	sqlite3_free_table(result);
	*bufsize = rv != SQLITE_NOMEM ? usedlen + 1 : -1;
}

int exec_callback(void *p_context, int p_column_count, char **p_values, char **p_names) 
{
	if (p_values != NULL)
	{
		int *i = (int *)p_context;
		*i = *i +1;
	}
	return 0;
}

void dataChangeCallback(void *p_context, int p_statement_type, char const *p_database, char const *p_table, sqlite_int64 p_row_id)
{
	int *t_context;
	t_context = (int *)p_context;

	*t_context = *t_context + 1;
}

int DBConnection_SQLITE::basicExec(const char *q, unsigned int *rows)
{
	char *err = NULL;
	int t_return_value = 0;

	if (rows == NULL)
		t_return_value = sqlite3_exec(mDB.getHandle(), q, 0, 0, &err);
	else 
	{
		int t_changed_row_count;
		t_changed_row_count = 0;
		sqlite3_update_hook(mDB.getHandle(),dataChangeCallback, &t_changed_row_count);

		*rows = 0;
		t_return_value = sqlite3_exec(mDB.getHandle(), q, exec_callback, rows, &err);

		sqlite3_update_hook(mDB.getHandle(), NULL, NULL);
		
		// OK-2007-07-13: NOTE: When executing a delete query with no WHERE clause, SQLite deletes
		// and recreates the table, meaning that the row count will end up being 0 when it shouldnt be.

		// If *rows != 0 then rows was populated by the exec_callback function, which implies that the query
		// has returned a result set. As we are only executing the query here, we return 0 as the number of affected rows.
		if (*rows != 0)
			*rows = 0;
		else
			*rows = t_changed_row_count;
	}

	if (t_return_value != SQLITE_OK) 
	{
		mIsError = true;
		if (err != NULL)
			setErrorStr(err);
		else if (t_return_value == SQLITE_NOMEM)
			setNoMemory();
		else
			setErrorStr(sqlite3_errstr(t_return_value));
		sqlite3_free(err);
	}

	return t_return_value;
}

void DBConnection_SQLITE::setErrorStr(const char *msg)
{
	MDEBUG("\nsetErrorStr(%s)\n", msg);

	errorMessageSet(msg);
}

void DBConnection_SQLITE::setNoMemory()
{
	mIsError = true;
	setErrorStr(DBNoMemory);
}

void DBConnection_SQLITE::transBegin() 
{
	MDEBUG0("SQLite::transBegin\n");
	if(isConnected)
		basicExec("begin");
}

void DBConnection_SQLITE::transCommit()
{
	MDEBUG0("SQLite::transCommit\n");
	if(isConnected)
		basicExec("commit");
}

void DBConnection_SQLITE::transRollback()
{
	MDEBUG0("SQLite::transRollback\n");
	if(isConnected)
		basicExec("rollback");
}


