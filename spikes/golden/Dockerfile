# The golden reference's tools: gcc-ia16 (tkchia's PPA, amd64 only) and DOSBox-X.
# The PPA has no arm64 packages, so the image is built and run as linux/amd64 (on an arm64 host, under emulation):
#   docker build --platform linux/amd64 -t wolf-golden:dev spikes/golden
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install -y --no-install-recommends software-properties-common gpg-agent ca-certificates \
 && add-apt-repository -y ppa:tkchia/build-ia16 \
 && apt-get update \
 && apt-get install -y --no-install-recommends gcc-ia16-elf libi86-ia16-elf binutils-ia16-elf \
      dosbox-x python3 make git patch xvfb xdotool ffmpeg \
 && rm -rf /var/lib/apt/lists/*
