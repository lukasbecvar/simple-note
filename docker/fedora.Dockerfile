# simple note build image (fedora, libraries from the distribution)
FROM fedora:latest

# install necessary packages
RUN dnf install -y \
    gcc-c++ \
    cmake \
    ninja-build \
    pkg-config \
    git \
    ca-certificates \
    file \
    rpm-build \
    SDL3-devel \
    freetype-devel \
    harfbuzz-devel \
    fontconfig-devel \
    catch-devel \
    dejavu-sans-fonts \
    && dnf clean all

# UTF-8 locale for file name handling in the tests
ENV LANG=C.UTF-8 LC_ALL=C.UTF-8

# set working directory
WORKDIR /work
