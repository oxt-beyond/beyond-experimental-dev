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

/* Prints what a script gets from revDB over ODBC: this is revDB's own ODBC
   driver (revdb/src), used as revdb.cpp uses it, with the iODBC of
   thirdparty/libiodbc.

     odbc_scripts <connection string> <user> <password> <cursors> [query]

   opens the connection as revOpenDatabase("odbc", ...) does; with "query"
   it then uses it as revExecuteSQL, revQueryDatabase, the revMoveTo
   commands and revDatabaseTableNames do. Text is printed with every byte
   that is not a printable ASCII character as <xx>, and what is long as its
   length and a hash. */

#include <locale.h>
#include <stdio.h>
#include <string.h>

#include "dbodbc.h"

static const unsigned long long k_no_hash = 14695981039346656037ULL;

static unsigned long long Hash(unsigned long long hash, const char *text, size_t length)
{
	for (size_t i = 0; i < length; i++)
		hash = (hash ^ (unsigned char) text[i]) * 1099511628211ULL;
	return hash;
}

static void Show(const char *what, const char *text, size_t length)
{
	printf("%s: ", what);
	if (length > 80)
	{
		printf("(%lu bytes, %016llx) ", (unsigned long) length, Hash(k_no_hash, text, length));
		length = 20;
	}
	for (size_t i = 0; i < length; i++)
		if (text[i] >= 32 && text[i] < 127)
			putchar(text[i]);
		else
			printf("<%02x>", (unsigned char) text[i]);
	putchar('\n');
}

static void ShowError(const char *what, DBConnection_ODBC &connection)
{
	const char *text = connection . getErrorMessage(False);
	Show(what, text, strlen(text));
}

/* The row the cursor is on: every column, or the first and a hash of all */
static void ShowRow(DBCursor *cursor, bool whole)
{
	printf("row %d, at start %d, at end %d\n", cursor -> getRecordNumber(), cursor -> getBOF(), cursor -> getEOF());
	unsigned long long hash = k_no_hash;
	for (int i = 1; i <= cursor -> getFieldCount(); i++)
	{
		unsigned int length = 0;
		const char *data = cursor -> getFieldDataBinary(i, length);
		hash = Hash(hash, (const char *) &length, sizeof(length));
		hash = Hash(hash, data, length);
		if (!whole && i > 1)
			continue;
		char what[32];
		sprintf(what, "  %d%s", i, cursor -> getFieldIsNull(i) ? " (null)" : "");
		Show(what, data, length);
	}
	if (!whole)
		printf("  all %016llx\n", hash);
}

static void Execute(DBConnection_ODBC &connection, const char *query, DBString *values, int count)
{
	unsigned int rows = 0;
	char copy[200];
	strcpy(copy, query);
	Bool ok = connection . sqlExecute(copy, values, count, rows);
	printf("execute %d, %u rows\n", ok, rows);
	ShowError("  error", connection);
}

int main(int argc, char *argv[])
{
	if (argc < 5)
		return 2;
	/* as the engine does when it starts */
	setlocale(LC_ALL, "");
	unsigned int ids = 0;
	setidcounterref(&ids);

	DBConnection_ODBC connection;
	/* (the second argument, the database's name, is not used for ODBC) */
	char no_name[] = "";
	char *args[] = { argv[1], no_name, argv[2], argv[3], argv[4] };
	Bool open = connection . connect(args, 5);
	printf("open %d\n", open);
	ShowError("  error", connection);
	fflush(stdout);
	if (!open || argc < 6)
		return 0;

	const char *type = connection . getconnectionstring();
	Show("type", type, strlen(type));

	Execute(connection, "INSERT INTO t VALUES (1)", NULL, 0);
	char text[] = "some text", binary[] = "\0\xe9 bytes";
	DBString values[2];
	values[0] . Set(text, 9, False);
	values[1] . Set(binary, 8, True);
	Execute(connection, "INSERT INTO t VALUES (:1, :2)", values, 2);

	char query[] = "SELECT * FROM t";
	DBCursor *cursor = connection . sqlQuery(query, NULL, 0, 0);
	printf("query %d\n", cursor != NULL);
	ShowError("  error", connection);
	if (cursor != NULL)
	{
		printf("%d columns, %d rows\n", cursor -> getFieldCount(), cursor -> getRecordCount());
		for (int i = 1; i <= cursor -> getFieldCount(); i++)
			printf("  %s, type %d, length %u\n", cursor -> getFieldName(i), cursor -> getFieldType(i), cursor -> getFieldLength(i));
		ShowRow(cursor, true);
		static const char k_moves[] = "nnnnflppn";
		for (const char *move = k_moves; *move != '\0'; move++)
		{
			Bool moved = *move == 'n' ? cursor -> next() : *move == 'p' ? cursor -> prev() : *move == 'f' ? cursor -> first() : cursor -> last();
			printf("move %c %d\n", *move, moved);
			ShowRow(cursor, move == k_moves);
		}
		printf("move to 2 %d\n", static_cast<DBCursor_ODBC *>(cursor) -> move(2));
		ShowRow(cursor, false);
		connection . deleteCursor(cursor -> GetID());
	}

	int size = 0;
	connection . getTables(NULL, &size);
	char *tables = new char[size + 1]();
	connection . getTables(tables, &size);
	Show("tables", tables, strlen(tables));
	delete[] tables;

	connection . transCommit();
	connection . transRollback();
	connection . disconnect();
	printf("closed\n");
	return 0;
}
