FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends gcc-mipsel-linux-gnu libc6-dev-mipsel-cross binutils-mipsel-linux-gnu make qemu-user && rm -rf /var/lib/apt/lists/*
WORKDIR /workspace
