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

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"

#include "scriptpt.h"

#include "param.h"
#include "handler.h"
#include "sellst.h"
#include "undolst.h"
#include "chunk.h"
#include "object.h"
#include "oxtcontrol.h"
#include "oxterror.h"
#include "dispatch.h"
#include "stack.h"
#include "stacklst.h"
#include "aclip.h"
#include "vclip.h"
#include "card.h"
#include "group.h"
#include "button.h"
#include "graphic.h"
#include "eps.h"
#include "scrolbar.h"
#include "player.h"
#include "image.h"
#include "field.h"
#include "util.h"
#include "globals.h"
#include "license.h"
#include "cmds.h"
#include "securemode.h"
#include "osspec.h"
#include "redraw.h"
#include "exec.h"
#include "objptr.h"
#include "stacksecurity.h"

#include "graphics_util.h"

///////////////////////////////////////////////////////////////////////////////

// The objects that a command is about, a list of chunks: "delete button 1 and field 2"

static void deletetargets(OXTChunk **targets)
{
	OXTChunk *t1ptr = *targets;
	*targets = NULL;
	while (t1ptr != NULL)
	{
		OXTChunk *t2ptr = t1ptr;
		t1ptr = t1ptr->next;
		delete t2ptr;
	}
}

static Parse_stat gettargets(OXTScriptPoint &sp, OXTChunk **targets,
                             Boolean forset)
{
	Boolean needchunk = False;
	OXTChunk *pptr = NULL;
	while (True)
	{
		if (sp.skip_token(SP_COMMAND, TT_ELSE, S_UNDEFINED) == PS_NORMAL)
		{
			sp.backup();
			return PS_NORMAL;
		}
		Symbol_type type;
		switch (sp.next(type))
		{
		case PS_NORMAL:
			sp.backup();
			break;
		case PS_ERROR:
			return PS_ERROR;
		case PS_EOL:
		case PS_EOF:
			if (needchunk)
			{
				sp.adderror(PE_STATEMENT_BADCHUNK);
				return PS_ERROR;
			}
			return PS_NORMAL;
		default:
			sp.backup();
			return PS_NORMAL;
		}
		OXTChunk *newptr = new (nothrow) OXTChunk(forset);
		if (newptr->parse(sp, False) != PS_NORMAL)
		{
			delete newptr;
			sp.adderror(PE_STATEMENT_BADCHUNK);
			return PS_ERROR;
		}
		if (pptr == NULL)
			*targets = pptr = newptr;
		else
		{
			pptr->next = newptr;
			pptr = pptr->next;
		}
		if (sp.skip_token(SP_COMMAND, TT_ELSE, S_UNDEFINED) == PS_NORMAL
		        || sp.skip_token(SP_FACTOR, TT_TO, PT_TO) == PS_NORMAL)
		{
			sp.backup();
			return PS_NORMAL;
		}
		switch (sp.skip_token(SP_FACTOR, TT_BINOP, O_AND))
		{
		case PS_NORMAL:
			break;
		case PS_EOL:
		case PS_EOF:
			return PS_NORMAL;
		default:
			sp.adderror(PE_STATEMENT_NOTAND);
			return PS_ERROR;
		}
		needchunk = True;
	}
	return PS_NORMAL;
}

///////////////////////////////////////////////////////////////////////////////

OXTClone::~OXTClone()
{
	delete source;
	delete newname;
}

Parse_stat OXTClone::parse(OXTScriptPoint &sp)
{
	initpoint(sp);

	// OK-2008-06-23: [[Bug 6590]] - Added [invisible] syntax to allow stacks to be cloned invisibly
	if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_INVISIBLE) == PS_NORMAL)
		visible = False;

	source = new (nothrow) OXTChunk(False);
	if (source->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_CLONE_BADCHUNK);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AS) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &newname) != PS_NORMAL)
		{
			sp.adderror(PE_CLONE_BADNAME);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

// MW-2004-11-17: New version is too restrictive. Semantics should be:
//   clone a stack - always succeeds
//   clone a card of stack -
//     if target is this stack then only if not locked
//     if target is not this stack then only if keyed and target valid
//   clone an object of a stack - only if not locked
// where a target is valid only if it is not locked and not protected
void OXTClone::exec_ctxt(OXTExecContext& ctxt)
{
    OXTObject *optr = NULL;
    uint4 parid;

    if (!source->getobj(ctxt, optr, parid, True))
    {
        ctxt . LegacyThrow(EE_CLONE_NOTARGET);
        return;
    }
    
    OXTAutoStringRef t_new_name;    
    OXTObjectHandle t_there(optr);
    if (!ctxt . EvalOptionalExprAsNullableStringRef(newname, EE_CLONE_BADNAME, &t_new_name) ||
        !ctxt . EnsureObjectIsThere(t_there, EE_CLONE_NOTARGET))
        return;

	OXTInterfaceExecClone(ctxt, optr, *t_new_name, visible == False);
}

///////////////////////////////////////////////////////////////////////////////

OXTClipboardCmd::~OXTClipboardCmd(void)
{
	deletetargets(&targets);
	delete dest;
}

Parse_stat OXTClipboardCmd::parse(OXTScriptPoint& sp)
{
	initpoint(sp);
	OXTScriptPoint oldsp(sp);
	{
		OXTErrorsLocked t_locked;
		if (gettargets(sp, &targets, False) != PS_NORMAL)
		{
			deletetargets(&targets);
			sp = oldsp;
		}
	}
	if (sp.skip_token(SP_FACTOR, TT_TO, PT_TO) == PS_NORMAL)
	{
		dest = new (nothrow) OXTChunk(False);
		if (dest->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_COPY_BADDEST);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTClipboardCmd::exec_ctxt(OXTExecContext& ctxt)
{
    if (targets == NULL)
	{
		// Implicit form - use current context
		if (iscut())
			OXTPasteboardExecCut(ctxt);
		else
			OXTPasteboardExecCopy(ctxt);
	}
	else
	{
        // Parse the first chunk before determining if we have a text
        // chunk or not - otherwise things like 'cut tVar' where
        // tVar contains 'line x of field y' do not go through the
        // correct code path.
        OXTSamePlace t_same;
        OXTObjectPtr t_first_object;
        if (!t_same . Begin(ctxt, targets) ||
            !targets -> getobj(ctxt, t_first_object, True))
            return;
        
        if (targets -> istextchunk())
        {
            // Explicit form (1) - text chunk-
            if (targets -> next != NULL)
            {
                ctxt . LegacyThrow(EE_CLIPBOARD_BADMIX);
                return;
            }
            
            OXTObjectChunkPtr t_obj_chunk;

            if (!targets -> evalobjectchunk(ctxt, true, false, t_obj_chunk))
            {
                ctxt . LegacyThrow(EE_CLIPBOARD_BADTEXT);
                return;
            }
            
            if (t_obj_chunk . object -> gettype() != CT_FIELD)
            {
                ctxt . LegacyThrow(EE_CHUNK_BADCONTAINER);
                return;
            }
            
            if (iscut())
                OXTPasteboardExecCutTextToClipboard(ctxt, t_obj_chunk);
            else
                OXTPasteboardExecCopyTextToClipboard(ctxt, t_obj_chunk);

            OXTValueRelease(t_obj_chunk . mark . text);
        }
        else
        {
            // Explicit form (2)/(3) - object chunks
            
            OXTChunk *chunkptr = targets;
            OXTObjectPtr t_object;
            OXTAutoArray<OXTObjectPtr> t_objects;
            std::vector<OXTObjectHandle> t_there;
            
            while (chunkptr != NULL)
            {
                // OXT-Beyond: (what a variable said the last time is no part of this one)
                chunkptr -> give_back_components();
                if (chunkptr -> istextchunk())
                {
                    ctxt . LegacyThrow(EE_CLIPBOARD_BADMIX);
                    return;
                }
                
                if (!chunkptr -> getobj(ctxt, t_object, True))
                {
                    ctxt . LegacyThrow(EE_CLIPBOARD_BADOBJ);
                    return;
                }
                
                t_there . emplace_back(t_object . object);
                if (!t_objects . Push(t_object))
                {
                    ctxt . LegacyThrow(EE_NO_MEMORY);
                    break;
                }
                
                chunkptr = chunkptr->next;
            }
            
            // Calculate destination object (if applicable)
            OXTObjectPtr t_dst_object;
            if (dest != NULL)
            {
                if (!dest -> getobj(ctxt, t_dst_object, True))
                {
                    ctxt  . LegacyThrow(EE_CLIPBOARD_BADOBJ);
                    return;
                }
            }
            
            // OXT-Beyond: (finding one, or the destination, can delete another)
            if (!ctxt . EnsureObjectsAreThere(t_there, EE_CLIPBOARD_BADOBJ))
                return;
            
            if (t_objects . Size() > 0)
            {
                if (dest != NULL)
                {
                    // OXT-Beyond: the list first, as in
                    // OXTChunk::getsetcustomprop, so that this function keeps
                    // no copy of the destination on the stack
                    OXTObjectPtr *t_list;
                    t_list = t_objects . Ptr();
                    uindex_t t_count;
                    t_count = t_objects . Size();
                    if (iscut())
                        OXTInterfaceExecCutObjectsToContainer(ctxt, t_list, t_count, t_dst_object);
                    else
                        OXTInterfaceExecCopyObjectsToContainer(ctxt, t_list, t_count, t_dst_object);
                }
                else
                {
                    if (iscut())
                        OXTPasteboardExecCutObjectsToClipboard(ctxt, t_objects . Ptr(), t_objects . Size());
                    else
                        OXTPasteboardExecCopyObjectsToClipboard(ctxt, t_objects . Ptr(), t_objects . Size());
                }
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////////////
//
//  Primary Verb:
//    copy
//
//  Synonyms:
//    <none>
//
//
//  Syntactic Form 1: copy selection to clipboard
//    copy
//
//  Semantics:
//    Copies the current selection to the clipboard. The current selection is
//    determined by the current active object. The currently active object is
//      a) OXTField::getactive() (the field with insertion point) if not NULL
//      b) OXTImage::getactive() (the image being edited) if not NULL
//      c) OXTSelectedObjectsGetFirst() and the others that are selected (sellst.h)
//
//  Result:
//    <none>
//
//  Exceptions:
//    <none>
//
//
//  Syntactic Form 2: copy objects to clipboard
//    copy { <Chunk> , and }
//
//  Semantics:
//    Copies the given chunks to the clipboard. The chunks can be:
//      - an object
//      - a text chunk of a field
//      - the clickField
//      - the selectedField
//      - the mouseControl
//      - the focusedObject
//      - the selectedImage
//
//    An object can only be copied from non-locked stacks.
//
//  Result:
//    empty if successful
//    "can't cut object (stack is password protected)" if one of the objects
//      resides on a locked stack.
//
//  Exceptions:
//    EE_CHUNK_CANTFINDOBJECT if one of the chunks cannot be found
//    EE_CHUNK_BADCONTAINER if one of the chunks is not of an allowed type
//
//
//  Syntactic Form 3: copy objects to container
//    copy { <Chunk> , and } to <Chunk>
//
//  Semantics:
//    Copies the given object chunks to the target container. Compatibility
//    of the source and target is checked - AudioClips, VideoClips and Cards
//    can only be copied to a Stack. All other object types can only be
//    copied to a Stack, Card or Group.
//
//    An object can only be copied from non-locked stacks.
//
//    If no exception occurs, the 'it' variable is filled in with the long id
//    of the last object copied.
//
//  Result:
//    empty if successful
//    "can't cut object (stack is password protected)" if one of the objects
//      resides on a locked stack.
//
//  Exceptions:
//    EE_COPY_NODEST if the target object could not be found
//    EE_COPY_NOOBJ if a source object could not be found
//    EE_COPY_BADDEST if a source object is not compatible with the target
//    EE_COPY_BADOBJ if the source object is not a type that can be copied
//    EE_COPY_BADMIX if the collection of source objects is invalid
//
//  Description:
//    This class implements the 'copy' command.
//
//    It has the following syntactic forms:
//

bool OXTCopyCmd::iscut(void) const
{
	return false;
}

OXTCreate::~OXTCreate()
{
    delete kind;
    delete newname;
	delete file;
	delete container;
}

Parse_stat OXTCreate::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_INVISIBLE) == PS_NORMAL)
		visible = False;
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_CREATE_NOTYPE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_FACTOR, te) != PS_NORMAL)
	{
		sp.adderror(PE_CREATE_NOTTYPE);
		return PS_ERROR;
	}
	if (te->type == TT_CHUNK)
	{
		switch (te->which)
		{
		case CT_STACK:
		case CT_BACKGROUND:
		case CT_CARD:
		case CT_FIELD:
		case CT_BUTTON:
		case CT_MENU:
		case CT_IMAGE:
		case CT_GROUP:
		case CT_SCROLLBAR:
		case CT_PLAYER:
		case CT_GRAPHIC:
		case CT_EPS:
            case CT_WIDGET:
			otype = (Chunk_term)te->which;
			break;
		case CT_ALIAS:
			alias = True;
			break;
		default:
			sp.adderror(PE_CREATE_BADTYPE);
			return PS_ERROR;
		}
	}
	else if (te -> type == TT_PROPERTY && te -> which == P_SCRIPT)
    {
        // Accept 'create script only stack ... [ <name> ]'
        if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_ONLY) != PS_NORMAL ||
            sp . skip_token(SP_FACTOR, TT_CHUNK, CT_STACK) != PS_NORMAL)
        {
            sp.adderror(PE_CREATE_BADTYPE);
            return PS_ERROR;
        }
        
        script_only_stack = True;
    }
    else if (te->type == TT_PROPERTY && te->which == P_DIRECTORY)
        directory = True;
	
	bool t_is_named;
	{
		OXTErrorsLocked t_locked;
		t_is_named = sp.parseexp(False, True, &newname) == PS_NORMAL;
	}
	if (!t_is_named)
	{
		if (directory || alias)
		{
			sp.adderror(PE_CREATE_NONAME);
			return PS_ERROR;
		}
		delete newname;
		newname = NULL;
	}
	if (alias)
	{
		if (sp.skip_token(SP_FACTOR, TT_TO, PT_TO) != PS_NORMAL)
		{
			sp.adderror(PE_CREATE_NOFILENAME);
			return PS_ERROR;
		}
		if (sp.skip_token(SP_THERE, TT_UNDEFINED, TM_FILE) != PS_NORMAL)
			sp.skip_token(SP_THERE, TT_UNDEFINED, TM_DIRECTORY);
		if (sp.parseexp(False, True, &file) != PS_NORMAL)
		{
			sp.adderror(PE_CREATE_BADFILENAME);
			return PS_ERROR;
		}
	}
	else
    {
        // AL-2015-05-21: [[ Bug 15405 ]] Allow 'create widget as ... in group ...'
        if (otype == CT_WIDGET)
        {
            if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AS) != PS_NORMAL)
            {
                sp.adderror(PE_CREATE_BADTYPE);
                return PS_ERROR;
            }
            if (sp.parseexp(False, True, &kind) != PS_NORMAL)
            {
                sp.adderror(PE_CREATE_BADTYPE);
                return PS_ERROR;
            }
        }
        
        if (sp.skip_token(SP_FACTOR, TT_IN) == PS_NORMAL ||
            (otype == CT_STACK && sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL))
        {
            if (!script_only_stack)
            {
                container = new (nothrow) OXTChunk(False);
                if (container->parse(sp, False) != PS_NORMAL)
                {
                    sp.adderror(PE_CREATE_BADBGORCARD);
                    return PS_ERROR;
                }
            }
            else
            {
                sp.adderror(PE_CREATE_BADTYPE);
                return PS_ERROR;
            }
        }
    }
	return PS_NORMAL;
}

void OXTCreate::exec_ctxt(OXTExecContext& ctxt)
{
    if (directory)
	{
        OXTAutoStringRef t_filename;
        if (!ctxt . EvalExprAsStringRef(newname, EE_CREATE_BADEXP, &t_filename))
            return;
		OXTFilesExecCreateFolder(ctxt, *t_filename);
	}
	else if (alias)
	{
        OXTAutoStringRef t_alias_name;
        if (!ctxt . EvalExprAsStringRef(newname, EE_CREATE_BADFILEEXP, &t_alias_name))
            return;
		
		OXTAutoStringRef t_target_filename;
        if (!ctxt . EvalExprAsStringRef(file, EE_CREATE_BADEXP, &t_target_filename))
            return;
        
		OXTFilesExecCreateAlias(ctxt, *t_target_filename, *t_alias_name);
	}
    else
	{
		OXTAutoStringRef t_new_name;
        if (!ctxt . EvalOptionalExprAsNullableStringRef(newname, EE_CREATE_BADEXP, &t_new_name))
            return;

        if (script_only_stack)
            OXTInterfaceExecCreateScriptOnlyStack(ctxt, *t_new_name);
        else
        {
            switch (otype)
            {
            case CT_STACK:
            {
                OXTObject *tptr = nil;
                if (container != nil)
                {
                    uint4 parid;

                    if (!container -> getobj(ctxt, tptr, parid, True)
                            || (tptr->gettype() != CT_GROUP && tptr->gettype() != CT_STACK))
                    {
                        ctxt . LegacyThrow(EE_CREATE_BADBGORCARD);
                        return;
                    }
                }
                if (tptr != nil && tptr->gettype() == CT_GROUP)
                    OXTInterfaceExecCreateStackWithGroup(ctxt, (OXTGroup *)tptr, *t_new_name, visible == False);
                else
                    OXTInterfaceExecCreateStack(ctxt, (OXTStack *)tptr, *t_new_name, visible == False);
            }
                break;
            case CT_CARD:
            {
                OXTObject *parent = nil;
                if (container != nil)
                {
                    uint32_t parid;
                  
                    if (!container->getobj(ctxt, parent, parid, True) || parent->gettype() != CT_STACK)
                    {
                        ctxt . LegacyThrow(EE_CREATE_BADBGORCARD);
                        return;
                    }
                }
                OXTInterfaceExecCreateCard(ctxt, *t_new_name, static_cast<OXTStack *>(parent), visible==False);
            }
                break;
            case CT_WIDGET:
            {
                OXTNewAutoNameRef t_kind;
                OXTObject *parent = nil;
                kind->eval_typed(ctxt, kOXTExecValueTypeNameRef, &(&t_kind));
                if (ctxt.HasError())
                {
                    ctxt . LegacyThrow(EE_CREATE_BADEXP);
                    return;
                }
                if (container != nil)
                {
                    uint32_t parid;
                    
                    if (!container->getobj(ctxt, parent, parid, True) 
							|| (parent->gettype() != CT_GROUP && parent->gettype() != CT_CARD))
                    {
                        ctxt . LegacyThrow(EE_CREATE_BADBGORCARD);
                        return;
                    }
                }
                OXTInterfaceExecCreateWidget(ctxt, *t_new_name, *t_kind, parent, visible == False);
                break;
            }
            default:
            {
                OXTObject *parent = nil;
                if (container != nil)
                {
                    uint4 parid;

                    if (!container->getobj(ctxt, parent, parid, True)
                            || (parent->gettype() != CT_GROUP && parent->gettype() != CT_CARD) )
                    {
                        ctxt . LegacyThrow(EE_CREATE_BADBGORCARD);
                        return;
                    }
                }
                OXTInterfaceExecCreateControl(ctxt, *t_new_name, otype, parent, visible == False);
            }
                break;
            }
        }
	}
}

OXTCustomProp::~OXTCustomProp()
{
	delete prop;
	delete target;
}

Parse_stat OXTCustomProp::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	Symbol_type type;
	const LT *te;
	if (sp.next(type) != PS_NORMAL || type != ST_ID || sp.lookup(SP_FACTOR, te) == PS_NORMAL)
	{
		sp.adderror(PE_DEFINE_INVALIDNAME);
		return PS_ERROR;
	}
	sp.skip_token(SP_FACTOR, TT_OF);
	target = new (nothrow) OXTChunk(False);
	if (target->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_DEFINE_BADOBJECT);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTCustomProp::exec_ctxt(OXTExecContext &ctxt)
{
}

///////////////////////////////////////////////////////////////////////////////
//
//  Primary Verb:
//    cut
//
//  Synonyms:
//    <none>
//
//
//  Syntactic Form 1: cut selection to clipboard
//    cut
//
//  Semantics:
//    Cuts the current selection to the clipboard. The current selection is
//    determined by the current active object. The currently active object is
//      a) OXTField::getactive() (the field with insertion point) if not NULL
//      b) OXTImage::getactive() (the image being edited) if not NULL
//      c) OXTSelectedObjectsGetFirst() and the others that are selected (sellst.h)
//
//  Result:
//    <none>
//
//  Exceptions:
//    <none>
//
//
//  Syntactic Form 2: cut objects to clipboard
//    cut { <Chunk> , and }
//
//  Semantics:
//    Copies the given chunks to the clipboard. The chunks can be:
//      - an object
//      - a text chunk of a field
//      - the clickField
//      - the selectedField
//      - the mouseControl
//      - the focusedObject
//      - the selectedImage
//
//  Result:
//    empty if successful
//    "can't cut object (stack is password protected)" if one of the object's
//      couldn't be copied due to access restrictions of its owning stack
//
//  Exceptions:
//    EE_CHUNK_CANTFINDOBJECT if one of the chunks cannot be found
//    EE_CHUNK_BADCONTAINER if one of the chunks is not of an allowed type
//

bool OXTCutCmd::iscut(void) const
{
	return true;
}

OXTDelete::~OXTDelete()
{
	delete file;
	deletetargets(&targets);
	delete var;
}

Parse_stat OXTDelete::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	Boolean needfile = False;
	if (sp.skip_token(SP_HANDLER, TT_VARIABLE) == PS_NORMAL)
	{
		// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
		//   execution outwith a handler.
		Symbol_type type;
		if (sp.next(type) != PS_NORMAL
		        || sp.findvar(sp.gettoken_nameref(), &var) != PS_NORMAL)
		{
			sp.adderror(PE_DELETE_BADVAREXP);
			return PS_ERROR;
		}
		var->parsearray(sp);
	}
	else if (sp.skip_token(SP_START, TT_UNDEFINED, SC_SESSION) == PS_NORMAL)
	{
		session = true;
	}
	else
	{
		if (sp.skip_token(SP_THERE, TT_UNDEFINED, TM_FILE) == PS_NORMAL)
			needfile = True;
		else if (sp.skip_token(SP_THERE, TT_UNDEFINED, TM_DIRECTORY) == PS_NORMAL)
		{
			needfile = True;
			directory = True;
		}
		else if (sp.skip_token(SP_THERE, TT_UNDEFINED, TM_URL) == PS_NORMAL)
		{
			needfile = True;
			url = True;
		}
		if (needfile)
		{
			if (sp.parseexp(False, True, &file) != PS_NORMAL)
			{
				sp.adderror(PE_DELETE_BADFILEEXP);
				return PS_ERROR;
			}
		}
		else
		{
			OXTScriptPoint oldsp(sp);
			OXTErrorsLocked t_locked;
			if (gettargets(sp, &targets, True) != PS_NORMAL)
			{
				deletetargets(&targets);
				sp = oldsp;
			}
		}
	}
	return PS_NORMAL;
}

bool OXTServerDeleteSession();
void OXTDelete::exec_ctxt(OXTExecContext& ctxt)
{
    if (var != NULL)
		OXTEngineExecDeleteVariable(ctxt, var);
	else if (file != NULL)
	{
        OXTAutoStringRef t_target;
        if (!ctxt . EvalExprAsStringRef(file, EE_DELETE_BADFILEEXP, &t_target))
            return;
        
		if (url)
			OXTNetworkExecDeleteUrl(ctxt, *t_target);
		else
			OXTFilesExecDeleteFile(ctxt, *t_target);
	}
    else if (targets != NULL && targets -> issubstringchunk())
	{
		// OXT-Beyond: each part is looked for once here. Only the keys of an array are needed again
		bool t_has_keys = false;
		for (OXTChunk *t_chunk = targets; t_chunk != nil && !t_has_keys; t_chunk = t_chunk -> next)
		{
			OXTVarref *t_variable = t_chunk -> getrootvarref();
			t_has_keys = t_variable != nil && t_variable -> haskeys();
		}
		OXTSamePlace t_same;
		if (t_has_keys && !t_same . Begin(ctxt, targets))
			return;

		OXTAutoArray<OXTVariableChunkPtr> t_chunks;
        bool t_return;
        t_return = false;
        for(OXTChunk *t_chunk = targets; t_chunk != nil && !t_return; t_chunk = t_chunk -> next)
		{
			if (!t_chunk -> issubstringchunk())
			{
                ctxt . LegacyThrow(EE_CLIPBOARD_BADMIX);
                t_return = true;
                break;
			}
            
			OXTVariableChunkPtr t_var_chunk;

            if (!t_chunk -> evalvarchunk(ctxt, true, false, t_var_chunk))
            {
                t_return = true;
                break;
            }
                        
			if (!t_chunks . Push(t_var_chunk))
			{
                ctxt . LegacyThrow(EE_NO_MEMORY);
                OXTValueRelease(t_var_chunk . mark . text);
				break;
			}
		}
        
        if (!t_return)
            OXTEngineExecDeleteVariableChunks(ctxt, t_chunks . Ptr(), t_chunks . Size());

        // Release the text stored from evalvarchunk
        for (uindex_t i = 0; i < t_chunks . Size(); ++i)
        {
            OXTValueRelease(t_chunks[i] . mark . text);
        }
	}
    else if (targets != nil)
	{
        // Parse the first chunk before determining if we have a text
        // chunk or not - otherwise things like 'delete tVar' where
        // tVar contains 'line x of field y' do not go through the
        // correct code path.
        OXTSamePlace t_same;
        OXTObjectPtr t_first_object;
        if (!t_same . Begin(ctxt, targets) ||
            !targets -> getobj(ctxt, t_first_object, True))
            return;
        
        if (targets -> istextchunk())
        {
            OXTAutoArray<OXTObjectChunkPtr> t_chunks;
            std::vector<OXTObjectHandle> t_there;
            bool t_return;
            t_return = false;
            for(OXTChunk *t_chunk = targets; t_chunk != nil && !t_return; t_chunk = t_chunk -> next)
            {
                if (!t_chunk -> istextchunk())
                {
                    ctxt . LegacyThrow(EE_CLIPBOARD_BADMIX);
                    t_return = true;
                    break;
                }
                
                OXTObjectChunkPtr t_obj_chunk;
                if (!t_chunk -> evalobjectchunk(ctxt, true, false, t_obj_chunk))
                {
                    t_return = true;
                    break;
                }
                
                t_there . emplace_back(t_obj_chunk . object);
                if (!t_chunks . Push(t_obj_chunk))
                {
                    ctxt . LegacyThrow(EE_NO_MEMORY);
                    OXTValueRelease(t_obj_chunk . mark . text);
                    break;
                }
            }
            
            // OXT-Beyond: (finding one can delete the object of another)
            if (!t_return && ctxt . EnsureObjectsAreThere(t_there, EE_CHUNK_CANTFINDOBJECT))
                OXTInterfaceExecDeleteObjectChunks(ctxt, t_chunks . Ptr(), t_chunks . Size());
            
            for (uindex_t i = 0; i < t_chunks . Size(); ++i)
                OXTValueRelease(t_chunks[i] . mark . text);
        }
        else
        {
            OXTAutoArray<OXTObjectPtr> t_objects;
            std::vector<OXTObjectHandle> t_there;
            for(OXTChunk *t_chunk = targets; t_chunk != nil; t_chunk = t_chunk -> next)
            {
                OXTObjectPtr t_object;
                if (!t_chunk -> getobj(ctxt, t_object, True))
                    return;
                
                t_there . emplace_back(t_object . object);
                if (!t_objects . Push(t_object))
                {
                    ctxt . LegacyThrow(EE_NO_MEMORY);
                    break;
                }
            }
            
            if (!ctxt . EnsureObjectsAreThere(t_there, EE_CHUNK_CANTFINDOBJECT))
                return;
            
            OXTInterfaceExecDeleteObjects(ctxt, t_objects . Ptr(), t_objects . Size());
        }
    }
    else if (session)
	{
#ifdef _SERVER
		OXTServerExecDeleteSession(ctxt);
#else
        ctxt . LegacyThrow(EE_SESSION_BADCONTEXT);
		return;
#endif
	}
	else
		OXTInterfaceExecDelete(ctxt);
}

OXTChangeProp::~OXTChangeProp()
{
	deletetargets(&targets);
}

Parse_stat OXTChangeProp::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (gettargets(sp, &targets, False) != PS_NORMAL || targets == NULL)
	{
		sp.adderror(PE_DISABLE_BADCHUNK);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTChangeProp::exec_ctxt(OXTExecContext &ctxt)
{
	if (targets != NULL)
	{
		// OXT-Beyond: the object first, as for "delete": a variable can have the text
		//   "line 2 of button 1". (That was the whole button the first time, and what a
		//   later text said was taken for that line.)
		targets -> give_back_components();
		bool t_is_text_chunk = targets -> istextchunk();
		OXTObjectPtr t_obj;
		if (!targets -> getobj(ctxt, t_obj, True))
		{
			if (t_is_text_chunk)
				ctxt . LegacyThrow(EE_CHUNK_CANTFINDOBJECT);
			ctxt . LegacyThrow(EE_DISABLE_NOOBJ);
			return;
		}
		
		// (only a button has parts that can be disabled or hilited)
		if (t_is_text_chunk ||
			(targets -> istextchunk() && t_obj . object -> gettype() == CT_BUTTON))
		{
			OXTObjectChunkPtr t_obj_chunk;
            if (!targets -> evalobjectchunkof(ctxt, t_obj, false, true, t_obj_chunk))
			{
                ctxt . LegacyThrow(EE_DISABLE_NOOBJ);
                return;
			}
				
			if (t_obj_chunk . object -> gettype() != CT_BUTTON)
			{
                ctxt . LegacyThrow(EE_DISABLE_NOOBJ);
                OXTValueRelease(t_obj_chunk . mark . text);
                return;
			}
				
			switch (prop) {
			case P_DISABLED:
				if (value)
					OXTInterfaceExecDisableChunkOfButton(ctxt, t_obj_chunk);
				else
					OXTInterfaceExecEnableChunkOfButton(ctxt, t_obj_chunk);
				break;
			case P_HILITE:
				if (value)
					OXTInterfaceExecHiliteChunkOfButton(ctxt, t_obj_chunk);
				else
					OXTInterfaceExecUnhiliteChunkOfButton(ctxt, t_obj_chunk);
				break;
			default:
				break;
			}
            OXTValueRelease(t_obj_chunk . mark . text);
		}
		else
		{
			switch (prop) {
			case P_DISABLED:
				if (value)
					OXTInterfaceExecDisableObject(ctxt, t_obj);
				else
					OXTInterfaceExecEnableObject(ctxt, t_obj);
				break;
			case P_HILITE:
				if (value)
					OXTInterfaceExecHiliteObject(ctxt, t_obj);
				else
					OXTInterfaceExecUnhiliteObject(ctxt, t_obj);
				break;
			default:
				break;
			}
		}
    }
}

OXTFlip::~OXTFlip()
{
	delete image;
}

Parse_stat OXTFlip::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;
	initpoint(sp);
	
	// Allow flipping the portion currently selected with the Select paint tool
	// In this case an image is not specified, i.e. "flip vertical"
	if (sp.next(type) == PS_NORMAL && sp.lookup(SP_FLIP, te) == PS_NORMAL)
	{
		direction = (Flip_dir)te->which;
		return PS_NORMAL;
	}
	
	sp.backup();
	
	// PM-2015-08-07: [[ Bug 1751 ]] Allow more flexible parsing: 'flip the selobj ..', 'flip last img..' etc
	
	// Parse an arbitrary chunk. If it does not resolve as an image, a runtime error will occur in OXTFlip::exec
	image = new (nothrow) OXTChunk(False);
	if (image->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_FLIP_BADIMAGE);
		return PS_ERROR;
	}
	
	
	if (sp.next(type) != PS_NORMAL || sp.lookup(SP_FLIP, te) != PS_NORMAL)
	{
		sp.adderror(PE_FLIP_NODIR);
		return PS_ERROR;
	}
	direction = (Flip_dir)te->which;
	return PS_NORMAL;
}

// MW-2007-09-22: [[ Bug 5083 ]] Ensure if we flip a targetted image, we restore
//   back to current tool.
void OXTFlip::exec_ctxt(OXTExecContext& ctxt)
{
    if (image != NULL)
	{
		OXTObject *optr;
		uint4 parid;

        if (!image->getobj(ctxt, optr, parid, True))
        {
            ctxt . LegacyThrow(EE_FLIP_NOIMAGE);
            return;
        }
		
		if (optr->gettype() != CT_IMAGE)
		{
            ctxt . LegacyThrow(EE_FLIP_NOTIMAGE);
			return;
		}
		OXTImage *iptr = (OXTImage *)optr;
        OXTGraphicsExecFlipImage(ctxt, iptr, direction == FL_HORIZONTAL);
    }

    if (OXTImage::getactive() != nil)
        OXTGraphicsExecFlipSelection(ctxt, direction == FL_HORIZONTAL);
}

OXTGrab::~OXTGrab()
{
	delete control;
}

Parse_stat OXTGrab::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (gettargets(sp, &control, False) != PS_NORMAL || control == NULL)
	{
		sp.adderror(PE_GRAB_BADCHUNK);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTGrab::exec_ctxt(OXTExecContext& ctxt)
{
	OXTObject *optr;
	uint4 parid;

    if (!control->getobj(ctxt, optr, parid, True)
            || optr->gettype() < CT_GROUP)
	{
        ctxt . LegacyThrow(EE_GRAB_NOOBJ);
		return;
	}
	OXTInterfaceExecGrab(ctxt, static_cast<OXTControl *>(optr));
}

OXTLaunch::~OXTLaunch()
{
	delete doc;
	delete app;
	delete widget;
}

// Syntax should be:
//   launch <application>
//     startup the given application
//   launch <document> with <application>
//     startup the given application passing the given filename as initial document
//   launch document <document>
//     launch the given document
//   launch url <url>
//     launch the given url
//
Parse_stat OXTLaunch::parse(OXTScriptPoint &sp)
{
	bool t_is_document;
	bool t_is_url;
	t_is_document = false;
	t_is_url = false;

	initpoint(sp);

	if (sp . skip_token(SP_FACTOR, TT_CHUNK, CT_DOCUMENT) == PS_NORMAL)
		t_is_document = true;
	else if (sp . skip_token(SP_FACTOR, TT_CHUNK, CT_URL) == PS_NORMAL)
		t_is_url = true;

	if (sp.parseexp(False, True, &app) != PS_NORMAL)
	{
		sp.adderror(PE_LAUNCH_BADAPPEXP);
		return PS_ERROR;
	}

	if (!t_is_document && !t_is_url && sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
	{
		doc = app;
		app = NULL;
		if (sp.parseexp(False, True, &app) != PS_NORMAL)
		{
			sp.adderror(PE_LAUNCH_BADAPPEXP);
			return PS_ERROR;
		}
	}
	else if (t_is_document || t_is_url)
	{
		doc = app;
		app = NULL;
		as_url = t_is_url;
	}

	if (t_is_url && sp.skip_token(SP_FACTOR, TT_IN) == PS_NORMAL)
	{
		widget = new (nothrow) OXTChunk(False);
		if (widget->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_LAUNCH_BADWIDGETEXP);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTLaunch::exec_ctxt(OXTExecContext& ctxt)
{
    OXTNewAutoNameRef t_app;
		
    if (!ctxt. EvalOptionalExprAsNullableNameRef(app, EE_LAUNCH_BADAPPEXP, &t_app))
        return;
	
    OXTAutoStringRef t_document;
	
    if (!ctxt . EvalOptionalExprAsNullableStringRef(doc, EE_LAUNCH_BADAPPEXP, &t_document))
        return;
    
	if (app != NULL)
		OXTFilesExecLaunchApp(ctxt, *t_app, *t_document);
	else if (doc != NULL)
	{
		if (as_url)
		{
			if (widget != nil)
			{
				OXTObject *t_object;
				uint32_t t_parid;
				
				if (!widget->getobj(ctxt, t_object, t_parid, True) || t_object->gettype() != CT_WIDGET)
				{
					ctxt.LegacyThrow(EE_LAUNCH_BADWIDGETEXP);
					return;
				}
				
				OXTInterfaceExecLaunchUrlInWidget(ctxt, *t_document, (OXTWidget*)t_object);
			}
			else
				OXTFilesExecLaunchUrl(ctxt, *t_document);
		}
		else
			OXTFilesExecLaunchDocument(ctxt, *t_document);
	}
}

OXTLoad::~OXTLoad()
{
	delete url;
	delete message;
}

Parse_stat OXTLoad::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
    
    if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_EXTENSION) == PS_NORMAL)
	{
        is_extension = true;
		
        if (sp.skip_token(SP_FACTOR, TT_FROM) != PS_NORMAL)
        {
            sp.adderror(PE_LOAD_NOFROM);
            return PS_ERROR;
        }
        
        // AL-2015-11-06: [[ Load Extension From Var ]] Allow loading an extension from data in a variable
        if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_DATA) == PS_NORMAL)
        {
            from_data = true;
        }
        else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_FILE) != PS_NORMAL)
        {
            sp.adderror(PE_LOAD_NOFILE);
            return PS_ERROR;
        }
        
		if (sp.parseexp(False, True, &url) != PS_NORMAL)
		{
			sp.adderror(PE_LOAD_BADEXTENSION);
			return PS_ERROR;
		}
		
		if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
		{
			has_resource_path = true;
			
			if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_RESOURCE) != PS_NORMAL)
			{
				sp.adderror(PE_LOAD_NORESOURCE);
				return PS_ERROR;
			}
			
			if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_PATH) != PS_NORMAL)
			{
				sp.adderror(PE_LOAD_NOPATH);
				return PS_ERROR;
			}
			
			if (sp.parseexp(False, True, &message) != PS_NORMAL)
			{
				sp.adderror(PE_LOAD_BADRESOURCEPATH);
				return PS_ERROR;
			}
		}
	}
    else
	{
        sp.skip_token(SP_FACTOR, TT_CHUNK, CT_URL);
		
		if (sp.parseexp(False, True, &url) != PS_NORMAL)
		{
			sp.adderror(PE_LOAD_BADURLEXP);
			return PS_ERROR;
		}
		
		if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
		{
			sp.skip_token(SP_SUGAR, TT_CHUNK, CT_UNDEFINED);
			if (sp.parseexp(False, True, &message) != PS_NORMAL)
			{
				sp.adderror(PE_LOAD_BADMESSAGEEXP);
				return PS_ERROR;
			}
		}
	}

	return PS_NORMAL;
}

void OXTLoad::exec_ctxt(OXTExecContext& ctxt)
{
    
	if (is_extension)
	{
		OXTAutoStringRef t_resource_path;
        if (has_resource_path && !ctxt . EvalExprAsStringRef(message, EE_LOAD_BADRESOURCEPATH, &t_resource_path))
            return;
        
        // AL-2015-11-06: [[ Load Extension From Var ]] Allow loading an extension from data in a variable
        if (from_data)
        {
            OXTAutoDataRef t_data;
            
            if (!ctxt . EvalExprAsDataRef(url, EE_LOAD_BADEXTENSION, &t_data))
                return;
		
            OXTEngineLoadExtensionFromData(ctxt, *t_data, *t_resource_path);
        }
        else
        {
            OXTAutoStringRef t_filename;
            
            if (!ctxt . EvalExprAsStringRef(url, EE_LOAD_BADEXTENSION, &t_filename))
                return; 
		
            OXTEngineExecLoadExtension(ctxt, *t_filename, *t_resource_path);
        }
	}
	else
    {
        OXTNewAutoNameRef t_message;
        
        if (!ctxt . EvalOptionalExprAsNameRef(message, kOXTEmptyName, EE_LOAD_BADMESSAGEEXP, &t_message))
                return;
        
        OXTAutoStringRef t_url;
        if (!ctxt . EvalExprAsStringRef(url, EE_LOAD_BADURLEXP, &t_url))
            return;    
        
        OXTNetworkExecLoadUrl(ctxt, *t_url, *t_message);
    }
}

OXTUnload::~OXTUnload()
{
	delete url;
}

Parse_stat OXTUnload::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
    
	if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_EXTENSION) == PS_NORMAL)
		is_extension = true;
	else
		sp.skip_token(SP_FACTOR, TT_CHUNK, CT_URL);

	if (sp.parseexp(False, True, &url) != PS_NORMAL)
	{
		sp.adderror(PE_UNLOAD_BADURLEXP);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTUnload::exec_ctxt(OXTExecContext &ctxt)
{
    
    OXTAutoStringRef t_url;
    if (!ctxt . EvalExprAsStringRef(url, EE_LOAD_BADURLEXP, &t_url))
        return;
    
	if (is_extension)
		OXTEngineExecUnloadExtension(ctxt, *t_url);
	else
		OXTNetworkExecUnloadUrl(ctxt, *t_url);
}

OXTPost::~OXTPost()
{
	delete source;
	delete dest;
}

Parse_stat OXTPost::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_POST_BADSOURCEEXP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_TO) != PS_NORMAL)
	{
		sp.adderror(PE_POST_NOTO);
		return PS_ERROR;
	}
	sp.skip_token(SP_FACTOR, TT_CHUNK, CT_URL);
	if (sp.parseexp(False, True, &dest) != PS_NORMAL)
	{
		sp.adderror(PE_POST_BADDESTEXP);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTPost::exec_ctxt(OXTExecContext &ctxt)
{
\
    OXTAutoValueRef t_data;
    if (!ctxt . EvalExprAsValueRef(source, EE_POST_BADSOURCEEXP, &t_data))
        return;
    
    OXTAutoStringRef t_url;
    if (!ctxt . EvalExprAsStringRef(dest, EE_POST_BADDESTEXP, &t_url))
        return;

    OXTNetworkExecPostToUrl(ctxt, *t_data, *t_url);
}

OXTMakeGroup::~OXTMakeGroup()
{
	deletetargets(&targets);
}

Parse_stat OXTMakeGroup::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	OXTScriptPoint oldsp(sp);
	OXTErrorsLocked t_locked;
	if (gettargets(sp, &targets, False) != PS_NORMAL)
	{
		deletetargets(&targets);
		sp = oldsp;
	}
	return PS_NORMAL;
}

void OXTMakeGroup::exec_ctxt(OXTExecContext& ctxt)
{
    if (targets != NULL)
	{
		OXTAutoArray<OXTObjectPtr> t_objects;
		std::vector<OXTObjectHandle> t_there;
		for(OXTChunk *t_chunk = targets; t_chunk != nil; t_chunk = t_chunk -> next)
		{
			OXTObjectPtr t_object;
			if (!t_chunk -> getobj(ctxt, t_object, True) ||
			    !OXTChunkTermIsControl(t_object . object -> gettype()))
            {
                ctxt .Throw();
				return;
            }
            
			t_there . emplace_back(t_object . object);
			if (!t_objects . Push(t_object))
			{
                ctxt . LegacyThrow(EE_NO_MEMORY);
				break;
			}
		}
		// OXT-Beyond: (finding one can delete another)
		if (!ctxt . EnsureObjectsAreThere(t_there, EE_CHUNK_CANTFINDOBJECT))
			return;
		OXTInterfaceExecGroupControls(ctxt, t_objects . Ptr(), t_objects . Size());
	}
    else
		OXTInterfaceExecGroupSelection(ctxt);
}

OXTPasteCmd::~OXTPasteCmd()
{
}

Parse_stat OXTPasteCmd::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	return PS_NORMAL;
}

void OXTPasteCmd::exec_ctxt(OXTExecContext& ctxt)
{
    OXTPasteboardExecPaste(ctxt);
}

OXTPlace::~OXTPlace()
{
	delete group;
	delete card;
}

Parse_stat OXTPlace::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	group = new (nothrow) OXTChunk(False);
	if (group->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_PLACE_BADBACKGROUND);
		return PS_ERROR;
	}
	while (sp.skip_token(SP_FACTOR, TT_PREP) == PS_NORMAL)
		;
	card = new (nothrow) OXTChunk(False);
	if (card->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_PLACE_BADCARD);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTPlace::exec_ctxt(OXTExecContext& ctxt)
{
    OXTObject *gptr;
	uint4 parid;
	if (!group->getobj(ctxt, gptr, parid, True))
    {
        ctxt . LegacyThrow(EE_PLACE_NOBACKGROUND);
        return;
    }
	// MW-2008-03-31: [[ Bug 6281 ]] A little too draconian here - it is possible
	//   for a parent of a placeable group to be either a card or a stack.
    
	if (gptr->gettype() != CT_GROUP)
	{
		ctxt . LegacyThrow(EE_PLACE_NOTABACKGROUND);
		return;
	}
    OXTObject *optr;
	
	OXTObjectHandle t_there(gptr);
    if (!card->getobj(ctxt, optr, parid, True))
    {
        ctxt . LegacyThrow(EE_PLACE_NOCARD);
        return;
    }
    
	if (!ctxt . EnsureObjectIsThere(t_there, EE_PLACE_NOBACKGROUND))
		return;
    
	if (optr->gettype() != CT_CARD)
	{
		ctxt . LegacyThrow(EE_PLACE_NOTACARD);
		return;
	}
    
	OXTCard *cptr = (OXTCard *)optr;
	OXTInterfaceExecPlaceGroupOnCard(ctxt, gptr, cptr);
}

OXTRecord::~OXTRecord()
{
	delete file;
}

Parse_stat OXTRecord::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
    
    if (sp.skip_token(SP_RECORD, TT_UNDEFINED, RC_PAUSE) == PS_NORMAL)
		pause = True;
	else if (sp.skip_token(SP_RECORD, TT_UNDEFINED, RC_RESUME) == PS_NORMAL)
		pause = False;
    else
    {
        sp.skip_token(SP_RECORD, TT_UNDEFINED, RC_SOUND); //skip for sc compat
        sp.skip_token(SP_THERE, TT_UNDEFINED, TM_FILE); //always file in mc
        if (sp.parseexp(False, True, &file) != PS_NORMAL)
        {
            sp.adderror(PE_RECORD_BADFILEEXP);
            return PS_ERROR;
        }
    }
	return PS_NORMAL;
}

void OXTRecord::exec_ctxt(OXTExecContext &ctxt)
{
    if (file != nil)
    {
        OXTAutoStringRef t_filename;
        if (!ctxt . EvalExprAsStringRef(file, EE_RECORD_BADFILE, &t_filename))
            return;
    
        OXTMultimediaExecRecord(ctxt, *t_filename);
    }
    else
    {
        if (pause)
            OXTMultimediaExecRecordPause(ctxt);
        else
            OXTMultimediaExecRecordResume(ctxt);
    }
}

void OXTRedo::exec_ctxt(OXTExecContext &)
{
}

OXTRemove::~OXTRemove()
{
	delete target;
	delete card;
}

Parse_stat OXTRemove::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;
	initpoint(sp);

	sp.skip_token(SP_FACTOR, TT_THE);
	if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_SCRIPT) == PS_NORMAL)
	{
		sp.skip_token(SP_FACTOR, TT_OF);
		target = new (nothrow) OXTChunk(False);
		if (target->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_REMOVE_BADOBJECT);
			return PS_ERROR;
		}
		script = True;
	}
	else
		if (sp.skip_token(SP_MARK, TT_UNDEFINED, OXT_ALL) == PS_NORMAL)
		{
			sp.next(type);
			all = True;
		}
	if (script || all)
	{
		if (sp.skip_token(SP_FACTOR, TT_FROM) != PS_NORMAL)
		{
			sp.adderror(PE_REMOVE_NOFROM);
			return PS_ERROR;
		}
		if (sp.next(type) != PS_NORMAL)
		{
			sp.adderror(PE_REMOVE_NOPLACE);
			return PS_ERROR;
		}
		if (sp.lookup(SP_INSERT, te) != PS_NORMAL)
		{
			sp.adderror(PE_REMOVE_NOPLACE);
			return PS_ERROR;
		}
		where = (Insert_point)te->which;
		return PS_NORMAL;
	}

	target = new (nothrow) OXTChunk(False);
	if (target->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_REMOVE_BADOBJECT);
		return PS_ERROR;
	}
	while (sp.skip_token(SP_FACTOR, TT_FROM) == PS_NORMAL)
		;
	card = new (nothrow) OXTChunk(False);
	if (card->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_REMOVE_BADOBJECT);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTRemove::exec_ctxt(OXTExecContext& ctxt)
{
    if (all)
		OXTEngineExecRemoveAllScriptsFrom(ctxt, where == IP_FRONT);
	else
	{
		OXTObjectPtr optr;
		uint4 parid;
		if (!target->getobj(ctxt, optr, True))
        {
            ctxt . LegacyThrow(EE_REMOVE_NOOBJECT);
            return;
        }
		
		if (script)
			OXTEngineExecRemoveScriptOfObjectFrom(ctxt, optr . object, where == IP_FRONT);
		else
		{
			if (optr . object->gettype() != CT_GROUP)
			{
				ctxt . LegacyThrow(EE_REMOVE_NOTABACKGROUND);
				return;
			}
            
			OXTObject *cptr;
			OXTObjectHandle t_there(optr . object);
			if (!card->getobj(ctxt, cptr, parid, True))
            {
                ctxt . LegacyThrow(EE_REMOVE_NOOBJECT);
                return;
            }
			if (!ctxt . EnsureObjectIsThere(t_there, EE_REMOVE_NOOBJECT))
				return;
            
			if (cptr->gettype() != CT_CARD)
			{
				ctxt . LegacyThrow(EE_REMOVE_NOTACARD);
				return;
			}
            
			OXTCard *cardptr = (OXTCard *)cptr;
			OXTInterfaceExecRemoveGroupFromCard(ctxt, optr, cardptr);
		}
	}
}

OXTRename::~OXTRename()
{
	delete source;
	delete dest;
}

Parse_stat OXTRename::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	sp.skip_token(SP_THERE, TT_UNDEFINED, TM_FILE);
	sp.skip_token(SP_THERE, TT_UNDEFINED, TM_DIRECTORY);
	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_RENAME_BADEXP);
		return PS_ERROR;
	}
	sp.skip_token(SP_EXIT, TT_UNDEFINED, ET_TO);
	if (sp.parseexp(False, True, &dest) != PS_NORMAL)
	{
		sp.adderror(PE_RENAME_BADEXP);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTRename::exec_ctxt(OXTExecContext &ctxt)
{
    OXTAutoStringRef t_from;
    if (!ctxt . EvalExprAsStringRef(source, EE_RENAME_BADSOURCE, &t_from))
        return;
    
    OXTAutoStringRef t_to;
    if (!ctxt . EvalExprAsStringRef(dest, EE_RENAME_BADDEST, &t_to))
        return;
    
    OXTFilesExecRename(ctxt, *t_from, *t_to);
}

////////////////////////////////////////////////////////////////////////////////

OXTReplace::~OXTReplace()
{
	delete container;
	delete pattern;
	delete replacement;
}

Parse_stat OXTReplace::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &pattern) != PS_NORMAL)
	{
		sp.adderror(PE_REPLACE_BADEXP);
		return PS_ERROR;
	}
	sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH);
	if (sp.parseexp(False, True, &replacement) != PS_NORMAL)
	{
		sp.adderror(PE_REPLACE_BADEXP);
		return PS_ERROR;
	}
	sp.skip_token(SP_FACTOR, TT_IN, PT_IN);
	container = new (nothrow) OXTChunk(True);
	if (container->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_REPLACE_BADCONTAINER);
		return PS_ERROR;
	}
	
	// Parse the replace in field suffix:
	//    replace ... with ... in <fieldchunk> (replacing | preserving) styles
	//
	if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_REPLACING) == PS_NORMAL)
		mode = kReplaceStyles;
	else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_PRESERVING) == PS_NORMAL)
		mode = kPreserveStyles;
	if (mode != kIgnoreStyles)
	{
		if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_STYLES) != PS_NORMAL)
		{
			sp.adderror(PE_REPLACE_NOSTYLES);
			return PS_ERROR;
		}
	}
	
	return PS_NORMAL;
}

void OXTReplace::exec_ctxt(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_pattern;
    if (!ctxt . EvalExprAsStringRef(pattern, EE_REPLACE_BADPATTERN, &t_pattern))
        return;
    
    if (OXTStringGetLength(*t_pattern) < 1)
    {
        ctxt . LegacyThrow(EE_REPLACE_BADPATTERN);
        return;
    }
    
    OXTAutoStringRef t_replacement;
    if (!ctxt . EvalExprAsStringRef(replacement, EE_REPLACE_BADREPLACEMENT, &t_replacement))
        return;
	
	// The ignore styles mode treats all targets as strings, so we use
	// the string-based method.
	//
	// The replace styles mode is only valid for field chunks. It will
	// replace both the text and complete styling of each found string.
	//
	// The preserve styles mode is only valid for field chunks. It will
	// replace the text and merge the styling of the replacement pattern
	// with the found string. As the replacement string can only be
	// plain text at the moment, it is equivalent to using the same style
	// as the first char in the found string.
	
	if (mode == kIgnoreStyles)
	{
		OXTSamePlace t_same;
		OXTAutoStringRef t_target;
		if (!t_same . Begin(ctxt, container) ||
			!ctxt . EvalExprAsMutableStringRef(container, EE_REPLACE_BADCONTAINER, &t_target))
			return;

		OXTStringsExecReplace(ctxt, *t_pattern, *t_replacement, *t_target);
		
		if (ctxt . HasError())
			return;
		
		container -> set(ctxt, PT_INTO, *t_target);
	}
	else
	{
		OXTObjectChunkPtr t_obj_chunk;
		
		if (!container -> evalobjectchunk(ctxt,
										  true,
										  false,
										  t_obj_chunk) ||
			t_obj_chunk . object -> gettype() != CT_FIELD)
		{
			ctxt . LegacyThrow(EE_REPLACE_BADFIELDCHUNK);
			return;
		}
		
		OXTInterfaceExecReplaceInField(ctxt,
									  *t_pattern,
									  *t_replacement,
									  t_obj_chunk,
									  mode == kPreserveStyles);
		
		OXTValueRelease(t_obj_chunk . mark . text);
	}
}

OXTRevert::~OXTRevert()
{
    delete stack;
}

Parse_stat OXTRevert::parse(OXTScriptPoint &sp)
{
    initpoint(sp);
    Symbol_type type;
    if (sp.next(type) == PS_EOL)
        return PS_NORMAL;
    
    // Otherwise backup and parse a chunk
    sp.backup();
    stack = new (nothrow) OXTChunk(False);
    if (stack->parse(sp, False) != PS_NORMAL)
    {
        sp.adderror(PE_REVERT_BADSTACK);
        return PS_ERROR;
    }
    
    return PS_NORMAL;
}


void OXTRevert::exec_ctxt(OXTExecContext& ctxt)
{
    if (stack != nil)
    {
        OXTObject *t_object;
        uint4 parid;
        
        if (!stack->getobj(ctxt, t_object, parid, True))
        {
            ctxt . LegacyThrow(EE_SAVE_NOTARGET);
            return;
        }
        
        OXTInterfaceExecRevertStack(ctxt, t_object);
    }
    else
        OXTInterfaceExecRevert(ctxt);
}

OXTRotate::~OXTRotate()
{
	delete angle;
	delete image;
}

Parse_stat OXTRotate::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_IMAGE) == PS_NORMAL)
	{
		sp.backup();
		image = new (nothrow) OXTChunk(False);
		if (image->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_ROTATE_BADIMAGE);
			return PS_ERROR;
		}
	}
	sp.skip_token(SP_FACTOR, TT_PREP, PT_BY);
	if (sp.parseexp(False, True, &angle) != PS_NORMAL)
	{
		sp.adderror(PE_ROTATE_BADANGLE);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTRotate::exec_ctxt(OXTExecContext& ctxt)
{
	// (Nothing happens where it cannot be done, as it never has)
	if (!OXTscreen -> canrotateimages())
		return;

	OXTImage *iptr;
	iptr = NULL;
    
	if (image != NULL)
	{
		OXTObject *optr;
		uint4 parid;
        
		if (!image->getobj(ctxt, optr, parid, True) || optr->gettype() != CT_IMAGE)
		{
            ctxt . LegacyThrow(EE_ROTATE_NOTIMAGE);
			return;
		}
		iptr = (OXTImage *)optr;
	}
    
    integer_t t_angle;
    OXTObjectHandle t_there(iptr);
    if (!ctxt . EvalExprAsInt(angle, EE_ROTATE_BADANGLE, t_angle) ||
        !ctxt . EnsureObjectIsThere(t_there, EE_ROTATE_NOTIMAGE))
        return;
    
	if (iptr != NULL)
		OXTGraphicsExecRotateImage(ctxt, iptr, t_angle);
	else
		OXTGraphicsExecRotateSelection(ctxt, t_angle);
}

OXTCrop::~OXTCrop()
{
	delete newrect;
	delete image;
}

Parse_stat OXTCrop::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_IMAGE) == PS_NORMAL)
	{
		sp.backup();
		image = new (nothrow) OXTChunk(False);
		if (image->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_CROP_BADIMAGE);
			return PS_ERROR;
		}
	}
	sp.skip_token(SP_FACTOR, TT_TO, PT_TO);
	if (sp.parseexp(False, True, &newrect) != PS_NORMAL)
	{
		sp.adderror(PE_CROP_BADRECT);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTCrop::exec_ctxt(OXTExecContext& ctxt)
{	
	OXTImage *iptr;
	OXTRectangle t_rect;
	
	if (image != nil)
	{
		OXTObject *optr;
		uint4 parid;
    
		if (!image->getobj(ctxt, optr, parid, True) || optr->gettype() != CT_IMAGE)
		{
            ctxt . LegacyThrow(EE_CROP_NOTIMAGE);
			return;
		}
		iptr = (OXTImage *)optr;
        OXTObjectHandle t_there(optr);
        if (!ctxt . EvalExprAsRectangle(newrect, EE_CROP_CANTGETRECT, t_rect) ||
            !ctxt . EnsureObjectIsThere(t_there, EE_CROP_NOTIMAGE))
            return;
    }
    else
	{
		iptr = nil;
		t_rect = OXTRectangleMake(0,0,0,0);
	}
    
	OXTGraphicsExecCropImage(ctxt, iptr, t_rect);
 }

OXTSelect::~OXTSelect()
{
	deletetargets(&targets);
}

Parse_stat OXTSelect::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	sp.skip_token(SP_FACTOR, TT_THE);
	if (sp.skip_token(SP_SORT, TT_UNDEFINED, ST_TEXT) == PS_NORMAL)
		text = True;
	else
	{
		if (sp.next(type) != PS_NORMAL)
		{
			sp.adderror(PE_SELECT_NOTARGET);
			return PS_ERROR;
		}
		if (sp.token_is_cstring("empty"))
			return PS_NORMAL;
		if (sp.lookup(SP_FACTOR, te) == PS_NORMAL && te->type == TT_PREP)
		{
			where = (Preposition_type)te->which;
			if (sp.skip_token(SP_SORT, TT_UNDEFINED, ST_TEXT) == PS_NORMAL)
				text = True;
		}
		else
			sp.backup();
	}
	sp.skip_token(SP_FACTOR, TT_OF);
	if (gettargets(sp, &targets, True) != PS_NORMAL)
	{
		sp.adderror(PE_SELECT_BADTARGET);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTSelect::exec_ctxt(OXTExecContext& ctxt)
{
	if (targets == NULL)
		OXTInterfaceExecSelectEmpty(ctxt);
    // AL-2014-08-04: [[ Bug 13079 ]] 'select before/after text' should use chunk variant
	else if (text && where == PT_AT)
	{
		OXTObjectPtr t_object;
        if (!targets -> getobj(ctxt, t_object, True))
        {
            ctxt . LegacyThrow(EE_SELECT_BADTARGET);
            return;
        }
        if (t_object . object -> gettype() == CT_FIELD)
            OXTInterfaceExecSelectAllTextOfField(ctxt, t_object);
        else if (t_object . object -> gettype() == CT_BUTTON)
            // AL-2014-08-04: [[ Bug 13079 ]] 'select text of button' is valid
            OXTInterfaceExecSelectAllTextOfButton(ctxt, t_object);
        else
        {
            ctxt . LegacyThrow(EE_CHUNK_BADCONTAINER);
            return;
        }
	}
    else if (text || targets -> next == nil)
	{
		OXTObjectChunkPtr t_chunk;
		
		if (!targets -> evalobjectchunk(ctxt, false, false, t_chunk))
        {
            ctxt . LegacyThrow(EE_SELECT_BADTARGET);
            return;
        }

		if (t_chunk . chunk != CT_UNDEFINED || where == PT_BEFORE || where == PT_AFTER)
		{
			if (t_chunk . object -> gettype() == CT_FIELD)
				OXTInterfaceExecSelectTextOfField(ctxt, where, t_chunk);
			else if (t_chunk . object -> gettype() == CT_BUTTON)
				OXTInterfaceExecSelectTextOfButton(ctxt, where, t_chunk);
			else
			{
                ctxt . LegacyThrow(EE_CHUNK_BADCONTAINER);
                OXTValueRelease(t_chunk . mark . text);
				return;
			}
		}
		else
		{
			OXTObjectPtr t_object;
			t_object . object = t_chunk . object;
			t_object . part_id = t_chunk . part_id;
            OXTInterfaceExecSelectObjects(ctxt, &t_object, 1);
		}
        OXTValueRelease(t_chunk . mark . text);
	}
    else
	{
		OXTChunk *chunkptr = targets;
		OXTObjectPtr t_object;
		OXTAutoArray<OXTObjectPtr> t_objects;
		std::vector<OXTObjectHandle> t_there;
        
		while (chunkptr != NULL)
		{
			if (!chunkptr->getobj(ctxt, t_object, True))
            {
                ctxt . LegacyThrow(EE_SELECT_BADTARGET);
                return;
            }
			
			t_there . emplace_back(t_object . object);
			if (!t_objects . Push(t_object))
			{
                ctxt .LegacyThrow(EE_NO_MEMORY);
				return;
			}
            
			chunkptr = chunkptr->next;
		}
		// OXT-Beyond: (finding one can delete another)
		if (!ctxt . EnsureObjectsAreThere(t_there, EE_SELECT_BADTARGET))
			return;
		OXTInterfaceExecSelectObjects(ctxt, t_objects . Ptr(), t_objects . Size());
	}
}

void OXTUndoCmd::exec_ctxt(OXTExecContext& ctxt)
{
    OXTInterfaceExecUndo(ctxt);
}

OXTUngroup::~OXTUngroup()
{
	delete group;
}

Parse_stat OXTUngroup::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	OXTScriptPoint oldsp(sp);
	OXTErrorsLocked t_locked;
	group = new (nothrow) OXTChunk(False);
	if (group->parse(sp, False) != PS_NORMAL)
	{
		delete group;
		group = NULL;
		sp = oldsp;
	}
	return PS_NORMAL;
}

void OXTUngroup::exec_ctxt(OXTExecContext& ctxt)
{
	if (group != NULL)
	{
		OXTObject *gptr;
		uint4 parid;
		if (!group->getobj(ctxt, gptr, parid, True))
        {
            ctxt . LegacyThrow(EE_UNGROUP_NOGROUP);
            return;
        }

		if (gptr->gettype() != CT_GROUP)
		{
            ctxt . LegacyThrow(EE_UNGROUP_NOTAGROUP);
            return;
		}
		OXTInterfaceExecUngroupObject(ctxt, gptr);
	}
	else
		OXTInterfaceExecUngroupSelection(ctxt);
}

////////////////////////////////////////////////////////////////////////////////

OXTRelayer::OXTRelayer(void)
{
	form = kOXTRelayerFormNone;
	relation = RR_NONE;
	control = nil;
	layer = nil;
}

OXTRelayer::~OXTRelayer(void)
{
	delete control;
	if (form == kOXTRelayerFormRelativeToLayer)
		delete layer;
	else if (form == kOXTRelayerFormRelativeToControl)
		delete target;
}

Parse_stat OXTRelayer::parse(OXTScriptPoint& sp)
{
	initpoint(sp);

	control = new (nothrow) OXTChunk(False);
	if (control -> parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_RELAYER_BADCONTROL);
		return PS_ERROR;
	}

	if (sp . skip_token(SP_FACTOR, TT_TO, PT_TO) == PS_NORMAL)
	{
		if (sp . skip_token(SP_INSERT, TT_UNDEFINED, IP_FRONT) == PS_NORMAL)
			relation = RR_FRONT;
		else if (sp . skip_token(SP_INSERT, TT_UNDEFINED, IP_BACK) == PS_NORMAL)
			relation = RR_BACK;
		else
		{
			sp.adderror(PE_RELAYER_BADRELATION);
			return PS_ERROR;
		}
    }
	else if (sp . skip_token(SP_FACTOR, TT_PREP, PT_BEFORE) == PS_NORMAL)
		relation = RR_BEFORE;
	else if (sp . skip_token(SP_FACTOR, TT_PREP, PT_AFTER) == PS_NORMAL)
		relation = RR_AFTER;

	if (relation == RR_FRONT ||
		relation == RR_BACK)
	{
		if (sp . skip_token(SP_FACTOR, TT_OF, PT_OF) != PS_NORMAL)
		{
			sp.adderror(PE_RELAYER_BADTARGET);
			return PS_ERROR;
		}
	}

	if (sp . skip_token(SP_FACTOR, TT_PROPERTY, P_LAYER) == PS_NORMAL)
	{
		form = kOXTRelayerFormRelativeToLayer;
		if (sp . parseexp(False, True, &layer) != PS_NORMAL)
		{
			sp.adderror(PE_RELAYER_BADTARGET);
			return PS_ERROR;
		}
	}
	else if (sp . skip_token(SP_FACTOR, TT_FUNCTION, F_OWNER) == PS_NORMAL)
		form = kOXTRelayerFormRelativeToOwner;
	else
	{
		form = kOXTRelayerFormRelativeToControl;
		target = new (nothrow) OXTChunk(False);
		if (target -> parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_RELAYER_BADTARGET);
			return PS_ERROR;
		}
	}

	return PS_NORMAL;
}

void OXTRelayer::exec_ctxt(OXTExecContext& ctxt)
{
    
    // Fetch the source object.
	OXTObjectPtr t_source;
    if (!control -> getobj(ctxt, t_source, True))
	{
        ctxt . LegacyThrow(EE_RELAYER_NOSOURCE);
        return;
	}

	OXTObjectHandle t_there(t_source . object);
	switch(form)
	{
        case kOXTRelayerFormRelativeToLayer:
            uint4 t_layer;
            if (!ctxt . EvalExprAsUInt(layer, EE_RELAYER_BADLAYER, t_layer) ||
                !ctxt . EnsureObjectIsThere(t_there, EE_RELAYER_NOSOURCE))
                return;
            
            OXTInterfaceExecRelayer(ctxt, relation, t_source, t_layer);
            break;
        case kOXTRelayerFormRelativeToControl:
        {
            OXTObjectPtr t_target;
            if (!target -> getobj(ctxt, t_target, True))
            {
                ctxt . LegacyThrow(EE_RELAYER_NOTARGET);
                return;
            }
            if (!ctxt . EnsureObjectIsThere(t_there, EE_RELAYER_NOSOURCE))
                return;
            OXTInterfaceExecRelayerRelativeToControl(ctxt, relation, t_source, t_target);
        }
            break;
        case kOXTRelayerFormRelativeToOwner:
            OXTInterfaceExecRelayerRelativeToOwner(ctxt, relation, t_source);
            break;
        default:
            break;
    }
}

////////////////////////////////////////////////////////////////////////////////
