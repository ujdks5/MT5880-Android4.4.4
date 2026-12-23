# Minimal libtool.m4 - defines AC_PROG_LIBTOOL for automake compatibility
# without requiring a full libtool installation.
AC_DEFUN([AC_PROG_LIBTOOL],
[
  LIBTOOL="${LIBTOOL:-false}"
  LT_INIT_OPTIONS=""
  AC_SUBST([LIBTOOL])
])
AC_DEFUN([LT_INIT],
[
  LIBTOOL="${LIBTOOL:-false}"
  LT_INIT_OPTIONS="$1"
  AC_SUBST([LIBTOOL])
])
AC_DEFUN([AC_LIBTOOL_DLOPEN], [])
AC_DEFUN([AC_LIBTOOL_WIN32_DLL], [])
