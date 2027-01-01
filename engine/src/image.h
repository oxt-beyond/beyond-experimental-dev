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
// OXTImage class
//
#ifndef	IMAGE_H
#define	IMAGE_H

#include "oxtcontrol.h"
#include "imagebitmap.h"
#include "graphics.h"
#include "exec-property.h"

#define MAG_WIDTH 8
#define MAX_PLANES 8
#define MAX_CMASK 7

typedef struct
{
	OXTGImageRef image;
	int32_t xhot;
	int32_t yhot;
} OXTBrush;

////////////////////////////////////////////////////////////////////////////////

bool OXTImageBitmapApplyColorTransform(OXTImageBitmap *p_bitmap, OXTColorTransformRef p_transform);

bool OXTImageQuantizeImageBitmap(OXTImageBitmap *p_bitmap, OXTColor *p_colors, uindex_t p_color_count, bool p_dither, bool p_add_transparency_index, OXTImageIndexedBitmap *&r_indexed);
// create a new colour palette and map image pixels to palette colours
bool OXTImageQuantizeColors(OXTImageBitmap *p_bitmap, OXTImagePaletteSettings *p_palette_settings, bool p_dither, bool p_transparency_index, OXTImageIndexedBitmap *&r_indexed);

bool OXTImageScaleBitmap(OXTImageBitmap *p_src_bitmap, uindex_t p_width, uindex_t p_height, uint8_t p_quality, OXTImageBitmap *&r_scaled);
bool OXTImageRotateBitmap(OXTImageBitmap *p_src, real64_t p_angle, uint8_t p_quality, uint32_t p_backing_color, OXTImageBitmap *&r_rotated);
// IM-2013-11-07: [[ RefactorGraphics ]] Flip the pixels of the given image in the specified directions
void OXTImageFlipBitmapInPlace(OXTImageBitmap *p_bitmap, bool p_horizontal, bool p_vertical);

// Image format encode / decode function
bool OXTImageEncodeGIF(OXTImageBitmap *p_image, IO_handle p_stream, bool p_dither, uindex_t &r_bytes_written);
bool OXTImageEncodeGIF(OXTImageIndexedBitmap *p_bitmap, IO_handle p_stream, uindex_t &r_bytes_written);

bool OXTImageEncodeJPEG(OXTImageBitmap *p_image, OXTImageMetadata *p_metadata, IO_handle p_stream, uindex_t &r_bytes_written);

bool OXTImageEncodePNG(OXTImageBitmap *p_bitmap, OXTImageMetadata *p_metadata, IO_handle p_stream, uindex_t &r_bytes_written);
bool OXTImageEncodePNG(OXTImageIndexedBitmap *p_bitmap, OXTImageMetadata *p_metadata, IO_handle p_stream, uindex_t &r_bytes_written);

bool OXTImageEncodeBMP(OXTImageBitmap *p_bitmap, IO_handle p_stream, uindex_t &r_bytes_written);

bool OXTImageEncodeRawTrueColor(OXTImageBitmap *p_bitmap, IO_handle p_stream, Export_format p_format, uindex_t &r_bytes_written);
bool OXTImageEncodeRawIndexed(OXTImageBitmap *p_bitmap, IO_handle p_stream, uindex_t &r_bytes_written);
bool OXTImageEncodeRawIndexed(OXTImageIndexedBitmap *p_indexed, IO_handle p_stream, uindex_t &r_bytes_written);

bool OXTImageEncodePBM(OXTImageBitmap *p_bitmap, IO_handle p_stream, uindex_t &r_bytes_written);
bool OXTImageEncodePPM(OXTImageBitmap *p_bitmap, IO_handle p_stream, uindex_t &r_bytes_written);
bool OXTImageDecodeNetPBM(IO_handle p_stream, OXTImageBitmap *&r_bitmap);

// Legacy Functions
void OXTImageBitmapSetAlphaValue(OXTImageBitmap *p_bitmap, uint8_t p_alpha);

bool OXTImageParseMetadata(OXTExecContext& ctxt, OXTArrayRef p_array, OXTImageMetadata& r_metadata);
// MERG-2014-09-18: [[ ImageMetadata ]] Convert image metadata scruct to array
bool OXTImageGetMetadata(OXTExecPoint& ep, OXTImageMetadata& p_metadata);

////////////////////////////////////////////////////////////////////////////////

struct OXTImageCompressedBitmap
{
	uint32_t compression;
	uint8_t *data;
	uindex_t size;

	// PICT & RLE compression schemes don't encode these
	uindex_t width, height, depth;
	OXTColor *colors;
	uindex_t color_count;
	uint8_t *mask;
	uindex_t mask_size;

	uint8_t **planes;
	uindex_t *plane_sizes;
};

bool OXTImageCreateCompressedBitmap(uint32_t p_compression, OXTImageCompressedBitmap *&r_compressed);
bool OXTImageCopyCompressedBitmap(OXTImageCompressedBitmap *p_src, OXTImageCompressedBitmap *&r_dst);
void OXTImageFreeCompressedBitmap(OXTImageCompressedBitmap *p_compressed);

bool OXTImageCompressRLE(OXTImageBitmap *p_bitmap, OXTImageCompressedBitmap *&r_compressed);
bool OXTImageCompressRLE(OXTImageIndexedBitmap *p_indexed, OXTImageCompressedBitmap *&r_compressed);
bool OXTImageDecompressRLE(OXTImageCompressedBitmap *p_compressed, OXTImageBitmap *&r_bitmap);

bool OXTImageCompress(OXTImageBitmap *p_bitmap, bool p_dither, OXTImageCompressedBitmap *&r_compressed);

bool OXTImageGetMetafileGeometry(IO_handle p_stream, uindex_t &r_width, uindex_t &r_height);
bool OXTImageImport(IO_handle p_stream, IO_handle p_mask_stream, OXTPoint &r_hotspot, OXTStringRef &r_name, OXTImageCompressedBitmap *&r_compressed, OXTImageBitmap *&r_bitmap);
bool OXTImageExport(OXTImageBitmap *p_bitmap, Export_format p_format, OXTImagePaletteSettings *p_palette_settings, bool p_dither, OXTImageMetadata *metadata, IO_handle p_stream, IO_handle p_mask_stream);

bool OXTImageDecode(IO_handle p_stream, OXTBitmapFrame *&r_frames, uindex_t &r_frame_count);
bool OXTImageDecode(const uint8_t *p_data, uindex_t p_size, OXTBitmapFrame *&r_frames, uindex_t &r_frame_count);

bool OXTImageCreateClipboardData(OXTImageBitmap *p_bitmap, OXTDataRef &r_data);

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

#include "image_rep.h"

// IM-2013-10-30: [[ FullscreenMode ]] Factor out image rep creation & preparation
// Retrieve an image rep for the given file path.
bool OXTImageGetRepForFileWithStackContext(OXTStringRef p_path, OXTStack *p_stack, OXTImageRep *&r_rep);
// Retrieve an image rep for the given reference, which may be a file path or a url.
bool OXTImageGetRepForReferenceWithStackContext(OXTStringRef p_reference, OXTStack *p_stack, OXTImageRep *&r_rep);
// Retrieve an image rep for the named resource.
bool OXTImageGetRepForResource(OXTStringRef p_resource_file, OXTImageRep *&r_rep);

void OXTImagePrepareRepForDisplayAtDensity(OXTImageRep *p_rep, OXTGFloat p_density);

class OXTMutableImageRep : public OXTImageRep
{
public:
	// With a copy of the pixels. False is that there is no memory for it.
	static bool Create(OXTImage *p_owner, OXTImageBitmap *p_bitmap, OXTMutableImageRep *&r_rep);
	~OXTMutableImageRep();

	// Image Rep interface
	OXTImageRepType GetType() { return kOXTImageRepMutable; }
	uindex_t GetFrameCount();
	
	bool LockBitmap(uindex_t p_index, OXTGFloat p_density, OXTImageBitmap *&r_bitmap);
	void UnlockBitmap(uindex_t p_index, OXTImageBitmap *p_bitmap);
	
	bool LockImageFrame(uindex_t p_index, OXTGFloat p_density, OXTGImageFrame& r_frame);
	void UnlockImageFrame(uindex_t p_index, OXTGImageFrame& p_frame);
	
	bool GetGeometry(uindex_t &r_width, uindex_t &r_height);
	// IM-2014-11-25: [[ ImageRep ]] Added ImageRep method to get frame duration.
	bool GetFrameDuration(uindex_t p_index, uint32_t &r_duration);
	
	uint32_t GetDataCompression();

	// implementation
	
	// IM-2013-12-17: [[ Bug 11604 ]] Notify image rep when the image object is moved
	void owner_rect_changed(const OXTRectangle &p_new_rect);
	
	bool copy_selection(OXTImageBitmap *&r_bitmap);

	Boolean image_mfocus(int2 x, int2 y);
	Boolean image_mdown(uint2 which);
	Boolean image_mup(uint2 which);
	Boolean image_doubledown(uint2 which);
	Boolean image_doubleup(uint2 which);

	bool has_selection();

	void drawsel(OXTDC *dc);
	void drawselrect(OXTDC *dc);

	// Makes the picture as it is now the one that undo goes back to. A handler of the
	// undoChanged message that this sends can delete the image, or give it another picture:
	// it is false then, and this isn't the image's picture any more, if it still is at all.
	bool saveundo();
	void image_undo(Ustruct *p_undo);

	void startdraw();
	void continuedraw();
	void enddraw();

	void canceldraw();

	// Whether something is being drawn, or a selection moved, with the tool that is chosen.
	// Another one ends it as it is.
	bool isdrawing();
	// Whether the tool has what it needs to go on with the drawing
	bool candraw() const;
	void dropdraw();

	// Whether something is being drawn, or is selected
	bool isbusy() const;

	// Puts what was moved or pasted down where it is now
	void putdownsel();

	// False is that there is no memory for what it draws over
	bool startrub();
	OXTRectangle continuerub(Boolean line);
	void endrub();

	void startseldrag();
	void endsel();

	void put_brush(int2 x, int2 y, OXTBrush *which);

	OXTRectangle drawbrush(Tool which);
	void drawbucket();
	OXTRectangle drawline(Boolean cancenter);
	OXTRectangle drawreg();
	OXTRectangle drawroundrect();
	OXTRectangle drawoval();
	OXTRectangle drawpencil();
	OXTRectangle drawrectangle();

	void fill_path(OXTGPathRef p_path);
	void stroke_path(OXTGPathRef p_path);
	void draw_path(OXTGPathRef p_path);
	void apply_stroke_style(OXTGContextRef p_context, bool p_miter);
	void apply_fill_paint(OXTGContextRef p_context, OXTPatternRef p_pattern, const OXTColor &p_color);
	void apply_stroke_paint(OXTGContextRef p_context, OXTPatternRef p_pattern, const OXTColor &p_color);

	void fillimage(const OXTRectangle &drect);
	void eraseimage(const OXTRectangle &drect);

	void selimage();

	// Takes the selection up from the picture. False is that there is no memory for it: the
	// picture is as it was then.
	bool getsel(Boolean cut);
	void cutoutsel();
	OXTRectangle clipsel() const;
	void stampsel();
	void rotatesel(int2 angle);
	void flipsel(Boolean ishorizontal);

	void pasteimage(OXTImageBitmap *p_bitmap);

    // MERG-2014-09-16: [[ ImageMetadata ]] Support for image metadata property
    bool GetMetadata(OXTImageMetadata& r_metadata);
    
    void Lock();
    void Unlock();
    
    bool IsLocked() const;

private:
	// (The bitmap becomes this one's own)
	OXTMutableImageRep(OXTImage *p_owner, OXTImageBitmap *p_bitmap);

	OXTImage *m_owner;
	OXTGImageFrame m_gframe;
	OXTImageBitmap *m_locked_bitmap;

	OXTImageBitmap *m_bitmap;
	OXTImageBitmap *m_selection_image;
	OXTImageBitmap *m_rub_image;
	OXTGRaster m_draw_mask;

	/* DUPE */ OXTRectangle rect;

	/* DUPE */OXTRectangle selrect;

	/* DUPE */uint32_t state;

	/* DUPE */int16_t mx, my;
	/* DUPE */int16_t startx, starty;

	// What is being drawn: with which tool, whether it takes away, whether it has the pointer,
	// where it is new since the last move of the mouse, and the points of a polygon or a
	// curve. Each image has its own, as a polygon can be left for a drawing in another image.
	Tool drawtool;
	Boolean erasing;
	bool grabbed;
	OXTRectangle newrect;
	OXTPoint *points;
	uint2 polypoints;
    
    bool m_is_locked;
};

class OXTImageNeed
{
public:
	OXTImageNeed(OXTObject *p_object);
	~OXTImageNeed();

	void Add(OXTImageNeed *&p_list);
	void Remove(OXTImageNeed *&p_list);

	OXTObject *GetObject();
	OXTImageNeed *GetNext();

private:
	OXTObjectHandle m_object;
	OXTImageNeed *m_prev;
	OXTImageNeed *m_next;
};

typedef OXTObjectProxy<OXTImage>::Handle OXTImageHandle;

// OXT-Beyond: an entry of an image's frameDurations that a script left
//   empty: that frame keeps the duration its file gives it.
#define kOXTImageFrameDurationFromFile UINT32_MAX

class OXTImage : public OXTControl, public OXTMixinObjectHandle<OXTImage>
{
public:
    
    enum { kObjectType = CT_IMAGE };
    using OXTMixinObjectHandle<OXTImage>::GetHandle;

private:
    
	friend class OXTHcbmap;
	friend class OXTHcpict;
	friend class OXTMutableImageRep;

	// The images that getactive() and getedited() give
	static OXTImageHandle activeimage;
	static OXTImageHandle editedimage;

	OXTImageRep *m_rep;
	// IM-2013-11-05: [[ RefactorGraphics ]] Resampled image rep used to store cached
	// best-quality scaled image
	OXTResampledImageRep *m_resampled_rep;

	// A bitmap that lockbitmap() gave, until unlockbitmap() has it back. It
	// belongs to a frame of rep, or its pixels do to image, or it is its own.
	struct LockedBitmap
	{
		LockedBitmap *next;
		OXTImageBitmap *bitmap;
		OXTImageRep *rep;
		uint32_t frame;
		OXTGImageRef image;
	};
	// (More than one when intersect() compares two buttons with the same icon)
	LockedBitmap *m_locked_bitmaps;
	bool keeplock(bool p_is_locked, LockedBitmap *p_lock, OXTImageBitmap *&r_bitmap);

	uint32_t m_image_opened;

	bool m_has_transform;
	OXTGAffineTransform m_transform;
	
    OXTRectangle m_center_rect;
    
	// MW-2013-10-25: [[ Bug 11300 ]] These control whether a horz/vert flip is
	//   applied to the transform on referenced images (set by the flip cmd).
	bool m_flip_x : 1;
	bool m_flip_y : 1;

	OXTImageNeed *m_needs;
	// (Whether they are told when the image changes)
	bool m_tells_needs;
	
	uint32_t m_current_width;
	uint32_t m_current_height;

	int2 xhot;
	int2 yhot;
	uint2 angle;
	int2 currentframe;
	int2 repeatcount;
	int2 irepeatcount;
	uint1 resizequality;
	OXTStringRef filename;
	static int2 magmx;
	static int2 magmy;
	static OXTRectangle magrect;
	static OXTObject *magtoredraw;

	static Boolean filledborder;
	static OXTBrush brush;
	static OXTBrush spray;
	static OXTBrush eraser;
	static OXTCursorRef cursor;
	static OXTCursorRef defaultcursor;
	static uint2 cmasks[8];
    
    // MM-2014-07-31: [[ ThreadedRendering ]] Used to ensure the image animate message is only posted from a single thread.
    bool m_animate_posted : 1;

	// OXT-Beyond: the frameDurations and playRate of an animated image.
	//   m_frame_durations holds a script's own duration, in milliseconds,
	//   for each frame it named (kOXTImageFrameDurationFromFile for one it
	//   left empty); nil, the default, means every frame keeps the
	//   duration its file gives it. m_play_rate divides every duration; 1,
	//   the default, leaves them as they are. Neither is saved with the
	//   stack, so a stack an older engine saved (or opens) animates exactly
	//   as before.
	uint32_t *m_frame_durations;
	uindex_t m_frame_durations_count;
	double m_play_rate;
	
public:
	// replace the current image data with the new bitmap
	// IM-2013-07-19: [[ ResIndependence ]] add scale param for hi-res images
	bool setbitmap(OXTImageBitmap *p_bitmap, OXTGFloat p_scale, bool p_update_geometry = false);

	// OXT-Beyond: pixels held uncompressed while the paintCompression is
	//   "none" (setbitmap) are compressed now, with the paintCompression
	//   in force (as "rle" does when that is still "none"), because their
	//   data is about to be saved, read or copied. Anything else is left as
	//   it is: the paint tools' pixels are recompress()'s.
	bool ensurecompressed();

	// MW-2013-09-05: [[ Bug 11127 ]] These are used when saving / loading an image
	//   they hold the control's colors, as the ones serialized in OXTObject are the
	//   image colors (for <= 8 color RLE images).
	static bool s_have_control_colors;
	static uint16_t s_control_color_count;
	static OXTColor *s_control_colors;
	static OXTStringRef *s_control_color_names;
	static uint16_t s_control_pixmap_count;
	static OXTPatternInfo *s_control_pixmapids;
	static uint16_t s_control_color_flags;
	// Lets go of those that were read from a file and that no image has taken
	static void forgetcontrolcolors(void);
	
	// IM-2014-05-21: [[ HiResPatterns ]] Convert image resize quality to OXTGImageFilter
	static OXTGImageFilter resizequalitytoimagefilter(uint8_t p_quality);

private:
	void setrep(OXTImageRep *p_rep);
	
	bool setcompressedbitmap(OXTImageCompressedBitmap *p_compressed);
	// OXT-Beyond: holds a copy of the pixels uncompressed (OXTUncompressedImageRep).
	bool setuncompressedbitmap(OXTImageBitmap *p_bitmap);
	// OXT-Beyond: as setcompressedbitmap, with the pixels compressed as "rle"
	//   does it, whatever the paintCompression. For pixels that are the
	//   image's own and that the paintCompression has no room for.
	bool setrlebitmap(OXTImageBitmap *p_bitmap);
	bool setfilename(OXTStringRef p_filename);
	bool setdata(void *p_data, uindex_t p_size);
	
	void notifyneeds(bool p_deleting);
	

	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
public:
	OXTImage();
	OXTImage(const OXTImage &iref);
	// virtual functions from OXTObject
	virtual ~OXTImage();
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();
	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    
    virtual bool visit_self(OXTObjectVisitor *p_visitor);
    
	virtual void open();
	virtual void close();

	// Closes the image for a field that shows it in its text. What is being done to the picture
	// with the paint tools goes on as long as something else has the image open, or when it is
	// opened again at once. (A field does that with each image of a text that it lays out anew,
	// which can be because the painting has just begun.)
	//
	// (Virtual, as what opens it is: so a field doesn't need the file of the images)
	virtual void closeshown(bool p_opened_again);

	// The same for a button that had it as its icon. What was done to the picture and is over,
	// such as a flip, is compressed then, as by anything else that closes the image: so its
	// paintCompression says at once what it is compressed as
	void closeicon();

	virtual Boolean mfocus(int2 x, int2 y);
	virtual Boolean mdown(uint2 which);
	virtual Boolean mup(uint2 which, bool p_release);
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
	virtual void letgo(bool p_send_mouse_up, bool p_release);
	virtual void timer(OXTNameRef mptr, OXTParameter *params);
	virtual void applyrect(const OXTRectangle &nrect);

	virtual void select();
	virtual void deselect();
	virtual void undo(Ustruct *us);
	virtual void freeundo(Ustruct *us);
	
	// MW-2011-09-20: [[ Collision ]] Compute shape of image - will use mask directly if possible.
	virtual bool lockshape(OXTObjectShape& r_shape);
	virtual void unlockshape(OXTObjectShape& shape);
	// IM-2013-10-16: [[ ResIndependence ]] Compute the shape from the image bitmap data
	bool lockbitmapshape(const OXTRectangle &p_bounds, const OXTPoint &p_origin, OXTObjectShape &r_shape);

	// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
	virtual void draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite);
	
	// MW-2012-03-28: [[ Bug 10130 ]] No-op for images as there is no font.
	virtual bool recomputefonts(OXTFontRef parent_font, bool force);

	// virtual functions from OXTControl
	IO_stat load(IO_handle stream, uint32_t version);
	IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);
	IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);

	virtual OXTControl *clone(Boolean attach, Object_pos p, bool invisible);
	virtual Boolean maskrect(const OXTRectangle &srect);
	virtual bool layer_computeunadorned(void);

	// MW-2013-09-05: [[ UnicodifyImage ]] Returns true if the image is editable.
	bool iseditable(void) const { return OXTStringIsEmpty(filename); }
	
	OXTImageRep *getrep() const { return m_rep; }

	// The image that has something selected in it with the select tool (the selectedImage), and
	// the one that is painted in, or was last. There may be none (nil). In every message that
	// is sent, a script can delete it, or make it another one.
	static OXTImage *getactive(void);
	static OXTImage *getedited(void);

	// At the start there is none
	static void initializeinuse(void);

	// None is painted in any more. Something unfinished in it stays as it is.
	static void forgetedited(void);

	bool isediting() const;
	// Whether the picture that is being edited is shown as it is. A script can give the image
	// another size or an angle then: the picture is drawn with them, as any is.
	bool iseditingtosize() const;
	// Whether the paint tools can go on in the picture that they have of the image
	bool canedit() const;
	void startediting(uint16_t p_which);
	void finishediting();
	void sourcerectchanged(OXTRectangle p_newrect);

	void invalidate_rep(OXTRectangle &p_rect);

	bool convert_to_mutable();
	bool reopenediting(const OXTImageBitmap *p_like);

	void resetimage();

	void flip(bool horz);
	
	void rotate_transform(int32_t p_angle);
	void resize_transform();
	void flip_transform();
	void apply_transform();

	// OXT-Beyond: Gives an image whose size is not locked the size of its picture,
	//   around the middle that it has. A turned one is turned after that.
	void takepicturesize(uint32_t p_width, uint32_t p_height);

	// OXT-Beyond: Gives the image the size that it is drawn with, and returns
	//   whether it had another one. One that is turned gets it only when it is
	//   drawn, after its lockLoc was set to false.
	virtual bool updaterect(void);

	uint8_t getresizequality()
	{
		return resizequality;
	}

	// IM-2014-05-21: [[ HiResPatterns ]] Return the image filter used when transforming this image
	OXTGImageFilter getimagefilter()
	{
		return resizequalitytoimagefilter(resizequality);
	}

    void getcurrentcolor(OXTGPaintRef& r_current_color);
    
	void setframe(int32_t p_newframe);
	void advanceframe();

	uint32_t getcompression();

	// IM-2014-05-12: [[ ImageRepUpdate ]] Returns a bitmap version of the image at the requested size.
	// IM-2024-09-02: [[ Bug 13295 ]] Replace scale param with optional target size.
	// Release the bitmap with unlockbitmap() once done with it.
	bool lockbitmap(bool p_premultiplied, bool p_update_transform, const OXTGIntegerSize *p_size, OXTImageBitmap *&r_bitmap);

	// get the current (transformed) image data
	bool lockbitmap(OXTImageBitmap *&r_bitmap, bool p_premultiplied, bool p_update_transform = true);
	void unlockbitmap(OXTImageBitmap *p_bitmap);
	
	// IM-2013-07-26: [[ ResIndependence ]] create bitmap copy of transformed image.
	// IM-2014-09-02: [[ Bug 13295 ]] Remove unused scale param.
	bool copybitmap(bool p_premultiplied, OXTImageBitmap *&r_bitmap);

	// IM-2013-07-19: [[ ResIndependence ]] get image source size (in points)
	bool getsourcegeometry(uint32_t &r_pixwidth, uint32_t &r_pixheight);
	void getgeometry(uint32_t &r_pixwidth, uint32_t &r_pixheight);

	// IM-2013-11-06: [[ RefactorGraphics ]] get the image rep & transform used to render the image
	bool get_rep_and_transform(OXTImageRep *&r_rep, bool &r_has_transform, OXTGAffineTransform &r_transform);
	
	// IM-2013-10-30: [[ FullscreenMode ]] Returns the stack device scale or 1.0 if image object not attached
	OXTGFloat getdevicescale(void);
	
	void addneed(OXTObject *p_object);

	void endsel();

	// in idraw.cc
	void drawme(OXTDC *dc, int2 sx, int2 sy, uint2 sw, uint2 sh, int2 dx, int2 dy, uint2 dw, uint2 dh);
	void drawcentered(OXTDC *dc, int2 x, int2 y, Boolean reverse);
    void drawnodata(OXTDC *dc, uint2 sw, uint2 sh, int2 dx, int2 dy, uint2 dw, uint2 dh);

    void drawwithgravity(OXTDC *dc, OXTRectangle rect, OXTGravity gravity);

	void canceldraw(void);
	// The image that the stack called Magnify shows a part of. nil when it shows none
	static OXTImage *getmagnified(void);
	void startmag(int2 x, int2 y);
	void endmag(Boolean close);
	void drawmagrect(OXTDC *dc);
	void magredrawdest(const OXTRectangle &brect);
	// MW-2012-01-05: [[ Bug 9895 ]] Magnifier redraw now targets a context, rather than fixed window.
	void magredrawrect(OXTContext *context, const OXTRectangle &dirty);
	Boolean magmfocus(int2 x, int2 y);
	Boolean magmdown(uint2 which);
	Boolean magmup(uint2 which);
	Boolean magdoubledown(uint2 which);
	Boolean magdoubleup(uint2 which);
	// in iutil.cc
	static void init();
	static void shutdown();
	
	void cutimage();
	// False if the system's clipboard did not take it
	bool copyimage();
	void selimage();
	void delimage();
	void pasteimage(OXTImage *clipimage);

	void rotatesel(int2 angle);
	void flipsel(Boolean ishorizontal);

	void compute_gravity(OXTRectangle &trect, int2 &xorigin, int2 &yorigin);
	void finishcropping(void);
	void crop(OXTRectangle *newrect);
	void createbrush(Properties which);

	static OXTBrush *getbrush(Tool p_which);

	OXTCursorRef createcursor();
	OXTCursorRef getcursor(bool p_is_default = false);
	bool createpattern(OXTPatternRef &r_pattern);
	// in ifile.cc
	Boolean noblack();
	void recompress();
	bool decompressbrush(OXTGImageRef &r_brush);
	void openimage();
	void closeimage();
	void releasepictures();
	void prepareimage();
	void reopen(bool p_newfile, bool p_lock_size = false);
	// in iimport.cc
	IO_stat import(OXTStringRef newname, IO_handle stream, IO_handle mstream);

	// Return a shared string containing the image data in the format required for
	// publishing to the clipboard. For PNG, GIF, JPEG images this is the text 
	// property of the image. For RAW images, the data will be compressed and
	// returned as PNG.
	bool getclipboardtext(OXTDataRef& r_data);
	
	// MW-2011-09-13: [[ Masks ]] Updated to return a 'OXTWindowMask'
	// IM-2014-10-22: [[ Bug 13746 ]] Add size parameter to allow scaled window shapes
	OXTWindowShape *makewindowshape(const OXTGIntegerSize &p_size);
	
#if defined(_MAC_DESKTOP)
	CGImageRef converttodragimage(void);
#elif defined(_WINDOWS_DESKTOP)
	void converttodragimage(OXTDataRef& r_output);
#endif

	void set_gif(uint1 *data, uint4 length);

	//OXTString getrawdata(void);
    void getrawdata(OXTDataRef& r_data);
    
	OXTImage *next()
	{
		return (OXTImage *)OXTDLlist::next();
	}

	OXTImage *prev()
	{
		return (OXTImage *)OXTDLlist::prev();
	}

	void totop(OXTImage *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}

	void insertto(OXTImage *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}

	void appendto(OXTImage *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}

	void append(OXTImage *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}

	void splitat(OXTImage *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}

	OXTImage *remove(OXTImage *&list)
	{
		return (OXTImage *)OXTDLlist::remove((OXTDLlist *&)list);
	}

	////////// PROPERTY SUPPORT METHODS

	void GetTransparencyData(OXTExecContext &ctxt, bool p_flatten, OXTDataRef &r_data);
	void SetTransparencyData(OXTExecContext &ctxt, bool p_flatten, OXTDataRef p_data);
	
	////////// PROPERTY ACCESSORS

	void GetXHot(OXTExecContext& ctxt, integer_t& r_x);
	void SetXHot(OXTExecContext& ctxt, integer_t p_x);
	void GetYHot(OXTExecContext& ctxt, integer_t& r_y);
	void SetYHot(OXTExecContext& ctxt, integer_t p_y);
	void GetHotSpot(OXTExecContext& ctxt, OXTPoint& r_spot);
	void SetHotSpot(OXTExecContext& ctxt, OXTPoint p_spot);
	void GetFileName(OXTExecContext& ctxt, OXTStringRef& r_name);
	void SetFileName(OXTExecContext& ctxt, OXTStringRef p_name);
	void GetAlwaysBuffer(OXTExecContext& ctxt, bool& r_setting);
	void SetAlwaysBuffer(OXTExecContext& ctxt, bool setting);
	void GetImagePixmapId(OXTExecContext& ctxt, uinteger_t*& r_id);
	void SetImagePixmapId(OXTExecContext& ctxt, uinteger_t* p_id);
	void GetMaskPixmapId(OXTExecContext& ctxt, uinteger_t*& r_id);
	void SetMaskPixmapId(OXTExecContext& ctxt, uinteger_t* p_id);
	void GetDontDither(OXTExecContext& ctxt, bool& r_setting);
	void SetDontDither(OXTExecContext& ctxt, bool setting);
	void GetMagnify(OXTExecContext& ctxt, bool& r_setting);
	void SetMagnify(OXTExecContext& ctxt, bool setting);
	void GetSize(OXTExecContext& ctxt, uinteger_t& r_size);
	void GetCurrentFrame(OXTExecContext& ctxt, uinteger_t& r_frame);
	void SetCurrentFrame(OXTExecContext& ctxt, uinteger_t p_frame);
	void GetFrameCount(OXTExecContext& ctxt, integer_t& r_count);
	void GetPalindromeFrames(OXTExecContext& ctxt, bool& r_setting);
	void SetPalindromeFrames(OXTExecContext& ctxt, bool setting);
	void GetConstantMask(OXTExecContext& ctxt, bool& r_setting);
	void SetConstantMask(OXTExecContext& ctxt, bool setting);
	void GetRepeatCount(OXTExecContext& ctxt, integer_t& r_count);
	void SetRepeatCount(OXTExecContext& ctxt, integer_t p_count);
	// OXT-Beyond: the duration the animation timer waits on the given
	//   frame: the file's own, or the frameDurations' entry for it, divided
	//   by the playRate. With neither property set it is exactly what the
	//   image rep's GetFrameDuration answers, so old stacks keep their pace.
	bool getplaybackframeduration(uindex_t p_index, uint32_t &r_duration);
	// OXT-Beyond: frameDurations and playRate
	void GetFrameDurations(OXTExecContext& ctxt, OXTStringRef& r_durations);
	void SetFrameDurations(OXTExecContext& ctxt, OXTStringRef p_durations);
	void GetPlayRate(OXTExecContext& ctxt, double& r_rate);
	void SetPlayRate(OXTExecContext& ctxt, double p_rate);
	void GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height);
	void GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width);
	void GetText(OXTExecContext& ctxt, OXTDataRef& r_text);
	void SetText(OXTExecContext& ctxt, OXTDataRef p_text);
	void GetImageData(OXTExecContext& ctxt, OXTDataRef& r_data);
    void SetImageData(OXTExecContext& ctxt, OXTDataRef p_data);
	void GetMaskData(OXTExecContext& ctxt, OXTDataRef& r_data);
	void SetMaskData(OXTExecContext& ctxt, OXTDataRef p_data);
	void GetAlphaData(OXTExecContext& ctxt, OXTDataRef& r_data);
	void SetAlphaData(OXTExecContext& ctxt, OXTDataRef p_data);
	void GetResizeQuality(OXTExecContext& ctxt, intenum_t& r_quality);
	void SetResizeQuality(OXTExecContext& ctxt, intenum_t p_quality);
	void GetPaintCompression(OXTExecContext& ctxt, intenum_t& r_compression);
	void GetAngle(OXTExecContext& ctxt, integer_t& r_angle);
	void SetAngle(OXTExecContext& ctxt, integer_t p_angle);
    // SN-2014-06-23: [[ IconGravity ]] Getters and setters added
    void SetCenterRectangle(OXTExecContext& ctxt, OXTRectangle *p_rectangle);
    void GetCenterRectangle(OXTExecContext& ctxt, OXTRectangle *&r_rectangle);
    void GetMetadataProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue& r_value);
    
    virtual void SetBlendLevel(OXTExecContext& ctxt, uinteger_t level);
	virtual void SetInk(OXTExecContext& ctxt, intenum_t ink);
	virtual void SetLockLocation(OXTExecContext& ctxt, bool setting);
    virtual void SetVisible(OXTExecContext& ctxt, uinteger_t part, bool setting);
};

extern bool OXTU_israwimageformat(Export_format p_format);

#endif
