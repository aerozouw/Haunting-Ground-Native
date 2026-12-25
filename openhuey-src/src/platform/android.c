/* The Android app's start (EXPERIMENTAL): SDL's activity calls SDL_main here, which makes the
 * phone look like the folder openhuey runs from - the scripts copied out of the APK once a build,
 * the saves and settings in the app's own folder, everything printed kept in openhuey.log (and in
 * logcat, tag openhuey) - then runs main.c's main with the activity's arguments. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <android/log.h>
#include <malloc.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int openhuey_main(int argc, char **argv);

static int sPipe[2];
static FILE *sLog;

static void *log_thread(void *arg) {
    char line[1024];
    size_t n = 0;
    char c[512];
    ssize_t got, i;

    (void)arg;
    while ((got = read(sPipe[0], c, sizeof(c))) > 0) {
        if (sLog != NULL) {
            fwrite(c, 1, (size_t)got, sLog);
            fflush(sLog);
        }
        for (i = 0; i < got; i++) {
            if (c[i] == '\n' || n == sizeof(line) - 1) {
                line[n] = 0;
                __android_log_write(ANDROID_LOG_INFO, "openhuey", line);
                n = 0;
            }
            if (c[i] != '\n') {
                line[n++] = c[i];
            }
        }
    }
    return NULL;
}

static void open_log(const char *dir) {
    char path[1100];
    pthread_t t;

    snprintf(path, sizeof(path), "%s/openhuey.log", dir);
    sLog = fopen(path, "w");
    if (pipe(sPipe) != 0) {
        return;
    }
    dup2(sPipe[1], STDOUT_FILENO);
    dup2(sPipe[1], STDERR_FILENO);
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stderr, NULL, _IOLBF, 0);
    if (pthread_create(&t, NULL, log_thread, NULL) == 0) {
        pthread_detach(t);
    }
}

static int make_parents(const char *path) {
    char dir[1100], *p;

    snprintf(dir, sizeof(dir), "%s", path);
    p = strrchr(dir, '/');
    if (p == NULL) {
        return 0;
    }
    *p = 0;
    return SDL_CreateDirectory(dir);
}

/* the files named in the APK's files.txt (its first line the build's name) copied to `to`, unless
 * that build's are there already; 0 if one can't be */
static int unpack(const char *to) {
    char stamp[1100], path[1100], *list, *line, *next;
    size_t n = 0, had = 0;
    char *old;
    int count = 0;

    list = SDL_LoadFile("files.txt", &n);   /* (a relative path: the APK's assets) */
    if (list == NULL) {
        fprintf(stderr, "android: no files.txt in the APK: %s\n", SDL_GetError());
        return 0;
    }
    snprintf(stamp, sizeof(stamp), "%s/unpacked.txt", to);
    old = SDL_LoadFile(stamp, &had);
    if (old != NULL && had == n && memcmp(old, list, n) == 0) {
        SDL_free(old);
        SDL_free(list);
        return 1;
    }
    SDL_free(old);
    line = strchr(list, '\n');
    for (line = line != NULL ? line + 1 : list + n; *line != 0; line = next) {
        size_t size = 0;
        void *data;
        int ok;

        next = strchr(line, '\n');
        if (next != NULL) {
            *next++ = 0;
        } else {
            next = line + strlen(line);
        }
        if (line[0] == 0) {
            continue;
        }
        /* (SDL looks for a relative path in the app's own folder first, the APK after: the copy an
         * older build left there goes, else it would be read and written over itself) */
        snprintf(path, sizeof(path), "%s/%s", to, line);
        remove(path);
        data = SDL_LoadFile(line, &size);
        ok = data != NULL && make_parents(path) && SDL_SaveFile(path, data, size);
        SDL_free(data);
        if (!ok) {
            fprintf(stderr, "android: can't unpack %s: %s\n", line, SDL_GetError());
            SDL_free(list);
            return 0;
        }
        count++;
    }
    SDL_free(list);
    list = SDL_LoadFile("files.txt", &n);
    if (list != NULL) {
        SDL_SaveFile(stamp, list, n);
        SDL_free(list);
    }
    fprintf(stderr, "android: %d files unpacked\n", count);
    return 1;
}

int main(int argc, char **argv) {
    const char *in = SDL_GetAndroidInternalStoragePath(), *out = SDL_GetAndroidExternalStoragePath();
    char path[1100];
    int status;

    mallopt(M_BIONIC_SET_HEAP_TAGGING_LEVEL, M_HEAP_TAGGING_LEVEL_NONE);   /* (ClankForth's forth_new) */
    if (out == NULL) {
        out = in;
    }
    open_log(out);
    fprintf(stderr, "android: API %d, page size %ld\n", SDL_GetAndroidSDKVersion(), sysconf(_SC_PAGESIZE));
    if (!unpack(in)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenHuey", "The app's files could not be unpacked (see the log).", NULL);
        return 1;
    }
    snprintf(path, sizeof(path), "%s/scripts", in);
    setenv("HG2_SCRIPTS", path, 1);
    setenv("OPENHUEY_HOME", out, 1);
    setenv("OPENHUEY_FPS", "1", 1);
    chdir(in);   /* (the self test's relative paths) */
    status = openhuey_main(argc, argv);
    fprintf(stderr, "android: ended with %d\n", status);
    SDL_Delay(200);   /* (the log written) */
    _exit(status);    /* (its process its own: nothing kept for a next start) */
}
