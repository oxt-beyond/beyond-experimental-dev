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

/* A pretend ODBC driver for the tests of thirdparty/libiodbc
   (test_iodbc.py): it answers every connection string and every query with
   the same table of three rows. It is compiled as each kind of driver that
   iODBC treats in its own way:

     (nothing)  an ODBC 3 driver
     -DODBC2    an ODBC 2 driver: no SQLAllocHandle, SQLGetDiagRec, ...
     -DBOTH     one with ODBC 3's functions and ODBC 2's, as most are
     -DWIDE     its text functions are the W ones, in SQLWCHARs of 4 bytes
     -DUTF16    as WIDE, in UTF-16, which it says when it is asked
                (SQL_ATTR_DRIVER_UNICODE_TYPE)

   With -fshort-wchar and -DBOTH it is linked with revDB's driver without
   iODBC, as if on Windows.

   $ODBC_DRIVER_ERROR makes a call fail, or give a warning (enum Failure).
   Each call it gets is a line in the file $ODBC_DRIVER_LOG. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* iODBC's macros that turn SQLxxx into SQLxxxW are not wanted here */
#define _SQLUCODE_H
#include <sql.h>
#include <sqlext.h>

#ifndef SQL_C_WCHAR
#define SQL_C_WCHAR (-8)
#endif
/* (iODBC's own, 3.52.14 and later) */
#define ATTR_DRIVER_UNICODE_TYPE 1065
#define DRIVER_UTF16 1

#ifdef UTF16
#define WIDE
typedef unsigned short Wide;
#else
typedef SQLWCHAR Wide;
#endif

#ifdef WIDE
#define TEXT(name) name##W
typedef Wide Char;
#else
#define TEXT(name) name
typedef char Char;
#endif

enum Failure
{
	kNone,
	kConnectFails,
	kConnectFailsAtLength, /* (a message longer than revDB's buffer) */
	kConnectWarns,
	kPrepareFails,
	kPrepareFailsAtLength,
	kExecuteFails,
	kExecuteWarns,
	kCursorTypeChanges,
	kEnvironmentIsODBC2,
	kNullInWideColumn, /* (in the second row, and nothing in the buffer) */
	kLongValues, /* (in the second row, see Value) */
	kLongValuesOfNoLength, /* (the same, and how long they are is not said) */
	kWholeCharacters, /* (a piece of text does not end in a character) */
	kNumbersAndTimes, /* (longer than their columns' sizes, in one piece) */
	kColumnsOfNoSize, /* (as SQL Server's nvarchar(max)) */
	/* what it refuses, or does not say (REFUSALS in test_iodbc.py) */
	kNoStatement,
	kNoCursorOfThatType,
	kColumnsNotCounted,
	kRecordsCounted, /* (as it says when it is asked) */
	kRecordsNotCounted, /* (although it says so) */
	kNotSaidWhetherCounted
};

static int Failing(int which)
{
	const char *setting = getenv("ODBC_DRIVER_ERROR");
	return setting != NULL && atoi(setting) == which;
}

static void Log(const char *call)
{
	const char *path = getenv("ODBC_DRIVER_LOG");
	FILE *log = path != NULL ? fopen(path, "a") : NULL;
	if (log == NULL)
		return;
	fprintf(log, "%s\n", call);
	fclose(log);
}

/* -------------------------------------------------- the errors of a call */

static struct { char state[6]; char text[1500]; } s_errors[4];
static int s_error_count, s_errors_read;
/* the kind of handle that gives them, or 0: every one */
static int s_errors_of;

static void ClearErrors(void)
{
	s_error_count = s_errors_read = s_errors_of = 0;
}

static void AddError(const char *state, const char *text, int length)
{
	int i = (int) strlen(text);
	strcpy(s_errors[s_error_count].state, state);
	strcpy(s_errors[s_error_count].text, text);
	for (; i < length; i++)
		s_errors[s_error_count].text[i] = 'a' + i % 26;
	s_errors[s_error_count].text[i] = 0;
	s_error_count++;
}

/* Text for the driver manager, in the driver's kind of characters: whether
   it did not fit */
static int Give(void *to, int size, SQLSMALLINT *length, const char *text)
{
	int i, count = (int) strlen(text);
	if (length != NULL)
		*length = (SQLSMALLINT) count;
	if (to == NULL || size <= 0)
		return count > 0;
	for (i = 0; i < count && i < size - 1; i++)
		((Char *) to)[i] = (unsigned char) text[i];
	((Char *) to)[i] = 0;
	return i < count;
}

static SQLRETURN GiveError(int of, int which, SQLCHAR *state, SQLINTEGER *native, SQLCHAR *text, SQLSMALLINT size, SQLSMALLINT *length)
{
	if (which >= s_error_count || (s_errors_of != 0 && s_errors_of != of))
		return SQL_NO_DATA;
	Give(state, 6, NULL, s_errors[which].state);
	if (native != NULL)
		*native = 70 + which;
	return Give(text, size, length, s_errors[which].text) ? SQL_SUCCESS_WITH_INFO : SQL_SUCCESS;
}

/* A refusal, of which only the handle that was asked says why */
static SQLRETURN Refuse(int of, const char *text)
{
	ClearErrors();
	AddError("HY000", text, 0);
	s_errors_of = of;
	return SQL_ERROR;
}

static SQLRETURN RefuseStatement(void)
{
	return Refuse(SQL_HANDLE_DBC, "[Pretend]no statement");
}

static SQLRETURN RefuseCursorType(void)
{
	return Refuse(SQL_HANDLE_STMT, "[Pretend]no cursor of that type");
}

/* ------------------------------------------------------ the three rows */

static int s_row, s_column, s_position;

static SQLRETURN Move(int orientation, long offset)
{
	switch (orientation)
	{
		case SQL_FETCH_NEXT: s_row++; break;
		case SQL_FETCH_PRIOR: s_row--; break;
		case SQL_FETCH_FIRST: s_row = 1; break;
		case SQL_FETCH_LAST: s_row = 3; break;
		case SQL_FETCH_ABSOLUTE: s_row = (int) offset; break;
	}
	s_column = 0;
	return s_row < 1 || s_row > 3 ? SQL_NO_DATA : SQL_SUCCESS;
}

static const struct { const char *name; SQLSMALLINT type; SQLULEN size; } k_columns[] =
{
	{ "id", SQL_INTEGER, 10 },
	{ "name", SQL_VARCHAR, 40 },
	{ "wide", -9 /* SQL_WVARCHAR */, 40 },
	{ "long", SQL_LONGVARCHAR, 2000000 },
	{ "wide_long", -10 /* SQL_WLONGVARCHAR */, 2000000 },
	{ "raw", SQL_VARBINARY, 40 },
	{ "real", SQL_DOUBLE, 15 },
	{ "born", SQL_TYPE_DATE, 10 },
};
#define COLUMNS ((int) (sizeof(k_columns) / sizeof(k_columns[0])))

/* The value of a column in the current row, in the characters asked for */
static int Value(int column, int as_wide, unsigned char *bytes, Wide *wide)
{
	int i, count;
	if (Failing(kWholeCharacters) && column == 4 && s_row < 3)
	{
		/* row 1: text with zeros of its own where its first piece ends;
		   row 2: "x", and then characters of two bytes, or of three */
		static const char k_two[] = "\xc3\xa9", k_three[] = "\xe4\xb8\x96";
		for (i = 0; i < 90000; i++)
			bytes[i] = s_row == 1 ? (i >= 63995 && i < 64003 ? 0 : 'a' + i % 26)
				: i == 0 ? 'x' : i <= 70000 ? k_two[(i - 1) % 2] : k_three[(i - 70001) % 3];
		return s_row == 1 ? 90000 : 70001 + 6 * 3333;
	}
	if (Failing(kNumbersAndTimes) && column >= 7)
		return sprintf((char *) bytes, column == 7 ? "-12345.67" : "2026-12-23 12:00:0%d.1234567", s_row);
	if ((Failing(kLongValues) || Failing(kLongValuesOfNoLength)) && s_row == 2 && column >= 3 && column <= 6)
	{
		/* a wide column as full as it can be, and values of more pieces than
		   one: every seventh wide character is U+1F600, so that some piece
		   of UTF-16 ends in the middle of one */
		count = column == 3 ? 40 : 90001 + column;
		for (i = 0; i < count; i++)
		{
			bytes[i] = 'a' + i % 26;
			if (as_wide)
				wide[i] = bytes[i];
		}
		for (i = 5; as_wide && column != 4 && i + 1 < count; i += 7)
		{
			if (sizeof(Wide) == 2)
			{
				wide[i] = 0xd83d;
				wide[i + 1] = 0xde00;
			}
			else
				wide[i] = 0x1f600;
		}
		return count;
	}
	if (column == 4 || column == 5)
	{
		/* longer than the buffer revDB first gives, in the second row */
		count = s_row != 2 ? 30 : column == 4 ? 150000 : 3000;
		for (i = 0; i < count; i++)
			bytes[i] = 'a' + i % 26;
	}
	else
		count = sprintf((char *) bytes, "row %d column %d", s_row, column);
	if (column == 2)
		bytes[count++] = 0xe9;
	if (as_wide)
	{
		for (i = 0; i < count; i++)
			wide[i] = bytes[i];
		if (column == 3)
		{
			wide[count++] = 0xe9;
			wide[count++] = 0x4e16;
			/* U+1F600 */
			if (sizeof(Wide) == 2)
			{
				wide[count++] = 0xd83d;
				wide[count++] = 0xde00;
			}
			else
				wide[count++] = 0x1f600;
		}
	}
	return count;
}

/* ------------------------------------------------- functions of ODBC 3 */

#ifndef ODBC2
SQLRETURN SQL_API SQLAllocHandle(SQLSMALLINT type, SQLHANDLE from, SQLHANDLE *handle)
{
	Log("SQLAllocHandle");
	if (type == SQL_HANDLE_STMT && Failing(kNoStatement))
		return RefuseStatement();
	ClearErrors();
	*handle = (SQLHANDLE) (size_t) (0x100 * type);
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLFreeHandle(SQLSMALLINT type, SQLHANDLE handle)
{
	Log("SQLFreeHandle");
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLSetEnvAttr(SQLHENV env, SQLINTEGER which, SQLPOINTER value, SQLINTEGER length)
{
	Log("SQLSetEnvAttr");
	if (which == SQL_ATTR_ODBC_VERSION && Failing(kEnvironmentIsODBC2) && (size_t) value == SQL_OV_ODBC3)
		return SQL_ERROR;
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLGetEnvAttr(SQLHENV env, SQLINTEGER which, SQLPOINTER value, SQLINTEGER size, SQLINTEGER *length)
{
	Log("SQLGetEnvAttr");
#ifdef UTF16
	if (which == ATTR_DRIVER_UNICODE_TYPE)
	{
		*(SQLINTEGER *) value = DRIVER_UTF16;
		return SQL_SUCCESS;
	}
#endif
	return SQL_ERROR;
}

SQLRETURN SQL_API TEXT(SQLSetConnectAttr)(SQLHDBC connection, SQLINTEGER which, SQLPOINTER value, SQLINTEGER length)
{
	Log("SQLSetConnectAttr");
	if (which <= 1000)
		return SQL_SUCCESS;
	/* (one of the driver manager's own) */
	AddError("HY092", "[Pretend]no such attribute", 0);
	return SQL_ERROR;
}

SQLRETURN SQL_API TEXT(SQLGetDiagRec)(SQLSMALLINT type, SQLHANDLE handle, SQLSMALLINT which, SQLCHAR *state, SQLINTEGER *native, SQLCHAR *text, SQLSMALLINT size, SQLSMALLINT *length)
{
	Log("SQLGetDiagRec");
	return GiveError(type, which - 1, state, native, text, size, length);
}

SQLRETURN SQL_API SQLEndTran(SQLSMALLINT type, SQLHANDLE handle, SQLSMALLINT how)
{
	Log(how == SQL_COMMIT ? "SQLEndTran commit" : "SQLEndTran rollback");
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLFetchScroll(SQLHSTMT statement, SQLSMALLINT orientation, SQLLEN offset)
{
	Log("SQLFetchScroll");
	return Move(orientation, (long) offset);
}

SQLRETURN SQL_API TEXT(SQLSetStmtAttr)(SQLHSTMT statement, SQLINTEGER which, SQLPOINTER value, SQLINTEGER length)
{
	Log("SQLSetStmtAttr");
	if (which == SQL_ATTR_CURSOR_TYPE && Failing(kNoCursorOfThatType))
		return RefuseCursorType();
	if (which == SQL_ATTR_CURSOR_TYPE && Failing(kCursorTypeChanges))
	{
		AddError("01S02", "[Pretend]option value changed", 0);
		return SQL_SUCCESS_WITH_INFO;
	}
	return SQL_SUCCESS;
}

SQLRETURN SQL_API TEXT(SQLGetStmtAttr)(SQLHSTMT statement, SQLINTEGER which, SQLPOINTER value, SQLINTEGER size, SQLINTEGER *length)
{
	Log("SQLGetStmtAttr");
	/* the statement's four descriptors */
	if (which >= SQL_ATTR_APP_ROW_DESC && which <= SQL_ATTR_IMP_PARAM_DESC)
		*(SQLPOINTER *) value = (SQLPOINTER) (size_t) 0x400;
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLCloseCursor(SQLHSTMT statement)
{
	Log("SQLCloseCursor");
	return SQL_SUCCESS;
}
#endif

/* ------------------------------------------------- functions of ODBC 2 */

#if defined(ODBC2) || defined(BOTH)
SQLRETURN SQL_API SQLAllocEnv(SQLHENV *env)
{
	Log("SQLAllocEnv");
	*env = (SQLHENV) (size_t) 0x100;
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLAllocConnect(SQLHENV env, SQLHDBC *connection)
{
	Log("SQLAllocConnect");
	*connection = (SQLHDBC) (size_t) 0x200;
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLAllocStmt(SQLHDBC connection, SQLHSTMT *statement)
{
	Log("SQLAllocStmt");
	if (Failing(kNoStatement))
		return RefuseStatement();
	*statement = (SQLHSTMT) (size_t) 0x300;
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLFreeEnv(SQLHENV env)
{
	Log("SQLFreeEnv");
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLFreeConnect(SQLHDBC connection)
{
	Log("SQLFreeConnect");
	return SQL_SUCCESS;
}

SQLRETURN SQL_API TEXT(SQLError)(SQLHENV env, SQLHDBC connection, SQLHSTMT statement, SQLCHAR *state, SQLINTEGER *native, SQLCHAR *text, SQLSMALLINT size, SQLSMALLINT *length)
{
	Log("SQLError");
	return GiveError(statement != SQL_NULL_HSTMT ? SQL_HANDLE_STMT : SQL_HANDLE_DBC, s_errors_read++, state, native, text, size, length);
}

SQLRETURN SQL_API TEXT(SQLSetConnectOption)(SQLHDBC connection, SQLUSMALLINT which, SQLULEN value)
{
	Log("SQLSetConnectOption");
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLSetStmtOption(SQLHSTMT statement, SQLUSMALLINT which, SQLULEN value)
{
	Log("SQLSetStmtOption");
	if (which == SQL_CURSOR_TYPE && Failing(kNoCursorOfThatType))
		return RefuseCursorType();
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLTransact(SQLHENV env, SQLHDBC connection, SQLUSMALLINT how)
{
	Log(how == SQL_COMMIT ? "SQLTransact commit" : "SQLTransact rollback");
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLExtendedFetch(SQLHSTMT statement, SQLUSMALLINT orientation, SQLLEN offset, SQLULEN *count, SQLUSMALLINT *status)
{
	SQLRETURN result;
	Log("SQLExtendedFetch");
	result = Move(orientation, (long) offset);
	if (count != NULL)
		*count = 1;
	if (status != NULL)
		*status = SQL_ROW_SUCCESS;
	return result;
}
#endif

/* ---------------------------------------------------- functions of both */

static SQLRETURN Connect(void)
{
	ClearErrors();
	s_row = 0;
	if (Failing(kConnectFails) || Failing(kConnectFailsAtLength))
	{
		AddError("28000", "[Pretend]no entry: ", Failing(kConnectFailsAtLength) ? 1200 : 0);
		AddError("01000", "[Pretend]a second error", 0);
		return SQL_ERROR;
	}
	if (Failing(kConnectWarns))
	{
		AddError("01000", "[Pretend]hello", 0);
		return SQL_SUCCESS_WITH_INFO;
	}
	return SQL_SUCCESS;
}

SQLRETURN SQL_API TEXT(SQLConnect)(SQLHDBC connection, SQLCHAR *source, SQLSMALLINT source_length, SQLCHAR *user, SQLSMALLINT user_length, SQLCHAR *password, SQLSMALLINT password_length)
{
	Log("SQLConnect");
	return Connect();
}

SQLRETURN SQL_API TEXT(SQLDriverConnect)(SQLHDBC connection, SQLHWND window, SQLCHAR *in, SQLSMALLINT in_length, SQLCHAR *out, SQLSMALLINT size, SQLSMALLINT *length, SQLUSMALLINT prompt)
{
	/* the connection string, as it came */
	char line[2048];
	int i, used = sprintf(line, "SQLDriverConnect ");
	for (i = 0; (in_length < 0 ? ((Char *) in)[i] != 0 : i < in_length) && used < (int) sizeof(line) - 1; i++)
		line[used++] = (char) ((Char *) in)[i];
	line[used] = 0;
	Log(line);
	Give(out, size, length, "DRIVER=pretend");
	return Connect();
}

SQLRETURN SQL_API SQLDisconnect(SQLHDBC connection)
{
	Log("SQLDisconnect");
	return SQL_SUCCESS;
}

SQLRETURN SQL_API TEXT(SQLGetInfo)(SQLHDBC connection, SQLUSMALLINT which, SQLPOINTER value, SQLSMALLINT size, SQLSMALLINT *length)
{
	const char *text;
	int cut;
	Log("SQLGetInfo");
	switch (which)
	{
		case SQL_DRIVER_ODBC_VER: text = "03.51"; break;
		case SQL_DBMS_NAME: text = "PretendDBMS"; break;
		case SQL_DATA_SOURCE_NAME: case SQL_DRIVER_NAME: case SQL_DRIVER_VER: case SQL_DATABASE_NAME: case SQL_USER_NAME:
			text = "pretend"; break;
		case SQL_STATIC_CURSOR_ATTRIBUTES2:
			if (Failing(kNotSaidWhetherCounted))
				return SQL_ERROR;
			*(SQLUINTEGER *) value = Failing(kRecordsCounted) || Failing(kRecordsNotCounted) ? SQL_CA2_CRC_EXACT : 0;
			return SQL_SUCCESS;
		default:
			if (value != NULL)
				*(SQLUINTEGER *) value = 1;
			if (length != NULL)
				*length = sizeof(SQLUINTEGER);
			return SQL_SUCCESS;
	}
	cut = Give(value, size / (int) sizeof(Char), length, text);
	if (length != NULL)
		*length *= sizeof(Char);
	return cut ? SQL_SUCCESS_WITH_INFO : SQL_SUCCESS;
}

SQLRETURN SQL_API SQLGetFunctions(SQLHDBC connection, SQLUSMALLINT which, SQLUSMALLINT *there)
{
	Log("SQLGetFunctions");
	if (which == SQL_API_ODBC3_ALL_FUNCTIONS)
		memset(there, 0xff, SQL_API_ODBC3_ALL_FUNCTIONS_SIZE * sizeof(SQLUSMALLINT));
	else
		*there = SQL_TRUE;
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLFreeStmt(SQLHSTMT statement, SQLUSMALLINT how)
{
	Log("SQLFreeStmt");
	return SQL_SUCCESS;
}

SQLRETURN SQL_API TEXT(SQLPrepare)(SQLHSTMT statement, SQLCHAR *query, SQLINTEGER length)
{
	Log("SQLPrepare");
	ClearErrors();
	s_row = 0;
	if (Failing(kPrepareFails) || Failing(kPrepareFailsAtLength))
	{
		AddError("42000", "[Pretend]what is this: ", Failing(kPrepareFailsAtLength) ? 1200 : 0);
		AddError("01000", "[Pretend]a second error", 0);
		return SQL_ERROR;
	}
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLExecute(SQLHSTMT statement)
{
	Log("SQLExecute");
	ClearErrors();
	if (Failing(kExecuteFails))
	{
		AddError("23000", "[Pretend]not that value", 0);
		return SQL_ERROR;
	}
	if (Failing(kExecuteWarns))
	{
		AddError("01000", "[Pretend]well, all right", 0);
		return SQL_SUCCESS_WITH_INFO;
	}
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLParamData(SQLHSTMT statement, SQLPOINTER *value)
{
	Log("SQLParamData");
	return SQL_ERROR;
}

SQLRETURN SQL_API SQLPutData(SQLHSTMT statement, SQLPOINTER value, SQLLEN length)
{
	Log("SQLPutData");
	return SQL_ERROR;
}

SQLRETURN SQL_API SQLBindParameter(SQLHSTMT statement, SQLUSMALLINT which, SQLSMALLINT direction, SQLSMALLINT c_type, SQLSMALLINT type, SQLULEN size, SQLSMALLINT digits, SQLPOINTER value, SQLLEN value_size, SQLLEN *length)
{
	char line[100];
	sprintf(line, "SQLBindParameter %d as %d is %d", which, c_type, type);
	Log(line);
	return SQL_SUCCESS;
}

SQLRETURN SQL_API TEXT(SQLTables)(SQLHSTMT statement, SQLCHAR *catalog, SQLSMALLINT catalog_length, SQLCHAR *schema, SQLSMALLINT schema_length, SQLCHAR *table, SQLSMALLINT table_length, SQLCHAR *type, SQLSMALLINT type_length)
{
	Log("SQLTables");
	/* (the driver manager's answer, where there is one) */
	if (statement == SQL_NULL_HSTMT)
		return SQL_INVALID_HANDLE;
	ClearErrors();
	s_row = 0;
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLNumResultCols(SQLHSTMT statement, SQLSMALLINT *count)
{
	Log("SQLNumResultCols");
	if (Failing(kColumnsNotCounted))
		return SQL_ERROR;
	*count = COLUMNS;
	return SQL_SUCCESS;
}

SQLRETURN SQL_API SQLRowCount(SQLHSTMT statement, SQLLEN *count)
{
	Log("SQLRowCount");
	if (Failing(kRecordsNotCounted))
		return SQL_ERROR;
	*count = 3;
	return SQL_SUCCESS;
}

SQLRETURN SQL_API TEXT(SQLDescribeCol)(SQLHSTMT statement, SQLUSMALLINT which, SQLCHAR *name, SQLSMALLINT size, SQLSMALLINT *length, SQLSMALLINT *type, SQLULEN *column_size, SQLSMALLINT *digits, SQLSMALLINT *nullable)
{
	int cut;
	Log("SQLDescribeCol");
	cut = Give(name, size, length, k_columns[which - 1].name);
	if (type != NULL)
		*type = k_columns[which - 1].type;
	if (column_size != NULL)
		*column_size = k_columns[which - 1].size;
	if (Failing(kNumbersAndTimes) && which >= 7)
	{
		*type = which == 7 ? SQL_DECIMAL : SQL_TYPE_TIMESTAMP;
		*column_size = which == 7 ? 7 : 27;
	}
	if (Failing(kColumnsOfNoSize) && (which == 2 || which == 3))
		*column_size = 0;
	if (digits != NULL)
		*digits = 0;
	if (nullable != NULL)
		*nullable = SQL_NULLABLE;
	return cut ? SQL_SUCCESS_WITH_INFO : SQL_SUCCESS;
}

SQLRETURN SQL_API SQLFetch(SQLHSTMT statement)
{
	Log("SQLFetch");
	return Move(SQL_FETCH_NEXT, 0);
}

SQLRETURN SQL_API SQLGetData(SQLHSTMT statement, SQLUSMALLINT which, SQLSMALLINT c_type, SQLPOINTER to, SQLLEN size, SQLLEN *length)
{
	static unsigned char bytes[200000];
	static Wide wide[200000];
	int as_wide = c_type == SQL_C_WCHAR;
	int unit = as_wide ? (int) sizeof(Wide) : 1;
	int end = c_type == SQL_C_BINARY ? 0 : unit;
	int count, left, given;

	Log("SQLGetData");
	if (which != s_column)
	{
		s_column = which;
		s_position = 0;
	}
	if ((which == 6 && s_row == 2) || (which == 3 && s_row == 2 && Failing(kNullInWideColumn)))
	{
		*length = SQL_NULL_DATA;
		return SQL_SUCCESS;
	}
	count = Value(which, as_wide, bytes, wide);
	left = (count - s_position) * unit;
	if (left <= 0 && s_position > 0)
		return SQL_NO_DATA;
	given = (int) size - end;
	given -= given % unit;
	if (given > left)
		given = left;
	/* a piece ends with a whole character */
	while (Failing(kWholeCharacters) && which == 4 && given > 0 && given < left && (bytes[s_position + given] & 0xc0) == 0x80)
		given--;
	*length = given < left && Failing(kLongValuesOfNoLength) ? SQL_NO_TOTAL : left;
	memcpy(to, as_wide ? (void *) (wide + s_position) : (void *) (bytes + s_position), given);
	memset((char *) to + given, 0, end);
	s_position += given / unit;
	/* (values of a fixed length, for the database, come in one piece) */
	if (Failing(kNumbersAndTimes) && which >= 7)
		s_position = count;
	ClearErrors();
	if (given < left)
	{
		AddError("01004", "[Pretend]data truncated", 0);
		return SQL_SUCCESS_WITH_INFO;
	}
	return SQL_SUCCESS;
}
