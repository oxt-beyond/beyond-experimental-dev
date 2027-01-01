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

/*DBCURSOR_ODBC - CUSROR OBJECT FOR ODBC DATABASES CHILD OF DBCURSOR
Attributes:
ODBC_res - result set structure for ODBC database
isBOF - True if at beginning of resultset (inherited)
isEOF - True if at end of resultset (inherited)
recordNum - Number of current record -1 (inherited)
recordCount - Number of records in resultset (inherited)
fieldCount - Number of columns (inherited)
fields - Array of fields (inherited)
connection - Pointer to dbconnection_ODBC object that created cursor 
Methods:
Open - opens cursor and retrieves resultset from connection
Close - closes cursor and frees any resources used by cursor
getFieldsInformation - get column names, types, and info
getRowData - Retrieve the data from the current row.
first - move to first row of resultset
next - move to next row of resultset
prev - move to previous row of resultset
last - move to last row of resultset
*/

#include <stdio.h>
#include <stdint.h>
#include "dbodbc.h"

char DBCursor_ODBC::errmsg[512];

// OXT-Beyond: the least room for a number, a time or anything else that is not
//   text or binary data: more than the longest of them has as text
static const SQLLEN k_value_size = 128;

typedef unsigned short uint2;

int UTF8ToUnicode(const char * lpSrcStr, int cchSrc, uint2 * lpDestStr, int cchDest);
int UnicodeToUTF8(uint2 *lpSrcStr, int cchSrc, char *lpDestStr, int cchDest);

/*Open - opens cursor and retrieves resultset from connection
Output: False on error*/
Bool DBCursor_ODBC::open(DBConnection *p_connection, SQLHSTMT p_statement, int p_rows)
{
	if (!p_connection -> getIsConnected())
		return False;

	connection = p_connection;
	ODBC_res = p_statement;

	SQLSMALLINT t_column_count;
	SQLNumResultCols(ODBC_res, &t_column_count);

	// OK-2007-08-17 : Query the driver first to determine whether the row count
	// is available, if not the row count should be set to -1.
	SQLUINTEGER t_cursor_attributes;
	SQLGetInfoA(((DBConnection_ODBC *)p_connection)->getHDBC(), SQL_STATIC_CURSOR_ATTRIBUTES2, &t_cursor_attributes, 0, NULL);

	SQLLEN t_row_count;
	if (t_cursor_attributes & SQL_CA2_CRC_EXACT)
		SQLRowCount(ODBC_res, &t_row_count);
	else
		t_row_count = -1;	

	fieldCount = t_column_count;
	recordCount = t_row_count;

	maxrows = 1;

	if (!getFieldsInformation())
		return False;

	isBOF = False;
	isEOF = False;

	// OK-2008-01-18 : Bug 5440. If the user has chosen to use forward only cursors
	// we can't move to the first record here, so instead we just fetch the current record
	// (which will be the first one anyway).
	DBConnection_ODBC *t_connection;
	t_connection = (DBConnection_ODBC *)p_connection;

	m_type = t_connection -> getCursorType();

	if (m_type == kCursorTypeForward)
	{
		if (fieldCount != 0)
		{
			SQLRETURN t_result;
			t_result = SQLFetch(ODBC_res);
			if (t_result != SQL_SUCCESS)
				isEOF = True;

			// OK-2009-09-07 : [[Bug]] - Even if using a forward-only cursor, we know at this point
			// whether the recordset is empty or not.
			if (t_result == SQL_NO_DATA)
				recordCount = 0;

			isBOF = True;
			recordNum = 0;
			getRowData();
		}
	}
	else
		first();

	return True;
}

//Close - close cursor and free resources used by cursor
void DBCursor_ODBC::close()
{
	FreeFields();
	if (ODBC_res != NULL)
	{
		SQLFreeStmt(ODBC_res, SQL_DROP);
		ODBC_res = NULL;
	}

	isBOF = False;
	isEOF = True;
	recordNum = 0;
	recordCount = 0;
	fieldCount = 0;
}

/*first - move to first row of resultset
Output - False on error*/
Bool DBCursor_ODBC::first()
{
	if (fieldCount == 0 || m_type == kCursorTypeForward)
		return False;

	isBOF = True;
	isEOF = False;

	SQLRETURN t_result;
	t_result = SQLFetchScroll(ODBC_res, SQL_FETCH_FIRST, 0);
	if (t_result != SQL_SUCCESS && t_result != SQL_SUCCESS_WITH_INFO)
	{
		isEOF = True;
		return False;
	}
	recordNum = 0;
	getRowData();
	return True;

}

/*last - move to last row of resultset
Output - False on error*/
Bool DBCursor_ODBC::last()
{
	if (fieldCount == 0 || m_type == kCursorTypeForward)
		return False;

	isBOF = False;
	isEOF = True;

	SQLRETURN t_result;
	t_result = SQLFetchScroll(ODBC_res, SQL_FETCH_LAST, 0);
	if (t_result != SQL_SUCCESS && t_result != SQL_SUCCESS_WITH_INFO)
	{
		isEOF = True;
		return False;
	}
	
	recordNum = recordCount - 1;
	getRowData();
	return True;
}

/*next - move to next row of resultset
Output - False on error*/
Bool DBCursor_ODBC::next()
{
	if (fieldCount == 0 || isEOF == True)
		return False;

	recordNum++;
	isBOF = False;

	if (recordNum == recordCount)
	{
		isEOF = True;
		recordNum = recordCount - 1;
		return False;
	}
	else
		isEOF = False;

	SQLRETURN t_result;
	if (m_type == kCursorTypeForward)
		t_result = SQLFetch(ODBC_res);
	else
		t_result = SQLFetchScroll(ODBC_res, SQL_FETCH_NEXT, 0);

	if (t_result != SQL_SUCCESS && t_result != SQL_SUCCESS_WITH_INFO)
	{
		isEOF = True;
		return False;
	}

	getRowData();
	return True;
}

Bool DBCursor_ODBC::move(int p_record_index)
{
	if (recordCount == 0)
		return False;

	if (p_record_index == recordNum)
		return True;

	// If we are using a forward only cursor, then we can't do this, however
	// it may be possible to emulate the movement, in particular if the required
	// record_index is greater than the current record number.
	if (m_type == kCursorTypeForward)
		return CDBCursor::move(p_record_index);

	if (p_record_index < 0)
		return False;
	else if (recordCount != -1 && p_record_index > recordCount - 1)
		return False;

	recordNum = p_record_index;

	SQLRETURN t_result;
	t_result = SQLFetchScroll(ODBC_res, SQL_FETCH_ABSOLUTE, recordNum + 1);
	if (t_result != SQL_SUCCESS && t_result != SQL_SUCCESS_WITH_INFO)
	{
		isEOF = True;
		return False;
	}
	else
	{
		isBOF = False;
		isEOF = False;
	}

	getRowData();
	return True;
}


/*prev - move to previous row of resultset
Output - False on error*/
Bool DBCursor_ODBC::prev()
{
	if ((fieldCount == 0) | (isBOF == True) || m_type == kCursorTypeForward)
		return False;

	isEOF = False;

	recordNum--;

	if (recordNum == -1)
	{
		isBOF = True;
		recordNum = 0;
		return False;
	}

	SQLRETURN t_result;
	t_result = SQLFetchScroll(ODBC_res, SQL_FETCH_PRIOR, 0);
	if (t_result == SQL_NO_DATA)
	{
		isEOF = True;
		return False;
	}

	getRowData();
	return True;
}


/*getFieldsInformation - get column names, types, and info
Output: False on error*/
Bool DBCursor_ODBC::getFieldsInformation()
{
	SQLRETURN retcode;
	SQLSMALLINT buflen;
	SQLSMALLINT dbtype;
	SQLULEN dbsize;
	SQLSMALLINT decDigits;
	SQLSMALLINT nullablePtr;
	if (!makeFields())
		return False;
	for (unsigned int i=0; i < (unsigned int)fieldCount; i++)
	{
		DBField_ODBC *ofield = (DBField_ODBC *)fields[i];
		retcode = SQLDescribeColA(ODBC_res, i+1, (SQLCHAR *)ofield->fieldName, F_NAMESIZE, &buflen, &dbtype, &dbsize, &decDigits, &nullablePtr);
		if ((retcode != SQL_SUCCESS) && (retcode != SQL_SUCCESS_WITH_INFO))
		{
			return False;
		}
		// (buflen is how long the whole name is, also where not all of it is here)
		ofield->fieldName[buflen < F_NAMESIZE ? buflen : F_NAMESIZE - 1] = '\0';
		ofield->fieldNum = i+1;
		ofield->maxlength = dbsize+1;
		
		switch (dbtype)
		{
		case SQL_WCHAR:
			ofield -> maxlength *= 2;
			ofield->fieldType = FT_WSTRING;
			break;
		case SQL_WVARCHAR:
			ofield -> maxlength *= 2;
			ofield->fieldType = FT_WSTRING;
			break;
		case SQL_WLONGVARCHAR:
			ofield->maxlength = LONG_CHUNK_SIZE;
			ofield->fieldType = FT_WSTRING;
			break;

		case SQL_CHAR:
			ofield->fieldType = FT_STRING;
			break;
		case SQL_VARCHAR:
			ofield->fieldType = FT_STRING;
			break;
		case SQL_LONGVARCHAR:
			ofield->maxlength = LONG_CHUNK_SIZE;
			ofield->fieldType = FT_STRING;
			break;
		case SQL_DECIMAL:
			ofield->fieldType = FT_FLOAT;
			break;
		case SQL_NUMERIC:
			ofield->fieldType = FT_FLOAT;
			break;
		case SQL_SMALLINT:
			ofield->fieldType = FT_SMALLINT;
			break;
		case SQL_INTEGER:
			ofield->fieldType = FT_INTEGER;
			break;
		case SQL_REAL:
			ofield->fieldType = FT_FLOAT;
			break;
		case SQL_FLOAT:
			ofield->fieldType = FT_DOUBLE;
			break;
		case SQL_DOUBLE:
			ofield->fieldType = FT_DOUBLE;
			break;
		case SQL_BIT:
			ofield->fieldType = FT_BIT;
			break;
		case SQL_TINYINT:
			ofield->fieldType = FT_SMALLINT;
			break;
		case SQL_BIGINT:
			ofield->fieldType = FT_INTEGER;
			break;
		case SQL_BINARY:
			ofield->fieldType = FT_BLOB;
			break;
		case SQL_VARBINARY:
			ofield->fieldType = FT_BLOB;
			break;
		case SQL_LONGVARBINARY:
			ofield->fieldType = FT_BLOB;
			break;
		case SQL_DATE:
			ofield->fieldType = FT_DATE;
			ofield -> maxlength = 11;
			break;
		case SQL_TIME:
			ofield->fieldType = FT_TIME;
			ofield -> maxlength = 9;
			break;
		case SQL_TIMESTAMP:
			ofield->fieldType = FT_TIMESTAMP;
			ofield -> maxlength = 20;
			break;
		case SQL_GUID:
			ofield->fieldType = FT_STRING;
			break;
		default:
			ofield->fieldType = FT_NULL;
		}
	
		if (ofield->fieldType == FT_BLOB)
			ofield->maxlength = LONG_CHUNK_SIZE;
		else if (ofield->maxlength > RAWSIZE || !ofield->maxlength)
			ofield->maxlength = RAWSIZE;
		
		ofield->isAutoIncrement = False;
		ofield->isPrimaryKey = False;
		ofield->isUnique = False;
		ofield->isNotNull = nullablePtr & SQL_NO_NULLS;
		
		// OK-2010-02-08: [[Bug 7637]] - ActualTechnologies Driver appears to require an extra
		// byte in the output buffer. This can effect varchar and date / time columns at least.
		if (ofield -> fieldType != FT_BLOB)
			ofield -> maxlength = ofield -> maxlength + 1;

		// OXT-Beyond: room for the whole of a wide column's text, whose
		//   characters have four bytes with iODBC (maxlength counts two), and
		//   of a number's or a time's: maxlength counts no sign and no
		//   fractions of a second, and a driver need not give these in pieces
		ofield -> bufferSize = ofield -> maxlength;
		if (ofield -> fieldType == FT_WSTRING)
		{
			if (sizeof(SQLWCHAR) > 2)
				ofield -> bufferSize = (ofield -> bufferSize - 1) / 2 * sizeof(SQLWCHAR);
			if (sizeof(SQLWCHAR) > 2 && ofield -> bufferSize > RAWSIZE)
				ofield -> bufferSize = RAWSIZE;
		}
		else if (ofield -> fieldType != FT_STRING && ofield -> fieldType != FT_BLOB && ofield -> bufferSize < k_value_size)
			ofield -> bufferSize = k_value_size;

		// OXT-Beyond: malloc, not new[]: getRowData grows the buffer with
		//   realloc, and DBField's destructor frees it with free.
		ofield -> data = (char *)malloc((size_t)ofield -> bufferSize + 2);
		if (ofield -> data == NULL)
		{
			m_out_of_memory = true;
			return False;
		}
		ofield->freeBuffer = True;
	}
	
	maxrows = 1;
	SQLSetStmtAttr(ODBC_res, SQL_ROWSET_SIZE, (SQLPOINTER)1, 0);
	
	return True;
}


// OXT-Beyond: how much of a buffer of p_size bytes a driver has filled, when
//   how much it says there is does not fit in it, or it does not say. p_unit is
//   the size of the column's characters, p_end that of the zero character after
//   a text (0 for binary data), and p_was_cut whether the driver has more.
static size_t GetSizeOfFullPiece(const char *p_data, size_t p_size, size_t p_unit, size_t p_end, bool p_was_cut)
{
	size_t t_size;
	t_size = (p_size - p_end) / p_unit * p_unit;
	if (p_end == 0)
		return t_size;

	static const char k_zero[sizeof(SQLWCHAR)] = { 0 };

	// iODBC fills less of the buffer when two of the driver's characters are
	// one of these, of four bytes; the rest is as it was, zero
	if (p_unit > 2)
	{
		while (t_size > 0 && memcmp(p_data + t_size - p_unit, k_zero, p_unit) == 0)
			t_size -= p_unit;
		return t_size;
	}

	// A driver may leave room at the end rather than give a part of a
	// character of more than one unit (four at most). After the last piece
	// there can be more room
	size_t t_from;
	t_from = 0;
	if (p_was_cut && t_size > 3 * p_unit)
		t_from = t_size - 3 * p_unit;
	for (size_t i = t_from; i < t_size; i += p_unit)
		if (memcmp(p_data + i, k_zero, p_unit) == 0)
			return i;
	return t_size;
}

// OXT-Beyond: puts together a value that came in pieces. The first piece is in
//   the field's data, p_left is how long all of the value was before it, in
//   bytes, and p_retcode is what SQLGetData gave for it; each call gives the
//   next piece. Gives false if there is no memory for the value.
static bool GetDataInPieces(SQLHSTMT p_statement, SQLUSMALLINT p_column, SQLSMALLINT p_type, DBField_ODBC *p_field, SQLRETURN p_retcode, SQLLEN p_left)
{
	size_t t_unit, t_end;
	t_unit = p_type == SQL_C_WCHAR ? sizeof(SQLWCHAR) : 1;
	t_end = p_type == SQL_C_BINARY ? 0 : t_unit;

	size_t t_size, t_length;
	t_size = p_field -> bufferSize;
	t_length = 0;

	char *t_buffer;
	t_buffer = (char *)realloc(p_field -> data, RAWSIZE + 2);
	if (t_buffer == NULL)
		return false;
	p_field -> data = t_buffer;

	while (p_retcode == SQL_SUCCESS || p_retcode == SQL_SUCCESS_WITH_INFO)
	{
		// (p_left is less than 0, SQL_NO_TOTAL, when the driver does not know)
		size_t t_room, t_piece;
		t_room = (t_size - t_end) / t_unit * t_unit;
		bool t_is_full;
		t_is_full = p_left < 0 || size_t(p_left) > t_room;
		if (t_is_full)
			t_piece = GetSizeOfFullPiece(p_field -> data, t_size, t_unit, t_end, p_retcode == SQL_SUCCESS_WITH_INFO);
		else
			t_piece = p_left;

		// A driver that has no more and does not say so (SQL_NO_DATA)
		if (t_piece == 0 && t_length > 0)
			break;

		char *t_whole;
		t_whole = (char *)realloc(p_field -> extraData . get(), t_length + t_room + 2);
		if (t_whole == NULL)
			return false;
		(void)p_field -> extraData . release();
		p_field -> extraData . reset(t_whole);
		memcpy(t_whole + t_length, p_field -> data, t_is_full ? t_room : t_piece);

		SQLLEN t_left;
		t_left = p_left;
		t_size = RAWSIZE;
		if (t_unit > 2)
			memset(p_field -> data, 0, t_size);
		p_left = 0;
		p_retcode = SQLGetData(p_statement, p_column, p_type, p_field -> data, t_size, &p_left);

		// The zeros at the end of a piece are the text's own when the driver
		// has that much less left. (Not with iODBC's wide characters, which
		// it counts as the driver's.)
		if (t_is_full && t_unit <= 2 && p_left >= 0 && t_left > p_left &&
			(p_retcode == SQL_SUCCESS || p_retcode == SQL_SUCCESS_WITH_INFO) &&
			size_t(t_left - p_left) > t_piece && size_t(t_left - p_left) <= t_room)
			t_piece = t_left - p_left;

		t_length += t_piece;
	}
	p_field -> dataSize = (long)t_length;
	return true;
}

/*getRowData - Retrieve the data from the current row.
Output: False on error*/
Bool DBCursor_ODBC::getRowData()
{
	SQLRETURN retcode;
	for (unsigned int i = 0; i < (unsigned int)fieldCount; i++)
	{
		SQLLEN buf_ind;
		DBField_ODBC *ofield = (DBField_ODBC *)fields[i];
		ofield -> extraData . reset();
		ofield -> isMissing = False;

		SQLSMALLINT t_type;
		t_type = ofield -> fieldType == FT_BLOB ? SQL_C_BINARY : (ofield -> fieldType == FT_WSTRING ? SQL_C_WCHAR : SQL_C_CHAR);

		// OXT-Beyond: (GetSizeOfFullPiece looks for where the text ends)
		if (sizeof(SQLWCHAR) > 2 && ofield -> fieldType == FT_WSTRING)
			memset(ofield -> data, 0, ofield -> bufferSize);

		buf_ind = 0;
		retcode = SQLGetData(ODBC_res, i + 1, t_type, (SQLPOINTER) ofield -> data, ofield -> bufferSize, &buf_ind);
		if (buf_ind == SQL_NULL_DATA)
			ofield -> isNull = true;
		else
		{
			ofield -> isNull = false;
			
			// MW-2008-08-01: [[ Bug 5967 ]] Work-around issue with Actual Tech. drivers on OS X returning bad length info for
			//   these column types (as far as I can see!).

			// OK-2010-02-23: MS SQL Server returns wrong data length for converted numeric types when "Use regional settings when outputting currency, numbers, dates and times" is checked.
			// Seems that the only way around this is to ignore the buf_ind for all non-binary types and instead search for nulls.

			if (!(ofield -> fieldType == FT_BIT || ofield -> fieldType == FT_BLOB || ofield -> fieldType == FT_WSTRING || ofield -> fieldType == FT_WORD))
			{
				int t_length;
				for(t_length = 0; t_length < ofield -> bufferSize; ++t_length)
					if (ofield -> data[t_length] == '\0')
						break;
				ofield -> dataSize = t_length;
			}
			else
				ofield -> dataSize = buf_ind;

			if (retcode != SQL_SUCCESS)
			{
				// OK-2009-11-16: [[Bug 8368]]
				// Before assuming that the return code of SQL_SUCCESS_WITH_INFO is due to 
				// data truncation, get the errorState to make sure this is the case, otherwise
				// if the driver returns a general warning, this may infinite loop.
				SQLINTEGER t_error;
				SWORD t_errormsgsize;
				SQLCHAR t_state[6];
				SQLCHAR t_error_message[SQL_MAX_MESSAGE_LENGTH];

				DBConnection_ODBC * odbcconn = (DBConnection_ODBC *)connection;

				SQLRETURN t_error_result;
				t_error_result = SQLErrorA(odbcconn -> getHENV(), odbcconn -> getHDBC(), ODBC_res, t_state, &t_error, t_error_message, SQL_MAX_MESSAGE_LENGTH - 1, &t_errormsgsize);

				if (t_error_result == SQL_SUCCESS && strcmp((const char *)t_state, "01004") == 0 &&
					!GetDataInPieces(ODBC_res, i + 1, t_type, ofield, retcode, buf_ind))
				{
					ofield -> extraData . reset();
					ofield -> isMissing = True;
					continue;
				}
			}
            
            if (ofield -> fieldType == FT_WSTRING && sizeof(SQLWCHAR) != sizeof(uint16_t))
            {
                // OXT-Beyond: (all of the pieces, when it came in pieces)
                char *t_data = ofield -> extraData ? ofield -> extraData . get() : ofield -> data;
                // (in the same place: no character is longer as UTF-16)
                uint16_t * t_buffer = reinterpret_cast<uint16_t *>(t_data);
            
                size_t t_in_offset;
                size_t t_out_offset = 0;
                for (t_in_offset = 0; t_in_offset < size_t(ofield -> dataSize); t_in_offset += sizeof(uint32_t))
                {
                    uint32_t t_codepoint;
                    memcpy(&t_codepoint, t_data + t_in_offset, sizeof(t_codepoint));
                    if (t_codepoint < 0x10000)
                    {
                        t_buffer[t_out_offset] = uint16_t(t_codepoint);
                        t_out_offset += 1;
                    }
                    else
                    {
                        uint16_t t_lead, t_trail;
                        t_lead =  uint16_t((t_codepoint - 0x10000) >> 10) + 0xD800;
                        t_trail = uint16_t((t_codepoint - 0x10000) & 0x3FF) + 0xDC00;
                        t_buffer[t_out_offset] = t_lead;
                        t_buffer[t_out_offset + 1] = t_trail;
                        t_out_offset += 2;
                    }
                }
                
                ofield -> dataSize = (long)(t_out_offset * sizeof(uint16_t));
            }
		}
	}
	return True;
}

char *DBCursor_ODBC::getErrorMessage()
{
    SQLINTEGER	error;        /* Not used */
    SWORD	errormsgsize; /* Not used */
    DBConnection_ODBC * odbcconn = (DBConnection_ODBC *)connection;
    SQLRETURN err = SQLErrorA(odbcconn->getHENV(), odbcconn->getHDBC(), ODBC_res, NULL, &error, (SQLCHAR *)errmsg, SQL_MAX_MESSAGE_LENGTH-1, &errormsgsize);
    
    if (err == SQL_SUCCESS)
		return errmsg;
    else
        return (char *)DBNullValue;
    
}


char *DBCursor_ODBC::getFieldDataBinary(unsigned int fieldnum,unsigned int &fdlength)
{
	fieldnum--;
	if (fieldnum >= (unsigned int)fieldCount)
		return NULL;

	DBField_ODBC *t_field;
	t_field = (DBField_ODBC *)fields[fieldnum];

	if (t_field -> isMissing)
		return NULL;

	fdlength = t_field -> dataSize;
	if (t_field -> isNull == True)
	{
		fdlength = 0;
		return (char *)DBNullValue;
	}

	if (t_field -> extraData)
		return t_field -> extraData . get();
	else
		return t_field -> data;
		
}
