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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#ifndef	CHUNK_H
#define	CHUNK_H

#ifndef __OXT_FOUNDATION_CHUNK__
#include "foundation-chunk.h"
#endif

#include "express.h"

class OXTCRef
{
public:
	Chunk_term etype;
	Chunk_term otype;
	Chunk_term ptype;
	OXTExpression *startpos;
	OXTExpression *endpos;
	OXTCRef *next;
	OXTCRef();
	~OXTCRef();
};

class OXTChunkPlace;

class OXTChunk : public OXTExpression
{
	OXTCRef *url;
	OXTCRef *stack;
	OXTCRef *background;
	OXTCRef *card;
	OXTCRef *group;
	OXTCRef *object;
    
    // [[ Element Chunk ]] Add element chunk
    OXTCRef *element;
    
	OXTCRef *cline;
	OXTCRef *token;
	OXTCRef *item;
	OXTCRef *word;
	OXTCRef *character;
    // AL-2014-01-08 [[ CharChunks ]] Add 'codepoint, codeunit and byte' to chunk types
    OXTCRef *codepoint;
    OXTCRef *codeunit;
    OXTCRef *byte;
	
    // AL-2014-03-11 [[ LanguageChunks ]] Add 'paragraph, sentence and trueword' to chunk types
    OXTCRef *paragraph;
    OXTCRef *sentence;
    OXTCRef *trueword;
    
	// MW-2008-03-05: [[ Owner Reference ]] If desttype == DT_OWNER, then this pointer will
	//   be an OXTChunk, otherwise it will be an OXTExpression.
	OXTExpression *source;

	OXTVarref *destvar;
	OXTObject *destobj;
	Dest_type desttype;
	Functions function;
	bool marked : 1;
    
    // OXT-Beyond: the parts of a text that a reference can name, in one place
    enum { kTextPartCount = 11 };
    static OXTCRef *OXTChunk::* const kTextParts[kTextPartCount];

    // OXT-Beyond: the parts that the statement has of its own, once those of a
    //   text ("word 2 of field 1") have been taken into their places (see
    //   take_components). Nil until then.
    // MW-2014-05-28: [[ Bug 11928 ]] This stops stale chunk information being used in OXTChunk::del.
    OXTCRef **m_own_parts;

    // OXT-Beyond: what it has found so far, while it is to name the same place each time
    friend class OXTSamePlace;
    OXTChunkPlace *m_place;

    OXTChunkPlace *getplace(OXTExecContext& ctxt);

    // How a part is marked: see OXTStringsMarkTextChunkByRange
    enum { kMarkForce = 1 << 0, kMarkWholeChunk = 1 << 1 };
    bool hassmallerpart(int p_part) const;
    void markbyordinal(OXTExecContext& ctxt, int p_part, int p_how, OXTMarkedText& x_mark);
    void markbyrange(OXTExecContext& ctxt, int p_part, int p_how, int64_t p_first, int64_t p_last, OXTMarkedText& x_mark);
    OXTExpression *getvariable(OXTExecContext& ctxt);
    bool getelement(OXTExecContext& ctxt, OXTContainer*& r_element);
    bool evalurl(OXTExecContext& ctxt, Exec_errors p_error, OXTStringRef& r_url);

    void evalfirstnumber(OXTExecContext& ctxt);
public:
	OXTChunk *next;
	OXTChunk(Boolean isdest);
	~OXTChunk();

	Parse_stat parse(OXTScriptPoint &spt, Boolean the);
    //Exec_stat eval(OXTExecPoint &);
    void eval_ctxt(OXTExecContext &ctxt, OXTExecValue& r_value);

	OXTVarref *getrootvarref(void);

	// OXT-Beyond: a chunk of text, "item 2 of "a,b,c"", is a part a
	// constant's value may use, when the text and the chunk's numbers are
	// (OXTExpression::findnonstatic). A chunk of an object, a variable, a
	// URL or a function ("the selectedChunk") is not, and nor is "any".
	virtual OXTExpression *findnonstatic(void);

	Chunk_term getlastchunktype(void);

    bool evalobjectchunk(OXTExecContext& ctxt, bool p_whole_chunk, bool p_force, OXTObjectChunkPtr& r_chunk);
    bool evalvarchunk(OXTExecContext& ctxt, bool whole_chunk, bool force, OXTVariableChunkPtr& r_chunk);
    bool evalurlchunk(OXTExecContext& ctxt, bool p_whole_chunk, bool p_force, int p_preposition, OXTUrlChunkPtr& r_chunk);
	bool evalelementchunk(OXTExecContext& ctxt, OXTObject *p_object, OXTProperListRef& r_elements);
    
	bool take_components(OXTChunk *tchunk);
	void give_back_components(void);
	void marktakencomponents(OXTExecContext& ctxt, bool p_for_eval, bool p_force, bool p_whole_chunk, OXTMarkedText& x_mark);

    // getobj calls getoptionalobj and throws in case nothing is returned.
    bool getobj(OXTExecContext &ctxt, OXTObject *& objptr, uint4 &parid, Boolean recurse);

    bool getobj(OXTExecContext &ctxt,OXTObjectPtr&, Boolean recurse);

    // Added for OXTChunk::count:
    //  in some cases there is no object to return but no error either
    //  and caller might want to default to something else
    void getoptionalobj(OXTExecContext& ctxt, OXTObject *&r_object, uint4& r_parid, Boolean p_recurse);
    void getoptionalobj(OXTExecContext &ctxt, OXTObjectPtr &r_object, Boolean p_recurse);

    
    void mark(OXTExecContext &ctxt, bool set, bool wholechunk, OXTMarkedText& x_mark, bool includechars = true);
    void mark_for_eval(OXTExecContext& ctxt, OXTMarkedText& x_mark);
    bool set(OXTExecContext& ctxt, Preposition_type p_type, OXTValueRef p_value, bool p_unicode = false);
    bool set(OXTExecContext& ctxt, Preposition_type p_type, OXTExecValue p_value, bool p_unicode = false);

    
    void count(OXTExecContext &ctxt, Chunk_term tocount, Chunk_term ptype, uinteger_t &r_count);
    // SN-2015-02-13: [[ Bug 14467 ]] [[ Bug 14053 ]] Refactored object properties
    //  lookup, to ensure it is done the same way in OXTChunk::getprop / setprop
    bool getsetprop(OXTExecContext& ctxt, Properties which, OXTNameRef index, Boolean effective, bool p_is_get_operation, OXTExecValue& r_value);
    
    bool getprop(OXTExecContext& ctxt, Properties which, OXTNameRef index, Boolean effective, OXTExecValue& r_value);
    bool setprop(OXTExecContext& ctxt, Properties which, OXTNameRef index, Boolean effective, OXTExecValue p_value);
    
    bool getsetcustomprop(OXTExecContext& ctxt, OXTNameRef p_prop_name, OXTNameRef p_index_name, bool p_is_get_operation, OXTExecValue& r_value);
    // OXT-Beyond: the markdownText of a field (from HyperXTalk), reached as
    //   a custom property is (see chunk.cpp)
    bool getsetmarkdowntext(OXTExecContext& ctxt, OXTNameRef p_prop_name, bool p_is_get_operation, OXTExecValue& x_value);
    bool getformattedbaseline(OXTExecContext& ctxt, OXTNameRef p_prop_name, OXTExecValue& r_value);
    // OXT-Beyond: evalobjectchunk for an object already found, so that the
    //   object's reference is evaluated once
    bool evalobjectchunkof(OXTExecContext& ctxt, OXTObjectPtr p_object, bool p_whole_chunk, bool p_force, OXTObjectChunkPtr& r_chunk);
    
    bool getcustomprop(OXTExecContext& ctxt, OXTNameRef p_prop_name, OXTNameRef p_index_name, OXTExecValue& r_value);
    bool setcustomprop(OXTExecContext& ctxt, OXTNameRef p_prop_name, OXTNameRef p_index_name, OXTExecValue p_value);
    
    bool getobjforprop(OXTExecContext& ctxt, OXTObject*& r_object, uint4& r_parid);
	// REMOVE: Exec_stat select(OXTExecPoint &, Preposition_type where, Boolean text, Boolean first);
	// Returns true if this chunk is of text type
	bool istextchunk(void) const;

	// Returns true if this chunk is of text type and stops at line
	bool islinechunk(void) const;
	
	// Returns true if this chunk is a var, or indexed var
	bool isvarchunk(void) const;

	// Returns true if this chunk is a substring of a variable.
	bool issubstringchunk(void) const;
	
	// OXT-Beyond: whether it is a part of a variable that stays the same one while no script
	// runs. What is done with it at once needs no OXTSamePlace for it
	bool isplainplace(void) const;
	
	// Returns true if this chunk is of a url
	bool isurlchunk(void) const;

    // Returns true if the underlying value should should be considered a string
    // (not excluding the case where it is later converted to data).
    bool isstringchunk(void) const;
    
    // Returns true if the byte chunk is non-nil and thus the underlying
    // value should ultimately be converted to data.
    bool isdatachunk(void) const
    {
        return (byte != nil);
    }
    
    // Returns true if the element chunk is non-nil and thus a property of
    // the chunk expression should be evaluated accordingly
    bool iselementchunk(void) const
    {
        return (element != nil);
    }
	OXTObject *getdestobj()
	{
		return destobj;
	}
	void setdestobj(OXTObject *d)
	{
		destobj = d;
	}
	bool notextchunks()
	{
        // SN-2014-03-21: [[ Bug 11954 ]] Typo was ensuring to return false in any case
		return cline == NULL && paragraph == NULL && sentence == NULL && item == NULL
                && trueword == NULL && word == NULL && token == NULL && character == NULL
                && codepoint == NULL && codeunit == NULL && byte == NULL;
	}
    bool noobjectchunks()
    {
        return stack == nil && background == nil && card == nil
                && group == nil && object == nil;
    }

private:
	// OXT-Beyond: the parts of parse
	Parse_stat parse_source(OXTScriptPoint& sp, Boolean p_from_the, Boolean p_items);
	Parse_stat parse_only_source(OXTScriptPoint& sp, Boolean p_from_the, Boolean p_items);
	Parse_stat parse_destvar(OXTScriptPoint& sp, Boolean doingthe);
	void add_part(OXTCRef *p_part);
	Parse_stat parse_part(OXTScriptPoint& sp, Chunk_term p_term, Chunk_term& x_ordinal, Chunk_term& x_last, OXTCRef*& r_part);
	Parse_stat parse_function(OXTScriptPoint& sp, Functions p_function, Boolean doingthe, Boolean need_target);

	// The parts of getoptionalobj
	void findoptionalobj(OXTExecContext& ctxt, OXTObjectPtr& r_object, Boolean p_recurse);
	bool getobj_in_text(OXTExecContext& ctxt, OXTObjectPtr& r_object, Boolean p_recurse);
	void getobj_of_function(OXTExecContext& ctxt, OXTObjectPtr& r_object);
	bool getobj_at_start(OXTExecContext& ctxt, OXTObjectPtr& x_object, Boolean p_recurse);
	bool getobj_stack(OXTExecContext& ctxt, OXTObjectPtr& x_object);
	bool getobj_clip(OXTExecContext& ctxt, OXTObjectPtr& x_object);
	bool getobj_background(OXTExecContext& ctxt, OXTObjectPtr& x_object);
	bool getobj_card(OXTExecContext& ctxt, OXTObjectPtr& x_object);
	bool getobj_group(OXTExecContext& ctxt, OXTCRef *p_group, OXTObjectPtr& x_object);
	bool getobj_control(OXTExecContext& ctxt, OXTCRef *p_control, OXTObjectPtr& x_object);
};

// OXT-Beyond: for a statement that uses a chunk more than once, as "add 1 to item random(6) of
// tList" reads the item and then writes it. From Begin until this is gone, the chunk names the
// same place each time: its functions run once, and "any" chooses once. What they give is the
// object, the URL, the element of an array and the numbers of the parts; the text is read anew.
// (A function can run the same statement. That run has an execution context of its own, and goes
// by what it finds itself.)
class OXTSamePlace
{
public:
	OXTSamePlace(void) = default;
	OXTSamePlace(const OXTSamePlace&) = delete;
	OXTSamePlace& operator=(const OXTSamePlace&) = delete;
	~OXTSamePlace(void)
	{
		if (m_chunks != nullptr)
			End(nullptr);
	}

	// For a chunk and those after it in a list ("delete button 1 and button 2"). False, with the
	// error, where there is no memory for it
	bool Begin(OXTExecContext& ctxt, OXTChunk *p_chunks);

private:
	void End(OXTChunk *p_end);

	OXTChunk *m_chunks = nullptr;
};

inline bool OXTChunkTermIsControl(Chunk_term p_chunk_term)
{
	return p_chunk_term >= CT_FIRST_CONTROL && p_chunk_term <= CT_LAST_CONTROL;
}
#endif
