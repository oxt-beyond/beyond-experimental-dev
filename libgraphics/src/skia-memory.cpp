/* Copyright (C) 2027 OXT-Beyond contributors.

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

// Where Skia gets its memory from. This takes the place of Skia's own SkMemory_malloc.cpp, so
// that its blocks come from where all others do: there is memory for the small ones as long as
// there is the reserve (foundation-memory.cpp), and a script is told of what Skia leaves out when
// there is none for a large one.

#include "graphics.h"
#include "graphics-internal.h"

#include <new>

////////////////////////////////////////////////////////////////////////////////

// A block that Skia can't do without, in the place of p_block if that is not nil. The program ends
// when there is no memory for it. So it gets it as "new" does: a large one can have the reserve too
static void *make_or_end(void *p_block, size_t p_size)
{
	for (;;)
	{
		void *t_block = realloc(p_block, OXTMax(p_size, size_t(1)));
		if (t_block != nullptr)
			return t_block;

		std::new_handler t_no_memory = std::get_new_handler();
		if (t_no_memory == nullptr)
			OXTMemoryNoneLeft();
		t_no_memory();
	}
}

void *sk_malloc_throw(size_t p_size)
{
	return make_or_end(nullptr, p_size);
}

void *sk_realloc_throw(void *p_block, size_t p_size)
{
	return make_or_end(p_block, p_size);
}

void *sk_malloc_flags(size_t p_size, unsigned p_flags)
{
	if ((p_flags & SK_MALLOC_THROW) != 0)
		return make_or_end(nullptr, p_size);

	void *t_block;
	return OXTMemoryAllocate(p_size, t_block) ? t_block : nullptr;
}

void *sk_calloc(size_t p_size)
{
	// (What the system gives for a large one is empty already, and calloc knows that)
	void *t_block = calloc(OXTMax(p_size, size_t(1)), 1);
	if (t_block != nullptr)
		return t_block;
	return OXTMemoryNew(p_size, t_block) ? t_block : nullptr;
}

void *sk_calloc_throw(size_t p_size)
{
	void *t_block = calloc(OXTMax(p_size, size_t(1)), 1);
	if (t_block != nullptr)
		return t_block;
	t_block = make_or_end(nullptr, p_size);
	OXTMemoryClear(t_block, p_size);
	return t_block;
}

void sk_free(void *p_block)
{
	OXTMemoryDeallocate(p_block);
}

void sk_out_of_memory(void)
{
	OXTMemoryNoneLeft();
}

void sk_abort_no_print(void)
{
	abort();
}
