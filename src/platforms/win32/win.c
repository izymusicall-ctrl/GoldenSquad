// Windows implementation of platform.h. Must not include raylib.h: its
// CloseWindow, ShowCursor, DrawText and Rectangle clash with <windows.h>.
#include "../platform.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool join_path(char *out, usize cap, const char *a, const char *b)
{
    s32 n = snprintf(out, cap, "%s\\%s", a, b);
    return n > 0 && (usize)n < cap;
}

static bool appdata_dir(char *out, usize cap, const char *name)
{
    const char *appdata = getenv("APPDATA");
    if (!appdata || !appdata[0])
        return false;
    return join_path(out, cap, appdata, name);
}

bool platform_config_dir(char *out, usize cap)
{
    FDS_ASSERT(out && cap > 0, "Invalid arguments to platform_config_dir()");
    if (!appdata_dir(out, cap, "GoldenSquad"))
        return false;
    return fds_dir_create_all(out) == 0;
}

bool platform_default_install_dir(char *out, usize cap)
{
    FDS_ASSERT(out && cap > 0, "Invalid arguments to platform_default_install_dir()");
    return appdata_dir(out, cap, ".goldensquad");
}

static bool is_absolute(const char *path)
{
    bool drive = ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) &&
                 path[1] == ':' && (path[2] == '\\' || path[2] == '/');
    bool unc = path[0] == '\\' && path[1] == '\\';
    return drive || unc;
}

bool platform_normalize_dir(const char *in, char *out, usize cap)
{
    FDS_ASSERT(in && out && cap > 0, "Invalid arguments to platform_normalize_dir()");
    while (*in == ' ' || *in == '\t')
        in++;
    s32 n = snprintf(out, cap, "%s", in);
    if (n <= 0 || (usize)n >= cap || !is_absolute(out))
        return false;

    usize len = (usize)n;
    for (usize i = 0; i < len; i++)
        if (out[i] == '/')
            out[i] = '\\';
    // Keep the slash of a bare drive root such as "C:\".
    while (len > 3 && (out[len - 1] == '\\' || out[len - 1] == ' ' || out[len - 1] == '\t'))
        out[--len] = '\0';
    return true;
}

PickResult platform_pick_folder(const char *start, char *out, usize cap)
{
    FDS_ASSERT(start && out && cap > 0, "Invalid arguments to platform_pick_folder()");
    fds_unused(start);

    // The dialog runs on the picker's own thread, which needs its own COM apartment.
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(com))
        return PICK_UNAVAILABLE;

    BROWSEINFOW info = {0};
    info.lpszTitle = L"Choose where to install GoldenSquad";
    info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

    PickResult pick = PICK_CANCELLED;
    PIDLIST_ABSOLUTE list = SHBrowseForFolderW(&info);
    if (list)
    {
        wchar_t path[MAX_PATH];
        if (SHGetPathFromIDListW(list, path))
        {
            s32 n = WideCharToMultiByte(CP_UTF8, 0, path, -1, out, (s32)cap, NULL, NULL);
            if (n > 0)
                pick = PICK_CHOSEN;
        }
        CoTaskMemFree(list);
    }
    CoUninitialize();
    return pick;
}
