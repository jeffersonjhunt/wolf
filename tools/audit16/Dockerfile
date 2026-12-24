# The 16-bit audit's compiler (docs/w1-audit.md): clang, its sanitizers' runtime and python3, on Debian 12, as DOOM's audit16.
FROM debian:bookworm-slim@sha256:8fc23199a66929a35c183c2592c022cd5a99f07fd512fc0e1b9cee4b7329fe2c
RUN apt-get update && apt-get install -y --no-install-recommends clang libclang-rt-14-dev python3 && rm -rf /var/lib/apt/lists/*
