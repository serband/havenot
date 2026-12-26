\name{read_sas7bdat}
\alias{read_sas7bdat}
\alias{read_sas7bdat_batches}
\alias{write_sas7bdat}
\title{Read SAS7BDAT files and write ordinary datasets}
\description{
Read standalone, uncompressed 64-bit little-endian UTF-8 SAS7BDAT files.
The default build supports AES and AES2 input with a supplied key.
Write a new ordinary, unencrypted dataset from a data frame.
}
\usage{
read_sas7bdat(path, key = NULL)

read_sas7bdat_batches(path, callback, key = NULL, batch_rows = 32768L)

write_sas7bdat(data, path)
}
\arguments{
\item{path}{A local file name. Output must end in \code{.sas7bdat} and must not exist.}
\item{key}{A single string for a protected input. Pass it at runtime.}
\item{callback}{A function accepting one tibble. Its return value is discarded.
An error stops the reader. Empty datasets give one zero-row batch.}
\item{batch_rows}{Positive integer upper bound on rows per batch. The native
reader may use smaller batches to limit buffer size.}
\item{data}{Data frame with plain integer, double and character columns,
and distinct ASCII SAS variable names of up to 32 bytes.}
}
\details{
Dates are read as raw numbers. SAS missing codes become \code{NA}, with a
warning for special missing codes. Labels and formats are not carried over.
Full reads collect all batches. Use the callback to process large files.
The writer uses double precision numbers and fixed-width UTF-8 strings.
It rejects character NA values, trailing blanks, tagged NA values, NaN,
infinite values and classed columns. Output contains no encryption.
}
\value{
\code{read_sas7bdat} returns a tibble. The batch reader invisibly returns
\code{NULL}. The writer invisibly returns the expanded output path.
}
\examples{
path <- tempfile(fileext = ".sas7bdat")
write_sas7bdat(data.frame(id = 1:3, site = c("A", "B", "A")), path)
read_sas7bdat(path)
read_sas7bdat_batches(path, function(x) print(nrow(x)), batch_rows = 2L)
unlink(path)
}
