# Build and test firmware in a Linux container.
# Windows Smart App Control may block unsigned MinGW libraries,
# preventing local native builds on Windows.
#
# Build once with docker build -t alarm-pio firmware/tools
# For tests see firmware/tools/docker-test.ps1

FROM python:3.12-bookworm

RUN pip install --no-cache-dir platformio==6.2.0

WORKDIR /work/firmware
