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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#ifndef	COMMANDS_H
#define	COMMANDS_H

#include "statemnt.h"
#include "objdefs.h"
#include "express.h"
#include "regex.h"
#include "util.h"
#include "uidc.h"
#include "variable.h"
#include "chunk.h"
#include "exec-interface-functions.h"

// general commands in cmds.cc

// MW-2013-11-14: [[ AssertCmd ]] 'assert' command definition.
class OXTAssertCmd: public OXTStatement
{
	Assert_type m_type;
	OXTExpression *m_expr;
	
public:
	OXTAssertCmd(void)
	{
		m_type = ASSERT_TYPE_NONE;
		m_expr = nil;
	}
	
	virtual ~OXTAssertCmd(void);
	virtual Parse_stat parse(OXTScriptPoint& sp);
	virtual void exec_ctxt(OXTExecContext& ctxt);
};

class OXTChoose : public OXTStatement
{
	Tool littool;
	OXTExpression *etool;
public:
	OXTChoose()
	{
		littool = T_UNDEFINED;
		etool = NULL;
	}
	virtual ~OXTChoose();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext& ctxt);
};

class OXTConvert : public OXTStatement
{
	OXTChunk *container;
	OXTExpression *source;
	Convert_form fform;
	Convert_form fsform;
	Convert_form pform;
	Convert_form sform;
public:
	OXTConvert()
	{
		container = NULL;
		source = NULL;
		fform = CF_UNDEFINED;
		fsform = CF_UNDEFINED;
		pform = CF_UNDEFINED;
		sform = CF_UNDEFINED;
	}
	virtual ~OXTConvert();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
	Parse_stat parsedtformat(OXTScriptPoint &sp, Convert_form &firstform,
	                         Convert_form &secondform);
};

class OXTDo : public OXTStatement
{
	OXTExpression *source;
	OXTExpression *alternatelang;
	OXTChunk *widget;
protected:
	bool browser : 1;
	bool debug : 1;
	bool caller : 1;
public:
	OXTDo()
	{
		source = NULL;
		alternatelang = NULL;
		browser = false;
		debug = False;
		caller = false;
		widget = nil;
	}
	virtual ~OXTDo();
	virtual Parse_stat parse(OXTScriptPoint &);
	void deletestatements(OXTStatement *statements);
	virtual void exec_ctxt(OXTExecContext& ctxt);
};

class OXTDebugDo : public OXTDo
{
public:
	OXTDebugDo()
	{
		debug = True;
	}
};

class OXTRegularDo : public OXTDo
{
public:
	OXTRegularDo()
	{
		debug = False;
	}
};

class OXTDoMenu : public OXTStatement
{
	OXTExpression *source;
public:
	OXTDoMenu()
	{
		source = NULL;
	}
	const char *lookup(OXTStringRef s);
	virtual ~OXTDoMenu();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext& ctxt);
};

class OXTEdit : public OXTStatement
{
	OXTChunk *target;
    // MERG 2013-9-13: [[ EditScriptChunk ]] Added at expression that's passed through as a second parameter to editScript
    OXTExpression *m_at;
public:
	OXTEdit()
	{
		target = NULL;
        m_at = NULL;
    }
	virtual ~OXTEdit();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTFind : public OXTStatement
{
	Find_mode mode;
	OXTExpression *tofind;
	OXTChunk *field;
public:
	OXTFind()
	{
		mode = FM_NORMAL;
		tofind = NULL;
		field = NULL;
	}
	virtual ~OXTFind();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTMarking : public OXTStatement
{
	OXTExpression *where;
	OXTExpression *tofind;
	OXTChunk *field;
	OXTChunk *card;
	Find_mode mode;
protected:
	Boolean mark;
public:
	OXTMarking()
	{
		where = tofind = NULL;
		mode = FM_NORMAL;
		field = card = NULL;
	}
	virtual ~OXTMarking();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTMarkCommand : public OXTMarking
{
public:
	OXTMarkCommand()
	{
		mark = True;
	}
};

class OXTUnmark : public OXTMarking
{
public:
	OXTUnmark()
	{
		mark = False;
	}
};

class OXTPost : public OXTStatement
{
	OXTExpression *source;
	OXTExpression *dest;
public:
	OXTPost()
	{
		source = dest = NULL;
	}
	virtual ~OXTPost();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTPut : public OXTStatement
{
	OXTExpression *source;
	OXTChunk *dest;
	Preposition_type prep : 8;
	// MW-2012-02-23: [[ UnicodePut ]] Indicates if the 'unicode' adjective
	//   was present.
	bool is_unicode : 1;

	//cookie
	OXTExpression *name;
	OXTExpression *path;
	OXTExpression *domain;
	OXTExpression *expires;
	bool is_secure;
	bool is_httponly;
public:
	OXTPut()
	{
		source = NULL;
		// MW-2011-06-22: [[ SERVER ]] Make a distinction between 'put' and 'put .. into msg'
		prep = PT_UNDEFINED;
		dest = NULL;
		// cookie
		name = NULL;
		path = NULL;
		domain = NULL;
		expires = NULL;
		is_secure = false;
		is_httponly = false;
		
		// MW-2012-02-23: [[ UnicodePut ]] Assume non-unicode to begin with.
		is_unicode = false;
	}
	virtual ~OXTPut();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTQuit : public OXTStatement
{
	OXTExpression *retcode;
public:
	OXTQuit()
	{
		retcode = NULL;
	}
	virtual ~OXTQuit();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext&);
};

class OXTReset : public OXTStatement
{
	Reset_type which;
public:
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

// relayer <control> ( before | after ) layer <expr>
// relayer <control> ( before | after ) <control>
// relayer <control> ( before | after ) owner
// relayer <control> to ( front | back ) of layer <expr>
// relayer <control> to ( front | back ) of <control>
// relayer <control> to ( front | back ) of owner
enum OXTRelayerForm
{
	kOXTRelayerFormNone,
	kOXTRelayerFormRelativeToLayer,
	kOXTRelayerFormRelativeToControl,
	kOXTRelayerFormRelativeToOwner,
};

class OXTRelayer : public OXTStatement
{
	OXTRelayerForm form : 3;
	Relayer_relation relation : 4;
	OXTChunk *control;
	union
	{
		OXTExpression *layer;
		OXTChunk *target;
	};

public:
	OXTRelayer(void);
	virtual ~OXTRelayer(void);

	virtual Parse_stat parse(OXTScriptPoint& sp);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTScriptError : public OXTStatement
{
public:
	virtual Parse_stat parse(OXTScriptPoint &);
};

class OXTSet : public OXTStatement
{
	OXTProperty *target;
	OXTExpression *value;
public:
	OXTSet()
	{
		target = NULL;
		value = NULL;
	}
	virtual ~OXTSet();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTSort : public OXTStatement
{
	OXTChunk *of;
	Chunk_term chunktype;
	Sort_type direction;
	Sort_type format;
	OXTExpression *by;
public:
	OXTSort()
	{
		of = NULL;
		chunktype = CT_FIELD;
		direction = ST_ASCENDING;
		format = ST_TEXT;
		by = NULL;
	}
	virtual ~OXTSort();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &);
};

class OXTWait : public OXTStatement
{
	Repeat_form condition;
	OXTExpression *duration;
	Functions units;
	Boolean messages;
public:
	OXTWait()
	{
		duration = NULL;
		messages = False;
	}
	virtual ~OXTWait();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

// creation related commands in cmdsc.cc

class OXTClone : public OXTStatement
{
	OXTChunk *source;
	OXTExpression *newname;
	Boolean visible;
public:
	OXTClone()
	{
		source = NULL;
		newname = NULL;
		visible = True;
	}
	virtual ~OXTClone();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTClipboardCmd: public OXTStatement
{
	OXTChunk *targets;
	OXTChunk *dest;

public:
	OXTClipboardCmd(void)
	{
		targets = NULL;
		dest = NULL;
	}

	virtual ~OXTClipboardCmd(void);

	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);

protected:
	virtual bool iscut(void) const = 0;

private:
};

class OXTCopyCmd: public OXTClipboardCmd
{
protected:
	virtual bool iscut(void) const;
};

class OXTCutCmd: public OXTClipboardCmd
{
protected:
	virtual bool iscut(void) const;
};

// MW-2004-11-26: Initialise otype (VG)
class OXTCreate : public OXTStatement
{
	Chunk_term otype;
	OXTExpression *newname;
	OXTExpression *file;
    OXTExpression *kind;
    OXTChunk *container;
    bool directory: 1;
    bool visible: 1;
    bool alias: 1;
    // MW-2014-09-30: [[ ScriptOnlyStack ]] For 'create script only stack ...' form.
    bool script_only_stack : 1;
public:
	OXTCreate()
	{
		otype = CT_UNDEFINED;
		newname = NULL;
		file = NULL;
        kind = NULL;
		container = NULL;
		directory = False;
		alias = False;
		visible = True;
        // MW-2014-09-30: [[ ScriptOnlyStack ]] Initial value.
        script_only_stack = False;
	}
	virtual ~OXTCreate();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
	OXTControl *getobject(OXTObject *&parent);
};

class OXTCustomProp : public OXTStatement
{
	OXTExpression *prop;
	OXTChunk *target;
protected:
	Boolean define;
public:
	OXTCustomProp()
	{
		prop = NULL;
		target = NULL;
	}
	virtual ~OXTCustomProp();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &);
};

class OXTDefine : public OXTCustomProp
{
public:
	OXTDefine()
	{
		define = True;
	}
};

class OXTUndefine : public OXTCustomProp
{
public:
	OXTUndefine()
	{
		define = False;
	}
};

class OXTDelete : public OXTStatement
{
	OXTExpression *file;
	OXTChunk *targets;
	Boolean directory;
	Boolean url;
	OXTVarref *var;
	bool session;
public:
	OXTDelete()
	{
		file = NULL;
		targets = NULL;
		directory = url = False;
		var = NULL;
		session = false;
	}
	virtual ~OXTDelete();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTChangeProp : public OXTStatement
{
protected:
	OXTChunk *targets;
	Properties prop;
	Boolean value;
public:
	OXTChangeProp()
	{
		targets = NULL;
	}
	virtual ~OXTChangeProp();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTDisable : public OXTChangeProp
{
public:
	OXTDisable()
	{
		prop = P_DISABLED;
		value = True;
	}
};

class OXTEnable : public OXTChangeProp
{
public:
	OXTEnable()
	{
		prop = P_DISABLED;
		value = False;
	}
};

class OXTHilite : public OXTChangeProp
{
public:
	OXTHilite()
	{
		prop = P_HILITE;
		value = True;
	}
};

class OXTUnhilite : public OXTChangeProp
{
public:
	OXTUnhilite()
	{
		prop = P_HILITE;
		value = False;
	}
};

class OXTCrop : public OXTStatement
{
	OXTExpression *newrect;
	OXTChunk *image;
public:
	OXTCrop()
	{
		image = NULL;
		newrect = NULL;
	}
	virtual ~OXTCrop();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTFlip : public OXTStatement
{
	Flip_dir direction;
	OXTChunk *image;
public:
	OXTFlip()
	{
		direction = FL_UNDEFINED;
		image = NULL;
	}
	virtual ~OXTFlip();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTGrab : public OXTStatement
{
	OXTChunk *control;
public:
	OXTGrab()
	{
		control = NULL;
	}
	virtual ~OXTGrab();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTLaunch : public OXTStatement
{
	OXTExpression *doc;
	OXTExpression *app;
	OXTChunk *widget;
	bool as_url;

public:
	OXTLaunch()
	{
		doc = app = NULL;
		as_url = false;
		widget = nil;
	}
	virtual ~OXTLaunch();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTLoad : public OXTStatement
{
	OXTExpression *url;
	OXTExpression *message;
    bool is_extension : 1;
	bool has_resource_path : 1;
    bool from_data : 1;
public:
	OXTLoad()
	{
		url = message = NULL;
        is_extension = false;
		has_resource_path = false;
        from_data = false;
	}
	virtual ~OXTLoad();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTUnload : public OXTStatement
{
	OXTExpression *url;
    bool is_extension : 1;
public:
	OXTUnload()
	{
		url = NULL;
        is_extension = false;
	}
	virtual ~OXTUnload();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTMakeGroup : public OXTStatement
{
	OXTChunk *targets;
public:
	OXTMakeGroup()
	{
		targets = NULL;
	}
	virtual ~OXTMakeGroup();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTPasteCmd : public OXTStatement
{
public:
	OXTPasteCmd()
	{
	}
	virtual ~OXTPasteCmd();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTPlace : public OXTStatement
{
	OXTChunk *group;
	OXTChunk *card;
public:
	OXTPlace()
	{
		group = NULL;
		card = NULL;
	}
	virtual ~OXTPlace();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTRecord : public OXTStatement
{
	OXTExpression *file;
    Boolean pause;
public:
	OXTRecord()
	{
		file = NULL;
        pause = False;
	}
	virtual ~OXTRecord();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTRedo : public OXTStatement
{
public:
    virtual void exec_ctxt(OXTExecContext &);
};

class OXTRemove : public OXTStatement
{
	OXTChunk *target;
	OXTChunk *card;
	Boolean script;
	Boolean all;
	Insert_point where;
public:
	OXTRemove()
	{
		target = NULL;
		card = NULL;
		script = all = False;
	}
	virtual ~OXTRemove();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTRename : public OXTStatement
{
	OXTExpression *source;
	OXTExpression *dest;
public:
	OXTRename()
	{
		source = dest = NULL;
	}
	virtual ~OXTRename();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTReplace : public OXTStatement
{
	enum Mode
	{
		kIgnoreStyles,
		kReplaceStyles,
		kPreserveStyles,
	};
	
	OXTExpression *pattern;
	OXTExpression *replacement;
	OXTChunk *container;
	Mode mode;
	
public:
	OXTReplace()
	{
		pattern = replacement = NULL;
		container = NULL;
		mode = kIgnoreStyles;
	}
	virtual ~OXTReplace();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTRevert : public OXTStatement
{
    OXTChunk *stack;
public:
    OXTRevert() : stack(NULL) {}
    virtual ~OXTRevert();
    virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTRotate : public OXTStatement
{
	OXTExpression *angle;
	OXTChunk *image;
public:
	OXTRotate()
	{
		image = NULL;
		angle = NULL;
	}
	virtual ~OXTRotate();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTSelect : public OXTStatement
{
	Preposition_type where;
	Boolean text;
	OXTChunk *targets;
public:
	OXTSelect()
	{
		where = PT_AT;
		text = False;
		targets = NULL;
	}
	virtual ~OXTSelect();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTUngroup : public OXTStatement
{
	OXTChunk *group;
public:
	OXTUngroup()
	{
		group = NULL;
	}
	virtual ~OXTUngroup();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTUndoCmd : public OXTStatement
{
public:
	virtual void exec_ctxt(OXTExecContext &);
};

// event related comands in cmdse.cc

class OXTAccept : public OXTStatement
{
	OXTExpression *port;
	OXTExpression *message;
	Boolean datagram;
	Boolean secure;
	Boolean secureverify;
	OXTExpression *certificate;
public:
	OXTAccept()
	{
		port = message = NULL;
		datagram = False;
		secure = False;
		certificate = NULL;
		secureverify = False;
	}
	virtual ~OXTAccept();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTBeep : public OXTStatement
{
	OXTExpression *times;
public:
	OXTBeep()
	{
		times = NULL;
	}
	virtual ~OXTBeep();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext& ctxt);
};

class OXTBreakPoint : public OXTStatement
{
public:
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTCancel : public OXTStatement
{
	OXTExpression *m_id;
public:
	OXTCancel()
	{
		m_id = NULL;
	}
	virtual ~OXTCancel();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTClickCmd : public OXTStatement
{
	OXTExpression *button;
	OXTExpression *location;
	uint2 mstate;
	uint2 which;
public:
	OXTClickCmd()
	{
		button = location = NULL;
		which = 1;
		mstate = 0;
	}
	virtual ~OXTClickCmd();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTDrag : public OXTStatement
{
	OXTExpression *button;
	OXTExpression *startloc;
	OXTExpression *endloc;
	OXTExpression *duration;
	uint2 mstate;
	uint2 which;
public:
	OXTDrag()
	{
		button = startloc = endloc = duration = NULL;
		which = 1;
		mstate = 0;
	}
	virtual ~OXTDrag();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

// MW-2008-11-05: [[ Dispatch Command ]] The statement class for the 'dispatch' command.
//   'dispatch' [ command | function ] <message> [ 'to' <target> ] [ 'with' <arguments> ]
class OXTDispatchCmd: public OXTStatement
{
	OXTExpression *message;
	OXTChunk *target;
	OXTParameter *params;
    struct
    {
        /* The container count is the number of containers needed to execute
         * the command. It is calculated after parsing the node. */
        unsigned container_count : 16;
        bool is_function : 1;
    };

public:
	OXTDispatchCmd(void)
	{
		message = NULL;
		target = NULL;
		params = NULL;
		is_function = false;
        container_count = 0;
	}
	~OXTDispatchCmd(void);
	
	virtual Parse_stat parse(OXTScriptPoint& sp);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTLogCmd: public OXTStatement
{
    OXTParameter *params;
    struct
    {
        unsigned container_count : 16;
    };
    
public:
    OXTLogCmd(void)
    {
        params = nullptr;
        container_count = 0;
    }
    ~OXTLogCmd(void);
    
    virtual Parse_stat parse(OXTScriptPoint& sp);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTFocus : public OXTStatement
{
	OXTChunk *object;
public:
	OXTFocus()
	{
		object = NULL;
	}
	virtual ~OXTFocus();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTInsert : public OXTStatement
{
	OXTChunk *target;
	Insert_point where;
public:
	OXTInsert()
	{
		target = NULL;
	}
	virtual ~OXTInsert();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTMessage : public OXTStatement
{
	OXTAutoPointer<OXTExpression> message;
	OXTAutoPointer<OXTExpression> eventtype;
	OXTAutoPointer<OXTChunk> target;
	OXTAutoPointer<OXTExpression> in;
	Functions units;
	Boolean program;
	Boolean reply;
	Boolean send;
    Boolean script;
public:
    OXTMessage(Boolean p_send) :
        message(nullptr),
        eventtype(nullptr),
        target(nullptr),
        in(nullptr),
        units(F_TICKS),
        program(False),
        reply(True),
        script(False)
	{
        send = p_send;
    }
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTCall : public OXTMessage
{
public:
    OXTCall() : OXTMessage(False)
	{
    }
};

class OXTSend : public OXTMessage
{
public:
    OXTSend(): OXTMessage(True)
	{
	}
};

class OXTMove : public OXTStatement
{
	OXTChunk *object;
	OXTExpression *startloc;
	OXTExpression *endloc;
	OXTExpression *durationexp;
	Functions units;
	Boolean relative;
	Boolean messages;
	Boolean waiting;
	// OXT-Beyond: "move file|folder <path> to trash": the path, which is
	// set only for that form (from HyperXTalk #538)
	OXTExpression *trash_path;
public:
	OXTMove()
	{
		object = NULL;
		startloc = endloc = durationexp = NULL;
		units = F_UNDEFINED;
		relative = False;
		messages = waiting = True;
		trash_path = NULL;
	}
	virtual ~OXTMove();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTMM : public OXTStatement
{
	OXTExpression *clip;
	// OXT-Beyond: the clip read again with the "card" or "background"
	//   before it, where a field or a button follows that word
	//   (OXTMM::parse), which a HyperCard stack plays in its place
	OXTExpression *hcclip;
	OXTExpression *tempo;
	OXTExpression *loc;
	OXTExpression *options;
	OXTChunk *stack;
	Boolean audio;
	Boolean video;
	Boolean player;
	Boolean pause;
	Boolean resume;
	Boolean stepforward;
	Boolean stepback;
	Boolean looping;
	Boolean stop;
	Boolean image;
	Boolean image_file;
	Chunk_term ptype;
	Chunk_term etype;
protected:
	Boolean prepare;
public:
	OXTMM()
	{
		clip = hcclip = tempo = loc = options = NULL;
		stack = NULL;
		stop = looping = audio = video = player = pause = resume
		                                 = stepforward = stepback = image = image_file = False;
		ptype = CT_CARD;
		etype = CT_EXPRESSION;
	}
	virtual ~OXTMM();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTPlay : public OXTMM
{
public:
	OXTPlay()
	{
		prepare = False;
	}
};

class OXTPrepare : public OXTMM
{
public:
	OXTPrepare()
	{
		prepare = True;
	}
};

class OXTReply : public OXTStatement
{
	OXTExpression *message;
	OXTExpression *keyword;
	Boolean error;
public:
	OXTReply()
	{
		message = keyword = NULL;
		error = False;
	}
	virtual ~OXTReply();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTRequest : public OXTStatement
{
	OXTExpression *message;
	OXTExpression *program;
	Apple_event ae;
public:
	OXTRequest()
	{
		message = program = NULL;
		ae = AE_UNDEFINED;
	}
	virtual ~OXTRequest();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTStart : public OXTStatement
{
	OXTChunk *target;
	OXTExpression *stack;
    // TD-2013-06-12: [[ DynamicFonts ]] Property to store font path
    OXTExpression *font;
    bool is_globally : 1;
protected:
	Start_constants mode;
public:
	OXTStart()
	{
		target = NULL;
		stack = NULL;
		mode = SC_UNDEFINED;
        // TD-2013-06-20: [[ DynamicFonts ]] Property to store font path
        font = NULL;
        is_globally = 0;
	}
	virtual ~OXTStart();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTLibrary : public OXTStart
{
public:
	OXTLibrary()
	{
		mode = SC_USING;
	}
};

class OXTStop : public OXTStatement
{
	OXTChunk *target;
	OXTExpression *stack;
    // TD-2013-06-20: [[ DynamicFonts ]] Property to store font path
    OXTExpression *font;
	Start_constants mode;
public:
	OXTStop()
	{
		target = NULL;
		stack = NULL;
        // TD-2013-06-20: [[ DynamicFonts ]] Property to store font path
        font = NULL;
	}
	virtual ~OXTStop();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTType : public OXTStatement
{
	OXTExpression *message;
	OXTExpression *duration;
	uint2 mstate;
public:
	OXTType()
	{
		message = duration = NULL;
		mstate = 0;
	}
	virtual ~OXTType();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

// file related comands in cmdsf.cc

class OXTClose : public OXTStatement
{
	Open_argument arg;
	OXTExpression *fname;
	OXTChunk *stack;
public:
	OXTClose()
	{
		fname = NULL;
		stack = NULL;
		arg = OA_OBJECT;
	}
	virtual ~OXTClose();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

// MW-2004-11-26: Initialise format and sformat (VG)
class OXTExport : public OXTStatement
{
	Export_format format;
	Export_format sformat;
	OXTExpression *exsrect;
	OXTExpression *exsstack;
	OXTExpression *exsdisplay;
	OXTExpression *fname;
	OXTExpression *mname;
	OXTImagePaletteType palette_type;
	OXTExpression *palette_color_list;
	OXTExpression *palette_color_count;
	OXTChunk *image;
	OXTChunk *dest;
	OXTExpression *size;
	bool with_effects : 1;
    // MERG-2014-07-11: metadata array
    OXTExpression *metadata;
public:
	OXTExport()
	{
		format = EX_UNDEFINED;
		sformat = EX_UNDEFINED;
		fname = NULL;
		mname = NULL;
		image = NULL;
		dest = NULL;
		exsstack = NULL;
		exsrect = NULL;
		exsdisplay = NULL;
		palette_type = kOXTImagePaletteTypeEmpty;
		palette_color_list = NULL;
		palette_color_count = NULL;
		with_effects = false;
		size = NULL;
        // MERG-2014-07-11: metadata array
        metadata = NULL;
	}
	virtual ~OXTExport();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
private:
	// OXT-Beyond: `export audioClip ...` and `export videoClip ...`
	void exec_clip(OXTExecContext &ctxt, OXTObject *p_object, OXTStringRef p_filename);
};

class OXTEncryptionOp : public OXTStatement
{
	OXTExpression *ciphername;
	OXTExpression *source;
	OXTExpression *keystr;
	OXTExpression *keylen;
	OXTExpression *salt;
	OXTExpression *iv;
	Boolean ispassword;

	bool is_rsa;
	RSA_KEYTYPE rsa_keytype;
	OXTExpression *rsa_key;
	OXTExpression *rsa_passphrase;
protected:
	Boolean isdecrypt;
public:
	OXTEncryptionOp()
	{
		source = ciphername = keystr = keylen = NULL;
		salt = NULL;
		iv = NULL;
		rsa_key = rsa_passphrase = NULL;
	}
	virtual ~OXTEncryptionOp();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTCipherEncrypt : public OXTEncryptionOp
{
public:
	OXTCipherEncrypt()
	{
		isdecrypt = False;
	}
};

class OXTCipherDecrypt : public OXTEncryptionOp
{
public:
	OXTCipherDecrypt()
	{
		isdecrypt = True;
	}
};

class OXTFilter : public OXTStatement
{
	// JS-2013-07-01: [[ EnhancedFilter ]] Type of the filter (items or lines).
	Chunk_term chunktype;
	OXTChunk *container;
	// JS-2013-07-01: [[ EnhancedFilter ]] Optional output container (into ... clause).
	OXTChunk *target;
	// JS-2013-07-01: [[ EnhancedFilter ]] Source expression if source not a container.
	OXTExpression *source;
	OXTExpression *pattern;
	// JS-2013-07-01: [[ EnhancedFilter ]] Whether to use regex or wildcard pattern matcher.
	Match_mode matchmode;
	// JS-2013-07-01: [[ EnhancedFilter ]] Whether it is 'matching' (False) or 'not matching' (True)
	Boolean discardmatches;
public:
	OXTFilter()
	{
		chunktype = CT_UNDEFINED;
		container = NULL;
		target = NULL;
		source = NULL;
		pattern = NULL;
		matchmode = MA_UNDEFINED;
		discardmatches = False;
	}
	virtual ~OXTFilter();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &);
};

class OXTImport : public OXTStatement
{
	Export_format format;
	OXTExpression *fname;
	OXTExpression *mname;
	OXTExpression *dname;
	OXTChunk *container;
	OXTExpression *size;
	bool with_effects : 1;
public:
	OXTImport()
	{
		fname = mname = dname = NULL;
		container = NULL;
		size = NULL;
		with_effects = false;
	}
	virtual ~OXTImport();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTKill : public OXTStatement
{
	OXTExpression *sig;
	OXTExpression *pname;
public:
	OXTKill()
	{
		sig = NULL;
		pname = NULL;
	}
	virtual ~OXTKill();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTOpen : public OXTStatement
{
	OXTExpression *fname;
	OXTExpression *message;
    OXTExpression *encoding;
	union
	{
		OXTExpression *certificate; // if open secure socket
		OXTExpression *options; // if open printing to
	};
	OXTGo *go;
	OXTStringRef destination;
	Open_argument arg : 4;
	Open_mode mode : 4;
	bool dialog : 1;
	bool datagram : 1;
	bool sheet : 1;
	bool secure : 1;
	bool secureverify : 1;
    bool textmode : 1;

	// MW-2010-05-09: Indicates that the process should be opened with elevated
	//   (admin) permissions
	bool elevated : 1;
	
	// MM-2014-06-13: [[ Bug 12567 ]] Added new "open socket <socket> with verification for <host>" variant.
	OXTExpression *verifyhostname;
    OXTAutoPointer<OXTExpression> fromaddress;
public:
	OXTOpen()
	{
		fname = message = NULL;
		mode = OM_UPDATE;
        encoding = NULL;
		datagram = dialog = sheet = False;
		go = NULL;
		certificate = NULL;
		secure = False;
		secureverify = True;
		destination = nil;
		elevated = False;
        textmode = True;		
		verifyhostname = NULL;
	}
	virtual ~OXTOpen();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTRead : public OXTStatement
{
	Open_argument arg;
	OXTExpression *fname;
	Repeat_form cond;
	OXTExpression *stop;
	File_unit unit;
	OXTExpression *maxwait;
	Functions timeunits;
	OXTExpression *at;
public:
    OXTRead() :
      arg(OA_UNDEFINED),
      fname(NULL),
      cond(RF_UNDEFINED),
      stop(NULL),
      unit(FU_CHARACTER),
      maxwait(NULL),
      timeunits(F_UNDEFINED),
      at(NULL)
	{
        ;
	}
	virtual ~OXTRead();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTSeek : public OXTStatement
{
	Preposition_type mode;
	OXTExpression *where;
	OXTExpression *fname;
public:
	OXTSeek()
	{
		fname = NULL;
		where = NULL;
	}
	virtual ~OXTSeek();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

class OXTWrite : public OXTStatement
{
	OXTExpression *source;
	Open_argument arg;
	OXTExpression *fname;
	File_unit unit;
	OXTExpression *at;
public:
	OXTWrite()
	{
		source = NULL;
		fname = NULL;
		unit = FU_CHARACTER;
		at = NULL;
	}
	virtual ~OXTWrite();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext &);
};

// math comands in cmdsm.cc

class OXTAdd : public OXTStatement
{
	OXTExpression *source;
	OXTChunk *dest;
	OXTVarref *destvar;
	// OXT-Beyond: the compile step's choice (parse; variable.h,
	// OXTfastpaths): destvar is a whole local of the handler.
	bool m_fast_dest;
	// (and that dest is a place that stays the same: OXTChunk::isplainplace)
	bool m_plain_dest;
public:
	OXTAdd()
	{
		source = NULL;
		dest = NULL;
		destvar = NULL;
		m_fast_dest = false;
		m_plain_dest = false;
	}
	virtual ~OXTAdd();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTDivide : public OXTStatement
{
	OXTExpression *source;
	OXTChunk *dest;
	OXTVarref *destvar;
	// OXT-Beyond: the compile step's choice (parse; variable.h,
	// OXTfastpaths): destvar is a whole local of the handler.
	bool m_fast_dest;
	// (and that dest is a place that stays the same: OXTChunk::isplainplace)
	bool m_plain_dest;
public:
	OXTDivide()
	{
		source = NULL;
		dest = NULL;
		destvar = NULL;
		m_fast_dest = false;
		m_plain_dest = false;
	}
	virtual ~OXTDivide();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTMultiply : public OXTStatement
{
	OXTExpression *source;
	OXTChunk *dest;
	OXTVarref *destvar;
	// OXT-Beyond: the compile step's choice (parse; variable.h,
	// OXTfastpaths): destvar is a whole local of the handler.
	bool m_fast_dest;
	// (and that dest is a place that stays the same: OXTChunk::isplainplace)
	bool m_plain_dest;
public:
	OXTMultiply()
	{
		source = NULL;
		dest = NULL;
		destvar = NULL;
		m_fast_dest = false;
		m_plain_dest = false;
	}
	virtual ~OXTMultiply();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTSubtract : public OXTStatement
{
	OXTExpression *source;
	OXTChunk *dest;
	OXTVarref *destvar;
	// OXT-Beyond: the compile step's choice (parse; variable.h,
	// OXTfastpaths): destvar is a whole local of the handler.
	bool m_fast_dest;
	// (and that dest is a place that stays the same: OXTChunk::isplainplace)
	bool m_plain_dest;
public:
	OXTSubtract()
	{
		source = NULL;
		dest = NULL;
		destvar = NULL;
		m_fast_dest = false;
		m_plain_dest = false;
	}
	virtual ~OXTSubtract();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTArrayOp : public OXTStatement
{
	OXTVarref *destvar;
	OXTExpression *element;
	OXTExpression *key;
protected:
	enum
	{
		TYPE_USER,
		TYPE_ROW,
		TYPE_COLUMN,
		TYPE_LINE,
		TYPE_ITEM,
		TYPE_WORD,
		TYPE_TOKEN,
		TYPE_CHARACTER,
		TYPE_MASK = 0xf,
		TYPE_IS_COMBINE = 1U << 31
	};

	enum
	{
		FORM_NONE,
		FORM_SET
	};

	bool is_combine : 1;
	unsigned mode : 4;
	unsigned form : 4;
public:
	OXTArrayOp()
	{
		destvar = NULL;
		element = key = NULL;
		mode = TYPE_USER;
		form = FORM_NONE;
	}
	virtual ~OXTArrayOp();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTCombine : public OXTArrayOp
{
public:
	OXTCombine()
	{
		is_combine = true;
	}
};

class OXTSplit : public OXTArrayOp
{
public:
	OXTSplit()
	{
		is_combine = false;
	}
};

class OXTSetOp : public OXTStatement
{
public:
    enum Op
    {
        kOpNone,
        kOpUnion,
        kOpUnionRecursively,
        kOpIntersect,
        kOpIntersectRecursively,
        kOpDifference,
        kOpSymmetricDifference
    };
    
private:
	OXTAutoPointer<OXTVarref> destvar;
    OXTAutoPointer<OXTExpression> destexpr;
	OXTAutoPointer<OXTExpression> source;
    Op op = kOpNone;
    bool is_into = false;
    
public:
    OXTSetOp(Op p_op)
        : op(p_op)
    {
    }
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

// OXTStack manipulation comands in cmdss.cc

class OXTCompact : public OXTStatement
{
	OXTChunk *target;
public:
	OXTCompact()
	{
		target = NULL;
	}
	virtual ~OXTCompact();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTGo : public OXTStatement
{
	OXTCRef *background;
	OXTCRef *stack;
	OXTCRef *card;
	OXTExpression *window;
	Window_mode mode;
	Boolean marked;
	OXTInterfaceExecGoVisibility visibility_type;
	Boolean thisstack;
	
	OXTChunk *widget;
	Chunk_term direction;
public:
    OXTGo() :
        background(nil),
        stack(nil),
        card(nil),
		window(nil),
		mode(WM_LAST),
        marked(False),
        visibility_type(kOXTInterfaceExecGoVisibilityImplicit),
        thisstack(False),
		widget(nil),
        direction(CT_BACKWARD)
    {
        ;
    };
	virtual ~OXTGo();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
    OXTStack *findstack(OXTExecContext &ctxt, OXTStringRef p_value, Chunk_term etype, OXTCard *&cptr);
private:
	bool finddestination(OXTExecContext &ctxt, OXTCard *&r_card, bool &r_is_home, bool &r_is_recent, real8 &r_count, OXTStringRef &r_window);
};

class OXTHide : public OXTStatement
{
	Show_object which;
	OXTChunk *object;
	Boolean card;
	OXTVisualEffect *effect;
public:
	OXTHide()
	{
		which = SO_OBJECT;
		object = NULL;
		effect = NULL;
	}
	virtual ~OXTHide();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTLock : public OXTStatement
{
	Lock_constants which;
	// MW-2011-09-24: [[ Effects ]] Holds the rect expr for 'lock screen for visual effect in <rect>'.
	OXTExpression *rect;
public:
	OXTLock(void)
	{
		which = LC_UNDEFINED;
		rect = nil;
	}
	virtual ~OXTLock(void);
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTPop : public OXTStatement
{
	Preposition_type prep;
	OXTChunk *dest;
public:
	OXTPop()
	{
		dest = NULL;
	}
	virtual ~OXTPop();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTPush : public OXTStatement
{
	OXTChunk *card;
	Boolean recent;
public:
	OXTPush()
	{
		card = NULL;
		recent = False;
	}
	virtual ~OXTPush();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTSave : public OXTStatement
{
	OXTChunk *target;
	OXTExpression *filename;
	OXTExpression *format;
	bool newest_format;
public:
	OXTSave() : target(NULL), filename(NULL), format(NULL), newest_format(false) {}
	virtual ~OXTSave();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTShow : public OXTStatement
{
	Show_object which;
	Boolean card;
	OXTChunk *ton;
	OXTExpression *location;
	OXTVisualEffect *effect;
	// OXT-Beyond: "show <path> in finder|explorer": ton is the path (from
	// HyperXTalk #539)
	bool reveal;
public:
	OXTShow()
	{
		which = SO_OBJECT;
		ton = NULL;
		location = NULL;
		effect = NULL;
		reveal = false;
	}
	virtual ~OXTShow();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTSubwindow : public OXTStatement
{
	OXTChunk *target;
	Boolean thisstack;
	OXTExpression *parent;
	OXTExpression *at;
	OXTExpression *aligned;

	OXTExpression *widget;
	OXTExpression *properties;
protected:
	Window_mode mode;
public:
	OXTSubwindow()
	{
		target = NULL;
		at = NULL;
		parent = NULL;
		thisstack = False;
		aligned = NULL;
		
		widget = nil;
		properties = nil;
	}
	virtual ~OXTSubwindow();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

class OXTTopLevel : public OXTSubwindow
{
public:
	OXTTopLevel()
	{
		mode = WM_TOP_LEVEL;
	}
};

class OXTModal : public OXTSubwindow
{
public:
	OXTModal()
	{
		mode = WM_MODAL;
	}
};

class OXTModeless : public OXTSubwindow
{
public:
	OXTModeless()
	{
		mode = WM_MODELESS;
	}
};

class OXTOption : public OXTSubwindow
{
public:
	OXTOption()
	{
		mode = WM_OPTION;
	}
};

class OXTPalette : public OXTSubwindow
{
public:
	OXTPalette()
	{
		mode = WM_PALETTE;
	}
};

class OXTPopup : public OXTSubwindow
{
public:
	OXTPopup()
	{
		mode = WM_POPUP;
	}
};

class OXTPulldown : public OXTSubwindow
{
public:
	OXTPulldown()
	{
		mode = WM_PULLDOWN;
	}
};

class OXTSheet : public OXTSubwindow
{
public:
	OXTSheet()
	{
		mode = WM_SHEET;
	}
};

class OXTDrawer : public OXTSubwindow
{
public:
	OXTDrawer()
	{
		mode = WM_DRAWER;
	}
};

class OXTUnlock : public OXTStatement
{
	Lock_constants which;
	OXTVisualEffect *effect;
public:
	OXTUnlock()
	{
		effect = NULL;
	}
	virtual ~OXTUnlock();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
};

// OXTPrinting cmdsp.cc

class OXTPrint : public OXTStatement
{
	Print_mode mode;
	OXTChunk *target;
	OXTExpression *from;
	OXTExpression *to;
	OXTExpression *rect;
	OXTExpression *initial_state;
	bool bookmark_closed;
public:
	OXTPrint();
	virtual ~OXTPrint();
	virtual Parse_stat parse(OXTScriptPoint &);
    virtual void exec_ctxt(OXTExecContext &ctxt);
private:
    bool evaluate_src_rect(OXTExecContext& ctxt, OXTPoint& r_from, OXTPoint& r_to);
};

class OXTInclude: public OXTStatement
{
public:
	OXTInclude(bool p_is_require)
	{
		is_require = p_is_require;
		filename = NULL;
	}
	
	virtual ~OXTInclude(void);
	virtual Parse_stat parse(OXTScriptPoint& sp);
	virtual void exec_ctxt(OXTExecContext& ctxt);

private:
	bool is_require;
	OXTExpression *filename;
};

class OXTEcho: public OXTStatement
{
public:
	OXTEcho(void)
	{
		data = nil;
	}
	
	virtual ~OXTEcho(void);
	virtual Parse_stat parse(OXTScriptPoint& sp);
	virtual void exec_ctxt(OXTExecContext& ctxt);

private:
	OXTStringRef data;
};

// Feature:
//   resolve-image
//
// Contributor:
//   Monte Goulding (2013-04-17)
//
// Syntax:
//   resolve image [id] <id or name> relative to <object reference>
//
// Action:
//   This command resolves a short id or name of an image as would be used for
//   an icon and sets it to the long ID of the image according to the documented
//   rules for resolving icons.
//
//   it is set empty if the command fails to resolve the image which means it's
//   not on any stack in memory.

class OXTResolveImage : public OXTStatement
{
public:
    OXTResolveImage(void)
    {
        m_relative_object = nil;
        m_id_or_name  = nil;
    }
	
    virtual ~OXTResolveImage(void);
    
    virtual Parse_stat parse(OXTScriptPoint &p_sp);
    
    virtual void exec_ctxt(OXTExecContext &ctxt);
    
private:
    OXTChunk *m_relative_object;
    OXTExpression *m_id_or_name;
    bool m_is_id : 1;
};

// MM-2014-02-12: [[ SecureSocket ]] secure socket <socket> [with|without verification]
//  New secure socket command, used to ensure all future communications over the given socket are encrypted.
class OXTSecure : public OXTStatement
{
public:
	OXTSecure(void)
	{
		m_sock_name = NULL;
		m_verify_host_name = NULL;
		secureverify = True;
	}
	
	virtual ~OXTSecure();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext&);
	
private:
	OXTExpression *m_sock_name;
	bool secureverify : 1;
	
	// MM-2014-06-13: [[ Bug 12567 ]] Added new host name variant for use with verification.
	OXTExpression *m_verify_host_name;
};

#endif
