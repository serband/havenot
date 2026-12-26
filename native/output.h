#pragma once
#include "readstat.h"

// The callback adds columns, begins an ordinary SAS7BDAT writer using sink,
// and emits rows. Only this wrapper can finalise and publish the file.
typedef readstat_error_t (*hn_rows)(readstat_writer_t *, void *sink, void *context);
// Report unlink failure separately because a destination may already be complete.
readstat_error_t hn_write_new(const char *path, hn_rows emit, void *context, int *cleanup_failed);
