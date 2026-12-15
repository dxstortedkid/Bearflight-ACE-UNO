# АЦП, ЦАП, датчик температуры, WDT, PCC

Раздел описывает HAL-модули микроконтроллера MIK32V2 (К1948ВК018, АО «Микрон») фреймворка **framework-mik32v2-sdk v0.3.0** для PlatformIO:

| Модуль | Заголовочный файл | Файл реализации | Регистровый заголовок |
|---|---|---|---|
| АЦП | `hal/peripherals/Include/mik32_hal_adc.h` | `hal/peripherals/Source/mik32_hal_adc.c` | `shared/periphery/analog_reg.h` |
| ЦАП | `hal/peripherals/Include/mik32_hal_dac.h` | `hal/peripherals/Source/mik32_hal_dac.c` | `shared/periphery/analog_reg.h` |
| Датчик температуры | `hal/peripherals/Include/mik32_hal_tsens.h` | `hal/peripherals/Source/mik32_hal_tsens.c` | `shared/periphery/analog_reg.h` |
| Сторожевой таймер | `hal/peripherals/Include/mik32_hal_wdt.h` | `hal/peripherals/Source/mik32_hal_wdt.c` | `shared/periphery/wdt.h`, `shared/periphery/wdt_bus.h` |
| Подстройка частоты (PCC) | `hal/peripherals/Include/mik32_hal_pcc.h` | `hal/peripherals/Source/mik32_hal_pcc.c` | `wakeup.h`, `power_manager.h` |
| Базовые функции HAL | `hal/peripherals/Include/mik32_hal.h` | `hal/peripherals/Source/mik32_hal.c` | — |

Все функции, возвращающие статус, используют тип `HAL_StatusTypeDef` (`mik32_hal_def.h`):

| Значение | Код |
|---|---|
| `HAL_OK` | `0x00U` |
| `HAL_ERROR` | `0x01U` |
| `HAL_BUSY` | `0x02U` |
| `HAL_TIMEOUT` | `0x03U` |

---

## 1. АЦП (mik32_hal_adc)

### 1.1. Назначение

Модуль управляет аналого-цифровым преобразователем микроконтроллера MIK32V2:

- **8 каналов АЦП** (`ADC_CHANNEL0..7`); вывод активного канала автоматически переводится в аналоговый режим в `HAL_ADC_MspInit`;
- **результат преобразования** читается из регистра `ADC_VALUE`. По маске `ADC_VALUE_M = (0xFFF << 0)` (`shared/periphery/analog_reg.h`) результат занимает 12 бит; функция `HAL_ADC_GetValue` возвращает значение типа `uint16_t`;
- **источник опорного напряжения (ИОН)**: встроенный 1,2 В (`ADC_EXTREF_OFF`) или внешний (`ADC_EXTREF_ON`); внешний ИОН может поступать с настраиваемого (калибруемого) блока ИОН (`ADC_EXTCLB_CLBREF`) либо с внешнего вывода (`ADC_EXTCLB_ADCREF`);
- **калибруемый ИОН (CLB)**: управление битами `REF_CLB_EN` (включение), `REF_CLB_VCOEF` (4-битный коэффициент напряжения), `REF_CLB_ICOEF` (4-битный коэффициент тока) в регистре `REFV_CONFIG`;
- **время выборки (SAH_TIME)**: поле 6 бит в регистре `ADC_CONFIG`; есть функции установки, чтения и расчёта времени выборки по частоте АЦП;
- режимы работы: **однократное** (`ADC_SINGLE = 1`) и **непрерывное** (`ADC_CONTINUOUS`) преобразование; готовность данных определяется по флагу `ADC_VALID` («Признак наличия актуальных данных»);
- в HAL-модуле АЦП **нет функций управления прерываниями** — ожидание результата реализовано опросом флага `ADC_VALID` (см. п. 1.6).

### 1.2. Константы (полный список)

#### Каналы АЦП (`mik32_hal_adc.h`)

| Имя | Значение | Вывод |
|---|---|---|
| `ADC_CHANNEL0` | 0 | Канал АЦП0 — PORT_1_5 |
| `ADC_CHANNEL1` | 1 | Канал АЦП1 — PORT_1_7 |
| `ADC_CHANNEL2` | 2 | Канал АЦП2 — PORT_0_2 |
| `ADC_CHANNEL3` | 3 | Канал АЦП3 — PORT_0_4 |
| `ADC_CHANNEL4` | 4 | Канал АЦП4 — PORT_0_7 |
| `ADC_CHANNEL5` | 5 | Канал АЦП5 — PORT_0_9 |
| `ADC_CHANNEL6` | 6 | Канал АЦП6 — PORT_0_11 |
| `ADC_CHANNEL7` | 7 | Канал АЦП7 — PORT_0_13 |

#### Выбор ИОН (`mik32_hal_adc.h`)

Выбор источника опорного напряжения.

| Имя | Значение | Описание |
|---|---|---|
| `ADC_EXTREF_OFF` | 0 | Встроенный источник опорного напряжения 1,2 В |
| `ADC_EXTREF_ON` | 1 | Внешний источник опорного напряжения |

#### Выбор внешнего ИОН (`mik32_hal_adc.h`)

Выбор внешнего источника опорного напряжения по отношению к встроенному в АЦП ИОН.

| Имя | Значение | Описание |
|---|---|---|
| `ADC_EXTCLB_CLBREF` | 0 | Настраиваемый ОИН (калибруемый источник) |
| `ADC_EXTCLB_ADCREF` | 1 | Внешний вывод |

#### Номера выводов каналов АЦП и ADC_REF (`mik32_hal_adc.h`)

| Имя | Значение | Описание |
|---|---|---|
| `ADC_PORT_AS_FUNC3` | `0b11` | Четвертая функция вывода (аналоговый сигнал) |
| `ADC_CHANNEL0_PORT_1_5` | 5 | Канал АЦП0 — PORT_1_5 |
| `ADC_CHANNEL1_PORT_1_7` | 7 | Канал АЦП1 — PORT_1_7 |
| `ADC_CHANNEL2_PORT_0_2` | 2 | Канал АЦП2 — PORT_0_2 |
| `ADC_CHANNEL3_PORT_0_4` | 4 | Канал АЦП3 — PORT_0_4 |
| `ADC_CHANNEL4_PORT_0_7` | 7 | Канал АЦП4 — PORT_0_7 |
| `ADC_CHANNEL5_PORT_0_9` | 9 | Канал АЦП5 — PORT_0_9 |
| `ADC_CHANNEL6_PORT_0_11` | 11 | Канал АЦП6 — PORT_0_11 |
| `ADC_CHANNEL7_PORT_1_13` | 13 | Канал АЦП7 — PORT_0_13 |
| `ADC_REF_PORT_1_10` | 10 | Внешний опорный сигнал — PORT_1_10 |

> Примечание: константы `ADC_CHANNEL*_PORT_*` и `ADC_REF_PORT_1_10` в коде драйвера напрямую не используются — переключение выводов в аналоговый режим выполняет `HAL_ADC_MspInit` через `HAL_GPIO_Init` (для MIK32V2 вывод ADC_REF — `GPIO_PIN_11` порта GPIO_1).

#### Поля регистра `ADC_CONFIG` (`analog_reg.h`)

| Поле | Позиция | Маска |
|---|---|---|
| `ADC_CONFIG_EN` (включение питания) | бит 0 | `1` |
| `ADC_CONFIG_RN` (управление сбросом) | бит 1 | `1` |
| `ADC_CONFIG_EXTEN` (источник опорного напряжения) | бит 2 | `1` |
| `ADC_CONFIG_EXTPAD_EN` (выбор внешнего источника ИОН) | бит 3 | `1` |
| `ADC_CONFIG_SEL` (номер канала) | биты 4–6 | `0b111` |
| `ADC_CONFIG_SAH_TIME_WRITE` (запись времени выборки) | биты 8–13 | `0x3F` |
| `ADC_CONFIG_SAH_TIME_READ` (чтение времени выборки) | биты 9–14 | `0x3F` |

> Поле `ADC_VALUE` занимает биты 0–11 (маска `0xFFF`); регистр `ADC_SINGLE`, `ADC_CONTINUOUS`, `ADC_VALID` — по 1 биту в бите 0 каждого из своих регистров.
### 1.3. Структуры конфигурации

#### `ADC_InitTypeDef` — настройки АЦП при инициализации

| Поле | Тип | Описание | Допустимые значения |
|---|---|---|---|
| `Sel` | `uint8_t` | Выбор канала АЦП | `ADC_CHANNEL0..ADC_CHANNEL7` |
| `EXTRef` | `uint8_t` | Выбор источника опорного напряжения | `ADC_EXTREF_OFF`, `ADC_EXTREF_ON` |
| `EXTClb` | `uint8_t` | Выбор внешнего источника опорного напряжения | `ADC_EXTCLB_CLBREF`, `ADC_EXTCLB_ADCREF` |

#### `ADC_HandleTypeDef` — дескриптор АЦП

| Поле | Тип | Описание |
|---|---|---|
| `Instance` | `ANALOG_REG_TypeDef *` | Базовый адрес регистров ADC (в комментарии заголовка — «Базоый адрес регистров ADC») |
| `Init` | `ADC_InitTypeDef` | Настройки АЦП при инициализации |

### 1.4. Макросы

| Макрос | Действие |
|---|---|
| `ADC_SEL_CHANNEL(adc_instance, channel_selection)` | Сменить канал АЦП. Для **MIK32V0**: запись номера канала в поле `SEL`. Для **MIK32V2** (GNU C statement-expression): одновременная запись нового номера канала и перезапись поля времени выборки `SAH_TIME_WRITE` значением поля `SAH_TIME_READ` (сдвиг `ADC_CONFIG >> 1` с маскированием) |
| `HAL_ADC_SINGLE(adc_instance)` | Запустить однократное преобразование (`ADC_SINGLE = 1`) |
| `HAL_ADC_CONTINUOUS_ENABLE(adc_instance)` | Запустить непрерывное преобразование (`ADC_CONTINUOUS = 1`) |
| `HAL_ADC_CONTINUOUS_DISABLE(adc_instance)` | Остановить непрерывное преобразование (`ADC_CONTINUOUS = 0`) |
| `HAL_ADC_SINGLE_AND_SET_CH(adc_instance, adc_channel)` | «Запустить однократное преобразование на текущем канале и выбрать новый канал» (комментарий заголовка). По коду: сначала вызывается `ADC_SEL_CHANNEL` (выбор нового канала), затем `ADC_SINGLE = 1` |

> Для MIK32V2 поле `SAH_TIME_READ` (биты 9–14) и `SAH_TIME_WRITE` (биты 8–13) перекрываются в регистре `ADC_CONFIG`, поэтому любая запись в этот регистр для MIK32V2 выполняется по специальной схеме: старое время выборки считывается сдвигом `>> 1` и возвращается в поле записи. Именно так работают `ADC_SEL_CHANNEL`, `HAL_ADC_ChannelSet`, `HAL_ADC_Enable/Disable/ResetEnable/ResetDisable`, `HAL_ADC_Init`.

### 1.5. Функции

#### `void HAL_ADC_MspInit(ADC_HandleTypeDef *hadc)`

Слабая (`__attribute__((weak))`) функция инициализации аппаратной части. Вызывается из `HAL_ADC_Init`.

- **Параметры:** `hadc` — указатель на структуру с настройками ADC.
- **Возврат:** void.
- **Поведение (по коду):**
  1. Включает тактирование аналоговых блоков: `__HAL_PCC_ANALOG_REGS_CLK_ENABLE()`.
  2. Если выбран внешний вывод ИОН (`Init.EXTClb == ADC_EXTCLB_ADCREF` и `Init.EXTRef == ADC_EXTREF_ON`), переводит в аналоговый режим вывод ADC_REF: для MIK32V2 — `GPIO_PIN_11` порта GPIO_1 (для MIK32V0 — `GPIO_PIN_10`).
  3. Переводит в аналоговый режим (`HAL_GPIO_MODE_ANALOG`, подтяжка `HAL_GPIO_PULL_NONE`) вывод выбранного канала:
     `ADC_CHANNEL0` → GPIO_1.5, `ADC_CHANNEL1` → GPIO_1.7, `ADC_CHANNEL2` → GPIO_0.2, `ADC_CHANNEL3` → GPIO_0.4, `ADC_CHANNEL4` → GPIO_0.7, `ADC_CHANNEL5` → GPIO_0.9, `ADC_CHANNEL6` → GPIO_0.11, `ADC_CHANNEL7` → GPIO_0.13.
- **Особенность (по коду):** если внешний ADC_REF не выбран, поле `Pin` структуры `GPIO_InitStruct` остаётся равным 0 (инициализация `= {0}`), и `HAL_GPIO_Init(GPIO_1, ...)` в аналоговом режиме всё равно вызывается с `Pin = 0`.

#### `void HAL_ADC_CLBEnable(ADC_HandleTypeDef *hadc)`

Включить калибруемый ИОН. Устанавливает бит `REF_CLB_EN` в регистре `REFV_CONFIG`. Возврат: void.

#### `void HAL_ADC_CLBDisable(ADC_HandleTypeDef *hadc)`

Выключить калибруемый ИОН. Сбрасывает бит `REF_CLB_EN` в регистре `REFV_CONFIG`. Возврат: void.

#### `void HAL_ADC_VCLBSet(ADC_HandleTypeDef *hadc, uint8_t v_coef)`

Задать коэффициент настройки ОИН (напряжение). Записывает младшие 4 бита `v_coef` в поле `REF_CLB_VCOEF` (биты 0–3) регистра `REFV_CONFIG`. Возврат: void.

#### `void HAL_ADC_ICLBSet(ADC_HandleTypeDef *hadc, uint8_t i_coef)` — есть только в `.c`

Задать коэффициент тока настраиваемого ИОН: младшие 4 бита `i_coef` в поле `REF_CLB_ICOEF` (биты 4–7) регистра `REFV_CONFIG`. Возврат: void.

> **Особенность:** функция реализована в `mik32_hal_adc.c`, но её прототип **отсутствует** в `mik32_hal_adc.h` (в отличие от аналогичной `HAL_DAC_ICLBSet` для ЦАП). Для вызова из пользовательского кода требуется собственное объявление.

#### `void HAL_ADC_SAH_TIMESet(ADC_HandleTypeDef *hadc, uint8_t sah_time)`

Задать время выборки (в тактах АЦП). Записывает `sah_time` в поле `SAH_TIME_WRITE` (биты 8–13) и обнуляет поле `SAH_TIME_READ`. Возврат: void.

> **Особенность (по коду):** маска и исходное значение берутся из `ANALOG_REG->ADC_CONFIG` (глобальный базовый адрес), а не из `hadc->Instance->ADC_CONFIG`.

#### `uint8_t HAL_ADC_SAH_TIMEGet(ADC_HandleTypeDef *hadc)`

Прочитать из регистра время выборки (в тактах АЦП): поле `SAH_TIME_READ` (биты 9–14). Возврат: текущее значение времени выборки.

#### `uint8_t HAL_ADC_CalculateSAH_TIME(uint32_t frequency)`

Рассчитать время выборки по заданной частоте АЦП. Формула в коде: `frequency * 7 / 20000000 + 1`. Возврат: рассчитанное значение времени выборки (`uint8_t`).

#### `void HAL_ADC_ResetEnable(ADC_HandleTypeDef *hadc)`

Установить бит Rn (управление сбросом АЦП) в 1. Для MIK32V2 выполняется по специальной схеме записи `ADC_CONFIG` (перезапись времени выборки). Возврат: void.

#### `void HAL_ADC_ResetDisable(ADC_HandleTypeDef *hadc)`

Сбросить бит Rn (управление сбросом АЦП) в 0. Для MIK32V2 — по специальной схеме записи `ADC_CONFIG`. Возврат: void.

#### `void HAL_ADC_Disable(ADC_HandleTypeDef *hadc)`

Выключить питание АЦП. Сбрасывает бит `EN` и вызывает `HAL_ADC_ResetDisable`. Возврат: void.

#### `void HAL_ADC_Enable(ADC_HandleTypeDef *hadc)`

Включить питание АЦП. Устанавливает бит `EN` (для MIK32V2 — по специальной схеме записи `ADC_CONFIG`) и вызывает `HAL_ADC_ResetEnable`. Возврат: void.

> **Особенность:** включение питания сопровождается установкой бита сброса Rn (т.е. АЦП включается в состоянии сброса; сброс затем снимается отдельно функцией `HAL_ADC_ResetDisable` либо остаётся до его отключения пользователем).

#### `void HAL_ADC_ChannelSet(ADC_HandleTypeDef *hadc)`

Задать активный канал АЦП (поле `SEL` регистра `ADC_CONFIG` из `hadc->Init.Sel`). Для MIK32V2 — по специальной схеме записи `ADC_CONFIG`. Возврат: void.

> **Особенность:** комментарий в заголовке гласит «Задать активный канал АЦП и перевести соответствующий вывод в аналоговую функцию», однако в реализации функция только меняет поле `SEL`; вывод в аналоговый режим переводит `HAL_ADC_MspInit`.

#### `void HAL_ADC_Init(ADC_HandleTypeDef *hadc)`

Инициализировать АЦП в соответствии с настройками в `hadc`. Возврат: void.

**Последовательность (по коду):**
1. `HAL_ADC_MspInit(hadc)` — тактирование и вывод в аналоговый режим.
2. Запись `ADC_CONFIG = 0` (MIK32V0) или `ADC_CONFIG = 0x0C00` (MIK32V2).
3. `HAL_ADC_Enable` — включение питания.
4. `HAL_ADC_ChannelSet` — «Настройка канала АЦП. Перевод используемого вывода в аналоговый режим» (комментарий в коде).
5. Установка полей `EXTEN` (`Init.EXTRef`) — «Настройка источника опорного напряжения» и `EXTPAD_EN` (`Init.EXTClb`) — «Выбор внешнего источника опорного напряжения».
6. «Запуск одиночного измерения для переключения на выбранный канал»: `ADC_SINGLE = 1` и ожидание `HAL_ADC_WaitValid`.

#### `void HAL_ADC_Single(ADC_HandleTypeDef *hadc)`

Запустить однократное измерение АЦП (`ADC_SINGLE = 1`). Возврат: void.

#### `void HAL_ADC_ContinuousEnable(ADC_HandleTypeDef *hadc)`

Включить непрерывное измерение АЦП (`ADC_CONTINUOUS = 1`). Возврат: void.

> **Особенность:** в комментарии заголовка для этой функции опечатка — написано «Выключить непрерывное измерение АЦП» (тот же текст, что у `HAL_ADC_ContinuousDisable`); по коду функция устанавливает `ADC_CONTINUOUS = 1`.

#### `void HAL_ADC_ContinuousDisable(ADC_HandleTypeDef *hadc)`

Выключить непрерывное измерение АЦП (`ADC_CONTINUOUS = 0`). Возврат: void.

#### `void HAL_ADC_WaitValid(ADC_HandleTypeDef *hadc)`

Ожидать установку флага актуальных данных: «Ожидание актуальных данных — ADC_VALID = 1» (комментарий в коде). Реализация — цикл опроса `while (!(hadc->Instance->ADC_VALID));`. Возврат: void.

> **Особенность:** ожидание **без таймаута** — при отсутствии данных цикл бесконечен.

#### `uint16_t HAL_ADC_GetValue(ADC_HandleTypeDef *hadc)`

Получить результат преобразования АЦП — читает регистр `ADC_VALUE`. Возврат: результат преобразования АЦП (`uint16_t`; по маске `ADC_VALUE_M = 0xFFF` значащими являются 12 бит).

#### `uint16_t HAL_ADC_WaitAndGetValue(ADC_HandleTypeDef *hadc)`

Ожидать актуальный результат преобразования АЦП и получить его значение: вызывает `HAL_ADC_WaitValid`, затем `HAL_ADC_GetValue`. Возврат: результат преобразования АЦП (`uint16_t`).

### 1.6. Прерывания

В HAL-модуле АЦП **функции управления прерываниями не реализованы** (нет ни масок, ни обработчиков, ни упоминаний прерываний в `mik32_hal_adc.h/.c`). Готовность результата определяется опросом флага `ADC_VALID` (`HAL_ADC_WaitValid`).

При этом в регистровом заголовке контроллера прерываний `shared/periphery/epic.h` определена линия прерываний АЦП: `EPIC_LINE_ADC_S = 29` (маска `EPIC_LINE_M(29)`). Настройка самой линии EPIC в этом модуле не выполняется.

---

## 2. ЦАП (mik32_hal_dac)

### 2.1. Назначение

Модуль управляет цифро-аналоговым преобразователем микроконтроллера MIK32V2:

- **2 канала ЦАП**: DAC0 и DAC1 (макросы `HAL_DAC0` / `HAL_DAC1` дают указатели на соответствующие блоки регистров `&(ANALOG_REG->DAC0)` / `&(ANALOG_REG->DAC1)`);
- **разрядность результата — 12 бит**: входные данные `HAL_DAC_SetValue` «могут быть в пределах от 0 до 4 095» (комментарий заголовка); маска `DAC_VALUE_M = (0xFFF << 0)`; при записи старшие 4 бита аргумента обнуляются;
- **выходные выводы**: ЦАП0 — PORT_1_12, ЦАП1 — PORT_1_13; переводятся в аналоговый режим в `HAL_DAC_MspInit`;
- **источник опорного напряжения (ИОН)**: встроенный 1,2 В или внешний (с настраиваемого ИОН либо внешнего вывода DAC_REF — PORT_1_11);
- **калибруемый ИОН (CLB)**: те же регистры `REFV_CONFIG`, что и у АЦП (`DAC_CFG_*` — конфигурация канала);
- **делитель тактового сигнала**: `F_ЦАП = F_IN / (DIV + 1)`, где `DIV` — 8 бит (0…255);
- в HAL-модуле ЦАП **нет функций управления прерываниями**.

### 2.2. Константы (полный список)

#### Каналы ЦАП (`mik32_hal_dac.h`)

| Имя | Значение | Описание |
|---|---|---|
| `HAL_DAC0` | `&(ANALOG_REG->DAC0)` | Канал DAC0 — PORT_1_12 |
| `HAL_DAC1` | `&(ANALOG_REG->DAC1)` | Канал DAC1 — PORT_1_13 |

#### Выбор ИОН (`mik32_hal_dac.h`)

| Имя | Значение | Описание |
|---|---|---|
| `DAC_EXTREF_OFF` | 0 | Встроенный источник опорного напряжения 1,2 В |
| `DAC_EXTREF_ON` | 1 | Внешний источник опорного напряжения |

#### Выбор внешнего ИОН (`mik32_hal_dac.h`)

| Имя | Значение | Описание |
|---|---|---|
| `DAC_EXTCLB_CLBREF` | 0 | Настраиваемый ОИН |
| `DAC_EXTCLB_DACREF` | 1 | Внешний вывод |

#### Выводы ЦАП (`mik32_hal_dac.h`)

| Имя | Значение | Описание |
|---|---|---|
| `DAC_PORT_AS_FUNC3` | `0b11` | Четвертая функция вывода (аналоговый сигнал) |
| `DAC0_PORT_1_12` | 12 | DAC0 — PORT_1_12 (в комментарии к макросу опечатка: «DAC1 - PORT_1_12») |
| `DAC1_PORT_1_13` | 13 | DAC1 — PORT_1_13 (в комментарии к макросу опечатка: «DAC2 - PORT_1_13») |
| `DAC_REF_PORT_1_11` | 11 | Внешний опорный сигнал DAC_REF — PORT_1_11 |

#### Поля регистров ЦАП (`analog_reg.h`)

Регистр `CFG` (на каждый канал ЦАП):

| Поле | Позиция | Маска |
|---|---|---|
| `DAC_CFG_EN` (включение канала) | бит 0 | `1` |
| `DAC_CFG_RN` (управление сбросом) | бит 1 | `1` |
| `DAC_CFG_DIV` (делитель тактового сигнала) | биты 2–9 | `0xFF` |
| `DAC_CFG_EXTEN` (источник опорного напряжения) | бит 10 | `1` |
| `DAC_EXTPAD` (выбор внешнего источника ИОН) | бит 11 | `1` |
| `DAC_EMPTY_READ` (в заголовке помечено «Need New Name») | бит 13 | `1` |

Регистр `VALUE`:

| Поле | Позиция | Маска |
|---|---|---|
| `DAC_VALUE` (выходной код) | биты 0–11 | `0xFFF` |

Структура `DAC_TypeDef`: `CFG` (смещение 0x00), `VALUE` (смещение 0x04). В `ANALOG_REG_TypeDef` ЦАПы занимают первые два блока (`DAC0`, `DAC1`), далее идут PVD, TSENS, REFV_CONFIG, ADC и TEST_MUX.

### 2.3. Структуры конфигурации

#### `DAC_InitTypeDef` — настройки ЦАП при инициализации

| Поле | Тип | Описание | Допустимые значения |
|---|---|---|---|
| `EXTRef` | `uint8_t` | Выбор источника опорного напряжения | `DAC_EXTREF_OFF`, `DAC_EXTREF_ON` |
| `EXTClb` | `uint8_t` | Выбор внешнего источника опорного напряжения | `DAC_EXTCLB_CLBREF`, `DAC_EXTCLB_DACREF` |
| `DIV` | `uint8_t` | Значение делителя тактового сигнала. Частота определяется как `F_ЦАП = F_IN/(Div+1)`. 8-битное число от 0 до 255 | 0…255 |

#### `DAC_HandleTypeDef` — дескриптор ЦАП

| Поле | Тип | Описание |
|---|---|---|
| `Instance` | `ANALOG_REG_TypeDef *` | Базовый адрес регистров ANALOG_REG |
| `Instance_dac` | `volatile DAC_TypeDef *` | Базовый адрес регистров DAC (указывается `HAL_DAC0` или `HAL_DAC1`) |
| `Init` | `DAC_InitTypeDef` | Настройки ЦАП при инициализации |

### 2.4. Функции

#### `void HAL_DAC_MspInit(DAC_HandleTypeDef *hdac)`

Слабая (`__attribute__((weak))`) функция инициализации аппаратной части; вызывается из `HAL_DAC_Init`.

- **Параметры:** `hdac` — указатель на структуру с настройками ЦАП.
- **Возврат:** void.
- **Поведение (по коду):**
  1. Включает тактирование аналоговых блоков: `__HAL_PCC_ANALOG_REGS_CLK_ENABLE()`.
  2. Если `(Init.EXTClb == DAC_EXTCLB_DACREF) && (Init.EXTRef == DAC_EXTREF_ON)`, задаёт `GPIO_InitStruct.Pin = GPIO_PIN_11` (вывод DAC_REF) и переводит вывод в аналоговый режим (`HAL_GPIO_MODE_ANALOG`, `HAL_GPIO_PULL_NONE`) через `HAL_GPIO_Init(GPIO_1, ...)`.
  3. Выбирает выходной вывод ЦАП: `Instance_dac == &(ANALOG_REG->DAC0)` → `GPIO_PIN_12`; `Instance_dac == &(ANALOG_REG->DAC1)` → `GPIO_PIN_13`; аналоговый режим, подтяжка отсутствует; повторный вызов `HAL_GPIO_Init(GPIO_1, ...)`.
- **Особенность (по коду):** как и в `HAL_ADC_MspInit`, если внешний DAC_REF не выбран, первый вызов `HAL_GPIO_Init` выполняется с `Pin = 0` (структура инициализирована `{0}`).

#### `void HAL_DAC_CLBEnable(DAC_HandleTypeDef *hdac)`

Включить калибруемый ИОН (бит `REF_CLB_EN` регистра `REFV_CONFIG`). Возврат: void.

#### `void HAL_DAC_CLBDisable(DAC_HandleTypeDef *hdac)`

Выключить калибруемый ИОН (сброс бита `REF_CLB_EN`). Возврат: void.

#### `void HAL_DAC_VCLBSet(DAC_HandleTypeDef *hdac, uint8_t v_coef)`

Задать коэффициент настройки ОИН (напряжение): младшие 4 бита в поле `REF_CLB_VCOEF` (биты 0–3) регистра `REFV_CONFIG`. Возврат: void.

#### `void HAL_DAC_ICLBSet(DAC_HandleTypeDef *hdac, uint8_t i_coef)`

Задать коэффициент настройки ОИН (ток): младшие 4 бита в поле `REF_CLB_ICOEF` (биты 4–7) регистра `REFV_CONFIG`. Возврат: void.

#### `void HAL_DAC_SetDiv(DAC_HandleTypeDef *hdac, uint8_t div)`

Установить значение делителя тактового сигнала ЦАП. Частота определяется как `F_ЦАП = F_IN/(Div+1)`; значение — 8-битное число от 0 до 255. Записывает поле `DAC_CFG_DIV` регистра `CFG` соответствующего канала и сохраняет значение в `hdac->Init.DIV`.

- **Параметры:** `hdac` — дескриптор ЦАП; `div` — делитель частоты.
- **Возврат:** void.

#### `void HAL_DAC_ResetEnable(DAC_HandleTypeDef *hdac)`

Установить бит Rn (управление сбросом ЦАП) в 1 (`DAC_CFG_RN` в регистре `CFG`). Возврат: void.

#### `void HAL_DAC_ResetDisable(DAC_HandleTypeDef *hdac)`

Сбросить бит Rn (управление сбросом ЦАП) в 0. Возврат: void.

#### `void HAL_DAC_Disable(ADC_HandleTypeDef *hadc)` — сигнатура в коде: `void HAL_DAC_Disable(DAC_HandleTypeDef *hdac)`

Выключить питание ЦАП: сбрасывает бит `DAC_CFG_EN` и вызывает `HAL_DAC_ResetDisable`. Возврат: void.

#### `void HAL_DAC_Enable(DAC_HandleTypeDef *hdac)`

Включить питание ЦАП: устанавливает бит `DAC_CFG_EN` и вызывает `HAL_DAC_ResetEnable`. Возврат: void.

> **Особенность:** комментарий в заголовке к этой функции начинается с «Function: HAL_ADC_Enable» (копипаст из АЦП); по смыслу — «Включить питание ЦАП». Как и у АЦП, включение сопровождается установкой бита сброса Rn.

#### `void HAL_DAC_Init(DAC_HandleTypeDef *hdac)`

Инициализировать ЦАП в соответствии с настройками в `hdac`. Возврат: void.

**Последовательность (по коду):**
1. `HAL_DAC_MspInit(hdac)`.
2. «Очищение регистра настроек ЦАП»: `Instance_dac->CFG = 0`.
3. `HAL_DAC_Enable` — включение канала (с установкой сброса).
4. `HAL_DAC_SetDiv(hdac, hdac->Init.DIV)` — «Задание делителя».
5. Установка поля `DAC_CFG_EXTEN` (`Init.EXTRef`) — «Настройка источника опорного напряжения» — и `DAC_EXTPAD` (`Init.EXTClb`) — «Выбор внешнего источника опорного напряжения».

#### `void HAL_DAC_SetValue(DAC_HandleTypeDef *hdac, uint16_t DAC_Value)`

Задать входные данные для преобразования ЦАП. Входные данные могут быть в пределах от 0 до 4 095 (12 бит). Код функции обнуляет старшие 4 бита аргумента (`DAC_Value &= ~(0xF << 12)`) и записывает результат в регистр `VALUE` канала.

- **Параметры:** `hdac` — дескриптор ЦАП; `DAC_Value` — входные данные для преобразования.
- **Возврат:** void.

### 2.5. Прерывания

В HAL-модуле ЦАП **функции управления прерываниями не реализованы**. В `shared/periphery/epic.h` определены линии прерываний `EPIC_LINE_DAC0_S = 30` и `EPIC_LINE_DAC1_S = 31`; настройка линии EPIC в этом модуле не выполняется.

---

## 3. Датчик температуры (mik32_hal_tsens)

> Модуль доступен только для MIK32V2: весь заголовочный файл обёрнут в `#ifndef MIK32V0`, реализация — в `#ifndef MIK32V0`.

### 3.1. Назначение

Модуль управляет встроенным термосенсором (датчиком температуры):

- результат измерения — **10-битное сырое значение** (поле `TSENS_VALUE_VALUE`, биты 0–9 регистра `TSENS_VALUE`); флаг окончания преобразования — EOC (бит 10 того же регистра);
- пороговые значения температуры: **нижний и верхний** пороги (10 бит каждое в регистре `TSENS_THRESHOLD`), с прерываниями по пересечению порогов и по окончанию преобразования;
- источники тактирования термосенсора: 6 вариантов (sys_clk, hclk, OSC32M, HSI32M, OSC32K, LSI32K) с 10-битным делителем; **частота работы термосенсора не более 100 кГц** (рекомендуемая частота — константа `TSENS_OPTIMAL_FREQUENCY = 40000` Гц, «Рекомендуемая частота работы термосенсора»; в коде драйвера константа не используется);
- измерение может выполняться в режимах: одиночное (блокирующее и прерыванием), непрерывное (опрос и прерывание).

### 3.2. Константы и перечисления (полный список)

#### Константы (`mik32_hal_tsens.h`)

| Имя | Значение | Описание |
|---|---|---|
| `TSENS_OPTIMAL_FREQUENCY` | 40000 | Рекомендуемая частота работы термосенсора (Гц) |

#### Перечисление `HAL_TSENS_ClockTypeDef` — источники тактирования термосенсора

| Имя | Значение | Описание |
|---|---|---|
| `HAL_TSENS_SYS_CLK` | `0x0` | Системная частота (sys_clk) |
| `HAL_TSENS_HCLK` | `0x1` | Частота шины AHB (hclk) |
| `HAL_TSENS_OSC32M` | `0x2` | Частота внешнего высокочастотного осциллятора до 32 МГц |
| `HAL_TSENS_HSI32M` | `0x3` | Частота внутреннего высокочастотного осциллятора 32 МГц |
| `HAL_TSENS_OSC32K` | `0x4` | Частота внешнего осциллятора 32 кГц |
| `HAL_TSENS_LSI32K` | `0x5` | Частота внутреннего осциллятора 32 кГц |

#### Макросы управления измерением (`mik32_hal_tsens.h`)

| Макрос | Описание |
|---|---|
| `__HAL_TSENS_FORCE_RESET(__HANDLE__)` | Установить состояние сброса термосенсора (бит `TSENS_CFG_NRST` в 0) |
| `__HAL_TSENS_RELEASE_RESET(__HANDLE__)` | Снять состояние сброса термосенсора (бит `TSENS_CFG_NRST` в 1) |
| `__HAL_TSENS_SINGLE_START(__HANDLE__)` | Запустить одиночное измерение температуры (`TSENS_SINGLE = 1`) |
| `__HAL_TSENS_CONTINUOUS_START(__HANDLE__)` | Запуск непрерывного измерения температуры (`TSENS_CONTINUOUS = 1`) |
| `__HAL_TSENS_CONTINUOUS_STOP(__HANDLE__)` | Остановка непрерывного измерения температуры (`TSENS_CONTINUOUS = 0`) |
| `__HAL_TSENS_GET_EOC(__HANDLE__)` | Получить состояние флага окончания преобразования (EOC, бит 10 `TSENS_VALUE`) |
| `__HAL_TSENS_READ_MEASUREMENT(__HANDLE__)` | Получить результат измерения термосенсора (биты 0–9 `TSENS_VALUE`) |

#### Макросы прерываний (`mik32_hal_tsens.h`)

Прерывания: **LOW** — выход за нижний порог температуры, **HI** — выход за верхний порог, **EOC** — окончание преобразования. Регистр `TSENS_IRQ`: биты 0–2 — маски разрешений (EOC/HI/LOW), биты 3–5 — флаги сработавших прерываний. Регистр `TSENS_CLEAR_IRQ` — запись для очистки флагов (биты 0–2: EOC_CLEAR/HI_CLEAR/LOW_CLEAR).

| Макрос | Описание |
|---|---|
| `__HAL_TSENS_IRQ_ENABLE_LOWIRQ` / `__DISABLE_LOWIRQ` / `__CLEAR_LOWIRQ` / `__GET_LOWIRQ` / `__GET_LOWIRQ_MASK` | Разрешение / запрет / очистка флага / чтение флага / чтение флага с учётом маски прерываний для нижнего порога |
| `__HAL_TSENS_IRQ_ENABLE_HIIRQ` / `__DISABLE_HIIRQ` / `__CLEAR_HIIRQ` / `__GET_HIIRQ` / `__GET_HIIRQ_MASK` | То же для верхнего порога |
| `__HAL_TSENS_IRQ_ENABLE_EOC` / `__DISABLE_EOC` / `__CLEAR_EOC` / `__GET_EOC` / `__GET_EOC_MASK` | То же для окончания преобразования |
| `__HAL_TSENS_IRQ_ENABLE(__HANDLE__, __INTERRUPT__)` | Разрешить прерывание. `__INTERRUPT__` — одно из: `TSENS_IRQ_LOW_MASK_M`, `TSENS_IRQ_HI_MASK_M`, `TSENS_IRQ_EOC_MASK_M` |
| `__HAL_TSENS_IRQ_DISABLE(__HANDLE__, __INTERRUPT__)` | Запретить прерывание (те же значения `__INTERRUPT__`) |
| `__HAL_TSENS_IRQ_CLEAR(__HANDLE__, __FLAG__)` | Очистить флаг прерывания. `__FLAG__` — одно из: `TSENS_CLEAR_IRQ_LOW_CLEAR_M`, `TSENS_CLEAR_IRQ_HI_CLEAR_M`, `TSENS_CLEAR_IRQ_EOC_CLEAR_M` |
| `__HAL_TSENS_IRQ_GET(__HANDLE__, __FLAG__)` | Получить состояние флага прерывания. `__FLAG__` — одно из: `TSENS_IRQ_LOW_IRQ_M`, `TSENS_IRQ_HI_IRQ_M`, `TSENS_IRQ_EOC_IRQ_M` |
| `__HAL_TSENS_IRQ_GET_MASK(__HANDLE__, __FLAG__)` | Получить состояние флага прерывания с учётом маски разрешённых прерываний (маска — биты 3–5 `TSENS_IRQ`; те же значения `__FLAG__`, что у `__HAL_TSENS_IRQ_GET`) |

#### Поля регистров (`shared/periphery/analog_reg.h`)

| Регистр | Поля |
|---|---|
| `TSENS_CFG` | `NPD` (бит 0), `NPD_CLK` (бит 1), `NRST` (бит 2), `CLK_MUX` (биты 3–5), `DIV` (биты 6–15, маска `0x3FF`) |
| `TSENS_THRESHOLD` | `HI` (биты 0–9), `LOW` (биты 10–19) |
| `TSENS_IRQ` | `EOC_MASK` (бит 0), `HI_MASK` (бит 1), `LOW_MASK` (бит 2), `EOC_IRQ` (бит 3), `HI_IRQ` (бит 4), `LOW_IRQ` (бит 5) |
| `TSENS_CLEAR_IRQ` | `EOC_CLEAR` (бит 0), `HI_CLEAR` (бит 1), `LOW_CLEAR` (бит 2) |
| `TSENS_VALUE` | `VALUE` (биты 0–9), `EOC` (бит 10) |
| `TSENS_SINGLE` / `TSENS_CONTINUOUS` | по одному биту (бит 0) |

### 3.3. Структуры

#### `TSENS_HandleTypeDef` — дескриптор термосенсора

| Поле | Тип | Описание |
|---|---|---|
| `Instance` | `ANALOG_REG_TypeDef *` | Адрес регистров блока управления аналоговой подсистемой |
| `Clock` | `HAL_TSENS_ClockTypeDef` | Источник тактирования TSENS |
| `Frequency` | `uint32_t` | Частота работы температурного сенсора в Гц. Значение этого параметра может быть не больше 100 кГц |

#### `TSENS_ValueTypeDef` — возвращаемая структура для `HAL_TSENS_SingleStart`

| Поле | Тип | Описание |
|---|---|---|
| `statusHAL` | `HAL_StatusTypeDef` | Статус HAL |
| `value` | `uint32_t` | Значение температуры в градусах Цельсия. Значение в 100 раз больше |

### 3.4. Формулы пересчёта температуры

В `shared/periphery/analog_reg.h` определены два макроса пересчёта (сырое 10-битное значение ↔ температура):

```c
#define TSENS_CELSIUS_TO_VALUE(i)  (40960*100/(((6406600-93*((int)(i)*100+27315))*100)/((int)(i)*100+27315)))
#define TSENS_VALUE_TO_CELSIUS(v)  ((640660*(uint32_t)(v))/(40960+93*(uint32_t)(v))*10-27315)
```

- `TSENS_CELSIUS_TO_VALUE(i)` — перевод температуры `i` в градусах Цельсия в сырое значение (используется в `HAL_TSENS_SetLowThreshold`/`SetHiThreshold`);
- `TSENS_VALUE_TO_CELSIUS(v)` — обратный перевод: «Значение температуры в 100 раз больше» (комментарий в коде). Используется в `HAL_TSENS_GetTemperature` и `HAL_TSENS_SingleStart`.

Таким образом, температура всегда возвращается в сотых долях градуса Цельсия (например, 25,35 °C → значение 2535).

### 3.5. Функции

#### `void HAL_TSENS_MspInit(TSENS_HandleTypeDef *htsens)`

Слабая (`weak`) функция. «Функция включения тактирования аналогового блока (включающего термосенсор)» — выполняет `__HAL_PCC_ANALOG_REGS_CLK_ENABLE()`.

- **Параметры:** `htsens` — указатель на структуру `TSENS_HandleTypeDef` с информацией о конфигурации модуля TSENS.
- **Возврат:** void.

#### `HAL_StatusTypeDef HAL_TSENS_Init(TSENS_HandleTypeDef *htsens)`

Функция начальной инициализации термосенсора.

- **Поведение (по коду):**
  1. Вызывает `HAL_TSENS_MspInit`.
  2. Записывает в `TSENS_CFG`: `NRST = 1`, `NPD_CLK = 1`, `NPD = 1` — «Включение, тактирование температурного сенсора, отключение режима сброса».
  3. `HAL_TSENS_ClockSource(htsens, htsens->Clock)` — установка источника тактирования (при ошибке возвращает её код).
  4. `HAL_TSENS_Clock(htsens, htsens->Frequency)` — «Подбор делителя для заданной частоты термосенсора» (при ошибке возвращает её код).
- **Возврат:** `HAL_OK` при успехе, иначе код ошибки одной из вложенных функций.

#### `HAL_StatusTypeDef HAL_TSENS_ClockSource(TSENS_HandleTypeDef *htsens, HAL_TSENS_ClockTypeDef clk_source)`

Установка источника тактирования термосенсора.

- **Параметры:** `clk_source` — `HAL_TSENS_SYS_CLK` (системная тактовая частота), `HAL_TSENS_HCLK` (частота шины АНВ), `HAL_TSENS_OSC32M` (внешний генератор 32 МГц), `HAL_TSENS_HSI32M` (внутренний генератор 32 МГц), `HAL_TSENS_OSC32K` (внешний генератор 32 кГц), `HAL_TSENS_LSI32K` (внутренний генератор 32 кГц).
- **Возврат:** `HAL_OK`, если источник установлен успешно; `HAL_ERROR`, если входной параметр некорректен.
- **Особенность:** сохраняет `clk_source` в `htsens->Clock` и записывает поле `TSENS_CFG.CLK_MUX`.

#### `HAL_StatusTypeDef HAL_TSENS_ClockDivider(TSENS_HandleTypeDef *htsens, uint16_t clk_div)`

Установка делителя частоты для термосенсора.

- **Параметры:** `clk_div` — делитель частоты термосенсора, значения от 0 до 1023.
- **Возврат:** `HAL_OK`, если делитель установлен успешно; `HAL_ERROR`, если делитель слишком мал или слишком велик для получения частоты термосенсора 0–100 кГц (а также если `clk_div >= 1024`).
- **Поведение (по коду):** для каждого источника вычисляет частоту (`tsensFreq`):
  - `HAL_TSENS_SYS_CLK`: делитель `(clk_div + 1) << 1`, частота = `systemFreq / divider` (systemFreq — `HAL_PCC_GetSysClockFreq()`); ошибка, если `tsensFreq > 100000` или `== 0`;
  - `HAL_TSENS_HCLK`: делитель `((PM->DIV_AHB + 1) * ((clk_div + 1) << 1))`, те же ограничения;
  - `HAL_TSENS_OSC32M`: требуется `clk_div >= (OSC_SYSTEM_VALUE/200000 - 1)`; частота `OSC_SYSTEM_VALUE/((1 + clk_div) << 1)`;
  - `HAL_TSENS_HSI32M`: аналогично для `HSI_VALUE`;
  - `HAL_TSENS_OSC32K` / `HAL_TSENS_LSI32K`: частота `OSC_CLOCK_VALUE/((1 + clk_div) << 1)` (проверка верхнего порога отсутствует).
  Записывает поле `TSENS_CFG.DIV` и обновляет `htsens->Frequency` фактической частотой.

#### `HAL_StatusTypeDef HAL_TSENS_Clock(TSENS_HandleTypeDef *htsens, uint32_t f_enter)`

Установка тактовой частоты для термосенсора: «функция подбирает делитель для получения наиболее близкой частоты термосенсора к заданной».

- **Параметры:** `f_enter` — тактовая частота термосенсора.
- **Возврат:** `HAL_OK`, если частота установлена успешно; `HAL_ERROR`, если введённая частота не попадает в область допустимых значений частот 0–100 кГц или если невозможно подобрать делитель.
- **Поведение (по коду):** вычисляет реальную частоту источника (`HAL_TSENS_SYS_CLK`/`HAL_TSENS_HCLK` — от `HAL_PCC_GetSysClockFreq()`; OSC32M/HSI32M/OSC32K/LSI32K — константы `OSC_SYSTEM_VALUE`/`HSI_VALUE`/`OSC_CLOCK_VALUE`/`LSI_VALUE`); начальный делитель `(f_real / f_enter) >> 1`; затем инкрементирует делитель, пока частота `f_real / (divider << 1)` не станет ≤ 100000 (предел `divider <= 0x400`, иначе `HAL_ERROR`); записывает поле `DIV` и сохраняет фактическую частоту в `htsens->Frequency`.
- **Особенность:** в коде есть пометки-примечания «Примечание: надо проверить какой источник и входимость в диапазон» для источников SYS_CLK и HCLK — проверка входа в диапазон частоты источника не выполнена.

#### `HAL_StatusTypeDef HAL_TSENS_SetLowThresholdRaw(TSENS_HandleTypeDef *htsens, uint16_t low_tres)`

Установка сырого значения нижнего порога температуры.

- **Параметры:** `low_tres` — сырое значение нижнего порога, от 225 до 603.
- **Возврат:** `HAL_OK`, если значение установлено успешно; `HAL_ERROR`, если `low_tres` не попадает в диапазон [225, 603].
- **Особенность:** записывает 10 бит в поле `TSENS_THRESHOLD.LOW` (биты 10–19).

#### `HAL_StatusTypeDef HAL_TSENS_SetHiThresholdRaw(TSENS_HandleTypeDef *htsens, uint16_t hi_tres)`

Установка сырого значения верхнего порога температуры.

- **Параметры:** `hi_tres` — сырое значение верхнего порога, от 225 до 603.
- **Возврат:** `HAL_OK` / `HAL_ERROR` (диапазон [225, 603]).
- **Особенность:** записывает в поле `TSENS_THRESHOLD.HI` (биты 0–9).

#### `HAL_StatusTypeDef HAL_TSENS_SetLowThreshold(TSENS_HandleTypeDef *htsens, int low_temp_border)`

Установка значения нижнего порога температуры в градусах Цельсия.

- **Параметры:** `low_temp_border` — от -40 до 125.
- **Возврат:** `HAL_OK`, если нижнее пороговое значение установлено успешно; `HAL_ERROR`, если рассчитанное значение нижнего порога не попадает в диапазон [225, 603].
- **Поведение:** вызывает `HAL_TSENS_SetLowThresholdRaw(htsens, TSENS_CELSIUS_TO_VALUE(low_temp_border))`.

#### `HAL_StatusTypeDef HAL_TSENS_SetHiThreshold(TSENS_HandleTypeDef *htsens, int hi_temp_border)`

Установка значения верхнего порога температуры в градусах Цельсия.

- **Параметры:** `hi_temp_border` — от -40 до 125.
- **Возврат:** `HAL_OK` / `HAL_ERROR` (рассчитанное значение должно попадать в [225, 603]).
- **Поведение:** вызывает `HAL_TSENS_SetHiThresholdRaw(htsens, TSENS_CELSIUS_TO_VALUE(hi_temp_border))`.

#### `uint32_t HAL_TSENS_GetTemperature(TSENS_HandleTypeDef *htsens)`

Чтение и перевод в градусы Цельсия данных термосенсора. «Функция используется для получения значения температуры в непрерывном режиме измерения (Continuous)».

- **Возврат:** температура в градусах Цельсия, увеличенная в 100 раз (`TSENS_VALUE_TO_CELSIUS(__HAL_TSENS_READ_MEASUREMENT(htsens))`).

#### `void HAL_TSENS_ContinuousStart(TSENS_HandleTypeDef *htsens)`

Запустить непрерывное измерение температуры: снимает сброс (`__HAL_TSENS_RELEASE_RESET`) и запускает непрерывный режим (`__HAL_TSENS_CONTINUOUS_START`). Возврат: void.

#### `TSENS_ValueTypeDef HAL_TSENS_SingleStart(TSENS_HandleTypeDef *htsens, uint32_t timeout)`

Запустить одиночное измерение температуры (блокирующий опрос).

- **Параметры:** `timeout` — значение таймаута (число итераций опроса). Если значение 0, то ожидание флага конца преобразования никогда не прервётся.
- **Возврат:** структура `TSENS_ValueTypeDef`:
  - `statusHAL = HAL_OK`, `value` — температура в градусах Цельсия (в 100 раз больше) при успехе;
  - `statusHAL = HAL_TIMEOUT`, `value = 0` — если флаг EOC не наступил за отведённое число итераций.
- **Поведение (по коду):** снимает сброс, запускает одиночное измерение, в цикле ждёт `__HAL_TSENS_GET_EOC`; при успехе читает сырое значение и возвращает его в виде `TSENS_VALUE_TO_CELSIUS(rawValue)`.

#### `void HAL_TSENS_ContinuousStart_IT(TSENS_HandleTypeDef *htsens)`

Запустить непрерывное измерение температуры с использованием прерываний. «Включаются все прерывания датчика температуры (окончание преобразования, выход измеренного значения температуры за пороговые значения)».

- **Поведение (по коду):** очищает все флаги прерываний (`__HAL_TSENS_IRQ_CLEAR`), разрешает все три прерывания (`TSENS_IRQ_LOW_MASK_M | TSENS_IRQ_HI_MASK_M | TSENS_IRQ_EOC_MASK_M`), снимает сброс, запускает непрерывный режим.
- **Возврат:** void.

#### `void HAL_TSENS_SingleStart_IT(TSENS_HandleTypeDef *htsens)`

Запустить одиночное измерение температуры с использованием прерываний — та же последовательность, что у `HAL_TSENS_ContinuousStart_IT`, но запускается одиночный режим (`__HAL_TSENS_SINGLE_START`). Возврат: void.

#### `void HAL_TSENS_Stop_IT(TSENS_HandleTypeDef *htsens)`

Прервать измерение температуры и отключить прерывания: «Функция останавливает измерения, выключает все прерывания термосенсора и очищает флаги прерываний».

- **Поведение (по коду):** устанавливает сброс (`__HAL_TSENS_FORCE_RESET`), запрещает все прерывания и очищает все флаги.
- **Возврат:** void.

### 3.6. Прерывания

Термосенсор поддерживает три источника прерываний (см. п. 3.2): выход за нижний порог (LOW), выход за верхний порог (HI), окончание преобразования (EOC). Управление масками, флагами и очисткой — макросами `__HAL_TSENS_IRQ_*` и функциями `*_IT`.

В `shared/periphery/epic.h` определена линия прерываний `EPIC_LINE_TSENS_S = 28`. Функции HAL **не настраивают контроллер прерываний EPIC** — регистрация обработчика и разрешение линии EPIC выполняются пользователем отдельно от этого модуля.

---

## 4. Сторожевой таймер (mik32_hal_wdt)

### 4.1. Назначение

Модуль управляет сторожевым таймером (WDT) микроконтроллера MIK32V2: таймер, по истечении заданного интервала времени генерирующий сброс контроллера, если значение не было перезапущено («покормлено») программно.

- **источник тактирования** выбирается регистром `PM->WDT_CLK_MUX` (внешний/внутренний 32 МГц или 32 кГц);
- **делитель частоты** таймера: 1, 2, 4, 16, 64, 256, 1024, 4096 (поле `CON.PRESCALE`, 3 бита);
- **время до перезагрузки** задаётся начальным значением отсчёта (поле `CON.PRELOAD`, 12 бит, максимум 4095 тиков) — пересчитывается из миллисекунд функцией `HAL_WDT_MillisInClock`;
- максимальные интервалы: **524 мс** при тактировании от источника 32 МГц и **511875 мс** при тактировании от источника 32 кГц;
- **ключи записи**: запись в регистры `KEY` и `CON` разрешается записью байта разблокировки `0x1E` в регистр `KEY`; запуск/остановка выполняются записью байтов-ключей `WDT_KEY_START = 0x71` / `WDT_KEY_STOP = 0xE8` в регистр `KEY`;
- флаги состояния в регистре `STA`: активность таймера, идёт перезагрузка значения, сгенерирован сброс;
- в HAL-модуле WDT **нет функций управления прерываниями** (в `shared/periphery/epic.h` есть линия `EPIC_LINE_WDT_S = 8`, а также линии шинного WDT: `EPIC_LINE_WDT_DOM3_S = 17`, `EPIC_LINE_WDT_SPIFI_S = 18`, `EPIC_LINE_WDT_EEPROM_S = 19`).

### 4.2. Регистры (`shared/periphery/wdt.h`)

| Регистр | Смещение | Описание |
|---|---|---|
| `KEY` | 0x9C (байт) | Регистр ключей: разблокировка `WDT_KEY_UNLOCK = 0x1E`, запуск `WDT_KEY_START = 0x71`, остановка `WDT_KEY_STOP = 0xE8` |
| `CON` | 0x84 (слово) | Конфигурация: `PRELOAD` (биты 0–11, маска `0xFFF`), `PRESCALE` (биты 12–14, маска `0x7`) |
| `STA` | 0x9C (слово) | Состояние: `ENABLED` (бит 0) — активность таймера; `LOADING` (бит 1) — флаг перезагрузки значения; `RST_FLAG` (бит 8) — флаг генерации сброса сторожевым таймером |

Константы заголовка:

| Имя | Значение | Описание |
|---|---|---|
| `WDT_KEY` | `0x9C` | Смещение регистра KEY |
| `WDT_CON` | `0x84` | Смещение регистра CON |
| `WDT_STA` | `0x9C` | Смещение регистра STA |
| `WDT_KEY_UNLOCK` | `0x1E` | Байт разблокировки |
| `WDT_KEY_START` | `0x71` | Байт запуска |
| `WDT_KEY_STOP` | `0xE8` | Байт остановки |
| `WDT_INTERRUPT_THRESHOLD` | `0x100` | Порог прерывания (в драйвере не используется) |

> **Особенность:** в структуре `WDT_TypeDef` регистры объявлены объединением (union): байтовое поле `KEY` и 32-битное поле `STA` занимают одно и то же смещение 0x9C, `CON` — смещение 0x84. Код драйвера пишет байты ключей напрямую по смещению 0x9C (см. п. 4.4), а флаг активности читает как 32-битное поле `STA`.

#### `shared/periphery/wdt_bus.h` — сторожевой таймер шины

Отдельный блок `WDT_BUS_TypeDef` (в HAL-драйвере этого раздела **не реализован**, заголовок только подключается в `mik32_hal_wdt.h`):

| Регистр | Описание |
|---|---|
| `TIMEOUT` | Таймаут |
| `INT_CLEAR` | Очистка прерывания |
| `ENABLE` | Разрешение |

Битовые имена полей: `WDT_BUS_EEPROM_S = 2`, `WDT_BUS_SPIFI_S = 1`, `WDT_BUS_DOM3_S = 0` (сторожевой таймер для EEPROM, SPIFI и домена DOM3). Тактирование этого блока включаетсямакросом PCC `__HAL_PCC_WDT_BUS_CLK_ENABLE()` (см. раздел 5).

### 4.3. Константы, перечисления и структуры (полный список)

#### Константы (`mik32_hal_wdt.h`)

| Имя | Значение | Описание |
|---|---|---|
| `WDT_CLOCK32K_VALUE` | 32768 | Частота осцилляторов OSC32K или LSI32K |
| `WDT_CLOCK32M_VALUE` | 32000000 | Частота осцилляторов OSC32M или HSI32M |
| `WDT_MAX_VALUE_CLOCK32K` | 511875 | Максимально возможный интервал времени в миллисекундах при тактировании от OSC32K или LSI32K |
| `WDT_MAX_VALUE_CLOCK32M` | 524 | Максимально возможный интервал времени в миллисекундах при тактировании от OSC32M или HSI32M |
| `WDT_TIMEOUT_DEFAULT` | 10000 | Значение задержки по умолчанию (в коде драйвера не используется; фактически в `HAL_WDT_Init`/`Refresh`/`Start`/`Stop` timeout передаётся вызывающей стороной) |

#### Перечисление `HAL_WDT_Prescale` — делители входной частоты сторожевого таймера

| Имя | Значение | Делитель |
|---|---|---|
| `HAL_WDT_PRESCALE_1` | 0 | 1 |
| `HAL_WDT_PRESCALE_2` | 1 | 2 |
| `HAL_WDT_PRESCALE_4` | 2 | 4 |
| `HAL_WDT_PRESCALE_16` | 3 | 16 |
| `HAL_WDT_PRESCALE_64` | 4 | 64 |
| `HAL_WDT_PRESCALE_256` | 5 | 256 |
| `HAL_WDT_PRESCALE_1024` | 6 | 1024 |
| `HAL_WDT_PRESCALE_4096` | 7 | 4096 |

(в `mik32_hal_wdt.c` дублируется массивом `uint16_t WDT_prescale[] = {1, 2, 4, 16, 64, 256, 1024, 4096};`)

#### Перечисление `HAL_WDT_Clocks` — источники тактирования сторожевого таймера

| Имя | Значение | Описание |
|---|---|---|
| `HAL_WDT_OSC32M` | 0 (явное не указано) | Внешний 32 МГц |
| `HAL_WDT_HSI32M` | 1 (явное не указано) | Внутренний 32 МГц |
| `HAL_WDT_OSC32K` | 2 (явное не указано) | Внешний 32 кГц |
| `HAL_WDT_LSI32K` | 3 (явное не указано) | Внутренний 32 кГц |

#### Макросы

| Макрос | Описание |
|---|---|
| `__HAL_WDT_GET_FLAG(__HANDLE__, __FLAG__)` | «Проверить установлен ли указанный флаг SPI или нет» (формулировка в комментарии заголовка — по-видимому, неточная;макрос проверяет произвольный флаг). `__FLAG__` — одно из: `WDT_STA_ENABLED_M` (флаг активности таймера), `WDT_STA_LOADING_M` (флаг перезагрузки значения), `WDT_STA_RST_FLAG_M` (флаг генерации сброса сторожевым таймером; сбрасывается в 0 только при снятии и последующей подаче питания). Возврат: состояние флага (TRUE или FALSE) |
| `__HAL_WDT_SET_CLOCK(__WDT_CLOCK__)` | Задать источник тактирования сторожевого таймера: `PM->WDT_CLK_MUX = (__WDT_CLOCK__) & PM_WDT_CLK_MUX_M`. `__WDT_CLOCK__` — значение перечисления `HAL_WDT_Clocks` |

#### `WDT_InitTypeDef` — структура конфигурации WDT

| Поле | Тип | Описание |
|---|---|---|
| `Clock` | `HAL_WDT_Clocks` | Источник тактирования WDT |
| `ReloadMs` | `uint32_t` | Время до перезагрузки контроллера в миллисекундах. Значение не должно превышать 524 мс при тактировании от источника 32 МГц и 511875 мс при тактировании от источника 32 кГц |

#### `WDT_HandleTypeDef` — дескриптор WDT

| Поле | Тип | Описание |
|---|---|---|
| `Instance` | `WDT_TypeDef *` | Адрес регистров WDT |
| `Init` | `WDT_InitTypeDef` | Параметры WDT |

#### `WDT_ClockTypeDef` — возвращаемая структура для `HAL_WDT_MillisInClock`

| Поле | Тип | Описание |
|---|---|---|
| `tick` | `uint32_t` | Начальное значение таймера при запуске или перезапуске для отсчёта `Init.ReloadMs` миллисекунд |
| `divIndex` | `int` | Значение делителя частоты таймера для отсчёта `Init.ReloadMs` миллисекунд |

### 4.4. Функции

#### Вспомогательные функции записи (static, в секции `.ram_text`)

В `mik32_hal_wdt.c` определены две статические функции, выполняющие запись через встроенный ассемблер (помечены `__attribute__((noinline, section(".ram_text")))`):

```c
static void HAL_WDT_Write_Word_To_CON(WDT_HandleTypeDef *hwdt, uint32_t conValue);
static void HAL_WDT_Write_Byte_To_KEY(WDT_HandleTypeDef *hwdt, uint8_t key);
```

- **Запись в `CON`:** записывает байт разблокировки `0x1E` в регистр `KEY` (смещение 0x9C), затем слово `conValue` в регистр `CON` (смещение 0x84).
- **Запись в `KEY`:** записывает байт разблокировки `0x1E` в `KEY` (смещение 0x9C), затем байт `key` (запуск/остановка) туда же.
- **Комментарии в коде:** «Если позволить компилятору inlining, станет невозможно выделить функцию в отдельную секцию» и пояснение об обходе бага GCC (`internal compiler error ... riscv_print_operand_address`), из-за которого запись выполняется через инлайн-ассемблер, а не через C-указатель. Размещение в секции `.ram_text` необходимо, так как функция обращается крегистрам периферии во время выполнения (в том числе из прерываний/из ОЗУ — см. определение `RAM_ATTR` в разделе 6).

#### `void HAL_WDT_MspInit(WDT_HandleTypeDef *hwdt)`

Слабая (`weak`) функция. Инициализация WDT MSP: включает тактирование сторожевого таймера — `__HAL_PCC_WDT_CLK_ENABLE()` (шина APB_P). Возврат: void.

#### `WDT_ClockTypeDef HAL_WDT_MillisInClock(WDT_HandleTypeDef *hwdt)`

Расчёт начального значения отсчёта таймера, соответствующего времени до перезагрузки `Init.ReloadMs`.

- **Параметры:** `hwdt` — дескриптор WDT (используются `Init.Clock` и `Init.ReloadMs`).
- **Возврат:** структура `WDT_ClockTypeDef` с рассчитанным начальным значением `tick` и индексом делителя `divIndex`. Значение 0 в `tick` означает ошибку при расчёте.
- **Поведение (по коду):**
  1. Если источник — 32 МГц (`Init.Clock < HAL_WDT_OSC32K`, т.е. `HAL_WDT_OSC32M` или `HAL_WDT_HSI32M`), проверяется `ReloadMs <= WDT_MAX_VALUE_CLOCK32M` (524), тактовая частота берётся как 32000000; иначе (32 кГц) проверяется `ReloadMs <= WDT_MAX_VALUE_CLOCK32K` (511875), частота 32768.
  2. Перебираются делители `{1, 2, 4, 16, 64, 256, 1024, 4096}`; вычисляется `tick = ((wdtClock / prescale) * ReloadMs) / 1000`. Подходит первый делитель, при котором `tick` попадает в диапазон 1…4095.
  3. Возвращаемое значение `tick = 4095 - tick` (предзагрузка в инверсной форме).
  4. Если ни один делитель не подошёл (или превышен максимальный интервал), возвращается `{.tick = 0, .divIndex = 0}`.
- **Особенность:** функция определёна в `mik32_hal_wdt.c`, но её прототип **отсутствует** в `mik32_hal_wdt.h` (структура возврата при этом задокументирована в заголовке).

#### `HAL_StatusTypeDef HAL_WDT_Init(WDT_HandleTypeDef *hwdt, uint32_t timeout)`

Инициализировать WDT в соответствии с настройками в `WDT_HandleTypeDef`.

- **Параметры:** `hwdt` — дескриптор WDT; `timeout` — продолжительность тайм-аута (используется как бюджет итераций ожидания остановки таймера).
- **Возврат:** статус HAL: `HAL_ERROR` (неверный `Instance` или ошибка расчёта предзагрузки), `HAL_TIMEOUT` (таймер не остановился), `HAL_OK`.
- **Последовательность (по коду):**
  1. Проверка `hwdt->Instance != WDT` → `HAL_ERROR`.
  2. `HAL_WDT_MspInit(hwdt)` — включение тактирования.
  3. `HAL_WDT_Stop(hwdt, timeout)` — остановка таймера (при неудаче — `HAL_TIMEOUT`).
  4. `PM->WDT_CLK_MUX = hwdt->Init.Clock` — выбор источника тактирования (аналогичномакросу `__HAL_WDT_SET_CLOCK`, но без маски).
  5. `HAL_WDT_MillisInClock(hwdt)` — расчёт `tick`/`divIndex`; при `tick == 0` → `HAL_ERROR`.
  6. Запись в `CON`: `conValue = (divIndex << WDT_CON_PRESCALE_S) | WDT_CON_PRELOAD(tick)` через `HAL_WDT_Write_Word_To_CON`.

#### `HAL_StatusTypeDef HAL_WDT_Refresh(WDT_HandleTypeDef *hwdt, uint32_t timeout)` — «кормление» таймера

Перезагрузка значения сторожевого таймера (предотвращение сброса).

- **Параметры:** `timeout` — продолжительность тайм-аута (бюджет итераций ожидания).
- **Возврат:** `HAL_OK` — значение перезагружено (флаг `WDT_STA_LOADING` сброшен); `HAL_TIMEOUT` — флаг загрузки не сброшен за отведённое число итераций.
- **Поведение (по коду):** записывает байт `WDT_KEY_START` в регистр `KEY` (после автоматической разблокировки), затем в цикле опрашивает `STA & WDT_STA_LOADING_M` до сброса флага.

> Это основная функция «кормления» WDT: вызывается до того, как истечёт заданное время `ReloadMs`.

#### `HAL_StatusTypeDef HAL_WDT_Start(WDT_HandleTypeDef *hwdt, uint32_t timeout)`

Запустить таймер WDT.

- **Поведение (по коду):** записывает `WDT_KEY_START` в `KEY`; в цикле ждёт установки флага `WDT_STA_ENABLED`.
- **Возврат:** `HAL_OK` — таймер запущен; `HAL_TIMEOUT` — флаг активности не установлен за отведённое число итераций.

#### `HAL_StatusTypeDef HAL_WDT_Stop(WDT_HandleTypeDef *hwdt, uint32_t timeout)`

Остановить таймер.

- **Поведение (по коду):** записывает `WDT_KEY_STOP` в `KEY`; в цикле жёт сброса флага `WDT_STA_ENABLED`.
- **Возврат:** `HAL_OK` — таймер остановлен; `HAL_TIMEOUT` — флаг активности не сброшен за отведённое число итераций.

#### `void HAL_WDT_SetPrescale(WDT_HandleTypeDef *hwdt, HAL_WDT_Prescale prescale)`

Задать делитель частоты WDT: читает `CON`, заменяет поле `PRESCALE` (биты 12–14) на значение `prescale`, записывает результат через `HAL_WDT_Write_Word_To_CON` (с разблокировкой). Возврат: void.

#### `void HAL_WDT_SetPreload(WDT_HandleTypeDef *hwdt, HAL_WDT_Prescale preload)`

Задать начальное значение таймера при запуске или перезапуске: читает `CON`, заменяет поле `PRELOAD` (биты 0–11) на `preload`, записывает через `HAL_WDT_Write_Word_To_CON`.

> **Особенность:** параметр объявлен с типом `HAL_WDT_Prescale` (перечисление делителей), хотя по смыслу это 12-битное значение предзагрузки (0…4095). Тип параметра, по-видимому, выбран ошибочно.

### 4.5. Прерывания

Функции управления прерываниями WDT в HAL-модуле **отсутствуют**. Флаги состояния (`ENABLED`, `LOADING`, `RST_FLAG`) проверяютсямакросом `__HAL_WDT_GET_FLAG`. В `shared/periphery/epic.h` определены линии: `EPIC_LINE_WDT_S = 8` (сторожевой таймер), `EPIC_LINE_WDT_DOM3_S = 17`, `EPIC_LINE_WDT_SPIFI_S = 18`, `EPIC_LINE_WDT_EEPROM_S = 19` (шинные сторожевые таймеры). Флаг `WDT_STA_RST_FLAG_M` указывает, что ранее произошёл сброс сторожевым таймером; сбрасывается в 0 только при снятии и последующей подаче питания (комментарий заголовка).

---

## 5. Блок подстройки частоты PCC (mik32_hal_pcc)

### 5.1. Назначение

PCC (Power/Clock Control) — системный модуль управления тактированием микроконтроллера. Через него выполняются:

- **выбор и включение источников тактирования**: HSI32M (внутренний 32 МГц), OSC32M (внешний 32 МГц), LSI32K (внутренний 32 кГц), OSC32K (внешний 32 кГц); управление идёт через регистры блока Wake Up (`WU->CLOCKS_SYS`, `WU->CLOCKS_BU`);
- **назначение приоритетного (системного) источника тактирования** и режима автоматического переключения источника при пропадании сигнала — регистр `PM->AHB_CLK_MUX` (монитор частоты);
- **выбор опорного источника монитора частоты** (32-килогерцовый: LSI32K или OSC32K) — регистр `WU->CLOCKS_SYS` (поле `FORCE_32K_CLK`);
- **выбор источника тактирования RTC** (модуль RTC — `WU->CLOCKS_BU`, поле `RTC_CLK_MUX`) и **RTC в составе ядра** (`PM->CPU_RTC_CLK_MUX`);
- **делители частот шин** AHB, APB_M, APB_P — регистры `PM->DIV_AHB`, `PM->DIV_APB_M`, `PM->DIV_APB_P`;
- **поправочные коэффициенты (калибровка) HSI32M и LSI32K** — поля `ADJ_HSI32M` (`WU->CLOCKS_SYS`) и `ADJ_LSI32K` (`WU->CLOCKS_BU`);
- **включение/выключение тактирования периферии по шинам** AHB, APB_M, APB_P — записью масок в регистры `PM->CLK_AHB_SET/CLEAR`, `PM->CLK_APB_M_SET/CLEAR`, `PM->CLK_APB_P_SET/CLEAR`.

Драйвер оперирует частотами источников через константы `mik32_hal.h` (могут быть переопределены пользователя до подключения заголовка):

| Имя | Значение по умолчанию | Описание |
|---|---|---|
| `OSC_SYSTEM_VALUE` | 32000000 | Значение частоты основного внешнего источника (OSC32M) |
| `OSC_CLOCK_VALUE` | 32768 | Значение частоты часового внешнего источника (OSC32K) |
| `HSI_VALUE` | 32000000 | Значение частоты основного внутреннего источника (HSI32M) |
| `LSI_VALUE` | 32768 | Значение частоты часового внутреннего источника (LSI32K) |

Также задан `CLOCKSWITCH_TIMEOUT_VALUE = 500000` — «Стандартная задержка для ожидания детектирования источника тактирования, на который происходит переключение» (число итераций ожидания флага в мониторе частоты).

### 5.2. Перечисления (полный список)

#### `HAL_PCC_OscillatorTypeTypeDef` — источники тактирования

«Используется как маска для включения источников частоты и для назначения приоритетного источника тактирования системы в мониторе частоты.»

| Имя | Значение | Описание |
|---|---|---|
| `PCC_OSCILLATORTYPE_HSI32M` | `0b0001` | Внутренний источник тактирования 32 МГц |
| `PCC_OSCILLATORTYPE_OSC32M` | `0b0010` | Внешний источник тактирования 32 МГц |
| `PCC_OSCILLATORTYPE_LSI32K` | `0b0100` | Внутренний источник тактирования 32 кГц |
| `PCC_OSCILLATORTYPE_OSC32K` | `0b1000` | Внешний источник тактирования 32 кГц |
| `PCC_OSCILLATORTYPE_ALL` | `0b1111` | Все источники |

#### `HAL_PCC_ForceOscSysTypeDef` — принудительный выбор источника тактирования системы

«Используется для включения или отключения автоматического переключения источника тактирования системы.»

| Имя | Значение | Описание |
|---|---|---|
| `PCC_FORCE_OSC_SYS_UNFIXED` | 0 | Источник тактирования системы не выбирается принудительно |
| `PCC_FORCE_OSC_SYS_FIXED` | 1 | Источник тактирования системы выбирается принудительно |

#### `HAL_PCC_FreqMonitorSourceTypeDef` — опорный источник тактирования монитора частоты

| Имя | Значение | Описание |
|---|---|---|
| `PCC_FREQ_MONITOR_SOURCE_AUTO` | `0b00` | Опорный источник частоты монитора частоты выбирается автоматически |
| `PCC_FREQ_MONITOR_SOURCE_LSI32K` | `0b01` | Опорный источник частоты монитора частоты принудительно выбран как LSI32K |
| `PCC_FREQ_MONITOR_SOURCE_OSC32K` | `0b10` | Опорный источник частоты монитора частоты принудительно выбран как OSC32K |

#### `HAL_PCC_RTCClockSourceTypeDef` — источники тактирования RTC

| Имя | Значение | Описание |
|---|---|---|
| `PCC_RTC_CLOCK_SOURCE_AUTO` | `0b00` | Источник тактирования RTC выбирается автоматически. Если присутствуют оба тактовых сигнала 32K, то выбирается LSI32K |
| `PCC_RTC_CLOCK_SOURCE_LSI32K` | `0b01` | Приоритетный источник тактирования RTC — LSI32K |
| `PCC_RTC_CLOCK_SOURCE_OSC32K` | `0b10` | Приоритетный источник тактирования RTC — OSC32K |

#### `HAL_PCC_CPURTCClockSourceTypeDef` — источники тактирования RTC в составе ядра

| Имя | Значение | Описание |
|---|---|---|
| `PCC_CPU_RTC_CLOCK_SOURCE_OSC32K` | 0 | Источник тактирования RTC в составе ядра — OSC32K |
| `PCC_CPU_RTC_CLOCK_SOURCE_LSI32K` | 1 | Источник тактирования RTC в составе ядра — LSI32K |

### 5.3. Макросы включения/отключения тактирования периферии

#### Шина AHB (`PM->CLK_AHB_SET` / `PM->CLK_AHB_CLEAR`)

| Макрос включения | Макрос выключения | Назначение |
|---|---|---|
| `__HAL_PCC_CPU_CLK_ENABLE()` | `__HAL_PCC_CPU_CLK_DISABLE()` | Тактирование CPU |
| `__HAL_PCC_EEPROM_CLK_ENABLE()` | `__HAL_PCC_EEPROM_CLK_DISABLE()` | Тактирование EEPROM |
| `__HAL_PCC_RAM_CLK_ENABLE()` | `__HAL_PCC_RAM_CLK_DISABLE()` | Тактирование RAM (в комментарии к DISABLE-макросу опечатка: «Выключить тактирование SPIFI») |
| `__HAL_PCC_SPIFI_CLK_ENABLE()` | `__HAL_PCC_SPIFI_CLK_DISABLE()` | Тактирование SPIFI |
| `__HAL_PCC_TCB_CLK_ENABLE()` | `__HAL_PCC_TCB_CLK_DISABLE()` | Тактирование блока TCB |
| `__HAL_PCC_DMA_CLK_ENABLE()` | `__HAL_PCC_DMA_CLK_DISABLE()` | Тактирование DMA |
| `__HAL_PCC_CRYPTO_CLK_ENABLE()` | `__HAL_PCC_CRYPTO_CLK_DISABLE()` | Тактирование крипто-блока |
| `__HAL_PCC_CRC32_CLK_ENABLE()` | `__HAL_PCC_CRC32_CLK_DISABLE()` | Тактирование CRC |

#### Шина APB_M (`PM->CLK_APB_M_SET` / `PM->CLK_APB_M_CLEAR`)

| Макрос включения | Макрос выключения | Назначение |
|---|---|---|
| `__HAL_PCC_PM_CLK_ENABLE()` | `__HAL_PCC_PM_CLK_DISABLE()` | Power manager |
| `__HAL_PCC_EPIC_CLK_ENABLE()` | `__HAL_PCC_EPIC_CLK_DISABLE()` | Контроллер прерываний |
| `__HAL_PCC_TIMER32_0_CLK_ENABLE()` | `__HAL_PCC_TIMER32_0_CLK_DISABLE()` | TIMER32_0 |
| `__HAL_PCC_PAD_CONFIG_CLK_ENABLE()` | `__HAL_PCC_PAD_CONFIG_CLK_DISABLE()` | Контроллер выводов |
| `__HAL_PCC_WDT_BUS_CLK_ENABLE()` | `__HAL_PCC_WDT_BUS_CLK_DISABLE()` | Сторожевой таймер шины (см. `wdt_bus.h`, раздел 4.2) |
| `__HAL_PCC_OTP_CONTROLLER_CLK_ENABLE()` | `__HAL_PCC_OTP_CONTROLLER_CLK_DISABLE()` | OTP |
| `__HAL_PCC_PVD_CONTROL_CLK_ENABLE()` | `__HAL_PCC_PVD_CONTROL_CLK_DISABLE()` | Монитор напряжения |
| `__HAL_PCC_WU_CLK_ENABLE()` | `__HAL_PCC_WU_CLK_DISABLE()` | Wake up |
| `__HAL_PCC_RTC_CLK_ENABLE()` | `__HAL_PCC_RTC_CLK_DISABLE()` | RTC |

#### Шина APB_P (`PM->CLK_APB_P_SET` / `PM->CLK_APB_P_CLEAR`)

| Макрос включения | Макрос выключения | Назначение |
|---|---|---|
| `__HAL_PCC_WDT_CLK_ENABLE()` | `__HAL_PCC_WDT_CLK_DISABLE()` | Сторожевой таймер (используется в `HAL_WDT_MspInit`) |
| `__HAL_PCC_UART_0_CLK_ENABLE()` | `__HAL_PCC_UART_0_CLK_DISABLE()` | UART_0 |
| `__HAL_PCC_UART_1_CLK_ENABLE()` | `__HAL_PCC_UART_1_CLK_DISABLE()` | UART_1 |
| `__HAL_PCC_TIMER16_0_CLK_ENABLE()` | `__HAL_PCC_TIMER16_0_CLK_DISABLE()` | Timer16_0 |
| `__HAL_PCC_TIMER16_1_CLK_ENABLE()` | `__HAL_PCC_TIMER16_1_CLK_DISABLE()` | Timer16_1 |
| `__HAL_PCC_TIMER16_2_CLK_ENABLE()` | `__HAL_PCC_TIMER16_2_CLK_DISABLE()` | Timer16_2 |
| `__HAL_PCC_TIMER32_1_CLK_ENABLE()` | `__HAL_PCC_TIMER32_1_CLK_DISABLE()` | Timer32_1 |
| `__HAL_PCC_TIMER32_2_CLK_ENABLE()` | `__HAL_PCC_TIMER32_2_CLK_DISABLE()` | Timer32_2 |
| `__HAL_PCC_SPI_0_CLK_ENABLE()` | `__HAL_PCC_SPI_0_CLK_DISABLE()` | SPI_0 |
| `__HAL_PCC_SPI_1_CLK_ENABLE()` | `__HAL_PCC_SPI_1_CLK_DISABLE()` | SPI_1 |
| `__HAL_PCC_I2C_0_CLK_ENABLE()` | `__HAL_PCC_I2C_0_CLK_DISABLE()` | I2C_0 |
| `__HAL_PCC_I2C_1_CLK_ENABLE()` | `__HAL_PCC_I2C_1_CLK_DISABLE()` | I2C_1 |
| `__HAL_PCC_GPIO_0_CLK_ENABLE()` | `__HAL_PCC_GPIO_0_CLK_DISABLE()` | GPIO_0 |
| `__HAL_PCC_GPIO_1_CLK_ENABLE()` | `__HAL_PCC_GPIO_1_CLK_DISABLE()` | GPIO_1 |
| `__HAL_PCC_GPIO_2_CLK_ENABLE()` | `__HAL_PCC_GPIO_2_CLK_DISABLE()` | GPIO_2 |
| `__HAL_PCC_ANALOG_REGS_CLK_ENABLE()` | `__HAL_PCC_ANALOG_REGS_CLK_DISABLE()` | Аналоговые блоки (используется драйверами АЦП/ЦАП/TSENS) |
| `__HAL_PCC_GPIO_IRQ_CLK_ENABLE()` | `__HAL_PCC_GPIO_IRQ_CLK_DISABLE()` | Схема формирования прерываний GPIO |

### 5.4. Структуры

#### `PCC_InitTypeDef` — настройки тактирования и монитора частоты

| Поле | Тип | Описание |
|---|---|---|
| `OscillatorEnable` | `uint8_t` | Осциллятор, который должен быть включен. Параметр может быть маской из значений `HAL_PCC_OscillatorTypeTypeDef` |
| `FreqMon` | `PCC_FreqMonTypeDef` | Настройки монитора частоты |
| `AHBDivider` | `uint32_t` | Делитель частоты AHB (Min = 0, Max = 255) |
| `APBMDivider` | `uint32_t` | Делитель частоты APB_M (Min = 0, Max = 255) |
| `APBPDivider` | `uint32_t` | Делитель частоты APB_P (Min = 0, Max = 255) |
| `HSI32MCalibrationValue` | `uint8_t` | Поправочный коэффициент HSI32M (Min = 0, Max = 255) |
| `LSI32KCalibrationValue` | `uint8_t` | Поправочный коэффициент LSI32K (Min = 0, Max = 15) |
| `RTCClockSelection` | `HAL_PCC_RTCClockSourceTypeDef` | Источник тактирования RTC |
| `RTCClockCPUSelection` | `HAL_PCC_CPURTCClockSourceTypeDef` | Источник тактирования RTC в составе ядра |

#### `PCC_FreqMonTypeDef` — настройки монитора частоты

| Поле | Тип | Описание |
|---|---|---|
| `OscillatorSystem` | `uint8_t` | Источник тактирования системы. Одно из значений `HAL_PCC_OscillatorTypeTypeDef` |
| `ForceOscSys` | `HAL_PCC_ForceOscSysTypeDef` | Разрешение принудительного выбора источника тактирования системы |
| `Force32KClk` | `HAL_PCC_FreqMonitorSourceTypeDef` | Опорный источник монитора частоты |

#### `PCC_ConfigErrorsTypeDef` — состояние ошибок

«Используется только как возвращаемое значение функции `HAL_PCC_Config(PCC_InitTypeDef *PCC_Init)`.»

| Поле | Тип | Описание |
|---|---|---|
| `FreqMonRef` | `HAL_StatusTypeDef` | Ошибка функции `HAL_PCC_FreqMonRefSet(Force32KClk)` |
| `SetOscSystem` | `HAL_StatusTypeDef` | Ошибка функции `HAL_PCC_SetOscSystem(OscillatorSystem, ForceOscSys)` |
| `RTCClock` | `HAL_StatusTypeDef` | Ошибка функции `HAL_PCC_RTCClock(Oscillator)` |
| `CPURTCClock` | `HAL_StatusTypeDef` | Ошибка функции `HAL_PCC_CPURTCClock(Oscillator)` |

### 5.5. Функции

#### `void HAL_PCC_OscEnable(HAL_PCC_OscillatorTypeTypeDef Oscillator)`

Включить источник тактирования.

- **Параметры:** `Oscillator` — источник тактирования для включения (`PCC_OSCILLATORTYPE_HSI32M`, `PCC_OSCILLATORTYPE_OSC32M`, `PCC_OSCILLATORTYPE_LSI32K`, `PCC_OSCILLATORTYPE_OSC32K`).
- **Возврат:** void.
- **Поведение (по коду):** сброс бита включения в `WU->CLOCKS_SYS` (HSI32M, OSC32M) или `WU->CLOCKS_BU` (LSI32K, OSC32K) — инверсная логика: 0 означает включено.
- **Предупреждение из комментария:** «Аргумент функции не является маской» (нельзя передавать `PCC_OSCILLATORTYPE_ALL`). При недопустимом значении функция ничего не делает.

#### `void HAL_PCC_OscDisable(uint32_t Oscillator)`

Выключить источник тактирования.

- **Параметры:** `Oscillator` — источник тактирования для выключения (не маска).
- **Возврат:** void.
- **Поведение (по коду):** установка бита в `WU->CLOCKS_SYS` / `WU->CLOCKS_BU` (1 означает выключено). Предупреждение из комментария: «Аргумент функции не является маской».

#### `HAL_StatusTypeDef HAL_PCC_FreqMonRefSet(HAL_PCC_FreqMonitorSourceTypeDef Force32KClk)`

Выбрать опорный источник тактирования монитора частоты.

- **Параметры:** `Force32KClk` — `PCC_FREQ_MONITOR_SOURCE_AUTO` (снимается принуждение — запись в `WU->CLOCKS_SYS` без бита `FORCE_32K_CLK`), `PCC_FREQ_MONITOR_SOURCE_OSC32K` или `PCC_FREQ_MONITOR_SOURCE_LSI32K`.
- **Возврат:** `HAL_OK` (источник назначен или снят принуждение); `HAL_ERROR` (недопустимый параметр); `HAL_TIMEOUT` — «если выбранный источник не детектируется монитором частоты в течение #CLOCKSWITCH_TIMEOUT_VALUE итераций, то функция вернет ошибку HAL_TIMEOUT, а выбранный источник не будет назначен».
- **Поведение (по коду):** для OSC32K/LSI32K ожидает появления соответствующего флага в `PM->FREQ_STATUS` (`PM_FREQ_STATUS_OSC32K_M` / `PM_FREQ_STATUS_LSI32K_M`), затем записывает поле `FORCE_32K_CLK` регистра `WU->CLOCKS_SYS` и выполняет короткую задержку (100 итераций пустого цикла).

#### `HAL_StatusTypeDef HAL_PCC_SetOscSystem(uint32_t OscillatorSystem, HAL_PCC_ForceOscSysTypeDef ForceOscSys)`

Выбрать приоритетный источник тактирования системы.

- **Параметры:** `OscillatorSystem` — один из `PCC_OSCILLATORTYPE_*` (HSI32M, OSC32M, LSI32K, OSC32K); `ForceOscSys` — запрет автоматического переключения с выбранного источника (`PCC_FORCE_OSC_SYS_FIXED`) или его разрешение (`PCC_FORCE_OSC_SYS_UNFIXED`).
- **Возврат:** `HAL_OK`; `HAL_ERROR` (недопустимый источник); `HAL_TIMEOUT`.
- **Поведение (по коду):** ожидает флаг детектирования источника в `PM->FREQ_STATUS` (максимум `CLOCKSWITCH_TIMEOUT_VALUE` итераций), затем пишет `PM->AHB_CLK_MUX = sys_clk_m | (ForceOscSys << PM_AHB_FORCE_MUX_S)`.
- **Предупреждение из комментария:** при таймауте функция возвращает `HAL_TIMEOUT`, **но выбранный источник всё равно будет назначен приоритетным** (`PM->AHB_CLK_MUX = sys_clk_m | PM_AHB_FORCE_MUX_UNFIXED`), а разрешение автоматического переключения будет установлено как `PCC_FORCE_OSC_SYS_UNFIXED`.
- «Если ForceOscSys = #PCC_FORCE_OSC_SYS_FIXED, то источник тактирования системы не будет автоматически переключаться, при пропадании сигнала.»

#### `HAL_StatusTypeDef HAL_PCC_RTCClock(HAL_PCC_RTCClockSourceTypeDef Oscillator)`

Выбрать приоритетный источник тактирования RTC.

- **Параметры:** `Oscillator` — `PCC_RTC_CLOCK_SOURCE_AUTO` / `_LSI32K` / `_OSC32K`.
- **Возврат:** `HAL_OK`; `HAL_ERROR`; `HAL_TIMEOUT` — «если выбранный источник не детектируется монитором частоты в течение #CLOCKSWITCH_TIMEOUT_VALUE итераций ... При этом выбранный источник не будет назначен приоритетным».
- **Поведение (по коду):** для AUTO — сброс поля `RTC_CLK_MUX` в `WU->CLOCKS_BU` и возврат `HAL_OK`; иначе ожидание флага в `PM->FREQ_STATUS`, запись `WU->CLOCKS_BU.RTC_CLK_MUX`, затем импульс сброса RTC: `WU->RTC_CONTROL = WU_RTC_CONTROL_RESET_SET_M; WU->RTC_CONTROL = WU_RTC_CONTROL_RESET_CLEAR_M;` и короткая задержка.

#### `HAL_StatusTypeDef HAL_PCC_CPURTCClock(HAL_PCC_CPURTCClockSourceTypeDef Oscillator)`

Выбрать источник тактирования RTC в составе ядра.

- **Параметры:** `Oscillator` — `PCC_CPU_RTC_CLOCK_SOURCE_OSC32K` или `PCC_CPU_RTC_CLOCK_SOURCE_LSI32K` (режим AUTO для этого источника не предусмотрен).
- **Возврат:** `HAL_OK`; `HAL_ERROR`; `HAL_TIMEOUT` — «При этом выбранный источник не будет выбран».
- **Поведение (по коду):** ожидание флага в `PM->FREQ_STATUS`, запись `PM->CPU_RTC_CLK_MUX`, короткая задержка.

#### `void HAL_PCC_DividerAHB(uint32_t DividerAHB)`

Задать делитель шины AHB.

- **Параметры:** `DividerAHB` — 32-битный делитель.
- **Возврат:** void.
- **Формула (из комментария):** частота шины AHB = `F_sys_clk / (DividerAHB + 1)`. Запись в `PM->DIV_AHB`.

#### `void HAL_PCC_DividerAPB_M(uint32_t DividerAPB_M)`

Задать делитель шины APB_M. Частота шины APB_M = `F_AHB / (DividerAPB_M + 1)` (комментарий). Запись в `PM->DIV_APB_M`. Возврат: void.

#### `void HAL_PCC_DividerAPB_P(uint32_t DividerAPB_P)`

Задать делитель шины APB_P. Частота шины APB_P = `F_AHB / (DividerAPB_P + 1)` (комментарий; в комментарии формулы допущена опечатка — указано «частота шины APB_M»). Запись в `PM->DIV_APB_P`. Возврат: void.

> **Замечание:** в структуре `PCC_InitTypeDef` для делителей указаны диапазоны 0…255, однако функции-делители принимают 32-битные значения без проверки.

#### `PCC_ConfigErrorsTypeDef HAL_PCC_Config(PCC_InitTypeDef *PCC_Init)`

Настроить тактирование и монитор частоты в соответствии с настройками в `PCC_Init`.

- **Параметры:** `PCC_Init` — структура с настройками.
- **Возврат:** структура `PCC_ConfigErrorsTypeDef` с состояниями отдельных этапов (каждое поле — `HAL_OK` или код ошибки).
- **Последовательность (по коду):**
  1. «Включить все источники тактирования»: сброс бит включения OSC32M/HSI32M в `WU->CLOCKS_SYS` и OSC32K/LSI32K в `WU->CLOCKS_BU`.
  2. Запись поправочных коэффициентов: `ADJ_HSI32M` ← `HSI32MCalibrationValue`, `ADJ_LSI32K` ← `LSI32KCalibrationValue`.
  3. `HAL_PCC_FreqMonRefSet(FreqMon.Force32KClk)` — опорный источник монитора частоты.
  4. `HAL_PCC_SetOscSystem(FreqMon.OscillatorSystem, FreqMon.ForceOscSys)` — системный источник.
  5. Делители: `HAL_PCC_DividerAHB(AHBDivider)`, `HAL_PCC_DividerAPB_M(APBMDivider)`, `HAL_PCC_DividerAPB_P(APBPDivider)`.
  6. `HAL_PCC_RTCClock(RTCClockSelection)` — источник RTC.
  7. `HAL_PCC_CPURTCClock(RTCClockCPUSelection)` — источник RTC ядра.
  8. «Отключение неиспользуемых источников тактирования»: каждый осциллятор, не указанный в маске `OscillatorEnable`, выключается.
- **Предупреждение из комментария:** при ненаблюдении переключения источника за `CLOCKSWITCH_TIMEOUT_VALUE` итераций соответствующий этап вернёт `HAL_TIMEOUT` и источник не будет применён; для системного источника — с той же оговоркой, что и в `HAL_PCC_SetOscSystem` (источник становится приоритетным с `PCC_FORCE_OSC_SYS_UNFIXED`).

> **Особенность:** функция не проверяет совпадение `OscillatorEnable` с фактической доступностью осцилляторов и не валидирует поля структуры (например, диапазоны делителей и калибровочных полей).

#### `uint32_t HAL_PCC_GetSysClockFreq()`

Получить частоту приоритетного системного источника тактирования в Гц.

- **Возврат:** частота приоритетного системного источника в Гц (`OSC_SYSTEM_VALUE`, `OSC_CLOCK_VALUE`, `HSI_VALUE` или `LSI_VALUE` в зависимости от значения `PM->AHB_CLK_MUX & PM_AHB_CLK_MUX_M`).
- **Предупреждение из комментария:** «Система может тактироваться не от приоритетного источника. Например, если источник не был назначен принудительно и сигнал от источника отсутствует. В таком случае автоматически выбирается источник в соответствии со следующим приоритетом: OSC32M, HSI32M, OSC32K, LSI32K.»
- Используется драйвером TSENS для расчёта делителя.

### 5.6. Прерывания

В HAL-модуле PCC функции управления прерываниями не реализованы. В `shared/periphery/epic.h` определена линия монитора частоты `EPIC_LINE_FREQ_MON_S = 21`; её настройка в этом модуле не выполняется.

---

## 6. Базовые функции HAL (mik32_hal.h / mik32_hal.c)

### 6.1. Константы и атрибуты заголовка `mik32_hal.h`

| Имя | Значение | Описание |
|---|---|---|
| `RAM_ATTR` | `__attribute__((section(".ram_text")))` | Размещение функции в секции ОЗУ (для кода, работающего с периферией/прерываниями) |
| `INT_ATTR` | `__attribute__((noinline, interrupt, section(".trap_text")))` | Атрибут функции-обработчика прерывания |
| `OSC_SYSTEM_VALUE` | 32000000 (если не определено ранее) | Значение частоты основного внешнего источника по умолчанию |
| `OSC_CLOCK_VALUE` | 32768 (если не определено ранее) | Значение частоты часового внешнего источника по умолчанию |
| `HSI_VALUE` | 32000000 (если не определено ранее) | Значение частоты основного внутреннего источника по умолчанию |
| `LSI_VALUE` | 32768 (если не определено ранее) | Значение частоты часового внутреннего источника по умолчанию |

> Частоты источников могут быть переопределены пользователем (`#ifndef`), например под фактические значения кварцевых резонаторов.

### 6.2. Функции

#### `void HAL_MspInit()`

Слабая (`weak`) функция инициализации системы. По коду включает тактирование:
- контроллера выводов: `__HAL_PCC_PAD_CONFIG_CLK_ENABLE()`;
- контроллера прерываний: `__HAL_PCC_EPIC_CLK_ENABLE()`.

#### `HAL_StatusTypeDef HAL_Init()`

Общая инициализация HAL. По коду вызывает `HAL_MspInit()` и возвращает `HAL_OK`.

#### `void HAL_ProgramDelayMs(uint32_t time_ms)`

Функция программной задержки в миллисекундах.

- **Параметры:** `time_ms` — время в миллисекундах. Максимальное значение — 0xFFFFFFFF.
- **Возврат:** void.
- **Особенности:**
  - размещена в секции `.ram_text` (`RAM_ATTR`);
  - задержка основана на **вложенном цикле, расходующем такты ядра**: число итераций внутреннего цикла вычисляется из текущей частоты шины AHB: `del = 10695 * (HAL_PCC_GetSysClockFreq() / (PM->DIV_AHB + 1) / 1000UL) / 32000`, после чего выполняется вложенный цикл `addi t0, t0, -1 / bne` (по 1 такту на итерацию) — во внешнем цикле `time_ms` итераций;
  - задержка **блокирующая** (busy-wait), не зависит от прерываний и таймеров; точность определяется коэффициентом 10695/32000, заложенным в коде (среди закомментированных альтернативных коэффициентов — 1777/16000 и 3555/2).

#### `void HAL_ProgramDelayUs(uint32_t time_us)`

Функция программной задержки в микросекундах.

- **Параметры:** `time_us` — время (в комментарии к параметру опечатка: «время в миллисекундах»; максимальное значение — 0xFFFFFFFF).
- **Возврат:** void.
- **Особенности:**
  - размещена в секции `.ram_text` (`RAM_ATTR`);
  - коэффициент внутреннего цикла: `del = 10 * (HAL_PCC_GetSysClockFreq() / (PM->DIV_AHB + 1) / 1000UL) / 32000`;
  - комментарий в коде: «Чем меньше частота AHB, тем больше будет погрешность задержки».

#### `uint32_t HAL_Micros()` и `uint32_t HAL_Millis()`

«Переопределяемые функции времени». Слабые (`weak`) реализации возвращают 0. Предназначены для переопределения пользователем (например, на базе таймера).

#### `void HAL_DelayMs(uint32_t time_ms)` / `void HAL_DelayUs(uint32_t time_us)`

Слабые (`weak`) функции задержки; по умолчаниюделегируют вызову `HAL_ProgramDelayMs(time_ms)` / `HAL_ProgramDelayUs(time_us)` соответственно. Могут быть переопределены пользователем (например, на базе системного таймера).

---

## 7. Особенности и ограничения (только по коду и комментариям)

### АЦП

1. **MIK32V0 и MIK32V2**: в коде АЦП есть ветвления `#ifdef MIK32V0 / #else // MIK32V2`. Для MIK32V2 любая запись в `ADC_CONFIG` должна одновременно перезаписывать поле времени выборки (сдвиг `>> 1` и маска `ADC_CONFIG_SAH_TIME_WRITE_M`) — из-за перекрывающихся полей `SAH_TIME_READ` (биты 9–14) и `SAH_TIME_WRITE` (биты 8–13). Все функции (`HAL_ADC_ChannelSet`, `HAL_ADC_Enable`, `HAL_ADC_ResetEnable/Disable`, `HAL_ADC_Init`) и макрос `ADC_SEL_CHANNEL` для MIK32V2 реализованы с учётом этого.
2. **Переключение каналов**: `HAL_ADC_Init` выполняет «запуск одиночного измерения для переключения на выбранный канал» с ожиданием флага `ADC_VALID`; макрос `HAL_ADC_SINGLE_AND_SET_CH` позволяет выбрать новый канал и запустить однократное преобразование одной операцией.
3. `HAL_ADC_WaitValid` — бесконечное ожидание без таймаута.
4. `HAL_ADC_ICLBSet` реализована в `.c`, но не объявлена в заголовке.
5. В `HAL_ADC_MspInit` при невыбранном внешнем ADC_REF в порт GPIO_1 с аналоговой функцией конфигурируется вывод с номером 0 (поле `Pin` структуры инициализировано нулём, а вызов `HAL_GPIO_Init` выполняется в любом случае).
6. Комментарий к `HAL_ADC_ContinuousEnable` в заголовке ошибочно повторяет текст `HAL_ADC_ContinuousDisable` («Выключить непрерывное измерение АЦП»).
7. Комментарий к `HAL_ADC_ChannelSet` обещает перевод вывода в аналоговую функцию, но это делает `HAL_ADC_MspInit`.
8. `HAL_ADC_SAH_TIMESet` работает с `ANALOG_REG->ADC_CONFIG`, а не с `hadc->Instance->ADC_CONFIG`.
9. Прерываний АЦП в HAL нет — только опрос `ADC_VALID`; линия `EPIC_LINE_ADC_S = 29` определена в `epic.h`.

### ЦАП

1. Результат 12 бит (0…4095); `HAL_DAC_SetValue` обнуляет старшие 4 бита аргумента.
2. `HAL_DAC_Init` не выполняет «первичного измерения» и не трогает регистр `REFV_CONFIG`; настройка калибруемого ИОН — отдельными функциями `HAL_DAC_CLBEnable/VCLBSet/ICLBSet` (общий для АЦП и ЦАП регистр `REFV_CONFIG`).
3. Комментарий к `HAL_DAC_Enable` в заголовке начинается как «Function: HAL_ADC_Enable» (копипаст).
4. В комментариях к макросам `DAC0_PORT_1_12` / `DAC1_PORT_1_13` опечатки в именах каналов («DAC1 - PORT_1_12», «DAC2 - PORT_1_13»).
5. Как и в АЦП, `HAL_DAC_MspInit` при невыбранном внешнем DAC_REF вызывает `HAL_GPIO_Init` с `Pin = 0`.
6. Прерываний ЦАП в HAL нет; линии `EPIC_LINE_DAC0_S = 30`, `EPIC_LINE_DAC1_S = 31` определены в `epic.h`.
7. Функция включения (`HAL_DAC_Enable`) как и у АЦП оставляет бит сброса Rn установленным (в `HAL_DAC_Enable` явно вызывается `HAL_DAC_ResetEnable`).

### Датчик температуры

1. Модуль доступен **только для MIK32V2** (`#ifndef MIK32V0`).
2. Частота термосенсора ограничена 100 кГц; рекомендуемая частота — `TSENS_OPTIMAL_FREQUENCY` (40000 Гц), но в коде драйвера она не используется для подбора делителя.
3. Функции порогов принимают сырое значение 225…603; температуры в градусах — диапазон -40…125 °C (по комментариям); результат возвращается в сотых долях градуса (`TSENS_VALUE_TO_CELSIUS`).
4. `HAL_TSENS_ClockDivider` для источников 32 кГц не проверяет верхний предел частоты; для SYS_CLK/HCLK в коде оставлены примечания «надо проверить какой источник и входимость в диапазон».
5. `HAL_TSENS_SingleStart` с `timeout = 0` ждёт флаг EOC бесконечно; с ненулевым `timeout` — опрос с декрементом счётчика итераций (таймаут в итерациях, а не во времени).
6. `HAL_TSENS_ContinuousStart_IT` / `SingleStart_IT` включают **все три** прерывания датчика и очищают все флаги; настройка контроллера прерываний EPIC (линия `EPIC_LINE_TSENS_S = 28`) в модуль не входит.
7. `HAL_TSENS_ClockSource`/`ClockDivider`/`Clock` возвращают `HAL_ERROR` при некорректных параметрах.

### Сторожевой таймер

1. **Ключи записи**: любая запись в `KEY` и `CON` требует предварительной записи байта `0x1E` (`WDT_KEY_UNLOCK`) в регистр `KEY` — это выполняется автоматически внутри `HAL_WDT_Write_Word_To_CON` и `HAL_WDT_Write_Byte_To_KEY`.
2. **«Кормление» таймера** — `HAL_WDT_Refresh` (запись `WDT_KEY_START` в `KEY` с ожиданием сброса флага `LOADING`).
3. Функции записи в регистры WDT — статические, размещены в `.ram_text` с `noinline`; в комментариях указан обход бага GCC (`internal compiler error ... riscv_print_operand_address`) и ограничение на inlining.
4. Флаг `WDT_STA_RST_FLAG_M` («флаг генерации сброса сторожевым таймером») сбрасывается в 0 только при снятии и последующей подаче питания — его можно использовать для определения причины предыдущего сброса.
5. Максимальные интервалы: 524 мс (32 МГц) и 511875 мс (32 кГц); расчёт предзагрузки `HAL_WDT_MillisInClock` возвращает `tick = 0` при ошибке.
6. `HAL_WDT_MillisInClock` не объявлена в заголовке; `HAL_WDT_SetPreload` принимает параметр типа `HAL_WDT_Prescale` (вероятно, ошибка типизации — ожидается 12-битное значение предзагрузки).
7. `HAL_WDT_Init` возвращает `HAL_ERROR`, если `Instance != WDT`; параметр `timeout` используется как бюджет итераций для операций Stop/Refresh/Start.
8. `wdt_bus.h` (сторожевой таймер шины: TIMEOUT/INT_CLEAR/ENABLE; биты EEPROM/SPIFI/DOM3) подключается к `mik32_hal_wdt.h`, но драйвера для него в разделе нет; тактирование блока включаетсямакросом `__HAL_PCC_WDT_BUS_CLK_ENABLE()`.
9. Прерываний WDT в HAL нет; линии EPIC: 8 (WDT), 17 (WDT_DOM3), 18 (WDT_SPIFI), 19 (WDT_EEPROM).
10. `WDT_TIMEOUT_DEFAULT = 10000` в коде драйвера не используется.

### PCC

1. `HAL_PCC_OscEnable` / `HAL_PCC_OscDisable` — аргумент **не маска** (предупреждение в комментариях).
2. Инверсная логика бит включения осцилляторов: 0 — включён, 1 — выключён (видно по коду `&= ~(1 << ...)` / `|= (1 << ...)`).
3. Функции выбора источников (`FreqMonRefSet`, `SetOscSystem`, `RTCClock`, `CPURTCClock`)/wait-ом на детектирование источника монитором частоты с ограничением `CLOCKSWITCH_TIMEOUT_VALUE = 500000` итераций; после успешной записи выполняется пустой цикл на 100 итераций (задержка стабилизации).
4. При таймауте `HAL_PCC_SetOscSystem` источник всё равно становится приоритетным, но с разрешённым автоматическим переключением (`PCC_FORCE_OSC_SYS_UNFIXED`); `HAL_PCC_FreqMonRefSet`/`HAL_PCC_RTCClock`/`HAL_PCC_CPURTCClock` при таймауте источник не применяют.
5. `HAL_PCC_GetSysClockFreq` возвращает частоту **приоритетного** источника; фактический источник может отличаться (автоматический приоритет: OSC32M, HSI32M, OSC32K, LSI32K — предупреждение в комментарии).
6. `HAL_PCC_Config` сначала включает все четыре осциллятора и настраивает всё, а в конце отключает неиспользуемые согласно маске `OscillatorEnable`; значения полей структуры не валидируются (диапазоны 0…255/0…15 указаны только в комментариях).
7. Делители шин записываются без проверки диапазона; формулы: AHB = F_sys/(DIV+1), APB_M/APB_P = F_AHB/(DIV+1).
8. Значения частот источников (`OSC_SYSTEM_VALUE`, `OSC_CLOCK_VALUE`, `HSI_VALUE`, `LSI_VALUE`) берутся из `mik32_hal.h` и могут быть переопределены пользователем до включения заголовка.
9. Комментарий к `__HAL_PCC_RAM_CLK_DISABLE()` ошибочно ссылается на SPIFI; в комментарии `HAL_PCC_DividerAPB_P` формула подписана как «частота шины APB_M».

### Базовые функции HAL

1. `HAL_Init` выполняет только `HAL_MspInit` (включение тактирования PAD_CONFIG и EPIC) и возвращает `HAL_OK`.
2. `HAL_ProgramDelayMs/Us` — блокирующие задержки на вложенных циклах ассемблера, размещены в `.ram_text`; длительность итерации вычисляется из текущей частоты AHB (`HAL_PCC_GetSysClockFreq() / (PM->DIV_AHB + 1)`), поэтому при изменении частоты уже рассчитанная задержка в цикле не пересчитывается (частота читается один раз при входе в функцию).
3. Комментарий к `HAL_ProgramDelayUs` предупреждает: «Чем меньше частота AHB, тем больше будет погрешность задержки».
4. `HAL_Millis` / `HAL_Micros` — слабые функции-заглушки (возвращают 0), «переопределяемые функции времени»; `HAL_DelayMs` / `HAL_DelayUs` по умолчаниюделегируют программные задержки.
5. Точность программных задержек зависит от частоты ядра и числа тактов на итерацию цикла; в коде видны закомментированные варианты калибровочных коэффициентов (1777/16000 и др.) — итоговый коэффициент для миллисекунд 10695/32000, для микросекунд 10/32000.
