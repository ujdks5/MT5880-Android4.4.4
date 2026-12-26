/* KitKat (API 19) bionic compatibility shims for toybox 0.8.15.
 * Toybox targets Android API 21+; these functions were introduced at API
 * 21/23/24/26 and must be provided locally on MT5880 (Android 4.4.4).
 */
#ifndef MT5880_TOYBOX_KITKAT_COMPAT_H
#define MT5880_TOYBOX_KITKAT_COMPAT_H

#include <grp.h>
#include <langinfo.h>
#include <locale.h>
#include <mntent.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <xlocale.h>

char *stpcpy(char *dst, const char *src);
int linkat(int olddirfd, const char *oldpath, int newdirfd, const char *newpath,
           int flags);
int symlinkat(const char *target, int newdirfd, const char *linkpath);
int mknodat(int dirfd, const char *path, mode_t mode, dev_t dev);
ssize_t readlinkat(int dirfd, const char *path, char *buf, size_t bufsiz);
int getgrnam_r(const char *name, struct group *grp, char *buf, size_t buflen,
               struct group **result);
int getgrgid_r(gid_t gid, struct group *grp, char *buf, size_t buflen,
               struct group **result);
FILE *setmntent(const char *filename, const char *type);
int endmntent(FILE *fp);
char *nl_langinfo(nl_item item);
int sethostname(const char *name, size_t len);
locale_t newlocale(int category_mask, const char *locale_name, locale_t base);
locale_t uselocale(locale_t loc);
void freelocale(locale_t loc);
int prlimit(pid_t pid, int resource, const struct rlimit *new_limit,
            struct rlimit *old_limit);

#endif
