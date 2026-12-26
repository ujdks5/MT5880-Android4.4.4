/* setprop.c - Set an Android system property.

USE_SETPROP(NEWTOY(setprop, "<2>2", TOYFLAG_USR|TOYFLAG_SBIN))

config SETPROP
  bool "setprop"
  default y
  depends on TOYBOX_ANDROID_PROPS
  help
    usage: setprop NAME VALUE

    Set an Android system property.
*/

#define FOR_setprop
#include "toys.h"
#include <sys/system_properties.h>

void setprop_main(void)
{
  if (__system_property_set(toys.optargs[0], toys.optargs[1]))
    perror_exit("could not set property '%s'", toys.optargs[0]);
}
