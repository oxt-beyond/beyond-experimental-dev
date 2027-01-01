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

#include "prefix.h"

#if defined(TARGET_SUBPLATFORM_ANDROID)
#define GL_GLEXT_PROTOTYPES
#include <GLES3/gl3.h>
#include <GLES3/gl3ext.h>
#else
#error GLContext not supported on this platform
#endif

#include "glcontext.h"
#include "packed.h"

// Writes what went wrong since the last look into the log, and nothing else depends on it
#ifdef DEBUG_GL
#define OXTGLDebugCheckError(p_prefix) OXTGLCheckError(p_prefix)
#else
#define OXTGLDebugCheckError(p_prefix) (true)
#endif

////////////////////////////////////////////////////////////////////////////////

struct OXTGLProgramConfig
{
	OXTGLProgramType program;

	OXTGAffineTransform projection_transform;
	OXTGAffineTransform world_transform;
	OXTGAffineTransform texture_transform;
};

struct __OXTGLContext
{
	// The version of OpenGL in use.
	GLint opengl_major_version;
	GLint opengl_minor_version;
	
	// Context initialization
	bool is_initialized;

	// programs
	GLuint color_program;
	GLuint texture_program;

	// uniforms
	GLuint c_transform;
	GLuint t_transform;
	GLuint t_texture_transform;

	// buffer
	GLuint buffer;

	// Vertex Array Objects
	GLuint color_vao;
	GLuint texture_vao;

	// current context state
	OXTGLProgramConfig config;
};

////////////////////////////////////////////////////////////////////////////////

static bool OXTGLUniformAffineTransform(GLuint p_uniform, const OXTGAffineTransform &p_transform)
{
	OXTLog("OXTGLUniformAffineTransform(%d, {%f, %f, %f, %f, %f, %f})", p_uniform, p_transform.a, p_transform.b, p_transform.c, p_transform.d, p_transform.tx, p_transform.ty);
	GLfloat t_matrix[] = {
		p_transform.a,
		p_transform.b,
		p_transform.c,
		p_transform.d,
		p_transform.tx,
		p_transform.ty,
	};
	glUniformMatrix3x2fv(p_uniform, 1, false, t_matrix);
	return OXTGLDebugCheckError("uniform transform: ");
}

bool OXTGLCheckError(const char *p_prefix)
{
	if (p_prefix == nil)
		p_prefix = "";

	GLenum t_error;
	t_error = glGetError();

	if (t_error == GL_NO_ERROR)
		return true;

	while (t_error != GL_NO_ERROR)
	{
		OXTLog("%sGL error: %d", p_prefix, t_error);
		t_error = glGetError();
	}

	return true;
}

static bool OXTGLCompileShader(GLuint p_shader_type, const char *p_source, GLuint &r_shader)
{
	bool t_success;
	t_success = true;

	GLuint t_shader;
	t_shader = 0;

	if (t_success)
	{
		t_shader = glCreateShader(p_shader_type);
		t_success = t_shader != 0;
	}

	if (t_success)
	{
		glShaderSource(t_shader, 1, &p_source, nil);
		glCompileShader(t_shader);

		/* DEBUG */
		GLint t_status;
		glGetShaderiv(t_shader, GL_COMPILE_STATUS, &t_status);
		t_success = t_status == GL_TRUE;
		if (!t_success)
		{
			char t_buffer[512];
			glGetShaderInfoLog(t_shader, 512, nil, t_buffer);
			OXTLog("shader compile failed: %s\n%s", t_buffer, p_source);
		}
	}

	if (t_success)
		r_shader = t_shader;
	else
		glDeleteShader(t_shader);

	return t_success;
}

struct OXTGLShaderSourceInfo
{
	GLuint type;
	const char *source;
};

static bool OXTGLCompileProgram(const OXTGLShaderSourceInfo *p_shaders, uindex_t p_shader_count, GLuint &r_program)
{
	bool t_success;
	t_success = true;

	GLuint t_program;
	t_program = 0;

	if (t_success)
	{
		t_program = glCreateProgram();
		t_success = t_program != 0;
	}

	for (uindex_t i = 0; t_success && (i < p_shader_count); i++)
	{
		GLuint t_shader;
		t_success = OXTGLCompileShader(p_shaders[i].type, p_shaders[i].source, t_shader);
		if (t_success)
		{
			glAttachShader(t_program, t_shader);
			glDeleteShader(t_shader);
		}
	}

	if (t_success)
	{
		glLinkProgram(t_program);

		GLint t_status;
		glGetProgramiv(t_program, GL_LINK_STATUS, &t_status);
		t_success = t_status == GL_TRUE;
		if (!t_success)
		{
			char t_buffer[512];
			glGetProgramInfoLog(t_program, 512, nil, t_buffer);
			OXTLog("program link failed: %s", t_buffer);
		}
	}

	if (t_success)
		r_program = t_program;
	else
		glDeleteProgram(t_program);

	return t_success;
}

static const char *s_color_vertex_shader_source =
R"glsl(#version 300 es

uniform mat3x2 pTransform;

in vec2 pPosition;
in vec4 pColor;

out vec4 pFragColor;

void main()
{
	pFragColor = pColor;
	gl_Position = vec4(pTransform * vec3(pPosition, 1.0), 0.0, 1.0);
}
)glsl";

static const char *s_color_fragment_shader_source =
R"glsl(#version 300 es

precision mediump float;
in vec4 pFragColor;

out vec4 outColor;

void main()
{
	outColor = pFragColor;
}
)glsl";

static OXTGLShaderSourceInfo s_color_shaders[] = {
	{GL_VERTEX_SHADER, s_color_vertex_shader_source},
	{GL_FRAGMENT_SHADER, s_color_fragment_shader_source},
};

static const char *s_texture_vertex_shader_source =
R"glsl(#version 300 es

uniform mat3x2 pTransform;

in vec2 pPosition;
in vec2 pTextureCoord;

out vec2 pVertexTextureCoord;
void main()
{
	gl_Position = vec4(pTransform * vec3(pPosition, 1.0), 0.0, 1.0);
	pVertexTextureCoord = pTextureCoord;
}
)glsl";

static const char *s_texture_fragment_shader_source =
R"glsl(#version 300 es

precision mediump float;
uniform mat3x2 pTextureTransform;

in vec2 pVertexTextureCoord;

out vec4 outColor;

uniform sampler2D tex;

void main()
{
	outColor = texture(tex, pTextureTransform * vec3(pVertexTextureCoord, 1.0));
}
)glsl";

static OXTGLShaderSourceInfo s_texture_shaders[] = {
	{GL_VERTEX_SHADER, s_texture_vertex_shader_source},
	{GL_FRAGMENT_SHADER, s_texture_fragment_shader_source},
};

bool OXTGLContextInit(OXTGLContextRef self)
{
	OXTLog("OXTGLContextInit(<%p>)");
	if (self == nil)
		return false;

	if (self->is_initialized)
		return true;

	(void)OXTGLCheckError("pre-init: ");
	bool t_success;
	t_success = true;

	OXTLog("gl Version String: %s", glGetString(GL_VERSION));
	
	// Get the OpenGL version.
	glGetIntegerv(GL_MAJOR_VERSION, &self->opengl_major_version);
	glGetIntegerv(GL_MINOR_VERSION, &self->opengl_minor_version);
	(void)OXTGLDebugCheckError("get version: ");
	
	/* Compile shader programs for drawing solid color & texture */
	GLuint t_color_program;
	t_color_program = 0;
	if (t_success)
		t_success = OXTGLCompileProgram(s_color_shaders, 2, t_color_program);
	(void)OXTGLDebugCheckError("compile color shaders: ");

	GLuint t_texture_program;
	t_texture_program = 0;
	if (t_success)
		t_success = OXTGLCompileProgram(s_texture_shaders, 2, t_texture_program);
	(void)OXTGLDebugCheckError("compile texture shaders: ");

	/* Fetch uniform values */
	GLuint t_cprog_world_transform;
	t_cprog_world_transform = 0;
	GLuint t_tprog_world_transform;
	t_tprog_world_transform = 0;
	GLuint t_tprog_texture_transform;
	t_tprog_texture_transform = 0;
	if (t_success)
	{
		t_cprog_world_transform = glGetUniformLocation(t_color_program, "pTransform");
		t_tprog_world_transform = glGetUniformLocation(t_texture_program, "pTransform");
		t_tprog_texture_transform = glGetUniformLocation(t_texture_program, "pTextureTransform");
		(void)OXTGLDebugCheckError("get uniform locations: ");
	}

	/* Create input buffers */
	GLuint t_buffer;
	t_buffer = 0;
	if (t_success)
	{
		glGenBuffers(1, &t_buffer);
		(void)OXTGLDebugCheckError("create buffers: ");
	}

	/* Create vertex arrays to manage attributes */
	GLuint t_color_vao;
	t_color_vao = 0;
	GLuint t_texture_vao;
	t_texture_vao = 0;
	if (t_success)
	{
		glGenVertexArrays(1, &t_color_vao);
		glGenVertexArrays(1, &t_texture_vao);
		(void)OXTGLDebugCheckError("create VAOs: ");
	}

	/* Set up vertex attributes */
	if (t_success)
	{
		GLint t_position;
		GLint t_color;
		t_position = glGetAttribLocation(t_color_program, "pPosition");
		t_color = glGetAttribLocation(t_color_program, "pColor");
		t_success = t_position != -1 && t_color != -1;
		if (t_success)
		{
			glBindVertexArray(t_color_vao);
			glBindBuffer(GL_ARRAY_BUFFER, t_buffer);
			glEnableVertexAttribArray(t_position);
			glVertexAttribPointer(t_position, 2, GL_SHORT, GL_FALSE, sizeof(OXTGLColorVertex), 0);
			glEnableVertexAttribArray(t_color);
			glVertexAttribPointer(t_color, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(OXTGLColorVertex), (void*)(2 * sizeof(GLshort)));
		}
		(void)OXTGLDebugCheckError("set up color VAO: ");
	}

	if (t_success)
	{
		GLint t_position;
		GLint t_texture_coord;
		t_position = glGetAttribLocation(t_texture_program, "pPosition");
		t_texture_coord = glGetAttribLocation(t_texture_program, "pTextureCoord");
		t_success = t_position != -1 && t_texture_coord != -1;
		if (t_success)
		{
			glBindVertexArray(t_texture_vao);
			glBindBuffer(GL_ARRAY_BUFFER, t_buffer);
			glEnableVertexAttribArray(t_position);
			glVertexAttribPointer(t_position, 2, GL_SHORT, GL_FALSE, sizeof(OXTGLTextureVertex), nil);
			glEnableVertexAttribArray(t_texture_coord);
			glVertexAttribPointer(t_texture_coord, 2, GL_UNSIGNED_BYTE, GL_FALSE, sizeof(OXTGLTextureVertex), (void*)(2 * sizeof(GLshort)));
		}
		(void)OXTGLDebugCheckError("set up texture VAO: ");
	}

	if (t_success)
	{
		self->color_program = t_color_program;
		self->texture_program = t_texture_program;

		self->c_transform = t_cprog_world_transform;
		self->t_transform = t_tprog_world_transform;
		self->t_texture_transform = t_tprog_texture_transform;

		OXTLog("uniforms: %d, %d, %d",
			self->c_transform,
			self->t_transform,
			self->t_texture_transform);
		self->buffer = t_buffer;

		self->color_vao = t_color_vao;
		self->texture_vao = t_texture_vao;

		self->is_initialized = true;
	}
	else
	{
		glDeleteProgram(t_color_program);
		glDeleteProgram(t_texture_program);
		glDeleteVertexArrays(1, &t_color_vao);
		glDeleteVertexArrays(1, &t_texture_vao);
		glDeleteBuffers(1, &t_buffer);
		(void)OXTGLDebugCheckError("init cleanup: ");
	}

	return t_success && OXTGLCheckError("Init: ");
}

static void OXTGLContextFinalize(OXTGLContextRef p_context)
{
	OXTGLContextSelectProgram(p_context, kOXTGLProgramTypeNone);

	glDeleteProgram(p_context->color_program);
	glDeleteProgram(p_context->texture_program);
	glDeleteVertexArrays(1, &p_context->color_vao);
	glDeleteVertexArrays(1, &p_context->texture_vao);
	glDeleteBuffers(1, &p_context->buffer);
}

bool OXTGLContextCreate(OXTGLContextRef &r_context)
{
	OXTGLContextRef t_context;
	if (!OXTMemoryNew(t_context))
		return false;

	OXTLog("created GL context <%p>", t_context);
	r_context = t_context;
	return true;
}

void OXTGLContextDestroy(OXTGLContextRef p_context)
{
	if (p_context == nil)
		return;

	OXTLog("destroying GL context <%p>", p_context);
	OXTGLContextReset(p_context);
	OXTMemoryDelete(p_context);
}

void OXTGLContextReset(OXTGLContextRef p_context)
{
	if (p_context == nil)
		return;
	if (!p_context->is_initialized)
		return;
	OXTGLContextFinalize(p_context);
	OXTMemoryClear(p_context, sizeof(__OXTGLContext));
}

bool OXTGLContextSelectProgram(OXTGLContextRef p_context, OXTGLProgramType p_program)
{
	if (p_context == nil)
		return false;

	p_context->config.program = p_program;

	switch (p_program)
	{
		case kOXTGLProgramTypeNone:
			glUseProgram(0);
			glBindVertexArray(0);
			glBindBuffer(GL_ARRAY_BUFFER, 0);
			break;

		case kOXTGLProgramTypeColor:
			// select color program and related vao and buffer
			glUseProgram(p_context->color_program);
			glBindVertexArray(p_context->color_vao);
			glBindBuffer(GL_ARRAY_BUFFER, p_context->buffer);
			break;

		case kOXTGLProgramTypeTexture:
			// select texture program and related vao and buffer
			glUseProgram(p_context->texture_program);
			glBindVertexArray(p_context->texture_vao);
			glBindBuffer(GL_ARRAY_BUFFER, p_context->buffer);
			break;
	}

	return OXTGLDebugCheckError("switch program: ");
}

static inline bool OXTGLContextUpdateTransform(OXTGLContextRef p_context)
{
	OXTGAffineTransform t_transform;
	t_transform = OXTGAffineTransformConcat(p_context->config.projection_transform, p_context->config.world_transform);

	switch (p_context->config.program)
	{
		case kOXTGLProgramTypeNone:
			return false;

		case kOXTGLProgramTypeColor:
			return OXTGLUniformAffineTransform(p_context->c_transform, t_transform);

		case kOXTGLProgramTypeTexture:
			return OXTGLUniformAffineTransform(p_context->t_transform, t_transform);
	}
}

bool OXTGLContextSetProjectionTransform(OXTGLContextRef p_context, const OXTGAffineTransform &p_transform)
{
	OXTLog("OXTGLContextSetProjectionTransform(<%p>, {%f, %f, %f, %f, %f, %f})", p_context, p_transform.a, p_transform.b, p_transform.c, p_transform.d, p_transform.tx, p_transform.ty);
	if (p_context == nil)
		return false;

	p_context->config.projection_transform = p_transform;

	return OXTGLContextUpdateTransform(p_context);
}

bool OXTGLContextConcatProjectionTransform(OXTGLContextRef p_context, const OXTGAffineTransform &p_transform)
{
	OXTLog("OXTGLContextConcatProjectionTransform({%f, %f, %f, %f, %f, %f})", p_transform.a, p_transform.b, p_transform.c, p_transform.d, p_transform.tx, p_transform.ty);
	if (p_context == nil)
		return false;

	p_context->config.projection_transform = OXTGAffineTransformConcat(p_context->config.projection_transform, p_transform);

	return OXTGLContextUpdateTransform(p_context);
}

bool OXTGLContextSetWorldTransform(OXTGLContextRef p_context, const OXTGAffineTransform &p_transform)
{
	OXTLog("OXTGLContextSetWorldTransform({%f, %f, %f, %f, %f, %f})", p_transform.a, p_transform.b, p_transform.c, p_transform.d, p_transform.tx, p_transform.ty);
	if (p_context == nil)
		return false;

	p_context->config.world_transform = p_transform;

	return OXTGLContextUpdateTransform(p_context);
}

bool OXTGLContextConcatWorldTransform(OXTGLContextRef p_context, const OXTGAffineTransform &p_transform)
{
	OXTLog("OXTGLContextConcatWorldTransform({%f, %f, %f, %f, %f, %f})", p_transform.a, p_transform.b, p_transform.c, p_transform.d, p_transform.tx, p_transform.ty);
	if (p_context == nil)
		return false;

	p_context->config.world_transform = OXTGAffineTransformConcat(p_context->config.world_transform, p_transform);
	
	return OXTGLContextUpdateTransform(p_context);
}

bool OXTGLContextSetTextureTransform(OXTGLContextRef p_context, const OXTGAffineTransform &p_transform)
{
	OXTLog("OXTGLContextSetTextureTransform({%f, %f, %f, %f, %f, %f})", p_transform.a, p_transform.b, p_transform.c, p_transform.d, p_transform.tx, p_transform.ty);
	if (p_context == nil)
		return false;

	if (p_context->config.program != kOXTGLProgramTypeTexture)
		return false;

	p_context->config.texture_transform = p_transform;

	return OXTGLUniformAffineTransform(p_context->t_texture_transform, p_context->config.texture_transform);
}

bool OXTGLContextConcatTextureTransform(OXTGLContextRef p_context, const OXTGAffineTransform &p_transform)
{
	OXTLog("OXTGLContextConcatTextureTransform({%f, %f, %f, %f, %f, %f})", p_transform.a, p_transform.b, p_transform.c, p_transform.d, p_transform.tx, p_transform.ty);
	if (p_context == nil)
		return false;

	if (p_context->config.program != kOXTGLProgramTypeTexture)
		return false;

	p_context->config.texture_transform = OXTGAffineTransformConcat(p_context->config.texture_transform, p_transform);

	return OXTGLUniformAffineTransform(p_context->t_texture_transform, p_context->config.texture_transform);
}
