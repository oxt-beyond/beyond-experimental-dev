/* Copyright (C) 2015 LiveCode Ltd.
 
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

#include "foundation-bidi.h"
#include "foundation-unicode.h"
#include "foundation-auto.h"

#include <algorithm>

enum bidi_directional_override_status
{
    kOXTBidiOverrideNeutral = 0,
    kOXTBidiOverrideLTR,
    kOXTBidiOverrideRTL,
};

struct bidi_stack_entry
{
    uint8_t level;
    bidi_directional_override_status override;
    bool isolate;
    
    void clear()
    {
        level = 0;
        override = kOXTBidiOverrideNeutral;
        isolate = false;
    }
};

struct level_run
{
    uindex_t start, length;
    uindex_t irs;
    level_run *next_run, *prev_run;
};

struct isolating_run_sequence
{
    uint8_t sos, eos;
    level_run *first_run, *last_run;
};

static bool bidiIncrementISRIndex(uint8_t *classes, level_run*& x_run, uindex_t &x_index)
{
    if (x_run == nil)
        return false;
    
    if (++x_index < x_run->start + x_run->length)
    {
        // Ignore BNs
        if (classes[x_index] == kOXTUnicodeDirectionBoundaryNeutral)
            return bidiIncrementISRIndex(classes, x_run, x_index);
        return true;
    }
    
    x_run = x_run -> next_run;
    if (x_run == nil)
        return false;
    
    x_index = x_run -> start - 1;
    return bidiIncrementISRIndex(classes, x_run, x_index);
}

static uint8_t bidiPeekNextISRCharClass(uint8_t *classes, uint8_t alternative, level_run* p_run, uindex_t p_index)
{
    if (!bidiIncrementISRIndex(classes, p_run, p_index))
        return alternative;
    return classes[p_index];
}

static bool bidiDecrementISRIndex(uint8_t *classes, level_run*& x_run, uindex_t& x_index)
{
    if (x_run == nil || x_index == 0)
        return false;
    
    // AL-2014-06-24: [[ Bug 12343 ]] Runs are 0-indexed.
    if (--x_index < x_run -> start)
    {
        x_run = x_run -> prev_run;
        if (x_run != nil)
            x_index = x_run -> start + x_run -> length - 1;
    }
    
    if (x_run == nil)
        return false;
    
    // Ignore BNs
    if (classes[x_index] == kOXTUnicodeDirectionBoundaryNeutral)
        return bidiDecrementISRIndex(classes, x_run, x_index);
    
    return true;
}

static uint8_t bidiPeekPrevISRCharClass(uint8_t *classes, uint8_t alternative, level_run* p_run, uindex_t p_index)
{
    if (!bidiDecrementISRIndex(classes, p_run, p_index))
        return alternative;
    return classes[p_index];
}

static void bidiApplyRuleW1(isolating_run_sequence& irs, uint8_t *classes)
{
    // ---- RULE W1 -----
    // Non-spacing marks
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    do
    {
        t_class = classes[t_index];
        if (t_class == kOXTUnicodeDirectionNonSpacingMark)
        {
            uint8_t t_before = bidiPeekPrevISRCharClass(classes, irs.sos, t_run, t_index);
            if (t_before == kOXTUnicodeDirectionRightToLeftIsolate
                || t_before == kOXTUnicodeDirectionLeftToRightIsolate
                || t_before == kOXTUnicodeDirectionFirstStrongIsolate
                || t_before == kOXTUnicodeDirectionPopDirectionalIsolate)
            {
                classes[t_index] = kOXTUnicodeDirectionOtherNeutral;
            }
            else
            {
                classes[t_index] = t_before;
            }
        }
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static void bidiApplyRuleW2(isolating_run_sequence& irs, uint8_t *classes)
{
    // ----- RULE W2 -----
    // Search backwards from European numbers for strong types
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    do
    {
        t_class = classes[t_index];
        if (t_class == kOXTUnicodeDirectionEuropeanNumber)
        {
            uint8_t t_strong;
            level_run *t_run_b = t_run;
            uindex_t t_index_b = t_index;
            bool t_valid;
            do
            {
                t_valid = bidiDecrementISRIndex(classes, t_run_b, t_index_b);
                if (t_valid)
                    t_strong = classes[t_index_b];
            }
            while (t_valid
                   && t_strong != kOXTUnicodeDirectionRightToLeft
                   && t_strong != kOXTUnicodeDirectionLeftToRight
                   && t_strong != kOXTUnicodeDirectionRightToLeftArabic);
            
            if (!t_valid)
                t_strong = irs.sos;
            
            if (t_strong == kOXTUnicodeDirectionRightToLeftArabic)
                classes[t_index] = kOXTUnicodeDirectionArabicNumber;
        }
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static void bidiApplyRuleW3(isolating_run_sequence& irs, uint8_t *classes)
{
    // ----- RULE W3 -----
    // Change all Arabic Letters to RTL
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    do
    {
        t_class = classes[t_index];
        if (t_class == kOXTUnicodeDirectionRightToLeftArabic)
            classes[t_index] = kOXTUnicodeDirectionRightToLeft;
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static void bidiApplyRuleW4(isolating_run_sequence& irs, uint8_t *classes)
{
    // ----- RULE W4 -----
    // EN ES EN -> EN EN EN
    // EN CS EN -> EN EN EN
    // AN CS EN -> AN AN AN
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    uint8_t t_prev_class = irs.sos;
    do
    {
        uint8_t t_peek;
        t_class = classes[t_index];
        t_peek = bidiPeekNextISRCharClass(classes, irs.eos, t_run, t_index);
        
        if (t_class == kOXTUnicodeDirectionEuropeanNumberSeparator)
        {
            if (t_prev_class == kOXTUnicodeDirectionEuropeanNumber
                && t_peek == kOXTUnicodeDirectionEuropeanNumber)
            {
                classes[t_index] = kOXTUnicodeDirectionEuropeanNumber;
            }
        }
        
        else if (t_class == kOXTUnicodeDirectionCommonNumberSeparator)
        {
            if (t_prev_class == kOXTUnicodeDirectionEuropeanNumber
                && t_peek == kOXTUnicodeDirectionEuropeanNumber)
            {
                classes[t_index] = kOXTUnicodeDirectionEuropeanNumber;
            }
            
            else if (t_prev_class == kOXTUnicodeDirectionArabicNumber
                     && t_peek == kOXTUnicodeDirectionArabicNumber)
            {
                classes[t_index] = kOXTUnicodeDirectionArabicNumber;
            }
        }
        
        t_prev_class = t_class;
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static void bidiApplyRuleW5(isolating_run_sequence& irs, uint8_t *classes)
{
    // ----- RULE W5 -----
    // Sequences of ET adjacent to EN turn into EN
    // OXT-Beyond: as the rule says, only the ETs next to an EN. The scan
    // never read the class of the characters it passed, so it turned
    // everything from the first ET to the last EN after it into EN (a
    // Hebrew or Arabic word between a "$" and a later number was laid out
    // as part of the number, reversed: "<Hebrew> $100 <or> $200"), and it
    // never set t_in_en, so an ET after an EN stayed an ET ("50%")
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    // Is the character before this one (BNs aside) an EN, or an ET that
    // became one?
    bool t_after_en = false;
    do
    {
        t_class = classes[t_index];

        if (t_class == kOXTUnicodeDirectionEuropeanNumber)
            t_after_en = true;
        else if (t_class != kOXTUnicodeDirectionEuropeanNumberTerminator)
            t_after_en = false;
        else if (t_after_en)
            classes[t_index] = kOXTUnicodeDirectionEuropeanNumber;
        else
        {
            // A sequence of ETs after something else: find what follows it
            level_run *t_last_run = t_run;
            level_run *t_next_run = t_run;
            uindex_t t_last = t_index;
            uindex_t t_next = t_index;
            bool t_valid;
            while ((t_valid = bidiIncrementISRIndex(classes, t_next_run, t_next))
                   && classes[t_next] == kOXTUnicodeDirectionEuropeanNumberTerminator)
            {
                t_last = t_next;
                t_last_run = t_next_run;
            }

            // Did we find a European number?
            if (t_valid && classes[t_next] == kOXTUnicodeDirectionEuropeanNumber)
            {
                // Set all of the terminators to EN
                for (;;)
                {
                    classes[t_index] = kOXTUnicodeDirectionEuropeanNumber;
                    if (t_index == t_last)
                        break;
                    bidiIncrementISRIndex(classes, t_run, t_index);
                }
            }

            // Go on from the last terminator (the loop moves to what follows
            // it)
            t_index = t_last;
            t_run = t_last_run;
        }
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static void bidiApplyRuleW6(isolating_run_sequence& irs, uint8_t *classes)
{
    // ----- RULE W6 -----
    // Separators and terminators become neutral
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    do
    {
        t_class = classes[t_index];
        switch (t_class)
        {
            case kOXTUnicodeDirectionEuropeanNumberTerminator:
            case kOXTUnicodeDirectionEuropeanNumberSeparator:
            case kOXTUnicodeDirectionCommonNumberSeparator:
                classes[t_index] = kOXTUnicodeDirectionOtherNeutral;
                break;
        }
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static void bidiApplyRuleW7(isolating_run_sequence& irs, uint8_t *classes)
{
    // ----- RULE W7 -----
    // Search backwards from EN for first strong type and make them L if L found
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    do
    {
        t_class = classes[t_index];
        if (t_class == kOXTUnicodeDirectionEuropeanNumber)
        {
            // Search backwards for the first strong type
            uint8_t t_strong;
            level_run *t_run_b = t_run;
            uindex_t t_index_b = t_index;
            bool t_valid;
            do
            {
                t_valid = bidiDecrementISRIndex(classes, t_run_b, t_index_b);
                if (t_valid)
                    t_strong = classes[t_index_b];
            }
            while (t_valid
                   && t_strong != kOXTUnicodeDirectionRightToLeft
                   && t_strong != kOXTUnicodeDirectionLeftToRight);
            
            if (!t_valid)
                t_strong = irs.sos;
            
            if (t_strong == kOXTUnicodeDirectionLeftToRight)
                classes[t_index] = kOXTUnicodeDirectionLeftToRight;
        }
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static bool bidiIsNI(uint8_t p_class)
{
    switch (p_class)
    {
        case kOXTUnicodeDirectionBlockSeparator:
        case kOXTUnicodeDirectionSegmentSeparator:
        case kOXTUnicodeDirectionWhiteSpaceNeutral:
        case kOXTUnicodeDirectionOtherNeutral:
        case kOXTUnicodeDirectionFirstStrongIsolate:
        case kOXTUnicodeDirectionLeftToRightIsolate:
        case kOXTUnicodeDirectionRightToLeftIsolate:
        case kOXTUnicodeDirectionPopDirectionalIsolate:
            return true;
    }
    
    return false;
}

static bool bidiIsRForNIRun(uint8_t p_class)
{
    switch (p_class)
    {
        case kOXTUnicodeDirectionRightToLeft:
        case kOXTUnicodeDirectionEuropeanNumber:
        case kOXTUnicodeDirectionArabicNumber:
            return true;
    }
    
    return false;
}

static void bidiApplyRuleN0(isolating_run_sequence& irs, uint8_t *classes)
{
    // TODO
}

static void bidiApplyRuleN1(isolating_run_sequence& irs, uint8_t *classes, uint8_t *levels)
{
    // ----- RULE N1 -----
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    do
    {
        t_class = classes[t_index];
        if (bidiIsNI(t_class))
        {
            uindex_t t_before_index, t_after_index;
            level_run *t_before_run;
            
            // Scan backwards for a strong direction
            uint8_t t_strong_before;
            uindex_t t_index_temp = t_index;
            level_run *t_run_temp = t_run;
            bool t_valid;
            do
            {
                t_valid = bidiDecrementISRIndex(classes, t_run_temp, t_index_temp);
                if (t_valid)
                    t_strong_before = classes[t_index_temp];
            }
            while (t_valid && bidiIsNI(t_strong_before));
            
            t_before_index = t_index_temp + 1;
            t_before_run = t_run_temp;
            
            if (!t_valid)
            {
                t_strong_before = irs.sos;
                t_before_run = irs.first_run;
                // OXT-Beyond: the neutrals run from the start of the
                // sequence. From the first character of the paragraph this
                // began one character on, which since a sequence goes on
                // across an isolate (X10, below) can be inside the isolate:
                // in another sequence
                t_before_index = irs.first_run->start;
            }
            
            // Scan forwards for a strong direction
            uint8_t t_strong_after;
            t_index_temp = t_index;
            t_run_temp = t_run;
            do
            {
                t_valid = bidiIncrementISRIndex(classes, t_run_temp, t_index_temp);
                if (t_valid)
                    t_strong_after = classes[t_index_temp];
            }
            while (t_valid && bidiIsNI(t_strong_after));
            
            t_after_index = t_index_temp;
            
            if (!t_valid)
                t_strong_after = irs.eos;
            
            // Do both have the same direction?
            if (bidiIsRForNIRun(t_strong_before) == bidiIsRForNIRun(t_strong_after))
            {
                uint8_t t_new_class;
                t_new_class = bidiIsRForNIRun(t_strong_after)
                ? kOXTUnicodeDirectionRightToLeft
                : kOXTUnicodeDirectionLeftToRight;
                
                // This run needs to take on the direction
                while (t_before_index < t_after_index)
                {
                    classes[t_before_index] = t_new_class;
                    bidiIncrementISRIndex(classes, t_before_run, t_before_index);
                }
            }
            // AL-2014-08-14: [[ Bug 13077 ]] Set the index to the index of the strong text found.
            //  The index is then incremented to the next point of interest by the loop.
            t_index = t_after_index;
        }
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static void bidiApplyRuleN2(isolating_run_sequence& irs, uint8_t *classes, uint8_t *levels)
{
    // ----- RULE N2 -----
    // Remaining NIs take the embedding level
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    do
    {
        t_class = classes[t_index];
        if (bidiIsNI(t_class))
        {
            if (levels[t_index] & 1)
                classes[t_index] = kOXTUnicodeDirectionRightToLeft;
            else
                classes[t_index] = kOXTUnicodeDirectionLeftToRight;
        }
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static void bidiApplyRuleI1(isolating_run_sequence& irs, uint8_t *classes, uint8_t *levels)
{
    // ----- RULE I1 -----
    // Characters with an even embedding level
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    do
    {
        t_class = classes[t_index];
        if ((levels[t_index] & 1) == 0)
        {
            if (t_class == kOXTUnicodeDirectionRightToLeft)
                levels[t_index] += 1;
            else if (t_class == kOXTUnicodeDirectionArabicNumber
                     || t_class == kOXTUnicodeDirectionEuropeanNumber)
                levels[t_index] += 2;
        }
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static void bidiApplyRuleI2(isolating_run_sequence& irs, uint8_t *classes, uint8_t *levels)
{
    // ----- RULE I2 -----
    // Characters with an odd embedding level
    level_run *t_run = irs.first_run;
    uindex_t t_index = t_run->start;
    uint8_t t_class;
    do
    {
        t_class = classes[t_index];
        if ((levels[t_index] & 1))
        {
            if (t_class == kOXTUnicodeDirectionLeftToRight
                || t_class == kOXTUnicodeDirectionEuropeanNumber
                || t_class == kOXTUnicodeDirectionArabicNumber)
                levels[t_index] += 1;
        }
    }
    while (bidiIncrementISRIndex(classes, t_run, t_index));
}

static inline bool bidi_is_isolate_initiator(uint8_t p_class)
{
    return p_class == kOXTUnicodeDirectionLeftToRightIsolate
        || p_class == kOXTUnicodeDirectionRightToLeftIsolate
        || p_class == kOXTUnicodeDirectionFirstStrongIsolate;
}

// OXT-Beyond: a level run that ends with an isolate initiator goes on
// with the level run its matching PDI starts (BD13), so that the rules
// see the text either side of an isolate as one sequence, as they would
// the same text without the isolate. Each level run was a sequence of
// its own. (Only a text with isolates comes here: what this needs is
// four times the size of everything else.)
static bool bidi_link_runs_around_isolates(const uint8_t *p_classes, const uint8_t *p_levels, uindex_t p_length, level_run *x_runs, uindex_t p_run_count)
{
    // First the matching PDI of each initiator (BD9):
    OXTAutoArray<uindex_t> t_matching_pdi;
    OXTAutoArray<uindex_t> t_open_isolates;
    if (!t_matching_pdi.New(p_length) || !t_open_isolates.New(p_length))
        return false;
    uindex_t t_open_count = 0;
    for (uindex_t i = 0; i < p_length; i++)
    {
        t_matching_pdi[i] = UINDEX_MAX;
        if (bidi_is_isolate_initiator(p_classes[i]))
            t_open_isolates[t_open_count++] = i;
        else if (p_classes[i] == kOXTUnicodeDirectionPopDirectionalIsolate && t_open_count > 0)
            t_matching_pdi[t_open_isolates[--t_open_count]] = i;
    }

    // ... then the level run that starts at each character that starts one
    // ...
    OXTAutoArray<uindex_t> t_run_starting_at;
    if (!t_run_starting_at.New(p_length))
        return false;
    for (uindex_t i = 0; i < p_length; i++)
        t_run_starting_at[i] = UINDEX_MAX;
    for (uindex_t i = 0; i < p_run_count; i++)
        t_run_starting_at[x_runs[i].start] = i;

    // ... then the links, from the level run that ends with an initiator to
    // the one its matching PDI starts (an isolate the stack had no room
    // for has its PDI in the same run, at the same level)
    for (uindex_t i = 0; i < p_run_count; i++)
    {
        uindex_t t_pdi = t_matching_pdi[x_runs[i].start + x_runs[i].length - 1];
        if (t_pdi == UINDEX_MAX)
            continue;
        uindex_t t_next = t_run_starting_at[t_pdi];
        if (t_next != UINDEX_MAX && p_levels[t_pdi] == p_levels[x_runs[i].start])
        {
            x_runs[i].next_run = &x_runs[t_next];
            x_runs[t_next].prev_run = &x_runs[i];
        }
    }
    return true;
}

// Whether nothing in a text goes from right to left, and nothing in it begins or ends a part with
// a direction of its own. In a paragraph that goes from left to right, all of such a text is at
// level 0: that is what the rules come to, a long way round.
//
// By the characters alone, which is quick, and true of most texts. The first character that could
// make a difference stands at the beginning of Hebrew's block. A text with others than these may
// still be one: then their classes tell.
static bool bidiGoesOneWay(const unichar_t *p_chars, uindex_t p_length)
{
    for (uindex_t i = 0; i < p_length; i++)
        if (p_chars[i] >= 0x0590)
            return false;

    return true;
}

static bool bidiGoesOneWay(const uint8_t *p_classes, uindex_t p_length)
{
    for (uindex_t i = 0; i < p_length; i++)
    {
        switch (p_classes[i])
        {
            case kOXTUnicodeDirectionLeftToRight:
            case kOXTUnicodeDirectionEuropeanNumber:
            case kOXTUnicodeDirectionEuropeanNumberSeparator:
            case kOXTUnicodeDirectionEuropeanNumberTerminator:
            case kOXTUnicodeDirectionCommonNumberSeparator:
            case kOXTUnicodeDirectionBlockSeparator:
            case kOXTUnicodeDirectionSegmentSeparator:
            case kOXTUnicodeDirectionWhiteSpaceNeutral:
            case kOXTUnicodeDirectionOtherNeutral:
            case kOXTUnicodeDirectionNonSpacingMark:
            case kOXTUnicodeDirectionBoundaryNeutral:
                break;

            default:
                return false;
        }
    }

    return true;
}

bool OXTBidiResolveTextDirection(OXTStringRef p_string, intenum_t p_base_level, uint8_t *&r_levels, uindex_t& r_level_size)
{
    uint8_t t_base_level;
    if (p_base_level == kOXTTextDirectionAuto)
        t_base_level = OXTBidiFirstStrongIsolate(p_string, 0);
    else
        t_base_level = uint8_t(p_base_level);
    
    uindex_t t_length;
    t_length = OXTStringGetLength(p_string);
    
    const unichar_t *t_chars = OXTStringGetCharPtr(p_string);
    if (t_chars == nil)
        return false;
    
    // Create an array to store the BiDi level of each character
    // AL-2014-11-13: [[ Bug 13948 ]] The levels start at zero (as New makes them), since there are some 'default'
    //  characters whose levels are not set by any of the explicit direction rules of the BiDi algorithm
    OXTAutoArray<uint8_t> t_level_array;
    if (!t_level_array.New(t_length))
        return false;
    uint8_t *t_levels = t_level_array.Ptr();
    
    // OXT-Beyond: the short way, before the classes are asked for and after (a field does this for each of its
    //  paragraphs whenever it lays them out)
    if (t_base_level == 0 && bidiGoesOneWay(t_chars, t_length))
    {
        t_level_array.Take(r_levels, r_level_size);
        return true;
    }
    
    // Map every codepoint in the string to its bidi class
    OXTAutoArray<uint8_t> t_classes;
	if (!t_classes.New(t_length))
	{
		return false;
	}
    OXTUnicodeGetProperty(t_chars, t_length, kOXTUnicodePropertyBidiClass, kOXTUnicodePropertyTypeUint8, t_classes.Ptr());
    
    if (t_base_level == 0 && bidiGoesOneWay(t_classes.Ptr(), t_length))
    {
        t_level_array.Take(r_levels, r_level_size);
        return true;
    }
    
    // Directional status stack
    OXTAutoArray<bidi_stack_entry> t_stack;
    if (!t_stack.New(256))
        return false;
    uindex_t t_depth = 0;
    t_stack[t_depth].clear();
    // OXT-Beyond: the first entry of the stack holds the paragraph's level
    // (X1), so that the text after a closed embedding or isolate in a
    // right-to-left paragraph goes back to level 1. At 0, it was laid out
    // at the level of a left-to-right paragraph (stam66, openxtalk.org,
    // October 2026)
    t_stack[t_depth].level = t_base_level;

    // Counters
    const uindex_t MAX_DEPTH = 125;
    uint8_t t_current_level = t_base_level;
    uindex_t t_overflow_isolates = 0;
    uindex_t t_overflow_embedding = 0;
    uindex_t t_valid_isolates = 0;
    
    // Isolating run sequences
    OXTAutoArray<level_run> t_runs;
    OXTAutoArray<isolating_run_sequence> t_irs;
    
    // UNICODE BIDIRECTIONAL ALGORITHM BEGIN
    
    // ----- RULE X1 -----
    //  Process each character iteratively, applying rules X2-X8
    for (uindex_t i = 0; i < t_length; i++)
    {
        uint8_t t_class = t_classes[i];
        uint8_t t_level_before = t_current_level;
        bool t_formatting = false;
        bool t_to_remove = false;
        
        // ----- RULE X2 -----
        // Handle RLEs
        if (t_class == kOXTUnicodeDirectionRightToLeftEmbedding && t_overflow_isolates == 0 && t_overflow_embedding == 0)
        {
            t_formatting = true;
            t_to_remove = true;
            if (t_depth < MAX_DEPTH)
            {
                // Level is the next odd level > current level
                t_stack[++t_depth].clear();
                t_stack[t_depth].level = t_current_level = t_current_level + 1 + (t_current_level & 1);
            }
            else if (t_overflow_isolates == 0)
            {
                t_overflow_embedding++;
            }
        }
        
        // ----- RULE X3 -----
        // Handle LREs
        if (t_class == kOXTUnicodeDirectionLeftToRightEmbedding)
        {
            t_formatting = true;
            t_to_remove = true;
            if (t_depth < MAX_DEPTH && t_overflow_isolates == 0 && t_overflow_embedding == 0)
            {
                // Level is the next even level > current level
                t_stack[++t_depth].clear();
                t_stack[t_depth].level = t_current_level = t_current_level + 2 - (t_current_level & 1);
            }
            else if (t_overflow_isolates == 0)
            {
                t_overflow_embedding++;
            }
        }
        
        // ----- RULE X4 -----
        // Handle RLOs
        if (t_class == kOXTUnicodeDirectionRightToLeftOverride)
        {
            t_formatting = true;
            t_to_remove = true;
            if (t_depth < MAX_DEPTH && t_overflow_isolates == 0 && t_overflow_embedding == 0)
            {
                // Level is the next odd level > current level
                t_stack[++t_depth].clear();
                t_stack[t_depth].level = t_current_level = t_current_level + 1 + (t_current_level & 1);
                t_stack[t_depth].override = kOXTBidiOverrideRTL;
            }
            else if (t_overflow_isolates == 0)
            {
                t_overflow_embedding++;
            }
        }
        
        // ----- RULE X5 -----
        // Handle LROs
        if (t_class == kOXTUnicodeDirectionLeftToRightOverride)
        {
            t_formatting = true;
            t_to_remove = true;
            if (t_depth < MAX_DEPTH && t_overflow_isolates == 0 && t_overflow_embedding == 0)
            {
                // Level is the next even level > current level
                t_stack[++t_depth].clear();
                t_stack[t_depth].level = t_current_level = t_current_level + 2 - (t_current_level & 1);
                t_stack[t_depth].override = kOXTBidiOverrideLTR;
            }
            else if (t_overflow_isolates == 0)
            {
                t_overflow_embedding++;
            }
        }
        
        // ----- RULE X5c -----
        // Handle FSIs
        if (t_class == kOXTUnicodeDirectionFirstStrongIsolate)
        {
            // Calculate the first strong isolate and handle as an RLI or LRI
            uint8_t t_fsi_level = OXTBidiFirstStrongIsolate(p_string, i);
            if (t_fsi_level == kOXTUnicodeDirectionLeftToRight)
                t_class = kOXTUnicodeDirectionLeftToRightIsolate;
            else // t_fsi_level == kOXTUnicodeDirectionRightToLeft
                t_class = kOXTUnicodeDirectionRightToLeftIsolate;
        }
        
        // ----- RULE X5a -----
        // Handle RLIs
        if (t_class == kOXTUnicodeDirectionRightToLeftIsolate)
        {
            t_formatting = true;
            t_levels[i] = t_current_level;
            if (t_depth < MAX_DEPTH && t_overflow_isolates == 0 && t_overflow_embedding == 0)
            {
                // Level is the next odd level > current level
                t_stack[++t_depth].clear();
                t_stack[t_depth].level = t_current_level = t_current_level + 1 + (t_current_level & 1);
                t_stack[t_depth].isolate = true;
                t_valid_isolates++;
            }
            else
            {
                t_overflow_isolates++;
            }
        }
        
        // ----- RULE X5b -----
        // Handle LRIs
        if (t_class == kOXTUnicodeDirectionLeftToRightIsolate)
        {
            t_formatting = true;
            t_levels[i] = t_current_level;
            if (t_depth < MAX_DEPTH && t_overflow_isolates == 0 && t_overflow_embedding == 0)
            {
                // Level is the next even level > current level
                t_stack[++t_depth].clear();
                t_stack[t_depth].level = t_current_level = t_current_level + 2 - (t_current_level & 1);
                t_stack[t_depth].isolate = true;
                t_valid_isolates++;
            }
            else
            {
                t_overflow_isolates++;
            }
        }
        
        // ----- RULE X6a -----
        // Handle PDIs
        if (t_class == kOXTUnicodeDirectionPopDirectionalIsolate)
        {
            if (t_overflow_isolates > 0)
                t_overflow_isolates--;
            else if (t_valid_isolates != 0)
            {
                t_overflow_embedding = 0;
                while (t_stack[t_depth].isolate == false)
                    --t_depth;
                t_current_level = t_stack[--t_depth].level;
                // OXT-Beyond: the isolate this PDI closed is no longer valid
                // (X6a). Kept at its old count, the next PDI after a closed
                // isolate looked for one below the first entry of the stack
                // and crashed: ">>> " FSI PDI PDI " <<<" in any field
                // (rc.6.4)
                t_valid_isolates--;
            }
            
            t_levels[i] = t_current_level;
            t_formatting = true;
        }
        
        // ----- RULE X7 -----
        // Handle PDFs
        if (t_class == kOXTUnicodeDirectionPopDirectionalFormat)
        {
            if (t_overflow_isolates > 0)
                ;
            else if (t_overflow_embedding > 0)
                t_overflow_embedding--;
            else if (t_stack[t_depth].isolate == false && t_depth > 0)
                t_current_level = t_stack[--t_depth].level;
            
            t_formatting = true;
            t_to_remove = true;
        }
        
        // ----- RULE X6 -----
        // Handle non-formatting characters
        if (!t_formatting
            && t_class != kOXTUnicodeDirectionBlockSeparator
            && t_class != kOXTUnicodeDirectionBoundaryNeutral)
        {
            t_levels[i] = t_current_level;
            if (t_stack[t_depth].override == kOXTBidiOverrideLTR)
                t_classes[i] = kOXTUnicodeDirectionLeftToRight;
            else if (t_stack[t_depth].override == kOXTBidiOverrideRTL)
                t_classes[i] = kOXTUnicodeDirectionRightToLeft;
        }
        
        // ----- RULE X9 -----
        // Remove embedding/override formatting characters
        if (t_to_remove || t_class == kOXTUnicodeDirectionBoundaryNeutral)
        {
            t_classes[i] = kOXTUnicodeDirectionBoundaryNeutral;
            // OXT-Beyond: an embedding or override control keeps the level
            // of the text before it, as a PDF has the level of the text
            // after it (UAX #9 section 5.2), so that an embedding with
            // nothing in it does not split the level run it is in (X10).
            // It had the level of the embedding it opens
            if (t_to_remove && t_class != kOXTUnicodeDirectionPopDirectionalFormat)
                t_levels[i] = t_level_before;
            else
                t_levels[i] = t_current_level;
        }
    }

    // OXT-Beyond: the characters X9 removed, whose levels are set after the
    // others' (below)
    OXTAutoArray<bool> t_removed;
    if (!t_removed.New(t_length))
        return false;
    bool t_has_isolates = false;
    for (uindex_t i = 0; i < t_length; i++)
    {
        t_removed[i] = t_classes[i] == kOXTUnicodeDirectionBoundaryNeutral;
        t_has_isolates |= bidi_is_isolate_initiator(t_classes[i]);
    }

    // OXT-Beyond: removed characters between two characters of the same
    // level take that level, so that the level runs are those of the text
    // without them (X10). An embedding with only a BN in it (an RLO, a soft
    // hyphen and a PDF) split the run it was in, so that a number after it
    // took no account of an Arabic letter before it (W2)
    for (uindex_t i = 0; i < t_length;)
    {
        if (!t_removed[i])
        {
            i++;
            continue;
        }

        uindex_t t_end = i;
        while (t_end < t_length && t_removed[t_end])
            t_end++;
        if (i > 0 && t_end < t_length && t_levels[i - 1] == t_levels[t_end])
            for (uindex_t j = i; j < t_end; j++)
                t_levels[j] = t_levels[t_end];
        i = t_end;
    }

    // ----- RULE X10 -----
    // Compute the isolating run sequences and apply rules W1-W7, N0-N2 and I1-I2
    
    // X10: compute the set of level runs
    uindex_t t_run_cursor = 0;
    while (t_run_cursor < t_length)
    {
        uindex_t t_run_start = t_run_cursor;
        uint8_t t_this_level = t_levels[t_run_cursor];
        while (t_run_cursor < t_length && t_levels[t_run_cursor] == t_this_level)
            t_run_cursor++;
        
        uindex_t t_run_number = t_runs.Size();
        if (!t_runs.Extend(t_run_number + 1))
            return false;
        t_runs[t_run_number].start = t_run_start;
        t_runs[t_run_number].length = t_run_cursor - t_run_start;
    }
    
    // X10: compute the set of isolating run sequences
    for (uindex_t i = 0; i < t_runs.Size(); i++)
    {
        t_runs[i].irs = i;
        t_runs[i].next_run = nil;
        t_runs[i].prev_run = nil;
    }
    if (t_has_isolates &&
        !bidi_link_runs_around_isolates(t_classes.Ptr(), t_levels, t_length, t_runs.Ptr(), t_runs.Size()))
        return false;

    // A sequence starts with each level run that no other goes on to
    for (uindex_t i = 0; i < t_runs.Size(); i++)
    {
        if (t_runs[i].prev_run != nil)
            continue;

        uindex_t t_irs_number = t_irs.Size();
        if (!t_irs.Extend(t_irs_number + 1))
            return false;
        t_irs[t_irs_number].first_run = &t_runs[i];
        level_run *t_last_run = &t_runs[i];
        while (t_last_run->next_run != nil)
            t_last_run = t_last_run->next_run;
        t_irs[t_irs_number].last_run = t_last_run;
    }

    // X10: compute the start-of-sequence and end-of-sequence types
    // OXT-Beyond: from the level of the character before the sequence and
    // that of the character after it, X9's removed characters aside, as
    // X10 says. Both were the paragraph's level, whatever the sequence was
    // next to, so the text after a closed embedding took no account of it
    for (uindex_t i = 0; i < t_irs.Size(); i++)
    {
        // SOS calculation
        uindex_t t_preceding = t_irs[i].first_run->start;
        uint8_t t_sos_level = t_levels[t_preceding];
        uint8_t t_preceding_level = t_base_level;
        while (t_preceding > 0)
            if (t_classes[--t_preceding] != kOXTUnicodeDirectionBoundaryNeutral)
            {
                t_preceding_level = t_levels[t_preceding];
                break;
            }

        // EOS calculation
        // A sequence that ends with an isolate initiator (whose isolate
        // nothing closes, or the sequence would go on after it) takes the
        // paragraph's level
        uindex_t t_succeeding = t_irs[i].last_run->start + t_irs[i].last_run->length - 1;
        uint8_t t_eos_level = t_levels[t_succeeding];
        uint8_t t_succeeding_level = t_base_level;
        uindex_t t_last = t_succeeding;
        while (t_last > t_irs[i].last_run->start && t_classes[t_last] == kOXTUnicodeDirectionBoundaryNeutral)
            t_last--;
        if (t_classes[t_last] != kOXTUnicodeDirectionLeftToRightIsolate
            && t_classes[t_last] != kOXTUnicodeDirectionRightToLeftIsolate
            && t_classes[t_last] != kOXTUnicodeDirectionFirstStrongIsolate)
        {
            while (t_succeeding + 1 < t_length)
                if (t_classes[++t_succeeding] != kOXTUnicodeDirectionBoundaryNeutral)
                {
                    t_succeeding_level = t_levels[t_succeeding];
                    break;
                }
        }

        // Direction is R if the higher level is odd, L otherwise
        t_sos_level = t_sos_level < t_preceding_level ? t_preceding_level : t_sos_level;
        t_eos_level = t_eos_level < t_succeeding_level ? t_succeeding_level : t_eos_level;
        if (t_sos_level & 1)
            t_irs[i].sos = kOXTUnicodeDirectionRightToLeft;
        else
            t_irs[i].sos = kOXTUnicodeDirectionLeftToRight;
        if (t_eos_level & 1)
            t_irs[i].eos = kOXTUnicodeDirectionRightToLeft;
        else
            t_irs[i].eos = kOXTUnicodeDirectionLeftToRight;
    }
    
    // X10: for each isolating run sequence...
    for (uindex_t i = 0; i < t_irs.Size(); i++)
    {
        isolating_run_sequence &irs = t_irs[i];
        uint8_t *classes = t_classes.Ptr();
        uint8_t *levels = t_levels;
        bidiApplyRuleW1(irs, classes);
        bidiApplyRuleW2(irs, classes);
        bidiApplyRuleW3(irs, classes);
        bidiApplyRuleW4(irs, classes);
        bidiApplyRuleW5(irs, classes);
        bidiApplyRuleW6(irs, classes);
        bidiApplyRuleW7(irs, classes);
        bidiApplyRuleN0(irs, classes);
        bidiApplyRuleN1(irs, classes, levels);
        bidiApplyRuleN2(irs, classes, levels);
        bidiApplyRuleI1(irs, classes, levels);
        bidiApplyRuleI2(irs, classes, levels);
    }

    // OXT-Beyond: the characters X9 removed (embedding and override
    // controls, and BNs such as ZWJ, ZWNJ and the soft hyphen) take the
    // level of the character before them, or the paragraph's at its start
    // (UAX #9 section 5.2, rule L1). At the level of the embedding they
    // were in, they split the runs that rule L2 reverses: a Persian word
    // with a ZWNJ in it, in left-to-right text, was drawn in two pieces in
    // the wrong order, and closing an embedding in right-to-left text could
    // move the text after it to the wrong side
    for (uindex_t i = 0; i < t_length; i++)
        if (t_removed[i])
            t_levels[i] = i > 0 ? t_levels[i - 1] : t_base_level;

    t_level_array.Take(r_levels, r_level_size);

	return true;
}

bool OXTBidiGetVisualRuns(OXTStringRef p_string, intenum_t p_base_level, OXTBidiRun *&r_runs, uindex_t& r_run_count)
{
    OXTAutoArray<uint8_t> t_levels;
    if (!OXTBidiResolveTextDirection(p_string, p_base_level, t_levels.PtrRef(), t_levels.SizeRef()))
        return false;

    OXTAutoArray<OXTBidiRun> t_runs;
    uint8_t t_highest = 0;
    for (uindex_t i = 0; i < t_levels.Size(); i++)
    {
        if (i == 0 || t_levels[i] != t_levels[i - 1])
        {
            OXTBidiRun t_run;
            t_run.range = OXTRangeMake(i, 0);
            t_run.level = t_levels[i];
            if (!t_runs.Push(t_run))
                return false;
            t_highest = OXTMax(t_highest, t_run.level);
        }
        t_runs[t_runs.Size() - 1].range.length++;
    }

    // Rule L2, as OXTSegment::ResolveDisplayOrder has it for a field:
    //  "From the highest level found in the text to the lowest odd level on each line,
    //   including intermediate levels not actually present in the text, reverse any
    //   contiguous sequence of characters that are at that level or higher."
    // (Down to the first level comes to the same: below the lowest odd level of the
    // text, an even level and the odd one under it turn the same parts round)
    for (uint8_t t_level = t_highest; t_level > 0; t_level--)
    {
        uindex_t t_start = 0;
        while (t_start < t_runs.Size())
        {
            uindex_t t_end = t_start;
            while (t_end < t_runs.Size() && t_runs[t_end].level >= t_level)
                t_end++;
            std::reverse(t_runs.Ptr() + t_start, t_runs.Ptr() + t_end);
            t_start = t_end + 1;
        }
    }

    t_runs.Take(r_runs, r_run_count);
    return true;
}

uint8_t OXTBidiFirstStrongIsolate(OXTStringRef p_string, uindex_t p_offset)
{
    // From TR9:
    //  P1. Split the text into separate paragraphs. A paragraph separator is
    //      kept with the previous paragraph. Within each paragraph, apply all
    //      the other rules of this algorithm. (Already done by this stage)
    //
    //  P2. In each paragraph, find the first character of type L, AL, or R
    //      while skipping over any characters between an isolate initiator and
    //      its matching PDI or, if it has no matching PDI, the end of the
    //      paragraph.
    //
    //  P3. If a character is found in P2 and it is of type AL or R, then set
    //      the paragraph embedding level to one; otherwise, set it to zero
    
    bool t_found = false;
    uindex_t t_depth = 0;
    uint8_t t_level = 0;
    while (!t_found && p_offset < OXTStringGetLength(p_string))
    {
        codepoint_t t_char;
        t_char = OXTStringGetCharAtIndex(p_string, p_offset);
        
        // Get the surrogate pair, if required
        uindex_t t_increment = 1;
        codepoint_t t_low;
        if (OXTUnicodeCodepointIsHighSurrogate(t_char) &&
            OXTUnicodeCodepointIsLowSurrogate(t_low = OXTStringGetCharAtIndex(p_string, p_offset + 1)))
        {
            t_char = OXTUnicodeSurrogatesToCodepoint(uint16_t(t_char), uint16_t(t_low));
            t_increment = 2;
        }
        
        // Get the directional category for this codepoint
        int32_t t_dir;
        t_dir = OXTUnicodeGetIntegerProperty(t_char, kOXTUnicodePropertyBidiClass);
        
        // Is this an isolate initiator?
        if (t_dir == kOXTUnicodeDirectionLeftToRightIsolate
            || t_dir == kOXTUnicodeDirectionRightToLeftIsolate)
        {
            t_depth++;
        }
        
        // Is this an isolate terminator?
        if (t_dir == kOXTUnicodeDirectionPopDirectionalIsolate && t_depth > 0)
        {
            t_depth--;
        }
        
        // Is this a codepoint with a strong direction?
        if (t_depth == 0 && t_dir == kOXTUnicodeDirectionLeftToRight)
        {
            t_level = 0;
            t_found = true;
        }
        else if (t_depth == 0 && (t_dir == kOXTUnicodeDirectionRightToLeft
                                  || t_dir == kOXTUnicodeDirectionRightToLeftArabic))
        {
            t_level = 1;
            t_found = true;
        }
        
        p_offset += t_increment;
    }
    
    return t_level;
}
