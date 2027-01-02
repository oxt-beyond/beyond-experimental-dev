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

//
// OXTVideoClip class declarations
//
#ifndef	VIDEOCLIP_H
#define	VIDEOCLIP_H

#include "oxtcontrol.h"

typedef OXTObjectProxy<OXTVideoClip>::Handle OXTVideoClipHandle;

class OXTVideoClip : public OXTObject, public OXTMixinObjectHandle<OXTVideoClip>
{
public:
    
    enum { kObjectType = CT_VIDEO_CLIP };
    using OXTMixinObjectHandle<OXTVideoClip>::GetHandle;
    
private:
    
	real8 scale;
	uint2 framerate;
	OXTAutoPointer<uint1[]> frames;
	uint4 size;

	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
public:
	OXTVideoClip();
	OXTVideoClip(const OXTVideoClip &sref);
	// virtual functions from OXTObject
	virtual ~OXTVideoClip();
	virtual Chunk_term gettype() const;
	virtual size_t getsizeofcopy(size_t& x_largest);
	virtual const char *gettypestring();

	virtual Boolean del(bool p_check_flag);
	virtual void paste(void);

	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    
    virtual bool visit_self(OXTObjectVisitor *p_visitor);
    
	OXTVideoClip *clone();
	bool getfile(OXTStringRef& r_file);
	real8 getscale()
	{
		return scale;
	}
	Boolean import(OXTStringRef fname, IO_handle stream);
	// OXT-Beyond: the bytes of the file the clip was imported from, as the
	// clip keeps them: `export videoClip "x" to file "x.mov"`
	const uint1 *getdata(uint4 &r_size)
	{
		r_size = size;
		return *frames;
	}
	
	IO_stat load(IO_handle stream, uint32_t version);
	IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);
	IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);

	OXTVideoClip *next()
	{
		return (OXTVideoClip *)OXTDLlist::next();
	}
	OXTVideoClip *prev()
	{
		return (OXTVideoClip *)OXTDLlist::prev();
	}
	void totop(OXTVideoClip *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTVideoClip *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTVideoClip *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTVideoClip *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTVideoClip *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}
	OXTVideoClip *remove
	(OXTVideoClip *&list)
	{
		return (OXTVideoClip *)OXTDLlist::remove
			       ((OXTDLlist *&)list);
	}
	
	////////// PROPERTY ACCESSORS

	void GetDontRefresh(OXTExecContext& ctxt, bool& r_setting);
	void SetDontRefresh(OXTExecContext& ctxt, bool setting);
	void GetFrameRate(OXTExecContext& ctxt, integer_t*& r_rate);
	void SetFrameRate(OXTExecContext& ctxt, integer_t* p_rate);
	void GetScale(OXTExecContext& ctxt, double& r_scale);
	void SetScale(OXTExecContext& ctxt, double p_scale);
	void GetSize(OXTExecContext& ctxt, integer_t& r_size);
	void GetText(OXTExecContext& ctxt, OXTStringRef& r_text);
	void SetText(OXTExecContext& ctxt, OXTStringRef p_text);

};
#endif
