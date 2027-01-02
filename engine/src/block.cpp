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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "parsedef.h"
#include "objdefs.h"
#include "oxtio.h"
#include "globals.h"
#include "interface-settings.h"

#include "stack.h"
#include "field.h"
#include "field-host.h"
#include "object-host.h"
#include "image.h"
#include "paragraf.h"
#include "line.h"
#include "OXTBlock.h"
#include "util.h"
#include "context.h"
#include "oxttheme.h"
#include "font.h"
#include "path.h"
#include "segment.h"

#include "exec-interface.h"
#include "nomemory.h"


// Default OXTBlock constructor - makes a block with everything initialized
// to zero.
OXTBlock::OXTBlock(void)
{
	parent = NULL;
	flags = F_CLEAR|F_HAS_UNICODE;
	atts = NULL;
	m_index = m_size = 0;
	width = 0;
	opened = 0;
    origin = 0;
    tabpos = 0;
    direction_level = 0;

    // SN-2014-12-16: [[ Bug 14227 ]] Make sure to initialise the segment to nil.
    segment = nil;

	// MW-2012-02-14: [[ FontRefs ]] The font for the block starts off nil.
	m_font = nil;
}

// OXTBlock copy constructor - copy an existing block.
// Note that this copies everything except the linkage and opened state.
OXTBlock::OXTBlock(const OXTBlock &bref) : OXTDLlist(bref)
{
	parent = bref.parent;
	flags = bref.flags;
	if (flags & F_HAS_ATTS)
	{
		atts = new (nothrow) Blockatts;
		if (flags & F_HAS_COLOR)
		{
			atts->color = new (nothrow) OXTColor;
			*atts->color = *bref.atts->color;
		}
		if (flags & F_HAS_BACK_COLOR)
		{
			atts->backcolor = new (nothrow) OXTColor;
			*atts->backcolor = *bref.atts->backcolor;
		}

		// MW-2012-02-17: [[ SplitTextAttrs ]] Copy across the font attrs the other
		//   block has.
		if ((flags & F_HAS_FNAME) != 0)
            atts->fontname = OXTValueRetain(bref.atts->fontname);
		if ((flags & F_HAS_FSIZE) != 0)
			atts -> fontsize = bref . atts -> fontsize;
		if ((flags & F_HAS_FSTYLE) != 0)
			atts -> fontstyle = bref . atts -> fontstyle;

		atts->shift = bref.atts->shift;

		// MW-2012-05-04: [[ Values ]] linkText / imageSource / metaData are now uniqued
		//   strings.
		if (flags & F_HAS_LINK)
			atts -> linktext = OXTValueRetain(bref . atts -> linktext);
		if (flags & F_HAS_IMAGE)
			atts -> imagesource = OXTValueRetain(bref . atts -> imagesource);
		if (flags & F_HAS_METADATA)
			atts -> metadata = OXTValueRetain(bref . atts -> metadata);
	}
	else
		atts = NULL;
	m_index = bref.m_index;
	m_size = bref.m_size;
	width = 0;
	opened = 0;
    origin = 0;
    tabpos = 0;
    direction_level = bref.direction_level;

    // SN-2014-12-16: [[ Bug 14227 ]] Make sure to initialise the segment to nil.
    segment = nil;

	// MW-2012-02-14: [[ FontRefs ]] The font for the block starts off nil.
	m_font = nil;
}

// OXTBlock deconstructor - frees all associated data structures.
OXTBlock::~OXTBlock()
{
	OXTField::forgetlinkblock(this);
	while (opened)
		close();
	if (atts != NULL)
		freeatts();
}

bool OXTBlock::visit(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor *p_visitor)
{
	return p_visitor -> OnBlock(this);
}

void OXTBlock::open(OXTFontRef p_parent_font)
{
	if (opened++ != 0)
		return;

	// MW-2012-02-14: [[ FontRefs ]] Map the font for the block.
	mapfont(p_parent_font);

	openimage();
	width = 0;
}

void OXTBlock::close(bool p_opened_again)
{
	if (opened == 0 || --opened != 0)
		return;
	closeimage(p_opened_again);

	// MW-2012-02-14: [[ FontRefs ]] Unmap the font for the block.
	unmapfont();
}

// MW-2012-02-14: [[ FontRefs ]] This method computes the fontref for the block.
void OXTBlock::mapfont(OXTFontRef p_parent_font)
{
	// If we have no font attrs set, then we just copy the parent font.
	if (!hasfontattrs())
	{
		m_font = OXTFontRetain(p_parent_font);
		return;
	}

	// MW-2012-02-17: [[ SplitTextAttrs ]] Compute the attrs to write out. If we don't
	//   have all of the attrs, fetch the inherited ones.
	OXTNameRef t_textfont = nil;
	uint2 t_textstyle = 0, t_textsize = 0;
	getfontattrs(nil, t_textfont, t_textsize, t_textstyle);

	// Compute the font style from the text style.
	OXTFontStyle t_font_style;
	t_font_style = OXTFontStyleFromTextStyle(t_textstyle);

	// If the parent font had printer metrics, then make sure we have them too.
	if (OXTFontHasPrinterMetrics(p_parent_font))
		t_font_style |= kOXTFontStylePrinterMetrics;

	// Create the fontref.
	OXTMust(OXTFontCreate(t_textfont, t_font_style, t_textsize, m_font));
}

// MW-2012-02-14: [[ FontRefs ]] This method delete the fontref associated with the block.
void OXTBlock::unmapfont(void)
{
	OXTFontRelease(m_font);
	m_font = nil;
}

// MW-2012-02-14: [[ FontRefs ]] This method updates the current fontref associated with the
//   block, returning 'true' if it has changed.
bool OXTBlock::recomputefonts(OXTFontRef p_parent_font)
{
	// If there are no font attributes, then we are updating to the parent font.
	if (!hasfontattrs())
	{
		// If the font is the same as the parent font already then there is nothing to do.
		if (m_font == p_parent_font)
			return false;

		// Otherwise change the current fontref for a copy of the parent fontref.
		OXTFontRelease(m_font);
		m_font = OXTFontRetain(p_parent_font);

		width = 0;

		// As we changed fontref, return 'true'.
		return true;
	}

	// Take a copy of the current font.
	OXTFontRef t_current_font;
	t_current_font = OXTFontRetain(m_font);

	// Unmap the current fontref, then map again.
	unmapfont();
	mapfont(p_parent_font);

	// We've only changed if the new font is different from the old fontref.
	bool t_changed;
	t_changed = m_font != t_current_font;

	// Get rid of the temporary copy of the old font we took.
	OXTFontRelease(t_current_font);

	if (t_changed)
		width = 0;

	// Return the result of the operation.
	return t_changed;
}

// MW-2012-02-06: [[ Bug ]] The 'flagged' property was causing multiple (identical)
//   runs in the styledText format. To rectify this, the 'persistent_only' param
//   indicates whether the comparison is for persistence (styledText) or for in-
//   memory processing (defrag).
Boolean OXTBlock::sameatts(OXTBlock *bptr, bool p_persistent_only)
{
	// Check to see if a subset of the flags are the same, if they aren't the
	// blocks are not the same. Notice that in 'persistent' mode (used by
	// styledText generation) we exclude the transient flags. We need to keep
	// the latter in the case of 'defrag()' as technically they are different
	// runs from that point of view.

	// MW-2012-02-13: [[ Block Unicode ]] Make sure both blocks have the same
	//   'unicode' flag.
	// MW-2012-02-17: [[ SplitTextAttrs ]] Check for all the fattr rather than
	//   font.
	uint32_t t_flags;
	t_flags = F_HAS_ALL_FATTR | F_HAS_COLOR | F_HAS_METADATA | F_HAS_SHIFT | F_HAS_BACK_COLOR | F_HAS_LINK | F_HAS_UNICODE;
	if (!p_persistent_only)
		t_flags |= F_HILITED | F_FLAGGED | F_VISITED;

	// If the flags don't match, we can't be the same.
	if ((flags & t_flags) != (bptr -> flags & t_flags))
		return False;

	// If either block has an image, we treat them as different blocks.
	if (flags & F_HAS_IMAGE || bptr->flags & F_HAS_IMAGE)
		return False;

	// MW-2012-02-17: [[ SplitTextAttrs ]] CHeck to see if all the font attrs
	//   match in turn.
	if ((flags & F_HAS_FNAME) != 0 && (atts -> fontname != bptr -> atts -> fontname))
		return False;
	if ((flags & F_HAS_FSTYLE) != 0 && (atts -> fontstyle != bptr -> atts -> fontstyle))
		return False;
	if ((flags & F_HAS_FSIZE) != 0 && (atts -> fontsize != bptr -> atts -> fontsize))
		return False;

	// If the linkTexts are not the same, the blocks are different. Notice that
	// we do a pointer comparison - these are 'Names' and as such are identical
	// iff they are the same pointer.
	if (getlinktext() != bptr -> getlinktext())
		return False;
	
	// If the metadatas are not the same, the blocks are different. Notice that
	// we do a pointer comparison - the metadata fields are unique values so this
	// is sufficient to check for equality.
	if (getmetadata() != bptr -> getmetadata())
		return False;

	// If we have a color set, then make sure it matches the other block.
	if ((flags & F_HAS_COLOR) != 0 &&
			(bptr->atts->color->red != atts->color->red ||
				bptr->atts->color->green != atts->color->green ||
				bptr->atts->color->blue != atts->color->blue))
		return False;

	// If we have a backColor set, then make sure it matches the other block.
	if ((flags & F_HAS_BACK_COLOR) != 0 &&
			(bptr->atts->backcolor->red != atts->backcolor->red ||
				bptr->atts->backcolor->green != atts->backcolor->green ||
				bptr->atts->backcolor->blue != atts->backcolor->blue))
		return False;

	// If we have a shift set, then make sure it matches the other block.
	if ((flags & F_HAS_SHIFT) != 0 &&
			(bptr -> atts -> shift != atts -> shift))
		return False;

    // Ensure that the direction level matches
    if (direction_level != bptr -> direction_level)
        return False;
    
	// Everything matches, so these two blocks must be the same.
	return True;
}

void OXTBlock::split(findex_t p_index)
{
	OXTBlock *bptr = new (nothrow) OXTBlock(*this);
	findex_t newlength = m_size - (p_index - m_index);
	bptr->SetRange(p_index, newlength);
	m_size -= newlength;
	width = 0;
	// MW-2012-02-13: [[ Block Unicode ]] Only open the new block if the original
	//   was already open.
	// MW-2012-02-14: [[ FontRefs ]] Pass in the parent fontref so the block can
	//   compute its fontref.
	if (opened)
		bptr->open(parent -> getparent() -> getfontref());
	append(bptr);
}

// Compute the distance between x and the next tab stop position.
// FG-2014-04-30: [[ TabAlignments ]] Blocks no longer contain tabs
/*coord_t OXTBlock::gettabwidth(coord_t x, findex_t i)
{
	uint2 *tabs;
	uint2 ntabs;
	Boolean fixed;

	// MW-2012-01-25: [[ ParaStyles ]] Fetch the tab-stops from the owning paragraph.
	parent->gettabs(tabs, ntabs, fixed);

	// The tabs are 'fixed' if VGRID is set - I presume this also prevents wrapping
	// but who can really say!
	if (fixed)
	{
		findex_t ctab = 0;
		findex_t cindex = 0;

		// Count the number of preceeding tabs in the paragraph.
		OXTBlock *t_block;
		t_block = parent -> getblocks();
		findex_t j;
		j = 0;
		while(j < i)
		{
            if (t_block -> getflag(F_HAS_TAB))
			{
				findex_t k;
				k = t_block -> GetOffset() + t_block -> GetLength();
				while(j < k && j < i)
				{
					if (parent->GetCodepointAtIndex(j) == '\t')
						ctab++;
					j = parent->IncrementIndex(j);
				}
			}
			else
				j = t_block -> GetOffset() + t_block -> GetLength();
			t_block = t_block -> next();
		}

		// At this point 'ctab' contains the number of tab characters before
		// the one gettabwidth was called with - i.e. the 0-based index
		// of the tab we started with.

		int2 newloc;
		if (ctab < ntabs)
		{		
			// The tab array stores absolute positions of each tab from the
			// left of the field.
			newloc = tabs[ctab];

		}
		else
		{
			// We have requested a tab beyond the end of the tab array, so
			// we use the length of the last tab as the length of every successive
			// tab.
			uint2 diff;
			if (ntabs == 1)
				diff = tabs[0];
			else
				diff = tabs[ntabs - 1] - tabs[ntabs - 2];
			newloc = tabs[ntabs - 1] + diff * (ctab - ntabs + 1);
		}

		// If the position of the current tab co-incides with the last x position then
		// adjust upward by one to ensure we don't overwrite anything (legacy behavior).
		if (newloc == x)
			return 1;

		// The width of the tab is absolute position of the tab minus the x position of
		// the left hand-side of the passed in tab character.
		return newloc - x;
	}
	else
	{
		int2 lasttab = 0;
		uint2 i = 0;

		// Loop through the tab array and find the first tab to the right of x.
		while (i < ntabs && x >= lasttab)
		{
			lasttab = tabs[i];
			i++;
		}

		if (x >= lasttab && ntabs != 0)
		{
			// If x is further right than (or is at) the last tab then the tab position
			// is the first multiple of the last difference after the last tab which is
			// beyond x.
			uint2 diff;
			if (ntabs == 1)
				diff = tabs[0];
			else
				diff = tabs[ntabs - 1] - tabs[ntabs - 2];

			// MW-2012-09-19: [[ Bug 10239 ]] The tab difference can now be zero, in
			//   the non-vGrid case, if this is the case then just take lasttab to be
			//   x.
            // MW-2014-07-29: [[ Bug 12944 ] Make sure we round x to an int, otherwise the
            //   rounding up to nearest tab code becomes a little bit broken.
			if (diff != 0)
				lasttab = tabs[ntabs - 1] + diff * (((int)ceilf(x) - tabs[ntabs - 1]) / diff + 1);
			else
				lasttab = x;
		}

		// Adjust by 1 if the last tab is x
		if (lasttab == x)
			return 1;

		// Return the difference between x and the last tab.
		return lasttab - x;
	}
}*/

// MW-2012-02-17: [[ SplitTextAttrs ]] Fetch the block's effective font attrs, using the base attrs
//   in p_base_attrs (if non-nil). If p_base_attrs is nil, the parent's attrs are fetched and used.
void OXTBlock::getfontattrs(OXTObjectFontAttrs *p_base_attrs, OXTNameRef& r_fname, uint2& r_fsize, uint2& r_fstyle)
{
	if ((flags & F_FATTR_MASK) != F_FATTR_MASK)
	{
		if (p_base_attrs == nil)
			parent -> getparent() -> getfontattsnew(r_fname, r_fsize, r_fstyle);
		else
		{
			r_fname = p_base_attrs -> name;
			r_fsize = p_base_attrs -> size;
			r_fstyle = p_base_attrs -> style;
		}
	}

	// (Where one of the flags is set there are atts)
	OXTAssert((flags & F_FATTR_MASK) == 0 || atts != nil);

	if (getflag(F_HAS_FNAME))
		r_fname = atts -> fontname;

	if (getflag(F_HAS_FSIZE))
		r_fsize = atts -> fontsize;

	if (getflag(F_HAS_FSTYLE))
		r_fstyle = atts -> fontstyle;
}

// MW-2012-02-17: [[ SplitTextAttrs ]] Fetch the textFont setting of the block, returning true
//   if there is one or false if there is not.
bool OXTBlock::gettextfont(OXTNameRef& r_textfont) const
{
	if (getflag(F_HAS_FNAME))
	{
		r_textfont = atts -> fontname;
		return true;
	}
	return false;
}

// MW-2012-02-17: [[ SplitTextAttrs ]] Fetch the textSize setting of the block, returning true
//   if there is one or false if there is not.
bool OXTBlock::gettextsize(uint2& r_textsize) const
{
	if (getflag(F_HAS_FSIZE))
	{
		r_textsize = atts -> fontsize;
		return true;
	}
	return false;
}

// MW-2012-02-17: [[ SplitTextAttrs ]] Fetch the textStyle setting of the block, returning true
//   if there is one or false if there is not.
bool OXTBlock::gettextstyle(uint2& r_textstyle) const
{
	if (getflag(F_HAS_FSTYLE))
	{
		r_textstyle = atts -> fontstyle;
		return true;
	}
	return false;
}

bool OXTBlock::hasfontattrs(void) const
{
	return (flags & F_HAS_ALL_FATTR) != 0;
}

Boolean OXTBlock::getshift(int2 &out)
{
	if (!(flags & F_HAS_SHIFT))
		return False;
	out = atts->shift;
	return True;
}

void OXTBlock::setshift(int2 in)
{
	if (in == 0)
		flags &= ~F_HAS_SHIFT;
	else
	{
		if (atts == NULL)
			atts = new (nothrow) Blockatts;
		atts->shift = in;
		flags |= F_HAS_SHIFT;
	}
}

Boolean OXTBlock::getcolor(const OXTColor *&outcolor)
{
	if (!(flags & F_HAS_COLOR))
		return False;
	outcolor = atts->color;
	return True;
}

Boolean OXTBlock::getbackcolor(const OXTColor *&outcolor)
{
	if (!(flags & F_HAS_BACK_COLOR))
		return False;
	outcolor = atts->backcolor;
	return True;
}

void OXTBlock::setcolor(const OXTColor *newcolor)
{
	if (newcolor == NULL)
	{
		if (flags & F_HAS_COLOR)
		{
			delete atts->color;
			flags &= ~F_HAS_COLOR;
		}
	}
	else
	{
		if (atts == NULL)
			atts = new (nothrow) Blockatts;
		if (!(flags & F_HAS_COLOR))
			atts->color = new (nothrow) OXTColor;
		OXTMust(atts->color != NULL);
		*atts->color = *newcolor;
		flags |= F_HAS_COLOR;
	}
}

void OXTBlock::setbackcolor(const OXTColor *newcolor)
{
	if (newcolor == NULL)
	{
		if (flags & F_HAS_BACK_COLOR)
		{
			delete atts->backcolor;
			flags &= ~F_HAS_BACK_COLOR;
		}
	}
	else
	{
		if (atts == NULL)
			atts = new (nothrow) Blockatts;
		if (!(flags & F_HAS_BACK_COLOR))
			atts->backcolor = new (nothrow) OXTColor;
		OXTMust(atts->backcolor != NULL);
		*atts->backcolor = *newcolor;
		flags |= F_HAS_BACK_COLOR;
	}
}

void OXTBlock::freeatts()
{
	if (atts != nil)
	{
		freerefs();
		// MW-2012-02-17: [[ SplitTextAttrs ]] Free the fontname name if we have that attr.
		if (flags & F_HAS_FNAME)
			OXTValueRelease(atts -> fontname);
		if (flags & F_HAS_COLOR)
			delete atts->color;
		if (flags & F_HAS_BACK_COLOR)
			delete atts->backcolor;
		delete atts;
		atts = NULL;
	}
	flags &= ~F_HAS_ATTS;
}

void OXTBlock::freerefs()
{
	// (What follows is in the atts. Without them, none of it is there)
	if (atts == nil)
		return;

	// MW-2012-05-04: [[ Values ]] linkText / imageSource / metaData are now uniqued
	//   strings.

	if (flags & F_HAS_LINK)
	{
		OXTValueRelease(atts -> linktext);
		atts -> linktext = nil;
	}

	if (flags & F_HAS_IMAGE)
	{
		if (opened)
			closeimage();

		OXTValueRelease(atts -> imagesource);
		atts -> imagesource = nil;
	}

	if (flags & F_HAS_METADATA)
	{
		OXTValueRelease(atts -> metadata);
		atts -> metadata = nil;
	}

	flags &= ~(F_HAS_LINK | F_HAS_IMAGE | F_HAS_METADATA);
}

void OXTBlock::openimage()
{
	if (flags & F_HAS_IMAGE)
	{
		OXTAssert(atts != nil);
		OXTField *t_field;
		t_field = parent->getparent();
		// MW-2009-02-02: [[ Improved image search ]]
		// Search for the appropriate image object using the standard method - here we
		// use the field as the starting point.
		uint4 t_image_id;
		if (OXTU_stoui4(atts->imagesource, t_image_id))
			atts -> image = t_field -> resolveimageid(t_image_id);
		else
		{
			OXTNewAutoNameRef t_name;
			atts->image = NULL;
			if (OXTOrTellScript(OXTNameCreate(atts->imagesource, &t_name)))
				atts->image = static_cast<OXTImage *>(OXTObjectGetHost() -> FindImage(t_field->getstack(), *t_name));
		}

		if (atts->image != NULL)
		{
			{
				OXTHiddenImagesAreOpened t_opened;
				atts->image->open();
			}
			OXTFieldGetHost() -> KeepImage(atts->image, t_field);
		}
	}
}

void OXTBlock::closeimage(bool p_opened_again)
{
	if (flags & F_HAS_IMAGE && atts->image != NULL)
	{
		atts->image->closeshown(p_opened_again);
		//atts->image->removeneed(this);
	}
}

OXTStringRef OXTBlock::getlinktext()
{
	// MW-2012-10-01: [[ Bug 10178 ]] Added guard to ensure we don't get a null
	//   dereference.
	if (flags & F_HAS_LINK && atts != nil)
		return atts->linktext;

	return NULL;
}

OXTStringRef OXTBlock::getimagesource()
{
	// MW-2012-10-01: [[ Bug 10178 ]] Added guard to ensure we don't get a null
	//   dereference.
	if (flags & F_HAS_IMAGE && atts != nil)
		return atts->imagesource;

	return NULL;
}

OXTStringRef OXTBlock::getmetadata(void)
{
	// MW-2012-10-01: [[ Bug 10178 ]] Added guard to ensure we don't get a null
	//   dereference.
	if (flags & F_HAS_METADATA && atts != nil && atts -> metadata != nil)
		return atts -> metadata;

	return kOXTEmptyString;
}

void OXTBlock::sethilite(Boolean on)
{
	if (on)
		flags |= F_HILITED;
	else
		flags &= ~F_HILITED;
}

OXTBlock *OXTBlock::RetreatIndex(findex_t& x_index)
{
	OXTBlock *t_block;
	t_block = this;
	
	if (x_index == 0)
		return NULL;
	
	// MW-2012-08-29: [[ Bug 10322 ]] If we are at the start of the block, then we must
	//   move back a block before doing anything.
	if (x_index == m_index)
	{
		do
		{
			t_block = t_block -> prev();
		}
		while(t_block -> m_size == 0 && t_block -> prev() != parent -> getblocks() -> prev());
	}
		
	x_index = parent->DecrementIndex(x_index);

	// MW-2012-03-10: [[ Bug ]] Loop while the block is empty, or the block doesn't
	//   contain the index.
	while(x_index < t_block -> m_index || t_block -> m_size == 0)
	{
		t_block = t_block -> prev();
		if (t_block == parent -> getblocks() -> prev())
			return NULL;
	}

	return t_block;
}

OXTBlock *OXTBlock::AdvanceIndex(findex_t& x_index)
{
	OXTBlock *t_block;
	t_block = this;
	
	// MW-2012-08-29: [[ Bug 10322 ]] If we are at the end of the block, then we must
	//   move forward a block before doing anything.
	if (x_index == m_index + m_size)
	{
		do
		{
			t_block = t_block -> next();
		}
		while(t_block -> m_size == 0 && t_block -> next() != parent -> getblocks());
	}
	
	x_index = parent->NextChar(x_index);

	// MW-2012-03-10: [[ Bug ]] Loop while the block is empty, or the block doesn't
	//   contain the index.
	while(x_index >= t_block -> m_index + t_block -> m_size || t_block -> m_size == 0)
	{
		t_block = t_block -> next();
		if (t_block == parent -> getblocks())
			return NULL;
	}

	return t_block;
}

// MW-2012-02-21: [[ FieldExport ]] This method updates the given style struct with
//   settings from this block.
void OXTBlock::exportattrs(OXTFieldCharacterStyle& x_style)
{
	if (getflag(F_HAS_COLOR))
	{
		x_style . has_text_color = true;
		x_style . text_color = OXTColorGetPixel(*(atts -> color));
	}
	if (getflag(F_HAS_BACK_COLOR))
	{
		x_style . has_background_color = true;
		x_style . background_color = OXTColorGetPixel(*(atts -> backcolor));
	}
	if (getflag(F_HAS_LINK))
	{
		x_style . has_link_text = true;
		x_style . link_text = atts -> linktext;
	}
	if (getflag(F_HAS_IMAGE))
	{
		x_style . has_image_source = true;
		x_style . image_source = atts -> imagesource;
	}
	if (getflag(F_HAS_METADATA))
	{
		x_style . has_metadata = true;
		x_style . metadata = atts -> metadata;
	}
	if (getflag(F_HAS_FNAME))
	{
		x_style . has_text_font = true;
		x_style . text_font = atts -> fontname;
	}
	if (getflag(F_HAS_FSTYLE))
	{
		x_style . has_text_style = true;
		x_style . text_style = atts -> fontstyle;
	}
	if (getflag(F_HAS_FSIZE))
	{
		x_style . has_text_size = true;
		x_style . text_size = atts -> fontsize;
	}
	if (getflag(F_HAS_SHIFT))
	{
		x_style . has_text_shift = true;
		x_style . text_shift = atts -> shift;
	}
}

// MW-2012-03-04: [[ FieldImport ]] This method updates the block's attributes to
//   those described by the style struct.
void OXTBlock::importattrs(const OXTFieldCharacterStyle& p_style)
{
    OXTExecContext ctxt(nil, nil, nil);
	if (p_style . has_text_color)
	{
		OXTColor t_color;
		OXTColorSetPixel(t_color, p_style . text_color);
		setcolor(&t_color);
	}
	if (p_style . has_background_color)
	{
		OXTColor t_color;
		OXTColorSetPixel(t_color, p_style . background_color);
		setbackcolor(&t_color);
	}
	if (p_style . has_link_text)
        SetLinktext(ctxt, p_style . link_text);
	if (p_style . has_image_source)
        SetImageSource(ctxt, p_style . image_source);
    if (p_style . has_metadata)
        SetMetadata(ctxt, p_style . metadata);
    if (p_style . has_text_font)
        SetTextFont(ctxt, OXTNameGetString(p_style . text_font));
	if (p_style . has_text_style)
    {
        OXTInterfaceTextStyle t_style;
        t_style . style = p_style . text_style;
        SetTextStyle(ctxt, t_style);
    }
    if (p_style . has_text_size)
    {
        uinteger_t t_size = p_style . text_size;
        SetTextSize(ctxt, &t_size);
    }
	// MW-2012-05-09: [[ Bug ]] Setting the textShift of a block is done with 'setshift'
	//   not 'setatts'.
	if (p_style . has_text_shift)
		setshift(p_style . text_shift);
}

bool OXTBlock::imagechanged(OXTImage *p_image, bool p_deleting)
{
	if ((flags & F_HAS_IMAGE) && atts->image == p_image)
	{
		if (p_deleting)
			atts->image = nil;
		return true;
	}

	return false;
}

void OXTBlock::GetRange(findex_t &r_index, findex_t &r_length)
{
	r_index = m_index;
	r_length = m_size;
}

findex_t OXTBlock::GetOffset()
{
	return m_index;
}

findex_t OXTBlock::GetLength()
{
	return m_size;
}

void OXTBlock::SetRange(findex_t p_index, findex_t p_length)
{
	m_index = p_index;
	m_size = p_length;
	width = 0;
    
    // AL-2014-08-04: [[ Bug 13082 ]] Make sure imagesource is deleted in zero-width blocks
    if (flags & F_HAS_IMAGE && m_size == 0)
        freeatts();
    
	// Update the 'has tabs' flag
    // FG-2014-04-30 [[ TabAlignments ]] Blocks no longer contain tabs
	/*uindex_t t_where;
	if (OXTStringFirstIndexOfChar(parent->GetInternalStringRef(), '\t', m_index, kOXTStringOptionCompareExact, t_where)
		&& t_where < m_index + m_size)
		flags |= F_HAS_TAB;
	else
		flags &= ~F_HAS_TAB;*/
}

void OXTBlock::MoveRange(findex_t p_index, findex_t p_length)
{
	m_index += p_index;
	m_size += p_length;
    if (p_length)
    {
        width = 0;
        // AL-2014-08-04: [[ Bug 13082 ]] Make sure imagesource is deleted in zero-width blocks
        if (flags & F_HAS_IMAGE && m_size == 0)
			freeatts();
    }
    
	// Update the 'has tabs' flag
    // FG-2014-04-30 [[ TabAlignments ]] Blocks no longer contain tabs
	/*uindex_t t_where;
	if (OXTStringFirstIndexOfChar(parent->GetInternalStringRef(), '\t', m_index, kOXTStringOptionCompareExact, t_where)
		&& t_where < m_index + m_size)
		flags |= F_HAS_TAB;
	else
		flags &= ~F_HAS_TAB;*/
}

codepoint_t OXTBlock::GetCodepointAtIndex(findex_t p_index) const
{
	return parent->GetCodepointAtIndex(m_index + p_index);
}

// (A block without text, as that of the tab that ends a cell, is not seen)
OXTBlock *OXTBlock::GetBlockBeside(bool p_to_right)
{
    int t_visual_index = visual_index;
    for (;;)
    {
        t_visual_index += p_to_right ? 1 : -1;
        OXTBlock *bptr = segment -> GetFirstBlock();
        while (bptr -> visual_index != t_visual_index)
        {
            if (bptr == segment -> GetLastBlock())
                return nil;
            bptr = bptr -> next();
        }
        if (bptr -> GetEdge(false) != bptr -> GetEdge(true))
            return bptr;
    }
}

bool OXTBlock::IsSeenInNextSegment(findex_t p_index) const
{
    const OXTBlock *t_last = segment -> GetLastBlock();
    return p_index == t_last -> m_index + t_last -> m_size && segment -> next() != parent -> getsegments();
}
