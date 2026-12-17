/*
 * The Android app's start (port_main.c on __ANDROID__): the game's data,
 * packed in the APK's assets, is not files, and the game reads files.  At the
 * first start, and after an update, each file the APK's assets/files.txt
 * lists ("SIZE PATH" a line, its first line the version) is copied from
 * assets/data/PATH to the app's internal storage, FILES/data/PATH; FILES/data
 * is then the data folder beside the program (host_base_path), FILES/GameData
 * the game's folder (setup.c), as on Linux.  The app's own folder needs no
 * permission and goes with the app.
 */
#ifdef __ANDROID__
#include <SDL.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "android.h"

static char files_dir[1024];

const char *android_files_dir(void)
{
    if (!files_dir[0]) {
        const char *p = SDL_AndroidGetInternalStoragePath();
        snprintf(files_dir, sizeof files_dir, "%s", p ? p : ".");
    }
    return files_dir;
}

static void make_dirs(char *path)
{
    char *p;
    for (p = path + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            mkdir(path, 0755);
            *p = '/';
        }
}

/* The whole of an asset (SDL reads the APK's assets by a relative path). */
static char *read_asset(const char *name, size_t *size)
{
    SDL_RWops *rw = SDL_RWFromFile(name, "rb");
    Sint64 n;
    char *buf;
    if (!rw)
        return NULL;
    n = SDL_RWsize(rw);
    buf = n >= 0 ? malloc((size_t)n + 1) : NULL;
    if (buf && SDL_RWread(rw, buf, 1, (size_t)n) != (size_t)n) {
        free(buf);
        buf = NULL;
    }
    SDL_RWclose(rw);
    if (buf) {
        buf[n] = 0;
        *size = (size_t)n;
    }
    return buf;
}

static int copy_asset(const char *rel, const char *to)
{
    char from[1100], path[2200], buf[65536];
    SDL_RWops *rw;
    FILE *f;
    size_t n;
    int ok = 1;
    snprintf(from, sizeof from, "data/%s", rel);
    snprintf(path, sizeof path, "%s", to);
    make_dirs(path);
    if (!(rw = SDL_RWFromFile(from, "rb")))
        return 0;
    if (!(f = fopen(to, "wb"))) {
        SDL_RWclose(rw);
        return 0;
    }
    while ((n = SDL_RWread(rw, buf, 1, sizeof buf)) > 0)
        if (fwrite(buf, 1, n, f) != n)
            ok = 0;
    SDL_RWclose(rw);
    if (fclose(f))
        ok = 0;
    return ok;
}

int android_prepare(void)
{
    char stamp[1200], to[2200], *list, *line, *next, *old = NULL;
    const char *dir = android_files_dir();
    size_t size, old_size = 0;
    FILE *f;
    int ok = 1;
    snprintf(stamp, sizeof stamp, "%s/data/files.txt", dir);
    if (!(list = read_asset("files.txt", &size))) {
        SDL_Log("OpenCiv2: no files.txt in the APK's assets");
        return 0;
    }
    /* (the same list copied before: nothing to do) */
    if ((f = fopen(stamp, "rb"))) {
        old = malloc(size + 2);
        if (old)
            old_size = fread(old, 1, size + 1, f);
        fclose(f);
    }
    if (old && old_size == size && !memcmp(old, list, size)) {
        free(old);
        free(list);
        return 1;
    }
    free(old);
    remove(stamp);
    SDL_Log("OpenCiv2: copying the game's data to %s/data", dir);
    for (line = strchr(list, '\n'); line && *++line; line = next) {
        char *path;
        next = strchr(line, '\n');
        if (next)
            *next = 0;
        path = strchr(line, ' ');
        if (path && path[1]) {
            snprintf(to, sizeof to, "%s/data/%s", dir, path + 1);
            if (!copy_asset(path + 1, to)) {
                SDL_Log("OpenCiv2: cannot copy %s: %s", path + 1, strerror(errno));
                ok = 0;
            }
        }
        if (next)
            *next = '\n';
        else
            break;
    }
    /* (the list written last: an interrupted copy is made again) */
    if (ok && (f = fopen(stamp, "wb"))) {
        fwrite(list, 1, size, f);
        fclose(f);
    }
    free(list);
    return ok;
}
#endif
