"""Read SAS7BDAT datasets locally with a caller-supplied key."""
import ctypes as ct
import os
from pathlib import Path
import warnings
import sys

__all__ = ["read_sas", "read_sas_batches"]


class _Column(ct.Structure):
    _fields_ = [("name", ct.c_char_p), ("label", ct.c_char_p),
                ("format", ct.c_char_p), ("width", ct.c_size_t), ("character", ct.c_int)]


class _Cell(ct.Structure):
    _fields_ = [("number", ct.c_double), ("text", ct.c_char_p), ("missing", ct.c_char)]


_Callback = ct.CFUNCTYPE(ct.c_int, ct.c_int, ct.c_int, ct.POINTER(_Column),
                         ct.POINTER(_Cell), ct.c_void_p)
_suffix = {"win32": ".dll", "darwin": ".dylib"}.get(sys.platform, ".so")
_library = Path(__file__).resolve().with_name("_havenot" + _suffix)
if _library.is_file():
    _lib = ct.CDLL(str(_library))
elif os.environ.get("HAVENOT_LIB") and (Path(__file__).resolve().parent.parent / "README.md").is_file():
    # Source checkout only. Built wheels always load their own native library.
    _lib = ct.CDLL(os.environ["HAVENOT_LIB"])
else:
    raise ImportError("havenot native library missing. Install a wheel for this platform.")
_lib.hn_read.argtypes = [ct.c_char_p, ct.c_char_p, ct.c_size_t, ct.c_int, _Callback, ct.c_void_p]
_lib.hn_read.restype = ct.c_char_p


def read_sas_batches(path, callback, *, key=None, output="pandas", batch_rows=32768):
    """Call callback(frame) for each batch. Dates stay numeric and missing tags become null."""
    if isinstance(batch_rows, bool) or not isinstance(batch_rows, int) or not 0 < batch_rows <= 2**31-1:
        raise ValueError("batch_rows must be a positive 32-bit integer")
    if not callable(callback):
        raise TypeError("callback must be callable")
    if key is not None and not isinstance(key, (str, bytes)):
        raise TypeError("key must be str or bytes")
    key = key.encode() if isinstance(key, str) else key
    path = os.fsencode(path)
    if b"\0" in path:
        raise ValueError("path contains NUL")
    if output == "pandas":
        try:
            import pandas as pd
        except ModuleNotFoundError as exc:
            if exc.name != "pandas":
                raise
            raise ImportError("Install havenot[pandas] or select output='polars'") from exc
    elif output == "polars":
        try:
            import polars as pl
        except ModuleNotFoundError as exc:
            if exc.name != "polars":
                raise
            raise ImportError("Install havenot[polars] or select output='pandas'") from exc
    else:
        raise ValueError("output must be pandas or polars")

    error = None
    warned = False

    @_Callback
    def receive(rows, cols, schema, cells, _):
        nonlocal error, warned
        try:
            data = {}
            for j in range(cols):
                col = schema[j]
                name = col.name.decode()
                if name in data:
                    raise ValueError("duplicate SAS column name")
                values = []
                for i in range(rows):
                    x = cells[i*cols + j]
                    if x.missing != b"\0":
                        if x.missing != b"." and not warned:
                            warnings.warn("SAS special missing codes converted to null", stacklevel=2)
                            warned = True
                        values.append(None)
                    else:
                        values.append(x.text.decode() if col.character else x.number)
                if output == "pandas":
                    data[name] = pd.Series(values, dtype="string" if col.character else "float64")
                else:
                    data[name] = pl.Series(name, values, dtype=pl.String if col.character else pl.Float64)
            callback(pd.DataFrame(data) if output == "pandas" else pl.DataFrame(data))
            return 0
        except BaseException as exc:
            # Exceptions cannot unwind through ctypes. Re-raise after C cleanup.
            error = exc
            return 1

    message = _lib.hn_read(path, key, len(key or b""), batch_rows, receive, None)
    if error is not None:
        raise error
    if message:
        raise ValueError(message.decode())


def read_sas(path, *, key=None, output="pandas"):
    """Materialise one complete frame. Use read_sas_batches for larger files."""
    frames = []
    read_sas_batches(path, frames.append, key=key, output=output)
    if len(frames) == 1:
        return frames[0]
    if output == "pandas":
        import pandas as pd
        return pd.concat(frames, ignore_index=True)
    import polars as pl
    return pl.concat(frames)
