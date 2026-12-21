FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ make libssl-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY Makefile ./
COPY src/ ./src/
RUN make

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends libssl3 libstdc++6 && rm -rf /var/lib/apt/lists/* \
    && groupadd --gid 10001 musicis && useradd --uid 10001 --gid musicis --no-create-home musicis \
    && install -d -m 0700 -o musicis -g musicis /data
COPY --from=build /src/main /usr/local/bin/musicis
ENV LANG=C.UTF-8
USER musicis
WORKDIR /data
ENTRYPOINT ["/usr/local/bin/musicis"]
