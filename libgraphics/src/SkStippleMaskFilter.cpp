/*
 * Copyright 2012 Google Inc.
 *
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "graphics.h"
#include "graphics-internal.h"
#include "SkStippleMaskFilter.h"
#include <SkString.h>

bool SkStippleMaskFilter::filterMask(SkMask* dst,
                                     const SkMask& src,
                                     const SkMatrix& matrix,
                                     SkIPoint* margin) const {

    if (src.fFormat != SkMask::kA8_Format) {
        return false;
    }

    dst->fBounds = src.fBounds;
    dst->fRowBytes = dst->fBounds.width();
    dst->fFormat = SkMask::kA8_Format;
    dst->fImage = NULL;

    // OXT-Beyond: Skia asks for the bounds of a whole shape first, without an image, and
    // gives the part of it that is drawn then (SkMaskFilter::filterPath). The dots were
    // counted from the corner of that part. When a part was drawn again, its dots could be
    // where those around it have none.
    if (NULL == src.fImage) {
        fCorner.set(src.fBounds.fLeft, src.fBounds.fTop);
    }

    if (NULL != src.fImage) {
        size_t dstSize = dst->computeImageSize();
        if (0 == dstSize) {
            return false;   // too big to allocate, abort
        }

        dst->fImage = OXTGMaskAllocImage(dstSize);
        if (nullptr == dst->fImage) {
            return false;
        }

        uint8_t* srcScanLine = src.fImage;
        uint8_t* scanline = dst->fImage;

        uint32_t from = 0;
        if (fOfWhole) {
            from = (uint32_t)src.fBounds.fLeft - (uint32_t)fCorner.fX
                + (uint32_t)src.fBounds.fTop - (uint32_t)fCorner.fY;
        }

        for (int y = 0; y < src.fBounds.height(); ++y) {
            for (int x = 0; x < src.fBounds.width(); ++x) {
                scanline[x] = srcScanLine[x] && ((from+x+y) & 0x1) ? 0xFF : 0x00;
            }
            scanline += dst->fRowBytes;
            srcScanLine += src.fRowBytes;
        }
    }

    return true;
}

#ifndef SK_IGNORE_TO_STRING
void SkStippleMaskFilter::toString(SkString* str) const {
    str->append("SkStippleMaskFilter: ()");
}
#endif

sk_sp<SkFlattenable> SkStippleMaskFilter::CreateProc(SkReadBuffer& buf) {
    return sk_make_sp<SkStippleMaskFilter>();
}
