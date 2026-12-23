// KitKat dtv_svc binds by name. The stock ICS runtime uses a prelinked address.
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

__attribute__((section(".mt5880_getline"), aligned(4)))
ssize_t getline(char **line, size_t *cap, FILE *fp) {
    if (!line || !cap || !fp) {
        errno = EINVAL;
        return -1;
    }
    size_t used = 0;
    if (!*line) *cap = 0;
    for (;;) {
        int ch = fgetc(fp);
        if (ch == EOF) {
            if (ferror(fp) || !used) return -1;
            break;
        }
        if (used == SSIZE_MAX) {
            errno = EOVERFLOW;
            return -1;
        }
        if (used + 2 > *cap) {
            size_t next = *cap < 128 ? 128 : *cap * 2;
            char *p = realloc(*line, next);
            if (!p) return -1;
            *line = p;
            *cap = next;
        }
        (*line)[used++] = (char) ch;
        if (ch == '\n') break;
    }
    (*line)[used] = '\0';
    return (ssize_t) used;
}
