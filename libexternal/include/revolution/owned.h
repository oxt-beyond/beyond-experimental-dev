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

#ifndef __REVOLUTION_EXTERNAL_OWNED__
#define __REVOLUTION_EXTERNAL_OWNED__

#include <stdlib.h>
#include <memory>

// What malloc, strdup and the functions of revolution/support.h give, and an external gives back.
// That happens by itself when the variable goes, whichever way out of the function is taken:
//
//   ExternalOwned<char> t_path(os_path_resolve(p_path));
//   if (!t_path)
//       return false;
//   open(t_path . get(), O_RDONLY);
//
// What goes on to somebody else is t_path . release().

struct ExternalOwnedFree
{
	void operator () (void *p_block) const
	{
		free(p_block);
	}
};

template<typename T> using ExternalOwned = std::unique_ptr<T, ExternalOwnedFree>;

#endif
