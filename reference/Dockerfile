# The golden reference's tools (reference/README.md): gcc-ia16 (tkchia's PPA, amd64 only) and DOSBox-X. From spike S4.
# The PPA has no arm64 packages, so the image is built and run as linux/amd64 (on an arm64 host, under emulation);
# tools/ref/goldens.sh builds it, named by this file's hash.
#
# Pinned: the base image by its digest (ubuntu 24.04's index; --platform picks its amd64 image) and each package by
# version, the versions the goldens were made with. The PPA and the archive drop old versions, so a rebuild may
# one day fail: the built image is saved beside the game data, and reference/README.md says how to load it.
FROM ubuntu:24.04@sha256:fe81560990fae86dc4743202b2cb4d3df98d0bcf949173cecef15ce1127ef852
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install -y --no-install-recommends software-properties-common=0.99.49.4 \
      gpg-agent=2.4.4-2ubuntu17.7 ca-certificates=20261130ubuntu0.24.04.1 \
 && add-apt-repository -y ppa:tkchia/build-ia16 \
 && apt-get update \
 && apt-get install -y --no-install-recommends \
      gcc-ia16-elf=6.3.0-20261122.18-ppa261123105~noble \
      libi86-ia16-elf=20260727-stage1gcc6.3.0-20261122.18-binutils2.39-20260423.22-ppa261122191~noble \
      libnewlib-ia16-elf=2.4.0-20261211.23-stage1gcc6.3.0-20261122.18-binutils2.39-20260423.22-ppa261211235~noble \
      binutils-ia16-elf=2.39-20260423.22-ppa260423231~noble \
      dosbox-x=2024.03.01+dfsg-1build2 python3=3.12.3-0ubuntu2.1 make=4.3-4.1build2 git=1:2.43.0-1ubuntu7.5 \
      patch=2.7.6-7ubuntu0.24.04.2 xvfb=2:21.1.12-1ubuntu1.9 xdotool=1:3.20160805.1-5build1 ffmpeg=7:6.1.1-3ubuntu5 \
 && rm -rf /var/lib/apt/lists/*
