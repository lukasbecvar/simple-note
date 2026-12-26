# simple note build image (debian/ubuntu, libraries from the distribution)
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
    libsdl3-dev \
    libfreetype-dev \
    libharfbuzz-dev \
    libfontconfig-dev \
    catch2 \
    fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*

# UTF-8 locale for file name handling in the tests
ENV LANG=C.UTF-8 LC_ALL=C.UTF-8

# set working directory
WORKDIR /work
