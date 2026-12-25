FROM ubuntu:24.04
LABEL maintainer="Debby Nirwan"
ENV LANG=C.UTF-8
ENV LC_ALL=C.UTF-8

RUN apt-get update -qq && \
  DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
    build-essential \
    clang-format \
    clang-tidy \
    cmake \
    libgtest-dev \
    libspdlog-dev \
    libyaml-cpp-dev \
    qt6-base-dev && \
  rm -rf /var/lib/apt/lists/*

WORKDIR /work
ENTRYPOINT ["/bin/bash"]
