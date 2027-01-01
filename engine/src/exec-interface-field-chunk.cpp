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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "sysdefs.h"

#include "exec.h"
#include "globals.h"
#include "object.h"
#include "stack.h"
#include "cdata.h"
#include "objptr.h"
#include "field.h"
#include "object.h"
#include "button.h"
#include "card.h"
#include "exec.h"
#include "util.h"
#include "group.h"
#include "image.h"
#include "menuparse.h"
#include "stacklst.h"
#include "font.h"
#include "mode.h"
#include "scrolbar.h"
#include "paragraf.h"
#include "OXTBlock.h"
#include "variable.h"
#include "scrollmessages.h"

#include <stddef.h> // offsetof

#include "exec-interface.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

template<typename T> struct PodFieldPropType
{
    typedef T value_type;
    typedef T stack_type;
    typedef T return_type;
    typedef T arg_type;

    template<typename X> static void getter(OXTExecContext& ctxt, X *sptr, void (X::*getter)(OXTExecContext& ctxt, T&), T& r_value)
    {
        (sptr ->* getter)(ctxt, r_value);
    }

    template<typename X> static void setter(OXTExecContext &ctxt, X *sptr, void (X::*p_setter)(OXTExecContext& ctxt, T), T p_value)
    {
        (sptr ->* p_setter)(ctxt, p_value);
    }

    static void init(T& self)
    {
        self = (T)0;
    }

    static void input(T p_value, T& r_value)
    {
        r_value = p_value;
    }

    static bool equal(T a, T b)
    {
        return a == b;
    }

    static void assign(T& x, T y)
    {
        x = y;
    }

    static void output(T p_value, T& r_value)
    {
        r_value = p_value;
    }
    
    static bool need_layout()
    {
        return true;
    }
    
    static bool is_set(T p_value)
    {
        return true;
    }
};

template<typename T> struct PodFieldArrayPropType
{
    typedef T value_type;
    typedef T stack_type;
    typedef T return_type;
    typedef T arg_type;
    
    template<typename X> static void getter(OXTExecContext& ctxt, X *sptr, OXTNameRef index, void (X::*getter)(OXTExecContext& ctxt, OXTNameRef, T&), T& r_value)
    {
        (sptr ->* getter)(ctxt, index, r_value);
    }
    
    template<typename X> static void setter(OXTExecContext &ctxt, X *sptr, OXTNameRef index, void (X::*p_setter)(OXTExecContext& ctxt, OXTNameRef, T), T p_value)
    {
        (sptr ->* p_setter)(ctxt, index, p_value);
    }
    
    static void init(T& self)
    {
        self = (T)0;
    }
    
    static void input(T p_value, T& r_value)
    {
        r_value = p_value;
    }
    
    static bool equal(T a, T b)
    {
        return a == b;
    }
    
    static void assign(T& x, T y)
    {
        x = y;
    }
    
    static void output(T p_value, T& r_value)
    {
        r_value = p_value;
    }
    
    static bool need_layout()
    {
        return true;
    }
    
    static bool is_set(T p_value)
    {
        return true;
    }
};

template <>
struct PodFieldPropType<OXTInterfaceNamedColor>
{
    typedef OXTInterfaceNamedColor value_type;
    typedef OXTInterfaceNamedColor stack_type;
    typedef OXTInterfaceNamedColor return_type;
    typedef const OXTInterfaceNamedColor& arg_type;

    template<typename X> static void getter(OXTExecContext& ctxt, X *sptr, void (X::*p_getter)(OXTExecContext& ctxt, return_type&), return_type& r_value)
    {
        (sptr ->* p_getter)(ctxt, r_value);
    }

    template<typename X> static void setter(OXTExecContext &ctxt, X *sptr, void (X::*p_setter)(OXTExecContext& ctxt, arg_type), arg_type p_value)
    {
        (sptr ->* p_setter)(ctxt, p_value);
    }

    static void init(OXTInterfaceNamedColor& self)
    {
        self . name = OXTValueRetain(kOXTEmptyString);
        self . color . red = 0;
        self . color . green = 0;
        self . color . blue = 0;
    }

    static void input(OXTInterfaceNamedColor p_value, OXTInterfaceNamedColor& r_value)
    {
        assign(r_value, p_value);
    }

    static bool equal(OXTInterfaceNamedColor a, OXTInterfaceNamedColor b)
    {
        if (a . name != nil && b . name != nil)
            return OXTStringIsEqualTo(a . name, b . name, kOXTCompareExact);
        // SN-2014-11-03: [[ Bug 13925 ]] It's false if one has a name, and not the other.
        else if (a . name != nil || b . name != nil)
            return false;
        else
            return (a . color . blue == b . color . blue
                    && a . color . red == b . color . red
                    && a . color . green == b . color . green);
    }

    static void assign(OXTInterfaceNamedColor& x, OXTInterfaceNamedColor y)
    {
        if (y . name != nil)
            x . name = OXTValueRetain(y . name);
        else
        {
            x . color = y . color;
            x . name = nil;
        }
    }

    static void output(OXTInterfaceNamedColor p_value, OXTInterfaceNamedColor& r_value)
    {
        if (p_value . name != nil)
            r_value . name = p_value . name;
        else
        {
            r_value . color = p_value . color;
            r_value . name = nil;
        }
    }
    
    // don't need to relayout paragraph if block colour changes
    static bool need_layout()
    {
        return false;
    }
    
    static bool is_set(OXTInterfaceNamedColor p_value)
    {
        return p_value . name == nil || !OXTStringIsEmpty(p_value . name);
    }
};

template <>
struct PodFieldPropType<OXTInterfaceTextStyle>
{
    typedef OXTInterfaceTextStyle value_type;
    typedef OXTInterfaceTextStyle stack_type;
    typedef OXTInterfaceTextStyle return_type;
    typedef const OXTInterfaceTextStyle& arg_type;

    template<typename X> static void getter(OXTExecContext& ctxt, X *sptr, void (X::*p_getter)(OXTExecContext& ctxt, return_type&), return_type& r_value)
    {
        (sptr ->* p_getter)(ctxt, r_value);
    }

    template<typename X> static void setter(OXTExecContext &ctxt, X *sptr, void (X::*p_setter)(OXTExecContext& ctxt, arg_type), arg_type p_value)
    {
        (sptr ->* p_setter)(ctxt, p_value);
    }

    static void init(OXTInterfaceTextStyle& self)
    {
        self . style = 0;
    }

    static void input(value_type p_value, stack_type& r_value)
    {
        r_value . style = p_value . style;
    }

    static bool equal(const stack_type& a, const stack_type& b)
    {
        return a . style == b . style;
    }

    static void assign(stack_type& x, stack_type y)
    {
         x . style = y . style;
    }

    static void output(stack_type p_value, return_type& r_value)
    {
        r_value . style = p_value . style;
    }
    
    static bool need_layout()
    {
        return true;
    }
    
    static bool is_set(OXTInterfaceTextStyle p_style)
    {
        return p_style . style != 0;
    }
};

template <>
struct PodFieldPropType<OXTInterfaceFieldTabAlignments>
{
    typedef OXTInterfaceFieldTabAlignments value_type;
    struct stack_type
    {
        OXTInterfaceFieldTabAlignments alignments;
        ~stack_type()
        {
            if (alignments.m_alignments != nil)
                OXTMemoryDeallocate(alignments.m_alignments);
        }
    };
    typedef OXTInterfaceFieldTabAlignments return_type;
    typedef const OXTInterfaceFieldTabAlignments& arg_type;
    
    template<typename X> static void getter(OXTExecContext& ctxt, X *sptr, void (X::*p_getter)(OXTExecContext& ctxt, return_type&), stack_type& r_value)
    {
        (sptr ->* p_getter)(ctxt, r_value.alignments);
    }
    
    template<typename X> static void setter(OXTExecContext &ctxt, X *sptr, void (X::*p_setter)(OXTExecContext& ctxt, arg_type), arg_type p_value)
    {
        (sptr ->* p_setter)(ctxt, p_value);
    }
    
    static void init(stack_type& self)
    {
        self.alignments.m_count = 0;
        self.alignments.m_alignments = 0;
    }
    
    static void input(value_type p_value, stack_type& r_value)
    {
        r_value.alignments = p_value;
    }
    
    static bool equal(const stack_type& a, const stack_type& b)
    {
        OXTAssert(a.alignments.m_count == 0 || a.alignments.m_alignments != nil);
        OXTAssert(b.alignments.m_count == 0 || b.alignments.m_alignments != nil);
        return (a.alignments.m_count == b.alignments.m_count
                && OXTMemoryCompare(a.alignments.m_alignments, b.alignments.m_alignments, a.alignments.m_count * sizeof(intenum_t)) == 0);
    }
    
    //static void assign(stack_type& x, stack_type y)
    //{
    //    x = y;
    //}
    
    static void output(stack_type& p_value, return_type& r_value)
    {
        r_value = p_value.alignments;
        p_value.alignments.m_alignments = nil;
    }
    
    static bool need_layout()
    {
        return true;
    }
    
    static bool is_set(stack_type& p_alignments)
    {
        return p_alignments.alignments.m_alignments != nil;
    }
};

template<typename T> struct VectorFieldPropType
{
    typedef vector_t<T> value_type;
    struct stack_type
    {
        vector_t<T> list;
        ~stack_type()
        {
            // OXT-Beyond: the getters make the list with OXTAutoArray (the C
            //   heap), so it is freed with OXTMemoryDeleteArray, not delete.
            if (list.elements != nil)
                OXTMemoryDeleteArray(list.elements);
        }
    };
    typedef vector_t<T> return_type;
    typedef const vector_t<T>& arg_type;
    
    // SN-2014-07-25: [[ Bug 12945 ]] While fixing, let's avoid a copy of the ExecContext
    template<typename X> static void getter(OXTExecContext& ctxt, X *sptr, void (X::*p_getter)(OXTExecContext& ctxt, return_type&), stack_type& r_value)
    {
        (sptr ->* p_getter)(ctxt, r_value . list);
    }
    
    // SN-2014-07-25: [[ Bug 12945 ]] While fixing, let's avoid a copy of the ExecContext
    template <typename X> static void setter(OXTExecContext& ctxt, X *sptr, void (X::*p_setter)(OXTExecContext& ctxt, arg_type), arg_type p_value)
    {
        (sptr ->* p_setter)(ctxt, p_value);
    }

    static void init(stack_type& r_value)
    {
        r_value . list . count = 0;
        r_value . list . elements = nil;
    }

    static void input(const value_type& p_value, stack_type& r_value)
    {
        r_value . list = p_value;
    }

    static bool equal(const stack_type& a, const stack_type& b)
    {
        if (a . list . count != b . list . count)
            return false;
        else
        {
            for (unsigned int i = 0; i < a . list . count; ++i)
                if (a . list . elements[i] != b . list . elements[i])
                    return false;
        }
        return true;
    }
    
    // SN-2014-07-25: [[ Bug 12945 ]] Making the stack_type a reference argument might allow to set
    //  the elements to nil
    static void output(stack_type& a, return_type& r_value)
    {
        r_value . elements = a . list . elements;
        r_value . count = a . list . count;
        a . list . elements = nil;
    }
    
    static bool need_layout()
    {
        return true;
    }
    
    static bool is_set(stack_type a)
    {
        return true;
    }   
};

template<typename T> struct OptionalFieldPropType
{
    typedef typename T::value_type value_type;
    struct stack_type
    {
        typename T::value_type value;
        typename T::return_type *value_ptr;
    };
    typedef typename T::return_type *return_type;
    typedef typename T::value_type *arg_type;

    template<typename X> static void getter(OXTExecContext& ctxt, X *sptr, void (X::*getter)(OXTExecContext& ctxt, typename T::value_type*&), stack_type& r_value)
    {
        r_value . value_ptr = &r_value . value;
        (sptr ->* getter)(ctxt, r_value . value_ptr);
    }

    template<typename X> static void setter(OXTExecContext& ctxt, X *sptr, void (X::*p_setter)(OXTExecContext&, arg_type), arg_type p_value)
    {
        (sptr ->* p_setter)(ctxt, p_value);
    }

    static void input(typename T::value_type p_value, stack_type& r_value)
    {
        T::assign(r_value . value, p_value);
        r_value . value_ptr = &r_value . value;
    }

    static void init(stack_type& self)
    {
        self . value_ptr = nil;
    }

    static bool equal(stack_type& a, stack_type& b)
    {
        if (a . value_ptr == nil && b . value_ptr == nil)
            return true;
        if (a . value_ptr == nil || b . value_ptr == nil)
            return false;
        return T::equal(a . value, b . value);
    }

    static void output(stack_type& p_value, typename T::value_type*& r_value)
    {
        if (p_value . value_ptr == nil)
            r_value = nil;
        else
            T::assign(*r_value, p_value . value);
    }
    
    static bool need_layout()
    {
        return true;
    }
    
    static bool is_set(stack_type p_value)
    {
        return p_value . value_ptr != nil;
    }
};

template<typename T> struct OptionalFieldArrayPropType
{
    typedef typename T::value_type value_type;
    struct stack_type
    {
        typename T::value_type value;
        typename T::return_type *value_ptr;
    };
    typedef typename T::return_type *return_type;
    typedef typename T::value_type *arg_type;
    
    template<typename X> static void getter(OXTExecContext& ctxt, X *sptr, OXTNameRef index, void (X::*getter)(OXTExecContext& ctxt, OXTNameRef index, typename T::value_type*&), stack_type& r_value)
    {
        r_value . value_ptr = &r_value . value;
        (sptr ->* getter)(ctxt, index, r_value . value_ptr);
    }
    
    template<typename X> static void setter(OXTExecContext& ctxt, X *sptr, OXTNameRef index, void (X::*p_setter)(OXTExecContext&, OXTNameRef, arg_type), arg_type p_value)
    {
        (sptr ->* p_setter)(ctxt, index, p_value);
    }
    
    static void input(typename T::value_type p_value, stack_type& r_value)
    {
        T::assign(r_value . value, p_value);
        r_value . value_ptr = &r_value . value;
    }
    
    static void init(stack_type& self)
    {
        self . value_ptr = nil;
    }
    
    static bool equal(stack_type& a, stack_type& b)
    {
        if (a . value_ptr == nil && b . value_ptr == nil)
            return true;
        if (a . value_ptr == nil || b . value_ptr == nil)
            return false;
        return T::equal(a . value, b . value);
    }
    
    static void output(stack_type& p_value, typename T::value_type*& r_value)
    {
        if (p_value . value_ptr == nil)
            r_value = nil;
        else
            T::assign(*r_value, p_value . value);
    }
    
    static bool need_layout()
    {
        return true;
    }
    
    static bool is_set(stack_type p_value)
    {
        return p_value . value_ptr != nil;
    }
};

template<typename T> void GetParagraphPropOfCharChunk(OXTExecContext& ctxt, OXTField *p_field, uint32_t p_part_id, findex_t si, findex_t ei, void (OXTParagraph::*p_getter)(OXTExecContext& ctxt, typename T::return_type&), bool& r_mixed, typename T::return_type& r_value)
{
    OXTParagraph *t_paragraph;
    t_paragraph = p_field -> resolveparagraphs(p_part_id);

    findex_t t_line_index;
    OXTParagraph *sptr = p_field -> indextoparagraph(t_paragraph, si, ei, &t_line_index);

    typename T::stack_type t_value;

    T::init(t_value);
    T::getter(ctxt, sptr, p_getter, t_value);
    if (ctxt . HasError())
        return;

    do
    {
        typename T::stack_type t_new_value;
        T::init(t_new_value);
        T::getter(ctxt, sptr, p_getter, t_new_value);
        if (ctxt . HasError())
            return;

        if (!T::equal(t_value, t_new_value))
        {
            r_mixed = true;
            return;
        }

        ei -= sptr->gettextlengthcr();
        sptr = sptr->next();
    }
    while(ei > 0);

    r_mixed = false;
    T::output(t_value, r_value);
}

template<typename T> void GetCharPropOfCharChunk(OXTExecContext& ctxt, OXTField *p_field, uint32_t p_part_id, findex_t si, findex_t ei, void (OXTBlock::*p_getter)(OXTExecContext& ctxt, typename T::return_type&), bool is_effective, typename T::value_type parent_value, bool& r_mixed, typename T::return_type& r_value)
{
    OXTParagraph *t_paragraph;
    t_paragraph = p_field -> resolveparagraphs(p_part_id);
    
    findex_t t_line_index;
    OXTParagraph *sptr = p_field -> indextoparagraph(t_paragraph, si, ei, &t_line_index);
    
    bool t_first;
    t_first = true;
    
    typename T::stack_type t_value;
    typename T::stack_type t_default_value;
    
    T::init(t_value);
    T::init(t_default_value);
    
    if (is_effective)
    {
        T::input(parent_value, t_default_value);
    }
    
    bool t_mixed;
    t_mixed = false;
    
    bool t_first_set;
    t_first_set = false;
    
    do
    {
        OXTBlock *t_firstblock;
        OXTBlock *t_block;
        
        t_firstblock = sptr -> getblocks();
        t_block = sptr -> indextoblock(si, False);
        
        while(t_block->next() != t_firstblock && t_block->GetLength() == 0)
        {
            t_block = t_block->next();
        }
        
        for(;;)
        {
            if (t_first)
            {
                T::getter(ctxt, t_block, p_getter, t_value);
                if (ctxt . HasError())
                    return;
                
                t_first = false;
                
                // If the first value is default, we don't need to compare to future unset values.
                t_first_set = T::is_set(t_value);
            }
            else
            {
                typename T::stack_type t_new_value;
                T::getter(ctxt, t_block, p_getter, t_new_value);
                if (ctxt . HasError())
                    return;
                
                if (T::is_set(t_new_value) != t_first_set)
                {
                    // if one is set and the other is unset, then the result is mixed
                    // unless we are effective, in which case check for equality
                    if (!is_effective)
                        t_mixed = true;
                    else if (t_first_set)
                        t_mixed = !T::equal(t_value, t_default_value);
                    else
                        t_mixed = !T::equal(t_new_value, t_default_value);
                }
                else
                {
                    // if they are both set, then test equality between them
                    t_mixed = !T::equal(t_value, t_new_value);
                }
                
                // otherwise they are both unset, and therefore equal,
                // so leave t_mixed alone and return if the result is 'mixed'
                if (t_mixed)
                {
                    r_mixed = true;
                    return;
                }
            }
        
            // Stop if the next block is the first one - we are the last one
            if (t_block -> next() == t_firstblock)
                break;
            
            // Stop if the next block index will exceed the end index
            if (t_block -> next() -> GetOffset() >= ei)
                break;
            
            t_block = t_block -> next();
        }
        
        ei -= sptr->gettextlengthcr();
        sptr = sptr->next();
    }
    while(ei > 0);
    
    r_mixed = false;
    
    if (t_first_set)
        T::output(t_value, r_value);
    else
        T::output(t_default_value, r_value);
}

template<typename T> void GetArrayCharPropOfCharChunk(OXTExecContext& ctxt, OXTField *p_field, uint32_t p_part_id, findex_t si, findex_t ei, OXTNameRef p_index, void (OXTBlock::*p_getter)(OXTExecContext& ctxt, OXTNameRef index, typename T::return_type&), bool is_effective, typename T::value_type parent_value, bool& r_mixed, typename T::return_type& r_value)
{
    OXTParagraph *t_paragraph;
    t_paragraph = p_field -> resolveparagraphs(p_part_id);
    
    findex_t t_line_index;
    OXTParagraph *sptr = p_field -> indextoparagraph(t_paragraph, si, ei, &t_line_index);
    
    bool t_first;
    t_first = true;
    
    typename T::stack_type t_value;
    typename T::stack_type t_default_value;
    
    T::init(t_value);
    T::init(t_default_value);
    
    if (is_effective)
        T::input(parent_value, t_default_value);
    
    bool t_mixed;
    t_mixed = false;
    
    bool t_first_set;
    t_first_set = false;
    
    do
    {
        OXTBlock *t_firstblock;
        OXTBlock *t_block;
        
        t_firstblock = sptr -> getblocks();
        t_block = sptr -> indextoblock(si, False);
        
        for(;;)
        {
            if (t_first)
            {
                T::getter(ctxt, t_block, p_index, p_getter, t_value);
                if (ctxt . HasError())
                    return;
                
                t_first = false;
                
                // If the first value is default, we don't need to compare to future unset values.
                t_first_set = T::is_set(t_value);
            }
            else
            {
                typename T::stack_type t_new_value;
                T::getter(ctxt, t_block, p_index, p_getter, t_new_value);
                if (ctxt . HasError())
                    return;
                
                if (T::is_set(t_new_value) != t_first_set)
                {
                    // if one is set and the other is unset, then the result is mixed
                    // unless we are effective, in which case check for equality
                    if (!is_effective)
                        t_mixed = true;
                    else if (t_first_set)
                        t_mixed = !T::equal(t_value, t_default_value);
                    else
                        t_mixed = !T::equal(t_new_value, t_default_value);
                }
                else
                {
                    // if they are both set, then test equality between them
                    t_mixed = !T::equal(t_value, t_new_value);
                }
                
                // otherwise they are both unset, and therefore equal,
                // so leave t_mixed alone and return if the result is 'mixed'
                if (t_mixed)
                {
                    r_mixed = true;
                    return;
                }
            }
            
            // Stop if the next block is the first one - we are the last one
            if (t_block -> next() == t_firstblock)
                break;
            
            // Stop if the next block index will exceed the end index
            if (t_block -> next() -> GetOffset() >= ei)
                break;
            
            t_block = t_block -> next();
        }
        
        ei -= sptr->gettextlengthcr();
        sptr = sptr->next();
    }
    while(ei > 0);
    
    r_mixed = false;
    
    if (t_first_set)
        T::output(t_value, r_value);
    else
        T::output(t_default_value, r_value);
}


// SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored
struct OXTFieldLayoutSettings
{
    uint32_t savex;
    uint32_t savey;
    findex_t ssi;
    findex_t sei;
    // OXT-Beyond: where the paragraphs are, in card coords, and how high
    //  they are together (it was an OXTRectangle, too small for a long text)
    int32_t redraw_top;
    int32_t redraw_height;
    bool redraw_field;
    bool text_size_changed;

    bool need_layout;
    bool all;
    OXTField* field;
};

typedef struct OXTFieldLayoutSettings OXTFieldLayoutSettings;

// SN-2014-11-04: [[ Bug 13934 ]] Stores all the needed settings and data and return
//  the first paragraph to be used.
//  This should be called before any change is brought to the field.
OXTParagraph* PrepareLayoutSettings(bool all, OXTField *p_field, uint32_t p_part_id, findex_t &si, findex_t &ei, OXTFieldLayoutSettings &r_layout_settings)
{
    OXTFieldLayoutSettings t_layout_settings;

    t_layout_settings . savex = p_field -> textx;
    t_layout_settings . savey = p_field -> texty;
    t_layout_settings . ssi = 0;
    t_layout_settings . sei = 0;
    t_layout_settings . redraw_top = 0;
    t_layout_settings . redraw_height = 0;
    t_layout_settings . redraw_field = false;
    t_layout_settings . text_size_changed = false;
    t_layout_settings . all = all;
    t_layout_settings . field = p_field;

    OXTParagraph *t_top_paragraph;

    t_top_paragraph = p_field -> resolveparagraphs(p_part_id);

    p_field -> verifyindex(t_top_paragraph, si, false);
    p_field -> verifyindex(t_top_paragraph, ei, true);

    // MW-2013-03-20: [[ Bug 10764 ]] We only need to layout if the paragraphs
    //   are attached to the current card.
    if (p_field -> getopened())
        t_layout_settings . need_layout = t_top_paragraph == p_field -> getparagraphs();
    else
        t_layout_settings . need_layout = false;

    // Get the first paragraph having the indices.
    OXTParagraph* t_pgptr;
    t_pgptr = p_field -> indextoparagraph(t_top_paragraph, si, ei);

    // MW-2008-07-09: [[ Bug 6353 ]] Improvements in 2.9 meant that the field was
    //   more careful about not doing anything if it wasn't the active field.
    //   However, the unselection/reselection code here breaks text input if the
    //   active field sets text properties of another field. Therefore we only
    //   get and then reset the selection if we are the active field.
    if (t_layout_settings . need_layout)
    {
        if (all)
        {
            // Same as this?
            if (OXTField::getactive() == p_field)
            {
                p_field -> selectedmark(False, t_layout_settings . ssi, t_layout_settings . sei, False);
                p_field -> unselect(False, True);
            }
            p_field -> curparagraph = p_field -> focusedparagraph = p_field -> paragraphs;
            p_field -> firstparagraph = p_field -> lastparagraph = NULL;
            p_field -> cury = p_field -> focusedy = p_field -> topmargin;
            p_field -> textx = p_field -> texty = 0;
            //            p_field -> resetparagraphs();
        }
        else
        {
            t_layout_settings . redraw_top = p_field -> getcontenty() + p_field -> paragraphtoy(t_pgptr);
        }
    }

    r_layout_settings = t_layout_settings;
    return t_pgptr;
}

// SN-2014-11-04: [[ Bug 13934 ]] Update the area of the field to redraw,
//  depending on the paragraph settings.
// SN-2014-12-18: [[ Bug 14161 ]] Add a parameter to force the re-layout of a paragraph
void LayoutParagraph(OXTParagraph* p_paragraph, OXTFieldLayoutSettings &x_layout_settings, bool p_force)
{
    // AL-2014-07-14: [[ Bug 12789 ]] Defragging can cause paragraph to need layout, do make sure we relayout
    //  if it did. Otherwise setting properties that avoid relayout can cause crashes.
    // SN-2014-12-18: [[ Bug 14161 ]] The relayout can be forced
    if (p_force || (p_paragraph -> getneedslayout() && !x_layout_settings . all && p_paragraph->getopened()))
    {
        // MW-2012-01-25: [[ ParaStyles ]] Ask the paragraph to reflow itself.
        // AL-2014-09-22: [[ Bug 11817 ]] If we changed the amount of lines of this paragraph
        //  then redraw the whole field.
        // OXT-Beyond: nor is the paragraph alone enough when its height changes,
        //  since what comes after it moves
        OXTField *t_field;
        t_field = x_layout_settings . field;
        int32_t t_old_height, t_new_height;
        int32_t t_old_width;
        t_old_height = p_paragraph -> getheight(t_field -> fixedheight);
        t_old_width = p_paragraph -> getwidth();
        bool t_lines_changed;
        t_lines_changed = p_paragraph -> layout(x_layout_settings . all, true);
        t_new_height = p_paragraph -> getheight(t_field -> fixedheight);
        if (t_lines_changed || t_new_height != t_old_height)
            x_layout_settings . redraw_field = true;

        // OXT-Beyond: and the text of the field is as much higher or lower, and it can
        //  be wider or less wide, which its scrollbars show (inherited from LiveCode;
        //  when all of the field is laid out, FinishLayout() has it counted anew)
        if (!x_layout_settings . all && x_layout_settings . need_layout)
        {
            int32_t t_new_width;
            t_new_width = p_paragraph -> getwidth();
            bool t_was_widest;
            t_was_widest = t_new_width < t_old_width && t_old_width == t_field -> textwidth;
            if (t_new_height != t_old_height || t_new_width > t_field -> textwidth || t_was_widest)
            {
                t_field -> textheight = t_field -> textheight + t_new_height - t_old_height;
                t_field -> textwidth = OXTU_max(t_field -> textwidth, t_new_width);
                if (t_was_widest)
                    t_field -> m_widest_gone = true;
                x_layout_settings . text_size_changed = true;
            }
        }
    }

    // OXT-Beyond: a paragraph that needed no layout counts too, since those
    //  after it are below it
    if (!x_layout_settings . all && x_layout_settings . need_layout)
        x_layout_settings . redraw_height += p_paragraph -> getheight(x_layout_settings . field -> fixedheight);
}

// SN-2014-11-04: [[ Bug 13934 ]] Called once the field has been updated,
//  to ask for the appropriate area of the field to be redrawn.
void FinishLayout(OXTFieldLayoutSettings &x_layout_settings)
{
    if (x_layout_settings . need_layout)
    {
        if (x_layout_settings . all)
        {
            x_layout_settings . field -> Relayout(false, x_layout_settings .savex - x_layout_settings . field -> textx, x_layout_settings . savey - x_layout_settings . field -> texty);
            if (OXTField::getactive() == x_layout_settings . field)
                x_layout_settings . field -> seltext(x_layout_settings . ssi, x_layout_settings . sei, False);
        }
        else
        {
            x_layout_settings . field -> removecursor();
            if (x_layout_settings . text_size_changed)
            {
                // OXT-Beyond: the cursor and the selection are lower or higher now, if this
                //  was above them (inherited from LiveCode)
                x_layout_settings . field -> findfocusedy();
                x_layout_settings . field -> resetscrollbars(False);
            }
        }

        // MW-2011-08-18: [[ Layers ]] Invalidate the dirty rect.
        // AL-2014-09-22: [[ Bug 11817 ]] If we are redrawing, then the dirty rect is the whole rect.
        if (x_layout_settings . all || x_layout_settings . redraw_field)
            x_layout_settings . field -> layer_redrawrect(x_layout_settings . field -> getrect());
        else
            x_layout_settings . field -> layer_redrawlines(x_layout_settings . redraw_top, x_layout_settings . redraw_height);

        if (!x_layout_settings . all)
            x_layout_settings . field -> replacecursor(False, True);
    }
}

// Whether there is memory to change one more paragraph or block. If not, the script is told: the ones
// before it have what was set
static bool has_room_for_another(OXTExecContext& ctxt)
{
    if (OXTMemoryHasRoom())
        return true;
    ctxt . Throw();
    return false;
}

template<typename T> void SetParagraphPropOfCharChunk(OXTExecContext& ctxt, OXTField *p_field, bool all, uint32_t p_part_id, findex_t si, findex_t ei, void (OXTParagraph::*p_setter)(OXTExecContext&, typename T::arg_type), typename T::arg_type p_value)
{
    // AL-2014-09-01: [[ Bug 13316 ]] Setting of line chunk props should cycle through paragraphs
    // SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored.
    OXTScrollMessagesWait t_wait;
    OXTFieldLayoutSettings t_layout_settings;
    OXTParagraph *sptr;

    sptr = PrepareLayoutSettings(all, p_field, p_part_id, si, ei, t_layout_settings);
    
    do
    {
        // AL-2014-09-24: [[ Bug 13529 ] Ensure all necessary cleanups are applied to each paragraph
        //  affected by the property change
        sptr -> defrag();
        
        T::setter(ctxt, sptr, p_setter, p_value);
        
        sptr -> cleanattrs();

        // SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored.
        // SN-2014-12-18: [[ Bug 14161 ]] Forces the re-layout of this paragraph which has been changed
        // SN-2015-01-22: [[ Bug 14428 ]] Ensure that the field is open, before forcing a re-layout
        //  (OXTParagraph::lines is NULL otherwise, and crashes in OXTParagraph::countlines).
        LayoutParagraph(sptr, t_layout_settings, sptr -> getopened());
        
        // OXT-Beyond: a value that is refused, such as a listDepth of 20, ended
        //  this before the paragraph had its layout again. What defrag() had
        //  joined was gone then, and its lines still had it: the engine ended
        //  when it was next looked at (inherited from LiveCode).
        if (ctxt . HasError())
            break;
        
        ei -= sptr->gettextlengthcr();
        sptr = sptr->next();
    }
    while(ei >= 0 && has_room_for_another(ctxt));

    // SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored.
    FinishLayout(t_layout_settings);
}

// SN-28-11-13: Added specific function for the IDE which needs
// to set the property to a char chunk in a given paragraph.
template<typename T> void SetCharPropOfCharChunkOfParagraph(OXTExecContext& ctxt, OXTParagraph *p_paragraph, findex_t si, findex_t ei, void (OXTBlock::*p_setter)(OXTExecContext&, typename T::arg_type), typename T::arg_type p_value)
{
    OXTField *t_field;
    t_field = p_paragraph -> getparent();

    // Sanity check for lengths
    uindex_t t_para_len;
    t_para_len = p_paragraph->gettextlength();
    if (si > 0 && (uindex_t) si > t_para_len)
    {
        si = ei = t_para_len;
    }
    else if (ei > 0 && (uindex_t) ei > t_para_len)
    {
        ei = t_para_len;
    }
    
    bool t_blocks_changed;
    t_blocks_changed = false;

    p_paragraph -> defrag();
    OXTBlock *bptr = p_paragraph -> indextoblock(si, False);
    findex_t t_block_index, t_block_length;
    do
    {
        bptr->GetRange(t_block_index, t_block_length);
        if (t_block_index < si)
        {
            OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
            bptr->append(tbptr);
            bptr->SetRange(t_block_index, si - t_block_index);
            tbptr->SetRange(si, t_block_length - (si - t_block_index));
            bptr = bptr->next();
            bptr->GetRange(t_block_index, t_block_length);
            t_blocks_changed = true;
        }
        else
            bptr->close();
        if (t_block_index + t_block_length > ei)
        {
            OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
            // MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
            //   fontref so it can compute its.
            if (p_paragraph -> getopened())
                tbptr->open(t_field -> getfontref());
            bptr->append(tbptr);
            bptr->SetRange(t_block_index, ei - t_block_index);
            tbptr->SetRange(ei, t_block_length - ei + t_block_index);
            t_blocks_changed = true;
        }

        T::setter(ctxt, bptr, p_setter, p_value);

        // MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
        //   fontref so it can compute its.
        if (p_paragraph -> getopened())
            bptr->open(t_field -> getfontref());

        bptr = bptr->next();
    }
    while (t_block_index + t_block_length < ei && has_room_for_another(ctxt));

    if (t_blocks_changed)
        p_paragraph -> setDirty();

    if (T::need_layout() || t_blocks_changed)
        p_paragraph -> layoutchanged();
}

template<typename T> void SetCharPropOfCharChunk(OXTExecContext& ctxt, OXTField *p_field, bool all, uint32_t p_part_id, findex_t si, findex_t ei, void (OXTBlock::*p_setter)(OXTExecContext&, typename T::arg_type), typename T::arg_type p_value)
{
    if (p_field -> getflag(F_SHARED_TEXT))
        p_part_id = 0;

    // SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored.
    OXTScrollMessagesWait t_wait;
    OXTFieldLayoutSettings t_layout_settings;
    OXTParagraph *pgptr;

    pgptr = PrepareLayoutSettings(all, p_field, p_part_id, si, ei, t_layout_settings);

    OXTParagraph *t_first_pgptr;
    t_first_pgptr = pgptr;
    
    do
    {
        findex_t t_pg_length = pgptr->gettextlengthcr();
        if (si < t_pg_length)
        {
            pgptr->setparent(p_field);

            // OXTParagraph scope
            {
                findex_t t_ei;
                t_ei = OXTU_min(ei, pgptr -> gettextlength());
                bool t_blocks_changed;
                bool t_need_layout;
                t_blocks_changed = false;

                pgptr -> defrag();
                OXTBlock *bptr = pgptr -> indextoblock(si, False);
                findex_t t_block_index, t_block_length;
                do
                {
                    bptr->GetRange(t_block_index, t_block_length);
                    if (t_block_index < si)
                    {
                        OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
                        bptr->append(tbptr);
                        bptr->SetRange(t_block_index, si - t_block_index);
                        tbptr->SetRange(si, t_block_length - (si - t_block_index));
                        bptr = bptr->next();
                        bptr->GetRange(t_block_index, t_block_length);
                        t_blocks_changed = true;
                    }
                    else
                        bptr->close();
                    if (t_block_index + t_block_length > t_ei)
                    {
                        OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
                        // MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
                        //   fontref so it can compute its.
                        if (pgptr -> getopened())
                            tbptr->open(pgptr -> getparent() -> getfontref());
                        bptr->append(tbptr);
                        bptr->SetRange(t_block_index, t_ei - t_block_index);
                        tbptr->SetRange(t_ei, t_block_length - t_ei + t_block_index);
                        t_blocks_changed = true;
                    }
                    
                    T::setter(ctxt, bptr, p_setter, p_value);
                    
                    // AL-2014-09-23 [[ Bug 13509 ]] Delete the atts struct if this block has no atts
                    bptr -> cleanatts();
                    
                    // MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
                    //   fontref so it can compute its.
                    if (pgptr -> getopened())
                        bptr->open(pgptr -> getparent() -> getfontref());
                    bptr = bptr->next();
                }
                while (t_block_index + t_block_length < (t_pg_length-1) // Length of paragraph without CR
                       && t_block_index + t_block_length < t_ei
                       && has_room_for_another(ctxt));

                // avoid relayout for certain block attributes
                t_need_layout = T::need_layout();
                
                // MP-2013-09-02: [[ FasterField ]] If attributes on existing blocks needing layout changed,
                //   or the blocks themselves changed, we need layout.
                if (t_blocks_changed)
                    pgptr -> setDirty();
                
                if (t_need_layout || t_blocks_changed)
                    pgptr -> layoutchanged();
            }
            // end of OXTParagraph scope

            // SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored.
            // SN-2014-12-18: [[ Bug 14161 ]] Add a parameter to force the re-layout of a paragraph
            LayoutParagraph(pgptr, t_layout_settings, false);
        }

        si = OXTU_max(0, si - t_pg_length);
        ei -= t_pg_length;
        pgptr = pgptr->next();

        // MW-2013-08-27: [[ Bug 11129 ]] If we reach the end of the paragraphs
        //   then set ei to 0 as we are done.
        if (pgptr == t_first_pgptr)
            ei = 0;

        // Stop in case of an error
        if (ctxt . HasError() || (ei > 0 && !has_room_for_another(ctxt)))
            ei = 0;
    }
    while(ei > 0);

    // SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored.
    FinishLayout(t_layout_settings);
}

template<typename T> void SetArrayCharPropOfCharChunk(OXTExecContext& ctxt, OXTField *p_field, bool all, uint32_t p_part_id, findex_t si, findex_t ei, OXTNameRef p_index, void (OXTBlock::*p_setter)(OXTExecContext&, OXTNameRef, typename T::arg_type), typename T::arg_type p_value)
{
    if (p_field -> getflag(F_SHARED_TEXT))
        p_part_id = 0;

    // SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored.
    OXTScrollMessagesWait t_wait;
    OXTFieldLayoutSettings t_layout_settings;
    OXTParagraph *pgptr;

    pgptr = PrepareLayoutSettings(all, p_field, p_part_id, si, ei, t_layout_settings);
    
    OXTParagraph *t_first_pgptr;
    t_first_pgptr = pgptr;
    
    do
    {
        findex_t t_pg_length = pgptr->gettextlengthcr();
        if (si < t_pg_length)
        {
            pgptr->setparent(p_field);
            
            // OXTParagraph scope
            {
                findex_t t_ei;
                t_ei = OXTU_min(ei, pgptr -> gettextlength());
                bool t_blocks_changed;
                bool t_need_layout;
                t_blocks_changed = false;
                
                pgptr -> defrag();
                OXTBlock *bptr = pgptr -> indextoblock(si, False);
                findex_t t_block_index, t_block_length;
                do
                {
                    bptr->GetRange(t_block_index, t_block_length);
                    if (t_block_index < si)
                    {
                        OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
                        bptr->append(tbptr);
                        bptr->SetRange(t_block_index, si - t_block_index);
                        tbptr->SetRange(si, t_block_length - (si - t_block_index));
                        bptr = bptr->next();
                        bptr->GetRange(t_block_index, t_block_length);
                        t_blocks_changed = true;
                    }
                    else
                        bptr->close();
                    if (t_block_index + t_block_length > t_ei)
                    {
                        OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
                        // MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
                        //   fontref so it can compute its.
                        if (pgptr -> getopened())
                            tbptr->open(pgptr -> getparent() -> getfontref());
                        bptr->append(tbptr);
                        bptr->SetRange(t_block_index, t_ei - t_block_index);
                        tbptr->SetRange(t_ei, t_block_length - t_ei + t_block_index);
                        t_blocks_changed = true;
                    }
                    
                    T::setter(ctxt, bptr, p_index, p_setter, p_value);
                    
                    // AL-2014-09-23 [[ Bug 13509 ]] Delete the atts struct if this block has no atts
                    bptr -> cleanatts();
                    
                    // MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
                    //   fontref so it can compute its.
                    if (pgptr -> getopened())
                        bptr->open(pgptr -> getparent() -> getfontref());
                    bptr = bptr->next();
                }
                while (t_block_index + t_block_length < (t_pg_length-1) // Length of paragraph without CR
                       && t_block_index + t_block_length < t_ei
                       && has_room_for_another(ctxt));
                
                // avoid relayout for certain block attributes
                t_need_layout = T::need_layout();
                
                // MP-2013-09-02: [[ FasterField ]] If attributes on existing blocks needing layout changed,
                //   or the blocks themselves changed, we need layout.
                if (t_blocks_changed)
                    pgptr -> setDirty();
                
                if (t_need_layout || t_blocks_changed)
                    pgptr -> layoutchanged();
            }
            // end of OXTParagraph scope

            // SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored.
            // SN-2014-12-18: [[ Bug 14161 ]] Add a parameter to force the re-layout of a paragraph
            LayoutParagraph(pgptr, t_layout_settings, false);
        }
        
        si = OXTU_max(0, si - t_pg_length);
        ei -= t_pg_length;
        pgptr = pgptr->next();
        
        // MW-2013-08-27: [[ Bug 11129 ]] If we reach the end of the paragraphs
        //   then set ei to 0 as we are done.
        if (pgptr == t_first_pgptr)
            ei = 0;
        
        // Stop in case of an error
        if (ctxt . HasError() || (ei > 0 && !has_room_for_another(ctxt)))
            ei = 0;
    }
    while(ei > 0);

    // SN-2014-11-04: [[ Bug 13934 ]] Laying out a field refactored.
    FinishLayout(t_layout_settings);
}

//////////

template<typename T, int Min, int Max> static void setparagraphattr_int(OXTParagraphAttrs*& attrs, uint32_t p_flag, size_t p_field_offset, T *p_value)
{
    if (p_value == nil)
    {
        if (attrs != nil)
        {
            ((T *)((char *)attrs + p_field_offset))[0] = 0;
            attrs -> flags &= ~p_flag;
        }
    }
    else
    {
        T t_clamped_field;
        t_clamped_field = OXTMin(OXTMax((int)*p_value, Min), Max);

        if (attrs == nil)
            attrs = new (nothrow) OXTParagraphAttrs;

        attrs -> flags |= p_flag;
        ((T *)((char *)attrs + p_field_offset))[0] = t_clamped_field;
    }
}

// AL-2014-09-30: [[ Bug 13559 ]] Make sure these functions use the correct type for the template
//  otherwise dereferencing and setting can overwrite other parapraph attrs.
static void setparagraphattr_uint8(OXTParagraphAttrs*& attrs, uint32_t p_flag, size_t p_field_offset, uinteger_t *p_value)
{
    setparagraphattr_int<uint8_t, 0, 255>(attrs, p_flag, p_field_offset, (uint8_t *)p_value);
}

static void setparagraphattr_int16(OXTParagraphAttrs*& attrs, uint32_t p_flag, size_t p_field_offset, integer_t *p_value)
{
    setparagraphattr_int<int16_t, INT16_MIN, INT16_MAX>(attrs, p_flag, p_field_offset, (int16_t *)p_value);
}

static void setparagraphattr_uint16(OXTParagraphAttrs*& attrs, uint32_t p_flag, size_t p_field_offset, uinteger_t *p_value)
{
    setparagraphattr_int<uint16_t, 0, UINT16_MAX>(attrs, p_flag, p_field_offset, (uint16_t *)p_value);
}

static void setparagraphattr_color(OXTParagraphAttrs*& attrs, uint32_t p_flag, size_t p_field_offset, const OXTInterfaceNamedColor& p_color)
{
    OXTColor t_color;
    if (p_color . name != nil) // name no null: must interpret the string
    {
        if (OXTStringIsEmpty(p_color . name)) // Empty color name: no color set
        {
            if (attrs != nil)
            {
                ((uint32_t *)((char *)attrs + p_field_offset))[0] = 0;
                attrs -> flags &= ~p_flag;
            }
            return;
        }

        OXTscreen -> parsecolor(p_color . name, t_color, nil);
    }
    else // name null: must interpret the OXTColor
        t_color = p_color . color;

    if (attrs == nil)
        attrs = new (nothrow) OXTParagraphAttrs;

    attrs -> flags |= p_flag;
    ((uint32_t *)((char *)attrs + p_field_offset))[0] = OXTColorGetPixel(t_color);
}

static void setparagraphattr_bool(OXTParagraphAttrs*& attrs, uint32_t p_flag, bool *p_value, bool &r_new_value)
{
    if (p_value == nil)
    {
        if (attrs != nil)
        {
            r_new_value = false;
            attrs -> flags &= ~p_flag;
        }
    }
    else
    {
        if (attrs == nil)
            attrs = new (nothrow) OXTParagraphAttrs;

        attrs -> flags |= p_flag;
        r_new_value = *p_value;
    }
}

//////////

void OXTField::GetTextAlignOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, intenum_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<intenum_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetTextAlign, r_mixed, r_value);
}

void OXTField::GetEffectiveTextAlignOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, intenum_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<intenum_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveTextAlign, r_mixed, r_value);
}

void OXTField::SetTextAlignOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, intenum_t* value)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<intenum_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetTextAlign, value);
}

void OXTField::GetTextSizeOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value)
{
    // OXT-Beyond: in a HyperCard stack, text with no size of its own gives
    //   the field's (OXTObject::GetTextHeight)
    if (ctxt . IsHyperTalkCompatible())
    {
        uinteger_t t_size;
        GetEffectiveTextSizeOfCharChunk(ctxt, p_part_id, si, ei, r_mixed, t_size);
        if (!r_mixed)
            *r_value = t_size;
        return;
    }
    GetCharPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetTextSize, false, 0, r_mixed, r_value);
}

void OXTField::GetEffectiveTextSizeOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value)
{
    uinteger_t t_size = 0;
    uinteger_t *t_size_ptr = &t_size;
    GetCharPropOfCharChunk<OptionalFieldPropType<PodFieldPropType<uinteger_t> > >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetTextSize, false, 0, r_mixed, t_size_ptr);

    if (r_mixed)
        return;

    if (t_size_ptr == nil)
        GetEffectiveTextSize(ctxt, r_value);
    else
        r_value = t_size;
}

void OXTField::SetTextSizeOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t* p_value)
{
    SetCharPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTBlock::SetTextSize, p_value);
}

void OXTField::GetTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value)
{
    if (exportastext(p_part_id, p_start, p_finish, r_value))
        return;

    ctxt . Throw();
}

void OXTField::SetTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef value)
{
    if (settextindex(p_part_id, p_start, p_finish, value, false) != ES_NORMAL)
        ctxt . Throw();
}

void OXTField::GetUnicodeTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTDataRef& r_value)
{
    OXTAutoStringRef t_value;
    if (exportastext(p_part_id, p_start, p_finish, &t_value) &&
        OXTStringEncode(*t_value, kOXTStringEncodingUTF16, false, r_value))
        return;

    ctxt . Throw();
}

void OXTField::SetUnicodeTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTDataRef r_value)
{
    OXTAutoStringRef t_string;
	if (OXTStringDecode(r_value, kOXTStringEncodingUTF16, false, &t_string) &&
		settextindex(p_part_id, p_start, p_finish, *t_string, false))
		return;
	
	ctxt . Throw();
}

void OXTField::GetPlainTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value)
{
    if (exportasplaintext(p_part_id, p_start, p_finish, r_value))
        return;

    ctxt . Throw();
}

void OXTField::GetUnicodePlainTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTDataRef& r_value)
{
    OXTAutoStringRef t_text;
    GetPlainTextOfCharChunk(ctxt, p_part_id, p_start, p_finish, &t_text);
    if (!ctxt . HasError() &&
        OXTStringEncode(*t_text, kOXTStringEncodingUTF16, false, r_value))
        return;

    ctxt . Throw();
}

void OXTField::GetFormattedTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value)
{
    if (exportasformattedtext(p_part_id, p_start, p_finish, r_value))
        return;

    ctxt . Throw();
}

void OXTField::GetUnicodeFormattedTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTDataRef& r_value)
{
    OXTAutoStringRef t_string;
    if (exportasformattedtext(p_part_id, p_start, p_finish, &t_string)
            && OXTStringEncode(*t_string, kOXTStringEncodingUTF16, false, r_value))
        return;

    ctxt . Throw();
}

void OXTField::GetRtfTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value)
{
    if (exportasrtftext(p_part_id, p_start, p_finish, r_value))
        return;

    ctxt . Throw();
}

// As setimportedparagraphs (fieldh.cpp), for a part of the text
void OXTField::setimportedparagraphsofchunk(OXTExecContext& ctxt, OXTParagraph *p_paragraphs, uint32_t p_part_id, int32_t p_start, int32_t p_finish)
{
    if (p_paragraphs == nil || !setparagraphs(p_paragraphs, p_part_id, p_start, p_finish))
        ctxt . Throw();
    state &= ~CS_NO_FILE;
}

void OXTField::SetRtfTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef value)
{
    state |= CS_NO_FILE; // prevent interactions while downloading images

    setimportedparagraphsofchunk(ctxt, rtftoparagraphs(value), p_part_id, p_start, p_finish);
}

// OXT-Beyond: the markdownText of a chunk, from HyperXTalk (Emily-Elizabeth
//   Howard, commit 6d114085), called from OXTChunk::getsetmarkdowntext
void OXTField::GetMarkdownTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value)
{
    if (exportasmarkdowntext(p_part_id, p_start, p_finish, r_value))
        return;

    ctxt . Throw();
}

void OXTField::SetMarkdownTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef p_value)
{
    state |= CS_NO_FILE;
    setimportedparagraphsofchunk(ctxt, importmarkdowntext(p_value), p_part_id, p_start, p_finish);
}

void OXTField::GetHtmlTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTValueRef& r_value)
{
    if (exportashtmltext(p_part_id, p_start, p_finish, false, (OXTDataRef&)r_value))
        return;

    ctxt . Throw();
}

void OXTField::GetEffectiveHtmlTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTValueRef& r_value)
{
    if (exportashtmltext(p_part_id, p_start, p_finish, true, (OXTDataRef&)r_value))
        return;

    ctxt . Throw();
}

void OXTField::SetHtmlTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTValueRef value)
{
    if (state & CS_NO_FILE)
    {
        ctxt . SetTheResultToStaticCString("can't set HTMLtext while images are loading");
        return;
    }
    state |= CS_NO_FILE; // prevent interactions while downloading images
    // MW-2012-03-08: [[ FieldImport ]] Use the new htmlText importer.
    setimportedparagraphsofchunk(ctxt, importhtmltext(value), p_part_id, p_start, p_finish);
}

void OXTField::GetStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef& r_value)
{
    if (exportasstyledtext(p_part_id, p_start, p_finish, false, false, r_value))
        return;

    ctxt . Throw();
}

void OXTField::GetEffectiveStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef& r_value)
{
    if (exportasstyledtext(p_part_id, p_start, p_finish, false, true, r_value))
        return;

    ctxt . Throw();
}

void OXTField::SetStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef value)
{
    state |= CS_NO_FILE; // prevent interactions while downloading images
    OXTParagraph *t_paragraphs;
    if (styledtexttoparagraphs(value, t_paragraphs) && t_paragraphs == nil)
        t_paragraphs = texttoparagraphs(kOXTEmptyString);

    setimportedparagraphsofchunk(ctxt, t_paragraphs, p_part_id, p_start, p_finish);
}

void OXTField::GetFormattedStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef& r_value)
{
    if (exportasstyledtext(p_part_id, p_start, p_finish, true, false, r_value))
        return;

    ctxt . Throw();
}

void OXTField::GetEffectiveFormattedStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef& r_value)
{
    if (exportasstyledtext(p_part_id, p_start, p_finish, true, true, r_value))
        return;

    ctxt . Throw();
}


//////////

// AL-2014-05-27: [[ Bug 12511 ]] charIndex is a char chunk property
void OXTField::GetCharIndexOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t& r_value)
{
    findex_t t_char_index = si;
    unresolvechars(p_part_id, t_char_index, t_char_index);

    r_value = t_char_index + 1;
}

void OXTField::GetLineIndexOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t& r_value)
{
    findex_t t_value;
    findex_t t_si = si;
    findex_t t_ei = ei;
    indextoparagraph(resolveparagraphs(p_part_id), t_si, t_ei, &t_value);
    r_value = t_value;
}

// OXT-Beyond: the paragraph in which a chunk begins, for the place that it has
//   on the card. nil if it has none: the field is not open, or it has a text of
//   its own on each card and this one is of a card that is not shown. Only the
//   shown one is laid out in lines. What a script gets is the same for both.
static OXTParagraph *OXTFieldParagraphWithLines(OXTField *p_field, uint32_t p_part_id, int32_t& x_si, int32_t& x_ei)
{
    if (p_field -> getopened() == 0)
        return nil;
    OXTParagraph *t_paragraph;
    t_paragraph = p_field -> indextoparagraph(p_field -> resolveparagraphs(p_part_id), x_si, x_ei, nil);
    if (t_paragraph -> getlines() == nil)
        return nil;
    return t_paragraph;
}

void OXTField::GetFormattedTopOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value)
{
    OXTParagraph *sptr = OXTFieldParagraphWithLines(this, p_part_id, si, ei);
    if (sptr != nil)
    {
        coord_t x, y;
        sptr -> indextoloc(si, fixedheight, x, y);
        r_value = OXTRealToInteger<integer_t>(getcontenty() + paragraphtoy(sptr) + y);
    }
    else
        r_value = 0;
}

// OXT-Beyond: the y, in card coordinates, of the baseline of the first line of
//   the chunk: the line its text sits on, as drawn (OXTParagraph::indextobaseline).
//   Asked for by neville (openxtalk.org p=27108): a script that lines text up
//   with other objects needs the baseline, which differs by platform because
//   each platform's fonts report different ascents. 0 for a field that is not
//   open, as the formattedTop gives.
void OXTField::GetFormattedBaselineOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value)
{
    OXTParagraph *sptr = OXTFieldParagraphWithLines(this, p_part_id, si, ei);
    if (sptr != nil)
    {
        coord_t t_baseline;
        t_baseline = sptr -> indextobaseline(si, fixedheight, fixeda);
        r_value = OXTRealToInteger<integer_t>(ceilf(getcontenty() + paragraphtoy(sptr) + t_baseline));
    }
    else
        r_value = 0;
}

void OXTField::GetFormattedLeftOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value)
{
    // MW-2005-07-16: [[Bug 2938]] We must check to see if the field is open, if not we cannot do this.
    if (opened)
    {
        OXTParagraph *pgptr = resolveparagraphs(p_part_id);
        OXTParagraph *sptr = indextoparagraph(pgptr, si, ei, nil);
        coord_t minx, maxx;

        // MW-2008-07-08: [[ Bug 6331 ]] the formattedWidth can return gibberish for empty lines.
        //   This is because minx/maxx are uninitialized and it seems that they have to be for
        //   calls to getxextents() to make sense.
        minx = HUGE_VAL;
        maxx = -HUGE_VAL;

        do
        {
            // AL-2014-10-31: [[ Bug 13897 ]] Pass in correct values to getextents
            sptr->getxextents(si, ei, minx, maxx);
            sptr = sptr->next();
        }
        while (ei > 0 && sptr != pgptr);

        // MW-2008-07-08: [[ Bug 6331 ]] the formattedWidth can return gibberish for empty lines.
        //   If minx > maxx then just assume both are 0.
        if (minx > maxx)
            minx = 0;
        
        // AL-2014-10-28: [[ Bug 13829 ]] The formattedLeft should be floorf'd to give the correct integer value.
        r_value = OXTRealToInteger<integer_t>(floorf(getcontentx() + minx));
    }
    else
        r_value = 0;
}

void OXTField::GetFormattedWidthOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value)
{
    if (opened)
    {
        OXTParagraph *pgptr = resolveparagraphs(p_part_id);
        OXTParagraph *sptr = indextoparagraph(pgptr, si, ei, nil);
        coord_t minx, maxx;

        // MW-2008-07-08: [[ Bug 6331 ]] the formattedWidth can return gibberish for empty lines.
        //   This is because minx/maxx are uninitialized and it seems that they have to be for
        //   calls to getxextents() to make sense.
        minx = HUGE_VAL;
        maxx = -HUGE_VAL;

        do
        {
            sptr->getxextents(si, ei, minx, maxx);
            sptr = sptr->next();
        }
        while (ei > 0 && sptr != pgptr);

        // MW-2008-07-08: [[ Bug 6331 ]] the formattedWidth can return gibberish for empty lines.
        //   If minx > maxx then just assume both are 0.
        if (minx > maxx)
            minx = maxx = 0;

        // AL-2014-10-28: [[ Bug 13829 ]] The formattedWidth should be ceilf'd to give the correct integer value.
        r_value = OXTRealToInteger<integer_t>(ceilf(maxx - minx));
    }
    else
        r_value = 0;
}

void OXTField::GetFormattedHeightOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value)
{
    // MW-2005-07-16: [[Bug 2938]] We must check to see if the field is open, if not we cannot do this.
    OXTParagraph *sptr = OXTFieldParagraphWithLines(this, p_part_id, si, ei);
    if (sptr != nil)
    {
        coord_t x, y;
        OXTParagraph *pgptr = resolveparagraphs(p_part_id);
        sptr->indextoloc(si, fixedheight, x, y);
        int4 maxy = 0;
        do
        {
            // FG-2014-12-03: [[ Bug 11688 ]] The margins get counted twice...
            //if (maxy != 0)
            //    maxy += sptr -> prev() -> computebottommargin() + sptr -> computetopmargin();
            maxy += sptr->getyextent(ei, fixedheight);
            ei -= sptr->gettextlengthcr();
            sptr = sptr->next();
        }
        while (ei > 0 && sptr != pgptr);

        r_value = OXTRealToInteger<integer_t>(maxy - y);
    }
    else
        r_value = 0;
}

void OXTField::GetFormattedRectOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTRectangle32& r_value)
{
    // MW-2005-07-16: [[Bug 2938]] We must check to see if the field is open, if not we cannot do this.
    OXTParagraph *sptr = OXTFieldParagraphWithLines(this, p_part_id, si, ei);
    if (sptr != nil)
    {
        coord_t x, y;
        OXTParagraph *pgptr = resolveparagraphs(p_part_id);
        sptr->indextoloc(si, fixedheight, x, y);
        // MW-2012-01-25: [[ FieldMetrics ]] Compute the yoffset in card-coords.
        coord_t yoffset = getcontenty() + paragraphtoy(sptr);
        coord_t minx, maxx;
        coord_t maxy = y;
        minx = FLT_MAX;
        maxx = FLT_MIN;
        do
        {
            // MW-2012-01-25: [[ FieldMetrics ]] Increment the y-extent by the height of the
            //   paragraph up to ei.
            maxy += sptr->getyextent(ei, fixedheight);
            sptr->getxextents(si, ei, minx, maxx);
            sptr = sptr->next();
        }
        while (ei > 0 && sptr != pgptr);

        /* Make sure minx is sensible if it is not set in getxextents() and there is only one
         * line. */
        if (minx > maxx)
            minx = maxx;
        
        // MW-2012-01-25: [[ FieldMetrics ]] Make sure the rect we return is in card coords.
        r_value . height = OXTRealToInteger<int32_t>(maxy - 2*y);
        r_value . width = OXTRealToInteger<int32_t>(ceilf(maxx - minx));
        r_value . x = OXTRealToInteger<int32_t>(floorf(minx) + getcontentx());
        r_value . y = OXTRealToInteger<int32_t>(y + yoffset);
    }
    else
        r_value = OXTRectangle32{};
}


//////////

void OXTField::GetLinkTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef& r_value)
{
    bool t_mixed;
    GetCharPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, p_part_id, si, si, &OXTBlock::GetLinkText, false, (OXTStringRef)nil, t_mixed, r_value);
}

void OXTField::SetLinkTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef value)
{
    SetCharPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, false, p_part_id, si, ei, &OXTBlock::SetLinktext, value);
}

void OXTField::GetMetadataOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef& r_value)
{
    bool t_mixed;
    OXTAutoStringRef t_metadata;
    GetParagraphPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetMetadata, t_mixed, &t_metadata);

    if (*t_metadata == nil)
        r_value = OXTValueRetain(kOXTEmptyString);
    else
        r_value = OXTValueRetain(*t_metadata);
}

void OXTField::SetMetadataOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef value)
{
    SetParagraphPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, false, p_part_id, si, ei, &OXTParagraph::SetMetadata, value);
}

void OXTField::GetMetadataOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef& r_value)
{
    bool t_mixed;
    GetCharPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, p_part_id, si, si, &OXTBlock::GetMetadata, false, (OXTStringRef)nil, t_mixed, r_value);
}

void OXTField::SetMetadataOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef value)
{
    SetCharPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, false, p_part_id, si, ei, &OXTBlock::SetMetadata, value);
}

void OXTField::GetImageSourceOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef& r_value)
{
    bool t_mixed;
    GetCharPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, p_part_id, si, si, &OXTBlock::GetImageSource, false, (OXTStringRef)nil, t_mixed, r_value);
}

void OXTField::SetImageSourceOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef value)
{
    if (si == ei)
        return;

    SetCharPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, true, p_part_id, si, ei, &OXTBlock::SetImageSource, value);
}

void OXTField::GetVisitedOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_value)
{
    bool t_mixed;
    GetCharPropOfCharChunk< PodFieldPropType<bool> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetVisited, false, false, t_mixed, r_value);
}

// PM-2015-07-06: [[ Bug 15577 ]] Allow setting of the "visited" property of a block
void OXTField::SetVisitedOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool p_value)
{
    SetCharPropOfCharChunk< PodFieldPropType<bool> >(ctxt, this, false, p_part_id, si, ei, &OXTBlock::SetVisited,p_value);
}

void OXTField::GetEncodingOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, intenum_t& r_encoding)
{
    OXTAutoStringRef t_value;
    if (!exportastext(p_part_id, p_start, p_finish, &t_value))
    {
        ctxt.Throw();
        return;
    }
     
    if (OXTStringCanBeNative(*t_value))
    {
        r_encoding = 0;
    }
    else
    {
        r_encoding = 1;
    }
}

void OXTField::GetFlaggedOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value)
{
    GetCharPropOfCharChunk< PodFieldPropType<bool> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetFlagged, false, false, r_mixed, r_value);
}

void OXTField::SetFlaggedOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool value)
{
    SetCharPropOfCharChunk< PodFieldPropType<bool> >(ctxt, this, false, p_part_id, si, ei, &OXTBlock::SetFlagged, value);
}

void OXTField::GetFlaggedRangesOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTInterfaceFieldRanges& r_value)
{
    // OXT-Beyond: the ranges are counted in chars from the first one of the
    //   chunk, as in LiveCode 6. Since LiveCode 7 they were too small by the
    //   chars before the paragraph that the chunk begins in (so "-5,-3"), and
    //   the end of the chunk was not where they ended when it was in a later
    //   paragraph.
    integer_t t_char_offset;
    t_char_offset = countchars(p_part_id, 0, si);

    // The position of the beginning of the current paragraph; si and ei are
    // counted from there below.
    findex_t t_paragraph_offset;
    t_paragraph_offset = si;

    OXTParagraph *pgptr = resolveparagraphs(p_part_id);
    OXTParagraph *sptr = indextoparagraph(pgptr, si, ei, nil);
    t_paragraph_offset -= si;

    OXTAutoArray<OXTInterfaceFieldRange> t_ranges;

    do
    {
        if (si < OXTMin(ei, sptr -> gettextlength()))
        {
            OXTInterfaceFieldRanges t_paragraphRanges;
            // PM-2016-01-08: [[ Bug 16666 ]] Update the offset to be relative to the beginning of the text
            sptr -> getflaggedranges(p_part_id, si, ei, t_paragraph_offset, t_paragraphRanges);

            for (uindex_t i = 0; i < t_paragraphRanges . count; ++i)
            {
                t_paragraphRanges . ranges[i] . start -= t_char_offset;
                t_paragraphRanges . ranges[i] . end -= t_char_offset;
                OXTOrTellScript(t_ranges . Push(t_paragraphRanges . ranges[i]));
            }
            OXTMemoryDeleteArray(t_paragraphRanges . ranges);
        }

        t_paragraph_offset += sptr -> gettextlengthcr();
        ei -= sptr -> gettextlengthcr();
        si = 0;

        sptr = sptr -> next();
    }
    while (ei > 0 && sptr != pgptr);

    t_ranges . Take(r_value . ranges, r_value . count);
}

void OXTField::SetFlaggedRangesOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceFieldRanges& value)
{
    // OXT-Beyond: this is what LiveCode 6 did, and what SetFlaggedRanges does
    //   for a whole field. Since LiveCode 7 it went through the blocks of the
    //   text itself, and counted some positions from the start of the field and
    //   others from that of a paragraph: "1,3" for the first line flagged
    //   characters 2 and 3, for any other line it flagged nothing, and a line
    //   without text was gone round for ever.

    // There is nothing to flag in a chunk that has no characters.
    if (si >= ei)
        return;

    // First ensure the flagged property is false along the whole range.
    SetFlaggedOfCharChunk(ctxt, p_part_id, si, ei, false);

    // The ranges are counted in chars, from the first one of the chunk.
    findex_t t_offset;
    t_offset = countchars(p_part_id, 0, si);

    // All of them will have flagged set to true, as far as they are in the chunk.
    for (uindex_t i = 0; i < value . count && has_room_for_another(ctxt); i++)
    {
        findex_t t_range_start, t_range_end;
        t_range_start = 0;
        t_range_end = INT32_MAX;
        resolvechars(p_part_id, t_range_start, t_range_end, t_offset + value . ranges[i] . start - 1, value . ranges[i] . end - value . ranges[i] . start + 1);

        t_range_start = OXTU_max(si, t_range_start);
        t_range_end = OXTU_min(ei, t_range_end);
        if (t_range_start < t_range_end)
            SetFlaggedOfCharChunk(ctxt, p_part_id, t_range_start, t_range_end, true);
    }
}

//////////
// Paragraph list properties
//////////

void OXTField::GetListStyleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, intenum_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<intenum_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetListStyle, r_mixed, r_value);
}

void OXTField::SetListStyleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, intenum_t value)
{
    SetParagraphPropOfCharChunk< PodFieldPropType<intenum_t> >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetListStyle, value);
}

void OXTField::GetListDepthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetListDepth, r_mixed, r_value);
}

void OXTField::SetListDepthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *value)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetListDepth, value);
}

void OXTField::GetListIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetListIndent, r_mixed, r_value);
}

void OXTField::SetListIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t *value)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetListIndent, value);
}

void OXTField::GetListIndexOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetListIndex, r_mixed, r_value);
}

void OXTField::GetEffectiveListIndexOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<uinteger_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveListIndex, r_mixed, r_value);
}
void OXTField::SetListIndexOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *value)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetListIndex, value);
}

//////////
// Paragraph indent properties
//////////

void OXTField::GetFirstIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetFirstIndent, r_mixed, r_value);
}

void OXTField::GetEffectiveFirstIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<integer_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveFirstIndent, r_mixed, r_value);
}

void OXTField::SetFirstIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t *p_indent)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetFirstIndent, p_indent);
}

void OXTField::GetLeftIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetLeftIndent, r_mixed, r_value);
}

void OXTField::GetEffectiveLeftIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<integer_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveLeftIndent, r_mixed, r_value);
}

void OXTField::SetLeftIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t *p_indent)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetLeftIndent, p_indent);
}

void OXTField::GetRightIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetRightIndent, r_mixed, r_value);
}

void OXTField::GetEffectiveRightIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<integer_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveRightIndent, r_mixed, r_value);
}

void OXTField::SetRightIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t *p_indent)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetRightIndent, p_indent);
}

void OXTField::GetSpaceAboveOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetSpaceAbove, r_mixed, r_value);
}

void OXTField::GetEffectiveSpaceAboveOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<uinteger_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveSpaceAbove, r_mixed, r_value);
}

void OXTField::SetSpaceAboveOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *p_space)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetSpaceAbove, p_space);
}

void OXTField::GetSpaceBelowOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetSpaceBelow, r_mixed, r_value);
}

void OXTField::GetEffectiveSpaceBelowOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<uinteger_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveSpaceBelow, r_mixed, r_value);
}

void OXTField::SetSpaceBelowOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *p_space)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetSpaceBelow, p_space);
}

//////////
// Paragraph tabs Properties
//////////

void OXTField::GetTabStopsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uindex_t& r_count, uinteger_t*& r_values)
{
    vector_t<uinteger_t> t_vector = {};
    GetParagraphPropOfCharChunk< VectorFieldPropType<uinteger_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetTabStops, r_mixed, t_vector);

    // SN-2015-04-22: [[ Bug 15243 ]] Do not use t_vector if the result is mixed
    //  as it will be uninitialised.
    if (!r_mixed)
    {
        r_count = t_vector . count;
        r_values = t_vector . elements;
    }
}

void OXTField::GetEffectiveTabStopsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uindex_t& r_count, uinteger_t*& r_values)
{
    vector_t<uinteger_t> t_vector = {};
    GetParagraphPropOfCharChunk< VectorFieldPropType<uinteger_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveTabStops, r_mixed, t_vector);
    
    // SN-2015-04-22: [[ Bug 15243 ]] Do not use t_vector if the result is mixed
    //  as it will be uninitialised.
    if (!r_mixed)
    {
        r_count = t_vector.count;
        r_values = t_vector.elements;
    }
}

void OXTField::SetTabStopsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uindex_t count, uinteger_t *values)
{
    vector_t<uinteger_t> t_vector = {};
    t_vector . count = count;
    t_vector . elements = values;

    SetParagraphPropOfCharChunk< VectorFieldPropType<uinteger_t > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetTabStops, t_vector);
}

void OXTField::GetTabWidthsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uindex_t& r_count, uinteger_t*& r_values)
{
    vector_t<uinteger_t> t_vector = {};
    GetParagraphPropOfCharChunk< VectorFieldPropType<uinteger_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetTabWidths, r_mixed, t_vector);
    
    // SN-2015-04-22: [[ Bug 15243 ]] Do not use t_vector if the result is mixed
    //  as it will be uninitialised.
    if (!r_mixed)
    {
        r_count = t_vector . count;
        r_values = t_vector . elements;
    }
}

void OXTField::GetEffectiveTabWidthsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uindex_t& r_count, uinteger_t*& r_values)
{
    vector_t<uinteger_t> t_vector = {};
    GetParagraphPropOfCharChunk< VectorFieldPropType<uinteger_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveTabWidths, r_mixed, t_vector);
    
    // SN-2015-04-22: [[ Bug 15243 ]] Do not use t_vector if the result is mixed
    //  as it will be uninitialised.
    if (!r_mixed)
    {
        r_count = t_vector.count;
        r_values = t_vector.elements;
    }
}

void OXTField::SetTabWidthsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uindex_t count, uinteger_t *values)
{
    vector_t<uinteger_t> t_vector = {};
    t_vector . count = count;
    t_vector . elements = values;

    SetParagraphPropOfCharChunk< VectorFieldPropType<uinteger_t> >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetTabWidths, t_vector);
}

void OXTField::GetTabAlignmentsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceFieldTabAlignments &r_values)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<OXTInterfaceFieldTabAlignments> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetTabAlignments, r_mixed, r_values);
}

void OXTField::SetTabAlignmentsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceFieldTabAlignments &p_values)
{
    SetParagraphPropOfCharChunk< PodFieldPropType<OXTInterfaceFieldTabAlignments> >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetTabAlignments, p_values);
}

void OXTField::GetEffectiveTabAlignmentsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceFieldTabAlignments &r_values)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<OXTInterfaceFieldTabAlignments> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveTabAlignments, r_mixed, r_values);
}

//////////
// Paragraph border properties
//////////

void OXTField::GetBorderWidthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetBorderWidth, r_mixed, r_value);
}

void OXTField::GetEffectiveBorderWidthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<uinteger_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveBorderWidth, r_mixed, r_value);
}

void OXTField::SetBorderWidthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *p_width)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetBorderWidth, p_width);
}

//////////
// Paragraph color properties
//////////

void OXTField::GetBackColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetBackColor, r_mixed, r_color);
}

void OXTField::GetEffectiveBackColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveBackColor, r_mixed, r_color);
}

void OXTField::SetBackColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceNamedColor& p_color)
{
    SetParagraphPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, false, p_part_id, si, ei, &OXTParagraph::SetBackColor, p_color);

    // AL-2014-11-18: [[ Bug 14049 ]] Redraw without relayout after changing paragraph color
    OXTObject::Redraw();
}

void OXTField::GetBorderColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetBorderColor, r_mixed, r_color);
}

void OXTField::GetEffectiveBorderColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveBorderColor, r_mixed, r_color);
}

void OXTField::SetBorderColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceNamedColor& p_color)
{
    SetParagraphPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetBorderColor, p_color);
}

//////////
// Paragraph grid properties
//////////

void OXTField::GetHGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<bool> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetHGrid, r_mixed, r_value);
}

void OXTField::GetEffectiveHGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<bool> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveHGrid, r_mixed, r_value);
}

void OXTField::SetHGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool *p_has_hgrid)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<bool> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetHGrid, p_has_hgrid);
}

void OXTField::GetVGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<bool> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetVGrid, r_mixed, r_value);
}

void OXTField::GetEffectiveVGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<bool> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveVGrid, r_mixed, value);
}

void OXTField::SetVGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool *p_has_vgrid)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<bool> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetVGrid, p_has_vgrid);
}

void OXTField::GetDontWrapOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<bool> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetDontWrap, r_mixed, r_value);
}

void OXTField::GetEffectiveDontWrapOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<bool> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveDontWrap, r_mixed, value);
}

void OXTField::SetDontWrapOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool *p_has_dont_wrap)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<bool> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetDontWrap, p_has_dont_wrap);
}

//////////
// Paragraph padding properties
//////////

void OXTField::GetPaddingOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value)
{
    GetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetPadding, r_mixed, r_value);
}

void OXTField::GetEffectivePaddingOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<uinteger_t> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectivePadding, r_mixed, r_value);
}

void OXTField::SetPaddingOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *p_padding)
{
    SetParagraphPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<uinteger_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetPadding, p_padding);
}

//////////
// Paragraph invisible properties
//////////

void OXTField::GetInvisibleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value)
{
    GetParagraphPropOfCharChunk< PodFieldPropType<bool> >(ctxt, this, p_part_id, si, ei, &OXTParagraph::GetEffectiveInvisible, r_mixed, r_value);
}

void OXTField::SetInvisibleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool p_invisible)
{
    SetParagraphPropOfCharChunk< PodFieldPropType<bool> >(ctxt, this, true, p_part_id, si, ei, &OXTParagraph::SetInvisible, p_invisible);
}

//////////
// AB : 2017-06-07 Fix bug 18407
//////////

void OXTField::GetVisibleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value)
{
    GetInvisibleOfLineChunk(ctxt, p_part_id, si, ei, r_mixed, r_value);
    r_value = !r_value;
}
void OXTField::SetVisibleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool p_visible)
{
    SetInvisibleOfLineChunk(ctxt, p_part_id, si, ei, !p_visible);
}

//////////
// Block color properties
//////////

void OXTField::GetForeColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color)
{
    GetCharPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetForeColor, false, r_color, r_mixed, r_color);
}

void OXTField::GetEffectiveForeColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color)
{
    OXTInterfaceNamedColor t_default_color;
    GetEffectiveForeColor(ctxt, t_default_color);
    
    // OXT-Beyond: a run on a colour of its own or its paragraph's has the
    // words drawn on it (OXTBlock::GetEffectiveForeColor); before, its own
    // colour or the field's (OXTBlock::GetForeColor)
    GetCharPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetEffectiveForeColor, true, t_default_color, r_mixed, r_color);

    if (r_mixed)
    {
        OXTInterfaceNamedColorFree(ctxt, t_default_color);
        return;
    }
}

void OXTField::SetForeColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceNamedColor& color)
{
    SetCharPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, false, p_part_id, si, ei, &OXTBlock::SetForeColor, color);
    
    // AL-2014-08-04: [[ Bug 13076 ]] Redraw without relayout after changing block color
    OXTObject::Redraw();
}

void OXTField::GetBackColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color)
{
    GetCharPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetBackColor, false, r_color, r_mixed, r_color);
}

void OXTField::GetEffectiveBackColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color)
{
    OXTInterfaceNamedColor t_default_color;
    GetEffectiveBackColor(ctxt, t_default_color);
    
    GetCharPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetBackColor, true, t_default_color, r_mixed, r_color);

    // (r_color has no value when the colors differ)
    if (r_mixed)
    {
        OXTInterfaceNamedColorFree(ctxt, t_default_color);
        return;
    }
}

void OXTField::SetBackColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceNamedColor& color)
{
    SetCharPropOfCharChunk< PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, false, p_part_id, si, ei, &OXTBlock::SetBackColor, color);
    
    // AL-2014-08-04: [[ Bug 13076 ]] Redraw without relayout after changing block color
    OXTObject::Redraw();
}

//////////
// Block text properties
//////////

void OXTField::GetTextFontOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTStringRef& r_value)
{
    GetCharPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetTextFont, false, (OXTStringRef)nil, r_mixed, r_value);
    // OXT-Beyond: in a HyperCard stack, text with no font of its own gives
    //   the field's (OXTObject::GetTextHeight)
    if (!r_mixed && r_value == nil && !ctxt . HasError() && ctxt . IsHyperTalkCompatible())
        GetEffectiveTextFont(ctxt, r_value);
}

void OXTField::GetEffectiveTextFontOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTStringRef& r_value)
{
    // OXT-Beyond: the chunk's own font where its text has one, else the
    //   field's effective textFont (LiveCode bug 22103). Before, the chunk's
    //   font was read into a local and dropped, so this was always the
    //   field's. Read as GetEffectiveTextSizeOfCharChunk does: not
    //   effective, so "mixed" is answered for exactly the chunks it was
    //   before (a run with a font beside one with none stays mixed).
    OXTAutoStringRef t_value;
    GetCharPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetTextFont, false, (OXTStringRef)nil, r_mixed, &t_value);

    if (r_mixed || ctxt . HasError())
        return;

    if (*t_value != nil)
        r_value = OXTValueRetain(*t_value);
    else
        GetEffectiveTextFont(ctxt, r_value);
}

void OXTField::SetTextFontOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef p_value)
{
    SetCharPropOfCharChunk< PodFieldPropType<OXTStringRef> >(ctxt, this, true, p_part_id, si, ei, &OXTBlock::SetTextFont, p_value);
}

void OXTField::GetTextStyleOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceTextStyle& r_value)
{
    // OXT-Beyond: in a HyperCard stack, text with no style of its own gives
    //   the field's (OXTObject::GetTextHeight)
    if (ctxt . IsHyperTalkCompatible())
    {
        GetEffectiveTextStyleOfCharChunk(ctxt, p_part_id, si, ei, r_mixed, r_value);
        return;
    }
    GetCharPropOfCharChunk< PodFieldPropType<OXTInterfaceTextStyle> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetTextStyle, false, r_value, r_mixed, r_value);
}

void OXTField::GetEffectiveTextStyleOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceTextStyle& r_value)
{
    OXTInterfaceTextStyle t_value;
    GetEffectiveTextStyle(ctxt, t_value);
    GetCharPropOfCharChunk< PodFieldPropType<OXTInterfaceTextStyle> >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetTextStyle, true, t_value, r_mixed, r_value);

    if (r_mixed)
        return;
}

void OXTField::SetTextStyleOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceTextStyle& p_value)
{
    // AL-2014-09-22: [[ Bug 11817 ]] Don't necessarily recompute the whole field when changing text styles
    SetCharPropOfCharChunk< PodFieldPropType<OXTInterfaceTextStyle> >(ctxt, this, false, p_part_id, si, ei, &OXTBlock::SetTextStyle, p_value);
}

void OXTField::GetTextShiftOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value)
{
    GetCharPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetTextShift, false, 0, r_mixed, r_value);
}

void OXTField::GetEffectiveTextShiftOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t& r_value)
{
    integer_t t_value = 0;
    integer_t *t_value_ptr = &t_value;
    GetCharPropOfCharChunk< OptionalFieldPropType<PodFieldPropType<integer_t> > >(ctxt, this, p_part_id, si, ei, &OXTBlock::GetTextShift, true, 0, r_mixed, t_value_ptr);

    if (r_mixed)
        return;

    r_value = t_value;
}

void OXTField::SetTextShiftOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t* p_value)
{
    SetCharPropOfCharChunk< OptionalFieldPropType< PodFieldPropType<integer_t> > >(ctxt, this, true, p_part_id, si, ei, &OXTBlock::SetTextShift, p_value);
}

void OXTField::GetTextStyleElementOfCharChunk(OXTExecContext& ctxt, OXTNameRef p_index, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool*& r_value)
{
    GetArrayCharPropOfCharChunk< OptionalFieldArrayPropType< PodFieldArrayPropType<bool> > >(ctxt, this, p_part_id, si, ei, p_index, &OXTBlock::GetTextStyleElement, false, false, r_mixed, r_value);
}

void OXTField::GetEffectiveTextStyleElementOfCharChunk(OXTExecContext& ctxt, OXTNameRef p_index, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value)
{
    // SN-2015-03-25: [[ Bug 15030 ]] Initialise t_value_ptr to a value, since
    //  it will be dereferenced in OXTBlock::GetTextStyleElement
    bool t_default = false, t_value = false;
    bool *t_value_ptr = &t_value;
    GetTextStyleElement(ctxt, p_index, t_default);
    GetArrayCharPropOfCharChunk< OptionalFieldArrayPropType< PodFieldArrayPropType<bool> > >(ctxt, this, p_part_id, si, ei, p_index, &OXTBlock::GetTextStyleElement, true, t_default, r_mixed, t_value_ptr);
    
    r_value = *t_value_ptr;
}

void OXTField::SetTextStyleElementOfCharChunk(OXTExecContext& ctxt, OXTNameRef p_index, uint32_t p_part_id, int32_t si, int32_t ei, bool *p_value)
{
    bool t_value;
    if (p_value == nil)
        t_value = false;
    else
        t_value = *p_value;
    
    // AL-2014-09-22: [[ Bug 11817 ]] Don't necessarily recompute the whole field when changing text styles
    SetArrayCharPropOfCharChunk< PodFieldArrayPropType<bool> >(ctxt, this, false, p_part_id, si, ei, p_index, &OXTBlock::SetTextStyleElement, t_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTParagraph::GetEncoding(OXTExecContext &ctxt, intenum_t &r_encoding)
{
    if (OXTStringIsNative(*m_text))
        r_encoding = 0; // nativestring
    else
        r_encoding = 1; // unicode
}

void OXTParagraph::GetTextAlign(OXTExecContext& ctxt, intenum_t*& r_value)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_TEXT_ALIGN) == 0)
        r_value = nil;
    else
        // SN-2014-07-28: [[ Bug 12925 ]] The output value needs to be translated as well
        *r_value = gettextalign() << F_ALIGNMENT_SHIFT;
}

void OXTParagraph::GetEffectiveTextAlign(OXTExecContext& ctxt, intenum_t& r_value)
{
    // SN-2014-07-28: [[ Bug 12925 ]] The output value needs to be translated as well
    r_value = gettextalign() << F_ALIGNMENT_SHIFT;
}

void OXTParagraph::SetTextAlign(OXTExecContext& ctxt, intenum_t* p_value)
{
    if (p_value == nil)
    {
        if (attrs != nil)
        {
            attrs -> flags &= ~PA_HAS_TEXT_ALIGN;
            attrs -> text_align = kOXTParagraphTextAlignLeft;
        }
    }
    else
    {
        // The incoming values need to be translated
        intenum_t t_value;
        t_value = *p_value >> F_ALIGNMENT_SHIFT;
        
        if (attrs == nil)
            attrs = new (nothrow) OXTParagraphAttrs;
        attrs -> flags |= PA_HAS_TEXT_ALIGN;
        attrs -> text_align = t_value;
    }
}

void OXTParagraph::GetListStyle(OXTExecContext& ctxt, intenum_t& r_style)
{
    r_style = getliststyle();
}

void OXTParagraph::SetListStyle(OXTExecContext& ctxt, intenum_t p_style)
{
    setliststyle(p_style);
}

void OXTParagraph::GetListDepth(OXTExecContext& ctxt, uinteger_t*& r_depth)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_LIST_STYLE) == 0)
        r_depth = nil;
    else
		// PM-2016-01-19: [[ Bug 16742 ]] Default listDepth should be 1 (to match the LC 6.x behavior)
        *r_depth = getlistdepth() + 1;
}

void OXTParagraph::SetListDepth(OXTExecContext& ctxt, uinteger_t* p_depth)
{
    uinteger_t t_depth;

    // Do not make any changes if they aren't desired
    if (p_depth == nil)
        return;
    
    t_depth = *p_depth;

    if (t_depth < 1 || t_depth > 16)
    {
        ctxt . Throw();
        return;
    }

    if (attrs == nil)
        attrs = new (nothrow) OXTParagraphAttrs;

    if ((attrs -> flags & PA_HAS_LIST_STYLE) == 0)
    {
        attrs -> flags |= PA_HAS_LIST_STYLE;
        attrs -> list_style = kOXTParagraphListStyleDisc;
    }

    attrs -> list_depth = t_depth - 1;
}

void OXTParagraph::GetListIndent(OXTExecContext& ctxt, integer_t*& r_indent)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_LIST_INDENT) == 0)
        r_indent = nil;
    else
        *r_indent = getlistindent();
}

void OXTParagraph::SetListIndent(OXTExecContext& ctxt, integer_t* p_indent)
{
    setparagraphattr_int16(attrs, PA_HAS_LIST_INDENT, offsetof(OXTParagraphAttrs, first_indent), p_indent);

    if (attrs != nil && (attrs -> flags & PA_HAS_LIST_INDENT) != 0)
    {
        attrs -> flags &= ~PA_HAS_FIRST_INDENT;

        if ((attrs -> flags & PA_HAS_LIST_STYLE) == 0)
        {
            attrs -> flags |= PA_HAS_LIST_STYLE;
            attrs -> list_style = kOXTParagraphListStyleDisc;
            attrs -> list_depth = 0;
        }
    }
}

void OXTParagraph::GetListIndex(OXTExecContext& ctxt, uinteger_t*& r_list_index)
{
    if (attrs == nil || !(attrs -> flags & PA_HAS_LIST_INDEX))
        r_list_index = nil;
    else
        *r_list_index = getlistindex();
}

void OXTParagraph::GetEffectiveListIndex(OXTExecContext& ctxt, uinteger_t& r_list_index)
{
    r_list_index = getlistindex();
}

void OXTParagraph::SetListIndex(OXTExecContext& ctxt, uinteger_t *p_list_index)
{
    setparagraphattr_int<uinteger_t, 1, 65535>(attrs, PA_HAS_LIST_INDEX, offsetof(OXTParagraphAttrs, list_index), p_list_index);
}

void OXTParagraph::GetFirstIndent(OXTExecContext& ctxt, integer_t*& r_indent)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_FIRST_INDENT) == 0)
        r_indent = nil;
    else
        *r_indent = getfirstindent();
}

void OXTParagraph::GetEffectiveFirstIndent(OXTExecContext& ctxt, integer_t& r_indent)
{
    r_indent = getfirstindent();
}

void OXTParagraph::SetFirstIndent(OXTExecContext& ctxt, integer_t *p_indent)
{
    setparagraphattr_int16(attrs, PA_HAS_FIRST_INDENT, offsetof(OXTParagraphAttrs, first_indent), p_indent);
}

void OXTParagraph::GetLeftIndent(OXTExecContext& ctxt, integer_t*& r_indent)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_LEFT_INDENT) == 0)
        r_indent = nil;
    else
        *r_indent = getleftindent();
}

void OXTParagraph::GetEffectiveLeftIndent(OXTExecContext& ctxt, integer_t& r_indent)
{
    r_indent = getleftindent();
}

void OXTParagraph::SetLeftIndent(OXTExecContext& ctxt, integer_t *p_indent)
{
    setparagraphattr_int16(attrs, PA_HAS_LEFT_INDENT, offsetof(OXTParagraphAttrs, left_indent), p_indent);
}

void OXTParagraph::GetRightIndent(OXTExecContext& ctxt, integer_t*& r_indent)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_RIGHT_INDENT) == 0)
        r_indent = nil;
    else
        *r_indent = getrightindent();
}

void OXTParagraph::GetEffectiveRightIndent(OXTExecContext& ctxt, integer_t& r_indent)
{
    r_indent = getrightindent();
}

void OXTParagraph::SetRightIndent(OXTExecContext& ctxt, integer_t *p_indent)
{
    setparagraphattr_int16(attrs, PA_HAS_RIGHT_INDENT, offsetof(OXTParagraphAttrs, right_indent), p_indent);
}

void OXTParagraph::GetSpaceAbove(OXTExecContext& ctxt, uinteger_t*& r_space)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_SPACE_ABOVE) == 0)
        r_space = nil;
    else
        *r_space = (uinteger_t)getspaceabove();
}

void OXTParagraph::GetEffectiveSpaceAbove(OXTExecContext& ctxt, uinteger_t& r_space)
{
    r_space = (uinteger_t)getspaceabove();
}

void OXTParagraph::SetSpaceAbove(OXTExecContext& ctxt, uinteger_t *p_space)
{
    setparagraphattr_uint16(attrs, PA_HAS_SPACE_ABOVE, offsetof(OXTParagraphAttrs, space_above), p_space);
}

void OXTParagraph::GetSpaceBelow(OXTExecContext& ctxt, uinteger_t *&r_space)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_SPACE_BELOW) == 0)
        r_space = nil;
    else
        *r_space = (uinteger_t)getspacebelow();
}

void OXTParagraph::GetEffectiveSpaceBelow(OXTExecContext& ctxt, uinteger_t& r_space)
{
    r_space = (uinteger_t)getspacebelow();
}

void OXTParagraph::SetSpaceBelow(OXTExecContext& ctxt, uinteger_t *p_space)
{
    setparagraphattr_uint16(attrs, PA_HAS_SPACE_BELOW, offsetof(OXTParagraphAttrs, space_below), p_space);
}

void OXTParagraph::DoSetTabStops(OXTExecContext &ctxt, bool p_is_relative, const vector_t<uinteger_t>& p_tabs)
{
    uint2 *t_new_tabs = nil;
    uindex_t t_new_count = 0;
    
    OXTInterfaceTabStopsParse(ctxt, p_is_relative, p_tabs . elements, p_tabs . count, t_new_tabs, t_new_count);

    // OXT-Beyond: a paragraph's tab stops are C heap memory (OXTAutoArray made
    //   these), so they are freed with OXTMemoryDeleteArray, not delete.
    if (attrs == nil)
        attrs = new (nothrow) OXTParagraphAttrs;
    else
        OXTMemoryDeleteArray(attrs -> tabs);

    if (t_new_tabs != nil)
    {
        attrs -> tabs = t_new_tabs;
        attrs -> tab_count = t_new_count;
        attrs -> flags |= PA_HAS_TABS;
    }
    else
    {
        attrs -> tabs = nil;
        attrs -> tab_count = 0;
        attrs -> flags &= ~PA_HAS_TABS;
    }
}

void OXTParagraph::DoGetTabStops(OXTExecContext &ctxt, bool p_is_relative, vector_t<uinteger_t>& r_tabs)
{
    uint16_t t_count;
    uint16_t *t_tabs;
    OXTAutoArray<uinteger_t> t_tabs_formatted;
    Boolean t_fixed;

    gettabs(t_tabs, t_count, t_fixed);

    if (p_is_relative)
    {
        uinteger_t t_previous_tab;
        t_previous_tab = 0;

        for (uint16_t i = 0; i < t_count; i++)
        {
            OXTOrTellScript(t_tabs_formatted . Push((uinteger_t)t_tabs[i] - t_previous_tab));
            t_previous_tab = (uinteger_t)t_tabs[i];
        }
    }
    else
    {
        for (uint16_t i = 0; i < t_count; i++)
            OXTOrTellScript(t_tabs_formatted . Push((uinteger_t)t_tabs[i]));
    }

    t_tabs_formatted . Take(r_tabs . elements, r_tabs . count);
}

void OXTParagraph::GetTabStops(OXTExecContext& ctxt, vector_t<uinteger_t> &r_tabs)
{
    if (!hastabs())
    {
        r_tabs . count = 0;
        r_tabs . elements = nil;
    }
    else
        DoGetTabStops(ctxt, false, r_tabs);
}

void OXTParagraph::GetEffectiveTabStops(OXTExecContext& ctxt, vector_t<uinteger_t> &r_tabs)
{
    DoGetTabStops(ctxt, false, r_tabs);
}

void OXTParagraph::SetTabStops(OXTExecContext& ctxt, const vector_t<uinteger_t>& p_tabs)
{
    DoSetTabStops(ctxt, false, p_tabs);
}

void OXTParagraph::GetTabWidths(OXTExecContext& ctxt, vector_t<uinteger_t> &r_tabs)
{
    if (!hastabs())
    {
        r_tabs . count = 0;
        r_tabs . elements = nil;
    }
    else
        DoGetTabStops(ctxt, true, r_tabs);
}

void OXTParagraph::GetEffectiveTabWidths(OXTExecContext& ctxt, vector_t<uinteger_t> &r_tabs)
{
    DoGetTabStops(ctxt, true, r_tabs);
}

void OXTParagraph::SetTabWidths(OXTExecContext& ctxt, const vector_t<uinteger_t>& p_tabs)
{
    DoSetTabStops(ctxt, true, p_tabs);
}

void OXTParagraph::GetTabAlignments(OXTExecContext& ctxt, OXTInterfaceFieldTabAlignments& r_alignments)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_TAB_ALIGNMENTS) == 0)
    {
        r_alignments . m_count = 0;
        r_alignments . m_alignments = nil;
    }
    else
    {
        GetEffectiveTabAlignments(ctxt, r_alignments);
    }
}

void OXTParagraph::GetEffectiveTabAlignments(OXTExecContext& ctxt, OXTInterfaceFieldTabAlignments& r_alignments)
{
    if (attrs != nil && (attrs -> flags & PA_HAS_TAB_ALIGNMENTS))
    {
        r_alignments . m_count = 0;
        r_alignments . m_alignments = nil;
        if (!OXTMemoryAllocateCopy(attrs -> alignments, attrs -> alignments_count * sizeof(intenum_t), r_alignments . m_alignments))
        {
            ctxt . Throw();
            return;
        }
        r_alignments . m_count = attrs -> alignments_count;
    }
    else
    {
        parent->GetTabAlignments(ctxt, r_alignments);
    }
}

void OXTParagraph::SetTabAlignments(OXTExecContext& ctxt, const OXTInterfaceFieldTabAlignments& p_alignments)
{
    intenum_t *t_new_alignments = nil;
    if (!OXTMemoryAllocateCopy(p_alignments . m_alignments, p_alignments . m_count * sizeof(intenum_t), t_new_alignments))
    {
        ctxt . Throw();
        return;
    }

    // OXT-Beyond: the alignments are C heap memory (OXTMemoryAllocateCopy made
    //   them), so they are freed with OXTMemoryDeallocate, not delete.
    if (attrs == nil)
        attrs = new (nothrow) OXTParagraphAttrs;
    else
        OXTMemoryDeallocate(attrs -> alignments);
    
    attrs -> alignments = t_new_alignments;
    attrs -> alignments_count = p_alignments . m_count;
    
    if (attrs -> alignments != nil)
        attrs -> flags |= PA_HAS_TAB_ALIGNMENTS;
    else
        attrs -> flags &= ~PA_HAS_TAB_ALIGNMENTS;
}

void OXTParagraph::GetBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_BACKGROUND_COLOR) == 0)
        r_color . name = OXTValueRetain(kOXTEmptyString);
    else
    {
        OXTColor t_color;
		OXTColorSetPixel(t_color, attrs -> background_color);
        get_interface_color(t_color, nil, r_color);
    }
}

void OXTParagraph::GetEffectiveBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color)
{
    if (attrs != nil && (attrs -> flags & PA_HAS_BACKGROUND_COLOR) != 0)
    {
        OXTColor t_color;
		OXTColorSetPixel(t_color, attrs -> background_color);
        get_interface_color(t_color, nil, r_color);
    }
}

void OXTParagraph::SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
    setparagraphattr_color(attrs, PA_HAS_BACKGROUND_COLOR, offsetof(OXTParagraphAttrs, background_color), p_color);
}

void OXTParagraph::GetBorderColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_BORDER_COLOR) == 0)
        r_color . name = OXTValueRetain(kOXTEmptyString); // an empty name is an empty OXTInterfaceNamedColor
    else
    {
        OXTColor t_color;
		OXTColorSetPixel(t_color, attrs -> border_color);
        get_interface_color(t_color, nil, r_color);
    }
}

void OXTParagraph::GetEffectiveBorderColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
    if (attrs != nil && (attrs -> flags & PA_HAS_BORDER_COLOR) != 0)
    {
        OXTColor t_color;
		OXTColorSetPixel(t_color, attrs -> border_color);
        get_interface_color(t_color, nil, r_color);
    }
}

void OXTParagraph::SetBorderColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor &p_color)
{
    setparagraphattr_color(attrs, PA_HAS_BORDER_COLOR, offsetof(OXTParagraphAttrs, border_color), p_color);
}

void OXTParagraph::GetBorderWidth(OXTExecContext& ctxt, uinteger_t*& r_width)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_BORDER_WIDTH) == 0)
        r_width = nil;
    else
        *r_width = getborderwidth();
}

void OXTParagraph::GetEffectiveBorderWidth(OXTExecContext& ctxt, uinteger_t& r_width)
{
    r_width = getborderwidth();
}

void OXTParagraph::SetBorderWidth(OXTExecContext& ctxt, uinteger_t* p_width)
{
    setparagraphattr_uint8(attrs, PA_HAS_BORDER_WIDTH, offsetof(OXTParagraphAttrs, border_width), p_width);
}

void OXTParagraph::GetPadding(OXTExecContext& ctxt, uinteger_t*& r_padding)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_PADDING) == 0)
        r_padding = nil;
    else
        *r_padding = getpadding();
}

void OXTParagraph::GetEffectivePadding(OXTExecContext& ctxt, uinteger_t& r_padding)
{
    r_padding = getpadding();
}

void OXTParagraph::SetPadding(OXTExecContext& ctxt, uinteger_t* p_padding)
{
    setparagraphattr_uint8(attrs, PA_HAS_PADDING, offsetof(OXTParagraphAttrs, padding), p_padding);
}

void OXTParagraph::GetHGrid(OXTExecContext& ctxt, bool*& r_has_hgrid)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_HGRID) == 0)
        r_has_hgrid = nil;
    else
        *r_has_hgrid = gethgrid();
}

void OXTParagraph::GetEffectiveHGrid(OXTExecContext& ctxt, bool& r_has_hgrid)
{
    r_has_hgrid = gethgrid();
}

void OXTParagraph::SetHGrid(OXTExecContext& ctxt, bool* p_has_hgrid)
{
    bool t_new_value;
    setparagraphattr_bool(attrs, PA_HAS_HGRID, p_has_hgrid, t_new_value);

    if (attrs != nil)
        attrs -> hgrid = t_new_value;
}

void OXTParagraph::GetVGrid(OXTExecContext& ctxt, bool*& r_has_vgrid)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_VGRID) == 0)
        r_has_vgrid = nil;
    else
        *r_has_vgrid = getvgrid();
}

void OXTParagraph::GetEffectiveVGrid(OXTExecContext& ctxt, bool& r_has_vgrid)
{
    r_has_vgrid = getvgrid();
}

void OXTParagraph::SetVGrid(OXTExecContext& ctxt, bool* p_has_vrid)
{
    bool t_new_value;
    setparagraphattr_bool(attrs, PA_HAS_VGRID, p_has_vrid, t_new_value);

    if (attrs != nil)
        attrs -> vgrid = t_new_value;
}

void OXTParagraph::GetDontWrap(OXTExecContext& ctxt, bool*& r_dont_wrap)
{
    if (attrs == nil || (attrs -> flags & PA_HAS_DONT_WRAP) == 0)
        r_dont_wrap = nil;
    else
        *r_dont_wrap = getdontwrap();
}

void OXTParagraph::GetEffectiveDontWrap(OXTExecContext& ctxt, bool& r_dont_wrap)
{
    r_dont_wrap = getdontwrap();
}

void OXTParagraph::SetDontWrap(OXTExecContext& ctxt, bool* p_dont_wrap)
{
    bool t_new_value;
    setparagraphattr_bool(attrs, PA_HAS_DONT_WRAP, p_dont_wrap, t_new_value);

    if (attrs != nil)
        attrs -> dont_wrap = t_new_value;
}

void OXTParagraph::GetEffectiveInvisible(OXTExecContext &ctxt, bool &r_invisible)
{
    r_invisible = (attrs != nil) ? attrs -> hidden : false;
}

// MW-2012-03-05: [[ HiddenText ]] Set the 'hidden' property. Notice that if the
//   setting becomes false, we unset the 'has_hidden' flag thus allowing the attrs
//   to be freed if its the only setting.
void OXTParagraph::SetInvisible(OXTExecContext &ctxt, bool p_invisible)
{
    bool t_new_value;
    setparagraphattr_bool(attrs, PA_HAS_HIDDEN, &p_invisible, t_new_value);

    if (attrs != nil)
    {
        attrs -> hidden = t_new_value;
        if (!t_new_value)
            attrs -> flags &= ~PA_HAS_HIDDEN;
    }
}

void OXTParagraph::GetMetadata(OXTExecContext& ctxt, OXTStringRef &r_metadata)
{
    r_metadata = OXTValueRetain(getmetadata());
}

// MW-2012-11-13: [[ ParaMetadata ]] Set the metadata attribute.
void OXTParagraph::SetMetadata(OXTExecContext& ctxt, OXTStringRef p_metadata)
{
    if (p_metadata == nil)
    {
        if (attrs != nil)
        {
            attrs -> flags &= ~PA_HAS_METADATA;
            OXTValueRelease(attrs -> metadata);
            attrs -> metadata = nil;
        }
    }
    else
    {
        if (attrs == nil)
            attrs = new (nothrow) OXTParagraphAttrs;

        attrs -> flags |= PA_HAS_METADATA;
        OXTValueInter(p_metadata, attrs -> metadata);
    }
}

// SN-28-11-13: The IDE needs to set char chunk properties for a specific paragraph
void OXTParagraph::SetForeColorOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, const OXTInterfaceNamedColor &p_color)
{
    SetCharPropOfCharChunkOfParagraph<PodFieldPropType<OXTInterfaceNamedColor> >(ctxt, this, si, ei, &OXTBlock::SetForeColor, p_color);
}

void OXTParagraph::SetTextStyleOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, const OXTInterfaceTextStyle &p_text)
{
    SetCharPropOfCharChunkOfParagraph<PodFieldPropType<OXTInterfaceTextStyle> >(ctxt, this, si, ei, &OXTBlock::SetTextStyle, p_text);
}

// Combined IDE setter: sets both foreground colour and text style in a single
// defrag + indextoblock + block-traversal pass, avoiding the overhead of two
// separate calls with their duplicate block-list walks.
void OXTParagraph::SetForeColorAndTextStyleOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, const OXTInterfaceNamedColor &p_color, const OXTInterfaceTextStyle &p_style)
{
    OXTField *t_field;
    t_field = getparent();

    uindex_t t_para_len;
    t_para_len = gettextlength();
    if (si > 0 && (uindex_t)si > t_para_len)
        si = ei = (findex_t)t_para_len;
    else if (ei > 0 && (uindex_t)ei > t_para_len)
        ei = (findex_t)t_para_len;

    bool t_blocks_changed;
    t_blocks_changed = false;

    defrag();
    OXTBlock *bptr = indextoblock(si, False);
    findex_t t_block_index, t_block_length;
    do
    {
        bptr->GetRange(t_block_index, t_block_length);
        if (t_block_index < si)
        {
            OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
            bptr->append(tbptr);
            bptr->SetRange(t_block_index, si - t_block_index);
            tbptr->SetRange(si, t_block_length - (si - t_block_index));
            bptr = bptr->next();
            bptr->GetRange(t_block_index, t_block_length);
            t_blocks_changed = true;
        }
        else
            bptr->close();
        if (t_block_index + t_block_length > ei)
        {
            OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
            if (getopened())
                tbptr->open(t_field->getfontref());
            bptr->append(tbptr);
            bptr->SetRange(t_block_index, ei - t_block_index);
            tbptr->SetRange(ei, t_block_length - ei + t_block_index);
            t_blocks_changed = true;
        }

        bptr->SetForeColor(ctxt, p_color);
        bptr->SetTextStyle(ctxt, p_style);

        if (getopened())
            bptr->open(t_field->getfontref());

        bptr = bptr->next();
    }
    while (t_block_index + t_block_length < ei && has_room_for_another(ctxt));

    if (t_blocks_changed)
        setDirty();

    // TextStyle changes always require layout; colour changes may have introduced
    // block splits, so trigger unconditionally.
    layoutchanged();
}

void OXTParagraph::SetTextFontOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, OXTStringRef p_fontname)
{
    SetCharPropOfCharChunkOfParagraph<PodFieldPropType<OXTStringRef> >(ctxt, this, si, ei, &OXTBlock::SetTextFont, p_fontname);
}

void OXTParagraph::SetTextSizeOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, uinteger_t *p_size)
{
    SetCharPropOfCharChunkOfParagraph<OptionalFieldPropType<PodFieldPropType<uinteger_t> > >(ctxt, this, si, ei, &OXTBlock::SetTextSize, p_size);
}

///////////////////////////////////////////////////////////////////////////////

void OXTBlock::GetLinkText(OXTExecContext& ctxt, OXTStringRef& r_linktext)
{
    if (getlinktext())
        r_linktext = OXTValueRetain(getlinktext());
    else
        r_linktext = OXTValueRetain(kOXTEmptyString);
}

void OXTBlock::SetLinktext(OXTExecContext& ctxt, OXTStringRef p_linktext)
{
    if (flags & F_HAS_LINK)
    {
        OXTValueRelease(atts -> linktext);
        atts -> linktext = nil;
    }

    OXTAutoStringRef t_linktext;
    if (OXTStringIsEmpty(p_linktext))
        flags &= ~F_HAS_LINK;
    else
    {
        if (!OXTValueInter(p_linktext, &t_linktext))
        {
            flags &= ~F_HAS_LINK;
            ctxt . Throw();
            return;
        }

        if (atts == nil)
            atts = new (nothrow) Blockatts;

        atts -> linktext = t_linktext.Take();

        flags |= F_HAS_LINK;
    }
}

void OXTBlock::GetMetadata(OXTExecContext& ctxt, OXTStringRef& r_metadata)
{
    r_metadata = OXTValueRetain(getmetadata());
}

void OXTBlock::SetMetadata(OXTExecContext& ctxt, OXTStringRef p_metadata)
{
    // MW-2012-01-06: [[ Block Metadata ]] Handle setting/unsetting the metadata
    //   property.
    if (flags & F_HAS_METADATA)
    {
        OXTValueRelease(atts -> metadata);
        atts -> metadata = nil;
    }

    OXTAutoStringRef t_metadata;
    if (OXTStringIsEmpty(p_metadata))
        flags &= ~F_HAS_METADATA;
    else
    {
        if (!OXTValueInter(p_metadata, &t_metadata))
        {
            flags &= ~F_HAS_METADATA;
            ctxt . Throw();
            return;
        }

        if (atts == nil)
            atts = new (nothrow) Blockatts;

        atts -> metadata = t_metadata.Take();

        flags |= F_HAS_METADATA;
    }
}

void OXTBlock::GetImageSource(OXTExecContext& ctxt, OXTStringRef& r_image_source)
{
    if (getimagesource())
        r_image_source = OXTValueRetain(getimagesource());
    else
        r_image_source = OXTValueRetain(kOXTEmptyString);
}

void OXTBlock::SetImageSource(OXTExecContext& ctxt, OXTStringRef p_image_source)
{
    if (flags & F_HAS_IMAGE)
    {
        if (opened)
            closeimage();

        OXTValueRelease(atts -> imagesource);
        atts -> imagesource = nil;
    }

    OXTAutoStringRef t_image_source;
    if (OXTStringIsEmpty(p_image_source))
        flags &= ~F_HAS_IMAGE;
    else
    {
        if (!OXTValueInter(p_image_source, &t_image_source))
        {
            flags &= ~F_HAS_IMAGE;
            ctxt . Throw();
            return;
        }

        if (atts == NULL)
            atts = new (nothrow) Blockatts;

        atts -> imagesource = t_image_source.Take();
        atts->image = NULL;
        flags |= F_HAS_IMAGE;
    }
    if (opened)
        openimage();
}

void OXTBlock::GetVisited(OXTExecContext& ctxt, bool& r_value)
{
    r_value = getvisited() == True;
}

void OXTBlock::SetVisited(OXTExecContext& ctxt, bool p_value)
{
    if (p_value)
		setvisited();
	else
		clearvisited();
}

void OXTBlock::GetFlagged(OXTExecContext& ctxt, bool &r_value)
{
    r_value = getflagged();
}

void OXTBlock::SetFlagged(OXTExecContext& ctxt, bool p_value)
{
    // MW-2012-01-26: [[ FlaggedField ]] Set the appropriate flag.
    if (p_value)
        flags |= F_FLAGGED;
    else
        flags &= ~F_FLAGGED;
}

void OXTBlock::GetTextFont(OXTExecContext& ctxt, OXTStringRef &r_fontname)
{
    // Note: gettextfont does not do a ValueRetain
    OXTNameRef t_fontname;
    if (!gettextfont(t_fontname))
        r_fontname = nil;
    else
        r_fontname = OXTValueRetain(OXTNameGetString(t_fontname));
}

void OXTBlock::SetTextFont(OXTExecContext& ctxt, OXTStringRef p_fontname)
{
    if (p_fontname == nil || OXTStringIsEmpty(p_fontname))
    {
        flags &= ~F_HAS_FNAME;
        if (atts != nil)
        {
            OXTValueRelease(atts -> fontname);
            atts -> fontname = nil;
        }
    }
    else
    {
        OXTNewAutoNameRef t_fontname;
        if (!OXTNameCreate(p_fontname, &t_fontname))
        {
            ctxt . Throw();
            return;
        }
        if (atts == nil)
            atts = new (nothrow) Blockatts;
        
        flags |= F_HAS_FNAME;
        OXTValueRelease(atts -> fontname);
        atts -> fontname = t_fontname . Take();
    }
}

void OXTBlock::GetTextSize(OXTExecContext& ctxt, uinteger_t*& r_size)
{
    uint2 t_size;
    if (!gettextsize(t_size))
        r_size = nil;
    else
        *r_size = t_size;
}

void OXTBlock::SetTextSize(OXTExecContext& ctxt, uinteger_t* p_size)
{
    if (p_size == nil)
        flags &= ~F_HAS_FSIZE;
    else
    {
        if (atts == NULL)
            atts = new (nothrow) Blockatts;
        flags |= F_HAS_FSIZE;
        atts -> fontsize = *p_size;
    }
}

void OXTBlock::GetTextStyle(OXTExecContext& ctxt, OXTInterfaceTextStyle& r_style)
{
    if (!gettextstyle(r_style . style))
        // Set the style to unset
        r_style . style = 0;
}

void OXTBlock::SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style)
{
    if (p_style . style == 0)
        flags &= ~F_HAS_FSTYLE;
    else
    {
        if (atts == NULL)
            atts = new (nothrow) Blockatts;
        flags |= F_HAS_FSTYLE;
        atts -> fontstyle = p_style . style;
    }
}

void OXTBlock::GetTextShift(OXTExecContext& ctxt, integer_t*& r_shift)
{
    int2 t_shift;
    if (getshift(t_shift) != True)
        r_shift = nil;
    else
        *r_shift = t_shift;
}

void OXTBlock::SetTextShift(OXTExecContext& ctxt, integer_t* p_shift)
{
    if (p_shift == nil)
        flags &= ~F_HAS_SHIFT;
    else
    {
        if (atts == NULL)
            atts = new (nothrow) Blockatts;
        atts->shift = *p_shift;
        flags |= F_HAS_SHIFT;
    }
}

void OXTBlock::GetForeColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color)
{
    const OXTColor *t_color_ptr;
    if (getcolor(t_color_ptr))
        get_interface_color(*t_color_ptr, nil, r_color);
    else
        r_color . name = OXTValueRetain(kOXTEmptyString);
}

// OXT-Beyond: the colour a run's words are drawn in, for the effective
// foregroundColor of a chunk (OXTField::GetEffectiveForeColorOfCharChunk):
// its own colour; else, when the run is on a backgroundColor of its own or
// its paragraph's, the field's effective foregroundColor on that colour,
// as OXTBlock::draw and OXTParagraph::draw draw it (getlegacywords: in the
// dark appearance, words that take the theme's colour are black on a light
// one); else unset, which the caller takes as the field's effective
// foregroundColor, as before. Declared in LiveCode Community and not
// defined there
void OXTBlock::GetEffectiveForeColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color)
{
    const OXTColor *t_color_ptr;
    if (getcolor(t_color_ptr))
    {
        get_interface_color(*t_color_ptr, nil, r_color);
        return;
    }

    OXTColor t_back;
    const OXTColor *t_back_ptr;
    if (!getbackcolor(t_back_ptr))
    {
        if (!parent -> getownbackcolor(t_back))
        {
            r_color . name = OXTValueRetain(kOXTEmptyString);
            return;
        }
        t_back_ptr = &t_back;
    }

    OXTField *t_field = parent -> getparent();
    const OXTColor *t_old_words_back = t_field -> setwordsback(t_back_ptr);
    t_field -> GetEffectiveForeColor(ctxt, r_color);
    t_field -> setwordsback(t_old_words_back);
}

void OXTBlock::SetForeColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
    OXTColor t_color;
    if (p_color . name != nil)
    {
        if (OXTStringIsEmpty(p_color . name)) // no color set
        {
            if (flags & F_HAS_COLOR)
            {
                delete atts -> color;
                flags &= ~F_HAS_COLOR;
            }
            return;
        }
        OXTscreen -> parsecolor(p_color . name, t_color, nil);
    }
    else
        t_color = p_color . color;

    setcolor(&t_color);
}

void OXTBlock::GetBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color)
{
    const OXTColor *t_color_ptr;
    if (getbackcolor(t_color_ptr))
        get_interface_color(*t_color_ptr, nil, r_color);
    else
        r_color . name = OXTValueRetain(kOXTEmptyString);
}

void OXTBlock::SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor &p_color)
{
    OXTColor t_color;
    if (p_color . name != nil)
    {
        if (OXTStringIsEmpty(p_color . name)) // no color set
        {
            setbackcolor(nil);
            return;
        }
        OXTscreen -> parsecolor(p_color . name, t_color, nil);
    }
    else
        t_color = p_color . color;

    setbackcolor(&t_color);
}

void OXTBlock::GetTextStyleElement(OXTExecContext& ctxt, OXTNameRef p_index, bool*& r_value)
{
    Font_textstyle t_text_style;
    if (OXTF_parsetextstyle(OXTNameGetString(p_index), t_text_style) == ES_NORMAL)
    {
        uint2 t_cur_styles;
        if (gettextstyle(t_cur_styles))
            *r_value = OXTF_istextstyleset(t_cur_styles, t_text_style);
        else
            r_value = nil;
        
        return;
    }
    ctxt . Throw();
}

void OXTBlock::SetTextStyleElement(OXTExecContext& ctxt, OXTNameRef p_index, bool p_setting)
{
    Font_textstyle t_text_style;
    if (OXTF_parsetextstyle(OXTNameGetString(p_index), t_text_style) == ES_NORMAL)
    {
        if (atts == NULL)
            atts = new (nothrow) Blockatts;
        
        // AL-2014-09-23 [[ Bug 13509 ]] Check F_HAS_FSTYLE when adding block attribute
        if (!getflag(F_HAS_FSTYLE))
            atts -> fontstyle = parent -> getparent() -> gettextstyle();
        
        flags |= F_HAS_FSTYLE;
        OXTF_changetextstyle(atts -> fontstyle, t_text_style, p_setting);
        return;
    }
    ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

/*

template<typename T> void GetOptionalParagraphPropOfCharChunk(OXTExecContext& ctxt, OXTField *p_field, uint32_t p_part_id, uint32_t si, uint32_t ei, void (OXTParagraph::*p_getter)(OXTExecContext& ctxt, T*&), bool& r_mixed, T*& r_value)
{
    OXTParagraph *t_paragraph;
    t_paragraph = p_field -> resolveparagraphs(p_part_id);

    int4 t_line_index, t_char_index;
    t_char_index = si;
    OXTParagraph *sptr = p_field -> indextoparagraph(t_paragraph, si, ei, &t_line_index);

    T t_value;
    T *t_value_ptr;
    t_value_ptr = &t_value;
    sptr -> p_getter(ctxt, t_value_ptr);
    if (ctxt . HasError())
        return;

    do
    {
        T t_new_value;
        T *t_new_value_ptr;
        t_new_value_ptr = &t_new_value;
        sptr -> p_getter(ctxt, t_new_value_ptr);
        if (ctxt . HasError())
            return;

        if (t_value_ptr == nil && t_new_value_ptr != nil ||
            t_value_ptr != nil && t_new_value_ptr == nil ||
            !EqualParagraphProps(t_value, t_new_value))
        {
            r_mixed = true;
            return;
        }

        ei -= sptr->gettextsizecr();
        sptr = sptr->next();
    }
    while(ei > 0);

    r_mixed = false;
    if (t_value_ptr != nil)
        *r_value = t_value;
    else
        r_value = nil;
}
*/

/*struct IntEnumParagraphPropType
{
    struct stack_type
    {
        intenum_t value;
        intenum_t *value_ptr;
    };
    typedef intenum_t *return_type;

    void getter(OXTExecContext& ctxt, OXTParagraph *sptr, void (OXTParagraph::*getter)(OXTExecContext& ctxt, intenum_t*&), stack_type& r_value)
    {
        r_value . value_ptr = &r_value . value;
        sptr -> getter(ctxt, r_value . value_ptr);
    }

    bool equal(stack_type& a, stack_type& b)
    {
        if (a . value_ptr == nil && b . value_ptr == nil)
            return true;
        if (a . value_ptr == nil || b . value_ptr == nil)
            return false;
        return a . value == b . value;
    }

    void output(stack_type& p_value, intenum_t*& r_value)
    {
        if (p_value . value_ptr == nil)
            r_value = nil;
        else
            *r_value = p_value . value;
    }
};*/

////////////////////////////////////////////////////////////////////////////////

// SN-2014-09-02: [[ Bug 13314 ]] Resolving the chars of a field should also take in account the changes brought
// to the marked text (chiefly being chunk delimiters added).
void OXTExecResolveCharsOfObject(OXTExecContext& ctxt, OXTObject *p_object, uint32_t p_part, const OXTMarkedText& p_mark, int32_t& r_start, int32_t& r_finish)
{
    r_start = p_mark . start;
    r_finish = p_mark . finish;
    
    // OXTMarkedText::changed is only accessed by Interface / Variable-setting function.
    // Putting the replacement of the field content should not interleave with another
    if (p_object -> gettype() == CT_FIELD && p_mark.changed != 0)
    {
        OXTAutoStringRef t_mark_as_string;
        if (!ctxt . ConvertToString(p_mark . text, &t_mark_as_string))
            ctxt . Throw();
        else
        {
            // We only want to put in the forced delimiters added, not to reset the whole field's string
            // which leads to a loss of all the blocks.
            // OXT-Beyond: they need not be at the end of the text ("item 4 of line 2"), nor before the
            //   chunk: one that is not there, as the last item of a line that had to be added, is at the
            //   start of the text
            OXTAutoStringRef t_forced_delimiters;
            if (!OXTStringCopySubstring(*t_mark_as_string, OXTRangeMake(OXTStringGetLength(*t_mark_as_string) - p_mark . behind - p_mark . changed, p_mark . changed), &t_forced_delimiters))
            {
                ctxt . Throw();
                return;
            }

            if (static_cast<OXTField *>(p_object) -> settextindex(p_part, p_mark . added, p_mark . added, *t_forced_delimiters, false) != ES_NORMAL)
                ctxt . Throw();
        }
    }

    // OXT-Beyond: bytes can go on behind the end of the text ("byte 3 to 9 of line 2"). The first
    //   paragraph comes after the last one there, and got what was set for them
    if (p_object -> gettype() == CT_FIELD && p_mark . text != nil && OXTValueGetTypeCode(p_mark . text) == kOXTValueTypeCodeString)
    {
        int32_t t_end = OXTStringGetLength((OXTStringRef)p_mark . text);
        r_start = OXTMin(r_start, t_end);
        r_finish = OXTMin(r_finish, t_end);
    }
    
    /*
    findex_t t_start = x_start;
    findex_t t_finish = x_finish;
    p_field -> resolvechars(p_part, t_start, t_finish, p_start, p_count);
    x_start = t_start;
    x_finish = t_finish; */
}
