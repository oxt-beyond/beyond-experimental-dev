/* OXT-Beyond: configure links the processor's src/<processor>/ffitarget.h
   here. This one includes it, for whichever processor the compiler builds. */

#if defined(__EMSCRIPTEN__)
#include "../src/wasm/ffitarget.h"
#elif defined(__aarch64__)
#include "../src/aarch64/ffitarget.h"
#elif defined(__arm__)
#include "../src/arm/ffitarget.h"
#else
#include "../src/x86/ffitarget.h"
#endif
