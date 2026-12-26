// What is on the pages of PDF files, and pictures of them (temporary)
//
//   pages words FILE...                            each page: its size, and each word with its place
//   pages brief FILE...                            each page: its size, and the start of its text
//   pages sheet OUT.jpg COLUMNS WIDTH SHARE FIRST COUNT FILE   pictures of pages, side by side
//                                                  (SHARE: how much of a page from its top)
#import <Cocoa/Cocoa.h>
#import <Quartz/Quartz.h>

static PDFDocument *open_file(const char *path)
{
    NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];
    PDFDocument *doc = [[PDFDocument alloc] initWithURL:url];
    if (doc == nil)
        printf("FILE %s cannot be read\n", path);
    return doc;
}

static void about(const char *path, bool words)
{
    PDFDocument *doc = open_file(path);
    if (doc == nil)
        return;
    NSDictionary *says = [doc documentAttributes];
    printf("FILE %s: %lu pages, %s\n", path, (unsigned long)[doc pageCount], [[[says description] stringByReplacingOccurrencesOfString:@"\n" withString:@" "] UTF8String]);
    NSCharacterSet *space = [NSCharacterSet whitespaceAndNewlineCharacterSet];
    for (NSUInteger i = 0; i < [doc pageCount]; i++)
    {
        PDFPage *page = [doc pageAtIndex:i];
        NSRect box = [page boundsForBox:kPDFDisplayBoxMediaBox];
        NSString *text = [page string];
        if (text == nil)
            text = @"";
        NSString *start = [text length] > 60 ? [text substringToIndex:60] : text;
        printf("PAGE %lu %gx%g turned %ld \"%s\"\n", (unsigned long)i + 1, box.size.width, box.size.height, (long)[page rotation],
               [[start stringByReplacingOccurrencesOfString:@"\n" withString:@" / "] UTF8String]);
        if (!words)
            continue;
        NSUInteger at = 0, length = [text length];
        while (at < length)
        {
            while (at < length && [space characterIsMember:[text characterAtIndex:at]])
                at++;
            NSUInteger start_at = at;
            NSRect place = NSZeroRect;
            while (at < length && ![space characterIsMember:[text characterAtIndex:at]])
            {
                NSRect letter = [page characterBoundsAtIndex:at];
                place = at == start_at ? letter : NSUnionRect(place, letter);
                at++;
            }
            if (at > start_at)
                printf("WORD %.2f,%.2f,%.2f,%.2f|%s\n", NSMinX(place), box.size.height - NSMaxY(place), NSMaxX(place),
                       box.size.height - NSMinY(place), [[text substringWithRange:NSMakeRange(start_at, at - start_at)] UTF8String]);
        }
    }
}

static void sheet(char **args)
{
    int columns = atoi(args[1]), width = atoi(args[2]);
    double share = atof(args[3]);
    NSUInteger first = (NSUInteger)atoi(args[4]), count = (NSUInteger)atoi(args[5]);
    PDFDocument *doc = open_file(args[6]);
    if (doc == nil || first >= [doc pageCount])
        return;
    if (count > [doc pageCount] - first)
        count = [doc pageCount] - first;
    NSRect box = [[doc pageAtIndex:first] boundsForBox:kPDFDisplayBoxMediaBox];
    double scale = width / box.size.width;
    int height = (int)ceil(box.size.height * share * scale);
    int rows = (int)((count + columns - 1) / columns);
    int all_width = columns * (width + 6), all_height = rows * (height + 6);
    NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:all_width pixelsHigh:all_height
                             bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
                             colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
    [NSGraphicsContext setCurrentContext:context];
    CGContextRef cg = [context CGContext];
    CGContextSetRGBFillColor(cg, 0.5, 0.5, 0.6, 1);
    CGContextFillRect(cg, CGRectMake(0, 0, all_width, all_height));
    for (NSUInteger i = 0; i < count; i++)
    {
        PDFPage *page = [doc pageAtIndex:first + i];
        double x = (i % columns) * (width + 6) + 3, y = all_height - (double)((i / columns) + 1) * (height + 6) + 3;
        CGContextSaveGState(cg);
        CGContextClipToRect(cg, CGRectMake(x, y, width, height));
        CGContextSetRGBFillColor(cg, 1, 1, 1, 1);
        CGContextFillRect(cg, CGRectMake(x, y, width, height));
        CGContextTranslateCTM(cg, x, y + height - box.size.height * scale);
        CGContextScaleCTM(cg, scale, scale);
        [page drawWithBox:kPDFDisplayBoxMediaBox toContext:cg];
        CGContextRestoreGState(cg);
        NSString *number = [NSString stringWithFormat:@"%lu", (unsigned long)(first + i + 1)];
        [number drawAtPoint:NSMakePoint(x + width - 30, y + 2)
             withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:12], NSForegroundColorAttributeName: [NSColor redColor]}];
    }
    [context flushGraphics];
    NSData *data = [rep representationUsingType:NSBitmapImageFileTypeJPEG properties:@{NSImageCompressionFactor: @0.75}];
    [data writeToFile:[NSString stringWithUTF8String:args[0]] atomically:YES];
    printf("SHEET %s: pages %lu to %lu, %dx%d\n", args[0], (unsigned long)first + 1, (unsigned long)(first + count), all_width, all_height);
}

int main(int argc, char **argv)
{
    @autoreleasepool
    {
        if (argc > 8 && strcmp(argv[1], "sheet") == 0)
            sheet(argv + 2);
        else if (argc > 2)
            for (int i = 2; i < argc; i++)
                about(argv[i], strcmp(argv[1], "words") == 0);
    }
    return 0;
}
