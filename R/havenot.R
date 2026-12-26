.check_path <- function(path) {
  if (!is.character(path) || length(path) != 1L || is.na(path) || !nzchar(path))
    stop("path must be one non-empty file name", call. = FALSE)
  path.expand(path)
}

read_sas7bdat_batches <- function(path, callback, key = NULL, batch_rows = 32768L) {
  path <- .check_path(path)
  stopifnot(is.function(callback), is.numeric(batch_rows), length(batch_rows) == 1L,
            is.finite(batch_rows), batch_rows >= 1, batch_rows <= .Machine$integer.max,
            batch_rows == floor(batch_rows))
  if (!is.null(key)) {
    if (!is.character(key) || length(key) != 1L || is.na(key))
      stop("key must be one non-missing string")
    key <- charToRaw(enc2utf8(key))
  }
  warned <- FALSE
  receive <- function(data, tagged) {
    if (tagged && !warned) {
      warned <<- TRUE
      warning("SAS special missing codes converted to NA", call. = FALSE)
    }
    callback(tibble::as_tibble(data, .name_repair = "check_unique"))
    invisible(NULL)
  }
  message <- .Call(C_read_batches, path, key, as.integer(batch_rows), receive)
  if (!is.null(message)) stop(message, call. = FALSE)
  invisible(NULL)
}

read_sas7bdat <- function(path, key = NULL) {
  frames <- list()
  read_sas7bdat_batches(path, function(batch) {
    frames[[length(frames) + 1L]] <<- batch
  }, key = key)
  if (length(frames) == 1L) return(frames[[1L]])
  tibble::as_tibble(do.call(rbind, frames))
}

# Ordinary files only. Never accept a key or silently ignore extra arguments.
write_sas7bdat <- function(data, path) {
  path <- .check_path(path)
  if (!is.data.frame(data) || !ncol(data) || ncol(data) > 32767L)
    stop("Expected a data frame with 1 to 32767 columns", call. = FALSE)
  if (file.exists(path)) stop("Destination already exists", call. = FALSE)
  if (!grepl("[.]sas7bdat$", path, ignore.case = TRUE))
    stop("Expected a .sas7bdat destination", call. = FALSE)
  nm <- names(data)
  reserved <- c("_N_", "_ERROR_", "_NUMERIC_", "_CHARACTER_", "_ALL_")
  if (is.null(nm) || anyNA(nm) ||
      any(!grepl("^[a-zA-Z_][a-zA-Z0-9_]{0,31}\\z", nm, perl = TRUE)) ||
      anyDuplicated(toupper(nm)) || any(toupper(nm) %in% reserved))
    stop("Expected unique, non-reserved SAS names of at most 32 ASCII bytes", call. = FALSE)

  cols <- lapply(data, function(x) {
    if (is.object(x) || !is.null(dim(x)) || !typeof(x) %in% c("double", "integer", "character"))
      stop("Use plain numeric, integer or character columns", call. = FALSE)
    if (is.character(x)) {
      if (anyNA(x) || any(endsWith(x, " ")))
        stop("Character NA and trailing blanks cannot round-trip through SAS", call. = FALSE)
      x <- enc2utf8(x)
      if (!all(validUTF8(x))) stop("Invalid UTF-8 character data", call. = FALSE)
    }
    x
  })
  .Call(C_write_table, cols, path)
  invisible(path)
}
