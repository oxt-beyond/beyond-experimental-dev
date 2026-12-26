// What PrintCore does with the calls of engine/src/osxprinter.cpp (temporary).
//
//   pm_probe jobs PRINTER FOLDER     jobs into files and to the printer, ended and cancelled in every way
//   pm_probe panel PRINTER FROM TO   the print dialog, started as the engine starts it, with a page range set before
#import <Cocoa/Cocoa.h>
#include <string>

static std::string s_folder;
static bool s_keep = false;
static bool s_options = false;

static PMPrinter printer_named(NSString *name)
{
    CFArrayRef printers = NULL;
    if (PMServerCreatePrinterList(kPMServerLocal, &printers) != noErr)
        return NULL;
    PMPrinter found = NULL;
    for (CFIndex i = 0; i < CFArrayGetCount(printers); i++)
    {
        PMPrinter printer = (PMPrinter)CFArrayGetValueAtIndex(printers, i);
        if ([(__bridge NSString *)PMPrinterGetName(printer) isEqualToString:name])
        {
            PMRetain(printer);
            found = printer;
        }
    }
    CFRelease(printers);
    return found;
}

struct Job
{
    PMPrintSession session;
    PMPrintSettings settings;
    PMPageFormat format;
};

static Job start(PMPrinter printer)
{
    Job job = {NULL, NULL, NULL};
    PMCreateSession(&job.session);
    if (printer != NULL)
        printf("  current printer: %d\n", (int)PMSessionSetCurrentPMPrinter(job.session, printer));
    PMCreatePrintSettings(&job.settings);
    PMSessionDefaultPrintSettings(job.session, job.settings);
    PMCreatePageFormat(&job.format);
    PMSessionDefaultPageFormat(job.session, job.format);
    PMSetPageRange(job.settings, 1, 0xFFFFFFFF);
    return job;
}

static void destination(Job &job, PMDestinationType type, const char *path)
{
    CFURLRef url = NULL;
    if (path != NULL)
        url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), false);
    OSStatus set = PMSessionSetDestination(job.session, job.settings, type, kPMDocumentFormatPDF, url);
    PMDestinationType got = 99;
    CFURLRef where = NULL;
    OSStatus get = PMSessionGetDestinationType(job.session, job.settings, &got);
    OSStatus copy = PMSessionCopyDestinationLocation(job.session, job.settings, &where);
    printf("  destination %d %s: set %d; get %d gives %d; location %d gives %s\n", type, path ? path : "-", (int)set, (int)get,
           (int)got, (int)copy, where ? [[(__bridge NSURL *)where path] UTF8String] : "nothing");
    printf("  valid settings %d, valid page format %d\n", (int)PMSessionValidatePrintSettings(job.session, job.settings, kPMDontWantBoolean),
           (int)PMSessionValidatePageFormat(job.session, job.format, kPMDontWantBoolean));
    got = 99;
    PMSessionGetDestinationType(job.session, job.settings, &got);
    printf("  and then the destination is %d\n", (int)got);
}

static void begin_page(Job &job, int number)
{
    OSStatus begun = PMSessionBeginPageNoDialog(job.session, job.format, NULL);
    CGContextRef context = NULL;
    OSStatus got = PMSessionGetCGGraphicsContext(job.session, &context);
    printf("  page %d: begin %d, context %d %s\n", number, (int)begun, (int)got, context ? "yes" : "no");
    if (context == NULL)
        return;
    CGContextSetRGBFillColor(context, 1, 0, 0, 1);
    CGContextFillRect(context, CGRectMake(100, 100, 50 * number, 50));
}

static void end_page(Job &job)
{
    printf("  end page %d\n", (int)PMSessionEndPageNoDialog(job.session));
}

static void the_queue(const char *file)
{
    fflush(stdout);
    if (s_keep)
        return;
    [NSThread sleepForTimeInterval:0.7];
    system("lpstat -o | sed 's/^/  QUEUE /'; cancel -a -x 2>&1 | sed 's/^/  cancel: /'");
    if (file == NULL)
        return;
    NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:file]];
    NSData *data = [NSData dataWithContentsOfURL:url];
    CGPDFDocumentRef pdf = CGPDFDocumentCreateWithURL((__bridge CFURLRef)url);
    if (data == nil)
        printf("  FILE none\n");
    else
        printf("  FILE %lu bytes, %zu pages\n", (unsigned long)[data length], pdf ? CGPDFDocumentGetNumberOfPages(pdf) : 0);
    if (pdf != NULL)
        CGPDFDocumentRelease(pdf);
}

// how: letters, one after the other: B begin the document, 1 to 9 begin that page, e end the page, x say that it is
// cancelled, E end the document
static void run(const char *name, PMPrinter printer, const char *file, const char *how, int first = 0, int last = 0)
{
    printf("CASE %s: %s\n", name, how);
    Job job = start(printer);
    if (last != 0)
        printf("  first page %d, last page %d\n", (int)PMSetFirstPage(job.settings, first, false),
               (int)PMSetLastPage(job.settings, last, false));
    std::string path = file ? (file[0] == '/' ? std::string(file) : s_folder + "/" + file) : "";
    destination(job, file ? kPMDestinationFile : kPMDestinationPrinter, file ? path.c_str() : NULL);
    PMPrintSettingsSetJobName(job.settings, (__bridge CFStringRef)[NSString stringWithUTF8String:name]);
    for (const char *c = how; *c; c++)
        switch (*c)
        {
            case 'B':
                printf("  begin document %d\n", (int)PMSessionBeginCGDocumentNoDialog(job.session, job.settings, job.format));
                break;
            case 'e':
                end_page(job);
                break;
            case 'x':
                printf("  set error %d\n", (int)PMSessionSetError(job.session, kPMCancel));
                break;
            case 'E':
                printf("  end document %d, error %d\n", (int)PMSessionEndDocumentNoDialog(job.session), (int)PMSessionError(job.session));
                break;
            default:
                begin_page(job, *c - '0');
        }
    printf("  release %d\n", (int)PMRelease(job.session));
    the_queue(file ? path.c_str() : NULL);
}

static void say_settings(const char *when, PMPrintSettings settings)
{
    UInt32 first = 0, last = 0, from = 0, to = 0, copies = 0;
    OSStatus a = PMGetFirstPage(settings, &first), b = PMGetLastPage(settings, &last), c = PMGetPageRange(settings, &from, &to);
    PMGetCopies(settings, &copies);
    CFTypeRef mine = NULL;
    OSStatus d = PMPrintSettingsGetValue(settings, CFSTR("org.openxtalk.printColors"), &mine);
    printf("%s: first %d %u, last %d %u, range %d %u to %u, copies %u, a key of our own %d %s\n", when, (int)a, (unsigned)first, (int)b,
           (unsigned)last, (int)c, (unsigned)from, (unsigned)to, (unsigned)copies, (int)d,
           mine ? [[(__bridge id)mine description] UTF8String] : "nothing");
}

// The print dialog, with what is said in the arguments set before it: range=2-3 in the dictionary of the NSPrintInfo,
// first=2-3 in the settings, gray and color in the settings' colour space, "key=NAME:VALUE" a value of the settings,
// duplex by PMSetDuplex. It says where its window is, and writes the settings after it to the file of out=.
static void panel(PMPrinter printer, int argc, char **argv)
{
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
    Job job = start(printer);
    int from = 0, to = 0;
    const char *out = NULL;
    for (int i = 0; i < argc; i++)
    {
        int a = 0, b = 0;
        NSString *said = [NSString stringWithUTF8String:argv[i]];
        if (sscanf(argv[i], "range=%d-%d", &from, &to) == 2)
            continue;
        if (sscanf(argv[i], "first=%d-%d", &a, &b) == 2)
        {
            PMSetFirstPage(job.settings, a, false);
            PMSetLastPage(job.settings, b, false);
        }
        else if ([said hasPrefix:@"space="])
            printf("  space: %d\n", (int)PMPrintSettingsSetValue(job.settings, CFSTR("com.apple.print.PrintSettings.PMColorSpaceModel"),
                   (__bridge CFTypeRef)[NSNumber numberWithInt:atoi(argv[i] + 6)], false));
        else if ([said hasPrefix:@"key="])
        {
            NSArray *parts = [[said substringFromIndex:4] componentsSeparatedByString:@":"];
            printf("  key: %d\n", (int)PMPrintSettingsSetValue(job.settings, (__bridge CFStringRef)parts[0], (__bridge CFTypeRef)parts[1], false));
        }
        else if ([said isEqualToString:@"options"])
            s_options = true;
        else if ([said isEqualToString:@"duplex"])
            printf("  duplex: %d\n", (int)PMSetDuplex(job.settings, kPMDuplexNoTumble));
        else if ([said hasPrefix:@"out="])
            out = argv[i] + 4;
    }
    say_settings("BEFORE", job.settings);
    NSPrintInfo *info = [[NSPrintInfo alloc] initWithDictionary:[NSDictionary dictionary]];
    [info setPrinter:[NSPrinter printerWithName:(__bridge NSString *)PMPrinterGetName(printer)]];
    PMCopyPrintSettings(job.settings, (PMPrintSettings)[info PMPrintSettings]);
    PMCopyPageFormat(job.format, (PMPageFormat)[info PMPageFormat]);
    [info updateFromPMPrintSettings];
    [info updateFromPMPageFormat];
    printf("DICTIONARY all %s, first %s, last %s\n", [[[[info dictionary] objectForKey:NSPrintAllPages] description] UTF8String] ?: "none",
           [[[[info dictionary] objectForKey:NSPrintFirstPage] description] UTF8String] ?: "none",
           [[[[info dictionary] objectForKey:NSPrintLastPage] description] UTF8String] ?: "none");
    if (to != 0)
    {
        [[info dictionary] setObject:@NO forKey:NSPrintAllPages];
        [[info dictionary] setObject:@(from) forKey:NSPrintFirstPage];
        [[info dictionary] setObject:@(to) forKey:NSPrintLastPage];
    }
    [NSTimer scheduledTimerWithTimeInterval:2 repeats:NO block:^(NSTimer *t) {}];
    NSTimer *timer = [NSTimer timerWithTimeInterval:2.5 repeats:NO block:^(NSTimer *t) {
        NSWindow *window = [NSApp modalWindow];
        NSRect frame = [window frame];
        CGFloat height = [[[NSScreen screens] objectAtIndex:0] frame].size.height;
        printf("WINDOW %d %d %d %d\n", (int)frame.origin.x, (int)(height - NSMaxY(frame)), (int)frame.size.width, (int)frame.size.height);
        fflush(stdout);
    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    fflush(stdout);
    NSPrintPanel *panel = [NSPrintPanel printPanel];
    printf("OPTIONS %lu\n", (unsigned long)[panel options]);
    if (s_options)
        [panel setOptions:[panel options] | NSPrintPanelShowsCopies | NSPrintPanelShowsPageRange];
    fflush(stdout);
    NSInteger said = [panel runModalWithPrintInfo:info];
    PMCopyPrintSettings((PMPrintSettings)[info PMPrintSettings], job.settings);
    printf("ANSWER %ld\n", (long)said);
    say_settings("AFTER", job.settings);
    CFDataRef data = NULL;
    if (out != NULL && PMPrintSettingsCreateDataRepresentation(job.settings, &data, kPMDataFormatXMLDefault) == noErr)
        [(__bridge NSData *)data writeToFile:[NSString stringWithUTF8String:out] atomically:YES];
}

int main(int argc, char **argv)
{
    @autoreleasepool
    {
        setvbuf(stdout, NULL, _IOLBF, 0);
        PMPrinter printer = argc > 2 ? printer_named([NSString stringWithUTF8String:argv[2]]) : NULL;
        printf("printer: %s\n", printer ? "found" : "none");
        if (argc > 2 && strcmp(argv[1], "panel") == 0)
        {
            panel(printer, argc - 3, argv + 3);
            return 0;
        }
        if (argc > 2 && strcmp(argv[1], "destinations") == 0)
        {
            Job job = start(printer);
            PMPrinter current = NULL;
            PMSessionGetCurrentPrinter(job.session, &current);
            printf("current printer: \"%s\", id \"%s\"\n", [(__bridge NSString *)PMPrinterGetName(current) UTF8String],
                   [(__bridge NSString *)PMPrinterGetID(current) UTF8String]);
            destination(job, kPMDestinationFile, "/tmp/one.pdf");
            destination(job, kPMDestinationPrinter, NULL);
            PMDestinationType got = 99;
            OSStatus set = PMSessionSetDestination(job.session, job.settings, kPMDestinationPrinter, NULL, NULL);
            PMSessionGetDestinationType(job.session, job.settings, &got);
            printf("  without a format: set %d, and then the destination is %d\n", (int)set, (int)got);
            return 0;
        }
        if (argc > 2 && strcmp(argv[1], "ranges") == 0)
        {
            // (the jobs stay in the queue, where their control files are read)
            s_keep = true;
            run("four pages, printer", printer, NULL, "B1e2e3e4eE");
            run("pages 2 to 3 of four, printer", printer, NULL, "B1e2e3e4eE", 2, 3);
            return 0;
        }
        s_folder = argv[3];
        run("a file", printer, "a.pdf", "B1e2eE");
        run("no folder", printer, "none/b.pdf", "B1eE");
        run("a folder", printer, "/tmp", "B1eE");
        run("not allowed", printer, "/usr/lib/c.pdf", "B1eE");
        run("no pages", printer, "d.pdf", "BE");
        run("no pages, printer", printer, NULL, "BE");
        run("cancelled as now", printer, "e.pdf", "B1xE");
        run("cancelled, end page after", printer, "f.pdf", "B1xeE");
        run("cancelled, end page before", printer, "g.pdf", "B1exE");
        run("cancelled, no page", printer, "h.pdf", "BxE");
        run("cancelled, no end", printer, "i.pdf", "B1x");
        run("cancelled as now, printer", printer, NULL, "B1xE");
        run("cancelled, end page after, printer", printer, NULL, "B1xeE");
        run("cancelled, end page before, printer", printer, NULL, "B1exE");
        run("cancelled, no page, printer", printer, NULL, "BxE");
        run("cancelled, no end, printer", printer, NULL, "B1x");
        run("cancelled at the second page, printer", printer, NULL, "B1e2xeE");
        run("pages 2 to 3", printer, "k.pdf", "B1e2e3e4eE", 2, 3);
        run("pages 2 to 3, printer", printer, NULL, "B1e2e3e4eE", 2, 3);
        run("the file is there already", printer, "a.pdf", "B1eE");
        Job job = start(NULL);
        PMPrinter current = NULL;
        printf("a session of its own: %d, printer %s, its name \"%s\"\n", (int)PMSessionGetCurrentPrinter(job.session, &current),
               current ? "yes" : "no", current ? [(__bridge NSString *)PMPrinterGetName(current) UTF8String] : "");
    }
    return 0;
}
