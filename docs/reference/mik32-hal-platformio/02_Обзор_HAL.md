# Обзор официального HAL MIK32V2 (framework-mik32v2-sdk v0.3.0)

> Официальная библиотека микроконтроллера MIK32V2 (К1948ВК018 «АМУР»,
> АО «Микрон») для PlatformIO. Пакет `framework-mik32v2-sdk` v0.3.0
> (2026-09-21) содержит HAL и shared v0.2.0. Язык — C (gnu11), часть
> кода — ассемблер (стартовый файл). Объём: ~15,5 тыс. строк C в HAL.
>
> Источник истины — исходный код в `mik32-platformio-0.6.0/packages/
> framework-mik32v2-sdk/`. Детальное описание каждого модуля — в разделах
> 03–08 настоящего справочника.

---

## 1. Структура пакета

```
framework-mik32v2-sdk/
├── hal/                        # библиотеки периферийных блоков
│   ├── core/                   # системный таймер ядра SCR1
│   │   ├── Include/mik32_hal_scr1_timer.h
│   │   └── Source/mik32_hal_scr1_timer.c
│   ├── peripherals/            # основная часть HAL (20 модулей)
│   │   ├── Include/mik32_hal*.h
│   │   └── Source/mik32_hal*.c
│   └── utilities/              # поддержка внешних устройств
│       ├── Include/mik32_hal_spifi_w25.h      #flash W25xx по SPIFI
│       ├── Include/mik32_hal_spifi_psram.h    #PSRAM по SPIFI
│       ├── Include/mik32_hal_ssd1306.h        #OLED-дисплей SSD1306
│       └── Source/…
└── shared/                     # регистры, карта памяти, runtime
    ├── include/                # заголовки ядра
    │   ├── mik32_memory_map.h  # карта памяти, маски тактирования, линии EPIC и DMA
    │   ├── mik32_pinmap.h      # карта выводов PORT/PIN/DIO
    │   ├── csr.h, riscv_csr_encoding.h, scr1_csr_encoding.h, scr1_specific.h
    ├── periphery/              # описания регистров периферии (typedef struct + адреса)
    ├── libs/                   # низкоуровневые библиотеки
    │   ├── mik32_ll_gpio.h     # LL-слой GPIO (заголовочный)
    │   ├── mik32_ll_spifi.h/.c # LL-слой SPIFI
    │   ├── uart_lib.h/.c       # буферный ввод/вывод UART
    │   ├── xprintf.h/.c        # компактный printf
    │   └── syscalls.c          # системные вызовы newlib
    ├── runtime/crt0.S          # стартовый файл
    └── ldscripts/              # eeprom.ld, ram.ld, spifi.ld, sections.lds
```

Три слоя абстракции:

1. **`shared/periphery/`** — прямое описание регистров: структуры
   `*_TypeDef` с полями-разрядами и макросы базовых адресов
   (`GPIO_0`, `UART_0`, `TIMER16_0`, …). Используется LL-библиотеками и
   может применяться напрямую.
2. **`hal/peripherals/` + `hal/core/`** — HAL: функции инициализации и
   работы с периферией (`HAL_<модуль>_*`), единый тип возврата
   `HAL_StatusTypeDef`.
3. **`hal/utilities/`** — готовые драйверы внешних устройств
   (flash W25, PSRAM, дисплей SSD1306).

---

## 2. Общие соглашения и типы

Из `mik32_hal_def.h` и `mik32_hal.h`:

```c
typedef enum HAL_StatusTypeDef {
    HAL_OK       = 0x00U,   // успех
    HAL_ERROR    = 0x01U,   // ошибка
    HAL_BUSY     = 0x02U,   // занято
    HAL_TIMEOUT  = 0x03U    // тайм-аут
} HAL_StatusTypeDef;

#define HAL_PIN_MASK  0xFFFF   // маска вывода в пределах порта
#define HAL_PORT_S    16       // сдвиг номера порта (порт = номер / 16)
```

Служебные макросы размещения кода/обработчиков:

```c
#define RAM_ATTR __attribute__((section(".ram_text")))             // код во flash с копированием в ОЗУ
#define INT_ATTR __attribute__((noinline, interrupt, section(".trap_text"))) // обработчик прерываний
```

Константы тактирования по умолчанию (переопределяются проектом/платформой):

| Макрос | Значение | Смысл |
|---|---|---|
| `OSC_SYSTEM_VALUE` | 32 000 000 | частота основного внешнего генератора (задаётся платформой из `board_build.f_cpu`) |
| `OSC_CLOCK_VALUE` | 32 768 | частота часового внешнего генератора |
| `HSI_VALUE` | 32 000 000 | частота основного внутреннего генератора |
| `LSI_VALUE` | 32 768 | частота часового внутреннего генератора |

---

## 3. Базовый API (`mik32_hal.h` / `mik32_hal.c`)

| Прототип | Назначение |
|---|---|
| `HAL_StatusTypeDef HAL_Init()` | инициализация HAL (вызывается первой) |
| `void HAL_MspInit()` | слабое место для инициализации пользователем (тактирование, пины) |
| `void HAL_ProgramDelayMs(uint32_t time_ms)` | программная задержка в мс (не зависит от таймеров) |
| `void HAL_ProgramDelayUs(uint32_t time_us)` | программная задержка в мкс |
| `uint32_t HAL_Micros()` | системное время, мкс (по умолчанию заглушка — см. пример `HAL_System_Time`) |
| `uint32_t HAL_Millis()` | системное время, мс (по умолчанию заглушка) |
| `void HAL_DelayMs(uint32_t time_ms)` | задержка, мс |
| `void HAL_DelayUs(uint32_t time_us)` | задержка, мкс |

> По README примеров: временные задержки по умолчанию реализованы циклом
> с изменяемым количеством проходов, а `HAL_Micros()/HAL_Millis()`
> возвращают 0; для реального времени нужно переопределить функции
> системных часов, используя Timer16/Timer32 или таймер SCR1.

---

## 4. Карта памяти и адреса периферии

Из `shared/include/mik32_memory_map.h` (значения соответствуют таблице
регистров технического описания):

### 4.1 Область памяти

| Область | База | Размер |
|---|---|---|
| BOOT (загрузочная) | `0x00000000` | 16 КБ |
| EEPROM (внутренняя, программа) | `0x01000000` | 8 КБ |
| RAM | `0x02000000` | 16 КБ |
| SPIFI (окно внешней флеш) | `0x80000000` | 2 ГБ |

### 4.2 Базовые адреса периферийных блоков

| Макрос адреса | Значение | Блок |
|---|---|---|
| `DMA_CONFIG_BASE_ADDRESS` | `0x00040000` | конфигуратор DMA |
| `PM_BASE_ADDRESS` | `0x00050000` | менеджер питания/тактирования |
| `EPIC_BASE_ADDRESS` | `0x00050400` | контроллер прерываний |
| `TIMER32_0_BASE_ADDRESS` | `0x00050800` | таймер 32 бит №0 |
| `PAD_CONFIG_BASE_ADDRESS` | `0x00050C00` | настройка выводов |
| `WDT_BUS_BASE_ADDRESS` | `0x00051000` | сторожевой таймер шины |
| `OTP_BASE_ADDRESS` | `0x00051400` | OTP-память |
| `PVD_CONTROL_BASE_ADDRESS` | `0x00051800` | контроль напряжения питания |
| `WU_BASE_ADDRESS` | `0x00060000` | пробуждение (wake-up) |
| `RTC_BASE_ADDRESS` | `0x00060400` | часы реального времени |
| `BOOT_MANAGER_BASE_ADDRESS` | `0x00060800` | менеджер загрузки |
| `SPIFI_CONFIG_BASE_ADDRESS` | `0x00070000` | конфигуратор SPIFI |
| `EEPROM_REGS_BASE_ADDRESS` | `0x00070400` | регистры EEPROM |
| `CRYPTO_BASE_ADDRESS` | `0x00080000` | криптографический блок |
| `CRC_BASE_ADDRESS` | `0x00080400` | CRC32 |
| `WDT_BASE_ADDRESS` | `0x00081000` | сторожевой таймер |
| `UART_0_BASE_ADDRESS` | `0x00081400` | USART №0 |
| `UART_1_BASE_ADDRESS` | `0x00081800` | USART №1 |
| `TIMER16_0_BASE_ADDRESS` | `0x00081C00` | таймер 16 бит №0 |
| `TIMER16_1_BASE_ADDRESS` | `0x00082000` | таймер 16 бит №1 |
| `TIMER16_2_BASE_ADDRESS` | `0x00082400` | таймер 16 бит №2 |
| `TIMER32_1_BASE_ADDRESS` | `0x00082800` | таймер 32 бит №1 |
| `TIMER32_2_BASE_ADDRESS` | `0x00082C00` | таймер 32 бит №2 |
| `SPI_0_BASE_ADDRESS` | `0x00083000` | SPI №0 |
| `SPI_1_BASE_ADDRESS` | `0x00083400` | SPI №1 |
| `I2C_0_BASE_ADDRESS` | `0x00083800` | I2C №0 |
| `I2C_1_BASE_ADDRESS` | `0x00083C00` | I2C №1 |
| `GPIO_0_BASE_ADDRESS` | `0x00084000` | GPIO порт 0 |
| `GPIO_1_BASE_ADDRESS` | `0x00084400` | GPIO порт 1 |
| `GPIO_2_BASE_ADDRESS` | `0x00084800` | GPIO порт 2 |
| `GPIO_IRQ_BASE_ADDRESS` | `0x00084C00` | прерывания GPIO |
| `ANALOG_REG_BASE_ADDRESS` | `0x00085000` | аналоговые регистры (АЦП/ЦАП/датчик) |
| `SCR1_TIMER_BASE_ADDRESS` | `0x00490000` | таймер ядра SCR1 |

Шаг адресов APB-периферии — `0x400` (`APB_PERIPH_STEP`).

Каждому блоку соответствует макрос-указатель на структуру регистров:
`GPIO_0`, `UART_0`, `TIMER16_0`, `EPIC`, `PM`, `DMA_CONFIG` и т.д.
(например, `GPIO_0->DATA` — обращение к регистру данных порта 0).

---

## 5. Линии прерываний (EPIC) и запросы DMA

### 5.1 Номера линий прерываний EPIC

| № | Линия | № | Линия |
|---:|---|---:|---|
| 0 | TIMER32_0 | 16 | EEPROM |
| 1 | UART_0 | 17 | WDT (домен 3) |
| 2 | UART_1 | 18 | WDT SPIFI |
| 3 | SPI_0 | 19 | WDT EEPROM |
| 4 | SPI_1 | 20 | DMA |
| 5 | GPIO_IRQ | 21 | FREQ_MON (монитор частоты) |
| 6 | I2C_0 | 22 | PVD AVCC недопорог |
| 7 | I2C_1 | 23 | PVD AVCC перепорог |
| 8 | WDT | 24 | PVD VCC недопорог |
| 9 | TIMER16_0 | 25 | PVD VCC перепорог |
| 10 | TIMER16_1 | 26 | BATTERY_NON_GOOD |
| 11 | TIMER16_2 | 27 | BOR |
| 12 | TIMER32_1 | 28 | TSENS |
| 13 | TIMER32_2 | 29 | ADC |
| 14 | SPIFI | 30 | DAC0 |
| 15 | RTC | 31 | DAC1 |

### 5.2 Линии запросов DMA

| № | Запрос | № | Запрос |
|---:|---|---:|---|
| 0 | UART_0 | 7 | SPIFI |
| 1 | UART_1 | 8 | TIMER32_1 |
| 2 | CRYPTO | 9 | TIMER32_2 |
| 3 | SPI_0 | 10 | DAC0 |
| 4 | SPI_1 | 11 | DAC1 |
| 5 | I2C_0 | 12 | TIMER32_0 |
| 6 | I2C_1 | | |

### 5.3 Тактирование (блок PM)

Отдельные маски включения/выключения часов по шинам: AHB (CPU, EEPROM,
RAM, SPIFI, TCB, DMA, CRYPTO, CRC32), APB-M (PM, EPIC, TIMER32_0,
PAD_CONFIG, WDT_BUS, OTP, PVD_CONTROL, WU, RTC), APB-P (WDT, UART_0/1,
TIMER16_0/1/2, TIMER32_1/2, SPI_0/1, I2C_0/1, GPIO_0/1/2, ANALOG_REGS,
GPIO_IRQ). Для каждого таймера задан индекс входа мультиплексора PM
(TIMER32_0/1/2 → 0/1/2; TIMER16_0/1/2 → 3/4/5) — выбор источника
тактирования таймера.

---

## 6. Стартовый файл и линковка

### 6.1 `shared/runtime/crt0.S`

Последовательность `_start` (секция `.startup`):

1. небольшой стартовый цикл задержки (128 000 итераций);
2. инициализация стека (`__C_STACK_TOP__`) и глобального указателя;
3. копирование imagen данных `.data` из flash в ОЗУ
   (`__DATA_IMAGE_START__..__DATA_IMAGE_END__` → `__DATA_START__`);
4. обнуление `.bss` (`__SBSS_START__..__BSS_END__`);
5. запись `mtvec = __TRAP_TEXT_START__`;
6. вызов `SmallSystemInit` (копирует `.ram_text` из flash в ОЗУ —
   слабая символ-заглушка, может быть переопределён), затем `SystemInit`
   (по умолчанию пустая, переопределяется проектом), `__libc_init_array`,
   `main`, `__libc_fini_array` и цикл `wfi`.

Обработка исключений: `trap_entry` (секция `.trap_text`) →
`raw_trap_handler` сохраняет регистры x1–x31 на стеке (124 байта),
вызывает `trap_handler` (слабый символ; по умолчанию — бесконечный цикл,
определяется пользователем), восстанавливает регистры и выполняет `mret`.

Адресация в crt0 абсолютная (`lui/addi`), чтобы код старта мог
выполняться с любого адреса (важно для XIP из SPIFI).

### 6.2 Скрипты линковки

- `sections.lds` — общее описание секций (`.startup`, `.ram_text`,
  `.text`, `.data`, `.bss`, `.trap_text` и образы для копирования);
- `eeprom.ld` — REGION_TEXT = eeprom (0x01000000, 8 КБ);
- `ram.ld` — REGION_TEXT = ram (0x02000000, 16 КБ);
- `spifi.ld` — REGION_TEXT = spifi (0x80000000, окно 2 ГБ,
  выравнивание секций 16);
- `__stack_size` по умолчанию 1024 байта (можно задать `-Wl,--defsym`).

Выбор: `board_build.ldscript = eeprom|spifi|ram` (см. раздел 01).

---

## 7. Как HAL подключается в проекте PlatformIO

Скрипт `builder/frameworks/mik32v2-sdk.py` автоматически:

- добавляет каталоги заголовков: `shared/include`, `shared/periphery`,
  `shared/runtime`, `shared/libs`, `hal/core/Include`,
  `hal/peripherals/Include`, `hal/utilities/Include`;
- собирает и линкует статические библиотеки: `runtime`, `libs`,
  `hal_core`, `hal_peripherals`, `hal_utilities`;
- находит ld-скрипт: сначала в каталоге проекта, затем в
  `shared/ldscripts/`; при отсутствии — прерывает сборку с ошибкой.

Достаточно `#include "mik32_hal.h"` — он подтянет `mik32_hal_def.h`
и `mik32_hal_pcc.h`; остальные модули подключаются по имени,
например `#include "mik32_hal_gpio.h"`.

---

## 8. Карта модулей HAL → разделы документации

| Модуль (заголовочный файл) | Что описывает | Раздел |
|---|---|---|
| `mik32_hal_gpio.h`, `mik32_hal_irq.h`, `mik32_hal_scr1_timer.h` | GPIO, PAD_CONFIG, прерывания, карта выводов, системный таймер ядра | [03](03_HAL_GPIO_и_прерывания.md) |
| `mik32_hal_usart.h`, `mik32_hal_i2c.h` | последовательные интерфейсы | [04](04_HAL_USART_и_I2C.md) |
| `mik32_hal_spi.h`, `mik32_hal_spifi.h`, `mik32_hal_spifi_w25.h`, `mik32_hal_spifi_psram.h`, `mik32_ll_spifi.h` | SPI, SPIFI, внешняя память | [05](05_HAL_SPI_и_SPIFI.md) |
| `mik32_hal_timer16.h`, `mik32_hal_timer32.h`, `mik32_hal_rtc.h` | таймеры и часы | [06](06_HAL_таймеры_и_RTC.md) |
| `mik32_hal_adc.h`, `mik32_hal_dac.h`, `mik32_hal_tsens.h`, `mik32_hal_wdt.h`, `mik32_hal_pcc.h` | аналог, WDT, тактирование | [07](07_HAL_АЦП_ЦАП_TSENS_WDT_PCC.md) |
| `mik32_hal_dma.h`, `mik32_hal_crc32.h`, `mik32_hal_crypto.h`, `mik32_hal_otp.h`, `mik32_hal_eeprom.h`, `mik32_hal_ssd1306.h` | DMA, CRC, ГОСТ-крипто, память, дисплей | [08](08_HAL_DMA_крипто_память_утилиты.md) |