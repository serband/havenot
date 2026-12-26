#pragma once
#include <stddef.h>

typedef struct {
    const char *name, *label, *format;
    size_t width;
    int character;
} hn_column;

typedef struct {
    double number;
    const char *text;
    char missing; // 0 = present, '.' = ordinary missing, otherwise '_' or A-Z
} hn_cell;

// Column descriptors and row-major cells are borrowed only during the callback.
// An empty dataset produces one zero-row batch. Return nonzero to abort.
typedef int (*hn_consumer)(int rows, int columns, const hn_column *, const hn_cell *, void *);
#if defined(HN_PYTHON) && defined(_WIN32)
__declspec(dllexport)
#elif defined(HN_PYTHON)
__attribute__((visibility("default")))
#endif
const char *hn_read(const char *path, const char *key, size_t key_len, int batch_rows,
                    hn_consumer consume, void *user);
