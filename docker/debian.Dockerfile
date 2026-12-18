# simple note build image (debian/ubuntu, qt from the distribution)
ARG BASE_IMAGE=ubuntu:26.04
FROM ${BASE_IMAGE}

# set non interactive output
ENV DEBIAN_FRONTEND=noninteractive

# install necessary packages
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ninja-build \
    pkg-config \
    git \
    ca-certificates \
    file \
    dpkg-dev \
    qt6-base-dev \
    qt6-base-dev-tools \
    qt6-declarative-dev \
    qt6-declarative-dev-tools \
    qt6-qpa-plugins \
    qml6-module-qtqml-workerscript \
    qml6-module-qtquick \
    qml6-module-qtquick-controls \
    qml6-module-qtquick-dialogs \
    qml6-module-qtquick-layouts \
    qml6-module-qtquick-shapes \
    qml6-module-qtquick-templates \
    qml6-module-qtquick-window \
    qml6-module-qtcore \
    qml6-module-qt-labs-folderlistmodel \
    libgl-dev \
    libegl-dev \
    libxkbcommon-dev \
    libvulkan-dev \
    fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*

# UTF-8 locale for file name handling in the tests
ENV LANG=C.UTF-8 LC_ALL=C.UTF-8

# set working directory
WORKDIR /work
