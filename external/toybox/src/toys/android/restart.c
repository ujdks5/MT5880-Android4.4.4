/* restart.c - Restart Android init services.

USE_RESTART(NEWTOY(restart, "?*", TOYFLAG_USR|TOYFLAG_SBIN))

config RESTART
  bool "restart"
  default y
  depends on TOYBOX_ANDROID_PROPS
  help
    usage: restart [service...]

    Restart init services via ctl.restart.
*/

#define FOR_restart
#include "toys.h"
#include "prop_ctl.h"

void restart_main(void)
{
  prop_ctl_set("restart", toys.optargs, toys.optc);
}
