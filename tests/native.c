#include "output.h"
#include "batches.h"
#include <stdlib.h>
#include <unistd.h>

#define EXPECT(x) do { if (!(x)) { \
    fprintf(stderr, "FAIL at %s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); \
} } while (0)
#define TRY(x) do { readstat_error_t rc_ = (x); if (rc_) return rc_; } while (0)

static const char *names[] = {"visit_id", "site", "amount", "visit_day"};
static const char *labels[] = {"Visit ID", "Site", "Amount", "Visit day"};

typedef struct {
    int rows, emitted, encrypted;
    int meta, columns, cells;
} test_case;

static readstat_error_t visits(readstat_writer_t *w, void *sink, void *context) {
    test_case *t = context;
    readstat_variable_t *v[4];
    TRY(readstat_writer_set_table_name(w, "VISITS"));
    TRY(readstat_writer_set_file_label(w, "Synthetic visits"));
    TRY(readstat_writer_set_file_format_is_64bit(w, 1));
    for (int j = 0; j < 4; j++) {
        v[j] = readstat_add_variable(w, names[j], j == 1 ? READSTAT_TYPE_STRING : READSTAT_TYPE_DOUBLE, 8);
        if (!v[j]) return READSTAT_ERROR_MALLOC;
        readstat_variable_set_label(v[j], labels[j]);
    }
    readstat_variable_set_format(v[3], "DATE9.");
    TRY(readstat_begin_writing_sas7bdat(w, sink, t->rows));
    for (int i = 1; i <= t->emitted; i++) {
        TRY(readstat_begin_row(w));
        TRY(readstat_insert_double_value(w, v[0], i));
        TRY(readstat_insert_string_value(w, v[1], i % 2 ? "A" : "B"));
        if (i == 3) {
            TRY(readstat_insert_missing_value(w, v[2]));
        } else if (i == 7) {
            TRY(readstat_insert_tagged_missing_value(w, v[2], 'A'));
        } else {
            TRY(readstat_insert_double_value(w, v[2], 10*i + 0.25));
        }
        TRY(readstat_insert_double_value(w, v[3], i - 5));
        TRY(readstat_end_row(w));
    }
    return READSTAT_OK;
}

static int metadata(readstat_metadata_t *m, void *context) {
    test_case *t = context;
    EXPECT(++t->meta == 1);
    EXPECT(readstat_get_row_count(m) == t->rows);
    EXPECT(readstat_get_var_count(m) == (t->encrypted ? 2 : 4));
    if (!t->encrypted) {
        EXPECT(readstat_get_file_format_is_64bit(m));
        EXPECT(!strcmp(readstat_get_file_label(m), "Synthetic visits"));
    }
    return READSTAT_HANDLER_OK;
}

static int variable(int j, readstat_variable_t *v, const char *unused, void *context) {
    (void)unused;
    test_case *t = context;
    EXPECT(j == t->columns++);
    EXPECT(readstat_variable_get_type(v) == (j == 1 ? READSTAT_TYPE_STRING : READSTAT_TYPE_DOUBLE));
    if (!t->encrypted) {
        EXPECT(!strcmp(readstat_variable_get_name(v), names[j]));
        EXPECT(!strcmp(readstat_variable_get_label(v), labels[j]));
        EXPECT(readstat_variable_get_storage_width(v) == 8);
        if (j == 3) {
            const char *fmt = readstat_variable_get_format(v);
            EXPECT(fmt && !strcmp(fmt, "DATE9."));
        }
    }
    return READSTAT_HANDLER_OK;
}

static int value(int row, readstat_variable_t *v, readstat_value_t x, void *context) {
    test_case *t = context;
    int j = readstat_variable_get_index(v), i = row + 1;
    EXPECT(row >= 0 && row < t->rows && row * t->columns + j == t->cells++);
    if (j == 1) {
        const char *expected = t->encrypted ? "sample" : i % 2 ? "A" : "B";
        EXPECT(!strcmp(readstat_string_value(x), expected));
    } else if (j == 2 && i == 3) {
        EXPECT(readstat_value_is_system_missing(x));
    } else if (j == 2 && i == 7) {
        EXPECT(readstat_value_is_tagged_missing(x) && readstat_value_tag(x) == 'A');
    } else {
        EXPECT(!readstat_value_is_missing(x, v));
        EXPECT(readstat_double_value(x) == (j == 0 ? i : j == 2 ? i*10+0.25 : i-5));
    }
    return READSTAT_HANDLER_OK;
}

static void check(readstat_parser_t *p, const char *path, int rows, int encrypted,
                  const char *key, readstat_error_t expected) {
    test_case t = {.rows = rows, .encrypted = encrypted};
    readstat_error_t rc = key ? readstat_parse_sas7bdat_with_key(p, path, key, strlen(key), &t)
                              : readstat_parse_sas7bdat(p, path, &t);
    if (rc != expected) fprintf(stderr, "parse returned %d, expected %d\n", rc, expected);
    EXPECT(rc == expected);
    EXPECT(t.meta == (rc == READSTAT_OK));
    EXPECT(t.columns == (rc ? 0 : encrypted ? 2 : 4));
    EXPECT(t.cells == t.columns * rows);
}

static ssize_t fail_sink(const void *data, size_t n, void *ctx) {
    (void)data;
    return *(int *)ctx ? -1 : (ssize_t)n - 1;
}

static int check_batch(int rows, int cols, const hn_column *schema, const hn_cell *data, void *user) {
    int *seen = user;
    EXPECT(cols == 4 && rows >= 0 && rows <= 7);
    EXPECT(!strcmp(schema[1].name, "site") && schema[1].character);
    EXPECT(!strcmp(schema[3].format, "DATE9."));
    for (int i = 0; i < rows; i++) {
        int id = ++*seen;
        EXPECT(data[4*i].number == id);
        EXPECT(!strcmp(data[4*i+1].text, id % 2 ? "A" : "B"));
        EXPECT(data[4*i+2].missing == (id == 3 ? '.' : id == 7 ? 'A' : 0));
        EXPECT(data[4*i+3].number == id-5);
    }
    return 0;
}

int main(int argc, char **argv) {
    EXPECT(argc == 2);
    readstat_parser_t *p = readstat_parser_init();
    EXPECT(p);
    readstat_set_metadata_handler(p, metadata);
    readstat_set_variable_handler(p, variable);
    readstat_set_value_handler(p, value);
    const int counts[] = {0, 1, 9, 5000};
    char path[4096];
    int cleanup_failed;
    for (int k = 0; k < 4; k++) {
        int n = counts[k];
        test_case t = {.rows = n, .emitted = n};
        EXPECT(snprintf(path, sizeof(path), "%s/visits%d.sas7bdat", argv[1], n) < (int)sizeof(path));
        EXPECT(hn_write_new(path, visits, &t, &cleanup_failed) == READSTAT_OK);
        EXPECT(!cleanup_failed);
        test_case other = {.rows = n+1, .emitted = n+1};
        EXPECT(hn_write_new(path, visits, &other, &cleanup_failed) == READSTAT_ERROR_WRITE);
        EXPECT(!cleanup_failed);
        check(p, path, n, 0, NULL, READSTAT_OK);
        int seen = 0;
        EXPECT(!hn_read(path, NULL, 0, 7, check_batch, &seen));
        EXPECT(seen == n);
        printf("PASS ordinary %d rows, schema, values and no overwrite\n", n);
    }
    snprintf(path, sizeof(path), "%s/incomplete.sas7bdat", argv[1]);
    for (int i = 0; i <= 2; i += 2) {
        test_case t = {.rows = 1, .emitted = i};
        EXPECT(hn_write_new(path, visits, &t, &cleanup_failed) == READSTAT_ERROR_ROW_COUNT_MISMATCH);
        EXPECT(!cleanup_failed);
        EXPECT(access(path, F_OK) != 0);
    }
    for (int i = 0; i < 2; i++) {
        readstat_writer_t *w = readstat_writer_init();
        EXPECT(w && !readstat_set_data_writer(w, fail_sink));
        test_case t = {.rows = 1, .emitted = 1};
        EXPECT(visits(w, &i, &t) == READSTAT_ERROR_WRITE);
        readstat_writer_free(w);
    }
    puts("PASS short and failed writes, too few and too many rows");
    for (int i = 0; i < 2; i++) {
        const char *fixture = i ? "tests/fixtures/sample_aes2.sas7bdat" : "tests/fixtures/sample_aes.sas7bdat";
        int n = i ? 1100 : 3;
#if HAVE_SAS7BDAT_CRYPTO
        check(p, fixture, n, 1, "Example key 42", READSTAT_OK);
        check(p, fixture, n, 1, NULL, READSTAT_ERROR_ENCRYPTION_KEY_REQUIRED);
        check(p, fixture, n, 1, "incorrect", READSTAT_ERROR_DECRYPTION);
        check(p, fixture, n, 1, "Example key 42", READSTAT_OK);
#else
        check(p, fixture, n, 1, NULL, READSTAT_ERROR_UNSUPPORTED_ENCRYPTION);
        check(p, fixture, n, 1, "Example key 42", READSTAT_ERROR_UNSUPPORTED_ENCRYPTION);
#endif
    }
    readstat_parser_free(p);
    printf("PASS AES and AES2 (OpenSSL enabled = %d)\nFixtures: %s\n", HAVE_SAS7BDAT_CRYPTO, argv[1]);
    return 0;
}
