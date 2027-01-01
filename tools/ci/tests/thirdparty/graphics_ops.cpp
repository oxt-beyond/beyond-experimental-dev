/* Drives libgraphics, and Skia under it, from a file: for
 * tools/ci/fuzz_graphics.py and tools/ci/tests/test_graphics_ops.py.
 *
 *   graphics_ops drawing <file>   plays the file as drawing data, the
 *                                 bytes a script can put in an image,
 *                                 whole and then a part of it scaled
 *   graphics_ops ops <file>       reads the file as calls on a context
 *
 * In "ops" every byte is read in turn. A call is a byte (modulo 60, see
 * run_ops) and then what the call takes: a byte for a choice, and for a
 * number one byte below 100 for a notable value (k_notable), 100 to 139
 * for the four bytes of a float that follow, and 140 to 255 for
 * (byte - 140) * 0.75 - 10. tools/ci/fuzz_graphics.py writes these.
 *
 * It draws on 64 x 64 pixels and prints "valid" or "invalid" (the
 * context's own word) and a checksum of the pixels; a third argument is
 * a file to write the pixels to. What libgraphics
 * takes from libfoundation is here in its plainest form, and text is
 * left out, so nothing of the engine is linked. */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

#include "graphics.h"
#include "graphics-internal.h"

/* What libgraphics takes from libfoundation, in the plainest form. */
bool OXTMemoryNew(size_t size, void*& r) { r = calloc(1, size ? size : 1); return r != nullptr; }
void OXTMemoryDelete(void *p) { free(p); }
bool OXTMemoryAllocate(size_t size, void*& r) { r = malloc(size ? size : 1); return r != nullptr; }
void OXTMemoryDeallocate(void *p) { free(p); }
void OXTMemoryNoneLeft(void) { fputs("no memory left\n", stderr); abort(); }
bool OXTErrorThrowOutOfMemory(void) { return false; }
bool OXTMemoryNewArray(uindex_t count, size_t size, void*& r) { r = calloc(count ? count : 1, size ? size : 1); return r != nullptr; }
bool OXTMemoryNewArray(uindex_t count, size_t size, void*& r, uindex_t& r_count) { if (!OXTMemoryNewArray(count, size, r)) return false; r_count = count; return true; }
bool OXTMemoryResizeArray(uindex_t new_count, size_t size, void*& x, uindex_t& x_count)
{
    if (size != 0 && new_count > SIZE_MAX / size) return false;
    void *t = realloc(x, new_count * size ? new_count * size : 1);
    if (t == nullptr) return false;
    if (new_count > x_count) memset((char *)t + x_count * size, 0, (new_count - x_count) * size);
    x = t; x_count = new_count;
    return true;
}
bool OXTMemoryExtendArray(uindex_t new_count, size_t size, void*& x, uindex_t& x_count, uindex_t& x_room)
{
    if (!OXTMemoryResizeArray(new_count, size, x, x_count)) return false;
    x_room = new_count;
    return true;
}
void OXTMemoryDeleteArray(void *p) { free(p); }
/* Text is the platform's, and not what this program is for. */
OXTGFloat __OXTGContextMeasurePlatformText(OXTGContextRef, const unichar_t *, uindex_t, const OXTGFont &, const OXTGAffineTransform &) { return 0; }
void OXTGPlatformInitialize(void) {}
void OXTGPlatformFinalize(void) {}

static std::vector<unsigned char> s_data;
static size_t s_at = 0;

static unsigned next_byte(void) { return s_at < s_data.size() ? s_data[s_at++] : 0; }
static bool more(void) { return s_at < s_data.size(); }

/* A number: one byte picks a notable value, or says four bytes of float
 * follow, or a small whole number. */
static OXTGFloat next_number(void)
{
    static const OXTGFloat k_notable[] = {
        0, 1, -1, 0.5f, 2, 8, 32, 63, 64, 65, 100, 255, 256, 1000, -1000, 32767, 32768, 65536, -65536,
        1e6f, -1e6f, 1e9f, -1e9f, 2147483648.0f, -2147483648.0f, 4294967296.0f, 1e20f, -1e20f, 1e38f, -1e38f,
        1e-6f, 1e-20f, 1e-38f, 1e-45f, std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(),
        std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::quiet_NaN(), 3.14159265f, 6.2831853f, 90, 180, 360, 720, -360, 0.001f, 0.999f, 1.001f,
    };
    unsigned b = next_byte();
    if (b < 100)
        return k_notable[b % (sizeof(k_notable) / sizeof(k_notable[0]))];
    if (b < 140)
    {
        unsigned char raw[4];
        for (int i = 0; i < 4; i++) raw[i] = (unsigned char)next_byte();
        float f; memcpy(&f, raw, 4);
        return f;
    }
    return (OXTGFloat)((int)b - 140) * 0.75f - 10.0f;
}

/* A spread as the engine hands one over: between 0 and 1. */
static OXTGFloat next_spread(void) { OXTGFloat x = next_number(); return x != x ? x : x < 0 ? 0 : x > 1 ? 1 : x; }
/* An effect's size: the engine's is at most 255, and a widget's is its
 * own number; kept to what blurs in reasonable time. */
static OXTGFloat next_blur_size(void) { OXTGFloat x = next_number(); return x != x ? x : x < -600 ? -600 : x > 600 ? 600 : x; }
static OXTGPoint next_point(void) { OXTGFloat x = next_number(); return OXTGPointMake(x, next_number()); }
static OXTGSize next_size(void) { OXTGFloat w = next_number(); return OXTGSizeMake(w, next_number()); }
static OXTGRectangle next_rect(void) { OXTGFloat x = next_number(), y = next_number(), w = next_number(); return OXTGRectangleMake(x, y, w, next_number()); }
static OXTGAffineTransform next_transform(void)
{
    OXTGFloat a = next_number(), b = next_number(), c = next_number(), d = next_number(), tx = next_number();
    return OXTGAffineTransformMake(a, b, c, d, tx, next_number());
}

static void gradient(OXTGContextRef ctx, bool stroke)
{
    OXTGFloat stops[8]; OXTGColor colors[8];
    unsigned count = next_byte() % 9;
    for (unsigned i = 0; i < count && i < 8; i++)
    {
        stops[i] = next_number();
        unsigned b0 = next_byte(), b1 = next_byte(), b2 = next_byte(), b3 = next_byte();
        colors[i] = b0 | b1 << 8 | b2 << 16 | b3 << 24;
    }
    if (count > 8) count = 8;
    OXTGGradientFunction function = (OXTGGradientFunction)(next_byte() % 8);
    bool mirror = next_byte() & 1, wrap = next_byte() & 1;
    uint32_t repeats = next_byte();
    if (repeats > 250) repeats = 0xffffffffu - (255 - repeats);
    OXTGAffineTransform t = next_transform();
    OXTGImageFilter filter = (OXTGImageFilter)(next_byte() % 4);
    if (stroke) OXTGContextSetStrokeGradient(ctx, function, stops, colors, count, mirror, wrap, repeats, t, filter);
    else OXTGContextSetFillGradient(ctx, function, stops, colors, count, mirror, wrap, repeats, t, filter);
}

static OXTGImageRef small_image(void)
{
    static uint32_t s_pixels[16 * 16];
    unsigned w = next_byte() % 17, h = next_byte() % 17;
    for (unsigned i = 0; i < 256; i++) s_pixels[i] = 0x01010101u * (i ^ next_byte());
    OXTGRaster raster;
    raster.format = (OXTGRasterFormat)(next_byte() % 3);
    raster.width = w; raster.height = h; raster.stride = 16 * 4; raster.pixels = s_pixels;
    OXTGImageRef image = nullptr;
    if (!OXTGImageCreateWithRaster(raster, image)) return nullptr;
    return image;
}

/* Effects are drawn when their layer ends, under the transform of that
 * moment: one that would make a blur take minutes is put back first. */
static void end_layer(OXTGContextRef ctx)
{
    OXTGAffineTransform device = OXTGContextGetDeviceTransform(ctx);
    OXTGFloat scale = fabsf(device.a) + fabsf(device.b) + fabsf(device.c) + fabsf(device.d);
    if (!(scale * 600 <= 2400)) OXTGContextSetTransform(ctx, OXTGAffineTransformMakeIdentity());
    OXTGContextEnd(ctx);
}

static void run_ops(OXTGContextRef ctx)
{
    int depth = 0, layers = 0;
    unsigned calls = 0;
    while (more() && calls++ < 400)
    {
        switch (next_byte() % 60)
        {
        case 0: if (depth < 20) { OXTGContextSave(ctx); depth++; } break;
        case 1: if (depth > 0) { OXTGContextRestore(ctx); depth--; } break;
        case 2: OXTGContextSetFlatness(ctx, next_number()); break;
        case 3: OXTGContextSetShouldAntialias(ctx, next_byte() & 1); break;
        case 4: OXTGContextSetTransform(ctx, next_transform()); break;
        case 5: OXTGContextSetOpacity(ctx, next_number()); break;
        case 6: OXTGContextSetBlendMode(ctx, (OXTGBlendMode)(next_byte() % 40)); break;
        case 7: if (layers < 6) { OXTGContextBegin(ctx, next_byte() & 1); layers++; } break;
        case 8: if (layers > 0) { end_layer(ctx); layers--; } break;
        case 9: OXTGContextClipToRect(ctx, next_rect()); break;
        case 10: OXTGContextSetClipToRect(ctx, next_rect()); break;
        case 11: OXTGContextSetFillRule(ctx, (OXTGFillRule)(next_byte() % 2)); break;
        case 12: OXTGContextSetFillOpacity(ctx, next_number()); break;
        case 13: OXTGContextSetFillNone(ctx); break;
        case 14: { OXTGFloat r = next_number(), g = next_number(), b = next_number(); OXTGContextSetFillRGBAColor(ctx, r, g, b, next_number()); } break;
        case 15: gradient(ctx, false); break;
        case 16: gradient(ctx, true); break;
        case 17: OXTGContextSetStrokeOpacity(ctx, next_number()); break;
        case 18: OXTGContextSetStrokeNone(ctx); break;
        case 19: { OXTGFloat r = next_number(), g = next_number(), b = next_number(); OXTGContextSetStrokeRGBAColor(ctx, r, g, b, next_number()); } break;
        case 20: OXTGContextSetStrokeWidth(ctx, next_number()); break;
        case 21: OXTGContextSetStrokeMiterLimit(ctx, next_number()); break;
        case 22: OXTGContextSetStrokeJoinStyle(ctx, (OXTGJoinStyle)(next_byte() % 3)); break;
        case 23: OXTGContextSetStrokeCapStyle(ctx, (OXTGCapStyle)(next_byte() % 3)); break;
        case 24: OXTGContextSetStrokeDashOffset(ctx, next_number()); break;
        case 25:
        {
            OXTGFloat lengths[9]; unsigned count = next_byte() % 10;
            for (unsigned i = 0; i < count; i++) lengths[i] = next_number();
            if (next_byte() & 1) OXTGContextSetStrokeDashArray(ctx, lengths, count);
            else OXTGContextSetStrokeDashes(ctx, next_number(), lengths, count);
        }
        break;
        case 26: OXTGContextConcatCTM(ctx, next_transform()); break;
        case 27: OXTGContextRotateCTM(ctx, next_number()); break;
        case 28: { OXTGFloat x = next_number(); OXTGContextTranslateCTM(ctx, x, next_number()); } break;
        case 29: { OXTGFloat x = next_number(); OXTGContextScaleCTM(ctx, x, next_number()); } break;
        case 30: OXTGContextResetCTM(ctx); break;
        case 31: OXTGContextAddRectangle(ctx, next_rect()); break;
        case 32: { OXTGRectangle r = next_rect(); OXTGContextAddRoundedRectangle(ctx, r, next_size()); } break;
        case 33: { OXTGPoint c = next_point(); OXTGSize r = next_size(); OXTGContextAddEllipse(ctx, c, r, next_number()); } break;
        case 34: case 35: case 36:
        {
            unsigned which = (s_data[s_at - 1] % 60) - 34;
            OXTGPoint c = next_point(); OXTGSize r = next_size(); OXTGFloat rot = next_number(), from = next_number(), to = next_number();
            /* A turned arc is made a quarter turn at a time: millions of
             * degrees are millions of curves, which are drawn as they
             * always were, in minutes. From 2e9 degrees on libgraphics
             * shortens the arc, and that is looked at. */
            OXTGFloat sweep = fabsf(to - from);
            if (rot != 0 && sweep > 1e6f && sweep < 2e9f) break;
            if (which == 0) OXTGContextAddArc(ctx, c, r, rot, from, to);
            else if (which == 1) OXTGContextAddSector(ctx, c, r, rot, from, to);
            else OXTGContextAddSegment(ctx, c, r, rot, from, to);
        }
        break;
        case 37: { OXTGPoint a = next_point(); OXTGContextAddLine(ctx, a, next_point()); } break;
        case 38: case 39: case 40: case 41:
        {
            unsigned which = (s_data[s_at - 1] % 60) - 38;
            OXTGPoint points[12]; unsigned count = next_byte() % 13;
            for (unsigned i = 0; i < count; i++) points[i] = next_point();
            if (which == 0) OXTGContextAddPolygon(ctx, points, count);
            else if (which == 1) OXTGContextAddPolyline(ctx, points, count);
            else if (which == 2) OXTGContextAddPolygon(ctx, points, count / 2);
            else OXTGContextAddPolyline(ctx, points, count / 2);
        }
        break;
        case 42: OXTGContextAddDot(ctx, next_point()); break;
        case 43: OXTGContextBeginPath(ctx); break;
        case 44: OXTGContextMoveTo(ctx, next_point()); break;
        case 45: OXTGContextLineTo(ctx, next_point()); break;
        case 46: { OXTGPoint a = next_point(); OXTGContextQuadraticTo(ctx, a, next_point()); } break;
        case 47: { OXTGPoint a = next_point(), b = next_point(); OXTGContextCubicTo(ctx, a, b, next_point()); } break;
        case 48: { OXTGSize r = next_size(); OXTGFloat rot = next_number(); unsigned f = next_byte(); OXTGContextArcTo(ctx, r, rot, f & 1, f & 2, next_point()); } break;
        case 49: OXTGContextCloseSubpath(ctx); break;
        case 50: OXTGContextFill(ctx); break;
        case 51: OXTGContextStroke(ctx); break;
        case 52: OXTGContextFillAndStroke(ctx); break;
        case 54:
        {
            OXTGPathRef path = nullptr;
            OXTGContextCopyPath(ctx, path);
            if (path != nullptr)
            {
                OXTGRectangle bounds;
                OXTGPathGetBoundingBox(path, bounds);
                unsigned how = next_byte() % 3;
                if (how == 0) OXTGContextClipToPath(ctx, path);
                else if (how == 1) OXTGContextAddPath(ctx, path);
                else { OXTGContextAddPath(ctx, path); OXTGContextClip(ctx); }
                OXTGPathRelease(path);
            }
        }
        break;
        case 55: case 56: case 57:
        {
            unsigned which = (s_data[s_at - 1] % 60) - 55;
            OXTGImageRef image = small_image();
            if (image == nullptr) break;
            OXTGImageFilter filter = (OXTGImageFilter)(next_byte() % 4);
            if (which == 0) OXTGContextDrawImage(ctx, image, next_rect(), filter);
            else if (which == 1) { OXTGRectangle c = next_rect(); OXTGContextDrawImageWithCenter(ctx, image, c, next_rect(), filter); }
            else { OXTGRectangle s = next_rect(); OXTGContextDrawRectOfImage(ctx, image, s, next_rect(), filter); }
            OXTGImageRelease(image);
        }
        break;
        case 58:
        {
            OXTGImageRef image = small_image();
            if (image == nullptr) break;
            OXTGAffineTransform t = next_transform();
            OXTGImageFilter filter = (OXTGImageFilter)(next_byte() % 4);
            if (next_byte() & 1) OXTGContextSetFillPattern(ctx, image, t, filter);
            else OXTGContextSetStrokePattern(ctx, image, t, filter);
            OXTGImageRelease(image);
        }
        break;
        case 59:
        {
            OXTGBitmapEffects effects;
            memset(&effects, 0, sizeof(effects));
            unsigned which = next_byte();
            effects.has_color_overlay = which & 1; effects.has_inner_glow = which & 2; effects.has_inner_shadow = which & 4;
            effects.has_outer_glow = which & 8; effects.has_drop_shadow = which & 16;
            effects.color_overlay.color = 0x80ff0000; effects.color_overlay.blend_mode = (OXTGBlendMode)(next_byte() % 30);
            effects.inner_glow.color = 0xff00ff00; effects.inner_glow.size = next_blur_size(); effects.inner_glow.spread = next_spread();
            effects.inner_glow.blend_mode = (OXTGBlendMode)(next_byte() % 30); effects.inner_glow.inverted = next_byte() & 1;
            effects.inner_shadow.color = 0xff0000ff; effects.inner_shadow.size = next_blur_size(); effects.inner_shadow.spread = next_spread();
            effects.inner_shadow.x_offset = next_number(); effects.inner_shadow.y_offset = next_number();
            effects.inner_shadow.blend_mode = (OXTGBlendMode)(next_byte() % 30); effects.inner_shadow.knockout = next_byte() & 1;
            effects.outer_glow.color = 0xffffff00; effects.outer_glow.size = next_blur_size(); effects.outer_glow.spread = next_spread();
            effects.outer_glow.blend_mode = (OXTGBlendMode)(next_byte() % 30);
            effects.drop_shadow.color = 0xff808080; effects.drop_shadow.size = next_blur_size(); effects.drop_shadow.spread = next_spread();
            effects.drop_shadow.x_offset = next_number(); effects.drop_shadow.y_offset = next_number();
            effects.drop_shadow.blend_mode = (OXTGBlendMode)(next_byte() % 30); effects.drop_shadow.knockout = next_byte() & 1;
            /* A blur's cost grows with the square of its size on the
             * device; one that would take minutes is not what this looks
             * for. */
            OXTGAffineTransform device = OXTGContextGetDeviceTransform(ctx);
            OXTGFloat scale = fabsf(device.a) + fabsf(device.b) + fabsf(device.c) + fabsf(device.d);
            if (!(scale * 600 <= 2400)) break;
            /* and so does it with the shape's size: an object is at most
             * some thousands of pixels across. */
            OXTGRectangle shape = next_rect();
            if (!(fabsf(shape.origin.x) <= 4096 && fabsf(shape.origin.y) <= 4096 && fabsf(shape.size.width) <= 4096 && fabsf(shape.size.height) <= 4096)) break;
            if (layers < 6) { OXTGContextBeginWithEffects(ctx, shape, effects); layers++; }
        }
        break;
        }
    }
    while (layers-- > 0) end_layer(ctx);
    while (depth-- > 0) OXTGContextRestore(ctx);
}

int main(int argc, char **argv)
{
    if ((argc != 3 && argc != 4) || (strcmp(argv[1], "drawing") != 0 && strcmp(argv[1], "ops") != 0))
    {
        fprintf(stderr, "usage: graphics_ops drawing|ops <file> [<file for the pixels>]\n");
        return 2;
    }
    FILE *f = fopen(argv[2], "rb");
    if (f == nullptr) { fprintf(stderr, "cannot read %s\n", argv[2]); return 2; }
    unsigned char buffer[65536]; size_t got;
    while ((got = fread(buffer, 1, sizeof(buffer), f)) > 0) s_data.insert(s_data.end(), buffer, buffer + got);
    fclose(f);

    OXTGraphicsInitialize();
    OXTGContextRef ctx = nullptr;
    if (!OXTGContextCreate(64, 64, true, ctx)) { fprintf(stderr, "no context\n"); return 2; }
    if (strcmp(argv[1], "drawing") == 0)
    {
        OXTGPaintRef color = nullptr;
        OXTGPaintCreateWithSolidColor(0.25f, 0.5f, 0.75f, 1.0f, color);
        /* Exact copy, so that a read past the end is seen. */
        unsigned char *copy = (unsigned char *)malloc(s_data.size() ? s_data.size() : 1);
        if (!s_data.empty()) memcpy(copy, s_data.data(), s_data.size());
        OXTGContextPlaybackRectOfDrawing(ctx, OXTMakeSpan((const byte_t *)copy, s_data.size()), OXTGRectangleMake(0, 0, 64, 64), OXTGRectangleMake(0, 0, 64, 64), color);
        OXTGContextPlaybackRectOfDrawing(ctx, OXTMakeSpan((const byte_t *)copy, s_data.size()), OXTGRectangleMake(3, 5, 20, 30), OXTGRectangleMake(-10, 7, 200, 9), color);
        free(copy);
        OXTGPaintRelease(color);
    }
    else
        run_ops(ctx);

    const uint32_t *pixels = (const uint32_t *)OXTGContextGetPixelPtr(ctx);
    uint32_t sum = 2166136261u;
    for (int i = 0; i < 64 * 64; i++) sum = (sum ^ pixels[i]) * 16777619u;
    printf("%s %08x\n", OXTGContextIsValid(ctx) ? "valid" : "invalid", sum);
    if (argc == 4)
    {
        /* The pixels, to look at: 64 rows of 64, four bytes each. */
        FILE *out = fopen(argv[3], "wb");
        if (out != nullptr) { fwrite(pixels, 4, 64 * 64, out); fclose(out); }
    }
    OXTGContextRelease(ctx);
    OXTGraphicsFinalize();
    return 0;
}
