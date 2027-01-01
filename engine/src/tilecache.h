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

#ifndef __OXT_TILE_CACHE__
#define __OXT_TILE_CACHE__

// The tilecache opaque handle.
typedef struct OXTTileCache *OXTTileCacheRef;

// The callback type required to render layers.
typedef bool (*OXTTileCacheRenderCallback)(void *context, OXTGContextRef target, const OXTRectangle32& region);

// The compositor cleanup callback
typedef void (*OXTTileCacheCleanupCallback)(void *context);
// The compositor flush callback.
typedef void (*OXTTileCacheFlushCallback)(void *context);
// Construction of tiles is about to begin.
typedef bool (*OXTTileCacheBeginTilingCallback)(void *context);
// Construction of tiles is about to end.
typedef bool (*OXTTileCacheEndTilingCallback)(void *context);
// The tile allocation compositor callback.
typedef bool (*OXTTileCacheAllocateTileCallback)(void *context, int32_t size, const void *bits, uint32_t stride, void*& r_tile);
// The tile deallocation compositor callback.
typedef void (*OXTTileCacheDeallocateTileCallback)(void *context, void *tile);
// Compositing of the current frame has begun.
typedef bool (*OXTTileCacheBeginFrameCallback)(void *context, OXTStackSurface *surface, OXTGRegionRef dirty);
// Compositing of the current frame has ended.
typedef bool (*OXTTileCacheEndFrameCallback)(void *context, OXTStackSurface *surface);
// Compositing of a layer has begun (layers are never nested).
typedef bool (*OXTTileCacheBeginLayerCallback)(void *context, const OXTRectangle& clip, uint32_t opacity, uint32_t ink);
// Compositing of a layer has ended.
typedef bool (*OXTTileCacheEndLayerCallback)(void *context);
// Composite the tile at the given location.
typedef bool (*OXTTileCacheCompositeTileCallback)(void *context, int32_t x, int32_t y, void *tile);
// Composite a tile-sized rectangle at the given location.
typedef bool (*OXTTileCacheCompositeRectCallback)(void *context, int32_t x, int32_t y, uint32_t color);
// Snapshot of the current frame has begun.
typedef bool (*OXTTileCacheBeginSnapshotCallback)(void *context, OXTRectangle area, OXTGRaster &target);
// Snapshot of the current frame has ended.
typedef bool (*OXTTileCacheEndSnapshotCallback)(void *context, OXTRectangle area, OXTGRaster &target);

// The compositor description structure.
struct OXTTileCacheCompositor
{
	void *context;
	OXTTileCacheCleanupCallback cleanup;
	OXTTileCacheFlushCallback flush;
	OXTTileCacheBeginTilingCallback begin_tiling;
	OXTTileCacheEndTilingCallback end_tiling;
	OXTTileCacheAllocateTileCallback allocate_tile;
	OXTTileCacheDeallocateTileCallback deallocate_tile;
	OXTTileCacheBeginFrameCallback begin_frame;
	OXTTileCacheEndFrameCallback end_frame;
	OXTTileCacheBeginLayerCallback begin_layer;
	OXTTileCacheEndLayerCallback end_layer;
	OXTTileCacheCompositeTileCallback composite_tile;
	OXTTileCacheCompositeRectCallback composite_rect;
	OXTTileCacheBeginSnapshotCallback begin_snapshot;
	OXTTileCacheEndSnapshotCallback end_snapshot;
};

// The types of compositor that are supported.
enum OXTTileCacheCompositorType
{
	kOXTTileCacheCompositorNone,
	kOXTTileCacheCompositorSoftware,
	kOXTTileCacheCompositorCoreGraphics,
	kOXTTileCacheCompositorOpenGL,
	kOXTTileCacheCompositorStaticOpenGL,
	kOXTTileCacheCompositorDynamicOpenGL
};

// The layer description structure.
// IM-2014-02-28: [[ Bug 11617 ]] Update tilecache layer to use 32-bit rectangles
struct OXTTileCacheLayer
{
	// The previous id of the layer (or zero if new).
	uint32_t id;
	// The region the layer touches.
	OXTRectangle32 region;
	// OXT-Beyond: The point of a sprite that its content is kept and rendered relative to.
	// (Scenery does not use it.)
	int32_t origin_x, origin_y;
	// This should be true if the layer is completely opaque in region.
	bool is_opaque;
	// The clipping rectangle to apply to the layer.
	OXTRectangle32 clip;
	// The opacity of the layer (0 transparent, 255 solid).
	uint32_t opacity;
	// The ink to use when compositing the layer.
	uint32_t ink;
	// The rendering callback to use to render the layer.
	OXTTileCacheRenderCallback callback;
	// The render callback context ptr.
	void *context;
};

// Create a tilecache using the given tile size and cache limit.
bool OXTTileCacheCreate(int32_t tile_size, uint32_t cache_limit, OXTTileCacheRef& r_tilecache);
// Destroy the given tilecache.
void OXTTileCacheDestroy(OXTTileCacheRef self);

// Activates the tilecache that was previously deactivated.
void OXTTileCacheActivate(OXTTileCacheRef self);
// Deactivates a tilecache.
void OXTTileCacheDeactivate(OXTTileCacheRef self);

// Returns true if the tilecache mechanism on this platform supports the given
// compositor type.
bool OXTTileCacheSupportsCompositor(OXTTileCacheCompositorType type);

// Check to see if the tile cache is valid. It can become invalid if a memory
// allocation error occurs while performing any method. An invalid cache must
// be flushed before it can be used again.
bool OXTTileCacheIsValid(OXTTileCacheRef self);
// Check to see if the tilecache is clean - i.e. has just been flushed.
bool OXTTileCacheIsClean(OXTTileCacheRef self);

// Configure the cache limit of the tilecache.
void OXTTileCacheSetCacheLimit(OXTTileCacheRef self, uint32_t new_cachelimit);
// Fetch the cache limit of the tilecache.
uint32_t OXTTileCacheGetCacheLimit(OXTTileCacheRef self);

// Set the tile size of the tilecache.
void OXTTileCacheSetTileSize(OXTTileCacheRef self, uint32_t new_tilesize);
// Fetch the tile size of the tilecache
int32_t OXTTileCacheGetTileSize(OXTTileCacheRef self);

// Change the viewport of the tilecache. The tiling origin of the scenery tiles
// is taken to be the top-left of the viewport.
void OXTTileCacheSetViewport(OXTTileCacheRef self, const OXTRectangle& new_viewport);
// Fetch the viewport of the tilecache.
OXTRectangle OXTTileCacheGetViewport(OXTTileCacheRef self);

// Set the compositor of the tilecache.
void OXTTileCacheSetCompositor(OXTTileCacheRef self, OXTTileCacheCompositorType type);
// Set the compositor that the tilecache gets when it is activated. It has none until then.
void OXTTileCacheSetCompositorForLater(OXTTileCacheRef self, OXTTileCacheCompositorType type);
// Fetch the type of compositor of the tilecache.
OXTTileCacheCompositorType OXTTileCacheGetCompositor(OXTTileCacheRef self);

// Flush all cached tiles and sprites from the tilecache.
void OXTTileCacheFlush(OXTTileCacheRef self);
// Minimize the amount of memory used by the tilecache.
void OXTTileCacheCompact(OXTTileCacheRef self);

// OXT-Beyond: Which layers are new, gone or somewhere else is found out when a frame is put
// together (see OXTTileCacheEndFrame). What must be told is that a layer shows something else.

// OXT-Beyond: The given scenery layer has moved, or shows something else everywhere: what is
// cached of it goes.
void OXTTileCacheForgetScenery(OXTTileCacheRef self, uint32_t layer);
// The given scenery layer has changed within the given region.
void OXTTileCacheUpdateScenery(OXTTileCacheRef self, uint32_t layer, const OXTRectangle32& region);

// The given sprite has been removed.
void OXTTileCacheRemoveSprite(OXTTileCacheRef self, uint32_t id);
// OXT-Beyond: The given sprite shows something else everywhere: what is cached of it goes.
void OXTTileCacheForgetSprite(OXTTileCacheRef self, uint32_t id);
// The given sprite has changed within the given region.
void OXTTileCacheUpdateSprite(OXTTileCacheRef self, uint32_t id, const OXTRectangle32& region);
// The given sprite's cached tiles are scrolled by the given amount.
void OXTTileCacheScrollSprite(OXTTileCacheRef self, uint32_t id, int32_t dx, int32_t dy);

// Start processing a new frame.
void OXTTileCacheBeginFrame(OXTTileCacheRef self);
// Finish processing the current frame, generating any required tiles.
void OXTTileCacheEndFrame(OXTTileCacheRef self);

// Render a scenery layer with the given parameters into the current frame.
void OXTTileCacheRenderScenery(OXTTileCacheRef self, OXTTileCacheLayer& layer);
// Render a sprite layer with the given parameters into the current frame.
void OXTTileCacheRenderSprite(OXTTileCacheRef self, OXTTileCacheLayer& layer);
// Render a direct sprite layer with the given parameters into the current frame.
void OXTTileCacheRenderDirectSprite(OXTTileCacheRef self, OXTTileCacheLayer& layer, const void *color_bits, const void *alpha_bits);

// Composite the current frame onto the given surface.
bool OXTTileCacheComposite(OXTTileCacheRef self, OXTStackSurface *surface, OXTGRegionRef region);

// Render the current frame into an offscreen buffer.
bool OXTTileCacheSnapshot(OXTTileCacheRef self, OXTRectangle area, OXTGImageRef& r_pixmap);

// Configure the tilecache to use the software compositor.
bool OXTTileCacheSoftwareCompositorConfigure(OXTTileCacheRef p_tilecache, OXTTileCacheCompositor& compositor);
// Configure the tilecache to use the software compositor.
bool OXTTileCacheCoreGraphicsCompositorConfigure(OXTTileCacheRef p_tilecache, OXTTileCacheCompositor& compositor);
// Configure the tilecache to use the opengl compositor.
bool OXTTileCacheOpenGLCompositorConfigure(OXTTileCacheRef p_tilecache, OXTTileCacheCompositor& compositor);

#endif
