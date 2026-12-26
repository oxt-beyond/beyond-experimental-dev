// refused OSXS OSXP: which of the system's calls refuses these saved settings (temporary)
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static CFDataRef Read(const char *path)
{
	FILE *file = fopen(path, "rb");
	if (file == NULL)
		return NULL;
	static UInt8 bytes[1 << 20];
	size_t size = fread(bytes, 1, sizeof(bytes), file);
	fclose(file);
	return CFDataCreate(NULL, bytes, (CFIndex)size);
}

static void Try(CFDataRef settings_data, CFDataRef format_data, PMPrinter printer)
{
	char name[256] = "(none)";
	if (printer != NULL)
		CFStringGetCString(PMPrinterGetName(printer), name, sizeof(name), kCFStringEncodingUTF8);
	printf("printer [%s]\n", name);

	PMPrintSettings settings = NULL;
	PMPageFormat format = NULL;
	PMPrintSession session = NULL;
	printf("  settings from data %d\n", (int)PMPrintSettingsCreateWithDataRepresentation(settings_data, &settings));
	printf("  format from data %d\n", (int)PMPageFormatCreateWithDataRepresentation(format_data, &format));
	printf("  session %d\n", (int)PMCreateSession(&session));
	if (printer != NULL)
		printf("  the session's printer %d\n", (int)PMSessionSetCurrentPMPrinter(session, printer));
	if (settings != NULL)
		printf("  settings valid %d\n", (int)PMSessionValidatePrintSettings(session, settings, NULL));
	if (format != NULL)
		printf("  format valid %d\n", (int)PMSessionValidatePageFormat(session, format, NULL));
	PMPaper paper = NULL;
	if (format != NULL)
	{
		printf("  paper %d\n", (int)PMGetPageFormatPaper(format, &paper));
		double width = 0, height = 0;
		if (paper != NULL && PMPaperGetWidth(paper, &width) == noErr && PMPaperGetHeight(paper, &height) == noErr)
			printf("  %.2f x %.2f\n", width, height);
	}
	if (paper == NULL && format != NULL)
	{
		printf("  format by default %d\n", (int)PMSessionDefaultPageFormat(session, format));
		printf("  paper then %d\n", (int)PMGetPageFormatPaper(format, &paper));
	}
}

int main(int argc, char **argv)
{
	if (argc < 3)
		return 1;
	CFDataRef settings = Read(argv[1]), format = Read(argv[2]);
	if (settings == NULL || format == NULL)
		return 1;
	Try(settings, format, NULL);
	CFArrayRef printers = NULL;
	PMServerCreatePrinterList(kPMServerLocal, &printers);
	for (CFIndex i = 0; printers != NULL && i < CFArrayGetCount(printers); i++)
		Try(settings, format, (PMPrinter)CFArrayGetValueAtIndex(printers, i));
	return 0;
}
