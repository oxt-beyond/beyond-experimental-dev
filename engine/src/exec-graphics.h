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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC_GRAPHICS__
#define __MC_EXEC_GRAPHICS__

// Colours, and drawing into an image.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void MCGraphicsEvalIsAColor(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCGraphicsEvalIsNotAColor(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCGraphicsEvalIsAPoint(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCGraphicsEvalIsNotAPoint(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCGraphicsEvalIsARectangle(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCGraphicsEvalIsNotARectangle(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);

void MCGraphicsEvalIsWithin(MCExecContext& ctxt, MCPoint point, MCRectangle rectangle, bool& r_result);
void MCGraphicsEvalIsNotWithin(MCExecContext& ctxt, MCPoint point, MCRectangle rectangle, bool& r_result);

void MCGraphicsExecFlipSelection(MCExecContext& ctxt, bool horizontal);
void MCGraphicsExecFlipImage(MCExecContext& ctxt, MCImage *image, bool horizontal);

void MCGraphicsExecResetPaint(MCExecContext& ctxt);

void MCGraphicsExecCropImage(MCExecContext& ctxt, MCImage *image, MCRectangle bounds);

void MCGraphicsExecRotateSelection(MCExecContext& ctxt, integer_t angle);
void MCGraphicsExecRotateImage(MCExecContext& ctxt, MCImage *image, integer_t angle);

void MCGraphicsExecPrepareImage(MCExecContext& ctxt, MCImage *image);
void MCGraphicsExecPrepareImageFile(MCExecContext& ctxt, MCStringRef filename);

void MCGraphicsGetImageCacheLimit(MCExecContext &ctxt, uinteger_t &r_value);
void MCGraphicsSetImageCacheLimit(MCExecContext &ctxt, uinteger_t p_value);
void MCGraphicsGetImageCacheUsage(MCExecContext &ctxt, uinteger_t &r_value);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_GRAPHICS__
