// Compiles the JerLogger implementation into the static / shared library.
// All code lives in include/jerlogger/detail so the same sources also power the
// header-only mode (JERLOGGER_IMPLEMENTATION in a user .cpp).
#define JERLOGGER_IMPLEMENTATION
#include "jerlogger/jerlogger.h"
