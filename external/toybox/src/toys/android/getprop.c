/* getprop.c - Get Android system properties.
 *
 * Copyright 2014 The Android Open Source Project
 * Copyright 2026 MT5880 KitKat modernization

USE_GETPROP(NEWTOY(getprop, "?^", TOYFLAG_USR|TOYFLAG_SBIN))

config GETPROP
  bool "getprop"
  default y
  depends on TOYBOX_ANDROID_PROPS
  help
    usage: getprop [name [default]]

    Print all Android system properties, or the value of one property
    (with an optional default when unset).
*/

#define FOR_getprop
#include "toys.h"
#include <sys/system_properties.h>

struct prop_entry {
  char name[PROP_NAME_MAX];
  char value[PROP_VALUE_MAX];
};

static struct prop_entry *entries;
static size_t entry_count, entry_cap;

static void collect(const prop_info *pi, void *cookie)
{
  struct prop_entry e;
  if (__system_property_read(pi, e.name, e.value) < 0) return;
  if (entry_count == entry_cap) {
    entry_cap = entry_cap ? entry_cap * 2 : 64;
    entries = xrealloc(entries, entry_cap * sizeof(*entries));
  }
  entries[entry_count++] = e;
}

static int compare_entries(const void *a, const void *b)
{
  return strcmp(((const struct prop_entry *)a)->name,
                ((const struct prop_entry *)b)->name);
}

void getprop_main(void)
{
  if (toys.optc) {
    char value[PROP_VALUE_MAX];
    const char *def = toys.optc > 1 ? toys.optargs[1] : "";
    puts(__system_property_get(toys.optargs[0], value) > 0 ? value : def);
    return;
  }
  __system_property_foreach(collect, NULL);
  qsort(entries, entry_count, sizeof(*entries), compare_entries);
  for (size_t i = 0; i < entry_count; i++)
    printf("[%s]: [%s]\n", entries[i].name, entries[i].value);
  free(entries);
}
