/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community. It is
adapted from HyperXTalk's engine/src/fieldmarkdown.cpp, by
Emily-Elizabeth Howard (HyperXTalk commit 6d114085, "Feature/markdowntext
(#448)"), licensed, as this file is, under the GPLv3.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

// fieldmarkdown.cpp
// Import and export of CommonMark-subset Markdown for OXTField.
//
// Supported on import (setter):
//   Block: ATX headings (#–######), unordered lists (-, *, +), ordered lists
//          (N.), fenced code blocks (``` or ~~~), indented code blocks (4sp/tab),
//          blockquotes (>), horizontal rules (---/***/___ → blank paragraph),
//          setext headings (== / -- underlines), soft line breaks (trailing ••)
//   Inline: ***bold-italic***, **bold**, *italic* (or with underscores, and
//           one in the other), `code span`, [text](url), backslash escapes
//
// Supported on export (getter):
//   Lists → - / N., headings (detected by paragraph metadata set at import,
//   or by character style text-size), blockquote indent → > prefix,
//   bold → **, italic → *, bold+italic → ***, code span font → `...`,
//   links → [text](url)
//
// Lossy: field styles not expressible in Markdown (colours, mixed fonts within
// a run, etc.) are silently dropped on export, matching the behaviour of rtfText.
//
// OXT-Beyond: the markdownText is no word of the language here. A field's
// markdownText is reached as a custom property is, and only when the field
// holds no custom property of that name (OXTChunk::getsetmarkdowntext in
// chunk.cpp), so that a stack that kept a custom property "markdownText"
// keeps it. What differs from HyperXTalk's file, each marked "OXT-Beyond":
//   - what is inside a line is read by the rules of CommonMark 0.31.2
//     (https://spec.commonmark.org), only that two stars start and end bold
//     text beside any sign. A line that this engine can have written is read
//     by what it writes, newer and older versions of it alike
//     (import_md_pair_own)
//   - a line is written when all of it is known, so that its stars are
//     markers for every program, and not for this one only (export_md_emit_line)
//   - a backslash that escapes nothing ("C:\Users") no longer stops the
//     importer in a loop that never ends
//   - a heading with no text ("# ") no longer reads before the line
//   - "# C#" keeps its "#": a closing run of #s is one after a space
//   - an emphasis has text between its markers, so "**unclosed" keeps its
//     stars
//   - italic alone has the plain weight, as the htmlText importer gives it
//   - the export escapes what would start a block at the start of a
//     paragraph with no prefix ("# ", ">", "- ", "+ ", "---", "~~~",
//     "1. "), so plain text comes back as plain text
//   - a code block is read as it is, with no emphasis inside it, and keeps
//     its empty lines
//   - a code span closes on a run of backticks of its own length only, a
//     line of three backticks with another after it is no fence, and the
//     export writes code that holds backticks with a longer run around it
//   - the export gives an immutable string, and the import a paragraph
//     even when the text cannot be converted
//   - an escaped star or underscore, or one inside a code span, closes no
//     emphasis, so italic "a*b" comes back as it was
//   - the export numbers a list as the field shows it, going on from an
//     item's listIndex ("5." then "6.", not "5." then "1.")

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "field.h"
#include "paragraf.h"
#include "text.h"
#include "osspec.h"

#include "oxtstring.h"
#include "textwriter.h"
#include "uidc.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////
// Helpers shared between import and export
////////////////////////////////////////////////////////////////////////////////

// Map heading level (1–6) to point size, matching the HTML importer.
static uint16_t s_md_heading_sizes[6] = { 34, 24, 18, 14, 12, 10 };

// Return heading level (1–6) for a known heading point size, or 0 if not a heading.
static uint32_t md_size_to_heading_level(uint16_t p_size)
{
    for (uint32_t i = 0; i < 6; i++)
        if (s_md_heading_sizes[i] == p_size)
            return i + 1;
    return 0;
}

////////////////////////////////////////////////////////////////////////////////
// IMPORTER
////////////////////////////////////////////////////////////////////////////////

struct import_md_t
{
    OXTField        *field;
    OXTParagraph    *paragraphs;     // circular list being built
    bool            need_paragraph; // true when we need a new paragraph before the next block

    // Style for the paragraph currently being assembled.
    OXTFieldParagraphStyle para_style;
    bool                  has_para_style;

    // Style for the current character run.
    OXTFieldCharacterStyle char_style;

    // Raw byte buffer for the current run.
    // When is_unicode is false: native (single-byte) encoding.
    // When is_unicode is true:  UTF-16 (two bytes per code unit).
    uint8_t  *bytes;
    uint32_t  byte_count;
    uint32_t  byte_capacity;
    bool      is_unicode;

    // Fenced code-block state.
    bool     in_fenced_code;
    char     fence_char;
    uint32_t fence_len;

    // Whether there was no memory for a part of it: the whole of it has failed then
    bool     has_failed;
};

// Forward declarations (these functions are mutually dependent).
static void import_md_flush(import_md_t& ctxt);

static bool import_md_ensure_bytes(import_md_t& ctxt, uint32_t p_amount)
{
    if (ctxt.byte_count + p_amount > ctxt.byte_capacity)
    {
        uint32_t t_new = (ctxt.byte_count + p_amount + 4096u) & ~4095u;
        if (!OXTMemoryResizeArray(t_new, ctxt.bytes, ctxt.byte_capacity))
        {
            ctxt.has_failed = true;
            return false;
        }
    }
    return true;
}

static void import_md_append_bytes(import_md_t& ctxt, const char *p, uint32_t len)
{
    if (import_md_ensure_bytes(ctxt, len))
    {
        memcpy(ctxt.bytes + ctxt.byte_count, p, len);
        ctxt.byte_count += len;
    }
}

// Add UTF-8 text to an empty buffer.
// OXT-Beyond: it goes into the field as one piece. HyperXTalk gave it the
//   characters beyond ASCII apart from the rest, so an accent that is a
//   character of its own was not on its letter.
static void import_md_append_utf8(import_md_t& ctxt, const char *p, uint32_t len)
{
    uint32_t t_ascii = 0;
    while (t_ascii < len && (unsigned char)p[t_ascii] < 128)
        t_ascii++;
    if (t_ascii == len)
    {
        import_md_append_bytes(ctxt, p, len);
        return;
    }

    OXTAutoStringRef t_str;
    const unichar_t *t_chars = nil;
    if (OXTStringCreateWithBytes((const byte_t *)p, len, kOXTStringEncodingUTF8, false, &t_str))
        t_chars = OXTStringGetCharPtr(*t_str);
    if (t_chars == nil)
    {
        ctxt.has_failed = true;
        return;
    }
    ctxt.is_unicode = true;
    import_md_append_bytes(ctxt, (const char *)t_chars, OXTStringGetLength(*t_str) * sizeof(unichar_t));
}

static void import_md_flush(import_md_t& ctxt)
{
    if (ctxt.byte_count == 0)
        return;

    if (ctxt.need_paragraph)
    {
        ctxt.field->importparagraph(ctxt.paragraphs, ctxt.has_para_style ? &ctxt.para_style : nil);
        ctxt.need_paragraph = false;
    }

    if (!ctxt.field->importblock(ctxt.paragraphs->prev(), ctxt.char_style,
                                 ctxt.bytes, ctxt.byte_count, ctxt.is_unicode))
        ctxt.has_failed = true;
    ctxt.byte_count = 0;
    ctxt.is_unicode = false;
}

static void import_md_end_paragraph(import_md_t& ctxt)
{
    import_md_flush(ctxt);
    // Ensure a paragraph exists even if we flushed nothing (empty lines).
    if (!ctxt.need_paragraph)
        ctxt.need_paragraph = true;
}

static void import_md_begin_paragraph(import_md_t& ctxt,
                                       const OXTFieldParagraphStyle *p_para,
                                       const OXTFieldCharacterStyle *p_char)
{
    import_md_end_paragraph(ctxt);

    if (p_para != nil)
    {
        ctxt.para_style     = *p_para;
        ctxt.has_para_style = true;
    }
    else
    {
        memset(&ctxt.para_style, 0, sizeof(ctxt.para_style));
        ctxt.has_para_style = false;
    }

    if (p_char != nil)
        ctxt.char_style = *p_char;
    else
        memset(&ctxt.char_style, 0, sizeof(ctxt.char_style));
}

// Emit a plain text segment, escaping nothing (raw bytes, native encoding).
static void import_md_emit_plain(import_md_t& ctxt,
                                  const char *p, uint32_t len,
                                  const OXTFieldCharacterStyle& style)
{
    if (len == 0)
        return;
    // (A line can have any number of these)
    if (!OXTMemoryHasRoom())
        ctxt.has_failed = true;
    if (ctxt.has_failed)
        return;
    if (ctxt.need_paragraph)
    {
        ctxt.field->importparagraph(ctxt.paragraphs, ctxt.has_para_style ? &ctxt.para_style : nil);
        ctxt.need_paragraph = false;
    }
    import_md_flush(ctxt);
    ctxt.char_style = style;
    import_md_append_utf8(ctxt, p, len);
    import_md_flush(ctxt);
}

// Count repeated occurrences of ch at *p (up to limit).
static uint32_t count_repeat(const char *p, const char *end, char ch)
{
    uint32_t n = 0;
    while (p < end && *p == ch) { n++; p++; }
    return n;
}

////////////////////////////////////////////////////////////////////////////////
// What is inside a line
////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a line is taken apart into its pieces first
//   (import_md_take_apart): text, spans of code, links, and runs of stars or
//   underscores. Then these runs are paired, and then the text goes into the
//   field with the styles that are open where it stands (import_md_inline).
//   HyperXTalk went from each marker to the next one that could close it,
//   wherever that was, so "my_file_name" lost its underscores and
//   "2 * 3 * 4" its stars, and a link ended at the first bracket.

enum import_md_kind_t
{
    kMDText,
    kMDCode,
    kMDMarkers,     // a run of stars, or of underscores
    kMDBracket,     // a "[" that starts no link (or none yet)
    kMDLinkStart,
    kMDLinkEnd,
};

// How the address of a link is written
enum import_md_address_t
{
    kMDAddressAsItIs,
    kMDAddressBare,     // parentheses without a partner have a backslash
    kMDAddressInAngles, // "<...>", where a backslash is as in text
};

struct import_md_piece_t
{
    import_md_kind_t kind;
    const char *start;
    uint32_t length;

    // Markers: whether emphasis can start and can end with them, and whether
    // white space is before and after them
    bool can_open;
    bool can_close;
    bool space_before;
    bool space_after;

    // Markers: how many of them are left (these are text in the end), and
    // what the others end, and then start
    uint32_t left;
    uint32_t bold_ends;
    uint32_t italic_ends;
    uint32_t bold_starts;
    uint32_t italic_starts;

    // Markers: the ones before and after them that can still be paired.
    // A bracket: the one around it. A link: the one around it, and the last
    // markers there
    uindex_t before;
    uindex_t after;

    // A bracket: how many are around it, and whether it is that of a picture
    uindex_t depth;
    bool is_picture;

    // A link: its address
    import_md_address_t address_kind;
    const char *address;
    uint32_t address_length;
};

typedef OXTAutoArray<import_md_piece_t> import_md_pieces_t;

// The characters that a backslash makes text of
static bool import_md_is_ascii_punctuation(char p_char)
{
    return (p_char >= '!' && p_char <= '/') || (p_char >= ':' && p_char <= '@') ||
           (p_char >= '[' && p_char <= '`') || (p_char >= '{' && p_char <= '~');
}

static bool import_md_is_space(char p_char)
{
    return p_char == ' ' || p_char == '\t';
}

// What is beside a run of markers: white space, as at the end of the line,
// punctuation (with signs such as "+" and the euro's), or anything else
enum import_md_neighbor_t
{
    kMDNeighborNone,
    kMDNeighborSpace,
    kMDNeighborPunctuation,
    kMDNeighborOther,
};

static import_md_neighbor_t import_md_neighbor(codepoint_t p_codepoint)
{
    if (OXTUnicodeIsWhitespace(p_codepoint))
        return kMDNeighborSpace;
    if (p_codepoint < 0x80)
        return import_md_is_ascii_punctuation((char)p_codepoint) ? kMDNeighborPunctuation : kMDNeighborOther;
    int32_t t_category = OXTUnicodeGetIntegerProperty(p_codepoint, kOXTUnicodePropertyGeneralCategory);
    return OXTUnicodeIsPunctuation(p_codepoint) ||
           (t_category >= kOXTUnicodeCategoryMathSymbol && t_category <= kOXTUnicodeCategoryOtherSymbol) ?
                kMDNeighborPunctuation : kMDNeighborOther;
}

// The neighbor whose UTF-8 starts at p
static import_md_neighbor_t import_md_neighbor_at(const char *p, const char *p_end)
{
    if (p >= p_end)
        return kMDNeighborNone;
    unsigned char t_first = (unsigned char)*p;
    if (t_first < 0x80)
        return import_md_neighbor(t_first);
    uint32_t t_more = t_first >= 0xF0 ? 3 : (t_first >= 0xE0 ? 2 : 1);
    codepoint_t t_codepoint = t_first & (0x3Fu >> t_more);
    for (p++; t_more > 0 && p < p_end; t_more--, p++)
        t_codepoint = (t_codepoint << 6) | ((unsigned char)*p & 0x3Fu);
    return import_md_neighbor(t_codepoint);
}

// The neighbor whose UTF-8 ends before p
static import_md_neighbor_t import_md_neighbor_before(const char *p_start, const char *p)
{
    if (p <= p_start)
        return kMDNeighborNone;
    const char *t_char = p - 1;
    while (t_char > p_start && ((unsigned char)*t_char & 0xC0) == 0x80)
        t_char--;
    return import_md_neighbor_at(t_char, p);
}

// Where a span of code ends: at the first run of as many backticks as it
// starts with, and never in a longer one (HyperXTalk closed "`a``b`" after
// "a"). Nil if there is none.
static const char *import_md_find_ticks(const char *p, const char *p_end, uint32_t p_ticks)
{
    while (p < p_end)
    {
        if (*p != '`')
        {
            p++;
            continue;
        }
        uint32_t t_run = count_repeat(p, p_end, '`');
        if (t_run == p_ticks)
            return p;
        p += t_run;
    }
    return nil;
}

// What comes after the address of a link: a title, which a field has no
// place for, and the ")". Nil if it isn't that.
static const char *import_md_end_address(const char *p, const char *p_end, bool& r_has_title)
{
    const char *t_char = p;
    while (t_char < p_end && import_md_is_space(*t_char))
        t_char++;

    r_has_title = t_char > p && t_char < p_end &&
                  (*t_char == '"' || *t_char == '\'' || *t_char == '(');
    if (r_has_title)
    {
        char t_quote = *t_char == '(' ? ')' : *t_char;
        t_char++;
        while (t_char < p_end && *t_char != t_quote)
            t_char += *t_char == '\\' && t_char + 1 < p_end ? 2 : 1;
        if (t_char >= p_end)
            return nil;
        t_char++;
        while (t_char < p_end && import_md_is_space(*t_char))
            t_char++;
    }
    return t_char < p_end && *t_char == ')' ? t_char + 1 : nil;
}

// How many parentheses can be in one another in the address of a link (as for
// CommonMark's own program): a "(" without a partner in each of a thousand
// links would have each of them read to the end of the line
static const uint32_t kMDMaxParentheses = 32;

// Finds the address of a link, from the character after its "(", and gives
// what comes after its ")". Nil if there is none.
static const char *import_md_find_address(const char *p, const char *p_end, import_md_piece_t& x_link)
{
    const char *t_start = p;
    while (t_start < p_end && import_md_is_space(*t_start))
        t_start++;

    const char *t_char = t_start;
    bool t_has_title;
    if (t_start < p_end && *t_start == '<')
    {
        t_char++;
        while (t_char < p_end && *t_char != '>' && *t_char != '<')
            t_char += *t_char == '\\' && t_char + 1 < p_end ? 2 : 1;
        if (t_char < p_end && *t_char == '>')
        {
            const char *t_after = import_md_end_address(t_char + 1, p_end, t_has_title);
            if (t_after != nil)
            {
                x_link.address_kind = kMDAddressInAngles;
                x_link.address = t_start + 1;
                x_link.address_length = (uint32_t)(t_char - x_link.address);
                return t_after;
            }
        }
    }
    else
    {
        // Without white space, and with parentheses in pairs only
        uint32_t t_open = 0;
        bool t_is_web = false;
        while (t_char < p_end && (unsigned char)*t_char > ' ')
        {
            if (*t_char == '\\' && t_char + 1 < p_end && import_md_is_ascii_punctuation(t_char[1]))
            {
                t_char += 2;
                continue;
            }
            if (*t_char == '(')
            {
                if (t_open++ == kMDMaxParentheses)
                    break;
            }
            else if (*t_char == ')' && t_open-- == 0)
                break;
            else if (*t_char == ':' || *t_char == '/' || *t_char == '.' || *t_char == '#')
                t_is_web = true;
            t_char++;
        }

        // What looks like a title is one only after an address of the web or
        // of a file: a linkText such as
        //     say "hello"
        // is all of it
        const char *t_after = import_md_end_address(t_char, p_end, t_has_title);
        if (t_after != nil && (!t_has_title || t_is_web))
        {
            x_link.address_kind = kMDAddressBare;
            x_link.address = t_start;
            x_link.address_length = (uint32_t)(t_char - t_start);
            return t_after;
        }
    }

    // Anything else is no address for CommonMark. But a linkText can be any
    // text, and was written here as it is, without "<" and ">", so it is
    // read up to the ")" that no "(" belongs to, or else to the first one
    x_link.address_kind = kMDAddressAsItIs;
    x_link.address = p;
    const char *t_first = nil;
    uint32_t t_open = 0;
    for (t_char = p; t_char < p_end && (t_first == nil || t_open <= kMDMaxParentheses); t_char++)
        if (*t_char == '(')
            t_open++;
        else if (*t_char == ')')
        {
            if (t_first == nil)
                t_first = t_char;
            if (t_open-- == 0)
            {
                t_first = t_char;
                break;
            }
        }
    if (t_first == nil)
        return nil;
    x_link.address_length = (uint32_t)(t_first - p);
    return t_first + 1;
}

// The address of a link as it is meant, without what it needs in Markdown
static bool import_md_create_address(const import_md_piece_t& p_link, OXTStringRef& r_address)
{
    OXTAutoArray<char> t_address;
    if (!t_address.New(p_link.address_length + 1))
        return false;

    uint32_t t_length = 0;
    const char *t_end = p_link.address + p_link.address_length;
    for (const char *p = p_link.address; p < t_end; p++)
    {
        if (*p == '\\' && p + 1 < t_end &&
            ((p_link.address_kind == kMDAddressBare && (p[1] == '(' || p[1] == ')')) ||
             (p_link.address_kind == kMDAddressInAngles && import_md_is_ascii_punctuation(p[1]))))
            p++;
        else if (p_link.address_kind == kMDAddressInAngles && t_end - p >= 5 &&
                 (memcmp(p, "&#10;", 5) == 0 || memcmp(p, "&#13;", 5) == 0))
        {
            // (A line's end, which export_md_emit_address writes like this)
            t_address[t_length++] = p[3] == '0' ? '\n' : '\r';
            p += 4;
            continue;
        }
        t_address[t_length++] = *p;
    }
    return OXTStringCreateWithBytes((const byte_t *)t_address.Ptr(), t_length,
                                    kOXTStringEncodingUTF8, false, r_address);
}

static bool import_md_push(import_md_pieces_t& x_pieces, import_md_kind_t p_kind,
                           const char *p_start, const char *p_end)
{
    if (p_kind == kMDText && p_start == p_end)
        return true;
    import_md_piece_t t_piece;
    memset(&t_piece, 0, sizeof(t_piece));
    t_piece.kind = p_kind;
    t_piece.start = p_start;
    t_piece.length = (uint32_t)(p_end - p_start);
    return x_pieces.Push(t_piece);
}

// Takes a line apart. r_is_own says whether the engine can have written it:
// export_md_emit_text puts a backslash before each star, underscore, bracket,
// parenthesis and backslash that is text. False if there is no memory.
static bool import_md_take_apart(const char *p, uint32_t p_length,
                                 import_md_pieces_t& x_pieces, bool& r_is_own)
{
    const char *t_line = p;
    const char *t_end = p + p_length;

    // Where the text starts that is in no piece yet
    const char *t_text = p;
    const char *t_escaped = nil;

    // The innermost bracket that is open, how many are, and how many of them
    // (from the outermost on) have a link in them, and so start none
    uindex_t t_bracket = UINDEX_MAX;
    uindex_t t_brackets = 0;
    uindex_t t_dead_brackets = 0;

    // Where the last ")" of the line ends, when there is a link to end: none
    // can after it
    const char *t_last_end = nil;

    r_is_own = true;
    while (p < t_end)
    {
        switch (*p)
        {
        case '\\':
            // OXT-Beyond: a backslash that nothing needs is text ("C:\Users"
            //   kept HyperXTalk's reader in a loop that never ended)
            if (p + 1 < t_end && import_md_is_ascii_punctuation(p[1]))
            {
                if (!import_md_push(x_pieces, kMDText, t_text, p))
                    return false;
                t_text = t_escaped = p + 1;
                p += 2;
            }
            else
            {
                r_is_own = false;
                p++;
            }
            break;

        case '`':
        {
            uint32_t t_ticks = count_repeat(p, t_end, '`');
            const char *t_code = p + t_ticks;
            const char *t_close = import_md_find_ticks(t_code, t_end, t_ticks);
            if (t_close == nil)
            {
                r_is_own = false;
                p = t_code;
                break;
            }
            // One space at each end belongs to the backticks, unless there
            // is nothing else between them
            const char *t_code_end = t_close;
            if (t_code[0] == ' ' && t_code_end[-1] == ' ' &&
                count_repeat(t_code, t_code_end, ' ') < (uint32_t)(t_code_end - t_code))
            {
                t_code++;
                t_code_end--;
            }
            if (!import_md_push(x_pieces, kMDText, t_text, p) ||
                !import_md_push(x_pieces, kMDCode, t_code, t_code_end))
                return false;
            p = t_text = t_close + t_ticks;
            break;
        }

        case '*':
        case '_':
        {
            const char *t_after = p + count_repeat(p, t_end, *p);
            if (!import_md_push(x_pieces, kMDText, t_text, p) ||
                !import_md_push(x_pieces, kMDMarkers, p, t_after))
                return false;

            // What emphasis can start and end with is CommonMark's rule
            // (its section "Emphasis and strong emphasis"). An underscore
            // in a word is a part of its name
            import_md_neighbor_t t_left = import_md_neighbor_before(t_line, p);
            import_md_neighbor_t t_right = import_md_neighbor_at(t_after, t_end);
            bool t_at_word = t_right > kMDNeighborSpace &&
                             (t_right == kMDNeighborOther || t_left != kMDNeighborOther);
            bool t_after_word = t_left > kMDNeighborSpace &&
                                (t_left == kMDNeighborOther || t_right != kMDNeighborOther);
            import_md_piece_t& x_markers = x_pieces[x_pieces.Size() - 1];
            x_markers.can_open = t_at_word;
            x_markers.can_close = t_after_word;
            if (*p == '*' && x_markers.length > 1)
            {
                // But two stars or more are hardly ever text. The rule shows
                // those of "**Note:**this", and of nearly all bold text with
                // a sign at its end in languages that have no spaces. These
                // are bold as they always were here
                x_markers.can_open = t_right > kMDNeighborSpace;
                x_markers.can_close = t_left > kMDNeighborSpace;
            }
            if (*p == '_')
            {
                x_markers.can_open = t_at_word && (!t_after_word || t_left == kMDNeighborPunctuation);
                x_markers.can_close = t_after_word && (!t_at_word || t_right == kMDNeighborPunctuation);
                r_is_own = false;
            }
            x_markers.space_before = t_left == kMDNeighborSpace;
            x_markers.space_after = t_right == kMDNeighborSpace;
            p = t_text = t_after;
            break;
        }

        case '[':
        {
            if (!import_md_push(x_pieces, kMDText, t_text, p) ||
                !import_md_push(x_pieces, kMDBracket, p, p + 1))
                return false;
            import_md_piece_t& x_bracket = x_pieces[x_pieces.Size() - 1];
            x_bracket.is_picture = p > t_line && p[-1] == '!' && p - 1 != t_escaped;
            x_bracket.before = t_bracket;
            x_bracket.depth = t_brackets++;
            t_bracket = x_pieces.Size() - 1;
            t_text = ++p;
            break;
        }

        case ']':
        {
            uindex_t t_start = t_bracket;
            bool t_is_link = false;
            if (t_start != UINDEX_MAX)
            {
                // (A link has no other link in it, but it can have pictures)
                t_bracket = x_pieces[t_start].before;
                t_brackets--;
                t_is_link = x_pieces[t_start].is_picture || x_pieces[t_start].depth >= t_dead_brackets;
                t_dead_brackets = OXTMin(t_dead_brackets, t_brackets);
            }
            const char *t_after = nil;
            if (t_is_link && p + 1 < t_end && p[1] == '(')
            {
                if (t_last_end == nil)
                    for (t_last_end = t_end; t_last_end > p && t_last_end[-1] != ')'; t_last_end--)
                        ;
                if (p + 2 < t_last_end)
                    t_after = import_md_find_address(p + 2, t_last_end, x_pieces[t_start]);
            }
            if (t_after == nil)
            {
                r_is_own = false;
                p++;
                break;
            }
            if (!import_md_push(x_pieces, kMDText, t_text, p) ||
                !import_md_push(x_pieces, kMDLinkEnd, p, p))
                return false;
            x_pieces[t_start].kind = kMDLinkStart;
            if (!x_pieces[t_start].is_picture)
                t_dead_brackets = t_brackets;
            p = t_text = t_after;
            break;
        }

        case '(':
        case ')':
            r_is_own = false;
            p++;
            break;

        default:
            p++;
            break;
        }
    }

    if (t_bracket != UINDEX_MAX)
        r_is_own = false;
    return import_md_push(x_pieces, kMDText, t_text, t_end);
}

// Whether a piece of text has nothing but white space
static bool import_md_is_blank(const import_md_piece_t& p_piece)
{
    for (uint32_t i = 0; i < p_piece.length; i++)
        if (!import_md_is_space(p_piece.start[i]))
            return false;
    return true;
}

// Pairs the stars of a line that the engine wrote. Every star is a marker
// there, and what a run of them ends and starts follows from what is open
// before it. So it reads what CommonMark has no way to say, such as a part of
// a word that is bold and has a quote at its end, and the lines of engines
// that wrote the space after a bold word inside its stars ("**Only **text").
// False if the line can't be one of these.
static bool import_md_pair_own(import_md_pieces_t& x_pieces)
{
    // What is open, as the number of its stars: 1 italic, 2 bold, 3 both
    uint32_t t_open = 0;
    // Whether the last stars are one with white space on both sides, whether
    // that is the first thing in the line, and whether there was nothing but
    // white space since then
    bool t_was_wide = false;
    bool t_was_first = false;
    bool t_is_blank = true;
    // Whether there is anything but white space in the line so far
    bool t_has_text = false;
    bool t_in_link = false;
    uint32_t t_open_before_link = 0;

    for (uindex_t i = 0; i < x_pieces.Size(); i++)
    {
        import_md_piece_t& x_piece = x_pieces[i];
        if (x_piece.kind == kMDText)
        {
            if (!import_md_is_blank(x_piece))
            {
                t_is_blank = false;
                t_has_text = true;
            }
            continue;
        }
        if (x_piece.kind == kMDCode)
        {
            t_is_blank = false;
            t_has_text = true;
            continue;
        }
        if (x_piece.kind == kMDLinkStart || x_piece.kind == kMDLinkEnd)
        {
            // What starts in a link ends in it, and no link is in another
            if ((x_piece.kind == kMDLinkStart) == t_in_link || (t_in_link && t_open != t_open_before_link))
                return false;
            t_in_link = !t_in_link;
            t_open_before_link = t_open;
            continue;
        }
        if (x_piece.kind != kMDMarkers)
            return false;

        uint32_t t_stars = x_piece.length;
        uint32_t t_now;
        if (t_stars >= t_open && t_stars - t_open <= 3 && t_stars != 2 * t_open)
            t_now = t_stars - t_open;       // all of it ends, and that starts
        else if (t_open != 3 && t_stars + t_open == 3)
            t_now = 3;                      // bold in italic, or the reverse
        else if (t_open == 3 && t_stars < 3)
            t_now = 3 - t_stars;            // one of the two ends
        else
            return false;

        // One star with white space on both sides is a sign, as in
        // "2 * 3 * 4", if the next one is such a star too and there is
        // anything between them. The first thing in a line it can be the mark
        // of a list's item, but also start italic text with four spaces
        // before it, which ends right after a word (see
        // export_md_settle_indent)
        bool t_is_wide = t_stars == 1 && x_piece.space_before && x_piece.space_after;
        if (t_was_wide && !t_is_blank && (t_is_wide || (t_was_first && x_piece.space_before)))
            return false;
        if (t_was_first && t_is_blank && (t_now & t_open) == 0)
            return false;

        x_piece.left = 0;
        x_piece.bold_ends = (t_open & 2) != 0 && (t_now & 2) == 0;
        x_piece.italic_ends = (t_open & 1) != 0 && (t_now & 1) == 0;
        x_piece.bold_starts = (t_open & 2) == 0 && (t_now & 2) != 0;
        x_piece.italic_starts = (t_open & 1) == 0 && (t_now & 1) != 0;
        t_open = t_now;
        t_was_wide = t_is_wide && t_now != 0;
        t_was_first = t_was_wide && !t_has_text;
        t_has_text = true;
        t_is_blank = true;
    }
    return t_open == 0;
}

static void import_md_unlink(import_md_pieces_t& x_pieces, uindex_t p_markers)
{
    uindex_t t_before = x_pieces[p_markers].before;
    uindex_t t_after = x_pieces[p_markers].after;
    if (t_before != UINDEX_MAX)
        x_pieces[t_before].after = t_after;
    if (t_after != UINDEX_MAX)
        x_pieces[t_after].before = t_before;
}

// Pairs the markers of one link, or those outside of all links, as the
// appendix of CommonMark does it ("process emphasis"). p_last is the last of
// them.
static void import_md_pair_level(import_md_pieces_t& x_pieces, uindex_t p_last)
{
    if (p_last == UINDEX_MAX)
        return;

    // For each kind of closing markers, where the ones start that open
    // nothing for them. They aren't looked at twice, so a line of thousands
    // of markers without a partner takes no time
    uindex_t t_bottoms[2][2][3];
    for (uindex_t i = 0; i < 2; i++)
        for (uindex_t j = 0; j < 2; j++)
            for (uindex_t k = 0; k < 3; k++)
                t_bottoms[i][j][k] = UINDEX_MAX;

    uindex_t t_closer = p_last;
    while (x_pieces[t_closer].before != UINDEX_MAX)
        t_closer = x_pieces[t_closer].before;

    while (t_closer != UINDEX_MAX)
    {
        import_md_piece_t& x_closer = x_pieces[t_closer];
        if (!x_closer.can_close)
        {
            t_closer = x_closer.after;
            continue;
        }

        uindex_t& x_bottom = t_bottoms[*x_closer.start == '_' ? 1 : 0][x_closer.can_open ? 1 : 0][x_closer.length % 3];
        uindex_t t_opener = x_closer.before;
        while (t_opener != UINDEX_MAX)
        {
            if (x_bottom != UINDEX_MAX && t_opener <= x_bottom)
            {
                t_opener = UINDEX_MAX;
                break;
            }
            // (Where both could be the other way round, as in "**a*b**",
            // their number says which belong together)
            const import_md_piece_t& t_markers = x_pieces[t_opener];
            if (t_markers.can_open && *t_markers.start == *x_closer.start &&
                !((x_closer.can_open || t_markers.can_close) && x_closer.length % 3 != 0 &&
                  (t_markers.length + x_closer.length) % 3 == 0))
                break;
            t_opener = t_markers.before;
        }

        if (t_opener == UINDEX_MAX)
        {
            x_bottom = x_closer.before;
            uindex_t t_next = x_closer.after;
            if (!x_closer.can_open)
                import_md_unlink(x_pieces, t_closer);
            t_closer = t_next;
            continue;
        }

        import_md_piece_t& x_opener = x_pieces[t_opener];
        if (x_opener.left >= 2 && x_closer.left >= 2)
        {
            x_opener.left -= 2;
            x_opener.bold_starts++;
            x_closer.left -= 2;
            x_closer.bold_ends++;
        }
        else
        {
            x_opener.left--;
            x_opener.italic_starts++;
            x_closer.left--;
            x_closer.italic_ends++;
        }

        // What is between them is text
        x_opener.after = t_closer;
        x_closer.before = t_opener;
        if (x_opener.left == 0)
            import_md_unlink(x_pieces, t_opener);
        if (x_closer.left == 0)
        {
            import_md_unlink(x_pieces, t_closer);
            t_closer = x_closer.after;
        }
    }
}

// Pairs the markers of a line by CommonMark's rules
static void import_md_pair(import_md_pieces_t& x_pieces)
{
    uindex_t t_link = UINDEX_MAX;
    uindex_t t_last = UINDEX_MAX;
    for (uindex_t i = 0; i < x_pieces.Size(); i++)
    {
        import_md_piece_t& x_piece = x_pieces[i];
        if (x_piece.kind == kMDMarkers)
        {
            x_piece.left = x_piece.length;
            x_piece.bold_ends = x_piece.italic_ends = 0;
            x_piece.bold_starts = x_piece.italic_starts = 0;
            x_piece.before = t_last;
            x_piece.after = UINDEX_MAX;
            if (t_last != UINDEX_MAX)
                x_pieces[t_last].after = i;
            t_last = i;
        }
        else if (x_piece.kind == kMDLinkStart)
        {
            x_piece.before = t_link;
            x_piece.after = t_last;
            t_link = i;
            t_last = UINDEX_MAX;
        }
        else if (x_piece.kind == kMDLinkEnd)
        {
            import_md_pair_level(x_pieces, t_last);
            t_last = x_pieces[t_link].after;
            t_link = x_pieces[t_link].before;
        }
    }
    import_md_pair_level(x_pieces, t_last);
}

// The text of a line that has the same style, which goes into the field as
// one piece
struct import_md_run_t
{
    OXTAutoArray<char> text;
    bool is_bold = false;
    bool is_italic = false;
    bool is_code = false;
    uindex_t link = UINDEX_MAX;
};

static void import_md_emit_run(import_md_t& ctxt, const import_md_pieces_t& p_pieces,
                               import_md_run_t& x_run,
                               const OXTFieldCharacterStyle& p_base_style)
{
    if (x_run.text.Size() == 0)
        return;

    OXTFieldCharacterStyle t_style = p_base_style;
    if (x_run.is_bold || x_run.is_italic)
    {
        // OXT-Beyond: from the plain style when there is none yet, and bold
        //   by its weight alone, as the htmlText importer does
        //   (import_html_add_textstyle_to_style): italic alone had no weight
        //   at all
        uint32_t t_text_style = p_base_style.has_text_style ? p_base_style.text_style : FA_DEFAULT_STYLE;
        if (x_run.is_bold)
            t_text_style = (t_text_style & ~FA_WEIGHT) | (FA_BOLD & FA_WEIGHT);
        if (x_run.is_italic)
            t_text_style |= FA_ITALIC;
        t_style.has_text_style = true;
        t_style.text_style = (uint2)t_text_style;
    }
    if (x_run.is_code)
    {
        t_style.has_text_font = true;
        t_style.text_font = OXTNAME("Courier");
    }

    OXTAutoStringRef t_address;
    if (x_run.link != UINDEX_MAX)
    {
        if (!import_md_create_address(p_pieces[x_run.link], &t_address))
        {
            ctxt.has_failed = true;
            return;
        }
        t_style.has_link_text = true;
        t_style.link_text = *t_address;
    }

    import_md_emit_plain(ctxt, x_run.text.Ptr(), x_run.text.Size(), t_style);
    x_run.text.Delete();
}

static void import_md_inline(import_md_t& ctxt,
                              const char *p, uint32_t len,
                              const OXTFieldCharacterStyle& base_style)
{
    import_md_pieces_t t_pieces;
    bool t_is_own;
    if (!import_md_take_apart(p, len, t_pieces, t_is_own))
    {
        ctxt.has_failed = true;
        return;
    }
    if (!t_is_own || !import_md_pair_own(t_pieces))
        import_md_pair(t_pieces);

    import_md_run_t t_run;
    uint32_t t_bold = 0;
    uint32_t t_italic = 0;
    uindex_t t_link = UINDEX_MAX;
    uindex_t t_links = 0;
    for (uindex_t i = 0; i < t_pieces.Size() && !ctxt.has_failed; i++)
    {
        const import_md_piece_t& t_piece = t_pieces[i];
        uint32_t t_length = t_piece.length;
        if (t_piece.kind == kMDLinkStart)
        {
            // (A picture in a link leads to where the link does)
            if (t_links++ == 0)
                t_link = i;
            continue;
        }
        if (t_piece.kind == kMDLinkEnd)
        {
            if (--t_links == 0)
                t_link = UINDEX_MAX;
            continue;
        }
        if (t_piece.kind == kMDMarkers)
        {
            t_bold -= t_piece.bold_ends;
            t_italic -= t_piece.italic_ends;
            t_length = t_piece.left;
        }

        if (t_length > 0)
        {
            bool t_is_code = t_piece.kind == kMDCode;
            if (t_run.is_bold != (t_bold > 0) || t_run.is_italic != (t_italic > 0) ||
                t_run.is_code != t_is_code || t_run.link != t_link)
            {
                import_md_emit_run(ctxt, t_pieces, t_run, base_style);
                t_run.is_bold = t_bold > 0;
                t_run.is_italic = t_italic > 0;
                t_run.is_code = t_is_code;
                t_run.link = t_link;
            }
            uindex_t t_size = t_run.text.Size();
            if (!t_run.text.Extend(t_size + t_length))
            {
                ctxt.has_failed = true;
                return;
            }
            memcpy(t_run.text.Ptr() + t_size, t_piece.start, t_length);
        }

        if (t_piece.kind == kMDMarkers)
        {
            t_bold += t_piece.bold_starts;
            t_italic += t_piece.italic_starts;
        }
    }
    import_md_emit_run(ctxt, t_pieces, t_run, base_style);
}

// Emit a complete paragraph from a line range with the given paragraph and
// character base styles.
static void import_md_paragraph(import_md_t& ctxt,
                                  const char *content, uint32_t content_len,
                                  const OXTFieldParagraphStyle *para_style,
                                  const OXTFieldCharacterStyle *char_style)
{
    import_md_begin_paragraph(ctxt, para_style, char_style);
    OXTFieldCharacterStyle base;
    if (char_style != nil)
        base = *char_style;
    else
        memset(&base, 0, sizeof(base));
    import_md_inline(ctxt, content, content_len, base);
    import_md_end_paragraph(ctxt);
}

// OXT-Beyond: a line of a code block, as it is: in Courier, with no
//   Markdown read inside it, and an empty line kept as an empty line of the
//   field (HyperXTalk read emphasis and the like inside code, and left an
//   empty line of code out)
static void import_md_code_paragraph(import_md_t& ctxt,
                                     const char *content, uint32_t content_len)
{
    OXTFieldCharacterStyle cs;
    memset(&cs, 0, sizeof(cs));
    cs.has_text_font = true;
    cs.text_font = OXTValueRetain(OXTNAME("Courier"));
    import_md_begin_paragraph(ctxt, nil, &cs);
    if (content_len == 0 && ctxt.need_paragraph)
    {
        ctxt.field->importparagraph(ctxt.paragraphs, nil);
        ctxt.need_paragraph = false;
    }
    import_md_emit_plain(ctxt, content, content_len, cs);
    import_md_end_paragraph(ctxt);
    OXTValueRelease(cs.text_font);
}

// Strip trailing whitespace from a line (in-place via adjusting length).
static uint32_t rtrim(const char *p, uint32_t len)
{
    while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t'))
        len--;
    return len;
}

OXTParagraph *OXTField::importmarkdowntext(OXTStringRef p_text)
{
    // Work in UTF-8 throughout.
    OXTAutoMallocPointer<char> t_utf8;
    uindex_t t_utf8_len;
    if (!OXTStringConvertToUTF8(p_text, &t_utf8, t_utf8_len))
        return nil;

    import_md_t ctxt;
    memset(&ctxt, 0, sizeof(import_md_t));
    ctxt.field          = this;
    ctxt.need_paragraph = true;

    const char *text = *t_utf8;
    const char *end  = text + t_utf8_len;
    const char *line = text;

    // ── Line-by-line block parser ────────────────────────────────────────────
    while (line < end || (line == end && !ctxt.need_paragraph))
    {
        if (!OXTMemoryHasRoom())
            ctxt.has_failed = true;
        if (line >= end || ctxt.has_failed)
            break;

        // Find end of line.
        const char *line_end = line;
        while (line_end < end && *line_end != '\n' && *line_end != '\r')
            line_end++;

        const char *raw_line     = line;
        uint32_t    raw_line_len = (uint32_t)(line_end - line);
        uint32_t    trimmed_len  = rtrim(line, raw_line_len);

        // Advance line pointer past line ending.
        const char *next_line = line_end;
        if (next_line < end && *next_line == '\r') next_line++;
        if (next_line < end && *next_line == '\n') next_line++;

        // ── Fenced code block ────────────────────────────────────────────────
        if (ctxt.in_fenced_code)
        {
            // Check for closing fence.
            if (trimmed_len >= ctxt.fence_len && raw_line[0] == ctxt.fence_char)
            {
                uint32_t cnt = count_repeat(raw_line, line_end, ctxt.fence_char);
                if (cnt >= ctxt.fence_len)
                {
                    ctxt.in_fenced_code = false;
                    import_md_end_paragraph(ctxt);
                    line = next_line;
                    continue;
                }
            }

            // Inside code block: emit as monospace, no inline parsing.
            import_md_code_paragraph(ctxt, raw_line, raw_line_len);
            line = next_line;
            continue;
        }

        // ── Opening fence ────────────────────────────────────────────────────
        if (trimmed_len >= 3 && (raw_line[0] == '`' || raw_line[0] == '~'))
        {
            char fc = raw_line[0];
            uint32_t fc_len = count_repeat(raw_line, line_end, fc);
            // OXT-Beyond: as in CommonMark, a run of backticks with another
            //   backtick after it on the line is no fence (a code span the
            //   exporter wrote can start with three)
            if (fc == '`')
                for (const char *q = raw_line + fc_len; q < line_end; q++)
                    if (*q == '`')
                    {
                        fc_len = 0;
                        break;
                    }
            if (fc_len >= 3)
            {
                ctxt.in_fenced_code = true;
                ctxt.fence_char     = fc;
                ctxt.fence_len      = fc_len;
                line = next_line;
                continue;
            }
        }

        // ── Blank line ───────────────────────────────────────────────────────
        if (trimmed_len == 0)
        {
            if (!ctxt.need_paragraph)
                import_md_end_paragraph(ctxt);
            line = next_line;
            continue;
        }

        const char *p = raw_line;

        // ── ATX heading: # through ###### ────────────────────────────────────
        if (p[0] == '#')
        {
            uint32_t level = count_repeat(p, line_end, '#');
            if (level <= 6 && (uint32_t)(line_end - p) > level && p[level] == ' ')
            {
                const char *content     = p + level + 1;
                // OXT-Beyond: "# " has no text (trimmed_len is the level
                //   alone), which made this length wrap round below zero
                uint32_t    content_len = trimmed_len > level + 1 ? trimmed_len - level - 1 : 0;
                // Strip trailing # markers.
                // OXT-Beyond: only a run of #s after a space, or that is the
                //   whole text, closes the heading, so "# C#" keeps its "#"
                uint32_t t_closed = content_len;
                while (t_closed > 0 && content[t_closed - 1] == '#') t_closed--;
                if (t_closed < content_len &&
                    (t_closed == 0 || content[t_closed - 1] == ' ' || content[t_closed - 1] == '\t'))
                    content_len = t_closed;
                content_len = rtrim(content, content_len);

                OXTFieldParagraphStyle para;
                memset(&para, 0, sizeof(para));

                OXTFieldCharacterStyle cs;
                memset(&cs, 0, sizeof(cs));
                cs.has_text_style = true;
                cs.text_style     = FA_BOLD;
                if (level == 5) cs.text_style |= FA_ITALIC;
                cs.has_text_size  = true;
                cs.text_size      = s_md_heading_sizes[level - 1];

                import_md_paragraph(ctxt, content, content_len, &para, &cs);
                line = next_line;
                continue;
            }
        }

        // ── Blockquote: > ────────────────────────────────────────────────────
        if (p[0] == '>')
        {
            const char *content = p + 1;
            if (content < line_end && *content == ' ') content++;
            uint32_t content_len = (uint32_t)(line_end - content);

            OXTFieldParagraphStyle para;
            memset(&para, 0, sizeof(para));
            para.has_left_indent = true;
            para.left_indent     = 30;

            import_md_paragraph(ctxt, content, content_len, &para, nil);
            line = next_line;
            continue;
        }

        // ── Unordered list: -, *, + ──────────────────────────────────────────
        if ((p[0] == '-' || p[0] == '*' || p[0] == '+') &&
            (uint32_t)(line_end - p) > 1 && p[1] == ' ')
        {
            // Distinguish from horizontal rules (--- etc.)
            bool is_hr = false;
            if (p[0] == '-' || p[0] == '*')
            {
                uint32_t hr_count = 0;
                bool only_delim = true;
                for (const char *q = p; q < line_end; q++)
                {
                    if (*q == p[0]) hr_count++;
                    else if (*q != ' ') { only_delim = false; break; }
                }
                if (only_delim && hr_count >= 3 && p[1] != ' ') is_hr = true;
            }

            if (!is_hr)
            {
                const char *content     = p + 2;
                uint32_t    content_len = (uint32_t)(line_end - content);

                OXTFieldParagraphStyle para;
                memset(&para, 0, sizeof(para));
                para.has_list_style = true;
                para.list_style     = kOXTParagraphListStyleDisc;
                para.list_depth     = 0;

                import_md_paragraph(ctxt, content, content_len, &para, nil);
                line = next_line;
                continue;
            }
        }

        // ── Ordered list: N. ─────────────────────────────────────────────────
        if (p[0] >= '1' && p[0] <= '9')
        {
            const char *np = p;
            while (np < line_end && *np >= '0' && *np <= '9') np++;
            if (np < line_end && *np == '.' && np + 1 < line_end && np[1] == ' ')
            {
                uint32_t idx = (uint32_t)strtoul(p, nil, 10);
                const char *content     = np + 2;
                uint32_t    content_len = (uint32_t)(line_end - content);

                OXTFieldParagraphStyle para;
                memset(&para, 0, sizeof(para));
                para.has_list_style = true;
                para.list_style     = kOXTParagraphListStyleNumeric;
                para.list_depth     = 0;
                para.has_list_index = true;
                para.list_index     = (uint16_t)idx;

                import_md_paragraph(ctxt, content, content_len, &para, nil);
                line = next_line;
                continue;
            }
        }

        // ── Indented code block (4 spaces or 1 tab) ──────────────────────────
        if ((raw_line_len >= 4 && p[0] == ' ' && p[1] == ' ' && p[2] == ' ' && p[3] == ' ') ||
            (raw_line_len >= 1 && p[0] == '\t'))
        {
            const char *content     = (p[0] == '\t') ? p + 1 : p + 4;
            uint32_t    content_len = (uint32_t)(line_end - content);

            import_md_code_paragraph(ctxt, content, content_len);
            line = next_line;
            continue;
        }

        // ── Horizontal rule: ---, ***, ___ ───────────────────────────────────
        {
            char hc = p[0];
            if (trimmed_len >= 3 && (hc == '-' || hc == '*' || hc == '_'))
            {
                uint32_t hr_count = 0;
                bool only_hr = true;
                for (const char *q = p; q < p + trimmed_len; q++)
                {
                    if (*q == hc) hr_count++;
                    else if (*q != ' ') { only_hr = false; break; }
                }
                if (only_hr && hr_count >= 3)
                {
                    // Emit an empty paragraph as a visual separator.
                    OXTFieldParagraphStyle para;
                    memset(&para, 0, sizeof(para));
                    import_md_begin_paragraph(ctxt, &para, nil);
                    import_md_end_paragraph(ctxt);
                    line = next_line;
                    continue;
                }
            }
        }

        // ── Setext heading: underline with == or -- ───────────────────────────
        // Peek at the next line to detect "text\n====" or "text\n----".
        if (next_line < end)
        {
            const char *ul     = next_line;
            const char *ul_end = ul;
            while (ul_end < end && *ul_end != '\n' && *ul_end != '\r') ul_end++;
            uint32_t ul_len = rtrim(ul, (uint32_t)(ul_end - ul));

            if (ul_len >= 1 && (ul[0] == '=' || ul[0] == '-'))
            {
                bool all_same = true;
                char uc = ul[0];
                for (uint32_t i = 0; i < ul_len; i++)
                    if (ul[i] != uc) { all_same = false; break; }

                if (all_same)
                {
                    uint32_t level = (uc == '=') ? 1 : 2;

                    OXTFieldParagraphStyle para;
                    memset(&para, 0, sizeof(para));

                    OXTFieldCharacterStyle cs;
                    memset(&cs, 0, sizeof(cs));
                    cs.has_text_style = true;
                    cs.text_style     = FA_BOLD;
                    cs.has_text_size  = true;
                    cs.text_size      = s_md_heading_sizes[level - 1];

                    import_md_paragraph(ctxt, p, trimmed_len, &para, &cs);

                    // Advance past the underline line too.
                    const char *after_ul = ul_end;
                    if (after_ul < end && *after_ul == '\r') after_ul++;
                    if (after_ul < end && *after_ul == '\n') after_ul++;
                    line = after_ul;
                    continue;
                }
            }
        }

        // ── Regular paragraph ─────────────────────────────────────────────────
        // Each source line becomes its own field paragraph.  Blank lines are
        // already handled above (they set need_paragraph = true, which is a
        // no-op if it's already true after the previous line ended).
        {
            if (ctxt.need_paragraph)
            {
                OXTFieldParagraphStyle para;
                memset(&para, 0, sizeof(para));
                ctxt.para_style     = para;
                ctxt.has_para_style = false;
                memset(&ctxt.char_style, 0, sizeof(ctxt.char_style));
            }

            OXTFieldCharacterStyle base;
            memset(&base, 0, sizeof(base));
            import_md_inline(ctxt, p, trimmed_len, base);
            import_md_end_paragraph(ctxt);
        }

        line = next_line;
    }

    // Flush any trailing content.
    if (!ctxt.need_paragraph)
        import_md_end_paragraph(ctxt);

    OXTMemoryDeleteArray(ctxt.bytes);
    if (ctxt.has_failed)
    {
        OXTFieldFreeParagraphs(ctxt.paragraphs);
        return nil;
    }

    // Guarantee at least one paragraph.
    if (ctxt.paragraphs == nil)
    {
        OXTFieldParagraphStyle para;
        memset(&para, 0, sizeof(para));
        importparagraph(ctxt.paragraphs, &para);
    }

    return ctxt.paragraphs;
}

////////////////////////////////////////////////////////////////////////////////
// EXPORTER
////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: what a run has in Markdown, as the number of its stars
enum
{
    kMDItalic = 1,
    kMDBold = 2,
};

// OXT-Beyond: a part of a paragraph that has one style in Markdown. A
//   paragraph is written when all of its runs are known (HyperXTalk wrote each
//   as it came), as stars are markers only for what is on both sides of them.
struct export_md_run_t
{
    OXTRange range;
    uint32_t marks;
    bool is_code;
    // Whether the white space it starts with is written inside its stars
    bool has_inner_space;
    // Whether the text right before it is no code, in the same link or in
    // none as it is, and ends with a letter (see export_md_has_letter)
    bool is_after_letter;
    // The address of the link that it is in, or nil
    OXTStringRef link;
    // In the first run of a link: the stars that can be around all of it
    uint32_t around;
};

struct export_md_t
{
    OXTTextWriter text;              // the output
    uint32_t    ordered_index = 0;  // running counter for ordered list items
    bool        is_first_para = true;  // whether this is the first paragraph emitted

    // OXT-Beyond: the paragraph that is being written: its text, its runs (the
    //   first run_count of them), and whether it has something before its
    //   text, such as "- " or "> "
    OXTStringRef para_text = nil;
    OXTAutoArray<export_md_run_t> runs;
    uindex_t run_count = 0;
    bool has_prefix = false;

    // OXT-Beyond: what of the paragraph has not been written yet: white
    //   space, which has its place outside of the stars that end or start
    //   beside it, or code, which gets its backticks when all of it is known
    OXTRange spaces = { 0, 0 };
    OXTRange code = { 0, 0 };

    // OXT-Beyond: the stars that are open, and which of them were the last
    //   to be opened (0 if it was both at once); what a heading says already;
    //   and the link that is open, with the stars that were open before it
    uint32_t open = 0;
    uint32_t innermost = 0;
    uint32_t implied = 0;
    OXTStringRef link = nil;
    uint32_t link_open = 0;

    // OXT-Beyond: the run of stars that was written last: where the output
    //   ended after it, and how many they are; and how many were in the run
    //   that started the innermost of what is open
    uindex_t stars_end = 0;
    uint32_t stars = 0;
    uint32_t open_stars = 0;

    // OXT-Beyond: where the output is as long as it is at the start of a
    //   line that could start a block (UINDEX_MAX where nothing can), and the
    //   index in the paragraph's text of a "." or "#" to escape (UINDEX_MAX
    //   for none)
    uindex_t para_start = 0;
    uindex_t escape_at = UINDEX_MAX;

    // OXT-Beyond: what export_md_scan_paragraphs found for each paragraph
    //   and which of them this pass is at;
    //   whether the paragraph being written is a line of a fenced code
    //   block, and the length of that block's fence; what kind of list
    //   item the last paragraph written was (0 none, 1 bulleted, 2 numbered)
    struct export_md_scan_t *scan = nullptr;
    uindex_t para_index = 0;
    bool in_code_block = false;
    uint32_t fence_len = 0;
    uint8_t prev_list_kind = 0;
};

// OXT-Beyond: a first pass over the paragraphs finds the lines of code
//   that are written as one fenced block: two or more paragraphs in a row
//   whose every run is in Courier, with any empty paragraphs between them.
//   HyperXTalk wrote each such paragraph as a code span, with a blank line
//   between it and the next, so a block of code came back as lines of
//   inline code, and an empty line inside it was lost (Markdown reads a
//   blank line as nothing). In a fence, the reader keeps every line as it
//   is, empty ones too, so the field comes back as it was.
//   It finds the headings too: what is bold and of a heading's size from its
//   first letter to its last. HyperXTalk looked at the first letter alone,
//   so a line that began with a large word was a heading, and one that had
//   a large word after plain text got its "#"s in the middle.
enum export_md_kind_t
{
    kMDParaEmpty,   // no runs (so far)
    kMDParaCode,    // every run in Courier, no link
    kMDParaOther,   // anything else, list items and quotes among them
};

enum export_md_block_t
{
    kMDBlockNone,
    kMDBlockFirst,
    kMDBlockInside,
    kMDBlockLast,
};

struct export_md_para_t
{
    uint8_t kind;
    uint8_t block;
    // The backticks the paragraph starts with (while ticks_open), and for
    // the first paragraph of a block, the length of its fence
    uint32_t ticks;
    bool ticks_open;
    // The level of a heading, or 0, and whether that is settled (no heading
    // can be here, or its first letters were seen)
    uint32_t level;
    bool level_known;
};

// What the first pass finds
struct export_md_scan_t
{
    OXTAutoArray<export_md_para_t> paras;
};

// (A heading in Courier is a heading)
static bool export_md_is_code_line(const export_md_para_t& p_para)
{
    return p_para.kind == kMDParaCode && p_para.level == 0;
}

// The stars of a run (see kMDItalic and kMDBold)
static uint32_t export_md_marks(const OXTFieldExportEventData& p_data)
{
    const OXTFieldCharacterStyle& cs = p_data.character_style;
    if (!p_data.has_character_style || !cs.has_text_style)
        return 0;
    return ((cs.text_style & FA_WEIGHT) == (FA_BOLD & FA_WEIGHT) ? kMDBold : 0) |
           ((cs.text_style & (FA_ITALIC | FA_OBLIQUE)) != 0 ? kMDItalic : 0);
}

static bool export_md_is_code(const OXTFieldExportEventData& p_data)
{
    const OXTFieldCharacterStyle& cs = p_data.character_style;
    return p_data.has_character_style && cs.has_text_font &&
           OXTNameIsEqualToCaseless(cs.text_font, OXTNAME("Courier"));
}

static OXTStringRef export_md_link(const OXTFieldExportEventData& p_data)
{
    return p_data.has_character_style && p_data.character_style.has_link_text ?
                p_data.character_style.link_text : nil;
}

static bool export_md_is_same_link(OXTStringRef p_link, OXTStringRef p_other_link)
{
    return p_link == p_other_link ||
           (p_link != nil && p_other_link != nil &&
            OXTStringIsEqualTo(p_link, p_other_link, kOXTStringOptionCompareExact));
}

static uindex_t export_md_end_of(const OXTRange& p_range)
{
    return p_range.offset + p_range.length;
}

// Where the white space ends that a part of the text starts with
static uindex_t export_md_skip_spaces(OXTStringRef p_text, uindex_t p_start, uindex_t p_end)
{
    while (p_start < p_end && OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(p_text, p_start)))
        p_start++;
    return p_start;
}

static bool export_md_is_blank(OXTStringRef p_text, const OXTRange& p_range)
{
    return export_md_skip_spaces(p_text, p_range.offset, export_md_end_of(p_range)) == export_md_end_of(p_range);
}

static bool export_md_scan_paragraphs(void *p_context,
                                      OXTFieldExportEventType p_event,
                                      const OXTFieldExportEventData& p_data)
{
    OXTAutoArray<export_md_para_t>& x_paras = ((export_md_scan_t *)p_context)->paras;

    if (p_event == kOXTFieldExportEventBeginParagraph)
    {
        export_md_para_t t_para;
        memset(&t_para, 0, sizeof(t_para));
        t_para.block = kMDBlockNone;
        t_para.ticks_open = true;

        // A list item (or a paragraph that goes on from one) and a quote
        // keep their own prefixes: never code, and never a heading (but what
        // goes on from an item has no prefix)
        const OXTFieldParagraphStyle& ps = p_data.paragraph_style;
        if (p_data.has_paragraph_style &&
            (ps.has_list_style || (ps.has_left_indent && ps.left_indent > 0)))
        {
            t_para.kind = kMDParaOther;
            t_para.level_known = !ps.has_list_style || ps.list_style != kOXTParagraphListStyleSkip;
        }
        else
            t_para.kind = kMDParaEmpty;
        return x_paras.Push(t_para);
    }

    if ((p_event != kOXTFieldExportEventNativeRun &&
         p_event != kOXTFieldExportEventUnicodeRun) || x_paras.Size() == 0)
        return true;

    export_md_para_t& t_para = x_paras[x_paras.Size() - 1];

    // (White space looks the same in any style)
    if ((!t_para.level_known || t_para.level > 0) && !export_md_is_blank(p_data.m_text, p_data.m_range))
    {
        uint32_t t_level = 0;
        if (p_data.has_character_style && p_data.character_style.has_text_size &&
            (export_md_marks(p_data) & kMDBold) != 0)
            t_level = md_size_to_heading_level(p_data.character_style.text_size);
        t_para.level = !t_para.level_known || t_level == t_para.level ? t_level : 0;
        t_para.level_known = true;
    }

    if (t_para.kind == kMDParaOther)
        return true;
    if (!export_md_is_code(p_data) || export_md_link(p_data) != nil)
    {
        t_para.kind = kMDParaOther;
        return true;
    }

    t_para.kind = kMDParaCode;
    for (uindex_t i = p_data.m_range.offset; t_para.ticks_open && i < export_md_end_of(p_data.m_range); i++)
    {
        if (OXTStringGetCharAtIndex(p_data.m_text, i) == '`')
            t_para.ticks++;
        else
            t_para.ticks_open = false;
    }
    return true;
}

// Marks the blocks: from a code paragraph to the last code paragraph that
// follows it with nothing but code and empty paragraphs between. A block's
// fence is longer than the run of backticks any of its lines starts with,
// which would otherwise close it, and three at least.
static void export_md_find_blocks(OXTAutoArray<export_md_para_t>& x_paras)
{
    uindex_t i = 0;
    while (i < x_paras.Size())
    {
        if (!export_md_is_code_line(x_paras[i]))
        {
            i++;
            continue;
        }

        uindex_t t_last = i;
        uint32_t t_ticks = x_paras[i].ticks;
        for (uindex_t j = i + 1; j < x_paras.Size(); j++)
            if (export_md_is_code_line(x_paras[j]))
            {
                t_last = j;
                if (x_paras[j].ticks > t_ticks)
                    t_ticks = x_paras[j].ticks;
            }
            else if (x_paras[j].kind != kMDParaEmpty)
                break;

        if (t_last > i)
        {
            x_paras[i].block = kMDBlockFirst;
            for (uindex_t j = i + 1; j < t_last; j++)
                x_paras[j].block = kMDBlockInside;
            x_paras[t_last].block = kMDBlockLast;
            x_paras[i].ticks = t_ticks + 1 > 3 ? t_ticks + 1 : 3;
        }
        i = t_last + 1;
    }
}

// Append a C-string literal to the output.
static void export_md_append(export_md_t& ctxt, const char *p_cstr)
{
    ctxt.text.Append(p_cstr);
}

static void export_md_append_chars(export_md_t& ctxt, char p_char, uint32_t p_count)
{
    for (uint32_t i = 0; i < p_count; i++)
        ctxt.text.AppendChar(p_char);
}

// Emit a substring of the field text, escaping Markdown special characters.
static void export_md_emit_text(export_md_t& ctxt,
                                 OXTStringRef p_text, OXTRange p_range)
{
    for (uindex_t i = p_range.offset; i < p_range.offset + p_range.length; i++)
    {
        unichar_t ch = OXTStringGetCharAtIndex(p_text, i);

        // Escape characters that would be interpreted as Markdown syntax.
        // OXT-Beyond: and the "." of a number that would start a list, or the
        //   last "#" of a heading
        switch (ch)
        {
            case '\\': case '*': case '_': case '`':
            case '[':  case ']': case '(':  case ')':
                ctxt.text.AppendChar('\\');
                break;
            default:
                if (i == ctxt.escape_at)
                    ctxt.text.AppendChar('\\');
                break;
        }
        ctxt.text.AppendChar(ch);
    }
}

// Whether a mark such as "-" or "#" has its end here
static bool export_md_is_mark_end(OXTStringRef p_text, uindex_t p_index, uindex_t p_end)
{
    return p_index == p_end || OXTStringGetCharAtIndex(p_text, p_index) == ' ' ||
           OXTStringGetCharAtIndex(p_text, p_index) == '\t';
}

// OXT-Beyond: escape what would start a block when this text begins a
// line: "#" to "######" and a space (a heading), ">" (a quote), "-" or "+" and
// a space (a list item), "---" and the like (a rule), "~~~" (a fence), and
// digits, "." and a space (a numbered item). "*", "_" and "`" are escaped
// wherever they are. The importer reads each escaped character back as itself.
// (For four spaces or a tab, see export_md_settle_indent.)
// After other spaces, after a list's mark and after a ">" nothing is escaped:
// the importer shows a list in a list, or a heading in a quote, as the text
// that it is written with, and it goes back as what it was.
// The range goes to the end of the paragraph, as what follows such a
// character can have another color or style.
static void export_md_escape_block_start(export_md_t& ctxt,
                                          OXTStringRef p_text, uindex_t p_start, uindex_t p_end)
{
    if (ctxt.text.GetLength() != ctxt.para_start || p_start == p_end)
        return;
    ctxt.para_start = UINDEX_MAX;

    unichar_t t_first = OXTStringGetCharAtIndex(p_text, p_start);

    // How many of the first character there are, and whether white space (or
    // the end, as of an empty item) follows them
    uindex_t t_run = p_start;
    while (t_run < p_end && OXTStringGetCharAtIndex(p_text, t_run) == t_first)
        t_run++;
    uindex_t t_count = t_run - p_start;
    bool t_is_mark = export_md_is_mark_end(p_text, t_run, p_end);

    bool t_escape = false;
    if (t_first == '>')
        t_escape = true;
    else if (t_first == '#')
        t_escape = t_count <= 6 && t_is_mark;
    else if (t_first == '+')
        t_escape = t_count == 1 && t_is_mark;
    else if (t_first == '~')
        t_escape = t_count >= 3;
    else if (t_first == '-')
    {
        // a list item ("- "), or a rule ("---", "- - -")
        if (t_count == 1 && t_is_mark)
            t_escape = true;
        else
        {
            uindex_t t_dashes = 0;
            t_escape = true;
            for (uindex_t i = p_start; i < p_end; i++)
            {
                unichar_t t_char = OXTStringGetCharAtIndex(p_text, i);
                if (t_char == '-')
                    t_dashes++;
                else if (t_char != ' ' && t_char != '\t')
                {
                    t_escape = false;
                    break;
                }
            }
            t_escape = t_escape && t_dashes >= 3;
        }
    }
    else if (t_first >= '0' && t_first <= '9')
    {
        uindex_t i = p_start;
        while (i < p_end && OXTStringGetCharAtIndex(p_text, i) >= '0' && OXTStringGetCharAtIndex(p_text, i) <= '9')
            i++;
        if (i < p_end && OXTStringGetCharAtIndex(p_text, i) == '.' && export_md_is_mark_end(p_text, i + 1, p_end))
            ctxt.escape_at = i;
    }

    if (t_escape)
        export_md_append(ctxt, "\\");
}

// OXT-Beyond: a code span whose run of backticks is longer than any in its
//   text, with a space inside each end when the text starts or ends with a
//   backtick (or starts and ends with a space, which the reader takes off
//   unless there are only spaces),
//   so that the text comes back as it was (HyperXTalk put one backtick on
//   each side of any text)
static void export_md_emit_code_span(export_md_t& ctxt,
                                     OXTStringRef p_text, OXTRange p_range)
{
    uindex_t t_longest = 0;
    uindex_t t_run = 0;
    bool t_is_blank = true;
    for (uindex_t i = p_range.offset; i < p_range.offset + p_range.length; i++)
    {
        unichar_t t_char = OXTStringGetCharAtIndex(p_text, i);
        t_is_blank = t_is_blank && t_char == ' ';
        if (t_char == '`')
        {
            if (++t_run > t_longest)
                t_longest = t_run;
        }
        else
            t_run = 0;
    }

    bool t_pad = false;
    if (p_range.length > 0)
    {
        unichar_t t_first = OXTStringGetCharAtIndex(p_text, p_range.offset);
        unichar_t t_last = OXTStringGetCharAtIndex(p_text, p_range.offset + p_range.length - 1);
        t_pad = t_first == '`' || t_last == '`' ||
                (t_first == ' ' && t_last == ' ' && !t_is_blank);
    }

    export_md_append_chars(ctxt, '`', t_longest + 1);
    if (t_pad)
        ctxt.text.AppendChar(' ');
    ctxt.text.AppendSubstring(p_text, p_range);
    if (t_pad)
        ctxt.text.AppendChar(' ');
    export_md_append_chars(ctxt, '`', t_longest + 1);
}

// OXT-Beyond: the address of a link. Any text can be one in a field. One
//   with a space, or with a parenthesis that has no partner, is between "<"
//   and ">" in Markdown (HyperXTalk wrote it as it is, which ended at its
//   first ")" when it was read, and is no link elsewhere).
static void export_md_emit_address(export_md_t& ctxt, OXTStringRef p_address)
{
    uindex_t t_length = OXTStringGetLength(p_address);
    uindex_t t_open = 0;
    bool t_is_bare = true;
    for (uindex_t i = 0; i < t_length && t_is_bare; i++)
    {
        unichar_t t_char = OXTStringGetCharAtIndex(p_address, i);
        unichar_t t_next = i + 1 < t_length ? OXTStringGetCharAtIndex(p_address, i + 1) : ')';
        if (t_char <= ' ' || t_char == 127 || (t_char == '<' && i == 0) ||
            (t_char == '\\' && t_next < 127 && import_md_is_ascii_punctuation((char)t_next)) ||
            (t_char == ')' && t_open == 0) ||
            (t_char == '(' && t_open == kMDMaxParentheses))
            t_is_bare = false;
        else if (t_char == '(')
            t_open++;
        else if (t_char == ')')
            t_open--;
    }
    if (t_is_bare && t_open == 0)
    {
        ctxt.text.Append(p_address);
        return;
    }

    ctxt.text.AppendChar('<');
    for (uindex_t i = 0; i < t_length; i++)
    {
        unichar_t t_char = OXTStringGetCharAtIndex(p_address, i);
        unichar_t t_next = i + 1 < t_length ? OXTStringGetCharAtIndex(p_address, i + 1) : '>';
        if (t_char == '\n' || t_char == '\r')
        {
            // (A link is in one line)
            export_md_append(ctxt, t_char == '\n' ? "&#10;" : "&#13;");
            continue;
        }
        if (t_char == '<' || t_char == '>' ||
            (t_char == '\\' && t_next < 127 && import_md_is_ascii_punctuation((char)t_next)))
            ctxt.text.AppendChar('\\');
        ctxt.text.AppendChar(t_char);
    }
    ctxt.text.AppendChar('>');
}

static void export_md_append_stars(export_md_t& ctxt, uint32_t p_count)
{
    if (ctxt.text.GetLength() != ctxt.stars_end)
        ctxt.stars = 0;
    export_md_append_chars(ctxt, '*', p_count);
    ctxt.stars += p_count;
    ctxt.stars_end = ctxt.text.GetLength();
}

// OXT-Beyond: ends the emphasis that the text after this has not got. What
//   was started inside of it ends first (and starts again after it).
static void export_md_end_emphasis(export_md_t& ctxt, uint32_t p_marks)
{
    uint32_t t_ends = ctxt.open & ~p_marks;
    if (t_ends == 0)
        return;
    if (ctxt.innermost != 0 && ctxt.innermost != t_ends)
        t_ends = ctxt.open;
    export_md_append_stars(ctxt, t_ends);
    ctxt.open &= ~t_ends;
    ctxt.innermost = ctxt.open;
}

// OXT-Beyond: starts the emphasis of the text after this. Between two letters
//   stars can end emphasis too, and CommonMark's rule for which of the two
//   they do ("multiple of 3") looks at how many there are. Where they would
//   end what is open, all of it ends, and starts again.
static void export_md_start_emphasis(export_md_t& ctxt, uint32_t p_marks, bool p_in_word)
{
    uint32_t t_starts = p_marks & ~ctxt.open;
    if (t_starts == 0)
        return;
    if (p_in_word && ctxt.open != 0 && (ctxt.open & ctxt.link_open) == 0 &&
        (ctxt.open_stars + t_starts) % 3 != 0)
    {
        export_md_end_emphasis(ctxt, 0);
        t_starts = p_marks;
    }
    export_md_append_stars(ctxt, t_starts);
    ctxt.open |= t_starts;
    ctxt.innermost = t_starts == (kMDBold | kMDItalic) ? 0 : t_starts;
    ctxt.open_stars = ctxt.stars;
}

// OXT-Beyond: writes the code, and the white space, that is still to come
static void export_md_flush_code(export_md_t& ctxt)
{
    if (ctxt.code.length > 0)
        export_md_emit_code_span(ctxt, ctxt.para_text, ctxt.code);
    ctxt.code.length = 0;
}

static void export_md_flush_spaces(export_md_t& ctxt)
{
    if (ctxt.spaces.length == 0)
        return;
    ctxt.text.AppendSubstring(ctxt.para_text, ctxt.spaces);
    ctxt.spaces.length = 0;
}

// OXT-Beyond: ends a link, or starts one, or both. All of it is one link,
//   with its emphasis (HyperXTalk wrote a link for each run, without its
//   style). What is open before a link stays so if it can be around all of it,
//   and what starts in a link ends in it.
static void export_md_set_link(export_md_t& ctxt, OXTStringRef p_link, uint32_t p_around)
{
    if (export_md_is_same_link(p_link, ctxt.link))
        return;

    export_md_flush_code(ctxt);
    if (ctxt.link != nil)
    {
        export_md_end_emphasis(ctxt, ctxt.link_open);
        export_md_flush_spaces(ctxt);
        export_md_append(ctxt, "](");
        export_md_emit_address(ctxt, ctxt.link);
        export_md_append(ctxt, ")");
        ctxt.link_open = 0;
    }
    if (p_link != nil)
    {
        export_md_end_emphasis(ctxt, p_around);
        export_md_flush_spaces(ctxt);
        export_md_append(ctxt, "[");
        ctxt.link_open = ctxt.open;
    }
    ctxt.link = p_link;
}

// OXT-Beyond: runs of code that differ in something else, such as a color, are
//   one span. Two beside each other would be read as one that has backticks
//   in it.
static void export_md_emit_code(export_md_t& ctxt, const export_md_run_t& p_run)
{
    uint32_t t_marks = p_run.marks | ctxt.link_open;
    if (ctxt.code.length > 0 && t_marks == ctxt.open)
    {
        ctxt.code.length += p_run.range.length;
        return;
    }
    export_md_flush_code(ctxt);
    export_md_end_emphasis(ctxt, t_marks);
    // (No stars start after a letter here, see export_md_settle_marks)
    if (p_run.is_after_letter)
        t_marks &= ctxt.open;
    export_md_flush_spaces(ctxt);
    export_md_start_emphasis(ctxt, t_marks, false);
    ctxt.code = p_run.range;
}

// OXT-Beyond: writes a run of text. White space at its ends comes before the
//   stars that start there, and after those that end there: "**Only **text"
//   is bold for no other program.
static void export_md_emit_run(export_md_t& ctxt, const export_md_run_t& p_run, uindex_t p_para_end)
{
    uint32_t t_marks = p_run.marks | ctxt.link_open;
    uindex_t t_end = export_md_end_of(p_run.range);
    uindex_t t_first = export_md_skip_spaces(ctxt.para_text, p_run.range.offset, t_end);
    uindex_t t_last = t_end;
    if (t_first < t_end)
    {
        while (OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(ctxt.para_text, t_last - 1)))
            t_last--;
        if (p_run.has_inner_space)
            t_first = p_run.range.offset;
    }

    export_md_flush_code(ctxt);
    if (ctxt.spaces.length == 0)
        ctxt.spaces.offset = p_run.range.offset;
    ctxt.spaces.length += t_first - p_run.range.offset;
    export_md_end_emphasis(ctxt, t_marks);
    if (t_first == t_end)
        return;

    export_md_flush_spaces(ctxt);
    export_md_start_emphasis(ctxt, t_marks, p_run.is_after_letter && t_first == p_run.range.offset);
    export_md_escape_block_start(ctxt, ctxt.para_text, t_first, p_para_end);
    export_md_emit_text(ctxt, ctxt.para_text, OXTRangeMake(t_first, t_last - t_first));
    ctxt.spaces = OXTRangeMake(t_last, t_end - t_last);
}

// OXT-Beyond: a "#" at the end of a heading, after a space, would be read as
//   its closing mark
static void export_md_escape_heading_end(export_md_t& ctxt, uindex_t p_start, uindex_t p_end)
{
    while (p_end > p_start && OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(ctxt.para_text, p_end - 1)))
        p_end--;
    uindex_t t_hash = p_end;
    while (t_hash > p_start && OXTStringGetCharAtIndex(ctxt.para_text, t_hash - 1) == '#')
        t_hash--;
    if (t_hash < p_end && (t_hash == p_start || OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(ctxt.para_text, t_hash - 1))))
        ctxt.escape_at = p_end - 1;
}

// OXT-Beyond: whether the text beside a run of code, or beside a link, has a
//   letter next to it (or a digit, or anything else that is neither white space
//   nor punctuation). There no stars can be: none start between a letter and a
//   backtick, and none end between a backtick or a ")" and a letter (see
//   import_md_take_apart). Every other program would show them.
static bool export_md_has_letter(const export_md_t& ctxt, const export_md_run_t& p_run,
                                 OXTStringRef p_link, bool p_at_start)
{
    if (p_run.is_code || !export_md_is_same_link(p_run.link, p_link))
        return false;
    uindex_t t_char = p_run.range.offset;
    if (!p_at_start)
    {
        t_char = export_md_end_of(p_run.range) - 1;
        if (t_char > p_run.range.offset &&
            OXTUnicodeCodepointIsTrailingSurrogate(OXTStringGetCharAtIndex(ctxt.para_text, t_char)))
            t_char--;
    }
    return import_md_neighbor(OXTStringGetCodepointAtIndex(ctxt.para_text, t_char)) == kMDNeighborOther;
}

// OXT-Beyond: decides which stars code has, and which can be around a link
static void export_md_settle_marks(export_md_t& ctxt)
{
    uindex_t t_count = ctxt.run_count;
    for (uindex_t i = 0; i < t_count; i++)
    {
        export_md_run_t& x_run = ctxt.runs[i];
        x_run.is_after_letter = i > 0 && export_md_has_letter(ctxt, ctxt.runs[i - 1], x_run.link, false);
        if (!x_run.is_code)
            continue;
        if (x_run.is_after_letter)
            x_run.marks &= ctxt.runs[i - 1].marks;
        if (i + 1 < t_count && export_md_has_letter(ctxt, ctxt.runs[i + 1], x_run.link, true))
            x_run.marks &= ctxt.runs[i + 1].marks;
    }

    uindex_t i = 0;
    while (i < t_count)
    {
        export_md_run_t& x_first = ctxt.runs[i++];
        if (x_first.link == nil)
            continue;

        // (White space looks the same in any style)
        x_first.around = export_md_is_blank(ctxt.para_text, x_first.range) ? kMDBold | kMDItalic : x_first.marks;
        while (i < t_count && export_md_is_same_link(ctxt.runs[i].link, x_first.link))
        {
            if (!export_md_is_blank(ctxt.para_text, ctxt.runs[i].range))
                x_first.around &= ctxt.runs[i].marks;
            i++;
        }
        if (i < t_count && export_md_has_letter(ctxt, ctxt.runs[i], nil, true))
            x_first.around &= ctxt.runs[i].marks;
    }
}

// Whether the white space that a line starts with makes code of it: four
// spaces, or a tab after three at most
static bool export_md_is_indent(OXTStringRef p_text, uindex_t p_start, uindex_t p_end)
{
    for (uindex_t i = p_start; i < p_end; i++)
    {
        unichar_t t_char = OXTStringGetCharAtIndex(p_text, i);
        if (t_char == '\t' || (t_char == ' ' && i - p_start == 3))
            return true;
        if (t_char != ' ')
            return false;
    }
    return false;
}

// OXT-Beyond: a line that starts with four spaces or a tab is code for every
//   program. So plain text with them is written as it is, without stars and
//   backslashes, which code would show (the result is true). Bold or italic
//   text, a link or code has as many of these spaces inside its stars, its
//   brackets or its backticks as it takes that the line is none.
static bool export_md_settle_indent(export_md_t& ctxt)
{
    if (ctxt.has_prefix)
        return false;

    // The first run that is not only white space
    uindex_t t_index = 0;
    while (t_index < ctxt.run_count && !ctxt.runs[t_index].is_code && ctxt.runs[t_index].link == nil &&
           export_md_is_blank(ctxt.para_text, ctxt.runs[t_index].range))
        t_index++;
    if (t_index == ctxt.run_count)
        return false;

    export_md_run_t& x_run = ctxt.runs[t_index];
    uindex_t t_start = ctxt.runs[0].range.offset;
    uindex_t t_end = export_md_end_of(x_run.range);
    bool t_is_text = !x_run.is_code && x_run.link == nil;
    uindex_t t_text = x_run.range.offset;
    if (t_is_text)
        t_text = export_md_skip_spaces(ctxt.para_text, t_text, t_end);
    if (!export_md_is_indent(ctxt.para_text, t_start, t_text))
        return false;
    if (t_is_text && x_run.marks == 0)
        return true;

    // Where the spaces end that stay before it
    uindex_t t_outside = x_run.range.offset;
    if (export_md_is_indent(ctxt.para_text, t_start, t_outside))
    {
        t_outside = t_start;
        while (t_outside < t_start + 3 && OXTStringGetCharAtIndex(ctxt.para_text, t_outside) == ' ')
            t_outside++;
    }
    // ("* " would be the item of a list)
    if (t_is_text && x_run.marks == kMDItalic && t_outside == t_start &&
        OXTStringGetCharAtIndex(ctxt.para_text, t_start) == ' ')
        t_outside++;

    x_run.range = OXTRangeMake(t_outside, t_end - t_outside);
    x_run.has_inner_space = t_is_text;
    ctxt.spaces = OXTRangeMake(t_start, t_outside - t_start);
    ctxt.run_count -= t_index;
    OXTMemoryMove(ctxt.runs.Ptr(), ctxt.runs.Ptr() + t_index, ctxt.run_count * sizeof(export_md_run_t));
    return false;
}

// OXT-Beyond: writes the text of a paragraph, whose runs are all known
static void export_md_emit_line(export_md_t& ctxt)
{
    if (ctxt.run_count == 0)
        return;

    uindex_t t_start = ctxt.runs[0].range.offset;
    uindex_t t_end = export_md_end_of(ctxt.runs[ctxt.run_count - 1].range);
    if (export_md_settle_indent(ctxt))
    {
        ctxt.text.AppendSubstring(ctxt.para_text, OXTRangeMake(t_start, t_end - t_start));
        return;
    }
    export_md_settle_marks(ctxt);
    if (ctxt.implied != 0)
        export_md_escape_heading_end(ctxt, t_start, t_end);

    for (uindex_t i = 0; i < ctxt.run_count; i++)
    {
        const export_md_run_t& t_run = ctxt.runs[i];
        export_md_set_link(ctxt, t_run.link, t_run.around);
        if (t_run.is_code)
            export_md_emit_code(ctxt, t_run);
        else
            export_md_emit_run(ctxt, t_run, t_end);
    }
    export_md_set_link(ctxt, nil, 0);
    export_md_flush_code(ctxt);
    export_md_end_emphasis(ctxt, 0);
    export_md_flush_spaces(ctxt);
}

// OXT-Beyond: keeps a run until the paragraph is written. Neighbors that
//   differ in nothing that Markdown can say, such as a color, are one.
static bool export_md_add_run(export_md_t& ctxt, const OXTFieldExportEventData& p_data)
{
    export_md_run_t t_run;
    t_run.range = p_data.m_range;
    t_run.marks = export_md_marks(p_data) & ~ctxt.implied;
    t_run.is_code = export_md_is_code(p_data);
    t_run.has_inner_space = false;
    t_run.is_after_letter = false;
    t_run.link = export_md_link(p_data);
    t_run.around = 0;
    ctxt.para_text = p_data.m_text;
    if (t_run.range.length == 0)
        return true;

    if (ctxt.run_count > 0)
    {
        export_md_run_t& x_last = ctxt.runs[ctxt.run_count - 1];
        if (x_last.marks == t_run.marks && x_last.is_code == t_run.is_code &&
            export_md_is_same_link(x_last.link, t_run.link))
        {
            x_last.range.length += t_run.range.length;
            return true;
        }
    }
    if (ctxt.run_count == ctxt.runs.Size())
    {
        if (!ctxt.runs.Push(t_run))
            return false;
    }
    else
        ctxt.runs[ctxt.run_count] = t_run;
    ctxt.run_count++;
    return true;
}

static bool export_md_emit_paragraphs(void *p_context,
                                       OXTFieldExportEventType p_event,
                                       const OXTFieldExportEventData& p_data)
{
    export_md_t& ctxt = *(export_md_t *)p_context;

    if (p_event == kOXTFieldExportEventBeginParagraph)
    {
        uint8_t t_block = kMDBlockNone;
        uint32_t t_fence = 0;
        uint32_t t_level = 0;
        if (ctxt.para_index < ctxt.scan->paras.Size())
        {
            const export_md_para_t& t_para = ctxt.scan->paras[ctxt.para_index];
            t_block = t_para.block;
            t_fence = t_para.ticks;
            t_level = t_para.level;
        }
        ctxt.para_index++;

        // OXT-Beyond: the items of a list follow one another line by line,
        //   as the field shows them (HyperXTalk put a blank line between
        //   them, which Markdown shows as a list with space between its
        //   items). A bulleted list next to a numbered one, and a paragraph
        //   that goes on from an item (listStyle "skip"), still have a
        //   blank line before them.
        uint8_t t_list_kind = 0;
        if (p_data.has_paragraph_style && p_data.paragraph_style.has_list_style)
            switch (p_data.paragraph_style.list_style)
            {
                case kOXTParagraphListStyleSkip:
                    break;
                case kOXTParagraphListStyleNumeric:
                case kOXTParagraphListStyleLowerCase:
                case kOXTParagraphListStyleUpperCase:
                case kOXTParagraphListStyleLowerRoman:
                case kOXTParagraphListStyleUpperRoman:
                    t_list_kind = 2;
                    break;
                default:
                    t_list_kind = 1;
                    break;
            }

        // Separate paragraphs with a blank line (except before the first).
        // OXT-Beyond: and except between two items of one list, and
        //   between the lines of a block of code
        if (!ctxt.is_first_para &&
            t_block != kMDBlockInside && t_block != kMDBlockLast &&
            !(t_list_kind != 0 && t_list_kind == ctxt.prev_list_kind))
            export_md_append(ctxt, "\n");
        ctxt.prev_list_kind = t_list_kind;
        ctxt.is_first_para  = false;
        ctxt.run_count      = 0;
        ctxt.has_prefix     = false;
        ctxt.implied        = 0;
        ctxt.para_start     = ctxt.text.GetLength();
        ctxt.escape_at      = UINDEX_MAX;
        ctxt.stars          = 0;
        ctxt.open_stars     = 0;

        // OXT-Beyond: a line of a block of code, written as it is
        ctxt.in_code_block = t_block != kMDBlockNone;
        if (ctxt.in_code_block)
        {
            if (t_block == kMDBlockFirst)
            {
                ctxt.fence_len = t_fence;
                export_md_append_chars(ctxt, '`', ctxt.fence_len);
                export_md_append(ctxt, "\n");
            }
            ctxt.ordered_index = 0;
            ctxt.para_start = UINDEX_MAX;
            // (the last line's fence is written at the end of its paragraph)
            return true;
        }

        // OXT-Beyond: a heading (a list item and a quote are never one).
        //   Its "#"s say that it is bold, and one of the fifth level is
        //   italic too, so no stars say it again
        if (t_level > 0)
        {
            export_md_append_chars(ctxt, '#', t_level);
            export_md_append(ctxt, " ");
            ctxt.has_prefix = true;
            ctxt.implied = t_level == 5 ? kMDBold | kMDItalic : kMDBold;
            ctxt.para_start = UINDEX_MAX;
        }

        if (!p_data.has_paragraph_style)
            return true;

        const OXTFieldParagraphStyle& ps = p_data.paragraph_style;

        // List items.
        if (ps.has_list_style)
        {
            if (ps.list_style == kOXTParagraphListStyleSkip)
                return true; // continuation paragraph inside a list — no prefix
            ctxt.has_prefix = true;
            if (t_list_kind == 2)
            {
                // OXT-Beyond: the number the field shows (the engine's own
                //   count, kOXTFieldExportNumbering), so an item after one
                //   with a listIndex goes on from it: HyperXTalk counted
                //   from 1 past an explicit index ("5." then "1."). With no
                //   number from the engine (a chunk that starts within a
                //   paragraph), an explicit index restarts the count here too
                uint32_t idx;
                if (p_data.paragraph_number != 0)
                    idx = p_data.paragraph_number;
                else if (ps.has_list_index)
                    idx = ps.list_index;
                else
                    idx = ctxt.ordered_index + 1;
                ctxt.ordered_index = idx;
                ctxt.text.AppendFormat("%u. ", idx);
            }
            else // disc, circle, square → unordered
            {
                export_md_append(ctxt, "- ");
                ctxt.ordered_index = 0;
            }
            ctxt.para_start = UINDEX_MAX;
            return true;
        }

        ctxt.ordered_index = 0;

        // Blockquote heuristic: paragraph with a left indent.
        if (ps.has_left_indent && ps.left_indent > 0)
        {
            export_md_append(ctxt, "> ");
            ctxt.has_prefix = true;
            ctxt.para_start = UINDEX_MAX;
        }
    }
    else if (p_event == kOXTFieldExportEventEndParagraph)
    {
        if (!ctxt.in_code_block)
            export_md_emit_line(ctxt);
        export_md_append(ctxt, "\n");

        // OXT-Beyond: the fence after the last line of a block of code
        if (ctxt.in_code_block &&
            ctxt.para_index - 1 < ctxt.scan->paras.Size() &&
            ctxt.scan->paras[ctxt.para_index - 1].block == kMDBlockLast)
        {
            export_md_append_chars(ctxt, '`', ctxt.fence_len);
            export_md_append(ctxt, "\n");
            ctxt.in_code_block = false;
        }
    }
    else if (p_event == kOXTFieldExportEventNativeRun ||
             p_event == kOXTFieldExportEventUnicodeRun)
    {
        // OXT-Beyond: in a block of code, the text as it is
        if (ctxt.in_code_block)
            ctxt.text.AppendSubstring(p_data.m_text, p_data.m_range);
        else if (!export_md_add_run(ctxt, p_data))
            return false;
    }

    return ctxt.text.IsWhole();
}

bool OXTField::exportasmarkdowntext(uint32_t p_part_id,
                                    int32_t p_start, int32_t p_finish,
                                    OXTStringRef& r_text)
{
    return exportasmarkdowntext(resolveparagraphs(p_part_id), p_start, p_finish, r_text);
}

bool OXTField::exportasmarkdowntext(OXTParagraph *p_paragraphs,
                                    int32_t p_start, int32_t p_finish,
                                    OXTStringRef& r_text)
{
    export_md_t ctxt;

    uint32_t t_flags = kOXTFieldExportParagraphs | kOXTFieldExportRuns |
                       kOXTFieldExportParagraphStyles | kOXTFieldExportCharacterStyles |
                       kOXTFieldExportNumbering;

    // OXT-Beyond: the first pass, which finds the blocks of code (the
    //   same paragraphs and runs as the second, over the same range)
    export_md_scan_t t_scan;
    if (!doexport(kOXTFieldExportParagraphs | kOXTFieldExportRuns |
                  kOXTFieldExportParagraphStyles | kOXTFieldExportCharacterStyles,
                  p_paragraphs, p_start, p_finish,
                  export_md_scan_paragraphs, &t_scan))
        return false;

    export_md_find_blocks(t_scan.paras);
    ctxt.scan = &t_scan;

    return doexport(t_flags, p_paragraphs, p_start, p_finish,
                    export_md_emit_paragraphs, &ctxt) &&
            ctxt.text.Finish(r_text);
}
