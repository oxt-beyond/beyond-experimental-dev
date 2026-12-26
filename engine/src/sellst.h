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

//
// MCselected object list and clipboard class declarations
//
#ifndef	SELLIST_H
#define	SELLIST_H

#include "dllst.h"
#include "stack.h"

#include <vector>

class MCSellist
{
private:
    
    class MCSelnode;
    
	MCStackHandle m_owner;
	MCSelnode *objects;
	MCSelnode *curobject;
	int2 startx, starty;
	int2 lastx, lasty;
	Boolean locked;
	Boolean dropclone;

	// How many cards and groups are closing, and what was selected in them
	uindex_t m_closing;
	std::vector<MCObjectHandle> m_closed;
    
    void Clean();
    bool IsDeletable();
    
public:
    
	MCSellist();
	~MCSellist();
	MCObjectHandle getfirst();
	bool getids(MCListRef& r_list);
	void clear(Boolean message);
	void top(MCObject *objptr);
	void replace(MCObject *objptr);
	void add(MCObject *objptr, bool p_sendmessage = true);
	void remove(MCObject *objptr, bool p_sendmessage = true);
	void sort();
	uint32_t count();
	MCControl *clone(MCObject *target);
	Exec_stat group(uint2 line, uint2 pos, MCGroup*& r_group);
	Boolean copy();
	Boolean cut();
	Boolean del();
    Boolean usercopy();
    Boolean usercut();
    Boolean userdel();
	void startmove(int2 x, int2 y, Boolean canclone);
	void continuemove(int2 x, int2 y);
	Boolean endmove();
	void lockclear()
	{
		locked = True;
	}
	void unlockclear()
	{
		locked = False;
	}
	void redraw();

	// A selected object that closes is no longer selected, and says so with a
	// message. What closes with its card or group waits for the last of them:
	// then a handler of the message can delete any of them.
	void removeclosed(MCObject *objptr);
	void beginclosing(void);
	void endclosing(void);

private:
	bool clipboard(bool p_is_cut);
};

// While a card or a group closes what is in it
class MCSellistClosing
{
public:
	MCSellistClosing(void);
	~MCSellistClosing(void);

private:
	MCSellistClosing(const MCSellistClosing&);
	MCSellistClosing& operator=(const MCSellistClosing&);

	MCSellist *m_list;
};

#endif
