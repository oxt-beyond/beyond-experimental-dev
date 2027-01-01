/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "parsedef.h"
#include "objdefs.h"

#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "imagelist.h"
#include "object-host.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

// MW-2009-02-02: [[ Improved image search ]]
// The pixmap list provides a reference counted wrapper around Pixmaps that have been
// derived from resolved images. In order to provide the improved image search, we
// need to key on the actual image object rather than the id, since we may have patterns
// set to the same id which resolve to different image objects.

// At some point we could replace this entire thing with a reference counted Pattern
// object and use a cache to do the mapping.

OXTImageListNode::OXTImageListNode(OXTImage *p_source)
{
	source = p_source;
	image = nil;
	refcount = 0;
}

OXTImageListNode::~OXTImageListNode()
{
	OXTPatternRelease(image);
}

bool OXTImageListNode::allocimage(OXTImage* p_source, OXTPatternRef &r_image)
{
	if (p_source == source)
	{
		// (What has no pattern now can have one later: it isn't counted, as it is never let go of)
		if (refcount == 0 && !OXTObjectGetHost()->CreatePattern(source, image))
		{
			image = nil;
			r_image = nil;
			return true;
		}
		refcount++;
		r_image = image;
		return true;
	}
	else
		return false;
}

bool OXTImageListNode::freeimage(OXTPatternRef p_image)
{
	if (image == p_image)
	{
		refcount--;
		return true;
	}
	else
		return false;
}

bool OXTImageListNode::unreferenced()
{
	return refcount == 0;
}

OXTImageList::OXTImageList()
{
	images = nil;
}

OXTImageList::~OXTImageList()
{
	while (images != NULL)
	{
		OXTImageListNode *t_ptr = images->remove(images);
		delete t_ptr;
	}
}

OXTPatternRef OXTImageList::allocpat(uint4 id, OXTObject *optr)
{
	// MW-2009-02-02: [[ Improved image search ]]
	// Search for the appropriate image object using the standard method - here we
	// use the given object context as the starting point.
	OXTImage *newim;
	newim = optr -> resolveimageid(id);
	if (newim == nil)
		return nil;
	
	OXTPatternRef pat = nullptr;
	OXTImageListNode *tptr = images;
	if (tptr != nil)
		do
		{
			if (tptr->allocimage(newim, pat))
				return pat;
			tptr = tptr->next();
		}
	while (tptr != images);
	
	tptr = new (nothrow) OXTImageListNode(newim);
	OXTMust(tptr != nil);
	tptr->appendto(images);
	tptr->allocimage(newim, pat);
	return pat;
}

void OXTImageList::freepat(OXTPatternRef &p_image)
{
	if (p_image == nil)
		return;
	OXTImageListNode *tptr = images;
	if (tptr != nil)
		do
		{
			if (tptr->freeimage(p_image))
			{
				p_image = nil;
				if (tptr->unreferenced())
				{
					tptr->remove(images);
					delete tptr;
				}
				return;
			}
			tptr = tptr->next();
		}
		while (tptr != images);
}

////////////////////////////////////////////////////////////////////////////////

static OXTImageList *s_patterns;

OXTPatternRef OXTPatternAllocate(uint4 p_image_id, OXTObject *p_object)
{
	return s_patterns -> allocpat(p_image_id, p_object);
}

void OXTPatternFree(OXTPatternRef& x_pattern)
{
	s_patterns -> freepat(x_pattern);
}

void OXTPatternsClear(void)
{
	s_patterns = nil;
}

void OXTPatternsInitialize(void)
{
	s_patterns = new (nothrow) OXTImageList;
}

void OXTPatternsFinalize(void)
{
	delete s_patterns;
	s_patterns = nil;
}
