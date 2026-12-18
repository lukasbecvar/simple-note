# simple note build image (fedora, qt from the distribution)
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
    qt6-qtbase-devel \
    qt6-qtbase-private-devel \
    qt6-qtdeclarative-devel \
    qt6-qtdeclarative \
    libxkbcommon-devel \
    mesa-libGL-devel \
    mesa-libEGL-devel \
    vulkan-headers \
    dejavu-sans-fonts \
    && dnf clean all

# UTF-8 locale for file name handling in the tests
ENV LANG=C.UTF-8 LC_ALL=C.UTF-8

# set working directory
WORKDIR /work
