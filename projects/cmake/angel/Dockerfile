FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential g++ cmake ninja-build pkg-config ca-certificates curl xz-utils python3 \
        zlib1g-dev libbz2-dev liblzma-dev libssl-dev liblua5.4-dev \
    && rm -rf /var/lib/apt/lists/*

# Static Boost matching the version used by the Windows (otok) build
ARG BOOST_VERSION=1.92.0
RUN curl -fsSL https://github.com/boostorg/boost/releases/download/boost-${BOOST_VERSION}/boost-${BOOST_VERSION}-b2-nodocs.tar.xz | tar -xJ -C /tmp \
    && cd /tmp/boost-${BOOST_VERSION} \
    && ./bootstrap.sh --prefix=/opt/boost \
        --with-libraries=log,serialization,filesystem,thread,program_options,context,regex,random,system,chrono,atomic,date_time,container \
    && ./b2 -j"$(nproc)" link=static runtime-link=shared threading=multi variant=release cxxflags="-std=c++23" install \
    && rm -rf /tmp/boost-${BOOST_VERSION}

ENV CMAKE_PREFIX_PATH=/opt/boost

# lexertl14 (header-only), at the commit of otok's apotocki/lexertl 1.3.6 (CMakeLists.txt: LEXERTL_HOME)
ARG LEXERTL_COMMIT=e6f3402d186148bd4b42dc704bedb83a185f0373
RUN apt-get update && apt-get install -y --no-install-recommends git && rm -rf /var/lib/apt/lists/* \
    && git clone -q https://github.com/BenHanson/lexertl14 /opt/lexertl14 \
    && git -C /opt/lexertl14 checkout -q ${LEXERTL_COMMIT} && rm -rf /opt/lexertl14/.git
ENV LEXERTL_HOME=/opt/lexertl14
WORKDIR /src