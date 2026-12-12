FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential binutils liblzma-dev perl python3 python3-pil \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /build
COPY . .
RUN make -C src -j$(nproc) EMBED=../contrib/container/bootstrap.ipxe \
    bin-x86_64-efi/mpxe.efi bin-x86_64-efi/snponly.efi bin/undionly.kpxe

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends dnsmasq-base python3 \
    && rm -rf /var/lib/apt/lists/* && mkdir -p /srv/tftp /srv/scripts
COPY --from=build /build/src/bin-x86_64-efi/mpxe.efi /build/src/bin-x86_64-efi/snponly.efi /build/src/bin/undionly.kpxe /srv/tftp/
RUN ln /srv/tftp/mpxe.efi /srv/tftp/ipxe.efi
COPY contrib/container/server.py /usr/local/bin/mpxe-server
EXPOSE 69/udp 8080/tcp
CMD ["python3", "-u", "/usr/local/bin/mpxe-server"]
