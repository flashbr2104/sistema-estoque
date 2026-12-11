# Build stage: compile the C application and SQLite amalgamation for Linux
FROM gcc:14-bookworm AS build
WORKDIR /src
COPY estoque.c sqlite3.c sqlite3.h ./
RUN gcc -O2 -std=c11 estoque.c sqlite3.c -o estoque -lm -ldl -pthread

# Runtime stage: small Debian image; no compiler required
FROM debian:bookworm-slim
WORKDIR /data

RUN mkdir -p /app /data \
    && useradd --system --uid 10001 --home-dir /nonexistent --shell /usr/sbin/nologin estoque \
    && chown -R estoque:estoque /app /data

COPY --from=build /src/estoque /app/estoque

# Declara explicitamente o ponto de persistência do banco SQLite
VOLUME ["/data"]

USER 10001:10001
ENTRYPOINT ["/app/estoque"]