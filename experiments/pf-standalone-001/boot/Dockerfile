FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y \
    build-essential \
    gcc-mipsel-linux-gnu \
    binutils-mipsel-linux-gnu \
    bc \
    bison \
    flex \
    libssl-dev \
    libelf-dev \
    libncurses-dev \
    device-tree-compiler \
    python3 \
    git \
    cpio \
    rsync \
    file \
    xz-utils \
    zstd \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /work
