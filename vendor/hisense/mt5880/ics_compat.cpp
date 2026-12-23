// The KitKat implementations call a hidden Bionic failure handler. ICS has
// no such export. Keep failure fatal without pulling in KitKat's logging ABI.
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "libc_logging.h"

extern "C" void __fortify_chk_fail(const char* message, uint32_t) {
    write(STDERR_FILENO, message, strlen(message));
    abort();
}
