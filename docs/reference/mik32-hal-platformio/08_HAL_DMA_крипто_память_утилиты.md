# DMA, CRC32, криптография, OTP, EEPROM, утилиты

Раздел описывает модули HAL микроконтроллеров MIK32V2 (К1948ВК018, АО «Микрон»): контроллер прямого доступа к памяти (DMA), аппаратный блок CRC32, криптографический блок (алгоритмы «Кузнечик», «Магма», AES), одноразовую память OTP, встроенную EEPROM, драйвер OLED-дисплея SSD1306 и вспомогательные библиотеки `uart_lib` / `xprintf`.

Файлы, на которых основан раздел:
- `hal/peripherals/Include/mik32_hal_dma.h` + `Source/mik32_hal_dma.c`
- `hal/peripherals/Include/mik32_hal_crc32.h` + `Source/mik32_hal_crc32.c`
- `hal/peripherals/Include/mik32_hal_crypto.h` + `Source/mik32_hal_crypto.c`
- `hal/peripherals/Include/mik32_hal_otp.h` + `Source/mik32_hal_otp.c`
- `hal/peripherals/Include/mik32_hal_eeprom.h` + `Source/mik32_hal_eeprom.c`
- `hal/utilities/Include/mik32_hal_ssd1306.h` + `Source/mik32_hal_ssd1306.c`
- `shared/periphery/dma_config.h`, `crc.h`, `crypto.h`, `otp.h`, `eeprom.h`
- `shared/libs/uart_lib.h/.c`, `xprintf.h/.c`

---

## 1. DMA (mik32_hal_dma)

### 1.1. Назначение

Контроллер ПДП (DMA) MIK32V2 имеет **4 канала** (`DMA_CHANNEL_COUNT = 4` в `shared/periphery/dma_config.h`). Каждый канал самостоятельно настраивает адреса источника (`SRC`) и назначения (`DST`), длину пересылки и режимы работы. Режим адресации каждой стороны канала независимо выбирается между памятью и периферией (`DMA_CHANNEL_MODE_MEMORY` / `DMA_CHANNEL_MODE_PERIPHERY`), за счёт чего поддерживаются направления:

- память → память;
- память → периферия;
- периферия → память;
- периферия → периферия.

При совпадении приоритетов каналов **меньший номер канала является более приоритетным** (комментарии к `HAL_DMA_ChannelIndexTypeDef` и `HAL_DMA_ChannelPriorityTypeDef`). Арбитраж выбора канала происходит за два такта удержания линии запроса: если одновременно поступают несколько запросов ПДП, схема арбитража выбирает наиболее приоритетную линию запроса в соответствии с программной установкой каждого из каналов.

Аппаратные регистры описаны в `dma_config.h` (`DMA_CHANNEL_TypeDef`): `DST` (смещение 0x00), `SRC` (0x04), `LEN` (0x08), `CFG` (0x0C); общий регистр `CONFIG_STATUS` (0x40) — в `DMA_CONFIG_TypeDef` (массив `CHANNELS[4]` + `CONFIG_STATUS`).

### 1.2. Константы

| Константа | Значение | Назначение |
|---|---|---|
| `DMA_TIMEOUT_DEFAULT` | 1000000 | Стандартная задержка для ожидания timeout (`HAL_DMA_Wait`). |
| `DMA_CHANNEL_COUNT` | 4 | Количество каналов (из `dma_config.h`). |

### 1.3. Перечисления (полные)

#### HAL_DMA_CurrentValueTypeDef — чтение текущего статуса канала

Позволяет выбрать, что возвращают регистры при считывании:

| Значение | Код | Назначение (комментарии из кода) |
|---|---|---|
| `DMA_CURRENT_VALUE_ENABLE` | 0 | Текущие значения. При разрешении чтения текущего статуса канала регистры CHx_DST, CHx_SRC, CHx_LEN возвращают текущие значения, а в CHx_CFG при считывании меняются битовые поля. |
| `DMA_CURRENT_VALUE_DISABLE` | 1 | Значения при настройке. Регистры возвращают значения при настройке. |

#### HAL_DMA_ChannelIndexTypeDef — номер канала

| Значение | Код |
|---|---|
| `DMA_CHANNEL_0` | 0 |
| `DMA_CHANNEL_1` | 1 |
| `DMA_CHANNEL_2` | 2 |
| `DMA_CHANNEL_3` | 3 |

#### HAL_DMA_ChannelPriorityTypeDef — приоритет канала

| Значение | Код | Назначение |
|---|---|---|
| `DMA_CHANNEL_PRIORITY_LOW` | 0b00 | Низкий приоритет. |
| `DMA_CHANNEL_PRIORITY_MEDIUM` | 0b01 | Средний приоритет. |
| `DMA_CHANNEL_PRIORITY_HIGH` | 0b10 | Высокий приоритет. |
| `DMA_CHANNEL_PRIORITY_VERY_HIGH` | 0b11 | Высший приоритет. |

#### HAL_DMA_ChannelModeTypeDef — режим адресации источника или назначения

| Значение | Код | Назначение |
|---|---|---|
| `DMA_CHANNEL_MODE_PERIPHERY` | 0 | Режим адреса — периферия. |
| `DMA_CHANNEL_MODE_MEMORY` | 1 | Режим адреса — память. |

#### HAL_DMA_ChannelIncTypeDef — инкремент адреса

| Значение | Код | Назначение |
|---|---|---|
| `DMA_CHANNEL_INC_DISABLE` | 0 | Адрес не инкрементируется. |
| `DMA_CHANNEL_INC_ENABLE` | 1 | Адрес инкрементируется. |

#### HAL_DMA_ChannelSizeTypeDef — разрядность адреса

`@warning` из кода: разрядность должна быть кратна количеству байт пересылки (LEN).

| Значение | Код | Назначение |
|---|---|---|
| `DMA_CHANNEL_SIZE_BYTE` | 0 | Байт. |
| `DMA_CHANNEL_SIZE_HALFWORD` | 1 | Полуслово. |
| `DMA_CHANNEL_SIZE_WORD` | 2 | Слово. |

#### HAL_DMA_ChannelRequestTypeDef — периферийные линии источника или назначения

| Значение | Код |
|---|---|
| `DMA_CHANNEL_USART_0_REQUEST` | 0 |
| `DMA_CHANNEL_USART_1_REQUEST` | 1 |
| `DMA_CHANNEL_CRYPTO_REQUEST` | 2 |
| `DMA_CHANNEL_SPI_0_REQUEST` | 3 |
| `DMA_CHANNEL_SPI_1_REQUEST` | 4 |
| `DMA_CHANNEL_I2C_0_REQUEST` | 5 |
| `DMA_CHANNEL_I2C_1_REQUEST` | 6 |
| `DMA_CHANNEL_SPIFI_REQUEST` | 7 |
| `DMA_CHANNEL_TIMER32_1_REQUEST` | 8 |
| `DMA_CHANNEL_TIMER32_2_REQUEST` | 9 |
| `DMA_CHANNEL_TIMER32_0_REQUEST` | 10 — только для MIK32V0 (`#ifdef MIK32V0`) |
| `DMA_CHANNEL_DAC_0_REQUEST` | 10 — для MIK32V2 |
| `DMA_CHANNEL_DAC_1_REQUEST` | 11 — для MIK32V2 |
| `DMA_CHANNEL_TIMER32_0_REQUEST` | 12 — для MIK32V2 |

Обратите внимание: набор линий зависит от варианта контроллера — в `mik32_hal_dma.h` ветвление `#ifdef MIK32V0 / #else // MIK32V2`.

#### HAL_DMA_ChannelACKTypeDef — логика с откликом

Используется при работе с Timer32 (комментарий в коде). При работе логики с откликом пакет данных передается каждый раз при переполнении таймера. Если работа с откликом запрещена, то все пакеты передаются сразу после первого переполнения таймера.

| Значение | Код | Назначение |
|---|---|---|
| `DMA_CHANNEL_ACK_DISABLE` | 0 | Работа логики с откликом запрещена. |
| `DMA_CHANNEL_ACK_ENABLE` | 1 | Работа логики с откликом разрешена. |

#### HAL_DMA_IRQTypeDef — разрешение прерываний

Используется при настройке глобального прерывания DMA, прерывания DMA при возникновении ошибки и локального прерывания при завершении работы канала.

| Значение | Код | Назначение |
|---|---|---|
| `DMA_IRQ_DISABLE` | 0 | Прерывание запрещено. |
| `DMA_IRQ_ENABLE` | 1 | Прерывание разрешено. |

### 1.4. Структуры (все поля)

#### DMA_ChannelInitHandleTypeDef — настройки канала DMA

| Поле | Тип | Описание (по комментариям) |
|---|---|---|
| `Channel` | `HAL_DMA_ChannelIndexTypeDef` | Номер канала (`HAL_DMA_ChannelIndexTypeDef`). |
| `Priority` | `HAL_DMA_ChannelPriorityTypeDef` | Приоритет канала. |
| `ReadMode` | `HAL_DMA_ChannelModeTypeDef` | Режим адресации источника: `DMA_CHANNEL_MODE_PERIPHERY` или `DMA_CHANNEL_MODE_MEMORY`. |
| `ReadInc` | `HAL_DMA_ChannelIncTypeDef` | Наличие инкремента адреса источника. |
| `ReadSize` | `HAL_DMA_ChannelSizeTypeDef` | Разрядность адреса источника. `@warning` Разрядность должна быть кратна количеству байт пересылки (LEN + 1). |
| `ReadAck` | `HAL_DMA_ChannelACKTypeDef` | Разрешение работы логики с откликом для адресата источника. |
| `ReadBurstSize` | `uint32_t` | Количество байт в пакете. Определяется как 2^{ReadBurstSize}. `@warning` Количество байт в пакете должно быть кратно ReadSize. |
| `ReadRequest` | `HAL_DMA_ChannelRequestTypeDef` | Выбор периферийной линии источника при `ReadMode = DMA_CHANNEL_MODE_PERIPHERY`. |
| `WriteMode` | `HAL_DMA_ChannelModeTypeDef` | Режим адресации назначения. |
| `WriteInc` | `HAL_DMA_ChannelIncTypeDef` | Наличие инкремента адреса назначения. |
| `WriteSize` | `HAL_DMA_ChannelSizeTypeDef` | Разрядность адреса назначения. `@warning` Разрядность должна быть кратна количеству байт пересылки (LEN + 1). |
| `WriteAck` | `HAL_DMA_ChannelACKTypeDef` | Разрешение работы логики с откликом для адресата назначения. |
| `WriteBurstSize` | `uint32_t` | Количество байт в пакете. Определяется как 2^{WriteBurstSize}. `@warning` Количество байт в пакете должно быть кратно WriteSize. |
| `WriteRequest` | `HAL_DMA_ChannelRequestTypeDef` | Выбор периферийной линии назначения (в комментарии заголовка указано «при ReadMode = DMA_CHANNEL_MODE_PERIPHERY»). |

#### DMA_InitTypeDef — структура для инициализации DMA

| Поле | Тип | Описание |
|---|---|---|
| `Instance` | `DMA_CONFIG_TypeDef *` | Базовый адрес регистров DMA; может иметь значение `DMA_CONFIG`. |
| `CurrentValue` | `HAL_DMA_CurrentValueTypeDef` | Разрешение/запрет чтения текущего статуса канала (см. `HAL_DMA_CurrentValueTypeDef`). |

#### DMA_ChannelHandleTypeDef — структура для инициализации канала

| Поле | Тип | Описание |
|---|---|---|
| `dma` | `DMA_InitTypeDef *` | Указатель на структуру для инициализации DMA. |
| `ChannelInit` | `DMA_ChannelInitHandleTypeDef` | Настройки канала DMA. |

### 1.5. Внутренние буферы драйвера

В `mik32_hal_dma.c` используются две статические переменные (обе помечены `@warning` «Не следует изменять значение данной переменной»):

- `CFGWriteBuffer[4]` — хранит последнее записанное значение в регистр CHx_CFG каждого канала;
- `ConfigStatusWriteBuffer` — хранит значение битовых полей CONFIG_STATUS[8:6] (маски очистки/разрешения прерываний).

Из-за этого драйвер поддерживает «тень» регистров в ОЗУ: функции, изменяющие `CFG` и `CONFIG_STATUS`, модифицируют эти буферы. Прямая запись в регистры в обход HAL может рассинхронизировать их с буферами.

### 1.6. Функции

| Функция | Прототип | Назначение | Параметры | Возврат |
|---|---|---|---|---|
| `HAL_DMA_MspInit` | `void HAL_DMA_MspInit(DMA_InitTypeDef* hdma)` | Weak-функция, включение тактирования модуля (`__HAL_PCC_DMA_CLK_ENABLE()`); может быть переопределена пользователем. (В комментарии заголовка функции в .c опечатка: «Включение тактирования модуля OTP».) | `hdma` — указатель на структуру инициализации DMA | void |
| `HAL_DMA_SetChannel` | `void HAL_DMA_SetChannel(DMA_ChannelHandleTypeDef *hdma_channel, HAL_DMA_ChannelIndexTypeDef ChannelIndex)` | Задать номер канала в структуре. | `hdma_channel`, `ChannelIndex` | void |
| `HAL_DMA_ClearLocalIrq` | `void HAL_DMA_ClearLocalIrq(DMA_InitTypeDef *hdma)` | Очистить все флаги локального прерывания (биты CLEAR_LOCAL_IRQ в CONFIG_STATUS). | `hdma` | void |
| `HAL_DMA_ClearGlobalIrq` | `void HAL_DMA_ClearGlobalIrq(DMA_InitTypeDef *hdma)` | Очистить флаг глобального прерывания. | `hdma` | void |
| `HAL_DMA_ClearErrorIrq` | `void HAL_DMA_ClearErrorIrq(DMA_InitTypeDef *hdma)` | Очистить флаг прерывания ошибки. | `hdma` | void |
| `HAL_DMA_ClearIrq` | `void HAL_DMA_ClearIrq(DMA_InitTypeDef *hdma)` | Очистить все флаги прерываний: локальные, глобальное, ошибки. | `hdma` | void |
| `HAL_DMA_SetCurrentValue` | `void HAL_DMA_SetCurrentValue(DMA_InitTypeDef *hdma, HAL_DMA_CurrentValueTypeDef CurrentValue)` | Задать разрешение чтения текущего статуса канала (бит CURRENT_VALUE в CONFIG_STATUS); сохраняет значение в структуре. | `hdma`, `CurrentValue` | void |
| `HAL_DMA_GlobalIRQEnable` | `void HAL_DMA_GlobalIRQEnable(DMA_InitTypeDef *hdma, HAL_DMA_IRQTypeDef Permission)` | Разрешить/запретить глобальное прерывание DMA (бит GLOBAL_IRQ_ENA). | `hdma`, `Permission` (`DMA_IRQ_ENABLE`/`DMA_IRQ_DISABLE`) | void |
| `HAL_DMA_ErrorIRQEnable` | `void HAL_DMA_ErrorIRQEnable(DMA_InitTypeDef *hdma, HAL_DMA_IRQTypeDef Permission)` | Разрешить/запретить прерывание ошибки DMA (бит ERROR_IRQ_ENA). | `hdma`, `Permission` | void |
| `HAL_DMA_LocalIRQEnable` | `void HAL_DMA_LocalIRQEnable(DMA_ChannelHandleTypeDef* hdma_channel, HAL_DMA_IRQTypeDef Permission)` | Разрешить/запретить локальное прерывание канала (бит IRQ_EN в CHx_CFG). Прерывание формируется, когда канал завершил задачу. | `hdma_channel`, `Permission` | void |
| `HAL_DMA_Init` | `HAL_StatusTypeDef HAL_DMA_Init(DMA_InitTypeDef *hdma)` | Инициализация DMA: проверка NULL, вызов `HAL_DMA_MspInit`, сброс `ConfigStatusWriteBuffer`, очистка всех флагов прерываний, применение `CurrentValue`. | `hdma` | `HAL_OK` при успехе, `HAL_ERROR` при `hdma == NULL` |
| `HAL_DMA_Wait` | `HAL_StatusTypeDef HAL_DMA_Wait(DMA_ChannelHandleTypeDef* hdma_channel, uint32_t Timeout)` | Ожидание готовности канала: опрос бита READY канала в CONFIG_STATUS до `Timeout` итераций. | `hdma_channel`, `Timeout` (стандартное значение `DMA_TIMEOUT_DEFAULT`) | `HAL_OK` — канал готов; `HAL_TIMEOUT` — не дождались |
| `HAL_DMA_GetChannelReadyStatus` | `int HAL_DMA_GetChannelReadyStatus(DMA_ChannelHandleTypeDef* hdma_channel)` | Статус готовности канала. | `hdma_channel` | 0 — канал занят, 1 — канал готов к работе |
| `HAL_DMA_GetChannelIrq` | `int HAL_DMA_GetChannelIrq(DMA_ChannelHandleTypeDef* hdma_channel)` | Статус локального прерывания канала (бит CHANNEL_IRQ). | `hdma_channel` | 0 — прерывания нет, 1 — прерывание есть |
| `HAL_DMA_GetBusError` | `int HAL_DMA_GetBusError(DMA_ChannelHandleTypeDef* hdma_channel)` | Статус канала при ошибках на шине (бит CHANNEL_BUS_ERROR). | `hdma_channel` | 0 — нет ошибки, 1 — есть ошибка |
| `HAL_DMA_ChannelDisable` | `void HAL_DMA_ChannelDisable(DMA_ChannelHandleTypeDef *hdma_channel)` | Принудительная остановка работы канала (сброс бита ENABLE в CHx_CFG). | `hdma_channel` | void |
| `HAL_DMA_ChannelEnable` | `void HAL_DMA_ChannelEnable(DMA_ChannelHandleTypeDef *hdma_channel)` | Инициализация (запуск) работы канала (установка бита ENABLE в CHx_CFG). | `hdma_channel` | void |
| `HAL_DMA_Start` | `void HAL_DMA_Start(DMA_ChannelHandleTypeDef *hdma_channel, void* Source, void* Destination, uint32_t Len)` | Запуск работы канала: запись SRC/DST/LEN и полного CFG из `ChannelInit`; бит ENABLE выставляется. | `hdma_channel`, `SRC` — адрес источника, `DST` — адрес назначения, `Len` — количество байт пересылки; **в значение следует записывать на 1 меньше числа пересылаемых байт** (для 8 байт — `Len = 7`) | void |

Замечание по заголовочному файлу: в `mik32_hal_dma.h` объявлена функция `int HAL_DMA_GetChannelCurrentValue(DMA_InitTypeDef *hdma);`, однако в `mik32_hal_dma.c` её реализация отсутствует.

### 1.7. Прерывания DMA

Аппаратные источники прерываний DMA (по `dma_config.h` и `mik32_hal_irq.h`):

1. **Локальное прерывание канала** — формируется, когда канал завершил задачу. Разрешается битом `IRQ_EN` (позиция 27) в регистре `CHx_CFG` через `HAL_DMA_LocalIRQEnable`. Флаги каналов читаются из `CONFIG_STATUS` (поля `DMA_STATUS_CHANNEL_IRQ_*`), очищаются записью в поле `CLEAR_LOCAL_IRQ` (биты 0–3).
2. **Глобальное прерывание DMA** — разрешается битом `GLOBAL_IRQ_ENA` (позиция `DMA_CHANNEL_COUNT + 2`) через `HAL_DMA_GlobalIRQEnable`; очищается полем `CLEAR_GLOBAL_IRQ` (бит 4).
3. **Прерывание ошибки** — разрешается битом `ERROR_IRQ_ENA` (позиция `DMA_CHANNEL_COUNT + 3`) через `HAL_DMA_ErrorIRQEnable`; очищается полем `CLEAR_ERROR_IRQ` (бит 5). Ошибку канала можно опросить через `HAL_DMA_GetBusError`.

В контроллере прерываний EPIC выделены линии DMA (см. `mik32_hal_irq.h`): маски `HAL_EPIC_DMA_GLB_ERR_MASK` (глобальное прерывание/ошибка), `HAL_EPIC_DMA_CHANNELS_MASK` (локальные прерывания каналов) и `HAL_EPIC_DMA_MASK` (номер линии `EPIC_DMA_INDEX = 20` из `mik32_memory_map.h`), а также макросы проверки `EPIC_CHECK_DMA()`, `EPIC_CHECK_DMA_GLB_ERR()`, `EPIC_CHECK_DMA_CHANNELS()`. Конкретные числовые значения индексов `EPIC_DMA_GLB_ERR_INDEX` и `EPIC_DMA_CHANNELS_INDEX` в просмотренных заголовках не определены — они используются в `mik32_hal_irq.h`, но их значения в предоставленных файлах не найдены.

Примеры типовых сценариев из кода не приведены; драйвер предоставляет как опрос статусов (`HAL_DMA_Wait`, `HAL_DMA_GetChannelIrq`), так и настройку прерываний.

---

## 2. CRC32 (mik32_hal_crc32)

### 2.1. Назначение и режим работы

Модуль CRC вычисляет контрольную сумму по аппаратным регистрам (`shared/periphery/crc.h`, `CRC_TypeDef`):

- регистр данных — объединение `DATA8` / `DATA16` / `DATA32` (смещение 0x00): запись байта, полуслова или слова запускает пересчёт;
- `POLY` (0x04) — 32-битное значение порождающего многочлена;
- `CTRL` (0x08) — управление:
  - `TOT[31:30]` — перестановка входных данных (RefIn);
  - `TOTR[29:28]` — перестановка выходных данных (RefOut);
  - `FXOR[26]` — инверсия результата (XorOut);
  - `WAS[25]` — режим записи регистра данных (1 — записывается начальное значение, 0 — записываются данные);
  - `BUSY[0]` — признак занятости (автомат вычисляет CRC).

Полином, стартовым значением и перестановками управляет пользователь; «готового» полинома по умолчанию драйвер не задаёт. В конце файла `mik32_hal_crc32.h` приведены закомментированные рецепты типовых вариантов (по комментариям кода):

| Вариант | Poly | Init | RefIn | RefOut | XorOut |
|---|---|---|---|---|---|
| CRC-32 | 0x04C11DB7 | 0xFFFFFFFF | `CRC_REFIN_TRUE` | `CRC_REFOUT_TRUE` | `CRC_OUTPUTINVERSION_ON` |
| CRC-32/BZIP2 | 0x04C11DB7 | 0xFFFFFFFF | `CRC_REFIN_FALSE` | `CRC_REFOUT_FALSE` | `CRC_OUTPUTINVERSION_ON` |
| CRC-32C | 0x1EDC6F41 | 0xFFFFFFFF | `CRC_REFIN_TRUE` | `CRC_REFOUT_TRUE` | `CRC_OUTPUTINVERSION_ON` |
| CRC-32D | 0xA833982B | 0xFFFFFFFF | `CRC_REFIN_TRUE` | `CRC_REFOUT_TRUE` | `CRC_OUTPUTINVERSION_ON` |
| CRC-32/JAMCRC | 0x04C11DB7 | 0xFFFFFFFF | `CRC_REFIN_TRUE` | `CRC_REFOUT_TRUE` | `CRC_OUTPUTINVERSION_OFF` |
| CRC-32/MPEG-2 | 0x04C11DB7 | 0xFFFFFFFF | `CRC_REFIN_FALSE` | `CRC_REFOUT_FALSE` | `CRC_OUTPUTINVERSION_OFF` |
| CRC-32/POSIX | 0x04C11DB7 | 0x00000000 | `CRC_REFIN_FALSE` | `CRC_REFOUT_FALSE` | `CRC_OUTPUTINVERSION_ON` |
| CRC-32Q | 0x814141AB | 0x00000000 | `CRC_REFIN_FALSE` | `CRC_REFOUT_FALSE` | `CRC_OUTPUTINVERSION_OFF` |
| CRC-32/XFER | 0x000000AF | 0x00000000 | `CRC_REFIN_FALSE` | `CRC_REFOUT_FALSE` | `CRC_OUTPUTINVERSION_OFF` |

### 2.2. Макросы перестановок (полные)

Базовые режимы перестановки:

| Макрос | Значение | Назначение (комментарии из кода) |
|---|---|---|
| `CRC_REVERSE_OFF` | 0 | Перестановка выключена. |
| `CRC_REVERSE_BITS` | 1 | Биты в байтах перестанавливаются, байты не перестанавливаются. |
| `CRC_REVERSE_BITS_BYTES` | 2 | Перестанавливаются и биты, и байты. |
| `CRC_REVERSE_BYTES` | 3 | Биты в байтах не перестанавливаются, байты перестанавливаются. |

Флаги RefIn / RefOut (сопоставлены с аппаратными полями TOT/TOTR):

| Макрос | Значение | Комментарий из кода |
|---|---|---|
| `CRC_REFIN_FALSE` | `CRC_REVERSE_BYTES` (3) | RefIn = false. |
| `CRC_REFIN_TRUE` | `CRC_REVERSE_BITS_BYTES` (2) | RefIn = true. |
| `CRC_REFOUT_FALSE` | `CRC_REVERSE_OFF` (0) | RefOut = false. |
| `CRC_REFOUT_TRUE` | `CRC_REVERSE_BITS_BYTES` (2) | RefOut = true. |

Инверсия контрольной суммы (XorOut):

| Макрос | Значение | Назначение |
|---|---|---|
| `CRC_OUTPUTINVERSION_OFF` | 0 | Инверсия выключена. |
| `CRC_OUTPUTINVERSION_ON` | 1 | Инверсия включена (операция XOR выполняется; по комментариям — побитовая инверсия результата, XorOut = 0xFFFFFFFF). |

Размеры буфера:

| Макрос | Значение | Назначение |
|---|---|---|
| `CRC_MAX_WORDS` | 16 | Максимальное количество слов в буфере. |
| `CRC_MAX_BYTES` | 64 | Максимальное количество байтов в буфере. |

### 2.3. Структура CRC_HandleTypeDef

| Поле | Тип | Описание (комментарии из кода) |
|---|---|---|
| `Instance` | `CRC_TypeDef *` | Базовый адрес регистров CRC. |
| `Poly` | `uint32_t` | Значение порождающего многочлена (32-битное). |
| `Init` | `uint32_t` | Стартовое значение данных (32-битное). |
| `InputReverse` | `uint8_t` | Перестановка битов/байтов входных данных: `CRC_REFIN_FALSE` или `CRC_REFIN_TRUE`. |
| `OutputReverse` | `uint8_t` | Перестановка битов/байтов выходных данных: `CRC_REFOUT_FALSE` или `CRC_REFOUT_TRUE`. |
| `OutputInversion` | `uint8_t` | Инверсия контрольной суммы: `CRC_OUTPUTINVERSION_OFF` или `CRC_OUTPUTINVERSION_ON`. |

### 2.4. Функции

| Функция | Прототип | Назначение | Параметры | Возврат |
|---|---|---|---|---|
| `HAL_CRC32_MspInit` | `void HAL_CRC32_MspInit(CRC_HandleTypeDef* hcrc)` | Weak-функция: включение тактирования (`__HAL_PCC_CRC32_CLK_ENABLE()`). | `hcrc` | void |
| `HAL_CRC_SetInputReverse` | `void HAL_CRC_SetInputReverse(CRC_HandleTypeDef *hcrc)` | Задать перестановку битов/байтов входных данных (поле `CTRL.TOT`) по `hcrc->InputReverse`. | `hcrc` | void |
| `HAL_CRC_SetOutputInversion` | `void HAL_CRC_SetOutputInversion(CRC_HandleTypeDef *hcrc)` | Инверсия контрольной суммы (бит `CTRL.FXOR`) по `hcrc->OutputInversion`. | `hcrc` | void |
| `HAL_CRC_SetOutputReverse` | `void HAL_CRC_SetOutputReverse(CRC_HandleTypeDef *hcrc)` | Перестановка битов/байтов выходных данных (поле `CTRL.TOTR`) по `hcrc->OutputReverse`. | `hcrc` | void |
| `HAL_CRC_SetInit` | `void HAL_CRC_SetInit(CRC_HandleTypeDef *hcrc)` | Записать стартовое значение: установить `CTRL.WAS = 1`, записать `Init` в `DATA32`, сбросить `CTRL.WAS = 0`. | `hcrc` | void |
| `HAL_CRC_Init` | `void HAL_CRC_Init(CRC_HandleTypeDef *hcrc)` | Инициализация: `HAL_CRC32_MspInit`, затем `SetInputReverse`, `SetOutputReverse`, `SetOutputInversion`, запись `POLY`. | `hcrc` | void |
| `HAL_CRC_WaitBusy` | `void HAL_CRC_WaitBusy(CRC_HandleTypeDef *hcrc)` | Ожидание сброса флага BUSY: сначала искусственная задержка (~100 итераций пустого цикла — «для установления флага BUSY в 1 после записи в регистр данных слова»), затем опрос `CTRL.BUSY` до сброса. Если флаг равен 0, автомат закончил вычисления. | `hcrc` | void |
| `HAL_CRC_WriteData` | `void HAL_CRC_WriteData(CRC_HandleTypeDef *hcrc, uint8_t message[], uint32_t message_length)` | Записать данные по байтам в буфер CRC. Перед записью данных вызывается `HAL_CRC_SetInit` (запись начального значения `Init`). Байты упаковываются в регистры: по 4 байта в `DATA32` (старший байт — `message[i]`), остаток — `DATA16`/`DATA8`. При `message_length > CRC_MAX_BYTES` (64) функция ничего не записывает (при `MIK32_CRC_DEBUG` выводит «Ошибка: переполнение буфера»). | `hcrc`, `message` — массив с данными, `message_length` — количество байт | void |
| `HAL_CRC_WriteData32` | `void HAL_CRC_WriteData32(CRC_HandleTypeDef *hcrc, uint32_t message[], uint32_t message_length)` | Записать данные по словам в буфер CRC (каждое слово в `DATA32`); перед записью — `HAL_CRC_SetInit`. При `message_length > CRC_MAX_WORDS` (16) выход без записи (с debug-сообщением при `MIK32_CRC_DEBUG`). | `hcrc`, `message` — массив слов, `message_length` — количество слов (в комментарии заголовка указано «количество передаваемых байтов» — несогласованность комментария) | void |
| `HAL_CRC_ReadCRC` | `uint32_t HAL_CRC_ReadCRC(CRC_HandleTypeDef *hcrc)` | Получить значение CRC: `HAL_CRC_WaitBusy`, затем чтение регистра результата. **Внимание:** в коде читается глобальный указатель `CRC->DATA32`, а не `hcrc->Instance->DATA32`. | `hcrc` | Значение CRC (`uint32_t`) |

Дополнительно: в `mik32_hal_crc32.c` определена функция `HAL_CRC_SetPoly(CRC_HandleTypeDef *hcrc)` (запись `hcrc->Poly` в регистр `POLY`), которая **не объявлена** в `mik32_hal_crc32.h` и вызывается из `HAL_CRC_Init`.

HAL-статус и прерывания CRC не используются: результат читается опросом флага BUSY.

---

## 3. Криптографический блок (mik32_hal_crypto)

### 3.1. Поддерживаемые алгоритмы

Согласно коду (`mik32_hal_crypto.h`, поля `CRYPTO_CONFIG_CORE_SEL_*` в `crypto.h`), аппаратный криптографический блок поддерживает три алгоритма:

| Алгоритм | Макрос | Код (`CORE_SEL`) | Длина ключа (слов) | Длина блока (слов) |
|---|---|---|---|---|
| Кузнечик (ГОСТ Р 34.12-2015) | `CRYPTO_ALG_KUZNECHIK` | 0 | `CRYPTO_KEY_KUZNECHIK` = 8 (256 бит) | `CRYPTO_BLOCK_KUZNECHIK` = 4 (128 бит) |
| Магма (ГОСТ Р 34.12-2005) | `CRYPTO_ALG_MAGMA` | 1 | `CRYPTO_KEY_MAGMA` = 8 (256 бит) | `CRYPTO_BLOCK_MAGMA` = 2 (64 бита) |
| AES | `CRYPTO_ALG_AES` | 2 | `CRYPTO_KEY_AES` = 4 (128 бит) | `CRYPTO_BLOCK_AES` = 4 (128 бит) |

Максимальная длина ключа: `MAXIMUM_KEY_LENGTH = 8` слов. Примечание: соответствие алгоритмов ГОСТам в комментариях кода явно не указано — названия «Кузнечик» и «Магма» приведены в комментариях к константам; это общезвестные отечественные блочные шифры, но документ опирается только на имена в коде.

Длины векторов инициализации (макросы из заголовка):

| Макрос | Значение |
|---|---|
| `IV_LENGTH_KUZNECHIK_CBC` | `CRYPTO_BLOCK_KUZNECHIK` (4 слова) |
| `IV_LENGTH_MAGMA_CBC` | `CRYPTO_BLOCK_MAGMA` (2 слова) |
| `IV_LENGTH_AES_CBC` | `CRYPTO_BLOCK_AES` (4 слова) |
| `IV_LENGTH_KUZNECHIK_CTR` | `CRYPTO_BLOCK_KUZNECHIK >> 1` (2 слова) |
| `IV_LENGTH_MAGMA_CTR` | `CRYPTO_BLOCK_MAGMA >> 1` (1 слово) |
| `IV_LENGTH_AES_CTR` | `CRYPTO_BLOCK_AES >> 1` (2 слова) |

### 3.2. Режимы и параметры шифрования

Режимы (`CRYPTO_CONFIG_MODE_SEL_*`):

| Макрос | Код | Назначение |
|---|---|---|
| `CRYPTO_CIPHER_MODE_ECB` | 0 | Режим ECB (Electronic Codebook). |
| `CRYPTO_CIPHER_MODE_CBC` | 1 | Режим CBC (Cipher Block Chaining). |
| `CRYPTO_CIPHER_MODE_CTR` | 2 | Режим CTR (Counter mode). |

Перестановка слова (`CRYPTO_CONFIG_SWAP_MODE_*`):

| Макрос | Код | Назначение |
|---|---|---|
| `CRYPTO_SWAP_MODE_NONE` | 0 | Нет перестановки. |
| `CRYPTO_SWAP_MODE_HALFWORD` | 1 | Перестановка по полуслову. |
| `CRYPTO_SWAP_MODE_BYTE` | 2 | Перестановка по байтам. |
| `CRYPTO_SWAP_MODE_BIT` | 3 | Перестановка по битам. |

Порядок загрузки/выгрузки (`CRYPTO_CONFIG_ORDER_MODE_*`):

| Макрос | Код | Назначение |
|---|---|---|
| `CRYPTO_ORDER_MODE_LSW` | 0 | Порядок загрузки/выгрузки от младшего слова к старшему. |
| `CRYPTO_ORDER_MODE_MSW` | 1 | Порядок загрузки/выгрузки от старшего слова к младшему. |

Регистры блока (`crypto.h`, `CRYPTO_TypeDef`): `BLOCK` (данные блока), `KEY` (ключ), `INIT` (вектор инициализации), `CONFIG` (управление: `DECODE[0]`, `CORE_SEL[2:1]`, `MODE_SEL[3:2]`, `SWAP_MODE[6:5]`, `ORDER_MODE[7]`, `C_RESET[8]`, `READY[9]`, `WRITE_STATUS[10]`, `READ_STATUS[11]`).

### 3.3. Структура Crypto_HandleTypeDef

| Поле | Тип | Описание |
|---|---|---|
| `Instance` | `CRYPTO_TypeDef *` | Базовый адрес регистров Crypto. |
| `Algorithm` | `uint8_t` | Алгоритм: `CRYPTO_ALG_KUZNECHIK`, `CRYPTO_ALG_MAGMA` или `CRYPTO_ALG_AES`. |
| `CipherMode` | `uint8_t` | Режим: `CRYPTO_CIPHER_MODE_ECB`, `CRYPTO_CIPHER_MODE_CBC` или `CRYPTO_CIPHER_MODE_CTR`. |
| `SwapMode` | `uint8_t` | Перестановка слова: `CRYPTO_SWAP_MODE_*`. |
| `OrderMode` | `uint8_t` | Порядок загрузки/выгрузки: `CRYPTO_ORDER_MODE_LSW`/`CRYPTO_ORDER_MODE_MSW`. |

### 3.4. Функции

| Функция | Прототип | Назначение | Параметры | Возврат |
|---|---|---|---|---|
| `HAL_CRYPTO_MspInit` | `void HAL_CRYPTO_MspInit(Crypto_HandleTypeDef* hcrypto)` | Weak-функция: включение тактирования (`__HAL_PCC_CRYPTO_CLK_ENABLE()`); может быть переопределена пользователем. | `hcrypto` | void |
| `HAL_Crypto_CounterReset` | `void HAL_Crypto_CounterReset(Crypto_HandleTypeDef *hcrypto)` | Сброс счётчиков загружаемых/выгружаемых данных (бит `CONFIG.C_RESET`). | `hcrypto` | void |
| `HAL_Crypto_WaitReady` | `void HAL_Crypto_WaitReady(Crypto_HandleTypeDef *hcrypto)` | Ожидание готовности модуля: опрос бита `CONFIG.READY` (блокирующий цикл). | `hcrypto` | void |
| `HAL_Crypto_SetAlgorithm` | `void HAL_Crypto_SetAlgorithm(Crypto_HandleTypeDef *hcrypto, uint8_t Algorithm)` | Задать алгоритм шифрования (поле `CONFIG.CORE_SEL`). (В комментарии к строке кода опечатка «Обнуление DECODE» — фактически обнуляется поле CORE_SEL.) | `hcrypto`, `Algorithm` | void |
| `HAL_Crypto_SetCipherMode` | `void HAL_Crypto_SetCipherMode(Crypto_HandleTypeDef *hcrypto, uint8_t CipherMode)` | Задать режим шифрования (поле `CONFIG.MODE_SEL`). | `hcrypto`, `CipherMode` | void |
| `HAL_Crypto_SetSwapMode` | `void HAL_Crypto_SetSwapMode(Crypto_HandleTypeDef *hcrypto, uint8_t SwapMode)` | Задать режим перестановки слова (поле `CONFIG.SWAP_MODE`). | `hcrypto`, `SwapMode` | void |
| `HAL_Crypto_SetOrderMode` | `void HAL_Crypto_SetOrderMode(Crypto_HandleTypeDef *hcrypto, uint8_t OrderMode)` | Задать порядок загрузки/выгрузки данных (поле `CONFIG.ORDER_MODE`). | `hcrypto`, `OrderMode` | void |
| `HAL_Crypto_SetIV` | `void HAL_Crypto_SetIV(Crypto_HandleTypeDef *hcrypto, uint32_t InitVector[], uint32_t IvLength)` | Задать вектор инициализации: записать `IvLength` слов в регистр `INIT`. В режиме CTR дополнительно записывается `IvLength` нулей — комментарий в коде: «В режиме шифрования CTR длина вектора инициализации равна половине блока и такое же количество нулей». | `hcrypto`, `InitVector`, `IvLength` — количество слов | void |
| `HAL_Crypto_SetKey` | `void HAL_Crypto_SetKey(Crypto_HandleTypeDef *hcrypto, uint32_t crypto_key[])` | Задать мастер-ключ: длина выбирается по алгоритму (8/8/4 слова), ключ записывается слово за словом в регистр `KEY`. `@warning` Ключ должен быть инициализирован в режиме шифрования (код принудительно сбрасывает `CONFIG.DECODE = 0`). После записи — ожидание готовности (`HAL_Crypto_WaitReady`). | `hcrypto`, `crypto_key` | void |
| `HAL_Crypto_Init` | `void HAL_Crypto_Init(Crypto_HandleTypeDef *hcrypto)` | Инициализация: `HAL_CRYPTO_MspInit`, затем применение из структуры алгоритма, режима, перестановки и порядка. При определённом `MIK32_CRYPTO_DEBUG` печатает через `xprintf` название алгоритма и режима. | `hcrypto` | void |
| `HAL_Crypto_Encode` | `void HAL_Crypto_Encode(Crypto_HandleTypeDef *hcrypto, uint32_t plain_text[], uint32_t cipher_text[], uint32_t text_length)` | Шифрование текста по блокам. Проверяется кратность `text_length` длине блока алгоритма — иначе выход (с debug-сообщением «Длина текста не кратна длине блока» при `MIK32_CRYPTO_DEBUG`). Устанавливается режим шифрования (`CONFIG.DECODE = 0`); затем поблочно: слова открытого текста записываются в `BLOCK`, ожидание `READY`, слова шифротекста читаются из `BLOCK` в `cipher_text`. | `hcrypto`, `plain_text`, `cipher_text`, `text_length` — количество слов в тексте | void |
| `HAL_Crypto_Decode` | `void HAL_Crypto_Decode(Crypto_HandleTypeDef *hcrypto, uint32_t cipher_text[], uint32_t plain_text[], uint32_t text_length)` | Расшифровка: аналогично `Encode`, но устанавливается бит `CONFIG.DECODE = 1` (режим расшифровки); в `BLOCK` записывается шифротекст, из `BLOCK` читается открытые текст. Проверка кратности — так же. | `hcrypto`, `cipher_text`, `plain_text`, `text_length` — количество слов | void |

Особенности:

- Режимы ECB/CBC/CTR реализуются аппаратно (выбор полем `MODE_SEL`); драйвер не выполняет дополнительных операций цепочки — только загрузку IV и поблочную передачу данных.
- Ключ задаётся отдельно (`HAL_Crypto_SetKey`) и должен загружаться в режиме шифрования; отдельной функции «генерации раундовых ключей» в коде нет.
- Прерывания криптоблок не использует — работа строго опросная (`HAL_Crypto_WaitReady`).

---

## 4. OTP-память (mik32_hal_otp)

### 4.1. Назначение и организация

OTP (One-Time Programmable) — Одноразовая память программируемая. Аппаратные регистры (`shared/periphery/otp.h`, `OTP_TypeDef`): `OTPDAT` (данные), `OTPA` (адрес), `OTPCON` (управление), `OTPSTA` (статус, флаг BSY), `OTPDEC` (биты дешифратора), `OTPADJ` (временные параметры и настройки), `OTPWT1`, `OTPWT2` (подстройка длительности записи).

Область выбирается старшими битами адреса `OTPA[4:3]` (комментарии в коде):

| `OTPA[4:3]` | Область |
|---|---|
| 00b | Основной массив OTP (строки с адресом 0…7) |
| 01b | Тестовая строка OTP |
| 10b | Тестовый столбец OTP (ячейки 0…7) |
| 11b | Последняя тестовая ячейка в тестовой строке |

### 4.2. Константы

Напряжение на UPP матрице (`SEL_UPP_READ_I`):

| Макрос | Код | Значение |
|---|---|---|
| `OTP_UPP_READ_2V` | 0b000 | 2 В. |
| `OTP_UPP_READ_2_5V` | 0b001 | 2,5 В. |
| `OTP_UPP_READ_VDD18` | 0b010 | VDD18. |
| `OTP_UPP_READ_3V` | 0b011 | 3 В. |
| `OTP_UPP_READ_VDD5` | 0b110 | VDD5. |

Ток считывания (`SEL_READ_CUR_I`):

| Макрос | Значение |
|---|---|
| `OTP_READ_CUR_2` | 0 — 2 мкА. |
| `OTP_READ_CUR_0_2` | 1 — 0,2 мкА. |

Питание:

| Макрос | Значение | Назначение |
|---|---|---|
| `OTP_POWER_OFF` | 1 | Hard IP введён в режим пониженного энергопотребления, операции записи и чтения запрещены. |
| `OTP_POWER_ON` | 0 | Hard IP выведен из режима пониженного энергопотребления, может выполнять чтение и запись. |

Режим чтения (`OTPCON.APBNWS`):

| Макрос | Значение | Назначение |
|---|---|---|
| `OPT_READ_2STAGES` | 0 | Чтение в 2 этапа. Вводятся такты ожидания APB. (В именах макросов опечатка «OPT» вместо «OTP» — так в коде.) |
| `OPT_READ_3STAGES` | 1 | Чтение в 3 этапа. Опрос флага BSY. Нет тактов ожидания APB. |

### 4.3. Структура OTP_HandleTypeDef

| Поле | Тип | Описание |
|---|---|---|
| `Instance` | `OTP_TypeDef *` | Базовый адрес регистров OTP. |
| `ReadMode` | `uint8_t` | Режим чтения (`OPT_READ_2STAGES` / `OPT_READ_3STAGES`). Пользователь заполняет её **до** вызова `HAL_OTP_Init` — инициализация применяет это поле. |

### 4.4. Функции

| Функция | Прототип | Назначение | Параметры | Возврат |
|---|---|---|---|---|
| `HAL_OTP_MspInit` | `void HAL_OTP_MspInit(OTP_HandleTypeDef* hotp)` | Weak-функция: включение тактирования (`__HAL_PCC_OTP_CONTROLLER_CLK_ENABLE()`). | `hotp` | void |
| `HAL_OTP_PowerOff` | `void HAL_OTP_PowerOff(OTP_HandleTypeDef *hotp, uint8_t PowerOff)` | Включить/выключить режим пониженного энергопотребления (бит `OTPADJ.POWER_OFF_I`). После выхода из режима выдерживается пауза (цикл ~1000 итераций). | `hotp`, `PowerOff` (`OTP_POWER_ON`/`OTP_POWER_OFF`) | void |
| `HAL_OTP_SetUppRead` | `void HAL_OTP_SetUppRead(OTP_HandleTypeDef *hotp, uint8_t UppReadVoltage)` | Задать напряжение на UPP матрице (поле `OTPADJ.SEL_UPP_READ_I`). | `hotp`, `UppReadVoltage` (`OTP_UPP_READ_*`) | void |
| `HAL_OTP_SetReadCur` | `void HAL_OTP_SetReadCur(OTP_HandleTypeDef *hotp, uint8_t ReadCur)` | Задать ток считывания (поле `OTPADJ.SEL_READ_CUR_I`). | `hotp`, `ReadCur` | void |
| `HAL_OPT_TimeInit` | `void HAL_OPT_TimeInit(OTP_HandleTypeDef *hotp)` | Инициализация рекомендуемых временных интервалов. Вычисляет из делителей APB/AHB и источника тактирования (32 МГц или 32 кГц) рекомендации: N_RA, N_RH, N_SU, N_H = ceil(40/Period) и N_W = 50 000 000 нс / Pclk; записывает в `OTPADJ` (N_RA, N_RH), `OTPWT1` (N_SU, N_H), `OTPWT2` (N_W). N_RSU обнуляется («при частоте менее 200 МГц рекомендуемое значение 0»). (Опечатка «OPT» в имени — так в коде.) | `hotp` | void |
| `HAL_OTP_Init` | `void HAL_OTP_Init(OTP_HandleTypeDef *hotp)` | Инициализация OTP: `HAL_OTP_MspInit`, `HAL_OPT_TimeInit`, выбор напряжения UPP = 2,5 В (`OTP_UPP_READ_2_5V`), применение режима чтения из `hotp->ReadMode`. | `hotp` | void |
| `HAL_OTP_WaitBSY` | `void HAL_OTP_WaitBSY(OTP_HandleTypeDef *hotp)` | Ожидание сброса флага BSY (`OTPSTA.BSY = 1` — блок занят, выполняется запрошенная операция). Используется при записи и чтении в 3 этапа. | `hotp` | void |
| `HAL_OTP_WriteTestColumn` | `void HAL_OTP_WriteTestColumn(OTP_HandleTypeDef *hotp, uint8_t Address, uint32_t Data[], uint32_t DataLength)` | Запись массива данных в тестовый столбец. `@warning` Если в массиве Data количество бит больше размера столбца, начиная с Address, запись продолжится с начала столбца. | `hotp`, `Address` — начальная ячейка столбца (0…7), `Data`, `DataLength` — размер массива | void |
| `HAL_OTP_WriteTestRow` | `void HAL_OTP_WriteTestRow(OTP_HandleTypeDef *hotp, uint32_t Data)` | Записать данные в тестовую строку (одно слово). | `hotp`, `Data` | void |
| `HAL_OTP_WriteTestBit` | `void HAL_OTP_WriteTestBit(OTP_HandleTypeDef *hotp, uint32_t Data)` | Записать бит в тестовую ячейку (последняя тестовая ячейка в тестовой строке). | `hotp`, `Data` | void |
| `HAL_OTP_Write` | `void HAL_OTP_Write(OTP_HandleTypeDef *hotp, uint8_t Address, uint32_t Data[], uint32_t DataLength)` | Запись массива данных в основной массив OTP: устанавливается адрес начальной строки, затем каждое слово пишется в `OTPDAT` с ожиданием BSY. | `hotp`, `Address` — начальная строка (0…7), `Data`, `DataLength` | void |
| `HAL_OTP_ReadTestColumn` | `void HAL_OTP_ReadTestColumn(OTP_HandleTypeDef *hotp, uint8_t Address, uint32_t DataRead[], uint32_t DataLength)` | Чтение из тестового столбца. В 3-этапном режиме: для каждой ячейки запись адреса (с автоинкрементом в цикле, маска 3 бита + бит столбца), опрос BSY, чтение `OTPDAT`. В 2-этапном режиме: адрес столбца, затем последовательное чтение `OTPDAT` (автоинкремент адреса OTPA) — в коде первым читается `DataRead[0]`, затем цикл заново читает все элементы (первое чтение избыточно). | `hotp`, `Address` (0…7), `DataRead`, `DataLength` | void |
| `HAL_OTP_ReadTestRow` | `uint32_t HAL_OTP_ReadTestRow(OTP_HandleTypeDef *hotp)` | Прочитать тестовую строку. 3 этапа: ожидание BSY, затем чтение; 2 этапа: чтение `OTPDAT` (в коде чтение выполняется дважды — первый результат перезаписывается). | `hotp` | Тестовая строка (`uint32_t`) |
| `HAL_OTP_ReadTestBit` | `uint32_t HAL_OTP_ReadTestBit(OTP_HandleTypeDef *hotp)` | Прочитать бит из тестовой ячейки (аналогично `ReadTestRow`, адрес `0b11000`). | `hotp` | Бит из тестовой ячейки (`uint32_t`) |
| `HAL_OTP_Read` | `void HAL_OTP_Read(OTP_HandleTypeDef *hotp, uint8_t Address, uint32_t DataRead[], uint32_t DataLength)` | Чтение основного массива OTP. 3 этапа: адрес = (Address + i) & 0b111, опрос BSY, чтение. 2 этапа: установка начального адреса, затем чтение `OTPDAT` с автоинкрементом (первое чтение в `DataRead[0]`, затем цикл). | `hotp`, `Address` — начальная строка (0…7), `DataRead`, `DataLength` | void |

Также в `mik32_hal_otp.c` определена функция `HAL_OPT_SetReadMode(OTP_HandleTypeDef *hotp, uint8_t ReadMode)` (установка поля `OTPCON.APBNWS` и сохранение в `hotp->ReadMode`), **не объявленная** в заголовочном файле.

### 4.5. Ограничения (по коду)

- Адрес основного массива и тестового столбца — в пределах 0…7 (маска 3 бит, комментарий в коде).
- Запись тестового столбца при переполнении продолжается с начала столбца (см. `@warning`).
- Пауза после выхода из режима пониженного энергопотребления выдерживается программным циклом (~1000 итераций).
- Прерывания OTP не используются — все операции опросные (флаг BSY) либо блокирующие.

---

## 5. EEPROM (mik32_hal_eeprom)

### 5.1. Назначение и объём

Встроенная EEPROM MIK32V2 (по `shared/periphery/eeprom.h` и `mik32_memory_map.h`):

- базовый адрес: `EEPROM_BASE_ADDRESS = 0x01000000`;
- объём: `EEPROM_SIZE = 8 * 1024` = **8 КБ** (макроопределение из `mik32_memory_map.h`);
- регистры (`EEPROM_REGS_TypeDef`): `EEDAT` (данные), `EEA` (адрес), `EECON` (управление), `EESTA` (статус: BSY, SERR), `EERB` (регистр результата/коррекции ECC, поле `CORRECT` — 6 бит), `EEADJ` (настройки аналоговой части — в HAL не используется), `NCYCRL` / `NCYCEP1` / `NCYCEP2` (циклы таймингов — в драйвере не записываются, см. 5.5).

Поле адреса `EEA`: `EEPROM_EEA_ADDR(v) = (v << 2) & (0b7FF << 2)` — адрес хранится смещённым на 2 бита (выравнивание по 32-битному слову), поле адреса — 11 бит. Операции выполняются словами по 4 байта (в коде адрес следующего слова: `address + i * 4`).

### 5.2. Перечисления (полные)

#### HAL_EEPROM_OperationTypeDef — операции

| Значение | Код | Аппаратный эквивалент |
|---|---|---|
| `HAL_EEPROM_OP_READ` | 0b00 | `EEPROM_EECON_OP_RD` (чтение) |
| `HAL_EEPROM_OP_CLEAR` | 0b01 | `EEPROM_EECON_OP_ER` (стирание) |
| `HAL_EEPROM_OP_PROGRAM` | 0b10 | `EEPROM_EECON_OP_PR` (запись) |

(В драйвере код операции устанавливается через макрос `EEPROM_EECON_OP(v)` вместе с битом `EX`.)

#### HAL_EEPROM_WriteBehaviourTypeDef — поведение страниц записи/стирания (`EECON.WRBEH`)

| Значение | Код | Аппаратный эквивалент |
|---|---|---|
| `HAL_EEPROM_WRITE_SINGLE` | 0b00 | `EEPROM_WRBEH_SINGLE` |
| `HAL_EEPROM_WRITE_EVEN` | 0b01 | `EEPROM_WRBEH_EVEN` |
| `HAL_EEPROM_WRITE_ODD` | 0b10 | `EEPROM_WRBEH_ODD` |
| `HAL_EEPROM_WRITE_ALL` | 0b11 | `EEPROM_WRBEH_GLOB` |

Семантика EVEN/ODD/GLOB в комментариях кода не поясняется.

#### HAL_EEPROM_ModeTypeDef — режим работы шины

| Значение | Код | Назначение |
|---|---|---|
| `HAL_EEPROM_MODE_TWO_STAGE` | 0b00 | Двухэтапный режим: бит `APBNWS` в `EECON` сбрасывается (вводятся такты ожидания APB). |
| `HAL_EEPROM_MODE_THREE_STAGE` | 0b01 | Трёхэтапный режим: бит `APBNWS` устанавливается (опрос флага BSY). |

#### HAL_EEPROM_ErrorCorrectionTypeDef — ECC

| Значение | Код | Назначение |
|---|---|---|
| `HAL_EEPROM_ECC_ENABLE` | 0b00 | Коррекция ошибок включена (бит `DISECC` в `EECON` сброшен). |
| `HAL_EEPROM_ECC_DISABLE` | 0b01 | Коррекция ошибок отключена (бит `DISECC` установлен). |

#### HAL_EEPROM_EnableInterruptTypeDef — прерывание

| Значение | Код | Назначение |
|---|---|---|
| `HAL_EEPROM_SERR_DISABLE` | 0b00 | Прерывание запрещено (бит `IESERR` сброшен). |
| `HAL_EEPROM_SERR_ENABLE` | 0b01 | Прерывание разрешено (бит `IESERR` установлен); флаг — `EESTA.SERR`. |

### 5.3. Структуры

#### HAL_EEPROM_TimingsTypeDef — тайминги

| Поле | Тип | Описание |
|---|---|---|
| `N_LD` | `uint8_t` | Число циклов (регистр `NCYCRL.N_LD`); значение по умолчанию `N_LD_DEFAULT = 1`. |
| `N_R_1` | `uint8_t` | Число циклов (регистр `NCYCRL.N_R_1`); вычисляется в `HAL_EEPROM_CalculateTimings`. |
| `N_R_2` | `uint8_t` | Число циклов (регистр `NCYCRL.N_R_2`); значение по умолчанию `N_R_2_DEFAULT = 1`. |
| `N_EP_1` | `uint32_t` | Число циклов (регистр `NCYCEP1.N_EP_1`). |
| `N_EP_2` | `uint16_t` | Число циклов (регистр `NCYCEP2.N_EP_2`). |

#### HAL_EEPROM_HandleTypeDef

| Поле | Тип | Описание |
|---|---|---|
| `Instance` | `EEPROM_REGS_TypeDef *` | Базовый адрес регистров EEPROM; в `HAL_EEPROM_Init` проверяется равенство `EEPROM_REGS`. |
| `Timings` | `HAL_EEPROM_TimingsTypeDef` | Тайминги (заполняются `HAL_EEPROM_CalculateTimings`). |
| `Mode` | `HAL_EEPROM_ModeTypeDef` | Режим двух/трёхэтапный. |
| `ErrorCorrection` | `HAL_EEPROM_ErrorCorrectionTypeDef` | Состояние ECC. |
| `EnableInterrupt` | `HAL_EEPROM_EnableInterruptTypeDef` | Разрешение прерывания SERR. |

### 5.4. Функции

Константа времени ожидания по умолчанию: `HAL_EEPROM_TIMEOUT = 10000` (может быть переопределена пользователем).

| Функция | Прототип | Назначение | Параметры | Возврат |
|---|---|---|---|---|
| `HAL_EEPROM_WaitBusy` | `static inline HAL_StatusTypeDef HAL_EEPROM_WaitBusy(HAL_EEPROM_HandleTypeDef *eeprom, uint32_t timeout)` | Ожидание сброса флага BSY (`EESTA.BSY`) с ограничением по числу итераций. | `eeprom`, `timeout` | `HAL_OK` / `HAL_TIMEOUT` |
| `HAL_EEPROM_Init` | `HAL_StatusTypeDef HAL_EEPROM_Init(HAL_EEPROM_HandleTypeDef *eeprom)` | Проверка `Instance == EEPROM_REGS`, сброс `EECON = 0`, применение `Mode`, `ErrorCorrection`, `EnableInterrupt`. | `eeprom` | `HAL_OK`, либо `HAL_ERROR` при неверном `Instance` |
| `HAL_EEPROM_Erase` | `HAL_StatusTypeDef HAL_EEPROM_Erase(HAL_EEPROM_HandleTypeDef *eeprom, uint16_t address, uint8_t erasedWordsCount, HAL_EEPROM_WriteBehaviourTypeDef erasedPages, uint32_t timeout)` | Стирание `erasedWordsCount` слов от `address`. Устанавливается `BWE` и `WRBEH`. Двухэтапный режим: один раз запись адреса `EEA`, затем `erasedWordsCount` записей нуля в `EEDAT`. Трёхэтапный: для каждого слова — адрес `address + i*4`, запись `EEDAT = 0`, ожидание BSY. Затем запуск операции (`EECON \|= OP(ER) \| EX`) и ожидание завершения. В конце — `EEPROM_AHB_READ_FIX()`. | `eeprom`, `address`, число стираемых слов, поведение страниц, `timeout` | `HAL_OK` / `HAL_TIMEOUT` |
| `HAL_EEPROM_Write` | `HAL_StatusTypeDef HAL_EEPROM_Write(HAL_EEPROM_HandleTypeDef *eeprom, uint16_t address, uint32_t *data, uint8_t length, HAL_EEPROM_WriteBehaviourTypeDef writedPages, uint32_t timeout)` | Запись `length` слов из массива `data` по адресу `address`. Логика идентична стиранию, но записываются данные массива, а операция — `OP(PR)` (программирование). | `eeprom`, `address`, `data`, `length` (слов), `writedPages`, `timeout` | `HAL_OK` / `HAL_TIMEOUT` |
| `HAL_EEPROM_Read` | `HAL_StatusTypeDef HAL_EEPROM_Read(HAL_EEPROM_HandleTypeDef *eeprom, uint16_t address, uint32_t *data, uint8_t length, uint32_t timeout)` | Чтение `length` слов. Двухэтапный режим: установка `EEA`, затем `length` чтений `EEDAT` (аппаратный автоинкремент). Трёхэтапный: адрес каждого слова + ожидание BSY. В конце — `EEPROM_AHB_READ_FIX()`. | `eeprom`, `address`, `data`, `length` (слов), `timeout` | `HAL_OK` / `HAL_TIMEOUT` |
| `HAL_EEPROM_SetMode` | `void HAL_EEPROM_SetMode(HAL_EEPROM_HandleTypeDef *eeprom, HAL_EEPROM_ModeTypeDef mode)` | Установка режима: `APBNWS` в `EECON` (трёхэтапный — 1, двухэтапный — 0). | `eeprom`, `mode` | void |
| `HAL_EEPROM_SetErrorCorrection` | `void HAL_EEPROM_SetErrorCorrection(HAL_EEPROM_HandleTypeDef *eeprom, HAL_EEPROM_ErrorCorrectionTypeDef errorCorrection)` | Включение/отключение ECC (бит `DISECC`). | `eeprom`, `errorCorrection` | void |
| `HAL_EEPROM_SetInterrupt` | `void HAL_EEPROM_SetInterrupt(HAL_EEPROM_HandleTypeDef *eeprom, HAL_EEPROM_EnableInterruptTypeDef enableInterrupt)` | Разрешение/запрет прерывания SERR (бит `IESERR`). | `eeprom`, `enableInterrupt` | void |
| `HAL_EEPROM_CalculateTimings` | `void HAL_EEPROM_CalculateTimings(HAL_EEPROM_HandleTypeDef *eeprom, int32_t frequency)` | Расчёт таймингов из тактовой частоты (Гц): `N_LD = 1`, `N_R_2 = 1`; `N_EP_1 = frequency / 500` (деление `1000·10^6 / (2·10^6)`); `N_EP_2 = frequency · 15·10^3 / 10^9`; `N_R_1 = ceil((frequency/1000)·51 / 10^6)`. Результаты сохраняются **только в структуре** `eeprom->Timings`. | `eeprom`, `frequency` | void |
| `HAL_EEPROM_GetECC` | `HAL_StatusTypeDef HAL_EEPROM_GetECC(HAL_EEPROM_HandleTypeDef *eeprom, uint16_t address, uint8_t *buf_value_ecc, uint32_t timeout)` | Чтение значения ECC по адресу: установка `EEA`; в трёхэтапном режиме — ожидание BSY; результат — регистр `EERB` в `*buf_value_ecc`. | `eeprom`, `address`, `buf_value_ecc`, `timeout` | `HAL_OK` / `HAL_TIMEOUT` |

Макросы для работы с прерыванием:

- `HAL_EEPROM_INTERRUPT_GET(eeprom)` — чтение флага `EESTA.SERR`;
- `HAL_EEPROM_INTERRUPT_FLAG_CLEAR(eeprom)` — сброс флага `EESTA.SERR`.

### 5.5. Особенности реализации

- Все функции файла размещаются в секции `.ram_text` (`HAL_EEPROM_FUNC_ATTR`, `__attribute__((section(...), noinline))`; имя секции настраивается макросом `HAL_EEPROM_FUNC_SECTION_PREFIX`, по умолчанию `ram_text`). Это сделано, вероятно, для выполнения кода до инициализации кэша/flash — в комментариях это не поясняется.
- После операций записи/стирания/чтения выполняется макрос `EEPROM_AHB_READ_FIX()`: два чтения из разных адресов по шине AHB. Комментарий в `eeprom.h`: «Выполнение двух чтений из разных адресов по шине AHB после выполнения операций по шине APB гарантирует, что на выходе блока EEPROM устанавливаются корректные значения, а логика блока и шины готовы к дальнейшим чтениям по шине AHB и выборке инструкций».
- Результат `HAL_EEPROM_CalculateTimings` не записывается автоматически в регистры `NCYCRL`/`NCYCEP1`/`NCYCEP2` — значения остаются в структуре; в просмотренном коде записи этих регистров нет (либо это нужно выполнить пользователю, либо момент не реализован — из кода неясно).
- Прерывание SERR (ошибка статус-регистра) можно разрешить, но обработчик в составе HAL отсутствует — предоставляются только макросы чтения/сброса флага. Линия прерывания EPIC существует (`EPIC_EEPROM_INDEX = 16` в `mik32_memory_map.h`).

---

## 6. Дисплей SSD1306 (mik32_hal_ssd1306)

### 6.1. Подключение и интерфейс

Драйвер находится в `hal/utilities/` и работает через **I2C**: все функции принимают `I2C_HandleTypeDef *hi2c` и передают данные через `HAL_I2C_Master_Transmit` с таймаутом `I2C_TIMEOUT_DEFAULT`. Адрес ведомого задан в исходном файле: `slave_address = 0b00111100` (0x3C).

Поддерживаются два разрешения дисплея SSD1306 (макросы из заголовка):

| Макрос | MUX Ratio | COM Pins |
|---|---|---|
| `SSD1306_128x32` (по умолчанию, определяется если не задано иное) | 0x1F | 0x02 |
| `SSD1306_128x64` (задаётся определением `#define SSD1306_128x64`) | 0x3F | 0x12 |

Прочие константы: `BRIGHTNESS_FULL = 0xFF`, `BRIGHTNESS_HAL = 0x7F`; границы экрана `START_PAGE = 0`, `END_PAGE = 7`, `START_COLUMN = 0`, `END_COLUMN = 127`; символы `SYMBOL_COLON = 58` (ASCII ':'), `SYMBOL_SMILE = 13`.

Для «часовой» разметки заданы диапазоны колонок (комментарии в заголовке): десятичные часов (0…24), единицы часов (25…49), двоеточие (50…74), десятичные минут (75…99), единицы минут (100…124).

Префиксы байтов I2C-потока (комментарий в заголовке): `COM = 0b10000000` (следующий байт — команда), `DAT = 0b11000000` (следующий байт — данные), `DATS = 0b01000000` (все следующие байты — данные).

### 6.2. Встроенные графические данные

В `mik32_hal_ssd1306.c` заданы готовые растровые массивы (формат: байт-префикс `DATS`, далее 4 «страницы» по 25 байт — символ 25×32 пикселя): `data_symbol_null`…`data_symbol_nine` (цифры «0»–«9»), `data_symbol_smile` (символ «:)»), `data_symbol_colon` (двоеточие), а также `data_test` (тестовый узор). Массивы подписаны как «Символы для SSD1306 128x32».

### 6.3. Функции

| Функция | Прототип | Назначение | Параметры | Возврат |
|---|---|---|---|---|
| `HAL_SSD1306_Init` | `HAL_StatusTypeDef HAL_SSD1306_Init(I2C_HandleTypeDef *hi2c, uint8_t brightness)` | Инициализация экрана в стандартном режиме. Формирует массив команд: Set MUX Ratio (0xA8), Set Display Offset (0xD3 = 0), Set Display Start Line (0x40), Set Segment re-map (0xA1), Set COM Output Scan Direction (0xC8), Set COM Pins hardware configuration (0xDA), Set Contrast Control (0x81 = `brightness`), Disable Entire Display On (0xA4), Set Normal Display (0xA6), Set Osc Frequency (0xD5 = 0x80), Enable charge pump regulator (0x8D = 0x14), Display On (0xAF). Передаётся по I2C. | `hi2c` — указатель на инициализированный интерфейс I2C, `brightness` — значение регистра контраста | `HAL_StatusTypeDef` от `HAL_I2C_Master_Transmit` |
| `HAL_SSD1306_SetBorder` | `HAL_StatusTypeDef HAL_SSD1306_SetBorder(I2C_HandleTypeDef *hi2c, uint8_t start_col, uint8_t end_col, uint8_t start_page, uint8_t end_page)` | Установка границ вывода на дисплей: команды 0x21 (установка адреса колонок: стартовая/конечная) и 0x22 (установка адреса страницы: стартовая/конечная). | `hi2c`, нач/кон колонки, нач/кон страницы | статус I2C-передачи |
| `HAL_SSD1306_CLR_SCR` | `HAL_StatusTypeDef HAL_SSD1306_CLR_SCR(I2C_HandleTypeDef *hi2c)` | Очистка всего экрана в горизонтальном режиме адресации: команды 0x20 + 0x00 (Horizontal Addressing Mode), затем `DATS` и 512 нулевых байт (4 страницы × 128 колонок; буфер `data_CLR_SCR[517]`). | `hi2c` | статус I2C-передачи |
| `HAL_SSD1306_Write` | `HAL_StatusTypeDef HAL_SSD1306_Write(I2C_HandleTypeDef *hi2c, uint8_t symbol)` | Вывод символа по его номеру: 0–9 — цифры, `SYMBOL_SMILE` (13) — символ «):», по умолчанию (any other value) — двоеточие. Каждый символ передаётся готовым массивом растра. | `hi2c`, `symbol` | статус I2C-передачи |

### 6.4. Ограничения (по коду)

- Драйвер рассчитан на **128×32**: очистка экрана и растры символов зафиксированы на 4 страницы; переключение на 128×64 влияет только на команды инициализации (MUX Ratio / COM Pins).
- Нет произвольного шрифта и функции вывода произвольной графики — только предопределённые символы и «сырая» передача через I2C пользователем.
- Адрес ведомого (0x3C) и таймаут захардкожены; адрес не настраивается через API.

---

## 7. Вспомогательные библиотеки (uart_lib, xprintf) — кратко

### 7.1. uart_lib (`shared/libs/uart_lib.h/.c`)

Библиотека для работы с контроллером USART (комментарий в заголовке): инициализация, блочный обмен, опрос статусов.

| Функция | Прототип | Назначение |
|---|---|---|
| `HAL_UART_MspInit` | `void HAL_UART_MspInit(UART_TypeDef* uart)` | Weak: включение тактирования USART и настройка выводов. Для UART_0: такт APB + выводы P0.5/P0.6 (режим 0b01); для UART_1: такт APB + выводы P1.8/P1.9 (режим 0b01). Может быть переопределена. |
| `UART_Init` | `bool UART_Init(UART_TypeDef* uart, uint32_t divider, uint32_t control1, uint32_t control2, uint32_t control3)` | Инициализация контроллера: скорость обмена = частота тактирования контроллера / divider; `@warning` делитель должен быть не менее 16 (при `divider < 16` возврат false). Сбрасывает CONTROL1 и FLAGS, задаёт DIVIDER, CONTROL2/3, включает контроллер (CONTROL1 \| UE), ждёт подтверждения REACK/TEACK. Возврат: true при успехе. |
| `UART_IsTransmissionFinished` | `bool UART_IsTransmissionFinished(UART_TypeDef* uart)` | Признак завершения передачи (флаг TC). |
| `UART_WaitTransmission` | `void UART_WaitTransmission(UART_TypeDef* uart)` | Ожидание завершения передачи всех байт. |
| `UART_WaitReceiving` | `void UART_WaitReceiving(UART_TypeDef* uart)` | Ожидание приёма данных (пока Rx FIFO пуст). |
| `UART_IsTxBufferFreed` | `bool UART_IsTxBufferFreed(UART_TypeDef* uart)` | Проверка освобождения передающего буфера (флаг TXE). |
| `UART_IsRxFifoFull` / `UART_IsRxFifoEmpty` | `bool ...` | Признаки заполненности/пустоты принимающего буфера (флаг RXNE). |
| `UART_WriteByte` | `void UART_WriteByte(UART_TypeDef* uart, uint16_t byte)` | Запись байта в передающий буфер (в TXDATA). В комментарии заголовка описано ожидание места в буфере, но в реализации ожидание отсутствует — байт просто записывается в `TXDATA`. |
| `UART_ReadByte` | `uint16_t UART_ReadByte(UART_TypeDef* uart)` | Чтение байта из принимающего буфера (RXDATA); в комментарии — «ожидает приёма», в реализации — немедленное чтение. |
| `UART_Write` | `void UART_Write(UART_TypeDef* uart, uint16_t* byte_array, uint32_t count)` | Блокическая отправка массива: на каждый байт — запись и ожидание завершения передачи. |
| `UART_Read` | `void UART_Read(UART_TypeDef* uart, uint8_t* byte_array, uint32_t count)` | Блокирующий приём массива: ожидание данных и чтение. |
| `UART_ClearRxFifo` | `void UART_ClearRxFifo(UART_TypeDef* uart)` | Очистка принимающего буфера (чтение до опустошения). |
| `xputc` | `void __attribute__((weak)) xputc(char c)` | Weak-функция вывода символа через UART_0 (используется xprintf); может быть переопределена пользователем. |

### 7.2. xprintf (`shared/libs/xprintf.h/.c`)

Лёгкий обработчик строк для консоли (Copyright (C) ChaN, 2012/2014 — «Universal string handler»). Вывод/ввод настраиваются через указатели на функции: `xdev_out(func)` / `xdev_in(func)` (переменные `xfunc_out`, `xfunc_in`); вывод символа по умолчанию — weak `xputc` из `uart_lib`.

Выходные функции (`_USE_XFUNC_OUT = 1`):

| Функция | Назначение |
|---|---|
| `void xputc(char c)` | Вывод символа (реализация — weak, в `uart_lib.c`). |
| `void xputs(const char* str)` | Вывод строки в стандартное устройство. |
| `void xfputs(void (*func)(unsigned char), const char* str)` | Вывод строки в заданное устройство. |
| `void xfputc(void (*func)(unsigned char), char c)` | Вывод символа в заданное устройство. |
| `void xprintf(const char* fmt, ...)` | Форматированный вывод в стандартное устройство. |
| `void xsprintf(char* buff, const char* fmt, ...)` | Форматированный вывод в буфер памяти (строка завершается '\0'). |
| `void xfprintf(void (*func)(unsigned char), const char* fmt, ...)` | Форматированный вывод в заданное устройство. |
| `void put_dump(const void* buff, unsigned long addr, int len, int width)` | Печатный дамп памяти (шестнадцатеричный + ASCII для ширины `DW_CHAR = sizeof(char)`). |

Поддерживаемые спецификаторы формата (по комментариям в коде): `%d` (знаковое десятичное), `%u`, `%ld`, `%llu` (при `_USE_LONGLONG = 1`; по умолчанию 0), `%04x`, `%08lX`, `%016b` (двоичный), `%*d` (ширина из аргумента), `%s` / `%-5s` / `%5s`, `%c`; флаги `0` (выравнивание нулями) и `-` (выравнивание влево); префиксы `l`/`ll`. Поддержки чисел с плавающей точкой **нет** (в комментарии: «xprintf lacks floating point support. Use regular printf»). Макрос `_CR_CRLF = 1` объявлен в заголовке, но в `xprintf.c` преобразование `\n → \r\n` не реализовано.

Входные функции (`_USE_XFUNC_IN = 1`):

| Функция | Назначение |
|---|---|
| `int xgets(char* buff, int len)` | Чтение строки из потока ввода (0 — конец потока, 1 — строка принята); с эхом (`_LINE_ECHO = 1`), поддержка Backspace. |
| `int xfgets(unsigned char (*func)(void), char* buff, int len)` | То же для заданного источника ввода. |
| `int xatoi(char** str, long* res)` | Разбор целого числа из строки: десятичное, `0x...` (шестнадцатеричное), `0b...` (двоичное), ведущий `0` — восьмеричное, знак '-'. 0 — ошибка, 1 — успех. |

Библиотеки не используют прерывания — всё на опросе/блокирующем ожидании.

---

## 8. Особенности и ограничения (только из кода и комментариев)

**DMA**
- `Len` в `HAL_DMA_Start` записывается на 1 меньше фактического числа байт (пример из комментария: для 8 байт — `Len = 7`).
- Разрядность (ReadSize/WriteSize) должна быть кратна количеству байт пересылки; размер пакета = 2^{BurstSize} и должен быть кратен разрядности (см. `@warning` в заголовке).
- Драйвер хранит «тени» регистров CHx_CFG и части CONFIG_STATUS в статических буферах (`CFGWriteBuffer`, `ConfigStatusWriteBuffer`); их изменение пользователем запрещено (`@warning`).
- Функция `HAL_DMA_GetChannelCurrentValue` объявлена в заголовке, но не реализована в исходном файле.
- В комментарии weak-функции `HAL_DMA_MspInit` опечатка («модуля OTP» вместо DMA).
- Перечисление линий-запросов зависит от варианта: MIK32V0 и MIK32V2 имеют разные наборы (DAC и перенумерованный TIMER32_0 у MIK32V2).
- При равных приоритетах приоритетнее канал с меньшим номером; арбитраж — за два такта удержания линии запроса.
- Режим ACK актуален при работе с Timer32 (пакет передаётся при каждом переполнении таймера).

**CRC32**
- Буферные ограничения: не более 64 байт (`CRC_MAX_BYTES`) или 16 слов (`CRC_MAX_WORDS`) на один вызов записи; при превышении данные не записываются.
- Каждый вызов `HAL_CRC_WriteData`/`WriteData32` предварительно перезаписывает стартовое значение `Init`.
- `HAL_CRC_ReadCRC` читает регистр через глобальный указатель `CRC`, а не через `hcrc->Instance`.
- `HAL_CRC_SetPoly` есть в .c, но не объявлена в .h.
- Ожидание BUSY начинается с фиксированной задержки (~100 пустых итераций).
- Режимы перестановок RefIn/RefOut закодированы нестандартно: RefIn=false → 3 (перестановка байтов), RefIn=true → 2 (биты + байты).

**Криптография**
- Поддерживаются только блочные алгоритмы Кузнечик / Магма / AES в режимах ECB/CBC/CTR; хэш-функций ГОСТ в коде нет.
- Текст обязан быть кратен длине блока (4/2/4 слова), иначе шифрование/расшифровка возвращаются без действий (с debug-сообщением).
- Ключ загружается только в режиме шифрования (`DECODE = 0`) — функция сама сбрасывает этот бит перед загрузкой.
- Режим CTR требует IV длиной половина блока и additional нулей (загружаются в `HAL_Crypto_SetIV`).
- Все операции блокирующие (опрос READY); прерываний модуль не использует.

**OTP**
- Адресация основного массива и тестового столбца ограничена 8 строками/ячейками (0…7).
- Запись тестового столбца при переполнении продолжается с начала столбца (`@warning`).
- Пауза после выхода из power-off выдерживается пустым циклом (~1000 итераций), не по аппаратному таймеру.
- Имена нескольких функций содержат опечатку «OPT» вместо «OTP» (`HAL_OPT_TimeInit`, `HAL_OPT_SetReadMode`, макросы `OPT_READ_2STAGES/3STAGES`).
- `HAL_OPT_SetReadMode` не объявлена в заголовочном файле.
- В двухэтапном режиме чтения `HAL_OTP_ReadTestRow`/`ReadTestBit` регистр читается дважды, и результат первого чтения теряется.

**EEPROM**
- Объём 8 КБ (`EEPROM_SIZE`), операции — словами по 4 байта, адрес в регистре `EEA` смещён на 2 бита.
- Все функции драйвера компилируются в секцию `.ram_text` (`noinline`).
- После каждой операции выполняется `EEPROM_AHB_READ_FIX()` — два фиктивных чтения по AHB для корректной работы шины (комментарий в `eeprom.h`).
- `HAL_EEPROM_CalculateTimings` только вычисляет значения в структуре; запись в регистры NCYCRL/NCYCEP1/NCYCEP2 в коде драйвера отсутствует.
- Прерывание SERR может быть разрешено, но обработчик и привязка к EPIC в просмотренном коде не реализованы (есть только макросы чтения/сброса флага).
- Таймаут по умолчанию `HAL_EEPROM_TIMEOUT = 10000` итераций ожидания.

**SSD1306**
- Интерфейс — I2C, адрес ведомого жёстко задан (0x3C), настраиваемости адреса нет.
- По умолчанию конфигурация 128×32; поддержка 128×64 — только через определение `SSD1306_128x64` и влияет лишь на команды инициализации (очистка экрана и растры рассчитаны на 4 страницы / 128×32).
- Доступны только готовые символы (цифры 0–9, «):», «:»); произвольный текст/шрифт и произвольная графика через API не предоставляются (кроме прямой передачи сырых байтов через I2C пользователем).

**uart_lib / xprintf**
- Разъяснение: `UART_Init` требует делитель ≥ 16; при меньшем — false.
- Комментарии к `UART_WriteByte`/`UART_ReadByte` в заголовке обещают ожидание, но реализация не блокируется (кроме `UART_Write`/`UART_Read`, которые ждут окончания передачи/приёма).
- xprintf не поддерживает `%f`; `_CR_CRLF` объявлен, но не реализован; `put_dump` с ASCII только для `DW_CHAR`.
- `xputc` — weak-функция, привязана к UART_0 в `uart_lib.c`; для другого устройства нужно переопределить или использовать `xdev_out`.
