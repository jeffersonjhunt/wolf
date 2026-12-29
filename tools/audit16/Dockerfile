# The 16-bit audit's compiler (docs/audit16.md): clang 14, its sanitizers' runtime and python3, on the same Debian
# 13 base and snapshot as the reference's machine (reference/Dockerfile) and the gate's builder image
# (tools/builder/Dockerfile), which holds the same compiler so that a job runs the audit in place
# (test/host/buildertest.py fails when the base, the moment or the compiler's source drift).
#
# clang 14 is Debian 12's (bookworm's), taken from bookworm at the same moment: Debian 13 has clang 17, 18 and 19,
# and each of them reports one place more than clang 14 does (a compound assignment's right side, WL_DRAW.C's
# `TimeCount -= (tics-MAXTICS)`), so a move to one of them is a change to tools/audit16/reviewed.txt, made with a
# reason for that place, and not a change of image. bookworm is pinned below every trixie package (priority 100),
# so only what is named from it and what trixie lacks comes from it: clang 14 and its own libraries.
FROM debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979

ARG SNAPSHOT=20261226T000000Z
ARG DEBIAN_FRONTEND=noninteractive
RUN rm -f /etc/apt/sources.list.d/* /etc/apt/sources.list \
    && printf '%s\n' \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie main" \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie-updates main" \
        "deb http://snapshot.debian.org/archive/debian-security/$SNAPSHOT trixie-security main" \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT bookworm main" \
        > /etc/apt/sources.list \
    && printf '%s\n' 'Package: *' 'Pin: release n=bookworm' 'Pin-Priority: 100' > /etc/apt/preferences.d/bookworm \
    && apt-get -o Acquire::Check-Valid-Until=false -o Acquire::Retries=3 update \
    && apt-get install -y --no-install-recommends clang-14 libclang-rt-14-dev python3 \
    && rm -rf /var/lib/apt/lists/* \
    && ln -s /usr/bin/clang-14 /usr/local/bin/clang \
    && clang --version | head -n 1
