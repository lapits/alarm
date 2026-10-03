# Прошивка тревожной кнопки

Проект PlatformIO. Логика прибора отделена от железа и полностью проверяется тестами на ПК, без платы.

## Структура

```
firmware/
  platformio.ini        окружения esp32 (прибор) и native (тесты на ПК)
  lib/alarm_core/       логика прибора на чистом C++17, без Arduino
    src/alarm/ports.h   порты: часы, хранилище, модем, входы, индикация, питание, консоль
  src/main.cpp          точка входа для ESP32 (драйверы HAL появятся на этапе 2)
  test/support/         фейки портов для тестов
  test/test_*/          наборы тестов (Unity)
  tools/                Docker-образ и скрипт для запуска pio в Linux-контейнере
```

Модули ядра (`lib/alarm_core/src/alarm/`):

| Модуль | Что делает |
|---|---|
| `device` | Прибор целиком: связывает всё остальное, `begin()` и `tick()` |
| `monitor` | Таймер неактивности, предтревога, пауза |
| `inputs` | Дребезг кнопок, удержание SOS, подтверждение движения |
| `alerts`, `calls` | Рассылка тревоги, повторы, подтверждение, отбой, дозвон |
| `health`, `indication` | Питание, аккумулятор, heartbeat; выбор шаблонов LED и зуммера |
| `commands` | Разбор SMS-команд и команд консоли |
| `settings`, `state` | Настройки и состояние в энергонезависимой памяти |
| `outbox` | Очередь исходящих SMS с приоритетами и повторами |
| `messages` | Все тексты, которые прибор отправляет (править здесь) |
| `phone`, `text`, `format` | Номера, UTF-8, форматирование времени |

Как устроено ядро и почему так, описано в `openspec/changes/add-inactivity-alert-prototype/design.md`. Справочник SMS-команд: `docs/sms-commands.md`.

## Тесты на ПК

### Вариант 1: Docker (работает при включённом Smart App Control)

Smart App Control в Windows 11 блокирует неподписанные библиотеки компилятора MinGW, поэтому нативно тесты на такой машине не собираются. Docker обходит это: компилятор работает внутри Linux-контейнера.

Из корня репозитория:

```powershell
.\firmware\tools\docker-test.ps1                              # все тесты
.\firmware\tools\docker-test.ps1 test -e native -f test_fakes # один набор
.\firmware\tools\docker-test.ps1 run -e esp32                 # сборка прошивки
```

При первом запуске скрипт соберёт образ `alarm-pio` (Python + PlatformIO + GCC). Кэш PlatformIO и сборочные файлы хранятся в томах Docker `alarm-pio-home` и `alarm-pio-ws`.

### Вариант 2: напрямую (если Smart App Control выключен)

Нужны PlatformIO (`pip install platformio` или расширение PlatformIO IDE для VS Code) и компилятор C++ (MinGW-w64) в `PATH`. Из каталога `firmware/`:

```powershell
pio test -e native
```

## Прошивка платы (этап 2)

Из каталога `firmware/`:

```powershell
pio run -e esp32                 # собрать
pio run -e esp32 -t upload       # залить через USB
pio device monitor               # USB-консоль, 115200 бод
```

Пока плата не подключена, имеет смысл только сборка.
