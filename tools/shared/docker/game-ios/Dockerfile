# TRX building toolchain for iOS (arm64 via Theos + iPhoneOS 16.5 SDK)

FROM debian:trixie

ENV DEBIAN_FRONTEND=noninteractive
ENV TZ=Europe/Rome
ENV THEOS=/opt/theos
ENV IPHONEOS_SDK=/opt/theos/sdks/iPhoneOS16.5.sdk

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates \
        curl \
        git \
        make \
        perl \
        xz-utils \
        python3 \
        python3-pip \
        clang \
        lld \
        ccache \
        pkg-config \
    && python3 -m pip install --break-system-packages \
        meson \
        ninja \
        pyjson5 \
    && rm -rf /var/lib/apt/lists/*

# Installa Theos
RUN git clone --recursive https://github.com/theos/theos.git "${THEOS}"

# Scarica ed estrae direttamente l'SDK iOS 16.5 dai release di Theos
RUN mkdir -p "${THEOS}/sdks" \
    && curl -fsSL "https://github.com/theos/sdks/releases/download/master-146e41f/iPhoneOS16.5.sdk.tar.xz" -o /tmp/iPhoneOS16.5.sdk.tar.xz \
    && tar -xf /tmp/iPhoneOS16.5.sdk.tar.xz -C "${THEOS}/sdks/" \
    && rm /tmp/iPhoneOS16.5.sdk.tar.xz

RUN mkdir -p /app
WORKDIR /app

ENV PYTHONPATH=/app/tools/
ENV CCACHE_BASEDIR=/app/
ENV CCACHE_COMPILERCHECK=content
ENV CCACHE_DIR=/app/.cache/ccache/ios

ENTRYPOINT ["/app/tools/shared/docker/game-ios/entrypoint.sh"]