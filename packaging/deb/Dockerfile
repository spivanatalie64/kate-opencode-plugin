# Build environment for the .deb. The recipe has to run on Debian itself:
# cross-building on Arch against Qt 6.12 produces a .so that asks for the
# Qt_6.12 symbol version, which trixie's Qt 6.8 does not provide — dpkg would
# install it anyway and Kate would fail to dlopen it.
FROM debian:trixie-slim

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        binutils \
        pkg-config \
        extra-cmake-modules \
        qt6-base-dev \
        libkf6texteditor-dev \
        libkf6coreaddons-dev \
        libkf6i18n-dev \
    && rm -rf /var/lib/apt/lists/*
