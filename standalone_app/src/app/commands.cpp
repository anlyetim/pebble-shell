// What the settings window and a second start ask for; runs on the shell's own thread. Part of app.cpp.

namespace PebbleApp {
LRESULT OnCommand(WPARAM what, LPARAM value) {
    switch (what) {
        case CmdSettings: if (!SS.open) OpenSettings(); else if (g_settings) ForceForeground(g_settings->hwnd); return 1;
        case CmdQuit: SetEvent(g_exitEvent); return 1;
        case CmdAutostart: SetAutostart(!StartsWithWindows()); if (g_settings) g_settings->dirty = true; return 1;
        case CmdFolder: OpenDataFolder(); return 1;
        case CmdTick: case CmdLooked: case CmdUpdate: case CmdUpdateStep: case CmdUpdateFailed: case CmdUpdateCheck: return UpdateCommand(what, value);
    }
#ifdef PEBBLE_TEST
    return TestCommand(what, value);
#else
    return 0;
#endif
}
}  // namespace PebbleApp
