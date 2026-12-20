# Сборка и тестирование в отдельном образе.
FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential pkg-config qt6-base-dev qt6-qpa-plugins libssl-dev \
    fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY Makefile *.cpp *.hpp ./
RUN make -j2 all unit_tests gui_tests
ENV LANG=C.UTF-8 HOME=/tmp
RUN chown -R 1000:1000 /src
USER 1000:1000
RUN make test

# Для запуска компилятор и исходники не требуются.
FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
    libqt6widgets6 qt6-qpa-plugins libssl3 fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/* \
    && mkdir -p /opt/components/data \
    && chown 1000:1000 /opt/components/data \
    && chmod 0700 /opt/components/data
WORKDIR /opt/components
COPY --from=build /src/components ./components
ENV LANG=C.UTF-8 HOME=/tmp QT_QPA_PLATFORM=xcb QT_X11_NO_MITSHM=1
USER 1000:1000
ENTRYPOINT ["/opt/components/components"]
