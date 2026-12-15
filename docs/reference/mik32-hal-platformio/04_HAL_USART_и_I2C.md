# USART и I2C

Раздел описывает модули HAL `mik32_hal_usart` (файлы `hal/peripherals/Include/mik32_hal_usart.h`, `hal/peripherals/Source/mik32_hal_usart.c`) и `mik32_hal_i2c` (`hal/peripherals/Include/mik32_hal_i2c.h`, `hal/peripherals/Source/mik32_hal_i2c.c`), а также определения регистров из `shared/periphery/uart.h` и `shared/periphery/i2c.h`.

---

## 1. USART (модуль mik32_hal_usart)

### 1.1. Назначение и возможности

Модуль управляет последовательными портами USART микроконтроллера MIK32V2. Из кода и комментариев к заголовку видны следующие возможности:

- **Асинхронный и синхронный режимы** (`HAL_USART_Mode_enum`: `Asynchronous_Mode`, `Synchronous_Mode`). В синхронном режиме включается тактовый сигнал (бит `CLKEN` регистра CONTROL2, ставится, если `mode == Synchronous_Mode`), настраиваются полярность и фаза (`CPOL`/`CPHA` — из поля `xck_mode`) и наличие тактового импульса при передаче стоп-бита (`last_byte_clock`, бит `LBCL`).
- **Форматы кадра**: 7, 8 или 9 бит данных (`HAL_USART_Frame_enum`), 1 или 2 стоп-бита, бит чётности с возможностью инверсии (`parity_bit`, `parity_bit_inversion`).
- **Направление битов**: LSB-first или MSB-first (`bit_direction`).
- **Инверсия сигналов**: инверсия данных (`data_inversion`), TXD (`tx_inversion`), RXD (`rx_inversion`), перестановка линий RXD и TXD (`swap`).
- **Режим обратной внутренней петли (loopback)** — поле `lbm`, в комментарии: «Режим обратной внутренней петли (TX и RTS замыкаются на RX и CTS): Enable / Disable».
- **Полудуплекс** (`HAL_USART_ChannelMode_enum`: `Semiduplex_Mode` → бит `HDSEL` CONTROL3; по умолчанию `Duplex_Mode`).
- **Аппаратный контроль потока**: линии RTS/CTS (включая режим `Modem_mode` для RTS — бит `RTSE` CONTROL3), а также modem-линии RI, DSR, DTR, DDIS, DCD (регистр MODEM и его описания в структуре `HAL_USART_Modem_TypeDef`).
- **Реакция на переполнение приёмного регистра RXDATA** — поле `overwrite` (бит `OVRDIS` CONTROL3): «overwrite Disable: данные не перезаписываются, устанавливается флаг ошибки (ORE); overwrite Enable: данные перезаписываются, флаг ORE не устанавливается».
- **Break-состояния**: генерация break на TXD (`tx_break_mode`, бит `BKRQ` CONTROL3) и детектирование break на RX (флаг LBDF, прерывание LBDIE).
- **Запрос DMA**: отдельные поля `dma_tx_request` (бит `DMAT` CONTROL3) и `dma_rx_request` (бит `DMAR` CONTROL3).
- **Установка скорости**: поле `baudrate`, регистр DIVIDER; в комментарии к полю: «Baudrate: максимальное значение - частота APB_P / 16».
- **Прерывания**: 8 источников (см. структуру `HAL_USART_Interrupt_TypeDef` и раздел 1.5).

Режим «ведущий/ведомый» для USART в коде не различается — это последовательный порт с настраиваемым дуплексом/полудуплексом, контроллером потока RTS/CTS и modem-сигналами.

Поддерживаются два экземпляра: `UART_0` и `UART_1` (в `HAL_USART_MspInit`).

### 1.2. Регистр модуля (`UART_TypeDef`, shared/periphery/uart.h)

| Регистр | Назначение (по именам) |
|---|---|
| CONTROL1 | Управление кадром (M1/M0 — размер кадра, PCE/PS — чётность), прерывания PEIE, TXEIE, TCIE, RXNEIE, IDLEIE; биты TE (передатчик), RE (приёмник), UE (включение модуля) |
| CONTROL2 | Направление битов (MSBFIRST), инверсии (DATAINV, TXINV, RXINV), SWAP, LBM, STOP_1 (стоп-биты), CLKEN, CPOL, CPHA, LBCL, LBDIE |
| CONTROL3 | OVRDIS, CTSIE, CTSE, RTSE, DMAT, DMAR, HDSEL, BKRQ, EIE |
| DIVIDER | Делитель скорости (поле BRR, 16 бит) |
| FLAGS | Флаги: REACK, TEACK, BUSY, CTS, CTSIF, LBDF, TXE, TC, RXNE, IDLE, ORE, NF, FE, PE |
| RXDATA / TXDATA | Приёмный / передающий регистр данных |
| MODEM | Состояние и флаги modem-линий: DTR, DCD, RI, DSR; флаги DCDIF, RIIF, DSRIF |

### 1.3. ENUM и #define (полные таблицы)

#### `#define USART_TIMEOUT_DEFAULT` = 0

Значение поля `timeout`, при котором таймаут вычисляется автоматически по скорости и формату кадра (см. `HAL_USART_Transmit` / `HAL_USART_Receive`).

#### `HAL_USART_EnableDisable_enum`

| Значение | Числовое значение |
|---|---|
| `Enable` | 1 |
| `Disable` | 0 |

#### `HAL_USART_Frame_enum` — формат кадра

| Значение | Код | Назначение |
|---|---|---|
| `Frame_8bit` | 0b00 | 8 бит данных |
| `Frame_9bit` | 0b01 | 9 бит данных |
| `Frame_7bit` | 0b10 | 7 бит данных |

#### `HAL_USART_BitDirection_enum`

| Значение | Код | Назначение |
|---|---|---|
| `MSB_First` | 1 | Передача со старшего бита |
| `LSB_First` | 0 | Передача с младшего бита |

#### `HAL_USART_StopBit_enum`

| Значение | Код | Назначение |
|---|---|---|
| `StopBit_1` | 0 | 1 стоп-бит |
| `StopBit_2` | 1 | 2 стоп-бита |

#### `HAL_USART_Mode_enum`

| Значение | Код | Назначение |
|---|---|---|
| `Synchronous_Mode` | 1 | Синхронный режим (тактовый сигнал XCK) |
| `Asynchronous_Mode` | 0 | Асинхронный режим |

#### `HAL_USART_XCK_Mode_enum` — режим тактирования в синхронном режиме

| Значение | Код | Назначение (по комментарии к полю `xck_mode`) |
|---|---|---|
| `XCK_Mode0` | 0b00 | лог.0 вне транзакции, фиксация по фронту CK |
| `XCK_Mode1` | 0b01 | лог.0 вне транзакции, фиксация по спаду CK |
| `XCK_Mode2` | 0b10 | лог.1 вне транзакции, фиксация по фронту CK |
| `XCK_Mode3` | 0b11 | лог.1 вне транзакции, фиксация по спаду CK |

#### `HAL_USART_ChannelMode_enum`

| Значение | Код | Назначение |
|---|---|---|
| `Duplex_Mode` | 0 | Дуплекс |
| `Semiduplex_Mode` | 1 | Полудуплекс (бит HDSEL) |

#### `HAL_USART_RTS_mode_enum`

| Значение | Код | Назначение |
|---|---|---|
| `AlwaysEnable_mode` | 0 | RTS всегда активен |
| `Modem_mode` | 1 | RTS управляется аппаратно (бит RTSE) |

### 1.4. Структуры конфигурации

#### `USART_HandleTypeDef` — дескриптор модуля

Все поля:

| Поле | Тип | Назначение / допустимые значения |
|---|---|---|
| `Instance` | `UART_TypeDef*` | Экземпляр порта (`UART_0` или `UART_1`) |
| `transmitting` | `HAL_USART_EnableDisable_enum` | Передача: `Enable` / `Disable` (бит TE) |
| `receiving` | `HAL_USART_EnableDisable_enum` | Приём: `Enable` / `Disable` (бит RE) |
| `frame` | `HAL_USART_Frame_enum` | Формат кадра: `Frame_7bit`, `Frame_8bit` или `Frame_9bit` |
| `parity_bit` | `HAL_USART_EnableDisable_enum` | Бит чётности: `Enable` / `Disable` (бит PCE) |
| `parity_bit_inversion` | `HAL_USART_EnableDisable_enum` | Инверсия бита чётности: `Enable` / `Disable` (бит PS) |
| `bit_direction` | `HAL_USART_BitDirection_enum` | Направление битов: `LSB_First` / `MSB_First` (бит MSBFIRST) |
| `data_inversion` | `HAL_USART_EnableDisable_enum` | Инверсия данных: `Enable` / `Disable` (бит DATAINV) |
| `tx_inversion` | `HAL_USART_EnableDisable_enum` | Инверсия TXD: `Enable` / `Disable` (бит TXINV) |
| `rx_inversion` | `HAL_USART_EnableDisable_enum` | Инверсия RXD: `Enable` / `Disable` (бит RXINV) |
| `swap` | `HAL_USART_EnableDisable_enum` | Поменять RXD и TXD местами: `Enable` / `Disable` (бит SWAP) |
| `lbm` | `HAL_USART_EnableDisable_enum` | Режим обратной внутренней петли (TX и RTS замыкаются на RX и CTS): `Enable` / `Disable` (бит LBM) |
| `stop_bit` | `HAL_USART_StopBit_enum` | Стоп-бит: `StopBit_1` / `StopBit_2` (бит STOP_1) |
| `mode` | `HAL_USART_Mode_enum` | Режим: `Asynchronous_Mode` / `Synchronous_Mode` (бит CLKEN) |
| `xck_mode` | `HAL_USART_XCK_Mode_enum` | Выбор режима тактирования в синхронном режиме: `XCK_Mode0`…`XCK_Mode3` (биты CPOL/CPHA) |
| `last_byte_clock` | `HAL_USART_EnableDisable_enum` | Управление тактовым импульсом при передаче стоп-бита (только в синхронном режиме): `Enable` — импульс присутствует, `Disable` — отсутствует (бит LBCL) |
| `overwrite` | `HAL_USART_EnableDisable_enum` | Реакция на переполнение RXDATA: `Disable` — данные не перезаписываются, устанавливается флаг ORE; `Enable` — данные перезаписываются, флаг ORE не устанавливается (бит OVRDIS) |
| `rts_mode` | `HAL_USART_RTS_mode_enum` | Режим RTS: `AlwaysEnable_mode` / `Modem_mode` (бит RTSE) |
| `dma_tx_request` | `HAL_USART_EnableDisable_enum` | Запрос DMA при передаче (бит DMAT CONTROL3): `Enable` / `Disable` |
| `dma_rx_request` | `HAL_USART_EnableDisable_enum` | Запрос DMA при приёме (бит DMAR CONTROL3): `Enable` / `Disable` |
| `channel_mode` | `HAL_USART_ChannelMode_enum` | Режим канала: `Duplex_mode` / `Semiduplex_mode` (бит HDSEL) |
| `tx_break_mode` | `HAL_USART_EnableDisable_enum` | Break-режим на TXD: `Enable` / `Disable` (бит BKRQ CONTROL3) |
| `Interrupt` | `HAL_USART_Interrupt_TypeDef` | Разрешения прерываний (см. ниже) |
| `Modem` | `HAL_USART_Modem_TypeDef` | Настройка modem-линий (см. ниже) |
| `baudrate` | `uint32_t` | Скорость, бит/с. «максимальное значение - частота APB_P / 16» (комментарий в коде). В `HAL_USART_Init` проверяется: если DIVIDER < 16 — возвращается `HAL_ERROR` |

#### `HAL_USART_Interrupt_TypeDef` — разрешения прерываний

| Поле | Тип | Назначение (по комментариям) | Регистр/бит |
|---|---|---|---|
| `peie` | `HAL_USART_EnableDisable_enum` | Прерывание при обнаружении ошибки в бите четности | CONTROL1 / PEIE |
| `txeie` | `HAL_USART_EnableDisable_enum` | Прерывание по флагу «регистр передатчика пуст» | CONTROL1 / TXEIE |
| `tcie` | `HAL_USART_EnableDisable_enum` | Прерывание по флагу «передача окончена» | CONTROL1 / TCIE |
| `rxneie` | `HAL_USART_EnableDisable_enum` | Прерывание по флагу «регистр приемника не пуст» | CONTROL1 / RXNEIE |
| `idleie` | `HAL_USART_EnableDisable_enum` | Прерывание при отсутствии входных транзакций в течение 8 битовых тактов при установленном флаге RXNE | CONTROL1 / IDLEIE |
| `lbdie` | `HAL_USART_EnableDisable_enum` | Прерывание при обнаружении break-состояния на линии RX | CONTROL2 / LBDIE |
| `ctsie` | `HAL_USART_EnableDisable_enum` | Прерывание по изменению состояния линии CTS | CONTROL3 / CTSIE |
| `eie` | `HAL_USART_EnableDisable_enum` | Прерывание при обнаружении ошибок приема данных (FE, ORE, NF) | CONTROL3 / EIE |

#### `HAL_USART_Modem_TypeDef` — modem-линии

Описания приведены по комментариям в заголовочном файле.

| Поле | Тип | Назначение |
|---|---|---|
| `rts` | `HAL_USART_EnableDisable_enum` | RTS («request to send, запрос на передачу», выход, соединяется с CTS внешнего устройства) — оповещает внешнее устройство, что данный микроконтроллер готов принять байт данных. Активный уровень низкий. Устанавливается в «1» аппаратно во время приема стоп-бита, когда модуль принял данные, но процессор еще не успел их прочитать; после чтения RXDATA автоматически сбрасывается в «0» |
| `cts` | `HAL_USART_EnableDisable_enum` | CTS («clear to send, очищен для записи», вход, соединяется с RTS внешнего устройства) — оповещает микроконтроллер, что принимающее устройство готово принять данные. Активный уровень низкий. Флаг TXC не будет установлен, пока на линии CTS лог.1 |
| `ri` | `HAL_USART_EnableDisable_enum` | RI («ring indicator», вход) — оповещает устройство о том, что внешнее устройство имеет информацию, которую готово передать |
| `dsr` | `HAL_USART_EnableDisable_enum` | DSR (вход, соединяется с DTR внешнего устройства) — определяет, готово ли внешнее устройство к приему данных; обрабатывается программно, при изменении линии устанавливается флаг |
| `dtr` | `HAL_USART_EnableDisable_enum` | DTR (выход, соединяется с DSR внешнего устройства) — сообщает внешнему устройству, что микроконтроллер готов принять данные; управляется программно |
| `ddis` | `HAL_USART_EnableDisable_enum` | DDIS («driver disable», выход) — после чтения байта из RXDATA линия на 1 такт модуля USART устанавливается в лог.1, затем сбрасывается; может использоваться для оповещения внешнего устройства, что данные прочитаны |
| `dcd` | `HAL_USART_EnableDisable_enum` | DCD («data carrier detect», вход) — определяет, подключено ли внешнее устройство к данному |

### 1.5. Функции USART

Функции разделены на три группы: inline-функции управления прерываниями и флагами (заголовок), основные функции передачи/приёма и сервисные функции чтения флагов/модемных линий (`.c`).

#### Вспомогательные inline-функции включения/выключения модуля

| Функция | Прототип | Назначение |
|---|---|---|
| `__HAL_USART_Enable` | `void __HAL_USART_Enable(USART_HandleTypeDef* local)` | Установить бит UE (включение модуля) |
| `__HAL_USART_Disable` | `void __HAL_USART_Disable(USART_HandleTypeDef* local)` | Сбросить бит UE (выключение модуля) |

#### Inline-функции разрешения/запрета прерываний

Все принимают `USART_HandleTypeDef* local`, возвращают `void`.

| Функция | Прерывание (комментарий в коде) | Регистр/бит |
|---|---|---|
| `HAL_USART_PE_EnableInterrupt` / `HAL_USART_PE_DisableInterrupt` | Разрешить/запретить прерывания по признаку ошибки бита четности | CONTROL1 / PEIE |
| `HAL_USART_TXE_EnableInterrupt` / `HAL_USART_TXE_DisableInterrupt` | По признаку «регистр передатчика пуст» | CONTROL1 / TXEIE |
| `HAL_USART_TXC_EnableInterrupt` / `HAL_USART_TXC_DisableInterrupt` | По признаку «передача завершена» | CONTROL1 / TCIE |
| `HAL_USART_RXNE_EnableInterrupt` / `HAL_USART_RXNE_DisableInterrupt` | По признаку «регистр приемника не пуст» | CONTROL1 / RXNEIE |
| `HAL_USART_IDLE_EnableInterrupt` / `HAL_USART_IDLE_DisableInterrupt` | По признаку «активность на линии RX не обнаружена в течение 8 битовых тактов» | CONTROL1 / IDLEIE |
| `HAL_USART_RX_Break_EnableInterrupt` / `HAL_USART_RX_Break_DisableInterrupt` | При обнаружении break-состояния на линии RX | CONTROL2 / LBDIE |
| `HAL_USART_CTS_EnableInterrupt` / `HAL_USART_CTS_DisableInterrupt` | При изменении уровня линии CTS | CONTROL3 / CTSIE |
| `HAL_USART_RX_Error_EnableInterrupt` / `HAL_USART_RX_Error_DisableInterrupt` | При обнаружении ошибки приема данных (FE, ORE, NF) | CONTROL3 / EIE |

#### Inline-функции чтения/записи данных

| Функция | Прототип | Назначение |
|---|---|---|
| `HAL_USART_WriteByte` | `void HAL_USART_WriteByte(USART_HandleTypeDef* local, char data)` | Отправка 1 байта данных на модуль USART для последующей передачи (запись в TXDATA). Возвращает `void` |
| `HAL_USART_ReadByte` | `char HAL_USART_ReadByte(USART_HandleTypeDef* local)` | Чтение принятых модулем USART данных (чтение RXDATA). Возвращает 1 байт принятых данных |

#### Inline-функции очистки флагов

Все принимают `USART_HandleTypeDef* local`, возвращают `void`.

| Функция | Очистка флага (комментарий в коде) |
|---|---|
| `HAL_USART_CTS_ClearToggleFlag` | Флага изменения состояния линии CTS |
| `HAL_USART_RX_ClearBreakFlag` | Флага фиксации break-состояния на линии RX |
| `HAL_USART_TXC_ClearFlag` | Флага TXC («передача завершена») |
| `HAL_USART_TXE_ClearFlag` | Флага TXE («регистр передатчика пуст») |
| `HAL_USART_RXNE_ClearFlag` | Флага RXNE («регистр приемника не пуст») |
| `HAL_USART_IDLE_ClearFlag` | Флага IDLE. «Флаг IDLE устанавливается при отсутствии активности на линии RX в течение 8 битовых тактов при установленном флаге RXNE» |
| `HAL_USART_ReceiveOverwrite_ClearFlag` | Флага ORE. «Устанавливается при попытке перезаписи принятых по RX данных» |
| `HAL_USART_NF_ClearFlag` | Флага NF. «Устанавливается при обнаружении ложных переключений на линии RX» |
| `HAL_USART_StopBitError_ClearFlag` | Флага FE. «Устанавливается при обнаружении ошибок в стоп-бите (битах)» |
| `HAL_USART_ParityError_ClearFlag` | Флага PE. «Устанавливается при обнаружении ошибочного бита четности» |
| `HAL_USART_ClearFlags` | «Очистка всех флагов модуля USART, кроме модемных» — записывает 0xFFFFFFFF в регистр FLAGS |
| `HAL_USART_DCD_ClearToggleFlag` | Флага изменения состояния линии DCD («обнаружение несущей») |
| `HAL_USART_RI_ClearToggleFlag` | Флага изменения состояния линии RI («звонок на телефонной линии») |
| `HAL_USART_DSR_ClearToggleFlag` | Флага изменения состояния линии DSR («источник данных готов») |
| `HAL_USART_ClearModemFlags` | «Очистка модемных флагов модуля USART (флаги изменения DCD, RI, DSR)» |

#### `HAL_USART_MspInit`

```c
__attribute__((weak)) void HAL_USART_MspInit(USART_HandleTypeDef* setting);
```

Инициализация линий GPIO модуля USART. Функция объявлена `weak` — может быть переопределена пользователем. Вызывается из `HAL_USART_Init`. Настраивает:

- **UART_0**: включение тактов (`__HAL_PCC_UART_0_CLK_ENABLE`); на GPIO_0 в режиме `HAL_GPIO_MODE_SERIAL` (без подтяжки): TXD — пин 6 (если `transmitting`), RXD — пин 5 (если `receiving`), RTS — пин 8 (`Modem.rts`), CTS — пин 7 (`Modem.cts`); на GPIO_1 в режиме `HAL_GPIO_MODE_TIMER_SERIAL`: XCK — пин 5 (если `mode == Synchronous_Mode`), DDIS — пин 6, DTR — пин 12, DCD — пин 13, DSR — пин 14, RI — пин 15 (каждая линия подключается, если соответствующее поле modem-структуры включено).
- **UART_1**: такты `__HAL_PCC_UART_1_CLK_ENABLE`; на GPIO_1 (`HAL_GPIO_MODE_SERIAL`): TXD — пин 9, RXD — пин 8, RTS — пин 11, CTS — пин 10; на GPIO_2 (`HAL_GPIO_MODE_TIMER_SERIAL`): XCK — пин 6 (синхронный режим), DDIS — пин 7, DTR — пин 0, DCD — пин 1, DSR — пин 2, RI — пин 3.

Линии подключаются только если соответствующий признак в конфигурации включён (передача/приём/modem-линия).

#### `HAL_USART_Init`

```c
HAL_StatusTypeDef HAL_USART_Init(USART_HandleTypeDef* setting);
```

Инициализация модуля USART. Возвращает `HAL_OK` или `HAL_ERROR`.

Порядок действий по коду:

1. Выключение модуля (`__HAL_USART_Disable` — сброс бита UE).
2. Вызов `HAL_USART_MspInit` (настройка GPIO и тактов).
3. Формирование и запись CONTROL1: биты кадра (M0/M1 из `frame`), PCE (`parity_bit`), PS (`parity_bit_inversion`), разрешения прерываний PEIE, TXEIE, TCIE, RXNEIE, IDLEIE из `Interrupt`.
4. Формирование и запись CONTROL2: MSBFIRST (`bit_direction`), DATAINV, TXINV, RXINV, SWAP, LBM, STOP_1 (`stop_bit`), CLKEN (`mode`), CPOL/CPHA (из `xck_mode`), LBCL (`last_byte_clock`), LBDIE (`Interrupt.lbdie`).
5. Формирование и запись CONTROL3: OVRDIS (`overwrite`), CTSE (`Modem.cts`), RTSE (`rts_mode`), DMAT (`dma_tx_request`), DMAR (`dma_rx_request`), HDSEL (`channel_mode`), BKRQ (`tx_break_mode`), CTSIE, EIE (`Interrupt`).
6. Если `Modem.dtr` включён — устанавливается бит DTR в регистре MODEM.
7. Расчёт делителя: `DIVIDER = (частота системы / (DIV_AHB+1) / (DIV_APB_P+1)) / baudrate`. **Если DIVIDER < 16 — возвращается `HAL_ERROR`** (скорость выше допустимой).
8. Включение передатчика (TE) и/или приёмника (RE) по флагам `transmitting`/`receiving`, включение модуля (UE).
9. Ожидание готовности: при передаче — цикл `while(!HAL_USART_Read_TransmitEnableAck(setting))` (ожидание флага TEACK), при приёме — ожидание REACK. **Ожидание бесконечное (блокирующее), без таймаута.**

#### `HAL_USART_Transmit`

```c
bool HAL_USART_Transmit(USART_HandleTypeDef* local, char data, uint32_t timeout);
```

Передача 1 байта данных через интерфейс USART. Возвращает `true` при успехе, `false` при таймауте.

- Если `timeout == USART_TIMEOUT_DEFAULT` (0), таймаут вычисляется автоматически: `timeout = (1000000 / baudrate) * div`, где `div = 2 + (7|8|9 по frame) + (1|2 по stop_bit)` — то есть примерно длительность одной транзакции в микросекундах (1 µs на бит × количество бит кадра + 2).
- Байт записывается в TXDATA, затем функция **блокирующе** ждёт установки флага TXC («передача завершена»), сверяясь с таймером `HAL_Micros()` (таймаут — в микросекундах). Возвращает `false`, если таймаут истёк.

Обратите внимание: функция ждёт именно полного завершения передачи кадра (TC), а не просто освобождения регистра передатчика.

#### `HAL_USART_Write`

```c
bool HAL_USART_Write(USART_HandleTypeDef* local, char* buffer, uint32_t len, uint32_t timeout);
```

Передача массива данных. Последовательно вызывает `HAL_USART_Transmit` для каждого байта. Возвращает `true`, если все байты переданы успешно. Особенности: используется побитовое «И» (`n_error &= ...`), поэтому **при ошибке на одном байте цикл не прерывается** — оставшиеся байты всё равно передаются, а возвращается `false`.

#### `HAL_USART_Print`

```c
bool HAL_USART_Print(USART_HandleTypeDef* local, char* str, uint32_t timeout);
```

Передача строки через интерфейс USART. Строка обязательно должна оканчиваться символом `'\0'` (комментарий в коде). Возвращает `true`, если все символы переданы; поведение при ошибке аналогично `HAL_USART_Write` (цикл не прерывается).

#### `HAL_USART_Receive`

```c
bool HAL_USART_Receive(USART_HandleTypeDef* local, char* buf, uint32_t timeout);
```

Приём 1 байта данных. «Функция включает в себя цикл ожидания приема данных и чтение полученных данных» (комментарий). Возвращает `true`, если транзакция успешна; `false` — ошибка таймаута.

- Автоматический расчёт таймаута при `timeout == USART_TIMEOUT_DEFAULT` — так же, как в `HAL_USART_Transmit`.
- **Предупреждение из комментария**: «Не рекомендуется использование значения USART_TIMEOUT_DEFAULT, так как оно ненамного превышает длину одной транзакции по времени».
- Ожидание флага RXNE с контролем таймаута по `HAL_Micros()`; после приёма байт читается из RXDATA в `*buf`.

#### `HAL_USART_Read`

```c
bool HAL_USART_Read(USART_HandleTypeDef* local, char* buffer, uint32_t len, uint32_t timeout);
```

Приём массива данных. Последовательно вызывает `HAL_USART_Receive`. Возвращает `true`, если все байты приняты; при ошибке цикл не прерывается (`n_error &= ...`).

#### Функции чтения флагов состояния

Все имеют прототип `bool HAL_USART_...(USART_HandleTypeDef* local)` и возвращают `true`, если флаг установлен (линия активна), и `false`, если сброшен. Все неблокирующие (чтение регистра FLAGS/MODEM).

| Функция | Что читает (комментарий) |
|---|---|
| `HAL_USART_Read_ReceiveEnableAck` | Флаг готовности приёма (REACK) |
| `HAL_USART_Read_TransmitEnableAck` | Флаг готовности передачи (TEACK) |
| `HAL_USART_CTS_ReadLevel` | Состояние линии CTS. Комментарий в коде: «true, если линия активна (0); false - если не активна (1)». При этом по коду возвращается `true` при единичном бите флага CTS — несоответствие комментария и кода присутствует в источнике |
| `HAL_USART_CTS_ReadToggleFlag` | Флаг изменения состояния линии CTS (CTSIF): «true, если изменение уровня произошло со времени последнего сброса» |
| `HAL_USART_RX_ReadBreakFlag` | Флаг фиксации break-состояния на линии RX (LBDF) |
| `HAL_USART_TXC_ReadFlag` | Флаг TXC («передача завершена») |
| `HAL_USART_TXE_ReadFlag` | Флаг TXE («регистр передатчика пуст») |
| `HAL_USART_RXNE_ReadFlag` | Флаг RXNE («регистр приемника не пуст») |
| `HAL_USART_IDLE_ReadFlag` | Флаг IDLE («отсутствие активности на линии RX в течение 8 битовых тактов при установленном флаге RXNE») |
| `HAL_USART_ReceiveOverwrite_ReadFlag` | Флаг ORE (перезапись принятых данных) |
| `HAL_USART_NF_ReadFlag` | Флаг NF (ложные переключения на линии RX) |
| `HAL_USART_StopBitError_ReadFlag` | Флаг FE (ошибки в стоп-бите) |
| `HAL_USART_ParityError_ReadFlag` | Флаг PE (ошибочный бит чётности) |

#### `xputc`

```c
__attribute__((weak)) void xputc(char c);
```

Отправка 1 байта данных (используется в функции `xprintf`). Реализация жёстко привязана к `UART_0`: запись в `UART_0->TXDATA` и ожидание флага TC с таймаутом, равным `USART_TIMEOUT_DEFAULT` (0 мкс) — по коду цикл прерывается, как только с момента записи прошла более 0 микросекунд, либо когда установлен флаг TC. Функция `weak`, может быть переопределена.

#### Функции modem-линий

| Функция | Прототип | Назначение |
|---|---|---|
| `HAL_USART_Set_DTR` | `void HAL_USART_Set_DTR(USART_HandleTypeDef* local, HAL_USART_EnableDisable_enum en)` | Управление линией DTR («готов к приему»): установка/сброс бита DTR в регистре MODEM |
| `HAL_USART_DCD_Status` | `bool HAL_USART_DCD_Status(USART_HandleTypeDef* local)` | Чтение состояния линии DCD («обнаружение несущей») |
| `HAL_USART_DCD_ReadToggleFlag` | `bool ...` | Чтение флага изменения состояния линии DCD (DCDIF) |
| `HAL_USART_RI_Status` | `bool ...` | Чтение состояния линии RI («звонок на телефонной линии») |
| `HAL_USART_RI_ReadToggleFlag` | `bool ...` | Чтение флага изменения состояния линии RI (RIIF) |
| `HAL_USART_DSR_Status` | `bool ...` | Чтение состояния линии DSR («источник данных готов») |
| `HAL_USART_DSR_ReadToggleFlag` | `bool ...` | Чтение флага изменения состояния линии DSR (DSRIF) |

Все перечисленные функции — неблокирующие, возвращают `true`/`false`.

В заголовочном файле также есть **закомментированные** (нереализованные) прототипы: `HAL_USART_Printf`, `HAL_USART_PrintBefore`, `HAL_USART_Print_c`, `HAL_USART_Print_s`.

### 1.6. Прерывания и DMA USART

**Прерывания.** Источники прерываний и их разрешение:

| Прерывание | Бит | Как активировать |
|---|---|---|
| Ошибка бита чётности (PE) | CONTROL1.PEIE | Поле `Interrupt.peie` при инициализации либо `HAL_USART_PE_EnableInterrupt` |
| Регистр передатчика пуст (TXE) | CONTROL1.TXEIE | `Interrupt.txeie` / `HAL_USART_TXE_EnableInterrupt` |
| Передача завершена (TC) | CONTROL1.TCIE | `Interrupt.tcie` / `HAL_USART_TXC_EnableInterrupt` |
| Регистр приёмника не пуст (RXNE) | CONTROL1.RXNEIE | `Interrupt.rxneie` / `HAL_USART_RXNE_EnableInterrupt` |
| Линия RX без activity 8 тактов (IDLE) | CONTROL1.IDLEIE | `Interrupt.idleie` / `HAL_USART_IDLE_EnableInterrupt` |
| Break на линии RX (LBD) | CONTROL2.LBDIE | `Interrupt.lbdie` / `HAL_USART_RX_Break_EnableInterrupt` |
| Изменение линии CTS | CONTROL3.CTSIE | `Interrupt.ctsie` / `HAL_USART_CTS_EnableInterrupt` |
| Ошибки приёма FE/ORE/NF | CONTROL3.EIE | `Interrupt.eie` / `HAL_USART_RX_Error_EnableInterrupt` |

В самих этих файлах **нет кода обработчика прерываний USART и нет настройки NVIC** — разрешение прерываний в контроллере прерываний (NVIC) и обработчик должны настраиваться вне рассматриваемых модулей (или пользователем). Обработчик должен очищать соответствующие флаги предоставленными inline-функциями (`HAL_USART_*_ClearFlag`), иначе прерывание будет повторяться.

**DMA.** Модуль поддерживает аппаратные запросы DMA: `dma_tx_request` (DMAT — запрос при передаче) и `dma_rx_request` (DMAR — запрос при приёме). Активация — установить поля в `Enable` до вызова `HAL_USART_Init`. Для работы требуется внешний канал DMA (в данных файлах его настройка не выполняется — код DMA-канала находится в другом модуле HAL). Функции `HAL_USART_Write`/`HAL_USART_Read` сами DMA не используют — они работают в блокирующем режиме.

---

## 2. I2C (модуль mik32_hal_i2c)

### 2.1. Назначение и возможности

Модуль управляет интерфейсом I2C микроконтроллера. Возможности, видимые из кода:

- **Режимы ведущего и ведомого** (`HAL_I2C_ModeTypeDef`: `HAL_I2C_MODE_MASTER`, `HAL_I2C_MODE_SLAVE`).
- **Адресация**: 7-битный и 10-битный адрес ведомого (режим определяется автоматически по значению адреса: ≤ 0x7F — 7 бит, иначе 10 бит); для ведомого — основной собственный адрес OA1 (7 или 10 бит), дополнительный 7-битный адрес OA2 с маской сравнения, адрес общего вызова (general call).
- **Скорость**: задаётся полем `frequency` (частота SCL) и `duty_factor` (скважность); функция `HAL_I2C_calcFreqCoef` рассчитывает регистр TIMINGR (PRESC, SCLH, SCLL, SCLDEL, SDADEL). Явного ограничения по максимальной скорости в коде нет.
- **Растягивание SCL (clock stretching)**: режим `NOSTRETCH` (для ведомого; для ведущего в `HAL_I2C_Init` всегда принудительно `I2C_NOSTRETCH_DISABLE`).
- **Аппаратный контроль байта ведомым (SBC)**: режим `SBC`, несовместимый с `NOSTRETCH` (комментарии в коде).
- **Режим AUTOEND**: автоматическая генерация STOP ведущим после передачи NBYTES байт; при объёме > 255 байт используется режим RELOAD (перезапись NBYTES); «При RELOAD = 1 AUTOEND игнорируется» (комментарий).
- **Фильтры**: аналоговый (ANFOFF) и цифровой (DNF, 0…15). «DNF можно менять только при PE = 0» (комментарий).
- **Три режима обмена**: блокирующий (polling), прерывания (IT) и DMA.
- **Объём передачи**: блокирующие функции принимают `DataSize` типа `uint16_t` (до 65535 байт, поблочная перезагрузка NBYTES); **в DMA-режиме — не более 255 байт** (иначе `HAL_ERROR`).
- Поддерживаются два экземпляра: `I2C_0` и `I2C_1`.

### 2.2. Регистр модуля (`I2C_TypeDef`, shared/periphery/i2c.h)

| Регистр | Содержимое (по mask-определениям) |
|---|---|
| CR1 | PE (включение), разрешения прерываний TXIE, RXIE, ADDRIE, NACKIE, STOPIE, TCIE, ERRIE; DNF[3:0] (цифровой фильтр), ANFOFF (отключение аналогового фильтра), TXDMAEN, RXDMAEN (DMA), SBC, NOSTRETCH, GCEN (general call) |
| CR2 | SADD[9:0] (адрес ведомого), RD_WRN (направление), ADD10 (10-битный адрес), HEAD10R, START, STOP, NACK, NBYTES[7:0], RELOAD, AUTOEND |
| OAR1 | OA1 (собственный адрес 1, до 10 бит), OA1MODE (режим 10 бит), OA1EN (включение) |
| OAR2 | OA2 (дополнительный адрес, 7 бит), OA2MSK[2:0] (маска), OA2EN (включение) |
| TIMINGR | PRESC[3:0], SCLDEL[3:0], SDADEL[3:0], SCLH[7:0], SCLL[7:0] |
| ISR | Флаги: TXE, TXIS, RXNE, ADDR, NACKF, STOPF, TC, TCR, BERR, ARLO, OVR, BUSY, DIR, ADDCODE |
| ICR | Сброс флагов: ADDRCF, NACKCF, STOPCF, BERRCF, ARLOCF, OVRCF |
| RXDR / TXDR | Регистры приёма / передачи данных |

### 2.3. #define (полные)

| Имя | Значение | Назначение (комментарий в коде) |
|---|---|---|
| `I2C_TIMEOUT_DEFAULT` | 1000000 | «Количество циклов ожидания установки флага TXIS или RXNE» |
| `TSYNC_SIGMA_FACTOR` | 10 | «Суммарное количество тактов i2cclk, уходящих на ожидание установки лог.1 на SCL» |
| `I2C_NBYTE_MAX` | 255 | «Максимальное количество байт в посылке (NBYTES)» |
| `I2C_ADDRESS_7BIT_MAX` | 0x7F | «Максимальный 7 битный адрес» |
| `I2C_ADDRESS_10BIT_MAX` | 0x3FF | «Максимальный 10 битный адрес» |
| `I2C_INTMASK` | 0b11111110 | «Маска для разрешенных прерываний» (биты TXIE…ERRIE регистра CR1) |

### 2.4. ENUM (полные таблицы)

#### `HAL_I2C_ErrorTypeDef` — номера ошибок I2C

| Значение | Код | Назначение (комментарий) |
|---|---|---|
| `I2C_ERROR_NONE` | 0 | Ошибок нет |
| `I2C_ERROR_TIMEOUT` | 1 | Превышено ожидание установки флага TXIS или RXNE |
| `I2C_ERROR_NACK` | 2 | Во время передачи не получено подтверждение данных (NACK) |
| `I2C_ERROR_BERR` | 3 | Ошибка шины |
| `I2C_ERROR_ARLO` | 4 | Проигрыш арбитража |
| `I2C_ERROR_OVR` | 5 | Переполнение или недозагрузка |
| `I2C_ERROR_STOP` | 6 | Обнаружение STOP на линии |

#### `HAL_I2C_AddressingModeTypeDef` — режим адреса

| Значение | Код | Назначение |
|---|---|---|
| `I2C_ADDRESSINGMODE_7BIT` | 0 | 7 битный адрес |
| `I2C_ADDRESSINGMODE_10BIT` | 1 | 10 битный адрес |

*Примечание: в текущей структуре `I2C_InitTypeDef` поля `AddressingMode` нет (упоминание осталось только в закомментированном коде `HAL_I2C_OwnAddress1`); режим 7/10 бит определяется автоматически по значению адреса.*

#### `HAL_I2C_DualAddressTypeDef`

| Значение | Код | Назначение |
|---|---|---|
| `I2C_DUALADDRESS_DISABLE` | 0 | Выключить дополнительный адрес |
| `I2C_DUALADDRESS_ENABLE` | 1 | Включить дополнительный адрес |

#### `HAL_I2C_GeneralCallTypeDef`

| Значение | Код | Назначение |
|---|---|---|
| `I2C_GENERALCALL_DISABLE` | 0 | Выключить адрес общего вызова |
| `I2C_GENERALCALL_ENABLE` | 1 | Включить адрес общего вызова |

#### `HAL_I2C_NoStretchModeTypeDef` — режим удержания SCL ведомым

| Значение | Код | Назначение (комментарий) |
|---|---|---|
| `I2C_NOSTRETCH_DISABLE` | 0 | Растягивание активно |
| `I2C_NOSTRETCH_ENABLE` | 1 | Растягивание выключено |

#### `HAL_I2C_SBCModeTypeDef` — режим аппаратного контроля байта ведомым

| Значение | Код | Назначение |
|---|---|---|
| `I2C_SBC_DISABLE` | 0 | Аппаратный контроль выключен |
| `I2C_SBC_ENABLE` | 1 | Аппаратный контроль включен |

#### `HAL_I2C_ReloadModeTypeDef` — режим перезаписи NBYTES

| Значение | Код | Назначение (комментарий) |
|---|---|---|
| `I2C_RELOAD_DISABLE` | 0 | Транзакция завершена после пересылки NBYTES байт данных (на шине ожидаются STOP или RESTART) |
| `I2C_RELOAD_ENABLE` | 1 | Транзакция не завершена после пересылки NBYTES байт данных (значение NBYTES будет перезаписано) |

*Примечание: в коде этот enum нигде явно не используется — бит RELOAD устанавливается напрямую.*

#### `HAL_I2C_AutoEndModeTypeDef` — режим автоматического окончания

| Значение | Код | Назначение |
|---|---|---|
| `I2C_AUTOEND_DISABLE` | 0 | Режим автоматического окончания отключен |
| `I2C_AUTOEND_ENABLE` | 1 | Режим автоматического окончания включен |

#### `HAL_I2C_TransferDirectionTypeDef` — направление передачи

| Значение | Код | Назначение |
|---|---|---|
| `I2C_TRANSFER_WRITE` | 0 | Ведущий запрашивает транзакцию записи |
| `I2C_TRANSFER_READ` | 1 | Ведущий запрашивает транзакцию чтения |

*Примечание: в коде направление задаётся напрямую битом `RD_WRN` CR2; этот enum в transmit/receive-функциях не используется.*

#### `HAL_I2C_OwnAddress2MaskTypeDef` — маска второго собственного адреса

| Значение | Код | Назначение (комментарий) |
|---|---|---|
| `I2C_OWNADDRESS2_MASK_DISABLE` | 0 | Нет маски |
| `I2C_OWNADDRESS2_MASK_111111x` | 1 | Сравниваются только OA2[7:2] |
| `I2C_OWNADDRESS2_MASK_11111xx` | 2 | Сравниваются только OA2[7:3] |
| `I2C_OWNADDRESS2_MASK_1111xxx` | 3 | Сравниваются только OA2[7:4] |
| `I2C_OWNADDRESS2_MASK_111xxxx` | 4 | Сравниваются только OA2[7:5] |
| `I2C_OWNADDRESS2_MASK_11xxxxx` | 5 | Сравниваются только OA2[7:6] |
| `I2C_OWNADDRESS2_MASK_1xxxxxx` | 6 | Сравниваются только OA2[7] |
| `I2C_OWNADDRESS2_MASK_1111111` | 7 | OA2[7:1] маскируются, подтверждаются (ACK) все 7-битные адреса (кроме зарезервированных) |

#### `HAL_I2C_DigitalFilterTypeDef` — цифровой фильтр

| Значение | Код |
|---|---|
| `I2C_DIGITALFILTER_OFF` | 0 |
| `I2C_DIGITALFILTER_1CLOCKCYCLES` | 1 |
| `I2C_DIGITALFILTER_2CLOCKCYCLES` | 2 |
| `I2C_DIGITALFILTER_15CLOCKCYCLES` | 15 |

*Значения записываются в поле DNF[3:0] регистра CR1.*

#### `HAL_I2C_AnalogFilterTypeDef`

| Значение | Код | Назначение (по используемому биту ANFOFF) |
|---|---|---|
| `I2C_ANALOGFILTER_ENABLE` | 0 | Аналоговый фильтр включён (ANFOFF = 0) |
| `I2C_ANALOGFILTER_DISABLE` | 1 | Аналоговый фильтр отключён (ANFOFF = 1) |

*Примечание: комментарий в заголовке называет этот enum «Цифровой фильтр» — судя по имени и использованию (бит ANFOFF), это аналоговый фильтр; несоответствие комментария присутствует в источнике.*

#### `HAL_I2C_ModeTypeDef`

| Значение | Код | Назначение |
|---|---|---|
| `HAL_I2C_MODE_MASTER` | 0 | Режим ведущего |
| `HAL_I2C_MODE_SLAVE` | 1 | Режим ведомого |

#### `HAL_I2C_StateTypeDef` — состояние модуля

| Значение | Назначение (комментарий) |
|---|---|
| `HAL_I2C_STATE_READY` | Готов к передаче |
| `HAL_I2C_STATE_BUSY` | Идет передача |
| `HAL_I2C_STATE_END` | Передача завершена |
| `HAL_I2C_STATE_ERROR` | Ошибка при передаче |

### 2.5. Структуры конфигурации

#### `I2C_InitTypeDef` — параметры инициализации

| Поле | Тип | Назначение / допустимые значения |
|---|---|---|
| `Mode` | `HAL_I2C_ModeTypeDef` | Режим: ведущий (`HAL_I2C_MODE_MASTER`) или ведомый (`HAL_I2C_MODE_SLAVE`) |
| `OwnAddress1` | `uint32_t` | Основной собственный адрес. «Когда включен дополнительный адрес, длинна основного адреса должна быть 7 бит. Этот параметр должен быть 7-битным или 10-битным числом» (≤ 0x7F — 7 бит, ≤ 0x3FF — 10 бит) |
| `DualAddressMode` | `HAL_I2C_DualAddressTypeDef` | Активация дополнительного 7-битного адреса; «Можно использовать, если длина основного адреса 7 бит»: `I2C_DUALADDRESS_DISABLE` / `I2C_DUALADDRESS_ENABLE` |
| `OwnAddress2` | `uint32_t` | Дополнительный 7-битный адрес (7 битное число); можно использовать, если длина основного адреса 7 бит |
| `GeneralCall` | `HAL_I2C_GeneralCallTypeDef` | Адрес общего вызова: `I2C_GENERALCALL_DISABLE` / `I2C_GENERALCALL_ENABLE` |
| `OwnAddress2Mask` | `HAL_I2C_OwnAddress2MaskTypeDef` | Маска сравнения дополнительного адреса (8 значений, см. таблицу enum) |
| `NoStretchMode` | `HAL_I2C_NoStretchModeTypeDef` | Растягивание тактового сигнала в режиме «ведомый». «Не совместим с режимом SBC. В режиме ведущий значение всегда `I2C_NOSTRETCH_DISABLE`» |
| `SBCMode` | `HAL_I2C_SBCModeTypeDef` | Режим аппаратного контроля передачи данных в режиме «ведомый». «Не совместим с режимом NOSTRETCH» |
| `AutoEnd` | `HAL_I2C_AutoEndModeTypeDef` | Управление режимом автоматического окончания в режиме «ведущий»: `I2C_AUTOEND_DISABLE` / `I2C_AUTOEND_ENABLE` |
| `DigitalFilter` | `HAL_I2C_DigitalFilterTypeDef` | Цифровой фильтр: OFF / 1 / 2 / 15 тактов |
| `AnalogFilter` | `HAL_I2C_AnalogFilterTypeDef` | Аналоговый фильтр: ENABLE / DISABLE |
| `frequency` | `uint32_t` | Частота SCL |
| `duty_factor` | `uint32_t` | Скважность SCL (используется в `HAL_I2C_calcFreqCoef` как делитель при расчёте SCLH/SCLL) |

#### `I2C_ClockTypeDef` — настройки временных ограничений (регистр TIMINGR)

| Поле | Тип | Назначение / диапазон (комментарии в коде) |
|---|---|---|
| `PRESC` | `uint32_t` | Предварительный делитель частоты I2CCLK; используется счетчиками предустановки, удержания, низкого и высокого уровней. 0…15 |
| `SCLDEL` | `uint32_t` | «Длительность предустановки данных. Задержка между изменением SDA и фронтом SCL». 0…15 |
| `SDADEL` | `uint32_t` | «Задержка между спадом SCL и изменением SDA в режиме ведущего и ведомого при NOSTRETCH = 0». 0…15 |
| `SCLH` | `uint32_t` | «Длительность удержания SCL в состоянии логической "1" в режиме "ведущий"». 0…255 |
| `SCLL` | `uint32_t` | «Длительность удержания SCL в состоянии логического "0" в режиме "ведущий"». 0…255 |

#### `I2C_HandleTypeDef` — дескриптор модуля

| Поле | Тип | Назначение |
|---|---|---|
| `Instance` | `I2C_TypeDef*` | Базовый адрес регистров I2C (`I2C_0` или `I2C_1`) |
| `Init` | `I2C_InitTypeDef` | Параметры инициализации |
| `Clock` | `I2C_ClockTypeDef` | Параметры частоты (заполняются `HAL_I2C_calcFreqCoef`) |
| `ErrorCode` | `HAL_I2C_ErrorTypeDef` | Код ошибки |
| `hdmatx` | `DMA_ChannelHandleTypeDef*` | Канал DMA для отправки данных |
| `hdmarx` | `DMA_ChannelHandleTypeDef*` | Канал DMA для приема данных |
| `State` | `volatile HAL_I2C_StateTypeDef` | Состояние (READY / BUSY / END / ERROR) |
| `pBuffPtr` | `uint8_t*` | Указатель на текущий байт буфера передачи (прерывания) |
| `TransferSize` | `uint32_t` | Полный размер передачи |
| `TransferCount` | `uint32_t` | Количество переданных/принятых байт |

### 2.6. Функции I2C

Все функции блокирующего обмена возвращают `HAL_StatusTypeDef`: `HAL_OK` (успех), `HAL_ERROR` (ошибка: NACK, BERR, ARLO, OVR, STOP, несовместимость режимов), `HAL_TIMEOUT` (истёк счётчик `Timeout`). Код ошибки дополнительно записывается в `hi2c->ErrorCode`. Параметр `Timeout` во всех «Wait»-функциях — это **количество итераций цикла ожидания** (счётчик уменьшается на каждой итерации), а не время в микросекундах; константа `I2C_TIMEOUT_DEFAULT` = 1000000 циклов.

#### Служебные функции включения/настройки

| Функция | Прототип | Назначение и особенности |
|---|---|---|
| `HAL_I2C_MspInit` | `__attribute__((weak)) void HAL_I2C_MspInit(I2C_HandleTypeDef* hi2c)` | Инициализация GPIO и тактов. `weak`. I2C_0: `__HAL_PCC_I2C_0_CLK_ENABLE`, пины 9 и 10 порта GPIO_0; I2C_1: `__HAL_PCC_I2C_1_CLK_ENABLE`, пины 12 и 13 порта GPIO_1. Режим `HAL_GPIO_MODE_SERIAL`, подтяжка `HAL_GPIO_PULL_UP`. Какая линия (SDA/SCL) какому пину соответствует, в коде не помечено |
| `HAL_I2C_Disable` | `void HAL_I2C_Disable(I2C_HandleTypeDef *hi2c)` | Сброс бита PE (выключение периферии) |
| `HAL_I2C_Enable` | `void HAL_I2C_Enable(I2C_HandleTypeDef *hi2c)` | Установка бита PE (включение) |
| `HAL_I2C_Reset` | `void HAL_I2C_Reset(I2C_HandleTypeDef *hi2c)` | Сброс `ErrorCode = I2C_ERROR_NONE` и перезапуск периферии (сброс/установка PE) |
| `HAL_I2C_AnalogFilterInit` | `void HAL_I2C_AnalogFilterInit(I2C_HandleTypeDef *hi2c, HAL_I2C_AnalogFilterTypeDef AnalogFilter)` | Установка аналогового фильтра (бит ANFOFF) |
| `HAL_I2C_DigitalFilterInit` | `void HAL_I2C_DigitalFilterInit(I2C_HandleTypeDef *hi2c, HAL_I2C_DigitalFilterTypeDef DigitalFilter)` | Установка цифрового фильтра (DNF). «DNF можно менять только при PE = 0» — функция сама сбрасывает PE перед записью |
| `HAL_I2C_SetClockSpeed` | `void HAL_I2C_SetClockSpeed(I2C_HandleTypeDef *hi2c)` | Запись TIMINGR из `hi2c->Clock` (PRESC, SDADEL, SCLDEL, SCLL, SCLH). «TIMING можно менять только при PE = 0» — PE сбрасывается внутри |
| `HAL_I2C_NoStretchMode` | `void HAL_I2C_NoStretchMode(I2C_HandleTypeDef *hi2c, HAL_I2C_NoStretchModeTypeDef NoStretchMode)` | Установка бита NOSTRETCH; «NOSTRETCH можно менять только при PE = 0» |
| `HAL_I2C_OwnAddress1` | `void HAL_I2C_OwnAddress1(I2C_HandleTypeDef *hi2c)` | Запись основного собственного адреса. «OA1, OA1MODE можно менять при OA1EN = 0». Если `OwnAddress1 <= 0x7F` — 7-битный режим (адрес записывается со сдвигом на 1 бит); иначе — 10-битный режим (OA1MODE = 1, адрес без сдвига). В конце устанавливается OA1EN. *Особенность кода: адрес записывается в OAR1 дважды (похоже на избыточность)* |
| `HAL_I2C_OwnAddress2` | `void HAL_I2C_OwnAddress2(I2C_HandleTypeDef *hi2c)` | Запись дополнительного адреса OA2 (7 бит) и маски OA2MSK; если `DualAddressMode == I2C_DUALADDRESS_ENABLE` — включение OA2EN |
| `HAL_I2C_GeneralCall` | `void HAL_I2C_GeneralCall(I2C_HandleTypeDef *hi2c, HAL_I2C_GeneralCallTypeDef GeneralCall)` | Включение/выключение адреса общего вызова (бит GCEN) |
| `HAL_I2C_SBCMode` | `void HAL_I2C_SBCMode(I2C_HandleTypeDef *hi2c, HAL_I2C_SBCModeTypeDef SBCMode)` | Включение/выключение режима SBC (бит SBC) |
| `HAL_I2C_AutoEnd` | `void HAL_I2C_AutoEnd(I2C_HandleTypeDef *hi2c, HAL_I2C_AutoEndModeTypeDef AutoEnd)` | Установка/сброс бита AUTOEND в CR2 |
| `HAL_I2C_SlaveInit` | `void HAL_I2C_SlaveInit(I2C_HandleTypeDef *hi2c)` | Инициализация ведомого: вызывает `HAL_I2C_OwnAddress1`, `HAL_I2C_OwnAddress2`, `HAL_I2C_GeneralCall`, `HAL_I2C_SBCMode`. Разрешения прерываний/DMA не настраивает (комментарий «Enable interrupts and/or DMA in I2C_CR1» остаётся незаполненным) |
| `HAL_I2C_MasterInit` | `void HAL_I2C_MasterInit(I2C_HandleTypeDef *hi2c)` | Инициализация ведущего — в текущем коде пустая (только комментарий «Enable interrupts and/or DMA in I2C_CR1») |
| `HAL_I2C_calcFreqCoef` | `void HAL_I2C_calcFreqCoef(I2C_HandleTypeDef *hi2c)` | Расчёт таймингов из `Init.frequency` и `Init.duty_factor`. Частота I2CCLK = системная частота / (DIV_APB_P+1); число тактов = F/i2cclk − TSYNC_SIGMA_FACTOR; PRESC = такты/256 (комментарий: «so SCLL & SCLH are 7-bit, their summ is 8-bit, d256 max»); SCLDEL = SDADEL = 0; SCLH = такты/duty_factor, SCLL = остальное; затем из обоих вычитается 1. **Функция не вызывается автоматически из `HAL_I2C_Init`** — её нужно вызывать до инициализации |
| `HAL_I2C_Init` | `HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *hi2c)` | Общая инициализация. Порядок: `HAL_I2C_MspInit` → выключение (PE=0) → аналоговый и цифровой фильтры → TIMINGR из `hi2c->Clock` → NOSTRETCH (для ведущего принудительно `I2C_NOSTRETCH_DISABLE`, для ведомого — из `Init`) → включение (PE=1) → `HAL_I2C_SlaveInit` или `HAL_I2C_MasterInit` по `Init.Mode` → `State = HAL_I2C_STATE_READY`. Возвращает `HAL_ERROR` при неизвестном режиме, иначе `HAL_OK` |

#### Ожидания (polling-хелперы)

Все возвращают `HAL_OK` / `HAL_TIMEOUT` / `HAL_ERROR` (при обнаружении ошибки в цикле ожидания). `Timeout` — количество итераций.

| Функция | Прототип | Назначение |
|---|---|---|
| `HAL_I2C_Master_WaitTC` | `HAL_StatusTypeDef HAL_I2C_Master_WaitTC(I2C_HandleTypeDef *hi2c, uint32_t Timeout)` | Ожидание флага TC (передача байт завершена). *В заголовочном файле не объявлена — используется только внутри `mik32_hal_i2c.c`* |
| `HAL_I2C_Master_WaitTCR` | `HAL_StatusTypeDef HAL_I2C_Master_WaitTCR(I2C_HandleTypeDef *hi2c, uint32_t Timeout)` | Ожидание флага TCR (все NBYTES байт переданы, ожидается перезагрузка). *В заголовке не объявлена* |
| `HAL_I2C_Master_WaitTXIS` | `HAL_StatusTypeDef ...(hi2c, uint32_t Timeout)` | Ожидание флага TXIS («регистр передачи готов к записи»). В цикле проверяются NACKF (→ `I2C_ERROR_NACK`, `HAL_ERROR`), BERR (→ `I2C_ERROR_BERR`), ARLO (→ `I2C_ERROR_ARLO`) |
| `HAL_I2C_Master_WaitRXNE` | `HAL_StatusTypeDef ...(hi2c, uint32_t Timeout)` | Ожидание флага RXNE. Проверяются BERR и ARLO |
| `HAL_I2C_WaitBusy` | `HAL_StatusTypeDef HAL_I2C_WaitBusy(I2C_HandleTypeDef *hi2c, uint32_t Timeout)` | Ожидание сброса флага BUSY (шина свободна / STOP отправлен) |
| `HAL_I2C_Slave_WaitADDR` | `HAL_StatusTypeDef ...(hi2c, uint32_t Timeout)` | Ожидание совпадения адреса (флаг ADDR) |
| `HAL_I2C_Slave_WaitTXIS` | `HAL_StatusTypeDef ...(hi2c, uint32_t Timeout)` | Ожидание TXIS ведомым. Если включён NOSTRETCH — дополнительно контролируются BERR, ARLO, OVR и STOPF (→ `I2C_ERROR_STOP`); без NOSTRETCH — только BERR/ARLO |
| `HAL_I2C_Slave_WaitRXNE` | `HAL_StatusTypeDef ...(hi2c, uint32_t Timeout)` | Ожидание RXNE ведомым; логика та же, что у `Slave_WaitTXIS` |
| `HAL_I2C_Slave_WaitTCR` | `HAL_StatusTypeDef ...(hi2c, uint32_t Timeout)` | Ожидание флага TCR (используется в режиме SBC). При таймауте возвращает `HAL_TIMEOUT`, но `ErrorCode` не устанавливается |

#### Подготовка ведущего

| Функция | Прототип | Назначение |
|---|---|---|
| `HAL_I2C_Master_SlaveAddress` | `void HAL_I2C_Master_SlaveAddress(I2C_HandleTypeDef *hi2h, uint16_t SlaveAddress)` | Установка адреса ведомого в CR2.SADD. Адрес ≤ 0x7F — 7-битный режим (ADD10=0, адрес со сдвигом на 1); > 0x7F — 10-битный (ADD10=1, HEAD10R=0 — «ведущий отправляет полную последовательность для чтения для 10 битного адреса») |
| `HAL_I2C_Master_NBYTES` | `void HAL_I2C_Master_NBYTES(I2C_HandleTypeDef *hi2c)` | Установка NBYTES по `TransferSize − TransferCount`: если остаток ≤ 255 — пишется остаток, RELOAD=0, AUTOEND из `Init.AutoEnd`; иначе NBYTES=255 и RELOAD=1 («При RELOAD = 1 AUTOEND игнорируется»). Используется IT-функциями |

#### Блокирующий обмен ведущего

**`HAL_I2C_Master_Transmit`**

```c
HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *hi2c, uint16_t SlaveAddress,
                                          uint8_t *pData, uint16_t DataSize, uint32_t Timeout);
```

Передача данных ведущим (блокирующая). Логика:

1. Если `DataSize ≤ 255`: NBYTES = DataSize, RELOAD = 0, AUTOEND из конфигурации. Иначе: NBYTES = 255, RELOAD = 1 (AUTOEND игнорируется).
2. Установка адреса ведомого (`HAL_I2C_Master_SlaveAddress`), направление — запись (RD_WRN = 0).
3. Установка бита START.
4. Цикл: для каждого из NBYTES байт — ожидание TXIS (с контролем NACK/BERR/ARLO) и запись в TXDR.
5. Когда все байты отправлены: если AUTOEND — ожидание сброса BUSY (STOP формируется аппаратно); иначе ожидание флага TC («Ожидание сигнала конца передачи. STOP не отправляется» — по комментарии; бит STOP в коде явно не выставляется).
6. Если остались байты (> 255): ожидание TCR, перезапись NBYTES/RELOAD, продолжение цикла.

Возвращает `HAL_OK` либо код ошибки из wait-функций.

**`HAL_I2C_Master_Receive`**

```c
HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *hi2c, uint16_t SlaveAddress,
                                         uint8_t *pData, uint16_t DataSize, uint32_t Timeout);
```

Приём данных ведущим (блокирующая). Аналогичен `Master_Transmit`, но направление — чтение (RD_WRN = 1), вместо TXIS ожидается RXNE, байты читаются из RXDR. Логика NBYTES/RELOAD/AUTOEND/TCR — та же.

#### Блокирующий обмен ведомого

**`HAL_I2C_Slave_Transmit`**

```c
HAL_StatusTypeDef HAL_I2C_Slave_Transmit(I2C_HandleTypeDef *hi2c, uint8_t *pData,
                                         uint16_t DataSize, uint32_t Timeout);
```

Передача данных ведомым (блокирующая). Сбрасывается RELOAD. Если NOSTRETCH = 0 (с растягиванием): ожидание вызова по адресу (ADDR) с его сбросом; если включён 10-битный режим (OA1MODE) — ожидается второе совпадение адреса. Первый байт записывается в TXDR заранее; остальные — в цикле с ожиданием TXIS (с контролем BERR/ARLO, а при NOSTRETCH также OVR и STOPF). При ошибке выполняются сбросы TXDR и флага STOP. В конце — ожидание сброса BUSY и сброс флага STOPF.

**`HAL_I2C_Slave_Receive`**

```c
HAL_StatusTypeDef HAL_I2C_Slave_Receive(I2C_HandleTypeDef *hi2c, uint8_t *pData,
                                        uint16_t DataSize, uint32_t Timeout);
```

Приём данных ведомым (блокирующая). Если NOSTRETCH = 0 — ожидание вызова по адресу (ADDR) и его сброс; иначе если включён SBC — возвращается `HAL_ERROR` (комментарий: «Режим SBC несовместим с режимом NOSTRETCH»). Далее в цикле — ожидание RXNE и чтение байтов из RXDR; в конце ожидание сброса BUSY и сброс STOPF.

*Особенность кода: проверка несовместимости SBC+NOSTRETCH находится в ветке `else if`, то есть выполняется только при включённом NOSTRETCH.*

**`HAL_I2C_Slave_ACK` / `HAL_I2C_Slave_NACK`**

```c
void HAL_I2C_Slave_ACK(I2C_HandleTypeDef *hi2c);   // Сброс бита NACK в CR2 — формирование ACK
void HAL_I2C_Slave_NACK(I2C_HandleTypeDef *hi2c);  // Установка бита NACK в CR2 — формирование NACK
```

Управление подтверждением приёма ведомым (используются в сценариях растягивания/управления ACK).

**`HAL_I2C_Slave_SBC`** (callback)

```c
__attribute__((weak)) HAL_StatusTypeDef HAL_I2C_Slave_SBC(I2C_HandleTypeDef *hi2c,
        uint8_t *pData, uint16_t DataSize, uint32_t ByteCount);
```

Пользовательский callback режима SBC (аппаратный контроль байта ведомым), объявлен `weak`. Реализация по умолчанию формирует ACK (сбрасывает бит NACK) и возвращает `HAL_OK`. Возврат `!= HAL_OK` прерывает SBC-обмен с переводом в состояние END.

**`HAL_I2C_Slave_ReceiveSBC`**

```c
HAL_StatusTypeDef HAL_I2C_Slave_ReceiveSBC(I2C_HandleTypeDef *hi2c, uint8_t *pData,
                                           uint16_t DataSize, uint32_t Timeout);
```

Приём ведомым в режиме SBC (блокирующий). Проверяет, что SBC включён и NOSTRETCH выключен (иначе `HAL_ERROR`). Ожидает вызов по адресу, устанавливает RELOAD и NBYTES = 1, сбрасывает ADDR. Далее по каждому байту: ожидание TCR, чтение RXDR, вызов `HAL_I2C_Slave_SBC` (при ошибке — выход), перезапись NBYTES = 1. В конце — ожидание сброса BUSY и сброс STOPF.

#### DMA-режим

| Функция | Прототип | Назначение и особенности |
|---|---|---|
| `HAL_I2C_Master_Transmit_DMA` | `HAL_StatusTypeDef ...(hi2c, uint16_t SlaveAddress, uint8_t *pData, uint16_t DataSize)` | Передача ведущим через DMA. **Если `DataSize > 255` — `HAL_ERROR`.** Устанавливает NBYTES, AUTOEND, адрес, направление «запись», включает TXDMAEN, запускает канал `hi2c->hdmatx` через `HAL_DMA_Start(hdmatx, pData, &TXDR, DataSize - 1)`, выставляет START. Возвращает всегда `HAL_OK` (кроме случая > 255) |
| `HAL_I2C_Master_Receive_DMA` | `HAL_StatusTypeDef ...(hi2c, uint16_t SlaveAddress, uint8_t *pData, uint16_t DataSize)` | Приём ведущим через DMA. Аналогично: > 255 → `HAL_ERROR`; RXDMAEN, `HAL_DMA_Start(hdmarx, &RXDR, pData, DataSize - 1)`, START |
| `HAL_I2C_Slave_Transmit_DMA` | `HAL_StatusTypeDef ...(hi2c, uint8_t *pData, uint16_t DataSize, uint32_t Timeout)` | Передача ведомым через DMA: включает TXDMAEN, запускает `hdmatx` (счётчик `DataSize - 1`), сбрасывает RELOAD; при NOSTRETCH = 0 ждёт вызова по адресу (для 10-битного адреса — дважды), сбрасывает TXDR и ADDR. Возвращает код ожидания адреса |
| `HAL_I2C_Slave_Receive_DMA` | `HAL_StatusTypeDef ...(hi2c, uint8_t *pData, uint16_t DataSize, uint32_t Timeout)` | Приём ведомым через DMA: RXDMAEN, запуск `hdmarx`, сброс RELOAD; при NOSTRETCH = 0 — ожидание ADDR; если NOSTRETCH и SBC одновременно — `HAL_ERROR` |

Каналы DMA (`hdmatx`, `hdmarx`) должны быть настроены и привязаны к дескриптору заранее (в этих файлах настройка канала выполняется только вызовом `HAL_DMA_Start`).

#### Режим прерываний (IT)

| Функция | Прототип | Назначение и активируемые прерывания |
|---|---|---|
| `HAL_I2C_InterruptEnable` | `void ...(hi2c, uint32_t IntEnMask)` | Включение прерываний по маске (маска ограничивается `I2C_INTMASK`) |
| `HAL_I2C_InterruptDisable` | `void ...(hi2c, uint32_t IntDisMask)` | Выключение прерываний по маске |
| `HAL_I2C_Master_Transmit_IT` | `HAL_StatusTypeDef ...(hi2c, uint16_t SlaveAddress, uint8_t *pData, uint16_t DataSize)` | Неблокирующая передача ведущим. Устанавливает `State = BUSY`, `pBuffPtr = pData`, `TransferSize = DataSize`, `TransferCount = 0`; `HAL_I2C_Master_NBYTES`; адрес; направление «запись»; отключает все прерывания и включает: **ERRIE, TCIE, NACKIE, TXIE**; выставляет START. Возвращает `HAL_OK` |
| `HAL_I2C_Master_Receive_IT` | `HAL_StatusTypeDef ...(hi2c, uint16_t SlaveAddress, uint8_t *pData, uint16_t DataSize)` | Неблокирующий приём ведущим. То же, направление «чтение»; включает: **ERRIE, TCIE, ADDRIE, RXIE**; START |
| `HAL_I2C_Slave_Transmit_IT` | `HAL_StatusTypeDef ...(hi2c, uint8_t *pData, uint16_t DataSize)` | Неблокирующая передача ведомым (с растягиванием). `State = BUSY`; если SBC и NOSTRETCH вместе — `HAL_ERROR`; первый байт записывается в TXDR заранее; включает: **ERRIE, STOPIE, ADDRIE, TXIE** |
| `HAL_I2C_Slave_Transmit_NOSTRETCH_IT` | `HAL_StatusTypeDef ...(hi2c, uint8_t *pData, uint16_t DataSize)` | То же без ADDRIE: включает **ERRIE, STOPIE, TXIE** (для режима NOSTRETCH) |
| `HAL_I2C_Slave_Receive_IT` | `HAL_StatusTypeDef ...(hi2c, uint8_t *pData, uint16_t DataSize)` | Неблокирующий приём ведомым. Включает: **ERRIE, STOPIE, ADDRIE, RXIE** |
| `HAL_I2C_Slave_Receive_NOSTRETCH_IT` | `HAL_StatusTypeDef ...(hi2c, uint8_t *pData, uint16_t DataSize)` | Приём ведомым без растягивания: включает **ERRIE, STOPIE, RXIE** |
| `HAL_I2C_Slave_ReceiveSBC_IT` | `HAL_StatusTypeDef ...(hi2c, uint8_t *pData, uint16_t DataSize)` | Приём ведомым в режиме SBC. Требует включённого SBC и выключенного NOSTRETCH (иначе `HAL_ERROR`); RELOAD = 1; включает: **ERRIE, STOPIE, ADDRIE, TCIE** |

Во всех IT-функциях обмен завершается по достижении `TransferCount == TransferSize` (переход `State` в `HAL_I2C_STATE_END`) либо по ошибке (`HAL_I2C_STATE_ERROR`).

### 2.7. Прерывания I2C (обработчик)

Обработчик прерываний — inline-функция `HAL_I2C_IRQHandler(I2C_HandleTypeDef *hi2c)` (заголовок). Её нужно вызывать из обработчика соответствующего вектора NVIC; **настройка самого NVIC в этих файлах не выполняется**. Обработчик читает маску разрешённых прерываний (CR1 & I2C_INTMASK) и флаги ISR, далее диспетчеризирует по подфункциям:

| Флаг ISR | Прерывание CR1 | Подфункция (inline) | Поведение |
|---|---|---|---|
| ADDR | ADDRIE | `HAL_I2C_ADDR_IRQ` | Если включён SBC — установка NBYTES = 1; сброс флага ADDR |
| BERR / ARLO / OVR | ERRIE | `HAL_I2C_ERR_IRQ` | `State = ERROR`; выключение всех прерываний; «Сброс I2C» (перезапуск PE); `ErrorCode = I2C_ERROR_NONE` |
| NACKF | NACKIE | `HAL_I2C_NACK_IRQ` | То же, что ERR_IRQ (`State = ERROR`, выключение прерываний, перезапуск PE) |
| STOPF | STOPIE | `HAL_I2C_STOP_IRQ` | `State = END`; сброс содержимого TXDR (установка TXE); сброс флага STOPF |
| TXIS | TXIE | `HAL_I2C_TXIS_IRQ` | Увеличение `TransferCount`; для ведомого при превышении `TransferSize` — перезапуск PE и `State = END`; иначе запись `*pBuffPtr` в TXDR, инкремент указателя; при `TransferCount == TransferSize` — `State = END` |
| RXNE | RXIE | `HAL_I2C_RXNE_IRQ` | Чтение RXDR в `*pBuffPtr`; в режиме SBC — вызов `HAL_I2C_Slave_SBC`, при ошибке — `State = END`, выключение прерываний, перезапуск PE; инкремент указателя и счётчика; при завершении — `State = END` |
| TCR | TCIE | `HAL_I2C_TCR_IRQ` | В режиме SBC: чтение байта, вызов SBC-callback, перезапись NBYTES = 1 или завершение (`State = END`, выключение TXIE). Без SBC: перезапись NBYTES по остатку (≤ 255 — с AUTOEND из конфигурации; > 255 — NBYTES = 255, RELOAD = 1) |
| TC | TCIE | `HAL_I2C_TC_IRQ` | `State = END` |

В исходнике `.c` в конце файла есть закомментированный вариант `HAL_I2C_IRQHandler` с вызовами пользовательских callback'ов (`HAL_I2C_ADDR_Callback` и т.д.) — в текущей реализации эти callback'и не используются.

### 2.8. Жизненный цикл типичной передачи (по логике кода)

**Ведущий, блокирующий (init → start → write/read → stop):**

1. Заполнить `I2C_HandleTypeDef`: `Instance` (I2C_0/I2C_1), `Init.Mode = HAL_I2C_MODE_MASTER`, `Init.frequency`, `Init.duty_factor`, `Init.AutoEnd` и т.д.
2. Вызвать `HAL_I2C_calcFreqCoef(&hi2c)` — расчёт `Clock` (PRESC/SCLH/SCLL) из частоты и скважности (автоматически не вызывается).
3. Вызвать `HAL_I2C_Init(&hi2c)`: MspInit (GPIO + такты) → фильтры → TIMINGR → NOSTRETCH=0 → PE=1 → `MasterInit` → `State = READY`.
4. `HAL_I2C_Master_Transmit(&hi2c, SlaveAddress, pData, DataSize, Timeout)`:
   - запись NBYTES (≤ 255 + AUTOEND, либо 255 + RELOAD);
   - `HAL_I2C_Master_SlaveAddress` — START-условие формируется установкой бита START в CR2 («start»);
   - RD_WRN = 0 (запись) / 1 (чтение в `Master_Receive`);
   - побайтовое ожидание TXIS/RXNE и запись/чтение TXDR/RXDR;
   - для объёма > 255 байт — по флагу TCR перезапись NBYTES («перезапуск» передачи следующих 255 байт без STOP);
   - завершение («stop»): при `AUTOEND = Enable` STOP формируется аппаратно, функция ждёт сброса BUSY; при `AUTOEND = Disable` функция ждёт только TC — **STOP на шине не отправляется автоматически** (нужно завершить транзакцию другим способом, например следующей транзакцией; отдельной публичной функции «отправить STOP» в модуле нет — бит STOP CR2 в коде не выставляется).
5. Результат: `HAL_OK` либо `HAL_ERROR`/`HAL_TIMEOUT` с кодом в `ErrorCode`.

**Ведущий, прерывания:** `HAL_I2C_Init` → `HAL_I2C_Master_Transmit_IT`/`Receive_IT` (State = BUSY, запуск START) → в обработчике `HAL_I2C_IRQHandler` побайтоно обслуживаются TXIS/RXNE → при завершении State = END, при ошибке — ERROR с перезапуском периферии.

**Ведущий, DMA:** `HAL_I2C_Init` → `HAL_I2C_Master_Transmit_DMA`/`Receive_DMA` (DataSize ≤ 255; включение TXDMAEN/RXDMAEN, запуск канала, START) → завершение по AUTOEND; контроль завершения — по BUSY/State вне этих функций.

**Ведомый, блокирующий:** `HAL_I2C_Init` (Mode = SLAVE; настраиваются адреса OA1/OA2, general call, SBC) → вызов `HAL_I2C_Slave_Transmit`/`Receive` (внутри — ожидание ADDR от ведущего, затем побайтовый обмен) → завершение по сбросу BUSY.

**Ведомый, прерывания:** `HAL_I2C_Init` → `HAL_I2C_Slave_Transmit_IT` (первый байт записывается заранее, включаются ERRIE/STOPIE/ADDRIE/TXIE) или `Slave_Receive_IT` (ERRIE/STOPIE/ADDRIE/RXIE) → `HAL_I2C_IRQHandler` → State = END по завершению/STOP.

**Ведомый, SBC:** `Init.SBCMode = I2C_SBC_ENABLE`, NOSTRETCH выключен → `HAL_I2C_Slave_ReceiveSBC_IT` (блокирующий вариант — `HAL_I2C_Slave_ReceiveSBC`) → пользовательский `HAL_I2C_Slave_SBC` вызывается на каждый байт и решает, продолжать ли приём (ACK) или завершить (вернуть не-HAL_OK).

---

## 3. Особенности и ограничения

Только то, что следует из кода и комментариев в нём.

### USART

1. **Ограничение скорости**: `HAL_USART_Init` возвращает `HAL_ERROR`, если рассчитанный DIVIDER < 16. Комментарий к полю `baudrate`: «максимальное значение - частота APB_P / 16».
2. **`HAL_USART_Init` блокируется до готовности модуля** (ожидание TEACK/REACK) — без таймаута.
3. **`HAL_USART_Transmit` ждёт полного завершения кадра (флаг TC)**, а не просто освобождения TXDATA; таймаут считается в микросекундах по `HAL_Micros()`.
4. **`HAL_USART_Write`/`HAL_USART_Read`/`HAL_USART_Print` не прерываются при ошибке** — используют `n_error &=`, поэтому оставшиеся байты передаются/принимаются даже после таймаута, а возвращается общий результат `false`.
5. **Таймаут по умолчанию для приёма**: комментарий к `HAL_USART_Receive` — «Не рекомендуется использование значения USART_TIMEOUT_DEFAULT, так как оно ненамного превышает длину одной транзакции по времени».
6. **`xputc` жёстко привязан к `UART_0`** и использует в качестве таймаута `USART_TIMEOUT_DEFAULT` (0): цикл ожидания TC прерывается, как только прошло более 0 микросекунд (поэтому фактически почти не ждёт). Функция `weak` — используется в `xprintf`.
7. **Нет обработчика прерываний USART в этих файлах**: настраиваются только биты разрешения в CONTROL1/2/3 модуля; NVIC и текст обработчика — вне рассматриваемого кода. Очистка флагов ошибок должна выполняться пользовательским кодом через `HAL_USART_*_ClearFlag`.
8. **`HAL_USART_ClearFlags`** записывает 0xFFFFFFFF в FLAGS — «очистка всех флагов модуля USART, кроме модемных» (комментарий).
9. **Несогласованность комментария `HAL_USART_CTS_ReadLevel`**: комментарий утверждает, что функция возвращает true при активной линии (лог. 0), но по коду возвращается true при единичном бите CTS.
10. **Закомментированные функции** `HAL_USART_Printf`, `HAL_USART_PrintBefore`, `HAL_USART_Print_c`, `HAL_USART_Print_s` в заголовке — не реализованы.
11. **DMA**: поддерживаются только аппаратные запросы DMAT/DMAR; сама логика DMA-канала в этих файлах отсутствует.
12. Пины XCK для UART_0/UART_1 в `HAL_USART_MspInit` указаны с комментариями «XCK», но размещены в группах modem-пинов (GPIO_1 пин 5 для UART_0, GPIO_2 пин 6 для UART_1); при включении `Modem.ddis` на UART_0 используется пин 6 того же порта — явного разграничения в коде нет (возможная опечатка в источнике, но это не подтверждено комментариями).

### I2C

1. **Ограничение DMA-передачи: `DataSize > 255` → `HAL_ERROR`** (`HAL_I2C_Master_Transmit_DMA`, `HAL_I2C_Master_Receive_DMA`); в блокирующем режиме поддерживается разбивка на блоки по 255 байт через RELOAD (`I2C_NBYTE_MAX` = 255 — «Максимальное количество байт в посылке»).
2. **`Timeout` — счётчик итераций цикла, а не время** (комментарий к `I2C_TIMEOUT_DEFAULT`: «Количество циклов ожидания установки флага TXIS или RXNE»; значение по умолчанию 1000000).
3. **STOP не отправляется явно**: в блокирующей передаче ведущего при `AUTOEND = Disable` функция только ждёт TC («STOP не отправляется» — комментарий); публичной функции установки бита STOP CR2 в модуле нет.
4. **«При RELOAD = 1 AUTOEND игнорируется»** — комментарий в коде (передача > 255 байт с перезагрузкой NBYTES).
5. **`HAL_I2C_Master_WaitTC` и `HAL_I2C_Master_WaitTCR` не объявлены в заголовочном файле** — используются только внутри `mik32_hal_i2c.c`.
6. **`HAL_I2C_MasterInit` пуста** (только комментарий), а разрешения прерываний/DMA в `HAL_I2C_SlaveInit`/`MasterInit` не настраиваются — они включаются отдельными IT-функциями или вручную через `HAL_I2C_InterruptEnable`.
7. **`HAL_I2C_calcFreqCoef` не вызывается автоматически из `HAL_I2C_Init`** — без предварительного вызова регистр TIMINGR заполняется нулями из `hi2c->Clock` (если пользователь не заполнил `Clock` вручную).
8. **Комментарий к расчёту таймингов**: «so SCLL & SCLH are 7-bit, their summ is 8-bit, d256 max» — при этом поля SCLH/SCLL в `i2c.h` имеют маску 8 бит (0xFF), а в описании структуры `I2C_ClockTypeDef` диапазон указан 0…255; расчёт в `calcFreqCoef` ориентируется на 256.
9. **SBC несовместим с NOSTRETCH** (комментарии): `HAL_I2C_Slave_Receive`, DMA-приём и IT-функции возвращают `HAL_ERROR` при комбинации SBC+NOSTRETCH. В `HAL_I2C_Slave_Receive` проверка находится в ветке `else if` и срабатывает только при включённом NOSTRETCH.
10. **Адрес записывается в OAR1 дважды** в `HAL_I2C_OwnAddress1` (похоже на избыточный дублирующий код); закомментирован старый вариант с `switch (hi2c->Init.AddressingMode)` — поля `AddressingMode` в текущей структуре нет, режим 7/10 бит выбирается по значению адреса (≤ 0x7F / > 0x7F).
11. **Обработчики ошибок в прерываниях перезапускают периферию**: `HAL_I2C_ERR_IRQ` и `HAL_I2C_NACK_IRQ` выключают все прерывания (CR1 &= ~I2C_INTMASK), переводят `State` в `HAL_I2C_STATE_ERROR` и делают сброс PE (в коде также устанавливается `ErrorCode = I2C_ERROR_NONE` — комментарий «Сброс I2C»); конкретный код ошибки при этом не сохраняется.
12. **`HAL_I2C_Slave_WaitTCR` при таймауте не устанавливает `ErrorCode`** (в отличие от других wait-функций).
13. **Комментарий к `HAL_I2C_AnalogFilterTypeDef` гласит «Цифровой фильтр»** — по имени и использованию (бит ANFOFF) это аналоговый фильтр; в источнике присутствует несоответствие комментария.
14. **Каналы DMA** (`hdmatx`, `hdmarx`) должны быть инициализированы пользователем и привязаны к дескриптору; в модуле выполняется только `HAL_DMA_Start` с счётчиком `DataSize - 1`.
15. **Ведомый, 10-битный адрес**: `HAL_I2C_Slave_Transmit` (и DMA-вариант) при включённом OA1MODE ожидает **два** совпадения адреса (последовательность 10-битного адреса) — по коду.
16. **Закомментированный `HAL_I2C_IRQHandler`** с user-callback'ами (`HAL_I2C_ADDR_Callback` и др.) в конце `.c` — не активен; в действующей версии обработчик работает с полем `pBuffPtr`/`TransferCount` дескриптора напрямую.
17. В `HAL_I2C_OwnAddress2` mask и адрес записываются в OAR2 только при предварительно обнулённом регистре; включение OA2EN — лишь при `I2C_DUALADDRESS_ENABLE`.

### Общее

- Оба модуля используют `weak`-функции `*_MspInit`, которые пользователь может переопределить для нестандартной разводки выводов.
- Ни один из модулей не настраивает NVIC — это должен делать пользовательский код вне HAL-модулей (в рассматриваемых файлах конфигурация NVIC отсутствует).
