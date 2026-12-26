#define R_NO_REMAP
#include <Rinternals.h>
#include <limits.h>
#include "output.h"

typedef struct {
    const char *name;
    const double *numbers;
    const int *integers;
    const SEXP *strings;
    int character;
    size_t width;
    readstat_variable_t *variable;
} field;

typedef struct {
    int rows, cols;
    field *fields;
} frame;

#define CHECK(call) do { readstat_error_t status = (call); if (status) return status; } while (0)

// No R allocations, evaluation or long jumps while the output file is open.
static readstat_error_t emit(readstat_writer_t *w, void *sink, void *context) {
    frame *f = context;
    CHECK(readstat_writer_set_file_format_is_64bit(w, 1));
    for (int j = 0; j < f->cols; j++) {
        field *v = f->fields + j;
        readstat_type_t type = v->character ? READSTAT_TYPE_STRING : READSTAT_TYPE_DOUBLE;
        v->variable = readstat_add_variable(w, v->name, type, v->width);
        if (!v->variable) return READSTAT_ERROR_MALLOC;
    }
    CHECK(readstat_begin_writing_sas7bdat(w, sink, f->rows));
    for (int i = 0; i < f->rows; i++) {
        CHECK(readstat_begin_row(w));
        for (int j = 0; j < f->cols; j++) {
            field *v = f->fields + j;
            if (v->character) {
                CHECK(readstat_insert_string_value(w, v->variable, CHAR(v->strings[i])));
            } else if (v->integers ? v->integers[i] == NA_INTEGER : ISNA(v->numbers[i])) {
                CHECK(readstat_insert_missing_value(w, v->variable));
            } else {
                double x = v->integers ? (double)v->integers[i] : v->numbers[i];
                CHECK(readstat_insert_double_value(w, v->variable, x));
            }
        }
        CHECK(readstat_end_row(w));
    }
    return READSTAT_OK;
}

SEXP write_table(SEXP data, SEXP path) {
    if (TYPEOF(data) != VECSXP || !XLENGTH(data) || XLENGTH(data) > 32767 ||
        TYPEOF(path) != STRSXP || XLENGTH(path) != 1 || STRING_ELT(path, 0) == NA_STRING)
        Rf_error("Invalid table or path");
    SEXP names = Rf_getAttrib(data, R_NamesSymbol);
    if (TYPEOF(names) != STRSXP || XLENGTH(names) != XLENGTH(data))
        Rf_error("Expected column names");
    R_xlen_t rows = XLENGTH(VECTOR_ELT(data, 0));
    if (rows > INT_MAX) Rf_error("Too many rows");
    frame f = {.rows = (int)rows, .cols = (int)XLENGTH(data)};
    f.fields = (field *)R_alloc(f.cols, sizeof(field));
    for (int j = 0; j < f.cols; j++) {
        SEXP x = VECTOR_ELT(data, j);
        if (XLENGTH(x) != rows) Rf_error("Unequal column lengths");
        field *v = f.fields + j;
        *v = (field){.name = CHAR(STRING_ELT(names, j)), .width = 8};
        if (TYPEOF(x) == INTSXP) {
            v->integers = INTEGER_RO(x);
        } else if (TYPEOF(x) == REALSXP) {
            v->numbers = REAL_RO(x);
            for (int i = 0; i < f.rows; i++) {
                double d = v->numbers[i];
                if (!R_FINITE(d) && memcmp(&d, &NA_REAL, sizeof(double)) != 0)
                    Rf_error("NaN, infinity and tagged NA are unsupported in column %d", j+1);
            }
        } else if (TYPEOF(x) == STRSXP) {
            // Materialise ALTREP before borrowing UTF-8 CHARSXP bytes.
            v->character = 1;
            v->strings = STRING_PTR_RO(x);
            v->width = 1;
            for (int i = 0; i < f.rows; i++) {
                if (v->strings[i] == NA_STRING) Rf_error("Unsupported character NA");
                size_t n = strlen(CHAR(v->strings[i]));
                if (n > 32767) Rf_error("Character width exceeds 32767 bytes");
                if (n > v->width) v->width = n;
            }
        } else {
            Rf_error("Unsupported column type");
        }
    }
    int cleanup_failed;
    readstat_error_t status = hn_write_new(Rf_translateCharUTF8(STRING_ELT(path, 0)), emit, &f, &cleanup_failed);
    if (cleanup_failed) Rf_warning("Could not remove an output temporary file");
    if (status) Rf_error("SAS7BDAT write failed: %s", readstat_error_message(status));
    return R_NilValue;
}
