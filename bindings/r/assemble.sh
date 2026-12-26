#!/bin/sh
# Assemble a standalone source tree from the same pinned files as the C build.
set -eu
out=$1
mkdir -p "$out"
stage=$(mktemp -d "$out/r-source.XXXXXXXX")
pkg="$stage/havenot"
case "$pkg" in /*) ;; *) pkg="$PWD/$pkg" ;; esac
mkdir -p "$pkg"/R "$pkg"/src/readstat/sas "$pkg"/inst "$pkg"/tests
cp bindings/r/DESCRIPTION bindings/r/NAMESPACE bindings/r/LICENSE bindings/r/configure bindings/r/configure.win "$pkg/"
chmod +x "$pkg/configure" "$pkg/configure.win"
cp -R bindings/r/man "$pkg/"
cp bindings/r/havenot.R "$pkg/R/"
cp bindings/r/bridge.c bindings/r/write.c native/batches.[ch] native/output.[ch] "$pkg/src/"
cp vendor/readstat/src/*.[ch] "$pkg/src/readstat/"
cp vendor/readstat/src/sas/*.[ch] "$pkg/src/readstat/sas/"
cp bindings/r/Makevars.win "$pkg/src/"
cp licenses/OpenSSL.txt "$pkg/inst/OpenSSL-LICENSE"
cp NOTICE "$pkg/inst/NOTICE"
cp vendor/readstat/LICENSE "$pkg/inst/ReadStat-LICENSE"
cp bindings/r/tests/*.R "$pkg/tests/"
cp tests/fixtures/sample_aes.sas7bdat tests/fixtures/sample_aes2.sas7bdat "$pkg/tests/"
(
    cd "$pkg/src"
    printf 'OBJECTS =' > objects.mk
    for source in *.c readstat/*.c readstat/sas/*.c; do
        printf ' %s.o' "${source%.c}" >> objects.mk
    done
    printf '\n' >> objects.mk
    cat objects.mk >> Makevars.win
)
cd "$out"
R CMD build --no-manual --no-build-vignettes "$pkg"
