/* Shared helper for Android init control applets. */
#ifndef MT5880_TOYBOX_PROP_CTL_H
#define MT5880_TOYBOX_PROP_CTL_H

#include <sys/system_properties.h>
#include <stdio.h>
#include <string.h>

static inline void prop_ctl_set(const char *action, char **services, int count)
{
  char key[PROP_NAME_MAX];

  snprintf(key, sizeof(key), "ctl.%s", action);
  char *start[] = {"surfaceflinger", "zygote"};
  char *stop[] = {"zygote", "surfaceflinger"};
  if (!count) {
    if (!strcmp(action, "start")) services = start;
    else if (!strcmp(action, "stop")) services = stop;
    else error_exit("missing service");
    count = 2;
  }
  for (int i = 0; i < count; i++)
    if (__system_property_set(key, services[i]))
      perror_exit("cannot %s %s", action, services[i]);
}

#endif
