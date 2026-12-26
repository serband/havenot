#!/bin/bash
# Runs in the PyPA manylinux 2.28 x86-64 container.
set -euo pipefail
dnf -qy install perl-core
export PATH="/opt/python/cp312-cp312/bin:$PATH"
work=$(mktemp -d)
cd "$work"
version=3.5.10
curl --fail --silent --show-error --location --retry 3 \
  "https://github.com/openssl/openssl/releases/download/openssl-$version/openssl-$version.tar.gz" -o openssl.tar.gz
echo "809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03  openssl.tar.gz" | sha256sum -c -
tar -xzf openssl.tar.gz
cd "openssl-$version"
export OPENSSL_ROOT_DIR="$work/crypto"
./Configure linux-x86_64 no-shared no-tests no-module -fPIC --prefix="$OPENSSL_ROOT_DIR" --libdir=lib
make -s -j4 build_libs
make -s install_dev
cd /io
python -m pip install build auditwheel
python -m build --wheel --outdir "$work/raw"
auditwheel repair --plat manylinux_2_28_x86_64 "$work"/raw/*.whl -w dist
