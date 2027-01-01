# Ubuntu 22.04 keeps the glibc requirement low (2.34), so the plugins load on older distributions too.
FROM docker.io/library/ubuntu:22.04
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ cmake ninja-build pkg-config python3 \
    libfreetype-dev libfontconfig-dev libgtk-3-dev libgl-dev libasound2-dev \
    libx11-dev libx11-xcb-dev libxcb1-dev libxi-dev libxext-dev libxrender-dev libxrandr-dev libxfixes-dev libxcursor-dev \
 && rm -rf /var/lib/apt/lists/*
