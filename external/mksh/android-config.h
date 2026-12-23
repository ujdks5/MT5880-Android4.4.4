#include <paths.h>
#undef _PATH_DEFPATH
#define _PATH_DEFPATH "/sbin:/vendor/bin:/system/sbin:/system/bin:/system/xbin"
#define MKSH_DEFAULT_EXECSHELL "/system/bin/sh"
#define MKSH_DEFAULT_PROFILEDIR "/system/etc"
#define MKSH_DEFAULT_TMPDIR "/data/local/tmp"
#define MKSHRC_PATH "/system/etc/mkshrc"
#define MKSH_ASSUME_UTF8 1
