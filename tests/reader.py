from pathlib import Path
import sys
import warnings

import pandas as pd
import havenot

files = Path(sys.argv[1])
crypto = sys.argv[2] == "1"


def check_pandas():
    """Exercise pandas' own SAS parser independently of ReadStat."""
    for n in (0, 1, 9, 5000):
        df = pd.read_sas(files / f"visits{n}.sas7bdat", encoding="utf-8")
        assert df.columns.tolist() == ["visit_id", "site", "amount", "visit_day"]
        assert len(df) == n
        for i, (identifier, site, amount, day) in enumerate(df.itertuples(index=False), 1):
            assert identifier == i and site == ("A" if i % 2 else "B")
            assert pd.isna(amount) if i in (3, 7) else amount == 10*i + 0.25
            assert day == pd.Timestamp("1960-01-01") + pd.Timedelta(days=i-5)
    print("PASS independent pandas parser on all ordinary output rows")


def stop(batch):
    raise RuntimeError("stop after first batch")


def check_backend(output):
    for mode, n in (("aes", 3), ("aes2", 1100)):
        path = Path(f"tests/fixtures/sample_{mode}.sas7bdat")
        for key in (None, "wrong key", "Example key 42"):
            batches = []
            try:
                havenot.read_sas_batches(path, batches.append, key=key, output=output, batch_rows=7)
            except ValueError as exc:
                assert not batches and not (crypto and key == "Example key 42")
                assert key is None or key not in str(exc)
            else:
                assert crypto and key == "Example key 42"
                assert all(0 < len(b) <= 7 for b in batches)
                assert [v for b in batches for v in b["id"]] == list(range(1, n+1))
                assert all(v == "sample" for b in batches for v in b["code"])
                frame = havenot.read_sas(path, key=key, output=output)
                assert frame.shape == (n, 2)

    # Over the native buffer cap in rows requested, still a bounded allocation.
    huge = []
    havenot.read_sas_batches(files / "visits1.sas7bdat", huge.append,
                             batch_rows=2**31-1, output=output)
    assert len(huge) == 1 and huge[0].shape == (1, 4)
    path = files / "visits9.sas7bdat"
    with warnings.catch_warnings(record=True) as seen:
        warnings.simplefilter("always")
        frames = []
        havenot.read_sas_batches(path, frames.append, batch_rows=2, output=output)
        assert sum("special missing" in str(w.message) for w in seen) == 1
    assert [len(b) for b in frames] == [2, 2, 2, 2, 1]
    assert sum(b["amount"].sum() for b in frames) == 351.75
    assert [v for b in frames for v in b["visit_day"]] == list(range(-4, 5))
    assert [i for i, v in enumerate((x for b in frames for x in b["amount"]), 1)
            if pd.isna(v)] == [3, 7]
    try:
        havenot.read_sas_batches(path, stop, output=output, batch_rows=1)
    except RuntimeError as exc:
        assert str(exc) == "stop after first batch"
    else:
        raise AssertionError("callback exception swallowed")
    empty = havenot.read_sas(files / "visits0.sas7bdat", output=output)
    assert empty.shape == (0, 4)
    assert list(empty.columns) == ["visit_id", "site", "amount", "visit_day"]
    print(f"PASS {output} batches, keys, values, missing codes, callback abort and empty schema")


check_pandas()
for backend in ("pandas", "polars"):
    check_backend(backend)
