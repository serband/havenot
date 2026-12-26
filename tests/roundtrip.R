library(havenot)
stopifnot(setequal(getNamespaceExports("havenot"),
                   c("read_sas7bdat", "read_sas7bdat_batches", "write_sas7bdat")))
fails <- function(expr) inherits(try(force(expr), silent = TRUE), "try-error")
path <- tempfile(fileext = ".sas7bdat")
d <- data.frame(id = c(1L, NA_integer_, 3L), site = c("A", "", "\u00e9"),
                amount = c(1.25, -2, NA_real_))
stopifnot(identical(write_sas7bdat(d, path), path))
check <- function() {
  x <- read_sas7bdat(path)
  stopifnot(inherits(x, "tbl_df"), identical(names(x), names(d)),
            identical(x$id, as.double(d$id)), identical(x$site, d$site),
            identical(x$amount, d$amount))
}
check()
stopifnot(fails(write_sas7bdat(d[1, ], path)))
check()
unlink(path)
write_sas7bdat(d[0, ], path)
stopifnot(identical(dim(read_sas7bdat(path)), c(0L, 3L)))
unlink(path)
for (x in list(NA_character_, "trailing ", Inf, NaN, factor("a"), Sys.Date(), TRUE)) {
  stopifnot(fails(write_sas7bdat(data.frame(a = x), path)), !file.exists(path))
}
stopifnot(fails(write_sas7bdat(d, path, key = "invalid")),
          fails(write_sas7bdat(d, path, encryption = "AES2")),
          fails(write_sas7bdat(data.frame(a = 1, A = 2), path)), !file.exists(path))
if (Sys.getenv("CRYPTO", "1") == "1") {
  for (name in c("sample_aes.sas7bdat", "sample_aes2.sas7bdat")) {
    path <- file.path("fixtures", name)
    stopifnot(fails(read_sas7bdat(path)), fails(read_sas7bdat(path, key = "wrong")))
    x <- read_sas7bdat(path, key = "Example key 42")
    n <- if (name == "sample_aes.sas7bdat") 3L else 1100L
    stopifnot(nrow(x) == n, all(x$id == seq_len(n)), all(x$code == "sample"))
  }
}
