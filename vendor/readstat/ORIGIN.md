# ReadStat source inventory

The bundled C subset derives from [ReadStat](https://github.com/WizardMac/ReadStat)
revision `392c1530729049f557c24e6d7873ca511b0981f3`. Keep the original
[MIT licence](../../inst/ReadStat-LICENSE) with the code. Only the SAS7BDAT build dependencies
are included. OpenSSL is linked separately when `CRYPTO=1`.

## Local changes present before havenot

Paths below refer to the upstream source tree. Its `src/` directory lives in
`src/readstat/` here.

The supplied-key reader adds `src/sas/readstat_sas7bdat_crypto.c`
and updates `src/readstat.h`, `src/readstat_error.c`, `src/sas/readstat_sas.c`,
`src/sas/readstat_sas.h` and `src/sas/readstat_sas7bdat_read.c`.
The pinned upstream revision alone does not contain these changes.

The two files under `tests/fixtures` are synthetic OpenSAS outputs from
revision `237794b4`. The AES sample contains three rows and AES2 contains
1,100. In each file id is the consecutive row number and code is "sample".
The example key in the tests is specific to these disposable fixtures.

## Changes in havenot

- `src/readstat_writer.c` checks the signed result of the output callback
  before converting to size_t. Any result other than the exact requested
  length is a write failure.
- `src/sas/readstat_sas7bdat_read.c` checks the count and width fields before
  narrowing them to the integer types used by the parser and callbacks.
- `src/sas/readstat_sas7bdat_write.c` spells out both fixed eight-byte header
  fields without an implicit C string terminator.

From the repository root, run `shasum -a 256 -c vendor/readstat/SHA256SUMS`
to check the snapshot including the two test fixtures. Review these deltas
when updating upstream. Regenerate the inventory only after reviewing changes.
- The optional HN_UTF8_ONLY build flag in readstat_iconv.h,
  readstat_convert.c and readstat_sas7bdat_read.c rejects requests for
  transcoding in Python wheels. No external iconv package is needed there.
