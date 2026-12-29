# The golden reference's machine (reference/README.md): Debian 13 with gcc-ia16 (tkchia's build, amd64 only) and
# DOSBox-X. From spike S4. The toolchain has no arm64 build, so the image is built and run as linux/amd64 (on an
# arm64 host, under emulation); tools/ref/goldens.sh builds it at a desk, named by this file's hash.
#
# The gate's builder image (tools/builder/Dockerfile) is this same machine with the gate's other tools added: its
# base is this file's, and it holds this file's instructions after FROM line for line (test/host/buildertest.py
# fails when the two drift). A change here is made there too.
#
# How far it is pinned:
# - the base, by digest (Debian 13, trixie, the slim variant; the digest is the multi-platform index);
# - every Debian package, by the archive's state at one moment: apt reads only snapshot.debian.org at SNAPSHOT, so
#   the same file installs the same versions for as long as that service keeps the moment. No version is written
#   out package by package; the moment fixes them all, the dependencies included. tools/ref/inside.sh prints the
#   key packages' versions at the start of each run, as a record;
# - the ia16 toolchain, which Debian does not carry: four packages of tkchia's build-ia16 archive on Launchpad, at
#   the versions the goldens were made with, each file checked against the SHA-256 written below. The archive's
#   own index dropped three of these versions on 2026-12-27, so they are not installed from it as an apt source:
#   the files are fetched by name from Launchpad's own store of what the archive has published. The four sums
#   were taken from files whose every member matched the installed files of an image apt had built from the
#   archive's signed index. Launchpad may one day remove a file it no longer publishes; the build then fails here,
#   and never falls back. reference/README.md, "The image", says where a built image is kept.
# To move to newer packages, change SNAPSHOT (and the base's digest to one from about the same day), here and in
# tools/builder/Dockerfile; then every check against reference/'s SHA-256s is the proof that nothing moved.
FROM debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979

ARG SNAPSHOT=20261226T000000Z
ARG DEBIAN_FRONTEND=noninteractive
# The base has no CA certificates yet, so the archive is read over plain HTTP: apt checks every index against
# Debian's signing keys, which are in the base. A snapshot's indexes are past their Valid-Until by design.
RUN rm -f /etc/apt/sources.list.d/* /etc/apt/sources.list \
    && printf '%s\n' \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie main" \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie-updates main" \
        "deb http://snapshot.debian.org/archive/debian-security/$SNAPSHOT trixie-security main" \
        > /etc/apt/sources.list \
    && apt-get -o Acquire::Check-Valid-Until=false -o Acquire::Retries=3 update \
    && apt-get install -y --no-install-recommends \
        git ca-certificates python3 make patch wget \
        dosbox-x xvfb xdotool ffmpeg \
    && rm -rf /var/lib/apt/lists/*
# gcc-ia16, its binutils, newlib and libi86 (above): each file by name, checked, then installed by apt from the
# files, which takes their few dependencies (libgmp, libmpc, libmpfr, zlib) from the snapshot.
RUN mkdir /tmp/ia16 && cd /tmp/ia16 \
    && printf '%s\n' \
        "01112d3b45ac9ab04a750488caadb8c4855d99d95c7713c807dc34649c8c7c88  binutils-ia16-elf_2.39-20260423.22-ppa260423231~noble_amd64.deb" \
        "0a42b7f830d69cdc5735c36ca4464f1a2d147b321f878ba305a8c0033ae72228  gcc-ia16-elf_6.3.0-20261122.18-ppa261123105~noble_amd64.deb" \
        "d82268c65be8b8718abaa7440e9b5a19ce2dbb68d65725444bcae8f980ab0fb5  libi86-ia16-elf_20260727-stage1gcc6.3.0-20261122.18-binutils2.39-20260423.22-ppa261122191~noble_amd64.deb" \
        "27270123c9fc75bbe4892ec41e15ae39aee72b8e6408c5d277ef624805e6f65f  libnewlib-ia16-elf_2.4.0-20261211.23-stage1gcc6.3.0-20261122.18-binutils2.39-20260423.22-ppa261211235~noble_amd64.deb" \
        > SHA256SUMS \
    && for f in $(cut -c67- SHA256SUMS); do \
        wget -q -O "$f" "https://launchpad.net/~tkchia/+archive/ubuntu/build-ia16/+files/$f" || exit 1; done \
    && sha256sum -c SHA256SUMS \
    && apt-get -o Acquire::Check-Valid-Until=false -o Acquire::Retries=3 update \
    && apt-get install -y --no-install-recommends ./*.deb \
    && rm -rf /var/lib/apt/lists/* /tmp/ia16 \
    && ia16-elf-gcc --version | head -n 1
