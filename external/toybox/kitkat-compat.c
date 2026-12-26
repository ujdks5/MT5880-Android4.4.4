/* KitKat (API 19) bionic compatibility shims for toybox 0.8.15. */
#include "kitkat-compat.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

char *stpcpy(char *dst, const char *src)
{
  size_t n = strlen(src);
  memcpy(dst, src, n + 1);
  return dst + n;
}

/* Resolve a dirfd-relative path via /proc/self/fd for KitKat bionic. */
static char *at_path(int dirfd, const char *path)
{
  char proc[48];
  size_t plen, slen;
  char *full;

  if (dirfd == AT_FDCWD || path[0] == '/') return (char *)path;
  snprintf(proc, sizeof(proc), "/proc/self/fd/%d/", dirfd);
  plen = strlen(proc);
  slen = strlen(path);
  full = malloc(plen + slen + 1);
  if (!full) return NULL;
  memcpy(full, proc, plen);
  memcpy(full + plen, path, slen + 1);
  return full;
}

static int at_result(int ret, char *resolved, const char *path)
{
  int saved = errno;
  if (resolved != path) free(resolved);
  errno = saved;
  return ret;
}

ssize_t readlinkat(int dirfd, const char *path, char *buf, size_t bufsiz)
{
  char *target = at_path(dirfd, path);
  if (!target) return -1;
  ssize_t ret = readlink(target, buf, bufsiz);
  return at_result((int)ret, target, path);
}

int linkat(int olddirfd, const char *oldpath, int newdirfd, const char *newpath,
           int flags)
{
  char *old = at_path(olddirfd, oldpath), *new = at_path(newdirfd, newpath);
  int ret;

  if (!old || !new) {
    free(old);
    if (new != newpath) free(new);
    errno = ENOMEM;
    return -1;
  }
  (void)flags;
  ret = link(old, new);
  int saved = errno;
  if (old != oldpath) free(old);
  if (new != newpath) free(new);
  errno = saved;
  return ret;
}

int symlinkat(const char *target, int newdirfd, const char *linkpath)
{
  char *new = at_path(newdirfd, linkpath);
  if (!new) return -1;
  return at_result(symlink(target, new), new, linkpath);
}

int mknodat(int dirfd, const char *path, mode_t mode, dev_t dev)
{
  char *full = at_path(dirfd, path);
  if (!full) return -1;
  return at_result(mknod(full, mode, dev), full, path);
}

static int copy_group(struct group *src, struct group *dst, char *buf,
                      size_t buflen, struct group **result)
{
  size_t count = 0, need, i;
  char *p;

  if (!src) {
    *result = NULL;
    return 0;
  }
  while (src->gr_mem[count]) count++;
  need = (count + 1) * sizeof(char *) + strlen(src->gr_name) + 1
       + strlen(src->gr_passwd) + 1;
  for (i = 0; i < count; i++) need += strlen(src->gr_mem[i]) + 1;
  if (need > buflen) {
    *result = NULL;
    return ERANGE;
  }
  memcpy(dst, src, sizeof(*dst));
  p = buf + (count + 1) * sizeof(char *);
  dst->gr_mem = (char **)buf;
  dst->gr_name = p;
  strcpy(p, src->gr_name);
  p += strlen(p) + 1;
  dst->gr_passwd = p;
  strcpy(p, src->gr_passwd);
  p += strlen(p) + 1;
  for (i = 0; i < count; i++) {
    dst->gr_mem[i] = p;
    strcpy(p, src->gr_mem[i]);
    p += strlen(p) + 1;
  }
  dst->gr_mem[count] = NULL;
  *result = dst;
  return 0;
}

int getgrnam_r(const char *name, struct group *grp, char *buf, size_t buflen,
               struct group **result)
{
  return copy_group(getgrnam(name), grp, buf, buflen, result);
}

int getgrgid_r(gid_t gid, struct group *grp, char *buf, size_t buflen,
               struct group **result)
{
  return copy_group(getgrgid(gid), grp, buf, buflen, result);
}

FILE *setmntent(const char *filename, const char *type)
{
  if (!filename || !strcmp(filename, MOUNTED)) filename = "/proc/mounts";
  return fopen(filename, type);
}

int endmntent(FILE *fp)
{
  if (!fp) return 1;
  return fclose(fp) == 0 ? 1 : 0;
}

char *nl_langinfo(nl_item item)
{
  if (item == CODESET) return (char *)"UTF-8";
  if (item == RADIXCHAR) return (char *)".";
  return (char *)"";
}

int sethostname(const char *name, size_t len)
{
  return syscall(97 /* __NR_sethostname on ARM */, name, len);
}

/* KitKat bionic has no locale_t objects; toybox only needs UTF-8 CTYPE. */
locale_t newlocale(int category_mask, const char *locale_name, locale_t base)
{
  (void)category_mask;
  (void)locale_name;
  (void)base;
  return (locale_t)1;
}

locale_t uselocale(locale_t loc)
{
  (void)loc;
  return (locale_t)0;
}

void freelocale(locale_t loc)
{
  (void)loc;
}

int prlimit(pid_t pid, int resource, const struct rlimit *new_limit,
            struct rlimit *old_limit)
{
  if (pid && pid != getpid()) {
    errno = ESRCH;
    return -1;
  }
  if (new_limit && setrlimit(resource, new_limit)) return -1;
  if (old_limit && getrlimit(resource, old_limit)) return -1;
  return 0;
}
