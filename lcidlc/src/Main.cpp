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

#include <stdio.h>
#include <new>

#include "Scanner.h"
#include "Parser.h"
#include "Interface.h"
#include "Error.h"

#define canvas_idl "/Users/mark/Workspace/revolution/externals/rrecanvas/rrecanvas.lcidl.txt"
#define error_idl "/Users/mark/Workspace/revolution/trunk/lcidlc/interface_error_test.txt"
#define test_idl "/Users/mark/Workspace/revolution/trunk/lcidlc/coverage_test.lcidl"

////////////////////////////////////////////////////////////////////////////////

// Improve XCode error output.
const char *g_input_filename = nil;

int main(int argc, char *argv[])
{
	std::set_new_handler(OutOfMemory);
	if (!OXTInitialize())
		OutOfMemory();
	
	bool t_success;
	t_success = true;

	if (argc != 3)
	{
		fprintf(stderr, "Syntax: lcidlc <input file> <output file/folder>\n");
		return 1;
	}
	
	// Improve XCode error output.
	g_input_filename = argv[1];
    
	ScannerRef t_scanner;
	t_scanner = nil;
	if (t_success)
		t_success = ScannerCreate(argv[1], t_scanner);

	InterfaceRef t_interface;
	t_interface = nil;
	if (t_success)
		t_success = ParserRun(t_scanner, t_interface);
	
	if (t_success && t_interface != nil)
		t_success = InterfaceGenerate(t_interface, argv[2]);

	return t_success ? 0 : 1;
}

////////////////////////////////////////////////////////////////////////////////
