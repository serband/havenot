#define R_NO_REMAP
#include <Rinternals.h>
#include <R_ext/Rdynload.h>
#include <R_ext/Visibility.h>
#include "output.h"
#include "batches.h"
#include <setjmp.h>

typedef struct {
    SEXP callback, continuation;
    jmp_buf resume;
    int interrupted;
} r_consumer;

typedef struct {
    SEXP callback;
    const hn_column *schema;
    const hn_cell *cells;
    int rows, cols;
} invocation;

static SEXP to_r(void *context) {
    invocation *b = context;
    SEXP data = PROTECT(Rf_allocVector(VECSXP, b->cols));
    SEXP names = PROTECT(Rf_allocVector(STRSXP, b->cols));
    int tagged = 0;
    for (int j = 0; j < b->cols; j++) {
        const hn_column *col = &b->schema[j];
        SET_STRING_ELT(names, j, Rf_mkCharCE(col->name, CE_UTF8));
        SEXP values = PROTECT(Rf_allocVector(col->character ? STRSXP : REALSXP, b->rows));
        for (int i = 0; i < b->rows; i++) {
            const hn_cell *x = &b->cells[(size_t)i * b->cols + j];
            if (col->character) {
                SET_STRING_ELT(values, i, Rf_mkCharCE(x->text, CE_UTF8));
            } else {
                REAL(values)[i] = x->missing ? NA_REAL : x->number;
                if (x->missing && x->missing != '.') tagged = 1;
            }
        }
        SET_VECTOR_ELT(data, j, values);
        UNPROTECT(1);
    }
    Rf_setAttrib(data, R_NamesSymbol, names);
    SEXP special = PROTECT(Rf_ScalarLogical(tagged));
    SEXP call = PROTECT(Rf_lang3(b->callback, data, special));
    Rf_eval(call, R_GlobalEnv);
    UNPROTECT(4);
    return R_NilValue;
}

// Return through ReadStat's normal abort/cleanup path first. Resume the
// original R error or interrupt once no native parser resources remain.
static void unwind(void *user, Rboolean jump) {
    r_consumer *r = user;
    if (jump) {
        r->interrupted = 1;
        longjmp(r->resume, 1);
    }
}

static int receive(int rows, int cols, const hn_column *schema, const hn_cell *cells, void *user) {
    r_consumer *r = user;
    invocation b = {.callback = r->callback, .schema = schema, .cells = cells, .rows = rows, .cols = cols};
    if (setjmp(r->resume)) return 1;
    R_UnwindProtect(to_r, &b, unwind, r, r->continuation);
    return 0;
}

static SEXP read_batches(SEXP path, SEXP key, SEXP size, SEXP callback) {
    if (!Rf_isString(path) || XLENGTH(path) != 1 || STRING_ELT(path, 0) == NA_STRING ||
        !Rf_isFunction(callback) || TYPEOF(size) != INTSXP || XLENGTH(size) != 1 ||
        INTEGER(size)[0] < 1 || (key != R_NilValue && TYPEOF(key) != RAWSXP))
        Rf_error("Invalid arguments to havenot reader");
    const char *secret = key == R_NilValue ? NULL : (const char *)RAW(key);
    size_t len = key == R_NilValue ? 0 : (size_t)XLENGTH(key);
    r_consumer r = {.callback = callback, .continuation = PROTECT(R_MakeUnwindCont())};
    const char *file = Rf_translateCharUTF8(STRING_ELT(path, 0));
    const char *message = hn_read(file, secret, len, INTEGER(size)[0], receive, &r);
    if (r.interrupted) R_ContinueUnwind(r.continuation);
    UNPROTECT(1);
    return message ? Rf_mkString(message) : R_NilValue;
}

SEXP write_table(SEXP data, SEXP path);

// R's registration API requires a cast to the generic DL_FUNC signature.
static const R_CallMethodDef methods[] = {
    {"read_batches", (DL_FUNC)&read_batches, 4},
    {"write_table", (DL_FUNC)&write_table, 2},
    {NULL, NULL, 0}
};

#ifdef _WIN32
__declspec(dllexport)
#endif
void attribute_visible R_init_havenot(DllInfo *dll) {
    R_registerRoutines(dll, NULL, methods, NULL, NULL);
    R_useDynamicSymbols(dll, FALSE);
    R_forceSymbols(dll, TRUE);
}
