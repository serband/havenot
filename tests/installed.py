"""Run outside the source import path against a wheel installed by pip."""
from pathlib import Path
import shutil
import tempfile
import sys

import havenot

assert not {"pandas", "polars"}.intersection(sys.modules)
root = Path(__file__).parent / "fixtures"
for backend in sys.argv[1:] or ["pandas", "polars"]:
    with tempfile.TemporaryDirectory() as tmp:
        for kind, n in [("aes", 3), ("aes2", 1100)]:
            copy = Path(tmp) / "données.sas7bdat"
            shutil.copyfile(root / f"sample_{kind}.sas7bdat", copy)
            for wrong in [None, "wrong key"]:
                batches = []
                try:
                    havenot.read_sas_batches(copy, batches.append, key=wrong, output=backend)
                except ValueError as exc:
                    assert not batches and "wrong key" not in str(exc)
                else:
                    raise AssertionError("missing or wrong key accepted")
            key = "Example key 42"  # Public synthetic fixture only
            df = havenot.read_sas(copy, key=key, output=backend)
            assert df.shape == (n, 2)
            assert list(df["id"]) == list(range(1, n+1))
            assert list(df["code"]) == ["sample"] * n
            batches = []
            havenot.read_sas_batches(copy, batches.append, key=key, output=backend, batch_rows=500)
            assert [len(b) for b in batches] == ([3] if n == 3 else [500, 500, 100])
    print("PASS installed wheel", backend, "AES and AES2")
