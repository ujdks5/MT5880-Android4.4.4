// p5 does not import init.system.rc. Supply the missing environment to
// Zygote and shell tools while preserving init's argv, properties and sockets.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(int argc, char **argv) {
    (void)argc;
    if (setenv("EXTERNAL_STORAGE", "/storage/sdcard", 1)) return 125;
    execv("/system/bin/app_process.orig", argv);
    perror("exec app_process.orig");
    return 126;
}
