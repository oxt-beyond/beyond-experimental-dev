/* The settings of PCRE2 as OXT-Beyond builds it (../libpcre2.gyp). This file is
written by hand, and PCRE2's configure is not run. The values are the ones of
PCRE2's config.h.generic but for LINK_SIZE, and those that PCRE 1 had in the
engine before. */

/* Text is in 16-bit units, as the engine's strings are, and \p, \P, \X, (*UTF)
and (*UCP) are there. A build with JIT is not made. */

#define SUPPORT_PCRE2_16 1
#define SUPPORT_UNICODE 1

/* The library is linked into the engine and exports nothing. */

#define PCRE2_STATIC 1
#define PCRE2_EXPORT

/* The size of the links in a compiled pattern. PCRE 1 was built with 2, which
limits a compiled pattern to 65535 units. Compiled by PCRE2, a pattern can be a
little longer than it was, and one that was just short enough must not become
an error. */

#define LINK_SIZE 4

/* Without an option in the pattern, a line ends with a linefeed. */

#define NEWLINE_DEFAULT 2

/* How far a pattern may go before it is given up, which is "no match" for a
script. PCRE 1 had the same number of steps, and no limit for the memory but
what the steps can take; 20000000 is in KiB, and is no limit either. */

#define MATCH_LIMIT 10000000
#define MATCH_LIMIT_DEPTH MATCH_LIMIT
#define HEAP_LIMIT 20000000

/* The other limits. */

#define PARENS_NEST_LIMIT 250
#define MAX_NAME_COUNT 10000
#define MAX_NAME_SIZE 128
#define MAX_VARLOOKBEHIND 255
