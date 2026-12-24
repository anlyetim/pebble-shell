// The app around the shell. The parts use names from the mod's source, which are private to one compiled file, so they
// are included here, after it, instead of being compiled one by one.
#include <shlobj.h>

#include "app/common.cpp"
#include "app/quiet.cpp"
#include "app/crash.cpp"
#include "app/theme_host.cpp"
#include "app/theme_admin.cpp"
#include "app/install.cpp"
#include "app/update.cpp"
#ifdef PEBBLE_TEST
#include "app/test.cpp"
#endif
#include "app/commands.cpp"
#include "app/main.cpp"
