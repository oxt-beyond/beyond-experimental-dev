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
   Seth Morrow (2027); its Git history and CHANGELOG.md say what changed. */

// Common exports for drivers, containing default implementations of abstract classes exported by revDB
#include "dbdriver.h"
#include <limits.h>
#include <stdlib.h>

#include <revolution/owned.h>

#include "large_buffer.h"

enum
{
	STATE_NONE,
	STATE_INTEGER,
	STATE_MARKER,
	STATE_QUOTED_STRING,
	STATE_QUOTED_STRING_ESCAPE
};

//class for a database field in a row
class DBField
{
public:
	DBField();
	virtual ~DBField();

	// (as much of it as there is room for)
	void setName(const char *p_name);

	// Gives back the value of the last row, if it is the field's own
	void clearData();

	char fieldName[F_NAMESIZE];
	unsigned int fieldNum;
	unsigned long int maxlength;
	signed long int dataSize;
	char *data;
	DBFieldType fieldType;
	Bool freeBuffer;
	Bool isAutoIncrement;
	Bool isPrimaryKey;
	Bool isUnique;
	Bool isNotNull;
	Bool isNull;
	// There was no memory for the value
	Bool isMissing;
};

struct PlaceholderMap
{
	int length;
	int *elements;
};

struct QueryMetadata
{
	DBString *arguments;
	int argument_count;
	void *connection;
};

enum cursor_type_t
{
	kCursorTypeStatic,
	kCursorTypeEmulated,
	kCursorTypeForward
};

///////////////////////////////////////////////////////////////////////////////

// Simple extensible buffer class.
// To use:
//   DBBuffer t_buffer;
//
//   // I want to append 100 bytes so:
//   if (!t_buffer . ensure(100))
//     .. error ..
//   // Buffer now has 100 bytes available beyond the frontier so:
//   do_processing_requiring_100_bytes(t_buffer . getFrontier());
//   t_buffer . advance(100);
//
//   // I need to pass the pointer to somewhere else so I 'grab' it:
//   pass_to_thing_that_adopts_pointer(t_buffer . grab());

class DBBuffer
{
public:
	DBBuffer(void);
	DBBuffer(int p_capacity);
	~DBBuffer(void);

	// Ensure that there is at least p_amount bytes beyond the frontier. Once this has failed for
	// want of memory it always does, so only the last call has to be looked at.
	// (The length of a query goes on in an int, so for more than that there is no memory either)
	bool ensure(size_t p_amount);

	// What was to be added could not be made, for want of memory. As if 'ensure' had failed.
	void setFailed(void);

	// Take ownership of the buffer's backing-store.
	char *grab(void);

	// Borrow the buffer's backing-store 
	const char *borrow(void);

	// Advance the frontier by count bytes
	void advance(int p_count);

	// Append the given bytes to the buffer
	bool append(const char *p_bytes, size_t p_length);

	// Get a pointer to next position
	char *getFrontier(void);

	int getSize(void);

private:
	char *m_base, *m_frontier, *m_limit;
	bool m_failed;
};

inline DBBuffer::DBBuffer(void)
	: m_base(NULL), m_frontier(NULL), m_limit(NULL), m_failed(false)
{
}

inline DBBuffer::DBBuffer(int p_capacity)
	: m_base(NULL), m_frontier(NULL), m_limit(NULL), m_failed(false)
{
	ensure(p_capacity);
}

inline DBBuffer::~DBBuffer(void)
{
	free(m_base);
}

inline bool DBBuffer::ensure(size_t p_amount)
{
	if (m_failed)
		return false;

	if ((size_t)(m_limit - m_frontier) < p_amount)
	{
		size_t t_used, t_capacity;
		t_used = m_frontier - m_base;
		if (p_amount > INT_MAX - 255 - t_used)
		{
			m_failed = true;
			return false;
		}
		t_capacity = (t_used + p_amount + 255) & ~(size_t)255;

		char *t_new_base;
		t_new_base = (char *)realloc(m_base, t_capacity);
		if (t_new_base == NULL)
		{
			m_failed = true;
			return false;
		}

		m_base = t_new_base;
		m_frontier = t_new_base + t_used;
		m_limit = t_new_base + t_capacity;
	}

	return true;
}

inline void DBBuffer::setFailed(void)
{
	m_failed = true;
}

inline char *DBBuffer::grab(void)
{
	char *t_store;
	t_store = m_base;
	m_base = NULL;
	m_frontier = NULL;
	m_limit = NULL;
	return t_store;
}

inline const char *DBBuffer::borrow(void)
{
	return m_base;
}

inline int DBBuffer::getSize(void)
{
	return m_frontier - m_base;
}

inline char *DBBuffer::getFrontier(void)
{
	return m_frontier;
}

inline void DBBuffer::advance(int p_count)
{
	m_frontier += p_count;
}

inline bool DBBuffer::append(const char *p_bytes, size_t p_count)
{
	if (!ensure(p_count))
		return false;
	memcpy(m_frontier, p_bytes, p_count);
	advance((int)p_count);
	return true;
}

///////////////////////////////////////////////////////////////////////////////

class CDBConnection: public DBConnection3
{
public:
	CDBConnection();
	virtual ~CDBConnection();

	// (For the databases that are no files, whose version is 2)
	Bool connectToFile(const char *, char **args, int numargs) { return connect(args, numargs); }

	DBList *getCursorList();
	int getConnectionType();
	Bool getIsConnected();
	void deleteCursor(int p_id);
	DBCursor *findCursor(int fid);
	int countCursors();
	DBCursor *findCursorIndex(int fid);

	// The callback adds what stands for the placeholder. If it can't for another reason than
	// memory (DBBuffer::setFailed) the placeholder is left out, which the database has an error for.
	typedef bool (*ProcessQueryCallback)(void *p_context, int p_placeholder, DBBuffer& p_output);

	// Gives false only without memory.
	static bool processQuery(const char *p_input, DBBuffer& p_output, ProcessQueryCallback p_callback, void *p_callback_context);
	bool isLegacy(void);

protected:
	void addCursor(DBCursor *newcursor);
	void closeCursors();

	// getTables for a database that gives the names of its tables as the first column of a query.
	// The names are kept between the call for their size and the one for them.
	void getTablesOfQuery(char *p_query, char *p_buffer, int *x_size);

	// (DBNoMemory is kept as it is, not copied)
	void errorMessageSet(const char *p_message);

	Bool isConnected;
	int connectionType;
	DBList cursorlist;

	char *m_error;

private:
	large_buffer_t m_tables;
};


// Base Class for database cursor of mySQL, Oracle, ...
class CDBCursor: public DBCursor3
{
public:
 	CDBCursor();

	// Why it could not be opened
	bool isOutOfMemory() { return m_out_of_memory; }

	virtual Bool getIsOpen();

	virtual Bool IsError();
	virtual char* getErrorMessage();

	virtual int	getFieldCount();
	virtual int	getRecordCount();
	virtual	int	getRecordNumber();
	virtual	Bool getEOF();
	virtual	Bool getBOF();

	virtual DBFieldType getFieldType(unsigned int fieldnum);
	virtual unsigned int getFieldLength(unsigned int fieldnum);
	virtual char* getFieldName(unsigned int fieldnum);
	virtual char* getFieldDataBinary(unsigned int fieldnum, unsigned int &fdlength);
	virtual char* getFieldDataString(unsigned int fieldnum);
	virtual Bool getFieldIsNull(unsigned int fieldnum);
	virtual	DBConnection* getConnection();
	int getVersion(void) { return 3;}
	virtual int move(int p_record_index);

protected:
	virtual void FreeFields();

	// Makes the fields, one for each column. Gives false without memory, and then there are none.
	bool makeFields();
	virtual DBField *newField() { return new (nothrow) DBField(); }

	Bool isBOF; 
	Bool isEOF;
	Bool isTransaction;
	int recordNum;
	int recordCount;
	int fieldCount;
	DBField **fields;
	DBConnection *connection;
	int maxrows;
	Bool cacherows;
	bool m_out_of_memory;
};
