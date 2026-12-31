#include "patch_path.h"
#include "../patch_mount.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define GUI_PATCH_FILE_NAME "libQtCarGUI.so.1.0.0"

const char *patch_path_named(const char *env_name, const char *file_name)
{
    if (!file_name || !*file_name) return "";
    if (env_name && *env_name) {
        const char *env = getenv(env_name);
        if (env && *env) return env;
    }

    const char *dir = getenv("PATCHMANAGER_PATCH_DIR");
    if (!dir || !*dir) dir = PATCH_DIR_DEFAULT;

    static char buf[768];
    snprintf(buf, sizeof buf, "%s/%s.patch", dir, file_name);
    if (access(buf, F_OK) == 0) return buf;
    snprintf(buf, sizeof buf, "%s/%s", dir, file_name);
    if (access(buf, F_OK) == 0) return buf;
    snprintf(buf, sizeof buf, "%s/%s.patch", dir, file_name);
    return buf;
}

const char *patch_path_gui(void)
{
    return patch_path_named("PATCHMANAGER_PATCH_FILE", GUI_PATCH_FILE_NAME);
}

int patch_file_exists(const char *path)
{
    return path && *path && access(path, F_OK) == 0;
}
