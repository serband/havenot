args <- commandArgs(trailingOnly = TRUE)
if (!length(find.package("haven", quiet = TRUE))) {
  cat("SKIP optional coexistence check because haven is unavailable\n")
  quit(status = 0)
}
if (Sys.getenv("HN_FIRST") == "1") library(havenot)
library(haven)
original <- read_sas
library(havenot)
stopifnot(identical(read_sas, original), identical(read_sas, haven::read_sas),
          identical(write_sas, haven::write_sas),
          !length(intersect(getNamespaceExports("havenot"), getNamespaceExports("haven"))))
file <- file.path(args[[1]], "visits9.sas7bdat")
x <- haven::read_sas(file)
y <- suppressWarnings(havenot::read_sas7bdat(file))
stopifnot(identical(x$visit_id, y$visit_id) || all(x$visit_id == y$visit_id),
          nrow(y) == 9L, haven::is_tagged_na(x$amount[7]))
out <- tempfile(fileext = ".sas7bdat")
stopifnot(inherits(try(write_sas7bdat(data.frame(a = haven::tagged_na("a")), out),
                       silent = TRUE), "try-error"), !file.exists(out))
write_sas7bdat(data.frame(id = 1:3, site = c("A", "B", "C")), out)
stopifnot(identical(as.character(haven::read_sas(out)$site), c("A", "B", "C")))
unlink(out)
cat("PASS coexistence and cross-read with haven", as.character(packageVersion("haven")), "\n")
