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

////////////////////////////////////////////////////////////////////////////////
//
//  Private Header File:
//    ide.h
//
//  Description:
//    This file contains syntax tree classes for the _internal ide commands.
//
//  Changes:
//    2009-06-24 MW Added revlet deployment option to deploy command.
//    2009-07-12 MW Added OXTIdeSign command definition.
//
////////////////////////////////////////////////////////////////////////////////

#ifndef __IDE__
#define __IDE__

class OXTIdeScriptAction : public OXTStatement
{
public:
	Parse_stat parse_target(OXTScriptPoint& p_script, OXTChunk*& r_target);
	Parse_stat parse_target_range(OXTScriptPoint& p_script, Chunk_term& r_type, OXTExpression*& r_start, OXTExpression*& r_end, OXTChunk*& r_target);

    bool eval_target(OXTExecContext &ctxt, OXTChunk *p_target, OXTField*& r_field);
    bool eval_target_range(OXTExecContext &ctxt, OXTExpression *p_start, OXTExpression *p_end, OXTChunk *p_target, int4& r_start, int4& r_end, OXTField*& r_target);
};

class OXTIdeScriptFlush : public OXTIdeScriptAction
{
public:
	OXTIdeScriptFlush(void);
	virtual ~OXTIdeScriptFlush(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	OXTChunk *f_target;
};

class OXTIdeScriptColourize : public OXTIdeScriptAction
{
public:
	OXTIdeScriptColourize(void);
	virtual ~OXTIdeScriptColourize(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	Chunk_term f_type;
	OXTExpression *f_start;
	OXTExpression *f_end;
	OXTChunk *f_target;
};

class OXTIdeScriptReplace : public OXTIdeScriptAction
{
public:
	OXTIdeScriptReplace(void);
	virtual ~OXTIdeScriptReplace(void);
	
	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);
	
private:
	Chunk_term f_type;
	OXTExpression *f_start;
	OXTExpression *f_end;
	OXTChunk *f_target;
	OXTExpression *f_text;
};

class OXTIdeScriptConfigure : public OXTIdeScriptAction
{
public:
	OXTIdeScriptConfigure(void);
	virtual ~OXTIdeScriptConfigure(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	enum
	{
		TYPE_NONE,
		TYPE_CLASSES,
		TYPE_KEYWORDS,
		TYPE_OPERATORS
	};

	uint4 f_type;
	OXTExpression *f_settings;
};

class OXTIdeScriptDescribe : public OXTIdeScriptAction
{
public:
	OXTIdeScriptDescribe(void);
	virtual ~OXTIdeScriptDescribe(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	enum
	{
		TYPE_NONE,
		TYPE_CLASSES,
		TYPE_KEYWORDS,
		TYPE_OPERATORS,
		TYPE_STYLES,
		TYPE_CLASS_STYLES,
		TYPE_KEYWORD_STYLES,
		TYPE_OPERATOR_STYLES
	};

	uint4 f_type;
};

class OXTIdeScriptStrip : public OXTIdeScriptAction
{
public:
	OXTIdeScriptStrip(void);
	virtual ~OXTIdeScriptStrip(void);
	
	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	Chunk_term f_type;
	OXTExpression *f_start;
	OXTExpression *f_end;
	OXTChunk *f_target;
};

// This command tokenizes the string contents of a container eliminating
// comments and concatenating continuations. The result is a return-separated
// list of separated phrases, each phrase consisting of a tab-separated
// list of tokens.
class OXTIdeScriptTokenize: public OXTStatement
{
public:
	OXTIdeScriptTokenize(void);
	virtual ~OXTIdeScriptTokenize(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	OXTChunk *m_script;
	bool m_with_location;
};

class OXTIdeScriptClassify: public OXTStatement
{
public:
	OXTIdeScriptClassify(void);
	virtual ~OXTIdeScriptClassify(void);
	
	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	OXTExpression *m_script;
	OXTChunk *m_target;
};

enum OXTIdeFilterControlsProperty
{
	kOXTIdeFilterPropertyNone,
	kOXTIdeFilterPropertyScriptLines,
	kOXTIdeFilterPropertyName,
	kOXTIdeFilterPropertyVisible,
	kOXTIdeFilterPropertyType,
};

enum OXTIdeFilterControlsOperator
{
	kOXTIdeFilterOperatorNone,
	kOXTIdeFilterOperatorLessThan,
	kOXTIdeFilterOperatorLessThanOrEqual,
	kOXTIdeFilterOperatorEqual,
	kOXTIdeFilterOperatorNotEqual,
	kOXTIdeFilterOperatorGreaterThanOrEqual,
	kOXTIdeFilterOperatorGreaterThan,
	kOXTIdeFilterOperatorBeginsWith,
	kOXTIdeFilterOperatorEndsWith,
	kOXTIdeFilterOperatorContains,
};

class OXTIdeFilterControls: public OXTStatement
{
public:
	OXTIdeFilterControls(void);
	virtual ~OXTIdeFilterControls(void);
	
	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	OXTIdeFilterControlsProperty m_property;
	OXTIdeFilterControlsOperator m_operator;
	OXTExpression *m_pattern;
	OXTChunk *m_stack;
};

class OXTIdeDeploy: public OXTStatement
{
public:
	OXTIdeDeploy(void);
	virtual ~OXTIdeDeploy(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
	virtual void exec_ctxt(OXTExecContext& p_ctxt);

private:
	enum
	{
        PLATFORM_NONE,
        
		PLATFORM_WINDOWS,
		PLATFORM_LINUX,
		PLATFORM_MACOSX,

		PLATFORM_IOS,
		PLATFORM_ANDROID,
		PLATFORM_WINMOBILE,
		PLATFORM_LINUXMOBILE,

		PLATFORM_IOS_EMBEDDED,
		PLATFORM_ANDROID_EMBEDDED,

		PLATFORM_EMSCRIPTEN,
		
		PLATFORM_SERVER,
	};

	uint32_t m_platform;
	OXTAutoPointer<OXTExpression> m_params;
};

class OXTIdeSign: public OXTStatement
{
public:
	OXTIdeSign(void);
	virtual ~OXTIdeSign(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
	virtual void exec_ctxt(OXTExecContext& p_ctxt);

private:
	enum
	{
        PLATFORM_NONE,
		PLATFORM_WINDOWS,
		PLATFORM_LINUX,
		PLATFORM_MACOSX
	};

	uint32_t m_platform;
	OXTAutoPointer<OXTExpression> m_params;
};

class OXTIdeDiet: public OXTStatement
{
public:
	OXTIdeDiet(void);
	virtual ~OXTIdeDiet(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
	virtual void exec_ctxt(OXTExecContext& p_ctxt);

private:
	enum
	{
        PLATFORM_NONE,
		PLATFORM_WINDOWS,
		PLATFORM_LINUX,
		PLATFORM_MACOSX
	};

	uint32_t m_platform;
	OXTAutoPointer<OXTExpression> m_params;
};

class OXTIdeDmgDump: public OXTStatement
{
public:
	OXTIdeDmgDump(void);
	virtual ~OXTIdeDmgDump(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
	virtual void exec_ctxt(OXTExecContext& p_ctxt);

private:
	OXTAutoPointer<OXTExpression> m_filename;
};

class OXTIdeDmgBuild: public OXTStatement
{
public:
	OXTIdeDmgBuild(void);
	virtual ~OXTIdeDmgBuild(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
	virtual void exec_ctxt(OXTExecContext& p_ctxt);

private:
	OXTAutoPointer<OXTExpression> m_items;
	OXTAutoPointer<OXTExpression> m_filename;
};

class OXTIdeExtract: public OXTStatement
{
public:
	OXTIdeExtract(void);
	virtual ~OXTIdeExtract(void);
	
	virtual Parse_stat parse(OXTScriptPoint& p_script);
	virtual void exec_ctxt(OXTExecContext& p_ctxt);
	
private:
	OXTAutoPointer<OXTExpression> m_filename;
	OXTAutoPointer<OXTExpression> m_segment_name;
	OXTAutoPointer<OXTExpression> m_section_name;
};

//////////

class OXTIdeSyntaxTokenize: public OXTStatement
{
public:
	OXTIdeSyntaxTokenize(void);
	virtual ~OXTIdeSyntaxTokenize(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	OXTChunk *m_script;
};

class OXTIdeSyntaxRecognize: public OXTStatement
{
public:
	OXTIdeSyntaxRecognize(void);
	virtual ~OXTIdeSyntaxRecognize(void);

	virtual Parse_stat parse(OXTScriptPoint& p_script);
    virtual void exec_ctxt(OXTExecContext &ctxt);

private:
	OXTExpression *m_script;
	OXTExpression *m_language;
};


#endif
