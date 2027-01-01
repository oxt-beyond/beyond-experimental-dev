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

#ifndef __OXT_STACKFILE_OBJECTS__
#define __OXT_STACKFILE_OBJECTS__

// Reads an object of a stack file into p_object, which is new and has p_parent from then on.
// r_object is it if it could be read. If it couldn't it is gone, and the result is not IO_NORMAL.
template<class T>
IO_stat OXTStackFileLoadObject(T *p_object, OXTObject *p_parent, IO_handle p_stream, uint32_t p_version, T*& r_object)
{
	OXTAutoPointer<T> t_object(p_object);

	// (The file says how many there are)
	if (!OXTMemoryHasRoom())
		return IO_ERROR;
	t_object -> setparent(p_parent);

	IO_stat t_stat = t_object -> load(p_stream, p_version);
	if (t_stat == IO_NORMAL)
		r_object = t_object . Release();
	return t_stat;
}

#endif
