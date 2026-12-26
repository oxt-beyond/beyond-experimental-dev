// What PrintCore does with the calls of engine/src/osxprinter.cpp (temporary).
//
//   pm_probe jobs PRINTER FOLDER     jobs into files and to the printer, ended and cancelled in every way
//   pm_probe panel PRINTER FROM TO   the print dialog, started as the engine starts it, with a page range set before
#import <Cocoa/Cocoa.h>
#include <string>

static std::string s_folder;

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

static void panel(PMPrinter printer, int first, int last)
{
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
    Job job = start(printer);
    if (last != 0)
    {
        PMSetFirstPage(job.settings, first, false);
        PMSetLastPage(job.settings, last, false);
    }
    PMPrintSettingsSetValue(job.settings, CFSTR("org.openxtalk.printColors"), kCFBooleanFalse, false);
    say_settings("BEFORE", job.settings);
    NSPrintInfo *info = [[NSPrintInfo alloc] initWithDictionary:[NSDictionary dictionary]];
    [info setPrinter:[NSPrinter printerWithName:(__bridge NSString *)PMPrinterGetName(printer)]];
    PMCopyPrintSettings(job.settings, (PMPrintSettings)[info PMPrintSettings]);
    PMCopyPageFormat(job.format, (PMPageFormat)[info PMPageFormat]);
    [info updateFromPMPrintSettings];
    [info updateFromPMPageFormat];
    say_settings("COPIED", (PMPrintSettings)[info PMPrintSettings]);
    fflush(stdout);
    NSInteger said = [[NSPrintPanel printPanel] runModalWithPrintInfo:info];
    PMCopyPrintSettings((PMPrintSettings)[info PMPrintSettings], job.settings);
    printf("ANSWER %ld\n", (long)said);
    say_settings("AFTER", job.settings);
    CFDataRef data = NULL;
    if (PMPrintSettingsCreateDataRepresentation(job.settings, &data, kPMDataFormatXMLDefault) == noErr)
    {
        PMPrintSettings again = NULL;
        printf("SAVED %ld bytes, read again %d\n", (long)CFDataGetLength(data), (int)PMPrintSettingsCreateWithDataRepresentation(data, &again));
        say_settings("AGAIN", again);
    }
}

int main(int argc, char **argv)
{
    @autoreleasepool
    {
        setvbuf(stdout, NULL, _IOLBF, 0);
        PMPrinter printer = argc > 2 ? printer_named([NSString stringWithUTF8String:argv[2]]) : NULL;
        printf("printer: %s\n", printer ? "found" : "none");
        if (argc > 4 && strcmp(argv[1], "panel") == 0)
        {
            panel(printer, atoi(argv[3]), atoi(argv[4]));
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
