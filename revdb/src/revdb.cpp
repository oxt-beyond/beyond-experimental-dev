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

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "large_buffer.h"

#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)
#include "w32support.h"
#elif defined(_LINUX) || defined(_LINUX_SERVER) || defined(TARGET_SUBPLATFORM_ANDROID)
#include "unxsupport.h"
#elif defined(_MACOSX) || defined (_MAC_SERVER)
#include "osxsupport.h"
#endif

#if defined(_WINDOWS)
#pragma optimize("", off)
#endif

#include <revolution/external.h>
#include <revolution/support.h>

#include <revolution/owned.h>

#include "dbdriver.h"
#include "dbdrivercommon.h"

#define INTSTRSIZE 16
#define REVDB_VERSIONSTRING "3.0.0"

#define istrdup strdup

static unsigned int idcounter = 0;
static char *revdbdriverpaths = NULL;
static Bool REVDBinited = True;
unsigned int *DBObject::idcounter = NULL;

enum RevDBErrs
{
	REVDBERR_LICENSE = 0,
	REVDBERR_SYNTAX,
	REVDBERR_DBTYPE,
	REVDBERR_BADCONNECTION,
	REVDBERR_BADCURSOR,
	REVDBERR_BADCOLUMNNUM,
	REVDBERR_BADCOLUMNNAME,
	REVDBERR_BADTABLE,
	REVDBERR_NOT_SUPPORTED,
	REVDBERR_NOFILEPERMS,
	REVDBERR_NONETPERMS,
};

const char *errors[] = {
	"revdberr, restricted under current license",
	"revdberr,syntax error",
	"revdberr,invalid database type",
	"revdberr,invalid connection id",
	"revdberr,invalid cursor id",
	"revdberr,invalid column number",
	"revdberr,invalid column name",
	"revdberr,invalid table name",
	"revdberr,not supported by driver",
	"revdberr,file access not permitted",
	"revdberr,network access not permitted",
};

#define REVDB_PERMISSION_NONE		(0)
#define REVDB_PERMISSION_FILE		(1<<0)
#define REVDB_PERMISSION_NETWORK	(1<<1)

enum REVDBDatabaseType
{
	kREVDBDatabaseTypeOracle,
	kREVDBDatabaseTypeMySQL,
	kREVDBDatabaseTypePostgreSQL,
	kREVDBDatabaseTypeSQLite,
	kREVDBDatabaseTypeODBC,
	kREVDBDatabaseTypeValentina,
};

static const char *REVDBdatabasetypestrings[] = {
	"oracle",
	"mysql",
	"postgresql",
	"sqlite",
	"odbc",
	"valentina",
};

#define REVDB_DATABASETYPECOUNT (sizeof(REVDBdatabasetypestrings) / sizeof(char *))

// don't handle permissions for oracle, valentina as these drivers won't be included in plugin
static int REVDBdatabasepermissions[] = {
	REVDB_PERMISSION_NONE,
	REVDB_PERMISSION_NETWORK,
	REVDB_PERMISSION_NETWORK,
	REVDB_PERMISSION_FILE,
	REVDB_PERMISSION_FILE | REVDB_PERMISSION_NETWORK,
	REVDB_PERMISSION_NONE,
};

const char *dbtypestrings[] = {
	"NULL",
	"BIT", 
	"CHAR",
	"STRING",
	"WSTRING",
	"BLOB",
	"TIMESTAMP",
	"DATE",
	"TIME",
	"DATETIME",
	"FLOAT",
	"DOUBLE",
	"INTEGER",
	"SMALLINT",
	"WORD",
	"BOOLEAN",
	"LONG"

};

static void *DBcallback_loadmodule(const char *p_path)
{
    int t_success;
    void *t_handle;
    LoadModuleByName(p_path, &t_handle, &t_success);
    if (t_success == EXTERNAL_FAILURE)
        return NULL;
    return t_handle;
}

static void DBcallback_unloadmodule(void *p_handle)
{
    int t_success;
    UnloadModule(p_handle, &t_success);
}

static void *DBcallback_resolvesymbol(void *p_handle, const char *p_symbol)
{
    int t_success;
    void *t_address;
    ResolveSymbolInModule(p_handle, p_symbol, &t_address, &t_success);
    if (t_success == EXTERNAL_FAILURE)
        return NULL;
    return t_address;
}

static DBcallbacks dbcallbacks = {
    DBcallbacks_version,
    DBcallback_loadmodule,
    DBcallback_unloadmodule,
    DBcallback_resolvesymbol,
};

DATABASERECList databaselist;
DBList connectionlist;

#define simpleparse(a,b,c) (((b > a) | (c < a))?True:False)

// OXT-Beyond: Emscripten's string.h declares a strlwr of its own
#if defined(__EMSCRIPTEN__)
#define strlwr revdb_strlwr
#endif

static char *strlwr(char *str)
{
    while (*str)
    {
        *str = tolower(*str);
        str++;
    }
    return str;
}

// What a call gives the script. There is none only if there was no memory for it, and then the script
// gets an error
static void GiveResult(char *p_result, char **r_result, Bool *r_error)
{
	if (p_result == NULL)
	{
		p_result = istrdup(DBNoMemory);
		*r_error = True;
	}
	*r_result = p_result;
}

// What is left of the calls for Valentina, a database that there is no driver for any more: they have
// nothing to say
static void GiveNothing(char **r_result, Bool *r_pass, Bool *r_error)
{
	*r_error = False;
	*r_pass = False;
	GiveResult(istrdup(""), r_result, r_error);
}

// Why a connection could not do what it was asked for, as a result, or NULL if it was for want of
// memory
static char *CopyErrorOf(DBConnection *p_connection)
{
	const char *t_message;
	t_message = p_connection -> getErrorMessage();
	return strcmp(t_message, DBNoMemory) != 0 ? istrdup(t_message) : NULL;
}

static char *NumberToString(unsigned int p_number)
{
	char *t_string;
	t_string = (char *)malloc(INTSTRSIZE);
	if (t_string != NULL)
		snprintf(t_string, INTSTRSIZE, "%d", p_number);
	return t_string;
}

// The handlers that are given the name of a file are declared for UTF-8, so that it can have any
// letter: a native string has those of one alphabet only. All else that goes to a database or comes
// from one is in the native encoding in them too, as in every other handler. These give NULL if
// there is no memory. (The engine owns the native strings, until the handler is done.)
static char *NativeFromUTF8(const char *p_string)
{
	int t_success;
	const char *t_native;
	t_native = ConvertCStringToNativeFromUTF8(p_string, &t_success);
	return t_success != EXTERNAL_FAILURE ? const_cast<char *>(t_native) : NULL;
}

static char *CopyAsUTF8(const char *p_native)
{
	int t_success;
	const char *t_string;
	t_string = ConvertCStringFromNativeToUTF8(p_native, &t_success);
	return t_success != EXTERNAL_FAILURE ? istrdup(t_string) : NULL;
}

static char **CopyNativeArguments(char *args[], int nargs)
{
	ExternalOwned<char *> t_native((char **)malloc((nargs + 1) * sizeof(char *)));
	if (!t_native)
		return NULL;
	for (int i = 0; i < nargs; i++)
	{
		t_native.get()[i] = NativeFromUTF8(args[i]);
		if (t_native.get()[i] == NULL)
			return NULL;
	}
	t_native.get()[nargs] = NULL;
	return t_native.release();
}

// A list of texts with a comma after each but the last, as large_buffer_t gives it in the end
static void AppendItem(large_buffer_t& x_list, const char *p_item, bool p_is_last)
{
	x_list . append(p_item, strlen(p_item));
	x_list . append(p_is_last ? '\0' : ',');
}

static void AppendNumber(large_buffer_t& x_list, unsigned int p_number, bool p_is_last)
{
	char t_number[INTSTRSIZE];
	snprintf(t_number, sizeof(t_number), "%d", p_number);
	AppendItem(x_list, t_number, p_is_last);
}

void REVDB_Init(char *args[], int nargs, char **retstring,
		   Bool *pass, Bool *error)
{
	*error = False;
	*pass = False;

	GiveResult(istrdup(""), retstring, error);
}

/// Returns the version of revdb.
void REVDB_Version(char *args[], int nargs, char **retstring,
		   Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = False;
	*pass = False;
	 result = istrdup(REVDB_VERSIONSTRING);
	GiveResult(result, retstring, error);
}


int util_stringcompare(const char *s1, const char *s2, int n)
{
    int i;
    char c1, c2;
    for (i=0; i<n; i++)
    {
        c1 = tolower(*s1++);
        c2 = tolower(*s2++);
        if (c1 < c2) return -1;
        if (c1 > c2) return 1;
        if (!c1) return 0;
    }
    return 0;
}

//utility function for iterating over connectionlist to find cursor
DBCursor *findcursor(int cursid)
{
	DBObjectList *connlist = connectionlist.getList();
	DBObjectList::iterator theIterator;
	for (theIterator = connlist->begin(); theIterator != connlist->end(); theIterator++){
		DBConnection *curconnection = (DBConnection *)(*theIterator);
		DBCursor *tcursor = curconnection->findCursor(cursid);
		if (tcursor) return tcursor;
	}
	return NULL;
}

// AL-2015-02-10: [[ SB Inclusions ]] Add function to load database driver using new module loading callbacks
// (Each of these is NULL too if there is no memory for it, and says so then)
DATABASEREC *LoadDatabaseDriverFromName(const char *p_type, bool &x_no_memory)
{
    int t_retvalue;
    void *t_handle;
    t_handle = NULL;
    LoadModuleByName(p_type, &t_handle, &t_retvalue);
    
    if (t_handle == NULL)
        return NULL;
    
    DATABASEREC *t_result;
    t_result = new (nothrow) DATABASEREC;
    if (t_result == NULL)
    {
        UnloadModule(t_handle, &t_retvalue);
        x_no_memory = true;
        return NULL;
    }
	t_result -> driverref = t_handle;
    
    void *id_counterref_ptr, *new_connectionref_ptr, *release_connectionref_ptr;
    void *set_callbacksref_ptr;
    id_counterref_ptr = NULL;
    new_connectionref_ptr = NULL;
    release_connectionref_ptr = NULL;
    set_callbacksref_ptr = NULL;
    
    ResolveSymbolInModule(t_handle, "setidcounterref", &id_counterref_ptr, &t_retvalue);
    ResolveSymbolInModule(t_handle, "newdbconnectionref", &new_connectionref_ptr, &t_retvalue);
    ResolveSymbolInModule(t_handle, "releasedbconnectionref", &release_connectionref_ptr, &t_retvalue);
    ResolveSymbolInModule(t_handle, "setcallbacksref", &set_callbacksref_ptr, &t_retvalue);
    
    t_result -> idcounterptr = (idcounterrefptr)id_counterref_ptr;
    t_result -> newconnectionptr = (new_connectionrefptr)new_connectionref_ptr;
    t_result -> releaseconnectionptr = (release_connectionrefptr)release_connectionref_ptr;
    t_result -> setcallbacksptr = (set_callbacksrefptr)set_callbacksref_ptr;
    
    return t_result;
}

DATABASEREC *LoadDatabaseDriverInFolder(const char *p_folder,
                                        const char *p_type,
                                        bool &x_no_memory)
{
    size_t t_size = strlen(p_folder) + strlen("/db") + strlen(p_type) + 1;
    ExternalOwned<char> t_libname((char *)malloc(t_size));
    if (!t_libname)
    {
        x_no_memory = true;
        return nullptr;
    }
    snprintf(t_libname.get(), t_size, "%s/db%s", p_folder, p_type);
    
    return LoadDatabaseDriverFromName(t_libname.get(), x_no_memory);
}

DATABASEREC *LoadDatabaseDriver(const char *p_type, bool &x_no_memory)
{
    DATABASEREC *t_database_rec = nullptr;
    
    ExternalOwned<char> t_name(istrdup(p_type));
    ExternalOwned<char> t_lowercase_type(istrdup(p_type));
    if (!t_name || !t_lowercase_type)
    {
        x_no_memory = true;
        return nullptr;
    }
    strlwr(t_lowercase_type.get());
    const char *t_type = t_lowercase_type.get();

    if (revdbdriverpaths != nullptr)
    {
        t_database_rec = LoadDatabaseDriverInFolder(revdbdriverpaths, p_type, x_no_memory);

        // Older versions took the bytes of the native path for UTF-8. A script that encoded the
        // path by itself got past that, and still does
        if (t_database_rec == nullptr)
        {
            const char *t_native_path = NativeFromUTF8(revdbdriverpaths);
            if (t_native_path == nullptr)
                x_no_memory = true;
            else if (strcmp(t_native_path, revdbdriverpaths) != 0)
                t_database_rec = LoadDatabaseDriverInFolder(t_native_path, p_type, x_no_memory);
        }
    }
    else
    {
        t_database_rec = LoadDatabaseDriverInFolder(".", t_type, x_no_memory);
        
        
        if (t_database_rec == nullptr)
            t_database_rec = LoadDatabaseDriverInFolder("./Database Drivers",
                                                        t_type,
                                                        x_no_memory);

        if (t_database_rec == nullptr)
            t_database_rec = LoadDatabaseDriverInFolder("./database_drivers",
                                                        t_type,
                                                        x_no_memory);

        if (t_database_rec == nullptr)
            t_database_rec = LoadDatabaseDriverInFolder("./drivers",
                                                        t_type,
                                                        x_no_memory);
    }
    
    if (t_database_rec != nullptr)
    {
        databaselist . push_back(t_database_rec);
        t_database_rec -> dbname = std::move(t_name);
        if (t_database_rec -> idcounterptr)
            (*t_database_rec -> idcounterptr)(&idcounter);
        if (t_database_rec -> setcallbacksptr)
            (*t_database_rec -> setcallbacksptr)(&dbcallbacks);
    }
	
	return t_database_rec;
}

void UnloadDatabaseDriver(DATABASEREC *rec)
{
    int t_retvalue;
    UnloadModule(rec->driverref, &t_retvalue);
    delete rec;
}

void REVDB_INIT()
{
}

void REVDB_QUIT()
{
	DBObjectList::iterator theIterator;
	DBObjectList *connlist = connectionlist.getList();
	for (theIterator = connlist->begin(); theIterator != connlist->end(); theIterator++){
		DBObject *curobject = (DBObject *)(*theIterator);
		DATABASEREC *databaserec = NULL;
		DATABASERECList::iterator theIterator2;

		DBConnection *tconnection = (DBConnection *)curobject;
		for (theIterator2 = databaselist.begin(); theIterator2 != databaselist.end(); theIterator2++){
			DATABASEREC *tdatabaserec = (DATABASEREC *)(*theIterator2);
			if (util_stringcompare(tdatabaserec->dbname.get(),tconnection->getconnectionstring(),
				(int)strlen(tconnection->getconnectionstring())) == 0){
				databaserec = tdatabaserec;
				break;
			}
		}
		if (databaserec != NULL && databaserec ->releaseconnectionptr != NULL)
			(*databaserec->releaseconnectionptr)(tconnection);
	}
	connlist->clear();
	DATABASERECList::iterator theIterator2;
	for (theIterator2 = databaselist.begin(); theIterator2 != databaselist.end(); theIterator2++){
		DATABASEREC *tdatabaserec = (DATABASEREC *)(*theIterator2);
		UnloadDatabaseDriver(tdatabaserec);
	}
	databaselist.clear();
}

//get column number by name
int findcolumn(DBCursor *thecursor, char *colname)
{
	int i;
	for (i = 1; i <= thecursor->getFieldCount();i++)
		if (util_stringcompare(colname,thecursor->getFieldName(i),(int)strlen(colname)+1) == 0)
			return i;
	return 0;
}

/// @brief Utility function to parse a variable name that might be an array reference
/// @param x_name null terminated string containing the full variable name to parse, which ends before the key afterwards
/// @return the key's name, which is empty if there is none
/// The name can be something like "tVariable" or something like "tArray[key]".
static const char *parseVariableName(char *x_name)
{
	char *t_key;
	t_key = strchr(x_name, '[');
	if (t_key == NULL)
		return "";

	// (the last char is the "]")
	*t_key++ = '\0';
	if (*t_key != '\0')
		t_key[strlen(t_key) - 1] = '\0';
	return t_key;
}

/// @brief Utility function to get the value of a variable, or of an element of an array
/// @param r_value what it holds, which is the engine's. Its buffer is NULL if there is no such variable
/// @return false if there is no memory for the value
static bool GetValueOfVariable(const char *p_variable, const char *p_key, ExternalString& r_value)
{
	r_value . buffer = NULL;
	r_value . length = 0;

	int t_status;
	GetVariableEx(p_variable, p_key, &r_value, &t_status);
	if (t_status != EXTERNAL_FAILURE)
		return true;

	// If the variable is there, it is its value that could not be had
	int t_element_count;
	t_element_count = 0;
	GetArray(p_variable, &t_element_count, NULL, NULL, &t_status);
	return t_status == EXTERNAL_FAILURE;
}

// The values for the placeholders of a query. OK-2008-12-09: They are copies. Because the engine
// retains ownership of what it gives, using that can lead to problems where the engine overwrites the
// buffer, leading to the wrong values being inserted into databases.
class QueryValues
{
public:
	QueryValues() : m_values(NULL), m_count(0) {}
	~QueryValues()
	{
		for (int i = 0; i < m_count; i++)
			free((void *)m_values[i] . sptr);
		delete[] m_values;
	}

	QueryValues(const QueryValues&) = delete;
	QueryValues& operator = (const QueryValues&) = delete;

	// Both give false without memory
	bool makeRoom(int p_count)
	{
		m_values = new (nothrow) DBString[p_count];
		return m_values != NULL;
	}
	bool add(const ExternalString& p_value, Bool p_is_binary)
	{
		// (an empty one has a buffer, too. One of 2 GB or more has a length below 0 here)
		char *t_copy;
		t_copy = p_value . length >= 0 ? (char *)malloc((size_t)p_value . length + 1) : NULL;
		if (t_copy == NULL)
			return false;
		memcpy(t_copy, p_value . buffer, p_value . length);
		t_copy[p_value . length] = '\0';
		m_values[m_count++] . Set(t_copy, p_value . length, p_is_binary);
		return true;
	}

	DBString *get() { return m_values; }
	int count() { return m_count; }

private:
	DBString *m_values;
	int m_count;
};


static char **s_sort_keys;
static int SortKeysCallback(const void *a, const void *b)
{
	unsigned int t_index_a, t_index_b;
	t_index_a = *(unsigned int *)a;
	t_index_b = *(unsigned int *)b;

	char *t_key_a, *t_key_b;
	t_key_a = s_sort_keys[t_index_a];
	t_key_b = s_sort_keys[t_index_b];

	if (t_key_a[0] == '*' && t_key_a[1] == 'b')
		t_key_a += 2;

	if (t_key_b[0] == '*' && t_key_b[1] == 'b')
		t_key_b += 2;

	int t_key_index_a, t_key_index_b;
	t_key_index_a = atoi(t_key_a);
	t_key_index_b = atoi(t_key_b);

	return t_key_index_a - t_key_index_b;
}

//extract arguments from variable list or array. Gives false without memory
static bool BindVariables(char *p_arguments[], int p_argument_count, QueryValues& r_values)
{
	// p_argument_count includes the connection id and the query. Therefore if it's 2 or less this means
	// there are no parameters to bind.
	if (p_argument_count <= 2)
		return true;

	int t_return_value;

	// If there is only a single argument to bind, it may be an array. If there are more than 3 arguments, none of them
	// can be arrays.
	if (p_argument_count == 3)
	{
		int t_element_count;
		t_element_count = 0;

		// Work out if the third argument is an array or not
		GetArray(p_arguments[2], &t_element_count, NULL, NULL, &t_return_value);

		if (t_element_count != 0)
		{
			ExternalOwned<char *> t_array_keys((char **)calloc(t_element_count, sizeof(char *)));
			ExternalOwned<ExternalString> t_array_values((ExternalString *)calloc(t_element_count, sizeof(ExternalString)));
			ExternalOwned<unsigned int> t_map((unsigned int *)calloc(t_element_count, sizeof(unsigned int)));
			if (!t_array_keys || !t_array_values || !t_map || !r_values . makeRoom(t_element_count))
				return false;

			// (the array is there, so only memory can be missing)
			GetArray(p_arguments[2], &t_element_count, t_array_values . get(), t_array_keys . get(), &t_return_value);
			if (t_return_value == EXTERNAL_FAILURE)
				return false;
			
			// MW-2008-02-29: [[ Bug 5893 ]] We need to sort the list of keys and values before binding
			//   as keys are unordered. To do this we create a temporary sequence of integers, and use
			//   qsort. This 'map' is then used to fetch keys and values from the array.
			for(int i = 0; i < t_element_count; ++i)
				t_map . get()[i] = i;

			s_sort_keys = t_array_keys . get();
			qsort(t_map . get(), t_element_count, sizeof(unsigned int), SortKeysCallback);

			// If there are multiple elements...
			for (int i = 0; i < t_element_count; i++)
			{
				unsigned int t_index;
				t_index = t_map . get()[i];

				char *t_key_buffer;
				t_key_buffer = t_array_keys . get()[t_index];

				// Ensure that the key is an integer (and at the same time determine if the element is binary)
				char *t_end_pointer;
				Bool t_is_binary;
				t_is_binary = False;
				strtol(t_key_buffer, &t_end_pointer, 10);
				if (*t_end_pointer != 0)
				{
					if (strlen(t_key_buffer) >= 2 && t_key_buffer[0] == '*' && t_key_buffer[1] == 'b')
					{
						strtol((t_key_buffer + 2), &t_end_pointer, 10);
						if (*t_end_pointer != 0)
						{
							// This array element is neither an integer or an integer prefixed by "*b"
							// therefore we ignore it and skip onto the next element.
							continue;
						}
						else
							t_is_binary = True;
					}
					else
						t_is_binary = False;
				}

				if (!r_values . add(t_array_values . get()[t_index], t_is_binary))
					return false;
			}

			return true;
		}
	}

	if (!r_values . makeRoom(p_argument_count - 2))
		return false;
	for (int i = 2; i < p_argument_count; i++)
	{
		Bool t_is_binary;
		t_is_binary = False;

		char *t_name;
		t_name = p_arguments[i];
		if (strlen(t_name) >= 2 && (t_name[0] == '*' && t_name[1] == 'b'))
		{
			t_is_binary = True;
			t_name += 2;
		}	

		// OK-2007-07-16: Enhancement 3603, allow for variable names in the form "pArray[key]"
		const char *t_key;
		t_key = parseVariableName(t_name);

		ExternalString t_value;
		if (!GetValueOfVariable(t_name, t_key, t_value))
			return false;

		if (t_value . buffer != NULL && !r_values . add(t_value, t_is_binary))
			return false;
	}

	return true;
}


//utility function to get column data by number. Gives NULL if there is no memory for it
static char *GetColumnByNumber(DBCursor *thecursor, int columnid, char *varname)
{
	unsigned int colsize;
	colsize = 0;

	// OK-2007-06-18 : Part of fix for bug 4211
	// (a cursor without records has no data to give, and then it is empty)
	char t_no_data[1] = { '\0' };
	char *coldata;
	if (thecursor -> getRecordCount() != 0)
		coldata = thecursor -> getFieldDataBinary(columnid, colsize);
	else
		coldata = t_no_data;
	
	// (the column is there, so there was no memory for the data)
	if (coldata == NULL)
		return NULL;

	if (colsize == 0xFFFFFFFF)
		colsize = (unsigned int)strlen(coldata);

	if (varname == NULL)
	{
		char *t_result;
		t_result = (char *)malloc((size_t)colsize + 1);
		if (t_result != NULL)
		{
			memcpy(t_result, coldata, colsize);
			t_result[colsize] = '\0';
		}
		return t_result;
	}

	// OK-2007-07-04: Bug 3602. Enhancement request to allow variable name to be an array key.
	const char *t_key;
	t_key = parseVariableName(varname);

	if (!REVDBinited && thecursor -> getConnection() -> getConnectionType() == CT_ORACLE && colsize > 64000)
		return istrdup(errors[REVDBERR_LICENSE]);

	// (If the variable can't be set for want of memory the engine tells the script)
	int retvalue;
	ExternalString val;
	val.buffer = coldata;
	val.length = colsize;
	SetVariableEx(varname, t_key, &val, &retvalue);
	return istrdup("");
}


inline const char *BooltoStr(Bool b) {return b == True?"True":"False";}

/// @brief Sets the location that revdb should look for drivers next time a connection is attempted.
/// @param driverPath The folder path to look for drivers in. This should be a path in LiveCode format.
/// No input checking is carried out, if the path is invalid, then the intended drivers will just not be found.
void REVDB_SetDriverPath(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	*error = False;
	*pass = False;
	if (nargs == 1)
	{
		char *t_path;
		t_path = istrdup(args[0]);
		if (t_path == NULL)
		{
			GiveResult(NULL, retstring, error);
			return;
		}
		free(revdbdriverpaths);
		revdbdriverpaths = t_path;
	}
	GiveResult(istrdup(""), retstring, error);
}

void REVDB_GetDriverPath(char *p_arguments[], int p_argument_count, char **r_return_string, Bool *r_pass, Bool *r_error)
{
	*r_error = False;
	*r_pass = False;
	/* OXT-Beyond: no path is set until revSetDatabaseDriverPath is called
	 * (the IDE sets one; a standalone usually never does, and revdb then
	 * looks for its drivers beside the application). The path was copied
	 * with strdup all the same, which ended the engine on signal 11; now
	 * the answer is empty. */
	if (revdbdriverpaths == NULL)
		GiveResult(istrdup(""), r_return_string, r_error);
	else
		GiveResult(istrdup(revdbdriverpaths), r_return_string, r_error);
}

/// @brief Opens a connection to a database.
/// @param databaseType String used to determine which database driver is loaded.
/// @param host The host to connect to in the format address:port.
/// @param databaseName The name of the database to use.
/// @param username The username to log into the database with.
/// @param password The password to log into the database with.
/// @param useSSL Whether to use SSL or not. This parameter is ignored by all drivers except MySQL. The default for MySQL, if this parameter is empty is to use SSL.
/// @param valentinaCacheSize Ignored by all other drivers.
/// @param valentinaMacSerial Ignored by all other drivers.
/// @param valentinaWindowsSerial Ignored by all other drivers.
///
/// @return An integer connection id if successful. Otherwise the return value is an error string from the driver that describes the problem. The SQLite driver returns
/// empty if there was an error connecting. Throws an error if less than 5 arguments are given.
///
/// Finds and loads the appropriate database driver, then obtains access to a connection object from the driver.
/// Calls the connect() method of the connection object, passing all the parameters except the database type.
/// The only difference in semantics between drivers is that MySQL takes the useSSL parameter and Valentina takes the valentinaCacheSize, 
/// valentinaMacSerial and valentinaWindowsSerial parameters.
void REVDB_Connect(char *utf8_args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;

	ExternalOwned<char *> t_native_args(CopyNativeArguments(utf8_args, nargs));
	if (!t_native_args)
	{
		GiveResult(NULL, retstring, error);
		return;
	}
	char **args = t_native_args.get();
	
	// MW-2014-01-30: [[ Sqlite382 ]] Make this a little more flexible - only require at least
	//   one argument.
	if (nargs >= 1) 
	{
		*error = False;
		char *dbtype = args[0];
		DBConnection *newconnection = NULL;
		DATABASEREC *databaserec = NULL;
		DATABASERECList::iterator theIterator;
		for (theIterator = databaselist.begin(); theIterator != databaselist.end(); theIterator++)
		{
			DATABASEREC *tdatabaserec = (DATABASEREC *)(*theIterator);
			if (util_stringcompare(tdatabaserec->dbname.get(),dbtype,(int)strlen(dbtype)) == 0)
			{
				databaserec = tdatabaserec;
				break;
			}
		}

		// check access permissions of known database types
		size_t t_dbtype_index;
		for (t_dbtype_index = 0; t_dbtype_index < REVDB_DATABASETYPECOUNT; t_dbtype_index++)
		{
			if (util_stringcompare(REVDBdatabasetypestrings[t_dbtype_index], dbtype, (int)strlen(dbtype)) == 0)
				break;
		}
		if (t_dbtype_index < REVDB_DATABASETYPECOUNT)
		{
			const char *t_place = nargs >= 2 ? utf8_args[1] : "";
			if ((REVDBdatabasepermissions[t_dbtype_index] & REVDB_PERMISSION_FILE) && !SecurityCanAccessFileUTF8(t_place))
			{
				*error = True;
				result = istrdup(errors[REVDBERR_NOFILEPERMS]);
			}
			else if ((REVDBdatabasepermissions[t_dbtype_index] & REVDB_PERMISSION_NETWORK) && !SecurityCanAccessHostUTF8(t_place))
			{
				*error = True;
				result = istrdup(errors[REVDBERR_NONETPERMS]);
			}
		}

		if (!*error)
		{
			bool t_no_memory = false;
			if (!databaserec)
				databaserec = LoadDatabaseDriver(dbtype, t_no_memory);

			if (databaserec && databaserec ->newconnectionptr) 
			{
				newconnection = (*databaserec->newconnectionptr)();
				t_no_memory = newconnection == NULL;
			}

			if (newconnection != NULL)
			{
				// (A driver of an older version has no number for its version, as isLegacy knows)
				bool t_is_file = nargs >= 2 &&
					!static_cast<CDBConnection *>(newconnection)->isLegacy() &&
					static_cast<DBConnection2 *>(newconnection)->getVersion() >= 3;
				if (t_is_file ?
					static_cast<DBConnection3 *>(newconnection)->connectToFile(utf8_args[1], &args[1], nargs - 1) :
					newconnection->connect(&args[1],nargs-1))
				{
					connectionlist.add(newconnection);
					unsigned int connid = newconnection->GetID();
					result = NumberToString(connid);
				}
				else 
				{
					ExternalOwned<char> t_error(CopyErrorOf(newconnection));
					result = t_error ? CopyAsUTF8(t_error.get()) : NULL;
					if (databaserec && databaserec ->releaseconnectionptr)
					   (*databaserec->releaseconnectionptr)(newconnection);
				}
			}
			else if (!t_no_memory)
				result = istrdup(errors[REVDBERR_DBTYPE]);
		}
	}
	else
	{
		result = istrdup(errors[REVDBERR_SYNTAX]);
		*error = True;
	}
	GiveResult(result, retstring, error);
}

/// @brief Closes a connection to a database
/// @param connectionId The integer id of the connection to close.
/// @return Empty if successful, an error string otherwise.
///
/// Locates the appropriate connection object by its id, then uses the DATABASEREC::releaseconnectionptr method
/// to release the connection. Throws an error if the wrong number of parameters is given. If pConnectionId is invalid
/// then REVDB_Disconnect returns an error string.
void REVDB_Disconnect(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	*error = True;
	*pass = False;

	if (nargs != 1)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), retstring, error);
		*error = True;
		return;
	}

	*error = False;
	unsigned int connectionid = strtoul (*args, NULL, 10);

	if (!connectionlist . find(connectionid))
	{	
		GiveResult(istrdup(errors[REVDBERR_BADCONNECTION]), retstring, error);
		*error = True;
		return;
	}

	DBObjectList::iterator t_iterator;
	DBObjectList *connlist = connectionlist.getList();
	for (t_iterator = connlist -> begin(); t_iterator != connlist -> end(); t_iterator++)
	{
		DBObject *curobject = (DBObject *)(*t_iterator);
		if (curobject -> GetID() == connectionid)
		{
			DATABASEREC *databaserec = NULL;
			DATABASERECList::iterator theIterator2;
			DBConnection *tconnection = (DBConnection *)curobject;
			for (theIterator2 = databaselist.begin(); theIterator2 != databaselist.end(); theIterator2++)
			{
				DATABASEREC *tdatabaserec = (DATABASEREC *)(*theIterator2);
				if ((util_stringcompare(tdatabaserec->dbname.get(),tconnection->getconnectionstring(), (int)strlen(tconnection->getconnectionstring())) == 0) || (util_stringcompare(tdatabaserec->dbname.get(),"odbc", (int)strlen("odbc")) == 0))
				{
					databaserec = tdatabaserec;
					break;
				}
			}
			if (databaserec && databaserec->releaseconnectionptr)
			{
				(*databaserec -> releaseconnectionptr)(tconnection);
            }
		
			connlist->erase(t_iterator);
			break;
		}
	}

	GiveResult(istrdup(""), retstring, error);
}

/// @brief Commit the last transaction.
/// @param connectionId The integer id of the connection to use.
/// @return Empty if successful, an error string otherwise.
///
/// Throws an error if the wrong number of parameters is given. Returns an error string
/// If pConnectionId is invalid then an error string is returned, otherwise will always return empty.
/// The behavior of this command depends on the driver being used in the following manner.
/// @par MySQL
/// Has no affect.
/// @par ODBC
/// Has no affect.
/// @par Oracle
/// Commits the last transaction using ocom()
/// @par Postgresql
/// Commits the last transaction using PQExec(..., "COMMIT").
/// @par SQLite
/// Commits the last transaction using basicExec("commit").
void REVDB_Commit(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int connectionid = atoi(*args);
		DBConnection *theconnection = (DBConnection *)connectionlist.find(connectionid);

		if (theconnection) 
		{
			theconnection->transCommit();
			result = istrdup("");
		}
		else 
		{
			result = istrdup(errors[REVDBERR_BADCONNECTION]);
			*error = True;
		}
	}
	else 
	{
		result = istrdup(errors[REVDBERR_SYNTAX]);
		*error = True;
	}

	GiveResult(result, retstring, error);
}


/// @brief Rollback the last transaction
/// @param connectionId The integer id of the connection to use.
///
/// Throws an error if the wrong number of parameters are given. Returns an error string if an invalid
/// connection id is given, otherwise returns empty.
/// The behavior of this command depends on the driving being used in the following manner.
/// @par MySQL
/// Has no affect.
/// @par ODBC
/// Rolls back with SQLEndTran(..., SQL_ROLLBACK), which only matters when
/// the connection's autocommit is off.
/// @par Oracle
/// Rolls back the last transaction using orol().
/// @par Postgresql
/// Rolls back the last trasaction using PQExec(..., "ROLLBACK").
/// @par SQLite
/// Rolls back the last transaction using basicExec("rollback").
/// (Until OXT-Beyond 0.2.7-rc.6.10, transCommit was called here instead, so
/// PostgreSQL, SQLite and ODBC committed.)
/// \return Empty if successful, an error string otherwise.
void REVDB_Rollback(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int connectionid = atoi(*args);
		DBConnection *theconnection = (DBConnection *)connectionlist.find(connectionid);

		// OXT-Beyond: transRollback, as the command's name and its
		// dictionary entry say; it called transCommit, so a "rolled back"
		// PostgreSQL or SQLite transaction was committed (seth's decision,
		// 2026-10-31). MySQL's transRollback does nothing, as its
		// transCommit does, so MySQL is unchanged
		if (theconnection)
		{
			theconnection->transRollback();
			result = istrdup("");
		}
		else 
		{
			result = istrdup(errors[REVDBERR_BADCONNECTION]);
			*error = True;
		}
	}
	else
		result = istrdup(errors[REVDBERR_SYNTAX]);

	GiveResult(result, retstring, error);
}

/// @brief Returns the most recent connection error for a database.
/// @param connectionId The integer id of the connection to use.
///
/// Throws an error if the wrong number of parameters is given. Returns an error string if
/// an invalid connection id is given. Otherwise, the return value of this function depends on the current driver in the following manner.
/// @par MySQL
/// Returns error message for the most recent invoked API call that failed.
/// @par ODBC
/// Returns the first 512 characters of the error message for the most recent API call that failed.
/// @par Oracle
/// Returns the first 512 characters of the error message for the most recent API call that failed.
/// @par Postgresql
/// Returns the error message most recently generated by an operation on the connection.
/// @par SQLite
/// Returns error message for the last API call that failed.
void REVDB_ConnectionErr(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1) 
	{
		*error = False;
		int connectionid = atoi(*args);
		DBConnection *theconnection = (DBConnection *)connectionlist.find(connectionid);

		if (theconnection)
            // AL-2013-11-08 [[ Bug 11149 ]] Make sure most recent error string is available to revDatabaseConnectResult
			result = istrdup(theconnection->getErrorMessage(True));
		else
		{
			result = istrdup(errors[REVDBERR_BADCONNECTION]);
			*error = True;
		}
	}
	else 
		result = istrdup(errors[REVDBERR_SYNTAX]);

	GiveResult(result, retstring, error);
}

/// @brief Executes an SQL query
/// @param connectionId The integer connection id to use.
/// @param query The SQL query to execute
/// @return Either an error string or an integer representing the number of rows affected.
///
/// Throws an error if less than two parameters are given. Returns an error string if an invalid connection id is given.
/// If an error occurs in executing the query, the driver specific error messsage is returned (See REVDB_ConnectionErr).
/// Otherwise the number of affected rows is returned. This will be 0 for any query that is not SELECT, INSERT, UPDATE or DELETE.
void REVDB_Execute(char *p_arguments[], int p_argument_count, char **p_return_string, Bool *p_pass, Bool *p_error)
{
	*p_error = True;
	*p_pass = False;

	if (p_argument_count < 2) 
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), p_return_string, p_error);
		return;
	}

	*p_error = False;
	int t_connection_id;
	t_connection_id = atoi(p_arguments[0]);

	DBConnection *t_connection;
	t_connection = (DBConnection *)connectionlist.find(t_connection_id);

	char *t_query;
	t_query = p_arguments[1];

	if (t_connection == NULL)
	{
		GiveResult(istrdup(errors[REVDBERR_BADCONNECTION]), p_return_string, p_error);
		*p_error = True;
		return;
	}

	QueryValues t_values;
	if (!BindVariables(p_arguments, p_argument_count, t_values))
	{
		GiveResult(NULL, p_return_string, p_error);
		return;
	}

	unsigned int t_affected_rows;
	char *t_result;
	if (t_connection -> sqlExecute(t_query, t_values . get(), t_values . count(), t_affected_rows))
		t_result = NumberToString(t_affected_rows);
	else 
		t_result = CopyErrorOf(t_connection);
	GiveResult(t_result, p_return_string, p_error);
}


/// @brief Executes an sql query and returns a result set id
/// @param connectionId The integer connection id to use
/// @param query The SQL query to execute.
/// @param variablesList Either a list of variable names or an array name
///
/// @return An integer result set id.
void REVDB_Query(char *p_arguments[], int p_argument_count, char **p_return_string, Bool *p_pass, Bool *p_error)
{
	*p_error = True;
	*p_pass = False;

	if (p_argument_count < 2)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), p_return_string, p_error);
		return;
	}

	*p_error = False;
	int t_connection_id;
	t_connection_id = atoi(p_arguments[0]);

	DBConnection *t_connection;
	t_connection = (DBConnection *)connectionlist . find(t_connection_id);

	if (t_connection == NULL)
	{
		GiveResult(istrdup(errors[REVDBERR_BADCONNECTION]), p_return_string, p_error);
		*p_error = True;
		return;
	}

	QueryValues t_values;
	if (!BindVariables(p_arguments, p_argument_count, t_values))
	{
		GiveResult(NULL, p_return_string, p_error);
		return;
	}

	char *t_query;
	t_query = p_arguments[1];

	DBCursor *t_cursor;
	t_cursor = t_connection -> sqlQuery(t_query, t_values . get(), t_values . count(), 0);

	char *t_result;
	if (t_cursor != NULL)
		t_result = NumberToString(t_cursor -> GetID());
	else 
		t_result = CopyErrorOf(t_connection);

	GiveResult(t_result, p_return_string, p_error);
}

void REVDB_QueryList(char *p_arguments[], int p_argument_count, char **p_return_string, Bool *p_pass, Bool *p_error)
{
	*p_error = True;
	*p_pass = False;

	if (p_argument_count < 4)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), p_return_string, p_error);
		return;
	}

	*p_error = False;

	// Setup the column and row delimiters and work out their lengths
	const char *t_default_column_delimiter = "\t";
	const char *t_default_row_delimiter = "\n";

	const char *t_column_delimiter;
	t_column_delimiter = p_arguments[0];

	const char *t_row_delimiter;
	t_row_delimiter = p_arguments[1];

	if (t_column_delimiter[0] == '\0') 
		t_column_delimiter = t_default_column_delimiter;

	if (t_row_delimiter[0] == '\0')
		t_row_delimiter = t_default_row_delimiter;

	unsigned int t_column_delimiter_length;
	t_column_delimiter_length = (unsigned int)strlen(t_column_delimiter);

	unsigned int t_row_delimiter_length;
	t_row_delimiter_length = (unsigned int)strlen(t_row_delimiter);

	// Find the connection object
	int t_connection_id;
	t_connection_id = atoi(p_arguments[2]);

	DBConnection *t_connection;
	t_connection = (DBConnection *)connectionlist . find(t_connection_id);
	if (!t_connection)
	{
		GiveResult(istrdup(errors[REVDBERR_BADCONNECTION]), p_return_string, p_error);
		*p_error = True;
		return;
	}

	// Bind the variables and execute the query
	QueryValues t_values;
	if (!BindVariables(&p_arguments[2], p_argument_count - 2, t_values))
	{
		GiveResult(NULL, p_return_string, p_error);
		return;
	}

	char *t_query;
	t_query = p_arguments[3];
	DBCursor *t_cursor;
	t_cursor = t_connection -> sqlQuery(t_query, t_values . get(), t_values . count(), 0);

	if (t_cursor == NULL)
	{
		ExternalOwned<char> t_message(CopyErrorOf(t_connection));
		char *t_result;
		t_result = t_message ? (char *)malloc(266) : NULL;
		if (t_result != NULL)
		{
			strcpy(t_result, "revdberr,");
			strncat(t_result, t_message . get(), 255);
		}
		GiveResult(t_result, p_return_string, p_error);
		return;
	}

	// Build up the return data
	int t_field_count;
	t_field_count = t_cursor -> getFieldCount();

	large_buffer_t t_result;

	if (!t_cursor -> getEOF())
	{
		while (True)
		{
			for (int i = 1; i <= t_field_count; i++)
			{
				unsigned int t_column_size;
				char *t_column_data;
				t_column_data = t_cursor -> getFieldDataBinary(i, t_column_size);

				// (the column is there, so there was no memory for the data)
				if (t_column_data == NULL)
					t_result . fail();
				else if (t_cursor -> getFieldType(i) != FT_WSTRING)
					t_result . append(t_column_data, t_column_size);
				else if (t_column_size / 2 != 0)
				{
					int t_length = 0;
					ExternalOwned<char> t_converted_string(string_from_utf16((unsigned short *)t_column_data, t_column_size / 2, &t_length));
					if (t_converted_string)
						t_result . append(t_converted_string . get(), t_length);
					else
						t_result . fail();
				}

				if (i != t_field_count)
					t_result . append(t_column_delimiter, t_column_delimiter_length);

			}
			t_cursor -> next();
			if (t_cursor -> getEOF() || t_result . failed())
				break;

			t_result . append(t_row_delimiter, t_row_delimiter_length);
		}
	}

	t_cursor -> getConnection() -> deleteCursor(t_cursor -> GetID());

	t_result . append('\0');
	GiveResult(t_result . grab(), p_return_string, p_error);
}

//revdb_closecursor(cursorid) - close database cursor
void REVDB_CloseCursor(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			thecursor->getConnection()->deleteCursor(cursorid);
			result = istrdup("");
		}
		else
		{
			*error = True;
			result = istrdup(errors[REVDBERR_BADCURSOR]);
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}

//revdb_movenext(cursorid) - move to next row in resultset, return true if eof
void REVDB_MoveNext(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1) {
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			Bool eof = thecursor->next();
			result = istrdup(BooltoStr(eof));
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}

//revdb_moveprev(cursorid) - move to previous row in resultset, return true if bof
void REVDB_MovePrev(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{

	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			Bool eof = thecursor->prev();
			result = istrdup(BooltoStr(eof));
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}


//revdb_movefirst(cursorid) - move to first row in resultset, return false if no records
void REVDB_MoveFirst(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			Bool eof = thecursor->first();
			result = istrdup(BooltoStr(eof));
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}


//revdb_movelast(cursorid) - move to last row in resultset, return false if no records
void REVDB_MoveLast(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			Bool eof = thecursor->last();
			result = istrdup(BooltoStr(eof));
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}

bool emulate_move_to(DBCursor *p_cursor, int p_record_index)
{
    // This is the default implementation of move, which will be called if the driver doesn't support it.
	// Here we attempt to emulate random cursor access, although in some cases this won't be possible.
	if (p_record_index < 0)
		return False;
	else if (p_record_index > p_cursor -> getRecordCount() - 1)
		return False;

	// Calculate the difference between the current record number and where we want to move to
	// This will be positive if we are moving forward and negative if moving backwards.
	int t_gap;
	t_gap = p_record_index - p_cursor -> getRecordNumber();

	if (t_gap == 0)
		return True;

	// The absolute value of the difference gives us the number of moves needed to reach the required record.
	for (int i = 0; i < abs(t_gap); i++)
	{
		Bool t_result;
		if (t_gap > 0)
			t_result = p_cursor -> next();
		else
			t_result = p_cursor -> prev();

		if (!t_result)
			return False;
	}

	return True;
}


void REVDB_MoveTo(char *argv[], int argc, char **r_result, Bool* r_pass, Bool* r_error)
{
	*r_error = True;
	*r_result = NULL;
	*r_pass = False;

	if (argc != 2)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), r_result, r_error);
		return;
	}
	
	int t_cursor_id;
	t_cursor_id = atoi(argv[0]);
	
	int t_record_index;
	t_record_index = atoi(argv[1]);
	
	DBCursor *t_cursor;
	t_cursor = findcursor(t_cursor_id);
	if (t_cursor == NULL)
	{
		GiveResult(istrdup(errors[REVDBERR_BADCURSOR]), r_result, r_error);
		return;
	}
	
	DBCursor2 *t_cursor_2;
	CDBConnection *t_connection;
	t_connection = (CDBConnection * )t_cursor -> getConnection();

	if (!t_connection -> isLegacy())
		t_cursor_2 = static_cast<DBCursor2 *>(t_cursor);
	else
		t_cursor_2 = NULL;
	
	if (t_cursor_2 == NULL || t_cursor_2 -> getVersion() < 3)
	{
		// Throw a not supported error (or emulate if possible)
		//...

		bool t_emulation_success;
		t_emulation_success = emulate_move_to(t_cursor, t_record_index);

		if (t_emulation_success)
		{
			*r_error = False;
			GiveResult(istrdup("True"), r_result, r_error);
			return;
		}
		else
		{
			GiveResult(istrdup(errors[REVDBERR_NOT_SUPPORTED]), r_result, r_error);
			return;
		}
	}
	
	DBCursor3 *t_cursor_3;
	t_cursor_3 = static_cast<DBCursor3 *>(t_cursor_2);
	
	bool t_success;
	t_success = t_cursor_3 -> move(t_record_index) != 0;
	
	if (!t_success)
	{
		// Failing to navigate is not a user error, to be consistent with other
		// cursor navigation commands, we report the failure using the result instead.
		*r_error = False;
		GiveResult(istrdup(BooltoStr(t_success)), r_result, r_error);
		return;
	}
	
	// Everything went as expected :o)
	*r_error = False;
	GiveResult(istrdup("True"), r_result, r_error);
}


/// @brief Whether the cursor is at end of file.
/// @param pRecordSetId An integer record set id.
/// @return True if at EOF, false otherwise.
///
/// Returns true if the cursor is *after* the last record.
void REVDB_IsEOF(char *p_arguments[], int p_argument_count, char **retstring, Bool *pass, Bool *error)
{
	*error = True;
	*pass = False;

	if (p_argument_count != 1)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), retstring, error);
		return;
	}

	*error = False;

	int cursorid;
	cursorid = atoi(*p_arguments);

	DBCursor *t_cursor = findcursor(cursorid);
	if (t_cursor == NULL)
	{
		GiveResult(istrdup(errors[REVDBERR_BADCURSOR]), retstring, error);
		*error = True;
		return;
	}
		
	char *t_result;
	t_result = NULL;

	Bool t_eof;
	t_eof = t_cursor -> getEOF();

	if (!REVDBinited && t_cursor -> getConnection() -> getConnectionType() == CT_ORACLE && t_cursor -> getRecordNumber() > 20)
		t_result = istrdup(BooltoStr(True));
	else
		t_result = istrdup(BooltoStr(t_eof));
	
	
	GiveResult(t_result, retstring, error);
}

/// @brief Whether the cursor is pointing to the first record
/// @param pRecordSetId An integer record set id
/// @return true if the cursor is on the first record
void REVDB_IsBOF(char *p_arguments[], int p_argument_count, char **retstring, Bool *pass, Bool *error)
{
	*error = True;
	*pass = False;

	if (p_argument_count != 1)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), retstring, error);
		return;
	}

	*error = False;

	int cursorid;
	cursorid = atoi(*p_arguments);

	DBCursor *t_cursor;
	t_cursor = findcursor(cursorid);

	char *t_result;
	t_result = NULL;
	if (t_cursor)
		t_result = istrdup(BooltoStr(t_cursor -> getBOF()));
	else
	{
		t_result = istrdup(errors[REVDBERR_BADCURSOR]);
		*error = True;
	}
	
	GiveResult(t_result, retstring, error);
}

/// @brief Whether the cursor is at the start of the record set.
/// @param pRecordSetId An integer record set id
/// @return true if the cursor is at the start of the record set, false otherwise
/// The cursor is at the start of the record set if prev() was called when the cursor
/// was pointing to the first record. 
void REVDB_CurrentRecordIsFirst(char *p_arguments[], int p_argument_count, char **p_result, Bool *p_pass, Bool *p_error)
{
	*p_error = True;
	*p_pass = False;

	if (p_argument_count != 1)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), p_result, p_error);
		return;
	}

	*p_error = False;

	int t_cursor_id;
	t_cursor_id = atoi(*p_arguments);

	DBCursor *t_cursor;
	t_cursor = findcursor(t_cursor_id);

	if (t_cursor == NULL)
	{
		GiveResult(istrdup(errors[REVDBERR_BADCURSOR]), p_result, p_error);
		*p_error = True;
	}
	else
	{
		Bool t_result;
		t_result = (t_cursor -> getRecordNumber() == 0);
		GiveResult(istrdup(BooltoStr(t_result)), p_result, p_error);
	}
}

/// @brief Whether the cursor is pointing at the last record.
/// @param pRecordSetId An integer record set id.
/// @return true if the cursor is pointing at the last record, false otherwise.
void REVDB_CurrentRecordIsLast(char *p_arguments[], int p_argument_count, char **p_result, Bool *p_pass, Bool *p_error)
{
	*p_error = True;
	*p_pass = False;

	if (p_argument_count != 1)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), p_result, p_error);
		return;
	}

	*p_error = False;

	int t_cursor_id;
	t_cursor_id = atoi(*p_arguments);

	DBCursor *t_cursor;
	t_cursor = findcursor(t_cursor_id);

	if (t_cursor == NULL)
	{
		GiveResult(istrdup(errors[REVDBERR_BADCURSOR]), p_result, p_error);
		*p_error = True;
	}
	else
	{
		Bool t_result;
		t_result = (t_cursor -> getRecordNumber() == t_cursor -> getRecordCount() - 1);
		GiveResult(istrdup(BooltoStr(t_result)), p_result, p_error);
	}
}

//revdb_recordcount(cursorid) - return number of rows in resultset
void REVDB_RecordCount(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			unsigned int recordcount = thecursor->getRecordCount();
			result = NumberToString(recordcount);
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}

//revdb_currentrecord(cursorid) - return current record
void REVDB_CurrentRecord(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			unsigned int currecord = thecursor->getRecordNumber();
			result = NumberToString(currecord);
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}

//revdb_columncount(cursorid) - return number of records
void REVDB_ColumnCount(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			unsigned int columncount = thecursor->getFieldCount();
			result = NumberToString(columncount);
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}


//revdb_cursorerr(cursorid) - returns cursor error message
void REVDB_CursorErr(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
			result = istrdup(thecursor->getErrorMessage());
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}

/// @brief Lists the number of columns in a table or recordset
/// @param pCursorOrConnectionId This is either interpreted as a cursor id or a connection id, depending on whether a second parameter was given
/// @param pTableName If this parameter is given, then the first parameter is interpreted as a connection id and the columns in the table are returned
void REVDB_ColumnNames(char *p_arguments[], int p_argument_count, char **p_return_string, Bool *p_pass, Bool *p_error)
{
	*p_error = True;
	*p_pass = False;

	if (p_argument_count < 1 || p_argument_count > 2)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), p_return_string, p_error);
		return;
	}

	*p_error = False;

	int t_id;
	t_id = atoi(p_arguments[0]);

	// MW-2008-08-18: [[ Bug 6928 ]] Make sure we record whether we need to free the cursor
	//   when we've finished with it. This is necessary if the 'table' parameter is passed.
	bool t_free_cursor;
	t_free_cursor = false;

	DBCursor *t_cursor;
	t_cursor = NULL;

	if (p_argument_count == 2)
	{
		DBConnection *t_connection;
		t_connection = (DBConnection *)connectionlist . find(t_id);
		if (t_connection == NULL)
		{
			GiveResult(istrdup(errors[REVDBERR_BADCONNECTION]), p_return_string, p_error);
			*p_error = True;
			return;
		}
		
		char *t_table_name;
		t_table_name = p_arguments[1];

		size_t t_size = 15 + strlen(t_table_name);
		ExternalOwned<char> t_query((char *)malloc(t_size));
		if (!t_query)
		{
			GiveResult(NULL, p_return_string, p_error);
			return;
		}
		snprintf(t_query . get(), t_size, "SELECT * FROM %s", t_table_name);

		t_cursor = t_connection -> sqlQuery(t_query . get(), NULL, 0, 0);

		if (t_cursor == NULL)
		{
			if (strcmp(t_connection -> getErrorMessage(kDBErrorStaysUnread), DBNoMemory) == 0)
			{
				GiveResult(NULL, p_return_string, p_error);
				return;
			}
			GiveResult(istrdup(errors[REVDBERR_BADTABLE]), p_return_string, p_error);
			return;
		}
		
		t_free_cursor = true;
	}
	else
	{
		t_cursor = findcursor(t_id);
		if (t_cursor == NULL)
		{
			*p_error = True;
			GiveResult(istrdup(errors[REVDBERR_BADCURSOR]), p_return_string, p_error);
			return;
		}
	}

	large_buffer_t t_names;

	int t_field_count;
	t_field_count = t_cursor -> getFieldCount(); 
	for (int i = 1; i <= t_field_count; i++)
		AppendItem(t_names, t_cursor -> getFieldName(i), i == t_field_count);
	
	// MW-2008-08-28: [[ Bug 7044 ]] Make sure we use the correct destruction method.
	//   When a cursor is created it automagically gets added to the connection's
	//   cursor list, and thus we must delete it using a connection method rather than
	//   just 'delete'.
	if (t_free_cursor)
		t_cursor -> getConnection() -> deleteCursor(t_cursor -> GetID());
	
	GiveResult(t_field_count != 0 ? t_names . grab() : istrdup(""), p_return_string, p_error);
}


//revdb_columntypes(cursorid) - returns comma delimited list of data type for each column
void REVDB_ColumnTypes(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			large_buffer_t t_types;
			int fcount = thecursor->getFieldCount(); 
			for (int i = 1; i <= fcount; i++)
				AppendItem(t_types, dbtypestrings[thecursor->getFieldType(i)], i == fcount);
			result = fcount != 0 ? t_types.grab() : istrdup("");
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}

//revdb_columnlengths(cursorid) - returns comma delimited list of column sizes
void REVDB_ColumnLengths(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			large_buffer_t t_lengths;
			int fcount = thecursor->getFieldCount(); 
			for (int i = 1; i <= fcount; i++)
				AppendNumber(t_lengths, thecursor->getFieldLength(i), i == fcount);
			result = fcount != 0 ? t_lengths.grab() : istrdup("");
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCURSOR]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}

//revdb_cursorconnection(cursorid) - return associated connection with cursor
void REVDB_CursorConnection(char *args[], int nargs, char **retstring,
	       Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int cursorid = atoi(*args);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			unsigned int connid = thecursor->getConnection()->GetID();
			result = NumberToString(connid);
		}
		else
		{
			*error = True;
			result = istrdup(errors[REVDBERR_BADCURSOR]);
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}


//revdb_columnbynum(cursorid,columnnumber,[variable]) 
//- returns data in column, set variable to binary data if passed
void REVDB_ColumnByNumber(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	*error = True;
	*pass = False;

	if (nargs < 2)
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), retstring, error);
		return;
	}

	*error = False;

	int t_cursor_id;
	t_cursor_id = atoi(args[0]);

	DBCursor *t_cursor;
	t_cursor = findcursor(t_cursor_id);

	if (t_cursor == NULL)
	{
		*error = True;
		GiveResult(istrdup(errors[REVDBERR_BADCURSOR]), retstring, error);
		return;
	}
		
	int t_column_id;
	t_column_id = atoi(args[1]);

	if (t_column_id < 1 || t_column_id > (t_cursor -> getFieldCount()))
	{
		GiveResult(istrdup(errors[REVDBERR_BADCOLUMNNUM]), retstring, error);
		return;
	}

	GiveResult(GetColumnByNumber(t_cursor, t_column_id, nargs == 3? args[2]: NULL), retstring, error);
}


/// @brief Returns data from a column.
/// @param pCursorId The integer id of the cursor to retrieve the data from
/// @param pColumnName The name of the column to retrieve the data from
/// @param pVariableName (optional) The data will be placed into this variable if given
/// 
void REVDB_ColumnByName(char *p_arguments[], int p_argument_count, char **p_return_string, Bool *p_pass, Bool *p_error)
{
	*p_error = True;
	*p_pass = False;

	if (p_argument_count < 2) 
	{
		GiveResult(istrdup(errors[REVDBERR_SYNTAX]), p_return_string, p_error);
		return;
	}

	*p_error = False;

	int t_cursor_id;
	t_cursor_id = atoi(p_arguments[0]);

	DBCursor *t_cursor;
	t_cursor = findcursor(t_cursor_id);

	if (t_cursor == NULL)
	{
		*p_error = True;
		GiveResult(istrdup(errors[REVDBERR_BADCURSOR]), p_return_string, p_error);
		return;
	}

	int t_column_id;
	t_column_id = findcolumn(t_cursor, p_arguments[1]);
	if (t_column_id == 0)
	{
		GiveResult(istrdup(errors[REVDBERR_BADCOLUMNNAME]), p_return_string, p_error);
		return;
	}

	GiveResult(GetColumnByNumber(t_cursor, t_column_id, p_argument_count == 3 ? p_arguments[2]: NULL), p_return_string, p_error);
}

//revdb_connections - returns item delimited list of connections
void REVDB_Connections(char *args[], int nargs, char **retstring,
					   Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = False;
	*pass = False;
	DBObjectList *connlist = connectionlist.getList();
	DBObjectList::iterator theIterator;
	large_buffer_t t_ids;
	DBObjectList::size_type numconnections = 0;
	for (theIterator = connlist->begin(); theIterator != connlist->end(); theIterator++)
		AppendNumber(t_ids, (*theIterator)->GetID(), ++numconnections == connlist->size());
	result = numconnections != 0 ? t_ids.grab() : istrdup("");
	GiveResult(result, retstring, error);
}

//revdb_connections(cursorid) - returns item delimited list of cursors per connection
void REVDB_Cursors(char *args[], int nargs, char **retstring,
				   Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int connectionid = atoi(*args);
		DBConnection *theconnection = (DBConnection *)connectionlist.find(connectionid);
		if (theconnection)
		{
			large_buffer_t t_ids;
			int numcursors = theconnection->countCursors();
			for (int i = 0; i < numcursors; i++)
				AppendNumber(t_ids, theconnection->findCursorIndex(i)->GetID(), i == numcursors - 1);
			result = numcursors != 0 ? t_ids.grab() : istrdup("");
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCONNECTION]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}


//revdb_connections(cursorid) - returns item delimited list of cursors per connection
void REVDB_DBType(char *args[], int nargs, char **retstring,
				   Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1)
	{
		*error = False;
		int connectionid = atoi(*args);
		DBConnection *theconnection = (DBConnection *)connectionlist.find(connectionid);
		if (theconnection) 
			result = istrdup(theconnection->getconnectionstring());
		else
		{
			result = istrdup(errors[REVDBERR_BADCONNECTION]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}

void REVDB_TableNames(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs == 1) 
	{
		*error = False;
		int connectionid = atoi(*args);
		DBConnection *theconnection = (DBConnection *)connectionlist.find(connectionid);
		if (theconnection)
		{
			// (negative where the driver had no memory for them)
			int bufsize = 0;
			theconnection->getTables( NULL, &bufsize);
			if (bufsize >= 0)
				result = (char *)calloc(bufsize + 1, 1);
			if (result != NULL)
				theconnection->getTables(result, &bufsize);
			if (bufsize < 0)
			{
				free(result);
				result = NULL;
			}
		}
		else
		{
			result = istrdup(errors[REVDBERR_BADCONNECTION]);
			*error = True;
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}


void REVDB_ValentinaCursorRef(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	GiveNothing(retstring, pass, error);
}


void REVDB_ValentinaConnectionRef(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	GiveNothing(retstring, pass, error);
}

//- returns data in column, set variable to binary data if passed
void REVDB_ColumnIsNull(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	char *result = NULL;
	*error = True;
	*pass = False;
	if (nargs >= 2)
	{
		*error = False;
		int cursorid = atoi(args[0]);
		int columnid = atoi(args[1]);
		DBCursor *thecursor = findcursor(cursorid);
		if (thecursor)
		{
			Bool isnull = thecursor->getFieldIsNull(columnid);
			result = istrdup(BooltoStr(isnull));
		}
		else
		{
			*error = True;
			result = istrdup(errors[REVDBERR_BADCURSOR]);
		}
	}
	else result = istrdup(errors[REVDBERR_SYNTAX]);
	GiveResult(result, retstring, error);
}


void REVDB_ValentinaDBRefToConnection(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	GiveNothing(retstring, pass, error);
}


void REVDB_GetValentinaDBRef(char *args[], int nargs, char **retstring, Bool *pass, Bool *error)
{
	GiveNothing(retstring, pass, error);
}

void REVDB_Valentina(char *args[], int nargs, char **retstring, Bool *pass, Bool *error) 
{
	GiveNothing(retstring, pass, error);
}

extern "C"
{
#ifdef WIN32
    void __declspec(dllexport) shutdownXtable(void);
#else
    void shutdownXtable(void) __attribute__((visibility("default")));
#endif
}

void OXTCefFinalise(void);
void shutdownXtable(void)
{
    REVDB_QUIT();
}

EXTERNAL_BEGIN_DECLARATIONS("revDB")
	EXTERNAL_DECLARE_FUNCTION("oxtdb_init", REVDB_Init)
	EXTERNAL_DECLARE_FUNCTION_UTF8("oxtdb_connect", REVDB_Connect)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_disconnect", REVDB_Disconnect)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_connectionerr", REVDB_ConnectionErr)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_commit", REVDB_Commit)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_rollback", REVDB_Rollback)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_execute", REVDB_Execute)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_query", REVDB_Query)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_queryblob", REVDB_Query)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_closecursor", REVDB_CloseCursor)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_movenext", REVDB_MoveNext)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_moveprev", REVDB_MovePrev)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_movefirst", REVDB_MoveFirst)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_movelast", REVDB_MoveLast)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_iseof", REVDB_IsEOF)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_isbof", REVDB_IsBOF)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_recordcount", REVDB_RecordCount)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_currentrecord", REVDB_CurrentRecord)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_columncount", REVDB_ColumnCount)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_cursorerr", REVDB_CursorErr)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_columnnames", REVDB_ColumnNames)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_columnbynumber", REVDB_ColumnByNumber)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_columnlengths", REVDB_ColumnLengths)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_cursorconnection", REVDB_CursorConnection)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_columnbyname", REVDB_ColumnByName)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_connections", REVDB_Connections)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_cursors", REVDB_Cursors)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_dbtype", REVDB_DBType)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_columntypes", REVDB_ColumnTypes)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_columnisnull", REVDB_ColumnIsNull)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_valentinadbref", REVDB_ValentinaConnectionRef)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_valentinacursorref", REVDB_ValentinaCursorRef)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_querylist", REVDB_QueryList)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_valentinadbreftoconnection", REVDB_ValentinaDBRefToConnection)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_getvalentinadbref", REVDB_GetValentinaDBRef)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_valentina", REVDB_Valentina)
	EXTERNAL_DECLARE_COMMAND_UTF8("oxtdb_setdriverpath", REVDB_SetDriverPath)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_tablenames", REVDB_TableNames)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_version", REVDB_Version)

	EXTERNAL_DECLARE_FUNCTION_UTF8("oxtOpenDatabase", REVDB_Connect)
	EXTERNAL_DECLARE_COMMAND("oxtCloseDatabase", REVDB_Disconnect)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseConnectResult", REVDB_ConnectionErr)
	EXTERNAL_DECLARE_COMMAND("oxtCommitDatabase", REVDB_Commit)
	EXTERNAL_DECLARE_COMMAND("oxtRollBackDatabase", REVDB_Rollback)
	EXTERNAL_DECLARE_COMMAND("oxtExecuteSQL", REVDB_Execute)
	EXTERNAL_DECLARE_FUNCTION("oxtQueryDatabase", REVDB_Query)
	EXTERNAL_DECLARE_FUNCTION("oxtQueryDatabaseBLOB", REVDB_Query)
	EXTERNAL_DECLARE_COMMAND("oxtCloseCursor", REVDB_CloseCursor)
	EXTERNAL_DECLARE_COMMAND("oxtMoveToNextRecord", REVDB_MoveNext)
	EXTERNAL_DECLARE_COMMAND("oxtMoveToPreviousRecord", REVDB_MovePrev)
	EXTERNAL_DECLARE_COMMAND("oxtMoveToFirstRecord", REVDB_MoveFirst)
	EXTERNAL_DECLARE_COMMAND("oxtMoveToLastRecord", REVDB_MoveLast)
	EXTERNAL_DECLARE_COMMAND("oxtMoveToRecord", REVDB_MoveTo)
	EXTERNAL_DECLARE_FUNCTION("oxtCurrentRecordIsFirst", REVDB_CurrentRecordIsFirst)
	EXTERNAL_DECLARE_FUNCTION("oxtCurrentRecordIsLast", REVDB_CurrentRecordIsLast)
	EXTERNAL_DECLARE_FUNCTION("oxtQueryIsAtEnd", REVDB_IsEOF)
	EXTERNAL_DECLARE_FUNCTION("oxtQueryIsAtStart", REVDB_IsBOF)
	EXTERNAL_DECLARE_FUNCTION("oxtNumberOfRecords", REVDB_RecordCount)
	EXTERNAL_DECLARE_FUNCTION("oxtCurrentRecord", REVDB_CurrentRecord)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseColumnCount", REVDB_ColumnCount)
	EXTERNAL_DECLARE_FUNCTION("oxtQueryResult", REVDB_CursorErr)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseColumnNames", REVDB_ColumnNames)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseTableNames", REVDB_TableNames)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseColumnNumbered", REVDB_ColumnByNumber)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseColumnLengths", REVDB_ColumnLengths)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseID", REVDB_CursorConnection)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseColumnNamed", REVDB_ColumnByName)
	EXTERNAL_DECLARE_FUNCTION("oxtOpenDatabases", REVDB_Connections)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseCursors", REVDB_Cursors)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseType", REVDB_DBType)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseColumnTypes", REVDB_ColumnTypes)
	EXTERNAL_DECLARE_FUNCTION("oxtDatabaseColumnIsNull", REVDB_ColumnIsNull)
	EXTERNAL_DECLARE_COMMAND_UTF8("oxtSetDatabaseDriverPath", REVDB_SetDriverPath)
	EXTERNAL_DECLARE_FUNCTION_UTF8("oxtGetDatabaseDriverPath", REVDB_GetDriverPath)

	EXTERNAL_DECLARE_FUNCTION("oxtdb_valentinadbref", REVDB_ValentinaConnectionRef)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_valentinacursorref", REVDB_ValentinaCursorRef)
	EXTERNAL_DECLARE_FUNCTION("oxtDataFromQuery", REVDB_QueryList)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_valentinadbreftoconnection", REVDB_ValentinaDBRefToConnection)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_getvalentinadbref", REVDB_GetValentinaDBRef)
	EXTERNAL_DECLARE_FUNCTION("oxtdb_valentina", REVDB_Valentina)

	// OXT-Beyond: the same by the names they had before, which go on working
	EXTERNAL_DECLARE_FUNCTION("revdb_init", REVDB_Init)
	EXTERNAL_DECLARE_FUNCTION_UTF8("revdb_connect", REVDB_Connect)
	EXTERNAL_DECLARE_FUNCTION("revdb_disconnect", REVDB_Disconnect)
	EXTERNAL_DECLARE_FUNCTION("revdb_connectionerr", REVDB_ConnectionErr)
	EXTERNAL_DECLARE_FUNCTION("revdb_commit", REVDB_Commit)
	EXTERNAL_DECLARE_FUNCTION("revdb_rollback", REVDB_Rollback)
	EXTERNAL_DECLARE_FUNCTION("revdb_execute", REVDB_Execute)
	EXTERNAL_DECLARE_FUNCTION("revdb_query", REVDB_Query)
	EXTERNAL_DECLARE_FUNCTION("revdb_queryblob", REVDB_Query)
	EXTERNAL_DECLARE_FUNCTION("revdb_closecursor", REVDB_CloseCursor)
	EXTERNAL_DECLARE_FUNCTION("revdb_movenext", REVDB_MoveNext)
	EXTERNAL_DECLARE_FUNCTION("revdb_moveprev", REVDB_MovePrev)
	EXTERNAL_DECLARE_FUNCTION("revdb_movefirst", REVDB_MoveFirst)
	EXTERNAL_DECLARE_FUNCTION("revdb_movelast", REVDB_MoveLast)
	EXTERNAL_DECLARE_FUNCTION("revdb_iseof", REVDB_IsEOF)
	EXTERNAL_DECLARE_FUNCTION("revdb_isbof", REVDB_IsBOF)
	EXTERNAL_DECLARE_FUNCTION("revdb_recordcount", REVDB_RecordCount)
	EXTERNAL_DECLARE_FUNCTION("revdb_currentrecord", REVDB_CurrentRecord)
	EXTERNAL_DECLARE_FUNCTION("revdb_columncount", REVDB_ColumnCount)
	EXTERNAL_DECLARE_FUNCTION("revdb_cursorerr", REVDB_CursorErr)
	EXTERNAL_DECLARE_FUNCTION("revdb_columnnames", REVDB_ColumnNames)
	EXTERNAL_DECLARE_FUNCTION("revdb_columnbynumber", REVDB_ColumnByNumber)
	EXTERNAL_DECLARE_FUNCTION("revdb_columnlengths", REVDB_ColumnLengths)
	EXTERNAL_DECLARE_FUNCTION("revdb_cursorconnection", REVDB_CursorConnection)
	EXTERNAL_DECLARE_FUNCTION("revdb_columnbyname", REVDB_ColumnByName)
	EXTERNAL_DECLARE_FUNCTION("revdb_connections", REVDB_Connections)
	EXTERNAL_DECLARE_FUNCTION("revdb_cursors", REVDB_Cursors)
	EXTERNAL_DECLARE_FUNCTION("revdb_dbtype", REVDB_DBType)
	EXTERNAL_DECLARE_FUNCTION("revdb_columntypes", REVDB_ColumnTypes)
	EXTERNAL_DECLARE_FUNCTION("revdb_columnisnull", REVDB_ColumnIsNull)
	EXTERNAL_DECLARE_FUNCTION("revdb_valentinadbref", REVDB_ValentinaConnectionRef)
	EXTERNAL_DECLARE_FUNCTION("revdb_valentinacursorref", REVDB_ValentinaCursorRef)
	EXTERNAL_DECLARE_FUNCTION("revdb_querylist", REVDB_QueryList)
	EXTERNAL_DECLARE_FUNCTION("revdb_valentinadbreftoconnection", REVDB_ValentinaDBRefToConnection)
	EXTERNAL_DECLARE_FUNCTION("revdb_getvalentinadbref", REVDB_GetValentinaDBRef)
	EXTERNAL_DECLARE_FUNCTION("revdb_valentina", REVDB_Valentina)
	EXTERNAL_DECLARE_COMMAND_UTF8("revdb_setdriverpath", REVDB_SetDriverPath)
	EXTERNAL_DECLARE_FUNCTION("revdb_tablenames", REVDB_TableNames)
	EXTERNAL_DECLARE_FUNCTION("revdb_version", REVDB_Version)

	EXTERNAL_DECLARE_FUNCTION_UTF8("revOpenDatabase", REVDB_Connect)
	EXTERNAL_DECLARE_COMMAND("revCloseDatabase", REVDB_Disconnect)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseConnectResult", REVDB_ConnectionErr)
	EXTERNAL_DECLARE_COMMAND("revCommitDatabase", REVDB_Commit)
	EXTERNAL_DECLARE_COMMAND("revRollBackDatabase", REVDB_Rollback)
	EXTERNAL_DECLARE_COMMAND("revExecuteSQL", REVDB_Execute)
	EXTERNAL_DECLARE_FUNCTION("revQueryDatabase", REVDB_Query)
	EXTERNAL_DECLARE_FUNCTION("revQueryDatabaseBLOB", REVDB_Query)
	EXTERNAL_DECLARE_COMMAND("revCloseCursor", REVDB_CloseCursor)
	EXTERNAL_DECLARE_COMMAND("revMoveToNextRecord", REVDB_MoveNext)
	EXTERNAL_DECLARE_COMMAND("revMoveToPreviousRecord", REVDB_MovePrev)
	EXTERNAL_DECLARE_COMMAND("revMoveToFirstRecord", REVDB_MoveFirst)
	EXTERNAL_DECLARE_COMMAND("revMoveToLastRecord", REVDB_MoveLast)
	EXTERNAL_DECLARE_COMMAND("revMoveToRecord", REVDB_MoveTo)
	EXTERNAL_DECLARE_FUNCTION("revCurrentRecordIsFirst", REVDB_CurrentRecordIsFirst)
	EXTERNAL_DECLARE_FUNCTION("revCurrentRecordIsLast", REVDB_CurrentRecordIsLast)
	EXTERNAL_DECLARE_FUNCTION("revQueryIsAtEnd", REVDB_IsEOF)
	EXTERNAL_DECLARE_FUNCTION("revQueryIsAtStart", REVDB_IsBOF)
	EXTERNAL_DECLARE_FUNCTION("revNumberOfRecords", REVDB_RecordCount)
	EXTERNAL_DECLARE_FUNCTION("revCurrentRecord", REVDB_CurrentRecord)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseColumnCount", REVDB_ColumnCount)
	EXTERNAL_DECLARE_FUNCTION("revQueryResult", REVDB_CursorErr)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseColumnNames", REVDB_ColumnNames)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseTableNames", REVDB_TableNames)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseColumnNumbered", REVDB_ColumnByNumber)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseColumnLengths", REVDB_ColumnLengths)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseID", REVDB_CursorConnection)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseColumnNamed", REVDB_ColumnByName)
	EXTERNAL_DECLARE_FUNCTION("revOpenDatabases", REVDB_Connections)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseCursors", REVDB_Cursors)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseType", REVDB_DBType)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseColumnTypes", REVDB_ColumnTypes)
	EXTERNAL_DECLARE_FUNCTION("revDatabaseColumnIsNull", REVDB_ColumnIsNull)
	EXTERNAL_DECLARE_COMMAND_UTF8("revSetDatabaseDriverPath", REVDB_SetDriverPath)
	EXTERNAL_DECLARE_FUNCTION_UTF8("revGetDatabaseDriverPath", REVDB_GetDriverPath)

	EXTERNAL_DECLARE_FUNCTION("revdb_valentinadbref", REVDB_ValentinaConnectionRef)
	EXTERNAL_DECLARE_FUNCTION("revdb_valentinacursorref", REVDB_ValentinaCursorRef)
	EXTERNAL_DECLARE_FUNCTION("revDataFromQuery", REVDB_QueryList)
	EXTERNAL_DECLARE_FUNCTION("revdb_valentinadbreftoconnection", REVDB_ValentinaDBRefToConnection)
	EXTERNAL_DECLARE_FUNCTION("revdb_getvalentinadbref", REVDB_GetValentinaDBRef)
	EXTERNAL_DECLARE_FUNCTION("revdb_valentina", REVDB_Valentina)
EXTERNAL_END_DECLARATIONS

