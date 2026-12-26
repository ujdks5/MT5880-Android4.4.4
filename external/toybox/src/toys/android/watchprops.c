/* watchprops.c - Watch Android system properties for changes.

USE_WATCHPROPS(NEWTOY(watchprops, "?^", TOYFLAG_USR|TOYFLAG_SBIN))

config WATCHPROPS
  bool "watchprops"
  default y
  depends on TOYBOX_ANDROID_PROPS
  help
    usage: watchprops

    Print Android system properties whenever their values change.
*/

#define FOR_watchprops
#include "toys.h"
#include <sys/system_properties.h>
#define _REALLY_INCLUDE_SYS__SYSTEM_PROPERTIES_H_
#include <sys/_system_properties.h>
#include <time.h>

struct watch_entry {
  char name[PROP_NAME_MAX];
  char value[PROP_VALUE_MAX];
  uint32_t serial;
};

static struct watch_entry *watched;
static size_t watch_count, watch_cap;

static void snapshot(const prop_info *pi, void *cookie)
{
  struct watch_entry e;
  if (__system_property_read(pi, e.name, e.value) < 0) return;
  e.serial = __system_property_serial(pi);
  for (size_t i = 0; i < watch_count; i++) {
    if (!strcmp(watched[i].name, e.name)) {
      if (watched[i].serial != e.serial) {
        watched[i].serial = e.serial;
        strcpy(watched[i].value, e.value);
        printf("%10d %s = '%s'\n", (int)time(0), e.name, e.value);
        fflush(stdout);
      }
      return;
    }
  }
  if (watch_count == watch_cap) {
    watch_cap = watch_cap ? watch_cap * 2 : 128;
    watched = xrealloc(watched, watch_cap * sizeof(*watched));
  }
  watched[watch_count++] = e;
}

void watchprops_main(void)
{
  __system_property_foreach(snapshot, NULL);
  for (;;) {
    sleep(1);
    __system_property_foreach(snapshot, NULL);
  }
}
