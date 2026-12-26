# havenot

*For people who have encrypted SAS files and the key, but haven’t got SAS.*

**havenot reads encrypted `.sas7bdat` files directly into pandas or Polars.**
Supply the AES or AES2 key and get a DataFrame. Everything runs locally,
with no SAS installation or temporary plaintext file.

If you’ve searched the `pandas.read_sas()` documentation for “key” three
times and started wondering whether it’s called “password”, welcome.
Here it’s `key=`.

```sh
python -m pip install "havenot[pandas]"
# Or choose "havenot[polars]" or "havenot[all]".
```

```python
from getpass import getpass
import havenot

key = getpass("Dataset key: ")
df = havenot.read_sas("sample.sas7bdat", key=key, output="pandas")
print(df.shape)
```

Omit `key` for an ordinary file. Use `output="polars"` for a Polars frame.
The bare installation lets you reuse an existing pandas or Polars installation.
Use `read_sas_batches(path, callback, key=key, batch_rows=32768)` to receive
a frame at a time. Callback return values are discarded. A late read error can
follow earlier batches. Wait for successful completion before committing output.

## Scope

Supports standalone uncompressed 64-bit little-endian UTF-8 files with
eight-byte numeric fields. SAS date and time values remain numeric. Special
numeric missing codes convert to null with a warning. Frame results omit
labels and formats. Additional dataset passwords are unsupported. Structural
validation does not authenticate input. Use files from trusted sources and
keep credentials out of scripts and logs.

This is an early reader release. Test against an independent reference before
relying on converted data. Source builds require CMake, a C compiler and the
OpenSSL 3 development files. Includes modified ReadStat code under MIT.
