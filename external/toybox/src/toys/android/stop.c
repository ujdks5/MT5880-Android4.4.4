/* stop.c - Stop Android init services.

USE_STOP(NEWTOY(stop, "?*", TOYFLAG_USR|TOYFLAG_SBIN))

config STOP
  bool "stop"
  default y
  depends on TOYBOX_ANDROID_PROPS
  help
    usage: stop [service...]

    Stop init services via ctl.stop. Without arguments, stops
    zygote and surfaceflinger.
*/

#define FOR_stop
#include "toys.h"
#include "prop_ctl.h"

void stop_main(void)
{
  prop_ctl_set("stop", toys.optargs, toys.optc);
}
