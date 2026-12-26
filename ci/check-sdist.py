"""Reject unexpected files in the source archive even if a local build tree exists."""
from pathlib import Path, PurePosixPath
import tarfile

root_files = {"CMakeLists.txt", "LICENSE.md", "inst/NOTICE", "inst/OpenSSL-LICENSE",
              "inst/ReadStat-LICENSE", "src/batches.c", "src/batches.h", "PKG-INFO", "pyproject.toml"}
archive, = Path("dist").glob("*.tar.gz")
with tarfile.open(archive) as source:
    for entry in source:
        name = PurePosixPath(entry.name)
        if name.is_absolute() or ".." in name.parts or not entry.isfile():
            raise SystemExit(f"Unexpected entry type or path: {entry.name}")
        rel = PurePosixPath(*name.parts[1:]).as_posix()
        if rel not in root_files and not rel.startswith(
            ("bindings/python/", "src/readstat/", "tests/", "vendor/readstat/")
        ):
            raise SystemExit(f"Unexpected source input: {entry.name}")
