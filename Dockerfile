FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential binutils liblzma-dev perl python3 python3-pil \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /build
COPY . .
RUN make -C src -j$(nproc) CONFIG=graphical EMBED=../contrib/container/bootstrap.ipxe \
    bin-x86_64-efi/ipxe.efi bin-x86_64-efi/snponly.efi bin/undionly.kpxe

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends dnsmasq-base python3 \
    && rm -rf /var/lib/apt/lists/* && mkdir -p /srv/tftp /srv/scripts
COPY --from=build /build/src/bin-x86_64-efi/ipxe.efi /build/src/bin-x86_64-efi/snponly.efi /build/src/bin/undionly.kpxe /srv/tftp/
COPY contrib/container/server.py /usr/local/bin/mpxe-server
EXPOSE 69/udp 8080/tcp
CMD ["python3", "-u", "/usr/local/bin/mpxe-server"]
