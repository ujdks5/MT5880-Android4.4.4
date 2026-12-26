/* start.c - Start Android init services.

USE_START(NEWTOY(start, "?*", TOYFLAG_USR|TOYFLAG_SBIN))

config START
  bool "start"
  default y
  depends on TOYBOX_ANDROID_PROPS
  help
    usage: start [service...]

    Start init services via ctl.start. Without arguments, starts
    surfaceflinger and zygote.
*/

#define FOR_start
#include "toys.h"
#include "prop_ctl.h"

void start_main(void)
{
  prop_ctl_set("start", toys.optargs, toys.optc);
}
