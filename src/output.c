#include "output.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#include <wchar.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#define hn_sync _commit
#define hn_close _close
#define hn_send _write
#define hn_remove _wunlink
#else
#include <unistd.h>
#define hn_sync fsync
#define hn_close close
#define hn_send write
#define hn_remove unlink
#endif

static ssize_t send_bytes(const void *bytes, size_t n, void *sink) {
    int fd = *(int *)sink;
    if (n > INT_MAX)
        return -1;
    size_t pos = 0;
    while (pos < n) {
        ssize_t wrote = hn_send(fd, (const char *)bytes + pos, (unsigned int)(n - pos));
        if (wrote < 0 && errno == EINTR)
            continue;
        if (wrote <= 0)
            return -1;
        pos += (size_t)wrote;
    }
    return (ssize_t)n;
}

readstat_error_t hn_write_new(const char *path, hn_rows emit, void *context, int *cleanup_failed) {
    *cleanup_failed = 0;
#ifdef _WIN32
    int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    if (chars <= 0) return READSTAT_ERROR_OPEN;
    wchar_t *target = calloc(chars, sizeof(*target));
    wchar_t *tmp = calloc((size_t)chars + 48, sizeof(*tmp));
    if (!target || !tmp) {
        free(target);
        free(tmp);
        return READSTAT_ERROR_MALLOC;
    }
    int fd = -1;
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, target, chars)) {
        for (unsigned i = 0; i < 64; i++) {
            swprintf(tmp, (size_t)chars + 48, L"%ls.tmp.%lu.%lu.%u", target,
                     GetCurrentProcessId(), GetTickCount(), i);
            fd = _wopen(tmp, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY | _O_NOINHERIT,
                        _S_IREAD | _S_IWRITE);
            if (fd >= 0 || errno != EEXIST) break;
        }
    }
    if (fd < 0) free(target);
#else
    const char suffix[] = ".tmp.XXXXXX";
    size_t n = strlen(path);
    if (n > SIZE_MAX - sizeof(suffix))
        return READSTAT_ERROR_OPEN;
    char *tmp = malloc(n + sizeof(suffix));
    if (!tmp)
        return READSTAT_ERROR_MALLOC;
    memcpy(tmp, path, n);
    memcpy(tmp + n, suffix, sizeof(suffix));
    int fd = mkstemp(tmp);
#endif
    if (fd < 0) {
        free(tmp);
        return READSTAT_ERROR_OPEN;
    }
    readstat_writer_t *writer = readstat_writer_init();
    readstat_error_t rc = writer ? readstat_set_data_writer(writer, send_bytes)
                                 : READSTAT_ERROR_MALLOC;
    if (!rc)
        rc = emit(writer, &fd, context);
    if (!rc)
        rc = readstat_end_writing(writer);
    readstat_writer_free(writer);
    if (!rc && hn_sync(fd))
        rc = READSTAT_ERROR_WRITE;
    if (hn_close(fd) && !rc)
        rc = READSTAT_ERROR_WRITE;
#ifdef _WIN32
    // MoveFileW refuses to replace an existing destination on the same volume.
    if (!rc && !MoveFileW(tmp, target))
        rc = READSTAT_ERROR_WRITE;
    if (rc) *cleanup_failed = hn_remove(tmp) != 0;
    free(target);
#else
    // link installs a complete file atomically and never replaces an existing one.
    if (!rc && link(tmp, path))
        rc = READSTAT_ERROR_WRITE;
    *cleanup_failed = hn_remove(tmp) != 0;
#endif
    free(tmp);
    return rc;
}
