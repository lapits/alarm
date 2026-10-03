# Образ для сборки и тестов прошивки в Linux-контейнере.
# Нужен на Windows с включённым Smart App Control: он блокирует неподписанные
# библиотеки MinGW, и тесты на ПК (окружение native) нативно не собираются.
#
# Сборка образа (один раз):  docker build -t alarm-pio firmware/tools
# Запуск тестов:             см. firmware/tools/docker-test.ps1

FROM python:3.12-bookworm

RUN pip install --no-cache-dir platformio==6.2.0

WORKDIR /work/firmware
