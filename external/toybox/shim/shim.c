/* toolbox-compat.c - Android-specific shims for applets missing in toybox 0.8.15.
 *
 * Installed as /system/bin/toolbox-compat. Directly implements the applets
 * needed by KitKat scripts and delegates rarely used legacy debug applets to
 * /system/opt/bin/toolbox-legacy (built from system/core/toolbox source).
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <openssl/md5.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define SELINUX_BOOL_DIR "/sys/fs/selinux/booleans"
#define LEGACY_TOOLBOX "/system/opt/bin/toolbox-legacy"
#ifndef TIOCSCONSOLE
#define TIOCSCONSOLE 0x5602
#endif

static void legacy_exec(char **argv)
{
  char *args[32];
  int i = 0;
  args[i++] = LEGACY_TOOLBOX;
  while (argv[i] && i < 30) {
    args[i] = argv[i];
    i++;
  }
  args[i] = NULL;
  execv(LEGACY_TOOLBOX, args);
  perror("execv " LEGACY_TOOLBOX);
  exit(127);
}

static int shim_md5(int argc, char **argv)
{
  unsigned char digest[MD5_DIGEST_LENGTH];
  int i;

  if (argc < 2) {
    fprintf(stderr, "usage: md5 FILE...\n");
    return 1;
  }
  for (i = 1; i < argc; i++) {
    FILE *fp = fopen(argv[i], "rb");
    MD5_CTX ctx;
    unsigned char buf[8192];
    size_t n;

    if (!fp) {
      perror(argv[i]);
      continue;
    }
    MD5_Init(&ctx);
    while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
      MD5_Update(&ctx, buf, n);
    MD5_Final(digest, &ctx);
    fclose(fp);
    for (size_t j = 0; j < sizeof(digest); j++) printf("%02x", digest[j]);
    printf("  %s\n", argv[i]);
  }
  return 0;
}

static int shim_bool(int set, int argc, char **argv)
{
  char path[256], val[32];
  int fd;

  if (argc < 2) {
    DIR *dir = opendir(SELINUX_BOOL_DIR);
    struct dirent *ent;
    if (!dir) {
      perror(SELINUX_BOOL_DIR);
      return 1;
    }
    while ((ent = readdir(dir))) {
      if (ent->d_name[0] == '.') continue;
      snprintf(path, sizeof(path), "%s/%s", SELINUX_BOOL_DIR, ent->d_name);
      fd = open(path, O_RDONLY);
      if (fd < 0) continue;
      ssize_t n = read(fd, val, sizeof(val) - 1);
      close(fd);
      if (n > 0) {
        val[n] = 0;
        printf("%s -> %s\n", ent->d_name, val);
      }
    }
    closedir(dir);
    return 0;
  }
  if (set && argc < 3) {
    fprintf(stderr, "usage: setsebool NAME VALUE\n");
    return 1;
  }
  snprintf(path, sizeof(path), "%s/%s", SELINUX_BOOL_DIR, argv[1]);
  if (!set) {
    fd = open(path, O_RDONLY);
    if (fd < 0) {
      perror(path);
      return 1;
    }
    ssize_t n = read(fd, val, sizeof(val) - 1);
    close(fd);
    if (n < 0) return 1;
    val[n] = 0;
    puts(val);
    return 0;
  }
  fd = open(path, O_WRONLY);
  if (fd < 0) {
    perror(path);
    return 1;
  }
  ssize_t n = write(fd, argv[2], strlen(argv[2]));
  close(fd);
  return n < 0 ? 1 : 0;
}

static int shim_getevent(int argc, char **argv)
{
  int poll_timeout = -1, count = 0, verbose = 0, print_number = 0;
  int i, fd;

  for (i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-t")) {
      if (++i < argc) poll_timeout = atoi(argv[i]);
    } else if (!strcmp(argv[i], "-c")) {
      if (++i < argc) count = atoi(argv[i]);
    } else if (!strcmp(argv[i], "-v")) {
      verbose = 1;
    } else if (!strcmp(argv[i], "-n")) {
      print_number = 1;
    } else {
      break;
    }
  }
  if (i >= argc) {
    fprintf(stderr, "usage: getevent [-t timeout] [-c count] [-v] [-n] DEVICE...\n");
    return 1;
  }
  struct pollfd *pfd = calloc(argc - i, sizeof(*pfd));
  if (!pfd) return 1;
  for (int j = i; j < argc; j++) {
    pfd[j - i].fd = open(argv[j], O_RDONLY);
    pfd[j - i].events = POLLIN;
    if (pfd[j - i].fd < 0) perror(argv[j]);
    if (verbose) {
      char name[80] = "";
      ioctl(pfd[j - i].fd, EVIOCGNAME(sizeof(name) - 1), name);
      printf("add device %d: %s (%s)\n", pfd[j - i].fd, argv[j], name);
    }
  }
  int remaining = count > 0 ? count : -1;
  while (remaining != 0) {
    int ret = poll(pfd, argc - i, poll_timeout);
    if (ret <= 0) break;
    for (int j = 0; j < argc - i; j++) {
      struct input_event ev;
      ssize_t n;
      if (!(pfd[j].events & POLLIN) || pfd[j].fd < 0) continue;
      n = read(pfd[j].fd, &ev, sizeof(ev));
      if (n < 0) continue;
      if (!verbose && (size_t)n < sizeof(ev)) continue;
      if (print_number) printf("%d/%03d ", pfd[j].fd, j);
      if (verbose)
        printf("%s: type %d code %d value %d\n", argv[i + j], ev.type,
               ev.code, ev.value);
      else
        printf("/dev/input/%s: %04x %04x %08x\n", argv[i + j], ev.type,
               ev.code, ev.value);
      fflush(stdout);
      if (remaining > 0 && --remaining == 0) break;
    }
  }
  for (int j = 0; j < argc - i; j++)
    if (pfd[j].fd >= 0) close(pfd[j].fd);
  free(pfd);
  return 0;
}

static int shim_notify(int argc, char **argv)
{
  int fd = inotify_init();
  int count = 1, i;

  if (fd < 0) {
    perror("inotify_init");
    return 1;
  }
  for (i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-c") && i + 1 < argc) {
      count = atoi(argv[++i]);
    } else {
      if (inotify_add_watch(fd, argv[i], IN_ALL_EVENTS) < 0)
        perror(argv[i]);
    }
  }
  char buf[4096] __attribute__((aligned(8)));
  while (count-- > 0) {
    ssize_t n = read(fd, buf, sizeof(buf));
    if (n <= 0) break;
    for (char *p = buf; p + sizeof(struct inotify_event) <= buf + n;) {
      struct inotify_event *ev = (struct inotify_event *)p;
      printf("%s %s\n", ev->name, ev->mask & IN_ISDIR ? "(dir)" : "(file)");
      p += sizeof(struct inotify_event) + ev->len;
    }
  }
  close(fd);
  return 0;
}

static int shim_setconsole(int argc, char **argv)
{
  int fd, num;

  if (argc < 2) {
    fprintf(stderr, "usage: setconsole CONSOLE\n");
    return 1;
  }
  num = atoi(argv[1]);
  fd = open("/dev/tty0", O_RDWR);
  if (fd < 0) {
    perror("/dev/tty0");
    return 1;
  }
  int ret = ioctl(fd, TIOCSCONSOLE, num);
  close(fd);
  if (ret) perror("TIOCSCONSOLE");
  return ret ? 1 : 0;
}

int main(int argc, char **argv)
{
  const char *cmd = strrchr(argv[0], '/');
  cmd = cmd ? cmd + 1 : argv[0];

  if (!strcmp(cmd, "md5")) return shim_md5(argc, argv);
  if (!strcmp(cmd, "getsebool")) return shim_bool(0, argc, argv);
  if (!strcmp(cmd, "setsebool")) return shim_bool(1, argc, argv);
  if (!strcmp(cmd, "getevent")) return shim_getevent(argc, argv);
  if (!strcmp(cmd, "notify")) return shim_notify(argc, argv);
  if (!strcmp(cmd, "setconsole")) return shim_setconsole(argc, argv);
  legacy_exec(argv);
  return 127;
}
