#include "batches.h"
#include "readstat.h"
#include <stdlib.h>
#include <limits.h>

enum { BUDGET = 16 * 1024 * 1024, MAX_COLUMNS = 32767 };

typedef struct {
    int rows, cols, capacity, defined, row, col, used;
    hn_column *schema;
    hn_cell *cells;
    char *strings;
    size_t string_width, pos;
    hn_consumer consume;
    void *user;
    const char *error;
} reader;

static int fail(reader *r, const char *msg) {
    r->error = msg;
    return READSTAT_HANDLER_ABORT;
}

static int describe(readstat_metadata_t *m, void *ctx) {
    reader *r = ctx;
    const char *encoding = readstat_get_file_encoding(m);
    if (!readstat_get_file_format_is_64bit(m) ||
        readstat_get_endianness(m) != READSTAT_ENDIAN_LITTLE ||
        readstat_get_compression(m) != READSTAT_COMPRESS_NONE ||
        !encoding || strcmp(encoding, "UTF-8"))
        return fail(r, "Expected uncompressed 64-bit little-endian UTF-8 SAS7BDAT");
    r->rows = readstat_get_row_count(m);
    r->cols = readstat_get_var_count(m);
    if (r->schema || r->rows < 0 || r->cols <= 0 || r->cols > MAX_COLUMNS)
        return fail(r, "Invalid or unsupported table dimensions");
    r->schema = calloc((size_t)r->cols, sizeof(hn_column));
    if (!r->schema) return fail(r, "Cannot allocate schema");
    return READSTAT_HANDLER_OK;
}

static int deliver(reader *r) {
    if (r->consume(r->used, r->cols, r->schema, r->cells, r->user))
        return fail(r, "Batch consumer stopped");
    r->used = 0;
    r->pos = 0;
    return READSTAT_HANDLER_OK;
}

static int define(int j, readstat_variable_t *v, const char *unused, void *ctx) {
    (void)unused;
    reader *r = ctx;
    if (!r->schema || j != r->defined || j >= r->cols)
        return fail(r, "Unexpected variable index");
    hn_column *c = &r->schema[j];
    c->name = readstat_variable_get_name(v);
    c->label = readstat_variable_get_label(v);
    c->format = readstat_variable_get_format(v);
    c->width = readstat_variable_get_storage_width(v);
    c->character = readstat_variable_get_type(v) == READSTAT_TYPE_STRING;
    if (!c->name || !c->width || c->width > 32767 ||
        (!c->character && (readstat_variable_get_type(v) != READSTAT_TYPE_DOUBLE || c->width != 8)))
        return fail(r, "Unsupported column type or width");
    if (c->character) r->string_width += c->width + 1;
    if (++r->defined != r->cols) return READSTAT_HANDLER_OK;
    if (!r->rows) return deliver(r);

    size_t row_bytes = r->string_width + sizeof(hn_cell) * r->cols;
    if (row_bytes > BUDGET) return fail(r, "Row exceeds 16 MiB batch limit");
    int max_rows = (int)(BUDGET / row_bytes);
    if (r->capacity > max_rows) r->capacity = max_rows;
    if (r->capacity > r->rows) r->capacity = r->rows;
    r->cells = calloc((size_t)r->capacity * r->cols, sizeof(hn_cell));
    if (r->string_width) r->strings = malloc(r->string_width * r->capacity);
    if (!r->cells || (r->string_width && !r->strings)) return fail(r, "Cannot allocate batch");
    return READSTAT_HANDLER_OK;
}

static int collect(int row, readstat_variable_t *v, readstat_value_t x, void *ctx) {
    reader *r = ctx;
    if (!r->cells || row != r->row || row >= r->rows ||
        readstat_variable_get_index(v) != r->col)
        return fail(r, "Unexpected cell order");
    hn_cell *out = &r->cells[(size_t)r->used * r->cols + r->col];
    *out = (hn_cell){0};
    if (r->schema[r->col].character) {
        const char *s = readstat_string_value(x);
        if (!s || strlen(s) > r->schema[r->col].width)
            return fail(r, "Invalid character value");
        size_t bytes = strlen(s) + 1;
        out->text = memcpy(r->strings + r->pos, s, bytes);
        r->pos += bytes;
    } else if (readstat_value_is_tagged_missing(x)) {
        out->missing = readstat_value_tag(x);
    } else if (readstat_value_is_system_missing(x)) {
        out->missing = '.';
    } else {
        out->number = readstat_double_value(x);
    }
    if (++r->col < r->cols) return READSTAT_HANDLER_OK;
    r->col = 0;
    r->row++;
    if (++r->used == r->capacity || r->row == r->rows) return deliver(r);
    return READSTAT_HANDLER_OK;
}

const char *hn_read(const char *path, const char *key, size_t len, int batch_rows,
                    hn_consumer consume, void *user) {
    if (!path || !consume || batch_rows <= 0 || (!key && len))
        return "Invalid reader arguments";
    reader r = {.capacity = batch_rows, .consume = consume, .user = user};
    readstat_parser_t *p = readstat_parser_init();
    if (!p) return "Cannot create parser";
    readstat_set_metadata_handler(p, describe);
    readstat_set_variable_handler(p, define);
    readstat_set_value_handler(p, collect);
    readstat_error_t rc = readstat_parse_sas7bdat_with_key(p, path, key, len, &r);
    readstat_parser_free(p);
    if (!rc && (!r.schema || r.defined != r.cols || r.row != r.rows || r.col || r.used))
        r.error = "Incomplete dataset";
    free(r.schema);
    free(r.cells);
    free(r.strings);
    return r.error ? r.error : rc ? readstat_error_message(rc) : NULL;
}
