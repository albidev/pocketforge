# PocketForge MIPS cross toolchain (host emulation and CI only; not the vendor SDK).
# Every input is pinned so a rebuild resolves the same compiler, sysroot and QEMU:
# - base image: multi-arch index digest of debian:bookworm-slim (linux/amd64 + linux/arm64);
# - packages: snapshot.debian.org at a fixed timestamp, with explicit versions.
# To update, follow docs/TOOLCHAIN.md and update toolchain/versions.lock together with this file.
ARG BASE_IMAGE=debian:bookworm-slim@sha256:e67eeead736ff7bbe258ef088bff683635c561b1fcfefad0806c1df4ab49ce0e
FROM ${BASE_IMAGE}
ARG SNAPSHOT=20261201T000000Z
RUN rm -f /etc/apt/sources.list.d/debian.sources \
 && printf '%s\n' \
    "deb [check-valid-until=no] http://snapshot.debian.org/archive/debian/${SNAPSHOT} bookworm main" \
    "deb [check-valid-until=no] http://snapshot.debian.org/archive/debian/${SNAPSHOT} bookworm-updates main" \
    "deb [check-valid-until=no] http://snapshot.debian.org/archive/debian-security/${SNAPSHOT} bookworm-security main" \
    > /etc/apt/sources.list \
 && apt-get -o Acquire::Retries=5 update \
 && apt-get install -y --no-install-recommends \
    gcc-mipsel-linux-gnu=4:12.2.0-4 \
    gcc-12-mipsel-linux-gnu=12.2.0-14cross5 \
    cpp-12-mipsel-linux-gnu=12.2.0-14cross5 \
    libgcc-12-dev-mipsel-cross=12.2.0-14cross5 \
    binutils-mipsel-linux-gnu=2.40-2cross2 \
    libc6-dev-mipsel-cross=2.36-8cross2 \
    libc6-mipsel-cross=2.36-8cross2 \
    linux-libc-dev-mipsel-cross=6.1.8-1cross2 \
    make=4.3-4.1 \
    qemu-user=1:7.2+dfsg-7+deb12u18+b3 \
 && rm -rf /var/lib/apt/lists/*
COPY versions.lock verify.sh /opt/pocketforge-toolchain/
ENV PF_TOOLCHAIN_SNAPSHOT=${SNAPSHOT}
WORKDIR /workspace
