# SPI, SPIFI и внешняя память

Раздел описывает модули HAL: периферию SPI (`mik32_hal_spi`), интерфейс внешней памяти SPIFI (`mik32_hal_spifi`), утилиты работы с внешней флеш-памятью Winbond W25Qxx (`mik32_hal_spifi_w25`) и PSRAM (`mik32_hal_spifi_psram`), а также низкоуровневую библиотеку SPIFI (`mik32_ll_spifi`).

---

## 1. SPI (модуль mik32_hal_spi)

### 1.1. Назначение

Модуль управляет аппаратным контроллером SPI микроконтроллера К1948ВК018 (MIK32V2). Поддерживаются два режима работы — **ведущий** (`HAL_SPI_MODE_MASTER`) и **ведомый** (`HAL_SPI_MODE_SLAVE`). Обмен полудуплексный: байты поочередно передаются и принимаются по одному байту (`HAL_SPI_Exchange`).

Контроллер описан структурой `SPI_TypeDef` (файл `shared/periphery/spi.h`):

| Регистр | Смещение | Доступ | Назначение |
|---|---|---|---|
| `CONFIG` | 0x000 | R/W | Конфигурация (режим, делитель, фаза, полярность, CS, MANUAL_CS, PERI_SEL) |
| `INT_STATUS` | 0x004 | R/RC | Статус прерываний (сбрасывается чтением) |
| `INT_ENABLE` | 0x008 | WO | Разрешение прерываний |
| `INT_DISABLE` | 0x00C | WO | Запрещение прерываний |
| `INT_MASK` | 0x010 | R | Маска прерываний |
| `ENABLE` | 0x014 | R/W | Включение модуля, биты очистки FIFO |
| `DELAY` | 0x018 | R/W | Задержки BTWN / AFTER / INIT |
| `TXDATA` | 0x01C | WO | Данные передачи |
| `RXDATA` | 0x020 | RO | Данные приема |
| `SIC` | 0x024 | R/W | Slave_Idle_Count |
| `TX_THR` | 0x028 | R/W | Порог TX_FIFO |
| `ID` | 0x0FC | RO | Идентификационный номер модуля 0x01090100 |

### 1.2. Константы и определения (полные)

**Тайм-аут по умолчанию:**

```c
#define SPI_TIMEOUT_DEFAULT 1000000
```

**Ошибки SPI (`ErrorCode`):**

| Определение | Значение | Назначение |
|---|---|---|
| `HAL_SPI_ERROR_NONE` | `0b00000000` | Значение при отсутствии ошибок |
| `HAL_SPI_ERROR_MODF` | `0b00000001` | Маска для ошибки MODE_FAIL — напряжение на выводе n_ss_in не соответствует режиму работы SPI |
| `HAL_SPI_ERROR_OVR` | `0b00000010` | Маска для ошибки RX_OVERFLOW — прерывание при переполнении RX_FIFO |

**Выбор ведомых устройств (поле CS регистра CONFIG):**

| Определение | Значение | Назначение |
|---|---|---|
| `SPI_CS_NONE` | `0b1111` | Ведомое устройство не выбрано |
| `SPI_CS_0` | `0b1110` | Ведомое устройство 1 |
| `SPI_CS_1` | `0b1101` | Ведомое устройство 2 |
| `SPI_CS_2` | `0b1011` | Ведомое устройство 3 |
| `SPI_CS_3` | `0b0111` | Ведомое устройство 4 |

**Коэффициент деления частоты `spi_ref_clk` (`BaudRateDiv`):**

| Определение | Значение | Деление |
|---|---|---|
| `SPI_BAUDRATE_DIV4` | `0b001` | 4 |
| `SPI_BAUDRATE_DIV8` | `0b010` | 8 |
| `SPI_BAUDRATE_DIV16` | `0b011` | 16 |
| `SPI_BAUDRATE_DIV32` | `0b100` | 32 |
| `SPI_BAUDRATE_DIV64` | `0b101` | 64 |
| `SPI_BAUDRATE_DIV128` | `0b110` | 128 |
| `SPI_BAUDRATE_DIV256` | `0b111` | 256 |

В `shared/periphery/spi.h` также определены маски `SPI_CONFIG_BAUD_RATE_DIV_*` (включая `SPI_CONFIG_BAUD_RATE_DIV_2_M` = `0x00`, т.е. деление 2, в HAL не используется) и `SPI_MAXIMUM_BAUD_RATE_DIV` = 256.

**Режим управления сигналом CS (`ManualCS`):**

| Определение | Значение | Назначение |
|---|---|---|
| `SPI_MANUALCS_OFF` | 0 | Автоматический режим |
| `SPI_MANUALCS_ON` | 1 | Ручной режим |

**Фаза тактового сигнала (`CLKPhase`):**

| Определение | Значение | Назначение |
|---|---|---|
| `SPI_PHASE_OFF` | 0 | Тактовая частота SPI активна вне слова (сигналы SS переводятся в неактивное состояние между словами, длительность импульса — 1 период тактового сигнала шины APB_P) |
| `SPI_PHASE_ON` | 1 | Тактовая частота SPI неактивна вне слова (сигналы SS не переводятся в неактивное состояние между словами) |

**Полярность тактового сигнала вне слова (`CLKPolarity`):**

| Определение | Значение | Назначение |
|---|---|---|
| `SPI_POLARITY_LOW` | 0 | Тактовый сигнал вне слова удерживается на низком уровне |
| `SPI_POLARITY_HIGH` | 1 | Тактовый сигнал вне слова удерживается на высоком уровне |

**Использование внешнего декодера (`Decoder`):**

| Определение | Значение | Назначение |
|---|---|---|
| `SPI_DECODER_NONE` | 0 | Внешний декодер не используется. Выбор только 1 из 4 ведомых устройств (CS0–CS3) |
| `SPI_DECODER_USE` | 1 | Используется внешний декодер; значение `ChipSelect` отображается на выводах CS0–CS3 |

**Длина передаваемой посылки (`DataSize`):**

| Определение | Значение | Длина |
|---|---|---|
| `SPI_DATASIZE_8BITS` | 0 | 8 бит |
| `SPI_DATASIZE_16BITS` | 1 | 16 бит |
| `SPI_DATASIZE_24BITS` | 2 | 24 бит |
| `SPI_DATASIZE_32BITS` | 3 | 32 бит |

> Примечание: в `HAL_SPI_Init` установка `DataSize` в регистр CONFIG закомментирована; структура `SPI_InitTypeDef` поля `DataSize` не содержит — константы определены, но в текущем коде не используются.

**Порог TX_FIFO по умолчанию:**

```c
#define SPI_THRESHOLD_DEFAULT 4   /* Значение Threshold_of_TX_FIFO по умолчанию */
```

**Источники прерываний (номера для `HAL_SPI_GetInterruptStatus`):**

| Определение | Значение | Назначение |
|---|---|---|
| `TX_FIFO_UNDERFLOW` | 6 | Регистр TX FIFO опустошен |
| `RX_FIFO_FULL` | 5 | Регистр RX_FIFO заполнен |
| `RX_FIFO_NOT_EMPTY` | 4 | Регистр RX_FIFO не пустой |
| `TX_FIFO_FULL` | 3 | Регистр TX_FIFO заполнен |
| `TX_FIFO_NOT_FULL` | 2 | Регистр TX_FIFO не заполнен |
| `MODE_FAIL` | 1 | Напряжение на выводе n_ss_in не соответствует режиму работы SPI |
| `RX_OVERFLOW` | 0 | Прерывание при переполнении RX_FIFO, значение сбрасывается при чтении |

**Размер буферов:**

```c
#define SPI_BUFFER_SIZE 8   /* Размер буферов RX и TX */
```

### 1.3. Структуры конфигурации

**`SPI_InitTypeDef`** — все поля:

| Поле | Тип | Допустимые значения | Назначение |
|---|---|---|---|
| `SPI_Mode` | `HAL_SPI_ModeTypeDef` | `HAL_SPI_MODE_SLAVE`, `HAL_SPI_MODE_MASTER` | Режим ведущий/ведомый |
| `BaudRateDiv` | `uint8_t` | `SPI_BAUDRATE_DIV4`…`SPI_BAUDRATE_DIV256` | Коэффициент деления частоты |
| `ManualCS` | `uint8_t` | `SPI_MANUALCS_OFF`, `SPI_MANUALCS_ON` | Режим управления сигналом выбора ведомого CS |
| `CLKPhase` | `uint8_t` | `SPI_PHASE_OFF`, `SPI_PHASE_ON` | Фаза тактового сигнала |
| `CLKPolarity` | `uint8_t` | `SPI_POLARITY_LOW`, `SPI_POLARITY_HIGH` | Полярность тактового сигнала вне слова |
| `Decoder` | `uint8_t` | `SPI_DECODER_NONE`, `SPI_DECODER_USE` | Использование внешнего декодера |
| `ThresholdTX` | `uint8_t` | 0…8 (при значении > 8 `HAL_SPI_Init` возвращает `HAL_ERROR`) | Пороговое значение TX_FIFO: уровень, при котором TX_FIFO считается незаполненным и формируется прерывание TX_FIFO_NOT_FULL (IXR_TXOW) |
| `ChipSelect` | `uint8_t` | `SPI_CS_NONE`, `SPI_CS_0`, `SPI_CS_1`, `SPI_CS_2`, `SPI_CS_3` | Выбранное ведомое устройство |

**`HAL_SPI_ModeTypeDef`** (полный):

| Значение | Код | Назначение |
|---|---|---|
| `HAL_SPI_MODE_SLAVE` | 0 | Режим ведомого |
| `HAL_SPI_MODE_MASTER` | 1 | Режим ведущего |

**`HAL_SPI_StateTypeDef`** (полный):

| Значение | Назначение |
|---|---|
| `HAL_SPI_STATE_READY` | Готов к передаче |
| `HAL_SPI_STATE_BUSY` | Идет передача |
| `HAL_SPI_STATE_END` | Передача завершена |
| `HAL_SPI_STATE_ERROR` | Ошибка при передаче |

**`SPI_HandleTypeDef`** — все поля:

| Поле | Тип | Назначение |
|---|---|---|
| `Instance` | `SPI_TypeDef *` | Адрес регистров SPI |
| `Init` | `SPI_InitTypeDef` | Параметры SPI |
| `ErrorCode` | `uint8_t` | Код ошибки при работе SPI |
| `State` | `HAL_SPI_StateTypeDef` | Состояние модуля SPI |
| `pTxBuffPtr` | `uint8_t *` | Указатель на буфер для передачи данных по SPI |
| `TxCount` | `uint32_t` | Счетчик байт при передаче данных по SPI |
| `pRxBuffPtr` | `uint8_t *` | Указатель на буфер для считывания данных по SPI |
| `RxCount` | `uint32_t` | Счетчик байт при считывании данных по SPI |

### 1.4. Макросы

| Макрос | Описание |
|---|---|
| `__HAL_SPI_ENABLE(__HANDLE__)` | Включить модуль SPI (установка бита `SPI_ENABLE_M` в регистре ENABLE) |
| `__HAL_SPI_DISABLE(__HANDLE__)` | Выключить модуль SPI |
| `__HAL_SPI_GET_FLAG(__HANDLE__, __FLAG__)` | Проверить, установлен ли указанный флаг SPI. Допустимые флаги: `SPI_INT_STATUS_SPI_ACTIVE_M`, `SPI_INT_STATUS_TX_FIFO_UNDERFLOW_M`, `SPI_INT_STATUS_RX_FIFO_FULL_M`, `SPI_INT_STATUS_RX_FIFO_NOT_EMPTY_M`, `SPI_INT_STATUS_TX_FIFO_FULL_M`, `SPI_INT_STATUS_TX_FIFO_NOT_FULL_M`, `SPI_INT_STATUS_MODE_FAIL_M`, `SPI_INT_STATUS_RX_OVERFLOW_M`. Возвращает TRUE/FALSE |

### 1.5. Функции SPI

#### `void HAL_SPI_MspInit(SPI_HandleTypeDef *hspi)` — weak
Инициализация SPI MSP (тактирование и выводы GPIO). Вызывается из `HAL_SPI_Init`; может быть переопределена пользователем.

Для `SPI_0`: включает тактирование (`__HAL_PCC_SPI_0_CLK_ENABLE`), настраивает выводы GPIO0_0–GPIO0_2 (SCLK/MOSI/MISO в режиме `HAL_GPIO_MODE_SERIAL`, без подтяжек) и вывод CS в зависимости от `Init.ChipSelect`:

| ChipSelect | SPI_0 | SPI_1 |
|---|---|---|
| `SPI_CS_0` | GPIO0_PIN_4 | GPIO1_PIN_4 |
| `SPI_CS_1` | GPIO1_PIN_14 | GPIO1_PIN_5 |
| `SPI_CS_2` | GPIO1_PIN_15 | GPIO1_PIN_6 |
| `SPI_CS_3` | GPIO2_PIN_6 | GPIO1_PIN_7 |

Ведущий вывод `SPIx_N_SS_IN` (GPIOx_PIN_3) в режиме ведущего настраивается с подтяжкой к питанию (`HAL_GPIO_PULL_UP`); в режиме ведомого — без подтяжки. Комментарий в коде: «В режиме ведущего вывод SPIx_N_SS_IN должен быть в режиме SPI с подтяжкой к питанию».

Для `SPI_1`: аналогично, тактирование `__HAL_PCC_SPI_1_CLK_ENABLE`, выводы GPIO1_0–GPIO1_2 и CS GPIO1_4–GPIO1_7, SS_IN — GPIO1_3.

#### `void HAL_SPI_Enable(SPI_HandleTypeDef *hspi)`
Включить модуль SPI. Перед включением производится сброс флагов ошибок и очистка буферов TX и RX (вызывает `HAL_SPI_ClearError`).

#### `void HAL_SPI_Disable(SPI_HandleTypeDef *hspi)`
Выключить модуль SPI. После выключения производится сброс флагов ошибок и очистка буферов TX и RX.

#### `void HAL_SPI_SetDelayBTWN(SPI_HandleTypeDef *hspi, uint8_t btwn)`
Задать задержку BTWN — задержка в периодах опорного тактового сигнала между снятием сигнала выбора одного ведомого устройства и установкой сигнала выбора другого ведомого устройства. `btwn`: 0…255.

#### `void HAL_SPI_SetDelayAFTER(SPI_HandleTypeDef *hspi, uint8_t after)`
Задать задержку AFTER — задержка в периодах опорного тактового сигнала между последним битом текущего слова и первым битом следующего слова. `after`: 0…255.

#### `void HAL_SPI_SetDelayINIT(SPI_HandleTypeDef *hspi, uint8_t init)`
Задать задержку INIT — дополнительная задержка в периодах опорного тактового сигнала между установкой сигнала n_ss_out в «0» и передачей первого бита. `init`: 0…255.

#### `void HAL_SPI_SetSlaveIdleCounter(SPI_HandleTypeDef *hspi, uint8_t slave_idle_counter)`
Задать задержку перед передачей (регистр SIC). Модуль SPI в режиме ведомого устройства начинает передачу только когда тактовый сигнал sclk_in (внешнего ведущего устройства) не изменяется в течение количества периодов опорного тактового сигнала SPI, заданного в этом поле, или когда модуль SPI не активен. `slave_idle_counter`: 0…255.

#### `void HAL_SPI_SetThresholdTX(SPI_HandleTypeDef *hspi, uint32_t threshold)`
Задать уровень, при котором TX_FIFO считается незаполненным и формируется прерывание TX_FIFO_NOT_FULL (IXR_TXOW). Обновляет и поле `Init.ThresholdTX`, и регистр `TX_THR`.

#### `uint32_t HAL_SPI_ReadModuleID(SPI_HandleTypeDef *hspi)`
Получить идентификационный номер модуля. Возвращает значение регистра ID; ожидаемое ID 0x01090100.

#### `HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *hspi)`
Инициализировать SPI в соответствии с настройками в `SPI_HandleTypeDef`.

Порядок действий:
1. При `hspi == NULL` возвращает `HAL_ERROR`.
2. Вызывает `HAL_SPI_MspInit(hspi)`.
3. Сбрасывает ошибки (`HAL_SPI_ClearError`), выключает модуль.
4. Формирует регистр CONFIG: режим (MASTER/SLAVE; для ведомого принудительно `ManualCS = SPI_MANUALCS_OFF`), делитель, MANUAL_CS, CLK_PH, CLK_POL, PERI_SEL, CS. При `ManualCS == SPI_MANUALCS_ON` в поле CS записывается `SPI_CS_NONE` (ведомое устройство не выбрано), иначе — `ChipSelect`.
5. Устанавливает задержки по умолчанию: BTWN = 1, AFTER = 0, INIT = 0.
6. Если `ThresholdTX > 8` — возвращает `HAL_ERROR`; иначе задает порог TX.
7. Обнуляет `TxCount`/`RxCount`, переводит состояние в `HAL_SPI_STATE_READY`.

Возврат: `HAL_OK` при успехе, `HAL_ERROR` при некорректных параметрах. Блокирующего ожидания нет.

#### `void HAL_SPI_ClearTXFIFO(SPI_HandleTypeDef *hspi)`
Очистить буфер TX_FIFO (установка бита `SPI_ENABLE_CLEAR_TX_FIFO_M`).

#### `void HAL_SPI_ClearRXFIFO(SPI_HandleTypeDef *hspi)`
Очистить буфер RX_FIFO (установка бита `SPI_ENABLE_CLEAR_RX_FIFO_M`).

#### `void HAL_SPI_ClearError(SPI_HandleTypeDef *hspi)`
Сбросить флаги ошибок, очистить буферы RX и TX. Сбрасывает `ErrorCode` в `HAL_SPI_ERROR_NONE`, выключает модуль, очищает FIFO и сбрасывает флаги ошибок чтением регистра `INT_STATUS`.

**Внимание (из комментария в коде):** функция выключает модуль SPI.

#### `void HAL_SPI_CS_Enable(SPI_HandleTypeDef *hspi, uint32_t CS_M)`
Выбрать ведомое устройство. Параметр `CS_M`: `SPI_CS_NONE`, `SPI_CS_0`…`SPI_CS_3`. Если используется внешний декодер (`Decoder = SPI_DECODER_USE`), значение `ChipSelect` отображается на выводах CS0–CS3.

В ручном режиме (`ManualCS = SPI_MANUALCS_ON`) при вызове функции выбранный вывод перейдет в активное состояние (низкий уровень). В автоматическом режиме функция задает один из сигналов CS0–CS3, который будет использован во время передачи. Обновляет поле `Init.ChipSelect` и поле CS регистра CONFIG.

**Внимание (из комментария в коде):** в ручном режиме перед использованием этой функции следует сначала включить SPI, например, с помощью макроса `__HAL_SPI_ENABLE`.

#### `void HAL_SPI_CS_Disable(SPI_HandleTypeDef *hspi)`
Перевести активный сигнал выбора ведомого в неактивное состояние (высокий уровень). Устанавливает значение `SPI_CS_NONE` (ведомые устройства не выбраны).

#### `HAL_StatusTypeDef HAL_SPI_Exchange(SPI_HandleTypeDef *hspi, uint8_t TransmitBytes[], uint8_t ReceiveBytes[], uint32_t Size, uint32_t Timeout)`
Запустить передачу и прием данных (**блокирующий** опрос флагов, без прерываний). Байты поочередно передаются и считываются по одному байту.

Параметры: `TransmitBytes` — буфер передаваемых данных; `ReceiveBytes` — буфер считываемых данных; `Size` — число байт для отправки и приема; `Timeout` — продолжительность тайм-аута.

Поведение: сохраняет указатели и счетчики в handle; включает SPI, если он выключен; во время обмена пороговое значение `TX_THR = 1`. В цикле опрашивает флаги `TX_FIFO_NOT_FULL` и `RX_FIFO_NOT_EMPTY`, передавая/принимая по одному байту. При `(timeout_counter++ >= Timeout) || (Timeout == 0)` возвращает `HAL_TIMEOUT`. После завершения (в т.ч. при ошибке): если MANUAL_CS не установлен — выключает SPI и очищает буферы; сбрасывает флаги ошибок чтением `INT_STATUS`.

Возврат: `HAL_OK` — успех, `HAL_TIMEOUT` — тайм-аут.

**Внимание (из комментария в коде):** если вы управляете сигналом выбора ведомого в ручном режиме или используете для этого GPIO, SPI следует включать до того, как уровень сигнала CS станет активным (например, макросом `__HAL_SPI_ENABLE`).

#### `HAL_StatusTypeDef HAL_SPI_Exchange_IT(SPI_HandleTypeDef *hspi, uint8_t TransmitBytes[], uint8_t ReceiveBytes[], uint32_t Size)`
Запустить передачу и прием данных **с прерываниями** (неблокирующая функция — только запускает обмен).

Проверки: при `TransmitBytes == NULL`, `ReceiveBytes == NULL` или `Size == 0` — `HAL_ERROR`; при `Init.ThresholdTX == 0` — `HAL_ERROR`.

Далее: состояние → `HAL_SPI_STATE_READY`; сохраняются указатели и счетчики; если MANUAL_CS не установлен — сброс ошибок; включает SPI, если выключен; разрешает прерывания:
- `RX_OVERFLOW` — прерывание при переполнении буфера RX_FIFO,
- `MODE_FAIL` — напряжение на выводе n_ss_in не соответствует режиму работы SPI,
- `TX_FIFO_NOT_FULL` — регистр TX_FIFO не заполнен (опустошился ниже значения `Init.ThresholdTX`),
- `RX_FIFO_NOT_EMPTY` — буфер RX_FIFO не пустой.

Возврат: `HAL_OK` — запуск успешен, `HAL_ERROR` — некорректные параметры. Завершение обмена отслеживается в обработчике прерываний (см. 1.6).

**Внимание (из комментария в коде):** то же предупреждение о ручном управлении CS, что и для `HAL_SPI_Exchange`.

### 1.6. Прерывания SPI

Inline-функции (все `static inline __attribute__((always_inline))`):

- `HAL_SPI_InterruptEnable(hspi, IntEnMask)` — разрешить прерывания в соответствии с маской (`INT_ENABLE |= IntEnMask`).
- `HAL_SPI_InterruptDisable(hspi, IntDisMask)` — запретить прерывания (`INT_DISABLE |= IntDisMask`).
- `HAL_SPI_GetInterruptStatus(hspi, Interrupt)` — получить состояние флага прерывания с учетом маски разрешенных прерываний (`INT_STATUS & INT_MASK` со сдвигом). `Interrupt` — одно из значений: `TX_FIFO_UNDERFLOW`, `RX_FIFO_FULL`, `RX_FIFO_NOT_EMPTY`, `TX_FIFO_FULL`, `TX_FIFO_NOT_FULL`, `MODE_FAIL`, `RX_OVERFLOW`.
- `HAL_SPI_RXOverflow_IRQ(hspi)` — обработчик прерывания RX_OVERFLOW (IXR_RXOVR): состояние → `HAL_SPI_STATE_ERROR`, `ErrorCode |= HAL_SPI_ERROR_OVR`, запрещаются все прерывания SPI.
- `HAL_SPI_ModeFail_IRQ(hspi)` — обработчик MODE_FAIL (IXR_MODF): состояние → `HAL_SPI_STATE_ERROR`, `ErrorCode |= HAL_SPI_ERROR_MODF`, запрещаются все прерывания SPI.
- `HAL_SPI_TXFifoNotFull_IRQ(hspi)` — обработчик TX_FIFO_NOT_FULL (IXR_TXOW). Число байт на итерацию: `SPI_BUFFER_SIZE - ThresholdTX + 1`. При первом срабатывании (состояние READY → BUSY) заполняет TX_FIFO полностью (`SPI_BUFFER_SIZE` байт), далее — по `write_read_bytes` байт. Когда `TxCount == 0` — запрещает прерывание TX_FIFO_NOT_FULL; если при этом `RxCount == 0`: состояние → `HAL_SPI_STATE_END`, и если MANUAL_CS не установлен — выключает SPI и очищает FIFO; сбрасывает флаги ошибок и запрещает все прерывания.
- `HAL_SPI_RXFifoNotEmpty_IRQ(hspi)` — обработчик RX_FIFO_NOT_EMPTY (IXR_RXNEMPTY). Читает из RXDATA по `write_read_bytes` байт (ожидая флаг `RX_FIFO_NOT_EMPTY` внутри цикла). Когда `RxCount == 0` — запрещает прерывания RX_FIFO_NOT_EMPTY и RX_OVERFLOW; если при этом `TxCount == 0`: состояние → `HAL_SPI_STATE_END`, и если MANUAL_CS не установлен — выключает SPI и очищает FIFO; сбрасывает флаги ошибок и запрещает все прерывания.
- `HAL_SPI_IRQHandler(hspi)` — общий обработчик запроса прерывания SPI. Читает `INT_STATUS & INT_MASK`. Если нет ошибок — обрабатывает `RX_FIFO_NOT_EMPTY` и `TX_FIFO_NOT_FULL` и завершается; иначе обрабатывает `RX_OVERFLOW`, затем `MODE_FAIL`.

**DMA:** в коде модуля SPI упоминаний DMA нет — обмен только в polling-режиме (`HAL_SPI_Exchange`) и по прерываниям (`HAL_SPI_Exchange_IT`).
---

## 2. SPIFI (модуль mik32_hal_spifi)

### 2.1. Назначение

SPIFI (Serial Peripheral Interface Flash Interface) — аппаратный контроллер для подключения внешней памяти (флеш) с поддержкой:

- **периферийного режима** — обмен по командам через регистры (`CMD`/`ADDR`/`IDATA`/`DATA8`);
- **режима памяти (memory mode)** — конфигурируемая команда чтения записывается в регистр `MCMD`, включается кеширование (`CLIMIT`, `CACHE_EN`) — это основа режима выполнения кода из внешней flash (XIP). О режиме памяти свидетельствуют флаг `STAT.MCINIT` и функция `HAL_SPIFI_IsMemoryModeEnabled`, а также имя утилиты `HAL_SPIFI_W25_InitQuadModeFromFlash` с комментарием «Предназначена для использования в программе, запущенной из Flash».

Контроллер описан структурой `SPIFI_CONFIG_TypeDef` (файл `shared/periphery/spifi.h`):

| Регистр | Смещение | Назначение |
|---|---|---|
| `CTRL` | 0x000 | Глобальная конфигурация (деление, кеширование, QPI-признаки и т.д.) |
| `CMD` | 0x004 | Команда (длина данных, направление, формат кадра, опкод, poll) |
| `ADDR` | 0x008 | Адрес операции |
| `IDATA` | 0x00C | Промежуточные данные (до 4 байт) |
| `CLIMIT` | 0x010 | Граница кеширования |
| `DATA` / `DATA8` / `DATA16` / `DATA32` | 0x014 | Данные (union) |
| `MCMD` | 0x018 | Команда режима памяти |
| `STAT` | 0x01C | Статус (MCINIT, CMD, RESET, INTRQ, VERSION) |

### 2.2. Константы и определения

```c
#define HAL_SPIFI_TIMEOUT 100000
```

**Биты регистра `CTRL`** (`shared/periphery/spifi.h`):

| Поле | Позиция | Маска |
|---|---|---|
| `TIMEOUT` | 0 | `0xFFFF` |
| `CSHIGH` | 16 | `0xF` |
| `CACHE_EN` | 20 | 1 бит |
| `D_CACHE_DIS` | 21 | 1 бит |
| `INTEN` | 22 | 1 бит |
| `MODE3` | 23 | 1 бит |
| `SCK_DIV` | 24 | `0x7` |
| `PREFETCH_DIS` | 27 | 1 бит |
| `DUAL` | 28 | 1 бит |
| `RFCLK` | 29 | 1 бит |
| `FBCLK` | 30 | 1 бит |
| `DMAEN` | 31 | 1 бит |

**Биты регистра `CMD`:** `DATALEN` (0, маска `0x3FFF`), `POLL_INDEX` (0, `0b111`), `POLL_REQUIRED_VALUE` (3), `POLL` (14), `DOUT` (15), `INTLEN` (16, `0x7`), `FIELDFORM` (19, `0x3`), `FRAMEFORM` (21, `0x7`), `OPCODE` (24, `0xFF`).

**Форматы кадра (`FRAMEFORM`):** `RESERVED`=0, `OPCODE_NOADDR`=1, `OPCODE_1ADDR`=2, `OPCODE_2ADDR`=3, `OPCODE_3ADDR`=4, `OPCODE_4ADDR`=5, `NOOPCODE_3ADDR`=6, `NOOPCODE_4ADDR`=7.

**Форматы полей (`FIELDFORM`):** `ALL_SERIAL`=0, `DATA_PARALLEL`=1, `OPCODE_SERIAL`=2, `ALL_PARALLEL`=3.

**Биты `STAT`:** `MCINIT` (0), `CMD` (1), `RESET` (4), `INTRQ` (5), `VERSION` (24, `0xFF`).

### 2.3. Enum-типы (полные)

| Enum | Значения |
|---|---|
| `HAL_SPIFI_CacheEnableTypeDef` | `SPIFI_CACHE_DISABLE` = 0, `SPIFI_CACHE_ENABLE` = 1 |
| `HAL_SPIFI_DataCacheEnableTypeDef` | `SPIFI_DATA_CACHE_ENABLE` = 0, `SPIFI_DATA_CACHE_DISABLE` = 1 |
| `HAL_SPIFI_InterruptEnableTypeDef` | `SPIFI_INTERRUPT_DISABLE` = 0, `SPIFI_INTERRUPT_ENABLE` = 1 |
| `HAL_SPIFI_Mode3EnableTypeDef` | `SPIFI_MODE3_DISABLE` = 0, `SPIFI_MODE3_ENABLE` = 1 |
| `HAL_SPIFI_PrefetchEnableTypeDef` | `SPIFI_PREFETCH_ENABLE` = 0, `SPIFI_PREFETCH_DISABLE` = 1 |
| `HAL_SPIFI_DualModeEnableTypeDef` | `SPIFI_DUAL_MODE_DISABLE` = 0, `SPIFI_DUAL_MODE_ENABLE` = 1 |
| `HAL_SPIFI_DMAEnableTypeDef` | `SPIFI_DMA_ENABLE` = 0, `SPIFI_DMA_DISABLE` = 1 |
| `HAL_SPIFI_FeedbackClockTypeDef` | `SPIFI_FEEDBACK_CLOCK_EXTERNAL` = 0, `SPIFI_FEEDBACK_CLOCK_INTERNAL` = 1 |
| `HAL_SPIFI_ActiveClockTypeDef` | `SPIFI_ACTIVE_CLOCK_RISING` = 0, `SPIFI_ACTIVE_CLOCK_FALLING` = 1 |
| `HAL_SPIFI_FieldFormTypeDef` | `SPIFI_FIELDFORM_ALL_SERIAL`, `SPIFI_FIELDFORM_DATA_PARALLEL`, `SPIFI_FIELDFORM_OPCODE_SERIAL`, `SPIFI_FIELDFORM_ALL_PARALLEL` (= соответствующие `SPIFI_CONFIG_CMD_FIELDFORM_*`) |
| `HAL_SPIFI_FrameFormTypeDef` | `SPIFI_FRAMEFORM_OPCODE`, `SPIFI_FRAMEFORM_OPCODE_1ADDR`…`SPIFI_FRAMEFORM_OPCODE_4ADDR`, `SPIFI_FRAMEFORM_3ADDR`, `SPIFI_FRAMEFORM_4ADDR` (= соответствующие `SPIFI_CONFIG_CMD_FRAMEFORM_*`) |
| `HAL_SPIFI_DirectionTypeDef` | `SPIFI_DIRECTION_INPUT` = инвертированный `SPIFI_CONFIG_CMD_DOUT_M`, `SPIFI_DIRECTION_OUTPUT` = `SPIFI_CONFIG_CMD_DOUT_M` |

### 2.4. Структуры

**`SPIFI_MemoryCommandTypeDef`** — команда режима памяти:

| Поле | Тип | Назначение |
|---|---|---|
| `InterimData` | `uint32_t` | Промежуточные данные |
| `InterimLength` | `uint8_t` | Длина промежуточных данных |
| `FieldForm` | `HAL_SPIFI_FieldFormTypeDef` | Формат полей |
| `FrameForm` | `HAL_SPIFI_FrameFormTypeDef` | Формат кадра |
| `OpCode` | `uint8_t` | Опкод команды |

**`SPIFI_MemoryModeConfig_HandleTypeDef`** — конфигурация режима памяти:

| Поле | Тип | Назначение |
|---|---|---|
| `Instance` | `SPIFI_CONFIG_TypeDef *` | Адрес регистров SPIFI |
| `CacheEnable` | `HAL_SPIFI_CacheEnableTypeDef` | Включение кеширования |
| `CacheLimit` | `uint32_t` | Граница кеширования |
| `Command` | `SPIFI_MemoryCommandTypeDef` | Команда чтения |

**`SPIFI_HandleTypeDef`** — все поля:

| Поле | Тип | Назначение |
|---|---|---|
| `Instance` | `SPIFI_CONFIG_TypeDef *` | Адрес регистров SPIFI |
| `timeout` | `uint16_t` | Тайм-аут |
| `CS_High` | `uint8_t` | Активный уровень/номер CSHigh (поле `CTRL.CSHIGH`) |
| `cacheEnabled` | `HAL_SPIFI_CacheEnableTypeDef` | Включение кеширования команд |
| `dataCacheEnabled` | `HAL_SPIFI_DataCacheEnableTypeDef` | Состояние data-кеша |
| `interruptEnabled` | `HAL_SPIFI_InterruptEnableTypeDef` | Включение прерываний SPIFI |
| `mode3Enabled` | `HAL_SPIFI_Mode3EnableTypeDef` | Включение Mode3 |
| `divider` | `uint8_t` | Делитель частоты (`CTRL.SCK_DIV`) |
| `prefetchEnabled` | `HAL_SPIFI_PrefetchEnableTypeDef` | Prefetch |
| `dualModeEnabled` | `HAL_SPIFI_DualModeEnableTypeDef` | Двухканальный режим (`CTRL.DUAL`) |
| `DMAEnabled` | `bool` | DMA (`CTRL.DMAEN`) |
| `cacheLimit` | `uint32_t` | Граница кеширования |
| `feedbackClock` | `HAL_SPIFI_FeedbackClockTypeDef` | Тактирование обратной связи (`CTRL.FBCLK`) |
| `activeClock` | `HAL_SPIFI_ActiveClockTypeDef` | Активный фронт тактового сигнала (`CTRL.RFCLK`) |

**`SPIFI_CommandTypeDef`** — описание команды для `HAL_SPIFI_SendCommand`:

| Поле | Тип | Назначение |
|---|---|---|
| `Direction` | `HAL_SPIFI_DirectionTypeDef` | Направление (чтение/запись) |
| `InterimData` | `uint32_t` | Промежуточные данные (пишутся в `IDATA`) |
| `InterimLength` | `uint8_t` | Длина промежуточных данных |
| `FieldForm` | `HAL_SPIFI_FieldFormTypeDef` | Формат полей |
| `FrameForm` | `HAL_SPIFI_FrameFormTypeDef` | Формат кадра |
| `OpCode` | `uint8_t` | Опкод |

### 2.5. Функции SPIFI

Все функции файла `mik32_hal_spifi.c` размещаются в секции `.ram_text` (макрос `HAL_SPIFI_FUNC_SECTION_PREFIX`, по умолчанию `ram_text`) и помечаются `noinline` — это позволяет вызывать их при работе с внешней флеш (в т.ч. XIP), когда код из внутренней flashed недоступен.

#### `void HAL_SPIFI_MspInit()` — weak
Включение режима выводов SPIFI, подтяжки IO0–IO3, тактирования SPIFI. Включает тактирование (`__HAL_PCC_SPIFI_CLK_ENABLE`); настраивает GPIO2_PIN_0–GPIO2_PIN_1 в режим `HAL_GPIO_MODE_SERIAL` без подтяжек, GPIO2_PIN_2–GPIO2_PIN_5 — в том же режиме с подтяжкой к питанию (`HAL_GPIO_PULL_UP`).

#### `void HAL_SPIFI_MspInit_LL()`
Аппаратная настройка выводов напрямую через регистры пята (низкоуровневый вариант MSP): запись в `PAD_CONFIG->PORT_2_CFG` и `PAD_CONFIG->PORT_2_PUPD` + включение тактирования SPIFI.

#### `void HAL_SPIFI_MemoryMode_Init(SPIFI_MemoryModeConfig_HandleTypeDef *spifi)`
Инициализация режима памяти: вызывает `HAL_SPIFI_MspInit`, устанавливает сброс (`STAT |= RESET`), задает границу кеширования (`CLIMIT`), включает/выключает кеширование по `CacheEnable`, настраивает команду чтения в регистре `MCMD` из полей `Command` (InterimLength, FieldForm, FrameForm, OpCode).

#### `HAL_StatusTypeDef HAL_SPIFI_SendCommand(SPIFI_HandleTypeDef *spifi, SPIFI_CommandTypeDef *cmd, uint32_t address, uint16_t bufferSize, uint8_t *readBuffer, uint8_t *writeBuffer, uint32_t timeout)`
Отправка команды SPIFI. Формирует значение регистра CMD из полей структуры `cmd` (`Direction | INTLEN | FIELDFORM | FRAMEFORM | OPCODE`) и передает в `HAL_SPIFI_SendCommand_LL` с адресом, размером буфера и `InterimData`.

#### `HAL_StatusTypeDef HAL_SPIFI_SendCommand_LL(SPIFI_HandleTypeDef *spifi, uint32_t cmdRegCfg, uint32_t address, uint16_t bufferSize, uint8_t *readBuffer, uint8_t *writeBuffer, uint32_t interimData, uint32_t timeout)`
Отправка команды SPIFI с готовым значением регистра CMD (низкоуровневый вариант).

Поведение:
1. Устанавливает флаг `INTRQ` (сброс предыдущего запроса), записывает `ADDR` и `IDATA`, запускает команду: `CMD = cmdRegCfg | DATALEN(bufferSize)`.
2. Если установлен бит `DOUT` (запись) — буферно выгружает `bufferSize` байт из `writeBuffer` в `DATA8`; если `bufferSize > 0`, а `writeBuffer == 0` — возвращает `HAL_ERROR`.
3. Иначе (чтение) — считывает `bufferSize` байт из `DATA8` в `readBuffer`; при `bufferSize > 0` и `readBuffer == 0` — `HAL_ERROR`.
4. Ожидает завершения команды: `HAL_SPIFI_WaitCommandProcessing` (блокирующее ожидание с тайм-аутом).
5. Если установлен бит `POLL` — аппаратный poll: сравнивает `DATA8` с `POLL_REQUIRED_VALUE`; при совпадении `HAL_OK`, иначе `HAL_ERROR`.

Возврат: `HAL_OK`, `HAL_ERROR` (неверный буфер / несовпадение poll), `HAL_TIMEOUT`.

#### `bool HAL_SPIFI_IsMemoryModeEnabled(SPIFI_HandleTypeDef *spifi)`
Проверка, включен ли режим памяти: читает флаг `STAT.MCINIT`.

#### `static inline bool HAL_SPIFI_IsCommandCompleted(SPIFI_HandleTypeDef *spifi)`
Проверяет флаг `STAT.INTRQ` — завершена ли отправка команды/данных. Inline.

#### `HAL_StatusTypeDef HAL_SPIFI_WaitCommandProcessing(SPIFI_HandleTypeDef *spifi, uint32_t timeout)`
Блокирующее ожидание завершения команды (`INTRQ`) с тайм-аутом в итерациях цикла. Возврат: `HAL_OK` / `HAL_TIMEOUT`.

#### `void HAL_SPIFI_Reset(SPIFI_HandleTypeDef *spifi)`
Сброс блока SPIFI (установка бита `STAT.RESET`).

#### `bool HAL_SPIFI_IsReady(SPIFI_HandleTypeDef *spifi)`
Готовность блока SPIFI после сброса: `STAT.RESET == 0`.

#### `HAL_StatusTypeDef HAL_SPIFI_WaitInterruptRequest(SPIFI_HandleTypeDef *spifi, uint32_t timeout)`
Ожидание установки флага `INTRQ` (блокирующий цикл с тайм-аутом). `HAL_OK` / `HAL_TIMEOUT`.

#### `HAL_StatusTypeDef HAL_SPIFI_WaitInterruptClear(SPIFI_HandleTypeDef *spifi, uint32_t timeout)`
Ожидание сброса флага `INTRQ` (блокирующий цикл с тайм-аутом). `HAL_OK` / `HAL_TIMEOUT`.

#### `HAL_StatusTypeDef HAL_SPIFI_WaitResetClear(SPIFI_HandleTypeDef *spifi, uint32_t timeout)`
Ожидание сброса флага `RESET` (блокирующий цикл с тайм-аутом). `HAL_OK` / `HAL_TIMEOUT`.

#### `static inline bool HAL_SPIFI_IsInterruptRequest(SPIFI_HandleTypeDef *spifi, uint32_t timeout)`
Проверяет флаг `STAT.INTRQ` (аналогично `HAL_SPIFI_IsCommandCompleted`; параметр `timeout` в теле функции не используется).

#### `void HAL_SPIFI_MemoryMode_Init_LL(SPIFI_HandleTypeDef *spifi, uint32_t ctrlReg, uint32_t climitReg, uint32_t mcmdReg)`
Инициализация режима памяти низкоуровнево: сброс SPIFI и ожидание его сброса, затем прямая запись `CLIMIT = climitReg`, `CTRL = ctrlReg`, `MCMD = mcmdReg`. Используется утилитами W25Qxx/PSRAM для перевода контроллера в режим памяти с выбранной командой чтения.

#### `static inline int HAL_SPIFI_IsConfigured(SPIFI_HandleTypeDef *spifi)`
Проверяет, была ли конфигурация SPIFI изменена после системного сброса: сравнивает `CTRL`, `MCMD`, `STAT` с reset-значениями 0x400FFFFF, 0x03800000, 0x02000001. Возвращает 1, если конфигурация изменена, 0, если нет. Inline.

#### `uint32_t HAL_SPIFI_ExtractCTRL(SPIFI_HandleTypeDef *spifi)`
Формирует значение регистра `CTRL` из полей `SPIFI_HandleTypeDef`: `CSHigh`, `DMAEnabled`, `feedbackClock` (FBCLK), `activeClock` (RFCLK), `cacheEnabled` (CACHE_EN), `dataCacheEnabled` (D_CACHE_DIS), `divider` (SCK_DIV), `mode3Enabled`, `prefetchEnabled` (PREFETCH_DIS), `dualModeEnabled` (DUAL), `interruptEnabled` (INTEN); нижние 16 бит (TIMEOUT и Reserved) = 0x0000FFFF.

### 2.6. Прерывания / DMA SPIFI

- Контроллер имеет бит разрешения прерываний `CTRL.INTEN` и флаг запроса `STAT.INTRQ`, устанавливаемый по завершении команды; `HAL_SPIFI_WaitInterruptRequest`/`WaitInterruptClear` опрашивают этот флаг в цикле (блокирующее ожидание), отдельного обработчика прерывания (IRQ) в HAL нет.
- Бит `CTRL.DMAEN` и enum `HAL_SPIFI_DMAEnableTypeDef` присутствуют в конфигурации, но обмена по DMA в коде модуля нет: `HAL_SPIFI_SendCommand_LL` передает данные через регистр `DATA8` в циклах CPU.

---

## 3. Утилита W25Qxx (mik32_hal_spifi_w25)

### 3.1. Назначение и поддерживаемые микросхемы

Утилита `mik32_hal_spifi_w25` реализует набор команд работы с внешней флеш-памятью Winbond (семейство W25Qxx) через контроллер SPIFI: чтение/запись регистров состояния, чтение и программирование страниц, стирание секторов и чипа, включение Quad-режима, переключение между Single/Dual/Quad/QPI и Continuous Read режимами.

**Поддерживаемые микросхемы:** в коде задана проверка идентификатора производителя:

```c
#define SPIFI_W25_MANUFACTURER_ID 0xEF   /* Winbond */
```

Функция `HAL_SPIFI_W25_QuadEnable` читает Manufacturer/Device ID (`READ_MANUFACTURER_DEVICE_ID`, 0x90) и возвращает `HAL_ERROR`, если производитель не равен 0xEF. Иного списка поддерживаемых микросхем (таблиц ID) в коде нет.

Все функции файла размещаются в секции `.ram_text` (макрос `HAL_SPIFI_W25_FUNC_SECTION_PREFIX`) и помечаются `noinline`.

**Тайм-ауты ожидания сброса флага BUSY:**

```c
#define SPIFI_W25_WRITE_SREG_BUSY 10000
#define SPIFI_W25_PROGRAM_BUSY    100000
```

### 3.2. Enum-типы и определения

**`HAL_SPIFI_W25_SREGTypeDef`** (полный):

| Значение | Код |
|---|---|
| `W25_SREG1` | 1 |
| `W25_SREG2` | 2 |

**`W25_ManufacturerDeviceIDTypeDef`**: поля `Manufacturer` (uint8_t), `Device` (uint8_t).

**Биты регистра состояния SREG1** (`#define`, позиции от младшего):

| Определение | Позиция | Назначение |
|---|---|---|
| `SPIFI_W25_SREG1_BUSY` | 0 | Флаг BUSY |
| `SPIFI_W25_SREG1_WRITE_ENABLE` | 1 | Write Enable Latch |
| `SPIFI_W25_SREG1_BLOCK_PROTECT_0` | 2 | Бит защиты блока 0 |
| `SPIFI_W25_SREG1_BLOCK_PROTECT_1` | 3 | Бит защиты блока 1 |
| `SPIFI_W25_SREG1_BLOCK_PROTECT_2` | 4 | Бит защиты блока 2 |
| `SPIFI_W25_SREG1_TOP_BOTTOM_PROTECT` | 5 | Защита Top/Bottom |
| `SPIFI_W25_SREG1_SECTOR_PROTECT` | 6 | Защита сектора |
| `SPIFI_W25_SREG1_STATUS_REGISTER_PROTECT_0` | 7 | Защита регистра состояния 0 |

**Биты SREG2:**

| Определение | Позиция | Назначение |
|---|---|---|
| `SPIFI_W25_SREG2_STATUS_REGISTER_PROTECT_1` | 0 | Защита регистра состояния 1 |
| `SPIFI_W25_SREG2_QUAD_ENABLE` | 1 | Включение Quad (QE) |
| `SPIFI_W25_SREG2_SECURITY_REGISTER_LOCK_BIT_1` | 3 | Бит блокировки security-регистра 1 |
| `SPIFI_W25_SREG2_SECURITY_REGISTER_LOCK_BIT_2` | 4 | Бит блокировки security-регистра 2 |
| `SPIFI_W25_SREG2_SECURITY_REGISTER_LOCK_BIT_3` | 5 | Бит блокировки security-регистра 3 |
| `SPIFI_W25_SREG2_COMPLEMENT_PROTECT` | 6 | Complement Protect |
| `SPIFI_W25_SREG2_SUSPEND_STATUS` | 7 | Статус приостановки (suspend) |

Также: `SPIFI_W25_CONTINUOUS_READ_MODE_BIT` = `(1 << 5)` — бит 5 в промежуточных данных (IDATA) для команд Continuous Read.

**Enum опкодов команд `HAL_SPIFI_W25_OPCodesTypeDef`** (полный):

*Standard SPI:*

| Имя | Код |
|---|---|
| `WRITE_ENABLE` | 0x06 |
| `VOLATILE_SR_WRITE_ENABLE` | 0x50 |
| `WRITE_DISABLE` | 0x04 |
| `READ_SREG1` | 0x05 |
| `READ_SREG2` | 0x35 |
| `WRITE_SREG` | 0x01 |
| `PAGE_PROGRAM` | 0x02 |
| `SECTOR_ERASE_4K` | 0x20 |
| `BLOCK_ERASE_32K` | 0x52 |
| `BLOCK_ERASE_64K` | 0xD8 |
| `CHIP_ERASE` | 0x60 |
| `ERASE_PROGRAM_SUSPEND` | 0x75 |
| `ERASE_PROGRAM_RESUME` | 0x7A |
| `POWER_DOWN` | 0xB9 |
| `READ_DATA` | 0x03 |
| `FAST_READ` | 0x0B |
| `RELEASE_POWERDOWN_ID` | 0xAB |
| `READ_MANUFACTURER_DEVICE_ID` | 0x90 |
| `READ_MANUFACTURER_DEVICE_ID_QUAD_IO` | 0x94 |
| `JEDEC_ID` | 0x9F |
| `READ_UNIQUE_ID` | 0x4B |
| `READ_SFDP_REGISTERS` | 0x5A |
| `ERASE_SECURITY_REGISTERS` | 0x44 |
| `PROGRAM_SECURITY_REGISTERS` | 0x42 |
| `READ_SECURITY_REGISTERS` | 0x48 |
| `ENABLE_QPI` | 0x38 |
| `ENABLE_RESET` | 0x66 |
| `RESET` | 0x99 |

*Quad SPI:*

| Имя | Код |
|---|---|
| `QUAD_PAGE_PROGRAM` | 0x32 |
| `FAST_READ_QUAD_OUTPUT` | 0x6B |
| `FAST_READ_DUAL_IO` | 0xBB |
| `FAST_READ_QUAD_IO` | 0xEB |
| `WORD_READ_QUAD_IO` | 0xE7 |
| `OCTAL_WORD_READ_QUAD_IO` | 0xE3 |
| `SET_BURST_WITH_WRAP` | 0x77 |
| `MANUFACTURER_DEVICE_ID_BY_QUAD_IO` | 0x94 |

В исходном коде приведены только опкоды — поведенческое описание команд (длина адреса и т.п.) задается конфигурациями SPIFI-команд в `.c`-файле (см. ниже).

### 3.3. Функции

#### `HAL_StatusTypeDef HAL_SPIFI_W25_WriteEnable(SPIFI_HandleTypeDef *spifi)`
Отправка команды WRITE_ENABLE (0x06) — разрешение записи/стирания. Ожидание завершения — `HAL_SPIFI_TIMEOUT`.

#### `HAL_StatusTypeDef HAL_SPIFI_W25_VolatileSRWriteEnable(SPIFI_HandleTypeDef *spifi)`
Отправка команды VOLATILE_SR_WRITE_ENABLE (0x50) — разрешение записи волатильного регистра состояния. (В заголовочном файле не объявлена — есть только в `.c`.)

#### `uint8_t HAL_SPIFI_W25_ReadSREG(SPIFI_HandleTypeDef *spifi, HAL_SPIFI_W25_SREGTypeDef SREG)`
Чтение регистра состояния: `W25_SREG1` (0x05) или `W25_SREG2` (0x35). Возвращает прочитанный байт; при тайм-ауте вернет 0 (результат не проверяется).

#### `HAL_StatusTypeDef HAL_SPIFI_W25_WriteSREG(SPIFI_HandleTypeDef *spifi, uint8_t sreg1, uint8_t sreg2)`
Запись обоих регистров состояния (команда WRITE_SREG, 0x01, 2 байта): сначала WriteEnable, затем запись и ожидание сброса BUSY (`SPIFI_W25_WRITE_SREG_BUSY` = 10000 итераций). Это запись в неволатильный регистр состояния (предварительно требуется Write Enable; для волатильного варианта — см. ниже).

#### `HAL_StatusTypeDef HAL_SPIFI_W25_WriteSREG_Volatile(SPIFI_HandleTypeDef *spifi, uint8_t sreg1, uint8_t sreg2)`
Запись волатильных регистров состояния (VOLATILE_SR_WRITE_ENABLE, 0x50 + WRITE_SREG, 0x01). Без ожидания Busy.

#### `HAL_StatusTypeDef HAL_SPIFI_W25_WaitBusy(SPIFI_HandleTypeDef *spifi, uint32_t timeout)`
Ожидание готовности флеш: в цикле читает SREG1 и ожидает сброса бита BUSY (`SREG1 & 1 == 0`). Возврат: `HAL_OK` / `HAL_TIMEOUT`. Блокирующий опрос.

#### `HAL_StatusTypeDef HAL_SPIFI_W25_WaitBusy_Polling(SPIFI_HandleTypeDef *spifi, uint32_t timeout)`
Ожидание готовности через аппаратный poll SPIFI: команда чтения SREG1 с установленным битом `POLL` (POLL_INDEX=0, POLL_REQUIRED_VALUE=0) — контроллер сам повторяет чтение, пока бит BUSY не сбросится. Возврат: `HAL_OK` / `HAL_TIMEOUT` / `HAL_ERROR`.

#### `HAL_StatusTypeDef HAL_SPIFI_W25_PageProgram(SPIFI_HandleTypeDef *spifi, uint32_t address, uint16_t dataLength, uint8_t *dataBytes)`
Программирование страницы (PAGE_PROGRAM, 0x02): WriteEnable → отправка данных (FrameForm 3ADDR) → ожидание Busy (`SPIFI_W25_PROGRAM_BUSY` = 100000 итераций).

#### `HAL_StatusTypeDef HAL_SPIFI_W25_SectorErase4K(SPIFI_HandleTypeDef *spifi, uint32_t address)`
Стирание сектора 4 КБ (SECTOR_ERASE_4K, 0x20): WriteEnable → команда с адресом → ожидание Busy. Тайм-аут команды: `HAL_SPIFI_TIMEOUT * 100`.

#### `HAL_StatusTypeDef HAL_SPIFI_W25_ChipErase(SPIFI_HandleTypeDef *spifi)`
Стирание всей микросхемы (CHIP_ERASE, 0x60): WriteEnable → команда → ожидание Busy (`SPIFI_W25_PROGRAM_BUSY * 100` итераций).

#### `HAL_StatusTypeDef HAL_SPIFI_W25_ReadData(SPIFI_HandleTypeDef *spifi, uint32_t address, uint16_t dataLength, uint8_t *dataBytes)`
Чтение данных (READ_DATA, 0x03, FrameForm 3ADDR) из flash-памяти по адресу в буфер. Без WriteEnable и без ожидания Busy.

#### `W25_ManufacturerDeviceIDTypeDef HAL_SPIFI_W25_ReadManufacturerDeviceID(SPIFI_HandleTypeDef *spifi)`
Чтение Manufacturer/Device ID (0x90, 3ADDR): возвращает структуру `{Manufacturer, Device}` (2 байта данных).

#### `W25_ManufacturerDeviceIDTypeDef HAL_SPIFI_W25_ReadManufacturerDeviceIDQuadIO(SPIFI_HandleTypeDef *spifi)`
Чтение ID в Quad IO режиме (0x94, FIELDFORM_OPCODE_SERIAL, INTLEN=3). (Не объявлена в заголовочном файле.)

#### `HAL_StatusTypeDef HAL_SPIFI_W25_PageProgram_Quad(SPIFI_HandleTypeDef *spifi, uint32_t address, uint16_t dataLength, uint8_t *dataBytes)`
Quad-программирование страницы (QUAD_PAGE_PROGRAM, 0x32, FIELDFORM_DATA_PARALLEL): WriteEnable → запись → ожидание Busy.

#### `HAL_StatusTypeDef HAL_SPIFI_W25_ReadData_Quad(SPIFI_HandleTypeDef *spifi, uint32_t address, uint16_t dataLength, uint8_t *dataBytes)`
Чтение в режиме Quad Output (FAST_READ_QUAD_OUTPUT, 0x6B, INTLEN=1, DATA_PARALLEL).

#### `HAL_StatusTypeDef HAL_SPIFI_W25_ReadData_Quad_IO(SPIFI_HandleTypeDef *spifi, uint32_t address, uint16_t dataLength, uint8_t *dataBytes)`
Чтение в режиме Quad IO (FAST_READ_QUAD_IO, 0xEB, OPCODE_SERIAL, INTLEN=3).

#### `HAL_StatusTypeDef HAL_SPIFI_W25_QuadEnable(SPIFI_HandleTypeDef *spifi)`
Включение Quad-режима (установка бита QE в SREG2, бит 1). Алгоритм:
1. Читает Manufacturer/Device ID; если производитель не 0xEF — `HAL_ERROR`.
2. Читает SREG1/SREG2 дважды (между чтениями пустой цикл) — если значения не совпали («чтобы убедиться в отсутствии помех»), возвращает `HAL_ERROR`.
3. Если QE уже установлен — `HAL_OK`.
4. Иначе пишет SREG с установленным QE (WriteEnable + WriteSREG + ожидание Busy), затем проверяет установку бита QE; при неустановке — `HAL_ERROR`.

#### `HAL_StatusTypeDef HAL_SPIFI_W25_QuadDisable(SPIFI_HandleTypeDef *spifi)`
Выключение Quad-режима: чтение SREG, запись SREG2 с сброшенным битом QE.

#### `void HAL_SPIFI_W25_SetDualMode(SPIFI_HandleTypeDef *spifi, HAL_SPIFI_DualModeEnableTypeDef mode)`
Установка/сброс бит `CTRL.DUAL` контроллера SPIFI: `SPIFI_DUAL_MODE_DISABLE` — одноканальный или четырехканальный режим; `SPIFI_DUAL_MODE_ENABLE` — двухканальный режим. Обновляет поле `spifi->dualModeEnabled`.

#### `HAL_StatusTypeDef HAL_SPIFI_W25_InitQuadModeFromFlash(SPIFI_HandleTypeDef *spifi)`
Включение Quad-режима работы с Flash, совместимого с командами Single-режима. Предназначена для использования в программе, запущенной из Flash (XIP). Возвращает `HAL_OK`, если настройка прошла успешно или настройка не требуется.

Поведение: если SPIFI уже настраивался после системного сброса (`HAL_SPIFI_IsConfigured`), функция завершается без изменения настроек (`HAL_OK`). Иначе: `HAL_SPIFI_MspInit_LL` → сброс SPIFI → QuadEnable → проверка Quad-режима (сравнение 16 байт, прочитанных командой READ_DATA и FAST_READ_QUAD_IO) → `HAL_SPIFI_MemoryMode_Init_LL` с командой `cmd_fast_read_quad_io` (при успехе) или `cmd_read_data` (при неудаче).

#### `void HAL_SPIFI_W25_DisableContinuousReadMode(SPIFI_HandleTypeDef *spifi)`
Отключает Continuous Read Mode: отправка байта 0xFF в Single-режиме.

#### `void HAL_SPIFI_W25_DisableDualContinuousReadMode(SPIFI_HandleTypeDef *spifi)`
Отключает Continuous Read Mode для двухканального режима (0xFF с INTLEN=1 и промежуточными данными 0xFF).

#### `void HAL_SPIFI_W25_Disable_QPI(SPIFI_HandleTypeDef *spifi)`
Отключает режим QPI: отправка 0xFF в QPI-режиме (FIELDFORM_ALL_PARALLEL).

#### `void HAL_SPIFI_W25_Disable_XIP_QPI(SPIFI_HandleTypeDef *spifi)`
Переводит флеш в известное состояние, режим Single/Quad SPI: последовательно вызывает `DisableContinuousReadMode` и `Disable_QPI` (команда 0xFF в Single-режиме подходит и для выхода из QPI).

#### `void HAL_SPIFI_W25_Reset_SPI_QPI(SPIFI_HandleTypeDef *spifi)`
Сброс флеш в SPI/QPI-режиме: 0x66 (ENABLE_RESET) + 0x99 (RESET) в SPI-режиме, затем 0x66 + 0x99 в QPI-режиме (ALL_PARALLEL), затем задержка «не менее 30 мкс» (пустой цикл из 30 итераций).

#### `HAL_StatusTypeDef HAL_SPIFI_W25_TestAndInitMode(SPIFI_HandleTypeDef *spifi, uint32_t pre_cmd, uint32_t read_cmd, uint32_t interimData, uint8_t *ref_buf, uint8_t *comp_buf, int data_length)`
(Не объявлена в заголовочном файле — внутренняя.) Проверка режима и инициализация: если `pre_cmd != 0`, отправляет ее; затем команда чтения; сравнивает `ref_buf` и `comp_buf` по байтам; при несовпадении — `HAL_ERROR`; при успехе настраивает контроллер в режим памяти (`HAL_SPIFI_MemoryMode_Init_LL`) с командой `read_cmd`.

#### `HAL_StatusTypeDef HAL_SPIFI_W25_AutoChooseMode(SPIFI_HandleTypeDef *spifi, uint8_t *ref_buf, uint8_t *comp_buf, int data_length)`
Автоматический выбор режима работы SPIFI. Перед вызовом функции необходимо переключить флеш-память в режим Single SPI. Функция перебирает различные режимы SPI флеш-памяти и настраивает контроллер SPIFI в режим работы с памятью в доступном наиболее производительном режиме.

Переход в режим состоит из этапов: последовательность перехода в режим → проверка работоспособности режима → настройка контроллера SPIFI в режим работы с памятью.

Порядок перебора (от наиболее производительного):
1. `MspInit_LL` + сброс SPIFI + ожидание готовности.
2. QuadEnable; чтение эталонных данных (READ_DATA) двойным чтением и сравнение — при несовпадении режим памяти настраивается на `cmd_read_data` и возвращается `HAL_ERROR`.
3. Если Quad включился: QPI Continuous (Fast Read Quad IO в QPI + continuous), затем QSPI Continuous, затем QPI, затем QSPI — каждый через `TestAndInitMode`. Комментарий в коде: «Fast Read в QPI не дает преимуществ по быстродействию, проигнорируем».
4. Если Quad-режимы не сработали: Dual Continuous, затем Dual.
5. В конце — Single-режим (READ_DATA). При успехе любого этапа — `HAL_OK` и контроллер настроен в режиме памяти; иначе `HAL_ERROR`.

В коде оставлены пометки разработчика (`//!`): не обрабатывается тайм-аут сброса блока; полезно возвращать выбранный режим; ошибка с Single-режимом не должна выявляться в конце.

---

## 4. Утилита PSRAM (mik32_hal_spifi_psram)

### 4.1. Назначение

Утилита `mik32_hal_spifi_psram` — набор функций доступа к внешней псевдостатической памяти (PSRAM) через контроллер SPIFI. Все функции реализованы тонкой оберткой над `HAL_SPIFI_SendCommand_LL` с фиксированными конфигурациями команд SPIFI.

**Поддерживаемые модели (из комментария в шапке файла):**

- `APS6404L-3SQR` — 3,3 В, ≤84 МГц, SPI/QSPI/QPI PSRAM производства «AP Memory»;
- `ESP-PSRAM64H` — 3,3 В, ≤84 МГц, SPI/QSPI/QPI PSRAM производства «Espressif»;
- `IPS6404L-SQ` — 3,3 В, ≤84 МГц, SPI/QSPI/QPI PSRAM производства «IPUS Limited».

**Известная проблема (цитата из комментария, актуальность — 14 августа 2024 г.):** при испытании микросхемы с маркировкой «APS6404L-3SQR» команда чтения "FAST_READ" (0x0B) в режиме QPI приводит к ошибкам в данных, поэтому применять её не следует во избежание непредсказуемого поведения ПО.

### 4.2. Опкоды команд (`HAL_SPIFI_PSRAM_OPCodesTypeDef`, полный)

| Имя | Код | Область применения |
|---|---|---|
| `READ` | 0x03 | Только SPI |
| `FAST_READ` | 0x0B | Только SPI |
| `ENTER_QPI_MODE` | 0x35 | Только SPI |
| `READ_ID` | 0x9F | Только SPI |
| `EXIT_QPI_MODE` | 0xF5 | Только QPI |
| `FAST_READ_QUAD` | 0xEB | Общие для SPI и QPI |
| `WRITE` | 0x02 | Общие |
| `QUAD_WRITE` | 0x38 | Общие |
| `RESET_ENABLE` | 0x66 | Общие |
| `RESET` | 0x99 | Общие |
| `WRAP_BOUNDARY_TOGGLE` | 0xC0 | Общие |

### 4.3. Функции

Все функции принимают `SPIFI_HandleTypeDef *spifi` и возвращают `void` (результат `HAL_SPIFI_SendCommand_LL` не проверяется); тайм-аут — `HAL_SPIFI_TIMEOUT`.

**Только для режима SPI:**

| Функция | Описание |
|---|---|
| `HAL_SPIFI_PSRAM_Read_SPI(spifi, address, dataLength, dataBytes)` | Чтение (READ, 0x03, 3ADDR, все последовательно) |
| `HAL_SPIFI_PSRAM_Fast_Read_SPI(spifi, address, dataLength, dataBytes)` | Быстрое чтение (FAST_READ, 0x0B, INTLEN=1) |
| `HAL_SPIFI_PSRAM_Enter_QPI_Mode_SPI(spifi)` | Вход в режим QPI (ENTER_QPI_MODE, 0x35) |
| `HAL_SPIFI_PSRAM_Read_ID_SPI(spifi, dataBytes)` | Чтение ID (READ_ID, 0x9F): читает 8 байт в `dataBytes` |

**Только для режима QPI:**

| Функция | Описание |
|---|---|
| `HAL_SPIFI_PSRAM_Exit_QPI_Mode_QPI(spifi)` | Выход из режима QPI (EXIT_QPI_MODE, 0xF5, ALL_PARALLEL) |

**Общие для режимов SPI и QPI:**

| Функция | Описание |
|---|---|
| `HAL_SPIFI_PSRAM_Fast_Read_Quad_SPI(spifi, address, dataLength, dataBytes)` | Quad-чтение в SPI-режиме (FAST_READ_QUAD 0xEB, OPCODE_SERIAL, INTLEN=3) |
| `HAL_SPIFI_PSRAM_Fast_Read_Quad_QPI(spifi, address, dataLength, dataBytes)` | Quad-чтение в QPI-режиме (0xEB, ALL_PARALLEL, INTLEN=3) |
| `HAL_SPIFI_PSRAM_Write_SPI(spifi, address, dataLength, dataBytes)` | Запись (WRITE, 0x02, ALL_SERIAL) |
| `HAL_SPIFI_PSRAM_Write_QPI(spifi, address, dataLength, dataBytes)` | Запись (0x02, ALL_PARALLEL) |
| `HAL_SPIFI_PSRAM_Quad_Write_SPI(spifi, address, dataLength, dataBytes)` | Quad-запись в SPI-режиме (QUAD_WRITE, 0x38, OPCODE_SERIAL) |
| `HAL_SPIFI_PSRAM_Quad_Write_QPI(spifi, address, dataLength, dataBytes)` | Quad-запись в QPI-режиме (в конфигурации команды указан опкод `WRITE` 0x02 — как в исходном коде) |
| `HAL_SPIFI_PSRAM_Reset_SPI(spifi)` | Сброс в SPI-режиме: RESET_ENABLE (0x66) + RESET (0x99) |
| `HAL_SPIFI_PSRAM_Reset_QPI(spifi)` | Сброс в QPI-режиме: 0x66 + 0x99 (ALL_PARALLEL) |
| `HAL_SPIFI_PSRAM_Wrap_Boundary_Toggle_SPI(spifi)` | Переключение границы обертки (WRAP_BOUNDARY_TOGGLE, 0xC0), SPI |
| `HAL_SPIFI_PSRAM_Wrap_Boundary_Toggle_QPI(spifi)` | То же в QPI-режиме |

Примечание: для PSRAM нет функций стирания — это ОЗУ, а не flash.

---

## 5. LL-SPIFI (mik32_ll_spifi)

### 5.1. Назначение

`mik32_ll_spifi` (файлы `shared/libs/mik32_ll_spifi.h/.c`) — низкоуровневая библиотека (LL, «low layer») для SPIFI, не зависящая от HAL-оберток и типов `SPIFI_HandleTypeDef`. Работает напрямую с блоком `LL_SPIFI_CONTROLLER` (по умолчанию — `SPIFI_CONFIG`). Все функции размещаются в секции `.ram_text` (макрос `LL_SPIFI_FUNC_SECTION_PREFIX`).

Константы:

```c
#define LL_SPIFI_CMD_TIMEOUT    128   /* задержка ожидания команды, итерации */
#define LL_SPIFI_RESET_TIMEOUT  128   /* задержка ожидания готовности после сброса, итерации */
```

### 5.2. Макросы

| Макрос | Описание |
|---|---|
| `LL_SPIFI_WAIT_COMMAND_DONE()` | Ожидание завершения отправки команды или данных. Задержка в циклах — `LL_SPIFI_CMD_TIMEOUT`. Возврат: 0 — успех, -1 — таймаут. Опрашивает `STAT.INTRQ` |
| `LL_SPIFI_WAIT_SPIFI_READY()` | Ожидание готовности блока SPIFI после сброса. Задержка — `LL_SPIFI_RESET_TIMEOUT`. Возврат: 0 — успех, -1 — таймаут. Опрашивает `STAT.RESET == 0` |
| `LL_SPIFI_RESET()` | Сброс блока SPIFI (`STAT = RESET`) с последующим ожиданием готовности |

### 5.3. Функции

#### `void ll_spifi_msp_init()`
Инициализация тактирования и настройка выводов для SPIFI: запись `PAD_CONFIG->PORT_2_CFG` и `PORT_2_PUPD`, включение тактирования SPIFI через `PM->CLK_AHB_SET = PM_CLOCK_AHB_SPIFI_M`.

#### `int ll_spifi_send_command(uint32_t cmdRegCfg, uint32_t address, uint16_t bufferSize, uint8_t *readBuffer, uint8_t *writeBuffer, uint32_t interimData)`
Отправка команды SPIFI:

- `cmdRegCfg` — конфигурация команды, передаваемая в регистр CMD;
- `address` — адрес операции относительно начала флеш-памяти в байтах;
- `bufferSize` — размер принимаемых/передаваемых данных в байтах;
- `readBuffer` — буфер для сохранения принятых данных в операциях чтения;
- `writeBuffer` — буфер передаваемых данных в операциях записи;
- `interimData` — промежуточные данные, до 4 байт.

Поведение (по аналогии с `HAL_SPIFI_SendCommand_LL`): сброс `INTRQ` → запись `ADDR`, `IDATA`, запуск `CMD = cmdRegCfg | DATALEN(bufferSize)` → циклическая выгрузка/считывание байт через `DATA8` в зависимости от бита `DOUT` → ожидание завершения через `LL_SPIFI_WAIT_COMMAND_DONE()`.

Возврат: 0 — успех, -1 — таймаут.

### 5.4. Отличия от HAL

| Аспект | `mik32_hal_spifi` (HAL) | `mik32_ll_spifi` (LL) |
|---|---|---|
| Интерфейс | Функции с `SPIFI_HandleTypeDef` | Голые функции/макросы, работа с регистром блока напрямую |
| Тайм-аут ожидания команды | Параметр `timeout` вызывающего | Фиксированный `LL_SPIFI_CMD_TIMEOUT` = 128 итераций |
| Код возврата | `HAL_StatusTypeDef` (HAL_OK/HAL_ERROR/HAL_TIMEOUT) | `int`: 0 / -1 |
| Проверка аргументов | Есть (проверка NULL-буферов при ненулевом размере) | Нет |
| Poll-команды (аппаратный POLL бит CMD) | Поддерживаются в `HAL_SPIFI_SendCommand_LL` | Не поддерживаются |
| Режим памяти (MCMD/CLIMIT, кеширование) | `HAL_SPIFI_MemoryMode_Init`, `MemoryMode_Init_LL` | Нет |
| Настройка выводов | Через `HAL_GPIO_Init` (HAL_SPIFI_MspInit) или напрямую (MspInit_LL) | `ll_spifi_msp_init` напрямую через `PAD_CONFIG` и `PM->CLK_AHB_SET` |
| Размещение кода | Секция `.ram_text`, `noinline` | Секция `.ram_text`, `noinline` |

---

## 6. Особенности и ограничения

### SPI

- Инициализация `HAL_SPI_Init` в режиме ведомого принудительно выставляет `ManualCS = SPI_MANUALCS_OFF`.
- `ThresholdTX > 8` — ошибка инициализации (`HAL_SPI_Init` возвращает `HAL_ERROR`); максимальное значение порога ограничено размером буфера `SPI_BUFFER_SIZE` = 8.
- Поле «Длина посылки» (`SPI_DATASIZE_*`) определено, но не записывается в регистр CONFIG (строка закомментирована) — фактически обмен байтный.
- При завершении обмена (`HAL_SPI_Exchange`, обработчики IT) SPI выключается и FIFO очищаются только если MANUAL_CS не установлен.
- `HAL_SPI_ClearError` выключает модуль SPI (предупреждение в комментарии).
- При ручном управлении CS SPI нужно включать до перехода CS в активный уровень (предупреждения в комментариях к `HAL_SPI_CS_Enable`, `HAL_SPI_Exchange`, `HAL_SPI_Exchange_IT`).
- `HAL_SPI_Exchange_IT` возвращает `HAL_ERROR` при `ThresholdTX == 0`; статус завершения (`HAL_SPI_STATE_END`/`HAL_SPI_STATE_ERROR`) устанавливается в обработчике прерываний.
- Обработчики ошибок (`HAL_SPI_RXOverflow_IRQ`, `HAL_SPI_ModeFail_IRQ`) переводят модуль в `HAL_SPI_STATE_ERROR` и запрещают все прерывания SPI.
- DMA в модуле SPI не поддерживается (в коде нет упоминаний DMA).
- Для `SPI_0` выводы CS0–CS3 разбросаны по разным портам (GPIO0_4, GPIO1_14, GPIO1_15, GPIO2_6) — см. таблицу в MSP.

### SPIFI

- Все функции SPIFI размещаются в секции `.ram_text` (`noinline`) — это позволяет использовать их при XIP-выполнении из внешней флеш; префикс секции настраивается макросом `HAL_SPIFI_FUNC_SECTION_PREFIX`.
- `HAL_SPIFI_MspInit` — weak, может быть переопределена пользователем.
- Тайм-аут SPIFI по умолчанию: `HAL_SPIFI_TIMEOUT` = 100000 итераций.
- Аппаратный бит `CTRL.DMAEN` есть в конфигурации, но DMA-обмен в коде HAL не реализован — данные передаются циклами через `DATA8`.
- Прерывание SPIFI (`CTRL.INTEN`, `STAT.INTRQ`) обрабатывается только опросом в цикле; выделенного обработчика IRQ нет.
- `HAL_SPIFI_IsConfigured` сравнивает `CTRL`/`MCMD`/`STAT` с reset-значениями 0x400FFFFF / 0x03800000 / 0x02000001 — используется, чтобы не перенастраивать SPIFI в работающей из flash программе.
- Параметр `timeout` у inline-функции `HAL_SPIFI_IsInterruptRequest` не используется.

### W25Qxx

- Проверка производителя: только ID 0xEF (Winbond); иначе QuadEnable возвращает `HAL_ERROR`. Таблиц идентификаторов конкретных микросхем в коде нет.
- Перед каждой операцией записи/стирания обязательно выполняется `WriteEnable`; после — ожидание сброса BUSY опросом SREG1 (`WaitBusy`) либо аппаратным poll (`WaitBusy_Polling`).
- Ошибки статуса операций чтения (`ReadSREG`, чтение Manufacturer ID) не обрабатываются — при тайм-ауте возвращается 0/нулевой ID.
- Функции `HAL_SPIFI_W25_VolatileSRWriteEnable`, `HAL_SPIFI_W25_ReadManufacturerDeviceIDQuadIO`, `HAL_SPIFI_W25_TestAndInitMode` определены в `.c`, но не объявлены в `.h`.
- В `AutoChooseMode` не обрабатывается тайм-аут сброса блока SPIFI (пометка `//!` в коде); выбранное режимом возвращается только косвенно (через настроенный контроллер).
- Порядок перебора режимов: QPI Continuous → QSPI Continuous → QPI → QSPI → Dual Continuous → Dual → Single; «Fast Read в QPI не дает преимуществ по быстродействию» (комментарий в коде).
- Блок-ерейзы 32K/64K и команды suspend/resume, power-down, security-регистрами, JEDEC ID, unique ID, SFDP перечислены в enum опкодов, но отдельных функций HAL для них нет.

### PSRAM

- Все функции возвращают `void` — результат выполнения команды не контролируется.
- `Quad_Write_QPI` использует в конфигурации команды опкод `WRITE` (0x02) вместо `QUAD_WRITE` (0x38) — так в исходном коде.
- Проблема микросхемы APS6404L-3SQR: FAST_READ (0x0B) в QPI-режиме дает ошибки данных (данные на 14.08.2024).
- Нет операций стирания (PSRAM — ОЗУ).

### LL-SPIFI

- Тайм-ауты фиксированы (128 итераций) и настраиваются только переопределением макросов `LL_SPIFI_CMD_TIMEOUT` / `LL_SPIFI_RESET_TIMEOUT` до включения заголовочного файла.
- Возвращаемые коды — `0` / `-1`, а не статусы HAL.
- Библиотека не содержит режимов памяти SPIFI (MCMD/CLIMIT/кеш) — только периферийный обмен командами.

### Неясные моменты (по коду)

- В `SPIFI_HandleTypeDef` поле `CS_High` описано как uint8_t без комментария; регистр `CTRL.CSHIGH` — 4-битное поле. Точная семантика значения по коду не следует (предположительно — активные выводы CS/уровень CS_HIGH, но в комментарии это не подтверждено).
- Назначение бита `SPIFI_CONFIG_CTRL_TIMEOUT` (младшие 16 бит CTRL) по коду не раскрывается; в `HAL_SPIFI_ExtractCTRL` эти биты заполняются единицами (0x0000FFFF «CS_HIGH = 0xF + Reserved = 0xFFFF»).
- В `mik32_hal_spi.h` макрос `__HAL_SPI_GET_FLAG` проверяет регистр `ENABLE`, а не `INT_STATUS` (возможно, опечатка в исходном коде) — описано как есть.
