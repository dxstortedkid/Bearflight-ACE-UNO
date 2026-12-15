# Платформа PlatformIO для MIK32 (platform-mik32 v0.6.0)

> Документ описывает комплект `mik32-platformio-0.6.0` — официальный инструментарий
> АО «Микрон» для разработки под микроконтроллеры MIK32V2 (К1948ВК018 «АМУР»)
> в среде PlatformIO. Состав комплекта проверен по содержимому папок
> `platforms/`, `packages/`, `platform.json`, `CHANGELOG.md` и скриптов сборки.

---

## 1. Состав комплекта

| Компонент | Версия | Расположение | Назначение |
|---|---|---|---|
| **platform-mik32** | 0.6.0 | `platforms/mik32/` | Платформа PlatformIO: описания плат, скрипты сборки, загрузчик, SVD |
| **framework-mik32v2-sdk** | 0.3.0 | `packages/framework-mik32v2-sdk/` | Официальный HAL: описания регистров, библиотеки периферии, стартовый файл, скрипты линковки |
| **tool-mik32-uploader** | 0.4.0 | `packages/tool-mik32-uploader/` | Python-скрипт прошивки памяти МК через OpenOCD (RAM, EEPROM, внешняя SPIFI-флеш) |
| **toolchain-riscv** | ~1.130200.2 | ставится PlatformIO автоматически | GCC для RISC-V (префикс `riscv-none-elf`) |
| **tool-openocd** | ^3.1200.0 | ставится PlatformIO автоматически | OpenOCD для прошивки и отладки |
| **Примеры** | v0.2.0 | `platforms/mik32/examples/` | 55 готовых проектов PlatformIO (см. [09_Каталог_примеров.md](09_Каталог_примеров.md)) |

Официальные репозитории (GitFlic):

- платформа: `https://gitflic.ru/project/mikron-mik32/platform-mik32.git`
- HAL/SDK: `https://gitflic.ru/project/mikron-mik32/framework-mik32v2-sdk.git`
- загрузчик: `https://gitflic.ru/project/mikron-mik32/mik32-uploader.git`
- страница МК: `https://mikron.ru/products/mikrokontrollery/mk32-amur/`, вики: `https://docs.mikron.ru/wiki/`

Поддерживаемый микроконтроллер: **MIK32V2** (`build.mcu = mik32v2`).
Поддержка MIK32V0 удалена в платформе v0.6.0.

---

## 2. Быстрый старт

1. Установить [PlatformIO](https://platformio.org/) (Core, версия `^5`).
2. Создать проект и в `platformio.ini` указать платформу и плату:

```ini
[env:mik32v2]
platform = https://gitflic.ru/project/mikron-mik32/platform-mik32.git
board = mik32v2
board_build.ldscript = eeprom
```

Имевшийся в README вариант «стабильной версии» ссылается на тег `#v0.3.0`;
актуальная выпущенная версия платформы — **v0.6.0** (CHANGELOG от 2026-09-21).
Для работы с локальной копией комплекта PlatformIO позволяет указывать
платформу путём `file://…/platforms/mik32`, а пакеты — помещать в
`~/.platformio/packages/` (имена каталогов `framework-mik32v2-sdk`,
`tool-mik32-uploader` должны совпадать с `package.json`).

3. Прошивка и отладка — через JTAG-адаптер, поддерживаемый OpenOCD
(по умолчанию `mikron-link`, см. §5).

---

## 3. Платы (boards/)

Четыре описания плат. У всех: `f_cpu = 32000000L`, `march = rv32imc_zicsr_zifencei`,
`mabi = ilp32`, `mcmodel = medlow`, `ldscript = eeprom.ld`,
`maximum_ram_size = 16384` байт, `maximum_size = 8192` байт,
SVD-файл `mik32v2.svd`, скорость отладчика 3200 кГц.

| Board-ID | Имя | Протокол по умолчанию | Особенности |
|---|---|---|---|
| `mik32v2` | Generic MIK32V2 | `mikron-link` | универсальное описание чипа |
| `dip-mik32` | DIP-MIK32 | `mikron-link` | учебная плата DIP-корпуса; светодиоды на PORT0_3 / PORT1_3 |
| `start-mik32-v1` | START-MIK32-V1 | `start-link` | USB-IDs `16c0:05dc`, `16c0:05e1`; встроенный отладчик start-link |
| `development-board` | MIK32 Evaluation Board | `mikron-development-board` | USB-ID `0403:6010` (FTDI); встроенный отладчик |

Список доступных протоколов загрузки у всех плат одинаков по сути:
`mikron-link`, `eljtag`, `start-link` (или `mikron-development-board` для
Evaluation Board), `jlink`, `olimex-arm-usb-ocd`, `olimex-arm-usb-ocd-h`,
`olimex-arm-usb-tiny-h`, `olimex-jtag-tiny`, `sipeed-rv-debugger`,
`altera-usb-blaster`, `custom`.

---

## 4. Опции `platformio.ini`

| Опция | По умолчанию | Назначение |
|---|---|---|
| `board` | — | плата из §3 |
| `framework` | `framework-mik32v2-sdk` | фреймворк; если опцию убрать — сборка без HAL (заголовочные файлы и библиотеки нужно добавлять в `src`/`lib` самому, с v0.5.0) |
| `board_build.ldscript` | `eeprom` | скрипт линковки: `eeprom` — программа во внутренней EEPROM; `spifi` — во внешней флеш; `ram` — в ОЗУ. Можно свой путь — тогда поиск идёт сначала в каталоге проекта, затем в `shared/ldscripts`; если файл не найден — сборка прерывается с ошибкой |
| `upload_protocol` | `mikron-link` | имя конфигурации интерфейса OpenOCD (без `.cfg`); `custom` — свой командой через `upload_command`/`upload_flags` |
| `upload_speed` | 500 | частота интерфейса JTAG, кГц |
| `board_build.f_cpu` | `32000000L` | частота основного генератора; попадает в макрос `OSC_SYSTEM_VALUE` и в код HAL |
| `board_upload.maximum_size` | 8192 | контроль максимального размера программы (байты); полезно при размещении во внешней памяти |
| `custom_uploader_flags` | пусто | дополнительные аргументы скрипту `mik32_upload.py` (new в v0.6.0) |
| `debug_tool` | — | выбор отладчика для отладочной сессии (с v0.6.0 привязан к `debug_tool`, а не копирует `upload_protocol`) |

Примеры:

```ini
upload_protocol = jlink
board_build.ldscript = spifi
board_build.f_cpu = 4000000L
board_upload.maximum_size = 4194304
upload_speed = 3200
```

---

## 5. Сборка

### 5.1 Тулчейн и флаги

Используется тулчейн PlatformIO `toolchain-riscv` с префиксом **`riscv-none-elf`**
(`riscv-none-elf-gcc`, `-g++`, `-objcopy`, `-size` и т.д.).

Флаги (из `builder/frameworks/_bare.py`, применяются и при сборке без фреймворка):

| Группа | Значения |
|---|---|
| Архитектура | `-march=rv32imc_zicsr_zifencei -mabi=ilp32 -mcmodel=medlow` |
| Оптимизация | `-Os -g3 -Wall -fsigned-char -ffunction-sections` |
| C | `-std=gnu11` |
| C++ | `-std=gnu++17 -fabi-version=0 -fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-threadsafe-statics` |
| Линковка | `-nostartfiles`, `-Wl,--gc-sections,-u,_sbrk_r`, карта `-Map=firmware.map` |
| Макросы | `MIK32V2` (из `build.mcu`), `OSC_SYSTEM_VALUE=<f_cpu>` |

Сборка с фреймворком (`builder/frameworks/mik32v2-sdk.py`) добавляет в пути
заголовков: `shared/include`, `shared/periphery`, `shared/runtime`,
`shared/libs`, `hal/core/Include`, `hal/peripherals/Include`,
`hal/utilities/Include`; собирает статические библиотеки: `runtime`
(стартовый файл `crt0.S`), `libs` (низкоуровневые библиотеки), `hal_core`,
`hal_peripherals`, `hal_utilities`.

### 5.2 Цели и артефакты

| Цель PlatformIO | Результат |
|---|---|
| по умолчанию (`buildprog`) | `.elf` → `.hex` (Intel HEX через `objcopy -O ihex`) |
| `buildbin` | `.bin` (raw) |
| `size` | вывод `riscv-none-elf-size -A -d` |
| `nobuild` | сборка без компиляции (только существование целей) |

Размер программы PlatformIO считает по секциям `.startup .ram_text .text
.preinit_array .init_array .fini_array .tdata .data .sdata .srodata`;
данные — по `.ram_text .tdata .tbss .data .sdata .srodata .sbss .bss`.
Имя прошивки по умолчанию — `firmware`.

### 5.3 Память и скрипты линковки

Из `shared/include/mik32_memory_map.h` и `shared/ldscripts/`:

| Область | Адрес | Объём | Использование |
|---|---|---|---|
| BOOT | `0x00000000` | 16 КБ | загрузочная область (в hex-файле — по `--boot-mode` загрузчика) |
| EEPROM | `0x01000000` | 8 КБ | внутренняя память программы (ldscript `eeprom.ld`, RX) |
| RAM | `0x02000000` | 16 КБ | данные/стек (RWX); `__stack_size` по умолчанию 1024 байт |
| SPIFI | `0x80000000` | окно 2 ГБ | внешняя флеш, XIP-выполнение (ldscript `spifi.ld`) |

Общее описание секций — в `shared/ldscripts/sections.lds`; варианты
разметки (`eeprom.ld`, `ram.ld`, `spifi.ld`) выбирают регион `REGION_TEXT`.

---

## 6. Загрузка программы (tool-mik32-uploader v0.4.0)

Прошивка выполняется скриптом `mik32_upload.py` через **OpenOCD**
(подключение к Tcl-серверу OpenOCD, порт 6666; OpenOCD может быть запущен
скриптом автоматически — флаг `--run-openocd`).

Что умеет загрузчик (по README и коду):

- запись программы в **ОЗУ**, **EEPROM** и **внешнюю flash по SPIFI**;
  тип памяти выбирается **по адресам байт в hex-файле**, поэтому важна
  правильная разметка секций из ld-скрипта;
- поддержка NOR-флеш, совместимых с серией **W25**, объёмом до 16 МБ
  (24-битная адресация); режим QuadSPI — флаг `--use-quad-spi`;
- драйверы прошивки, размещаемые в ОЗУ: проекты `upload-drivers/jtag-eeprom` и
  `upload-drivers/jtag-spifi` (отключить — `--no-driver`);
- `--boot-mode {undefined,eeprom,ram,spifi}` — какой тип памяти отображается
  на загрузочную область (по умолчанию `undefined` — данные загрузочной
  области из hex отбрасываются);
- `--post-action` — команды OpenOCD после прошивки (по умолчанию `reset run`);
- `--mcu-type {MIK32V0,MIK32V2}` (по умолчанию MIK32V2), `--adapter-speed`
  (кГц), пути к openocd/scripts/interface/target, `--log-path`, `--open-console`.

Скрипты OpenOCD в комплекте (`tool-mik32-uploader/openocd-scripts/`):

- интерфейсы: `interface/ftdi/mikron-link.cfg`,
  `interface/ftdi/mikron-development-board.cfg`, `interface/ftdi/eljtag.cfg`,
  `interface/start-link.cfg`;
- целевой контроллер: `target/mik32.cfg`;
- `include_eeprom.tcl`.

Платформа ищет конфигурацию интерфейса по протоколу в каталогах скриптов
загрузчика, затем в каталогах OpenOCD (`platform.py:
get_interface_config_path`); если файл не найден — выводит
`Upload interface <name> not found!`.

Требования к окружению (README загрузчика): Windows ≥ 7 / macOS ≥ 10.9 / Linux,
Python ≥ 3.8, OpenOCD ≥ 0.11.0.

---

## 7. Отладка

- Отладочный сервер — `tool-openocd`; аргументы: `-f <interface.cfg>
  -f target/mik32.cfg`, скорость JTAG — `adapter_speed` (по умолчанию 500,
  в манифестах плат 3200 кГц).
- Дополнительные команды сессии (`platform.py`):
  `set mem inaccessible-by-default off`, `set arch riscv:rv32`,
  `mem 0x01000000 0x01002000 ro`, `mem 0x80000000 0xffffffff ro`,
  `set remotetimeout 10`, `set remote hardware-breakpoint-limit 2`.
- Для просмотра регистров в отладчике используется SVD-описание
  `platforms/mik32/misc/svd/mik32v2.svd` (в v0.6.0 исправлены описания
  регистров/режимов доступа, поля `RRTC_TIME.DOW`, смещение `TSENS_CONTINUOUS`,
  адреса `I2C RXDR/TXDR`, поля источников тактирования `TIMER32`; формат
  бинарных чисел приведён к Support embsysregview).

---

## 8. История версий платформы (по CHANGELOG.md)

| Версия | Дата | Ключевые изменения |
|---|---|---|
| **v0.6.0** | 2026-09-21 | опция `custom_uploader_flags`; отладчик привязан к `debug_tool`; макрос `MIK32V2` сохраняется при сборке; исправления SVD (перечислены в §7); исправлено вычисление размера программы; удалена поддержка MIK32V0; примеры обновлены до v0.2.0 |
| v0.5.0 | 2025-03-17 | поддержка учебной отладочной платы; сборка без framework; исправлен выбор ld-скрипта по произвольному пути; остановка сборки при ненайденном ld-скрипте |
| v0.4.0 | 2024-11-05 | поддержка платы START-MIK32-V1 |
| v0.3.0 | 2024-08-14 | SVD-описание регистров; настройка скорости загрузки/отладки; USB Blaster; макрос `OSC_SYSTEM_VALUE` из `f_cpu`; поддержка Linux; примеры в составе платформы |

История framework-mik32v2-sdk: v0.3.0 (2026-09-21) — обновление HAL и shared
до v0.2.0; v0.2.2 (2025-03-17) — HAL/shared до v0.1.3.