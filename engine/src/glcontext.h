/* Copyright (C) 2019 LiveCode Ltd.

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

#ifndef __GLCONTEXT_H__
#define __GLCONTEXT_H__

#include <graphics.h>

struct __OXTGLContext;
typedef __OXTGLContext* OXTGLContextRef;

struct OXTGLColorVertex
{
	GLshort position[2];
	// color in RGBA byte order
	uint32_t color;
};

struct OXTGLTextureVertex
{
	GLshort position[2];
	GLubyte texture_position[2];
};

enum OXTGLProgramType
{
	kOXTGLProgramTypeNone,
	kOXTGLProgramTypeColor,
	kOXTGLProgramTypeTexture,
};

extern bool OXTGLCheckError(const char *p_prefix);

extern bool OXTGLContextCreate(OXTGLContextRef &r_context);
extern void OXTGLContextDestroy(OXTGLContextRef p_context);
extern bool OXTGLContextInit(OXTGLContextRef p_context);
extern void OXTGLContextReset(OXTGLContextRef p_context);

extern bool OXTGLContextSetProjectionTransform(OXTGLContextRef p_context, const OXTGAffineTransform &p_transform);
extern bool OXTGLContextSetWorldTransform(OXTGLContextRef p_context, const OXTGAffineTransform &p_transform);
extern bool OXTGLContextSetTextureTransform(OXTGLContextRef p_context, const OXTGAffineTransform &p_transform);

extern bool OXTGLContextSelectProgram(OXTGLContextRef p_context, OXTGLProgramType p_program);


extern void OXTPlatformEnableOpenGLMode(void);
extern void OXTPlatformDisableOpenGLMode(void);
extern OXTGLContextRef OXTPlatformGetOpenGLContext(void);


#endif // __GLCONTEXT_H__
