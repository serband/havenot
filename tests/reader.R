library(havenot)
args <- commandArgs(trailingOnly = TRUE)
crypto <- args[[2]] == "1"
for (mode in c("aes", "aes2")) {
  path <- paste0("tests/fixtures/sample_", mode, ".sas7bdat")
  n <- if (mode == "aes") 3L else 1100L
  for (key in list(NULL, "wrong key", "Example key 42")) {
    batches <- list()
    error <- tryCatch(read_sas7bdat_batches(path, function(x) {
      batches[[length(batches) + 1L]] <<- x
    }, key = key, batch_rows = 7), error = identity)
    if (crypto && identical(key, "Example key 42")) {
      stopifnot(is.null(error), all(vapply(batches, nrow, integer(1)) <= 7L))
      data <- do.call(rbind, batches)
      stopifnot(nrow(data) == n, all(data$id == seq_len(n)), all(data$code == "sample"))
      stopifnot(identical(read_sas7bdat(path, key), data))
    } else {
      stopifnot(inherits(error, "error"), !length(batches))
      if (!is.null(key)) stopifnot(!grepl(key, conditionMessage(error), fixed = TRUE))
    }
  }
}
path <- file.path(args[[1]], "visits9.sas7bdat")
warnings_seen <- 0L
batches <- list()
withCallingHandlers(read_sas7bdat_batches(path, function(x) {
  batches[[length(batches) + 1L]] <<- x
}, batch_rows = 2L), warning = function(w) {
  stopifnot(grepl("special missing", conditionMessage(w)))
  warnings_seen <<- warnings_seen + 1L
  invokeRestart("muffleWarning")
})
data <- do.call(rbind, batches)
stopifnot(warnings_seen == 1L, length(batches) == 5L,
          sum(data$amount, na.rm = TRUE) == 351.75, all(data$visit_day == -4:4),
          identical(which(is.na(data$amount)), c(3L, 7L)))
err <- tryCatch(read_sas7bdat_batches(path, function(x) stop("cancel"), batch_rows = 1L),
                error = identity)
stopifnot(identical(conditionMessage(err), "cancel"))
empty <- read_sas7bdat(file.path(args[[1]], "visits0.sas7bdat"))
stopifnot(inherits(empty, "tbl_df"), nrow(empty) == 0L,
          identical(names(empty), c("visit_id", "site", "amount", "visit_day")))
cat("PASS R tibble batches, keys, values, missing codes, callback abort and empty schema\n")
