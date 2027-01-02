# The 64-bit build's image (build/x64.py): Ubuntu 24.04 with its Clang 20,
# LLD and LLVM tools, which compile and link for 64-bit Windows, and its
# 64-bit Wine, which runs the test (build/x64test.py). And xwin, which
# fetches Microsoft's C runtime and Windows SDK (make x64-sdk).
#
# It is an image of its own so that docker/Dockerfile, which the legacy and
# modern builds use, stays as it is. Microsoft's files are not in it: each
# developer accepts their licence and downloads them (build/x64sdk.sh). Do
# not add them to an image that you publish.
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive PYTHONDONTWRITEBYTECODE=1
RUN apt-get update -qq \
 && apt-get install -y -qq --no-install-recommends \
        clang-20 clang-tools-20 lld-20 llvm-20 python3 wine wine64 ca-certificates curl \
 && rm -rf /var/lib/apt/lists/*

ARG XWIN_VERSION=0.10.0
ARG XWIN_SHA256=d870eb4b2f390878af6da1ccd3cf321d22fcb72720984853b4be732ae597fc88
RUN curl -fsSL -o /tmp/xwin.tar.gz \
        "https://github.com/Jake-Shadle/xwin/releases/download/${XWIN_VERSION}/xwin-${XWIN_VERSION}-x86_64-unknown-linux-musl.tar.gz" \
 && echo "${XWIN_SHA256}  /tmp/xwin.tar.gz" | sha256sum -c - \
 && tar -xzf /tmp/xwin.tar.gz -C /usr/local/bin --strip-components=1 \
        "xwin-${XWIN_VERSION}-x86_64-unknown-linux-musl/xwin" \
 && rm /tmp/xwin.tar.gz

ENV PATH=/usr/lib/llvm-20/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
    WINEPREFIX=/repo/out/wineprefix-x64 WINEARCH=win64 WINEDEBUG=-all WINEDLLOVERRIDES=mscoree,mshtml=
CMD ["bash"]
