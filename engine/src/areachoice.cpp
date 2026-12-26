/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "prefix.h"

#include "areachoice.h"
#include "util.h"

// What is smaller than this in both directions is a click
static const uint16_t kSmallest = 4;

void MCAreaChoice::Press(MCPoint p_place)
{
	if (IsDone())
		return;

	// (with another button down already it begins anew, from here)
	if (m_state == kDrawing)
		InvertOutline(m_area);

	m_state = kDrawing;
	m_start = p_place;
	m_area = MCU_compute_rect(m_start . x, m_start . y, m_start . x, m_start . y);
	InvertOutline(m_area);
}

void MCAreaChoice::Move(MCPoint p_place)
{
	if (m_state != kDrawing)
		return;

	MCRectangle t_area;
	t_area = MCU_compute_rect(m_start . x, m_start . y, p_place . x, p_place . y);
	if (MCU_equal_rect(t_area, m_area))
		return;

	InvertOutline(m_area);
	m_area = t_area;
	InvertOutline(m_area);
}

void MCAreaChoice::Release(MCPoint p_place)
{
	// (a button that was down before this began has nothing to do with it)
	if (m_state != kDrawing)
		return;

	InvertOutline(m_area);
	m_state = kDone;
	m_area = MCU_compute_rect(m_start . x, m_start . y, p_place . x, p_place . y);
	if (m_area . width < kSmallest && m_area . height < kSmallest)
		m_area . width = m_area . height = 0;
}

void MCAreaChoice::Cancel(void)
{
	if (IsDone())
		return;

	if (m_state == kDrawing)
		InvertOutline(m_area);
	m_state = kCancelled;
}
