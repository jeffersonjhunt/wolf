# The image One Off Wolfenstein's gate runs in on the fleet's Actions runner (the workflow is
# .gitea/workflows/gate.yaml; the runbook is README.md, beside this file). It began as the sdlc skill's
# `forge.py gate init` starter; what follows the starter's list is this port's.
#
# THE IMAGE IS THE REFERENCE'S MACHINE (reference/Dockerfile: Debian 13, gcc-ia16 and DOSBox-X) with the gate's
# other tools added. A job has no Docker and needs none: the reference's four runs and the 16-bit audit run in
# place, in this image (tools/ref/goldens.sh, tools/audit16.py); a desk runs them in containers of
# reference/Dockerfile and tools/audit16/Dockerfile, as before. reference/Dockerfile's instructions are below, line
# for line, on the same base, but for where the ia16 toolchain's four files come from (a desk gives them to the
# build in a folder; here they are fetched with the game data); test/host/buildertest.py (make hostunit) fails
# when the two drift. The checks
# against reference/'s SHA-256s, which run on both paths, are the proof that the machine is the same one.
# gcc-ia16 is built for amd64 only, so this image is too: at a desk on another CPU, --platform linux/amd64.
#
# WHAT THE GATE NEEDS (`sh tools/rungate.sh`, every name), and what needs it:
#   the reference's machine          make goldens, golddump, refshots, refframes (and timing, atanref): gcc-ia16,
#                                    its binutils, newlib and libi86; DOSBox-X; make, patch, git, python3; and
#                                    xvfb, xdotool and ffmpeg, which reference/Dockerfile has for the spike's
#                                    capture tools
#   gcc, libc6-dev                   the host build and the tools built on the host (HOSTCC)
#   clang 14, libclang-rt-14-dev     make audit16: the audit's compiler, Debian 12's, the one
#                                    tools/audit16/Dockerfile has (which says why not a newer one). WOLF_AUDIT_HERE
#                                    tells the Makefile to run the audit in place
#   the OO-2 SDK, in /opt/oo2-sdk    OO2SDK: oocc, the linker, the card's tools and the emulator, at the version
#                                    the README pins, for linux-x86_64
#   id's source, in /opt/wolf/ref    WOLF_REF_GIT: a git folder holding the tree reference/REF names, id's
#                                    code as imported. A job's clone is one commit with no history, so that tree
#                                    is not in it; goldens.sh and make hostunit take it from here. The tree's
#                                    name is its content's hash, so what is here is what a desk's clone has
#   the user wolfref, /w and /data   WOLF_REF_USER: the reference's runs step down from root to this user, in the
#                                    two folders a desk's container has as its mounts
#   /opt/wolf/data                   WOLF_DATA_DIR: the game data, fetched by gate-data.sh (below) and checked
#                                    against tools/data.md5. The Makefile links private to it in a checkout that
#                                    has none
#   awscli, wget                     gate-data.sh's client, used in that one RUN and nowhere else; the downloads
# LANG=C.UTF-8 (the base's libc has it; no package): the tools' messages read as UTF-8, as at a desk.
# git's system-wide safe.directory: a job's clone is root's and the job is root, but a clone made by another user
# must still be readable.
#
# THE OUTSIDE DOWNLOADS, each made here and none in a run, and how each is pinned and checked:
#   Debian's packages                the archive's state at SNAPSHOT (below): trixie's, and bookworm's for
#                                    clang 14 alone. apt checks each index against Debian's keys, in the base
#   the ia16 toolchain               four files of tkchia's build-ia16 archive, which no longer publishes these
#                                    versions: from where GATE_DATA says (below), each against a SHA-256
#                                    written below (reference/Dockerfile says where the sums come from)
#   the OO-2 SDK                     its version, and the archive's SHA-256 written below
#   id's source                      its repository at the commit ID_COMMIT (THIRD-PARTY.md names it); the tree
#                                    made from it must be reference/REF's, a hash of every byte
# The image files (`gate init --image-file`; the tag covers each): tools/builder/gate-data.sh, tools/wl6data.py,
# tools/data.md5 and reference/REF.
#
# THE GAME DATA IS NEVER PUBLISHED (CLAUDE.md): it is in no file of the repository. It comes from where the
# repository's variable GATE_DATA says (two entries: the game data's folder, and the folder of the toolchain's
# four files), in one RUN, with that variable and a read-only key as BuildKit secrets
# (files under /run/secrets for that RUN alone: in no layer, no argument, no ENV), by gate-data.sh, whose fetch
# is silent and whose work folder a trap removes; then every file's size and MD5 are checked. A build that was
# given no secrets fails there with one line. A desk try of everything else: `docker build --build-arg
# PRIVATE_DATA=skip`; that image has no game data and no ia16 toolchain (the step says so), so the reference's
# runs and every test that needs the data fail in it, as anywhere: it shows only that the rest builds. The image with
# the data in it stays in the registry's project `ci`: it is never pushed anywhere else.
#
# WHAT A GATE IMAGE MUST CONTAIN, whatever else the project adds:
#   git and CA certificates          the checkout
#   python3                          the mark on the commit (standard library only)
#   sh, coreutils, and util-linux's  the gate step: `flock -w` is the wait in the host's lock's own queue.
#   flock, which has -w              Debian's base image has them. With a flock that has no -w (busybox's) the
#                                    job still runs but waits by tries, which other queued runs can starve.
# THIS FILE IS WHERE A PROJECT'S TOOLS GO: nothing is added to the fleet's gate tool, its image or a build host
# for one project's needs. Everything the gate needs is in this image: a job gets nothing else but the
# repository.
#
# AN OUTSIDE DOWNLOAD IS PINNED AND MADE HERE, when the image is built, not in each run: a version, a commit or
# a checksum that the RUN checks. No source is banned; an unpinned one is. (The gate's test asks someone to look
# at each new URL or dotted name in this file: URLS_HERE and SAYABLE_HERE in it.)
#
# THE IMAGE'S TAG covers everything the build reads: this file, each image file (above) and GATE_DATA's text
# (its SHA-256). So a change to any of them, a comment here too, is a new tag and one build, made with --no-cache
# because of the data, so it takes the time of a whole build. The image files are the build's whole context:
# nothing else of the repository can be copied in, and this file has one FROM, and no mount but the three
# secrets' (the gate's test holds that). New data under the same GATE_DATA text is not seen: the text's first
# line carries a version word, and it is changed. No Docker in a job: none is installed.
#
# How far it is pinned:
# - the base, by digest, through the build argument BASE. Its default is the public reference (Debian 13, trixie,
#   the slim variant; the digest is the multi-platform index), so this file builds anywhere as it is and names
#   no registry. The workflow's build gives `--build-arg BASE=<the registry>/ci/<the text after ARG BASE=>`: the
#   registry's own copy of the same manifest, so the digest is the same and docker checks it. It reads that text
#   with sed, so: ONE `ARG BASE=` line, at the start of a line, with no quotes, and one `FROM ${BASE}`. There is
#   no fall-back to Docker Hub: a base that is not in the registry's `ci` fails the build. To move to a new
#   digest, have it copied there first (the runbook says how), then change the line, here and in
#   reference/Dockerfile and tools/audit16/Dockerfile;
# - every Debian package, by the archive's state at one moment: apt reads only snapshot.debian.org at SNAPSHOT, so
#   the same file installs the same versions for as long as that service keeps the moment. No version is written
#   out package by package; the moment fixes them all, the dependencies included;
# - not pinned: the snapshot service, the assets site and id's repository being there. Without
#   one a build fails; it never falls back.
# To move to newer packages, change SNAPSHOT (and the base's digest to one from about the same day), in the three
# Dockerfiles together.

ARG BASE=debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979
FROM ${BASE}

# ---- the reference's machine: from here to the next rule, reference/Dockerfile's own lines (its toolchain's are
# in the last RUN) ----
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
# ---- the gate's other tools ----

# The host toolchain, the data step's client, and the audit's clang 14 from bookworm at the same moment, pinned
# below every trixie package so that nothing else comes from it (tools/audit16/Dockerfile's lines). The user and
# the two folders of the reference's runs in place (tools/ref/goldens.sh).
RUN printf '%s\n' \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie main" \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie-updates main" \
        "deb http://snapshot.debian.org/archive/debian-security/$SNAPSHOT trixie-security main" \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT bookworm main" \
        > /etc/apt/sources.list \
    && printf '%s\n' 'Package: *' 'Pin: release n=bookworm' 'Pin-Priority: 100' > /etc/apt/preferences.d/bookworm \
    && apt-get -o Acquire::Check-Valid-Until=false -o Acquire::Retries=3 update \
    && apt-get install -y --no-install-recommends clang-14 libclang-rt-14-dev python3 \
    && apt-get install -y --no-install-recommends gcc libc6-dev awscli \
    && rm -rf /var/lib/apt/lists/* \
    && ln -s /usr/bin/clang-14 /usr/local/bin/clang \
    && clang --version | head -n 1 \
    && git config --system --add safe.directory '*' \
    && useradd --system --no-create-home --home-dir /tmp --shell /usr/sbin/nologin wolfref \
    && mkdir /w /data
ENV LANG=C.UTF-8 WOLF_AUDIT_HERE=1 WOLF_REF_USER=wolfref

# The OO-2 SDK: the version the README pins, from the public assets site, as docs/BUILD.md tells anyone to fetch
# it, checked against the sum written here. A new version is a new SDK_VERSION and its sum
# (test/host/buildertest.py holds SDK_VERSION to the README's pin).
ARG SDK_VERSION=0.9.0
ARG SDK_PLATFORM=linux-x86_64
RUN case "$SDK_VERSION-$SDK_PLATFORM" in \
        0.9.0-linux-x86_64) sum=dd9ffcd25a1b8bf215724fa3082f875dd0724a722ce6997e9712ba5e07061586 ;; \
        *) echo "sdk: no sum is written here for $SDK_VERSION-$SDK_PLATFORM"; exit 1 ;; \
    esac \
    && f=oo2-sdk-$SDK_VERSION-$SDK_PLATFORM.tar.gz \
    && wget -q -O "/tmp/$f" "https://assets.oneoffendeavors.com/oo-2/sdk/$SDK_VERSION/$f" \
    && echo "$sum  /tmp/$f" | sha256sum -c - \
    && mkdir -p /opt/oo2-sdk \
    && tar -xzf "/tmp/$f" -C /opt/oo2-sdk --strip-components 1 --no-same-owner \
    && rm "/tmp/$f" \
    && grep -qxF "OO-2 SDK $SDK_VERSION, $SDK_PLATFORM" /opt/oo2-sdk/VERSION.txt \
    && /opt/oo2-sdk/bin/cc65 --version
ENV OO2SDK=/opt/oo2-sdk

# id's source as imported: id's repository at the commit THIRD-PARTY.md names, less the seven files the import
# left out, written as a git tree in a repository of its own. The tree's name must be reference/REF's: a hash of every
# file's bytes, name and mode, so nothing else can pass. A branch keeps it from ever being pruned.
COPY reference/REF /opt/wolf/REF
ARG ID_COMMIT=05167784ef009d0d0daefe8d012b027f39dc8541
RUN git init -q /opt/wolf/ref && cd /opt/wolf/ref \
    && git fetch -q --depth 1 https://github.com/id-Software/wolf3d.git "$ID_COMMIT" \
    && test "$(git rev-parse FETCH_HEAD)" = "$ID_COMMIT" \
    && git read-tree FETCH_HEAD \
    && git update-index --force-remove DEICE.EXE INSTALL.BAT WOLFSRC.1 WOLFSRC.DAT \
        WOLFSRC/WOLF3D.EXE WOLFSRC/WOLF.EXE WOLFSRC/SV.EXE \
    && tree=$(git write-tree) \
    && test "$tree" = "$(cat /opt/wolf/REF)" \
    && git update-ref refs/heads/imported "$(git -c user.name=builder -c user.email=builder@localhost \
        commit-tree -m "id's code as imported: reference/REF" "$tree")" \
    && test "$(git cat-file -t "$tree")" = tree
ENV WOLF_REF_GIT=/opt/wolf/ref/.git

# The game data and the ia16 toolchain's four files (above): both from where GATE_DATA says, in this one RUN, by
# gate-data.sh. The game data is the files tools/data.md5 lists, each checked by size and MD5 by make data's own
# script. The toolchain's files are the four named with their SHA-256s below, and from the sums' line to the
# compiler's version the lines are reference/Dockerfile's own (test/host/buildertest.py): each file is checked
# against its sum, then installed. With PRIVATE_DATA=skip nothing is fetched, and the image has neither.
ENV WOLF_DATA_DIR=/opt/wolf/data
COPY tools/builder/gate-data.sh tools/wl6data.py tools/data.md5 /opt/wolf/tools/
ARG PRIVATE_DATA=fetch
RUN --mount=type=secret,id=CI_DATA_KEY_ID --mount=type=secret,id=CI_DATA_KEY --mount=type=secret,id=GATE_DATA \
    mkdir /tmp/ia16 && cd /tmp/ia16 \
    && printf '%s\n' \
        "01112d3b45ac9ab04a750488caadb8c4855d99d95c7713c807dc34649c8c7c88  binutils-ia16-elf_2.39-20260423.22-ppa260423231~noble_amd64.deb" \
        "0a42b7f830d69cdc5735c36ca4464f1a2d147b321f878ba305a8c0033ae72228  gcc-ia16-elf_6.3.0-20261122.18-ppa261123105~noble_amd64.deb" \
        "d82268c65be8b8718abaa7440e9b5a19ce2dbb68d65725444bcae8f980ab0fb5  libi86-ia16-elf_20260727-stage1gcc6.3.0-20261122.18-binutils2.39-20260423.22-ppa261122191~noble_amd64.deb" \
        "27270123c9fc75bbe4892ec41e15ae39aee72b8e6408c5d277ef624805e6f65f  libnewlib-ia16-elf_2.4.0-20261211.23-stage1gcc6.3.0-20261122.18-binutils2.39-20260423.22-ppa261211235~noble_amd64.deb" \
        > SHA256SUMS \
    && sh /opt/wolf/tools/gate-data.sh "$PRIVATE_DATA" /opt/wolf/data /opt/wolf/ia16 /tmp/ia16/SHA256SUMS \
    && if [ "$PRIVATE_DATA" = skip ]; then rm -rf /tmp/ia16; exit 0; fi \
    && for f in $(cut -c67- SHA256SUMS); do \
        cp "/opt/wolf/ia16/$f" . || { echo "ia16: $f was not given to the build (reference/README.md, The image)"; exit 1; }; done \
    && sha256sum -c SHA256SUMS \
    && apt-get -o Acquire::Check-Valid-Until=false -o Acquire::Retries=3 update \
    && apt-get install -y --no-install-recommends ./*.deb \
    && rm -rf /var/lib/apt/lists/* /tmp/ia16 \
    && ia16-elf-gcc --version | head -n 1 \
    && rm -rf /opt/wolf/ia16
