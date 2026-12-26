# havenot

*For people who have encrypted SAS files and the key, but haven’t got SAS.*

**havenot reads encrypted `.sas7bdat` files directly into R and Python.**
Supply the AES or AES2 key and get an R tibble, a pandas DataFrame or a
Polars DataFrame. Everything runs locally, with no SAS installation or
temporary plaintext file. Ordinary, unencrypted files work too.

## Why havenot?

> “Have you tried `haven`?”\
> “I have.”\
> “And have you got a data frame?”\
> “I have not.”

In R you try `haven::read_sas()`. In Python you try `pandas.read_sas()`.
Eventually you do something drastic and read the documentation.

*Where do I put the key?*

In havenot, it goes in `key=`.

## Python

Install from [PyPI](https://pypi.org/project/havenot/) with Python 3.10 or later.

```sh
python -m pip install "havenot[pandas]"
# Or choose "havenot[polars]" or "havenot[all]" for both.
```

Prebuilt wheels are available for 64-bit x86 Windows and Linux (glibc 2.26
or later). Building from source, including on macOS, requires a C compiler,
CMake and the OpenSSL 3 development files.

```python
from getpass import getpass
import havenot

key = getpass("Dataset key: ")
data = havenot.read_sas("visits.sas7bdat", key=key, output="pandas")
print(data.shape)

# Use a callback to avoid collecting a complete frame
havenot.read_sas_batches("visits.sas7bdat", lambda batch: print(len(batch)),
                         key=key, output="polars", batch_rows=32768)
```

Choose the matching extra for the backend in use. The plain package reuses
an existing pandas or Polars installation. Omit `key` for ordinary files.

## R

Install from GitHub in R 4.5 or later. The default branch is an R package.
The original `v0.1.0` tag predates this layout.

```r
install.packages("remotes")  # once
remotes::install_github("serband/havenot")
```

This compiles the package locally. Windows needs the Rtools version matching
your R installation. On Ubuntu, install `build-essential` and `libssl-dev`
(OpenSSL 3). On macOS, install the Xcode Command Line Tools and OpenSSL 3
(e.g. `brew install openssl@3`). The installer handles the R dependency
`tibble`.

```r
library(havenot)

# Supply key from an approved secret store in your session
visits <- read_sas7bdat("visits.sas7bdat", key = key)
read_sas7bdat_batches("visits.sas7bdat", function(x) print(nrow(x)), key = key)
```

These functions coexist with `haven::read_sas()`. The optional R function
`write_sas7bdat(data, path)` always writes **unencrypted** output to a new file.
It accepts plain integer, double and character columns. It rejects encryption
arguments, unsupported classes, ambiguous character values and existing files.

## Compatibility and safety

- Standalone uncompressed, 64-bit little-endian UTF-8 datasets with eight-byte
  numeric fields. Supports ordinary, AES and AES2 inputs. Additional dataset
  passwords, metadata-bound libraries and compressed files are unsupported.
- Dates and times stay numeric. Special numeric missing codes become NA or
  null with a warning. Labels, formats and missing tags are not preserved in
  frames. Do not use this release for lossless editing.
- The native batch buffers hold at most 16 MiB of cells and strings. Parser
  allocations and returned frames are additional. The encrypted reader scans
  page headers first. A late error may occur after earlier batches.
- Use authorised, trusted files. Structural validation cannot establish
  authenticity. Handle decrypted frames as sensitive data. Never put real keys
  or private data in scripts, issue reports, tests or command lines.

## Verification

The project includes only invented examples. The two encrypted test files
use the public example key `Example key 42`. For example, from this checkout
run `havenot::read_sas7bdat("tests/fixtures/sample_aes2.sas7bdat", key = "Example key 42")`
in R. Expect 1,100 observations and two columns.

On macOS or Linux, run `make test`, `make check-r` and `make check-python`
with the development dependencies installed. See the
[SAS 9.4 comparison results](docs/sas94-ordinary.md) for the four ordinary
C writer fixtures and [source inventory](vendor/readstat/ORIGIN.md) for
provenance. The ordinary writer results do not cover encrypted writing.

## Licence and attribution

havenot uses a modified subset of Evan Miller’s ReadStat.

MIT. See [LICENSE](LICENSE.md), [NOTICE](inst/NOTICE), [ReadStat's licence](inst/ReadStat-LICENSE)
and [OpenSSL's licence](inst/OpenSSL-LICENSE). Development used AI coding
assistants. This project is independent of SAS Institute, ReadStat and haven.
