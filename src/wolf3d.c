/* wolf3d.c: W0's program, the scaffold the port grows in (PLAN.md, W0). id's code comes in W1.
 *
 * It starts OOGS and reads the caps (OOGS links and runs), then opens each game data file where the card puts it and
 * checks its size against tools/data.md5's (build/gen/wl6files.h, made from it). It says "wolf: ready" when all is
 * well; anything wrong is a "wolf: FAIL" line, which fails test/wolf.test.
 *
 * Where the files are (spec.md, "What it is", "Saves and settings"): the data in WOLF3D.APP, the bundle, as DOOM's
 * WAD is in DOOM.APP; id's settings, CONFIG.WL6, in SYSTEM:/Data/WOLF3D/, outside the bundle.
 *
 * What it says goes to the screen and to COM1, as oocs's starter does: from OODOS 2.13 COM1 doesn't show what a
 * program on the screen prints, so each line goes again as an ESC _ string, which only COM1 shows. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <os.h>
#include <gs.h>
#include "wl6files.h"

#define APP      "WOLF3D.APP"
#define COMMANDS "SYSTEM:/System/Commands/" APP
#define SETTINGS "SYSTEM:/Data/WOLF3D"

static char line[120];
static char bundle[200];
static struct fs_info fi;
static struct gs_caps caps;

static void say(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    printf("%s\n\033_%s\r\n\033\\", line, line);
    fflush(stdout);
}

/* fi filled for the path or the handle (0: by path); an error, or 0 */
static unsigned info(const char *path, unsigned handle)
{
    memset(&fi, 0, sizeof fi);
    fi.len = sizeof fi;
    fi.path = path;
    fi.handle = handle;
    return fs_info(&fi);
}

/* The bundle's folder. OODOS tells no program its own path, so this looks where the shell looks, as DOOM's
 * I_BundleDir does: WOLF3D.APP in the current folder, else in SYSTEM:/System/Commands. */
static const char *bundle_dir(void)
{
    size_t n;

    if (getcwd(bundle, sizeof bundle - sizeof APP - 1)) {
        n = strlen(bundle);
        if (n && bundle[n - 1] != '/')
            strcat(bundle, "/");
        strcat(bundle, APP);
        if (info(bundle, 0) == 0 && fi.kind == FSK_FOLDER)
            return bundle;
    }
    return COMMANDS;
}

/* Opens a data file and checks its length; 1 if it is right. */
static int check_file(const char *dir, const char *name, unsigned long size)
{
    char path[sizeof bundle + 16];
    unsigned h, e;
    unsigned long got;

    snprintf(path, sizeof path, "%s/%s", dir, name);
    e = fs_open(path, FSO_READ, &h);
    if (e) {
        say("wolf: FAIL %s: can't open it (error %u)", path, e);
        return 0;
    }
    e = info(0, h);
    got = fi.length;
    fs_close(h);
    if (e) {
        say("wolf: FAIL %s: no size (error %u)", path, e);
        return 0;
    }
    if (got != size) {
        say("wolf: FAIL %s: %lu bytes, not %lu", path, got, size);
        return 0;
    }
    return 1;
}

int main(void)
{
    const char *dir;
    unsigned e, i, good = 0;

    caps.len = sizeof caps;
    e = gs_init(GS_VERSION, &caps);
    if (e) {
        say("wolf: FAIL gs_init: error %u", e);
        return 1;
    }
    say("wolf: OOGS %u.%u, OODOS %u.%u, caps $%04X, video firmware %u.%u", caps.version >> 8, caps.version & 0xFF,
        caps.os_version >> 8, caps.os_version & 0xFF, caps.flags, caps.vid_fw >> 8, caps.vid_fw & 0xFF);

    dir = bundle_dir();
    for (i = 0; i < WL6_FILES; ++i)
        good += check_file(strcmp(wl6files[i].name, "CONFIG.WL6") ? dir : SETTINGS, wl6files[i].name,
                           wl6files[i].size);
    gs_shutdown();
    if (good != WL6_FILES) {
        say("wolf: FAIL %u of %u data files missing or wrong", WL6_FILES - good, WL6_FILES);
        return 1;
    }
    say("wolf: ready, %u data files in %s", good, dir);
    return 0;
}
