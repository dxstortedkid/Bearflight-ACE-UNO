# Таймеры Timer16, Timer32 и RTC

Документ описывает модули HAL фреймворка **framework-mik32v2-sdk v0.3.0** для микроконтроллеров МИК32V2 (К1948ВК018, АО «Микрон»):

| Модуль | Заголовочный файл | Файл реализации | Регистры (shared) |
|---|---|---|---|
| Timer16 | `mik32_hal_timer16.h` | `mik32_hal_timer16.c` | `periphery/timer16.h` |
| Timer32 | `mik32_hal_timer32.h` | `mik32_hal_timer32.c` | `periphery/timer32.h` |
| RTC | `mik32_hal_rtc.h` | `mik32_hal_rtc.c` | `periphery/rtc.h` |

---

## 1. Timer16 (модуль mik32_hal_timer16)

### 1.1. Назначение

Timer16 — 16-битный таймер. В микроконтроллере доступны **три экземпляра**: `TIMER16_0`, `TIMER16_1`, `TIMER16_2` (базовые адреса `0x00081C00`, `0x00082000`, `0x00082400`; линии прерываний EPIC с индексами 9, 10, 11 — маски `HAL_EPIC_TIMER16_0_MASK` … `HAL_EPIC_TIMER16_2_MASK`, макросы проверки `EPIC_CHECK_TIMER16_0()` … `EPIC_CHECK_TIMER16_2()`).

Возможности, реализуемые кодом модуля:

- счётчик с внутренним или внешним тактом (внешний сигнал подаётся на вывод Input1);
- предделитель частоты 1…128;
- **сравнение**: регистр CMP, флаг совпадения `CMPM` (значение счётчика CNT равно значению CMP);
- **генерация волновой формы (ШИМ)** на выводе Output с выбором полярности; непрерывный, одноимпульсный и однократный режимы запуска;
- **режим энкодера** (входы Input1 и Input2, определение направления счёта, прерывания UP/DOWN);
- триггерный запуск счётчика: программный либо по активному фронту на триггерном входе (выводы GPIO или внутренние источники: термосенсор, окончание преобразования АЦП, прерывание RTC, будильник);
- функция time-out (в том числе режим низкого энергопотребления);
- цифровые фильтры для внешнего тактового сигнала и триггера;
- режим автозагрузки (preload) регистров ARR и CMP;
- функции системного времени (`HAL_Time_TIM16_*`: микро/миллисекунды, задержки).

Режима **захвата** (input capture) в коде модуля Timer16 нет — доступны только сравнение (CMP) и генерация волновой формы.

Аппаратные регистры (`TIMER16_TypeDef`, `shared/periphery/timer16.h`): `ISR` (0x00, флаги прерываний), `ICR` (0x04, сброс флагов), `IER` (0x08, разрешение прерываний), `CFGR` (0x0C, конфигурация), `CR` (0x10, управление), `CMP` (0x14, значение сравнения), `ARR` (0x18, значение автозагрузки), `CNT` (0x1C, значение счётчика).

### 1.2. Конфигурация: структуры

#### `Timer16_ClockConfigTypeDef` — настройки тактирования

| Поле | Тип | Назначение |
|---|---|---|
| `Source` | `uint8_t` | Источник тактирования (значения `HAL_Timer16_SourceTypeDef`) |
| `Prescaler` | `uint8_t` | Делитель частоты (значения `HAL_Timer16_PrescalerTypeDef`) |

#### `Timer16_WaveformConfigTypeDef` — настройки генерации волновой формы

| Поле | Тип | Назначение |
|---|---|---|
| `Enable` | `HAL_Timer16_WaveformGenTypeDef` | Включить или выключить генерацию волновой формы |
| `Polarity` | `HAL_Timer16_WaveformPolarityTypeDef` | Полярность выходного сигнала |

#### `Timer16_TriggerConfigTypeDef` — настройки триггера

| Поле | Тип | Назначение |
|---|---|---|
| `Source` | `uint8_t` | Источник триггера (значения `HAL_Timer16_TriggerTypeDef`) |
| `ActiveEdge` | `uint8_t` | Активный фронт триггера (значения `HAL_Timer16_Trigger_ActiveEdgeTypeDef`) |
| `TimeOut` | `uint8_t` | Функция тайм-аут (значения `HAL_Timer16_TimeoutTypeDef`) |

#### `Timer16_FilterConfigTypeDef` — настройки фильтров

| Поле | Тип | Назначение |
|---|---|---|
| `ExternalClock` | `uint8_t` | Фильтр для внешнего тактового генератора (значения `HAL_Timer16_FilterTypeDef`) |
| `Trigger` | `uint8_t` | Фильтр для триггера (значения `HAL_Timer16_FilterTypeDef`) |

#### `Timer16_HandleTypeDef` — основные настройки Timer16

| Поле | Тип | Назначение |
|---|---|---|
| `Instance` | `TIMER16_TypeDef *` | Базовый адрес регистров Timer16: `TIMER16_0`, `TIMER16_1`, `TIMER16_2` |
| `Clock` | `Timer16_ClockConfigTypeDef` | Настройки тактирования |
| `CountMode` | `uint8_t` | Источник синхронизации счётчика (`HAL_Timer16_CountModeTypeDef`) |
| `ActiveEdge` | `uint8_t` | Активный фронт (`HAL_Timer16_ActiveEdgeTypeDef`) |
| `Preload` | `uint8_t` | Режим записи в ARR и CMP (`HAL_Timer16_PreloadTypeDef`) |
| `Trigger` | `Timer16_TriggerConfigTypeDef` | Настройки триггера |
| `Filter` | `Timer16_FilterConfigTypeDef` | Настройки фильтра |
| `Waveform` | `Timer16_WaveformConfigTypeDef` | Настройки генерации волновой формы |
| `EncoderMode` | `uint8_t` | Включить или выключить режим энкодера (`HAL_Timer16_EncoderTypeDef`) |

### 1.3. Таблицы enum и #define (полные)

#### Флаги прерываний (`TIMER16_FLAG_*`, соответствуют битам регистра `ISR`)

| Макрос | Значение (бит ISR) | Назначение |
|---|---|---|
| `TIMER16_FLAG_DOWN` | `TIMER16_ISR_DOWN_M` (бит 6) | Флаг изменения направления счетчика с вверх на вниз |
| `TIMER16_FLAG_UP` | `TIMER16_ISR_UP_M` (бит 5) | Флаг изменения направления счетчика с вниз на вверх |
| `TIMER16_FLAG_ARROK` | `TIMER16_ISR_ARROK_M` (бит 4) | Флаг обновления регистра автозагрузки |
| `TIMER16_FLAG_CMPOK` | `TIMER16_ISR_CMPOK_M` (бит 3) | Флаг обновления регистра сравнения |
| `TIMER16_FLAG_EXTTRIG` | `TIMER16_ISR_EXTTRIG_M` (бит 2) | Флаг события фронта внешнего триггера |
| `TIMER16_FLAG_ARRM` | `TIMER16_ISR_ARRM_M` (бит 1) | Флаг соответствия значения счетчика со значением автозагрузки |
| `TIMER16_FLAG_CMPM` | `TIMER16_ISR_CMPM_M` (бит 0) | Флаг совпадения значения счетчика со значением сравнения |

Биты регистра разрешения `IER` (см. `shared/periphery/timer16.h`): `CMPMIE` (бит 0), `ARRMIE` (1), `EXTTRIGIE` (2), `CMPOKIE` (3), `ARROKIE` (4), `UPIE` (5), `DOWNIE` (6). Биты регистра сброса `ICR`: `CMPMCF` (0), `ARRMCF` (1), `EXTTRIGCF` (2), `CMPOKCF` (3), `ARROKCF` (4), `UPCF` (5), `DOWNCF` (6).

#### `HAL_Timer16_SourceTypeDef` — источник тактирования

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_SOURCE_INTERNAL_SYSTEM` | `0x0` | Тактирование от системной частоты (sys_clk) |
| `TIMER16_SOURCE_INTERNAL_AHB` | `0x1` | Тактирование от частоты шины AHB |
| `TIMER16_SOURCE_INTERNAL_OSC32M` | `0x2` | Тактирование от частоты внешнего осциллятора OSC32M |
| `TIMER16_SOURCE_INTERNAL_HSI32M` | `0x3` | Тактирование от частоты встроенного осциллятора HSI32M |
| `TIMER16_SOURCE_INTERNAL_OSC32K` | `0x4` | Тактирование от частоты внешнего осциллятора OSC32K |
| `TIMER16_SOURCE_INTERNAL_LSI32K` | `0x5` | Тактирование от частоты встроенного осциллятора LSI32K |
| `TIMER16_SOURCE_EXTERNAL_INPUT1` | `0x6` | Тактирование от внешнего вывода Input1 |

#### `HAL_Timer16_PrescalerTypeDef` — делитель частоты

| Значение | Код | Деление |
|---|---|---|
| `TIMER16_PRESCALER_1` | `0b000` | 1 |
| `TIMER16_PRESCALER_2` | `0b001` | 2 |
| `TIMER16_PRESCALER_4` | `0b010` | 4 |
| `TIMER16_PRESCALER_8` | `0b011` | 8 |
| `TIMER16_PRESCALER_16` | `0b100` | 16 |
| `TIMER16_PRESCALER_32` | `0b101` | 32 |
| `TIMER16_PRESCALER_64` | `0b110` | 64 |
| `TIMER16_PRESCALER_128` | `0b111` | 128 |

#### `HAL_Timer16_CountModeTypeDef` — источник тактового сигнала для синхронизации счетчика

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_COUNTMODE_INTERNAL` | 0 | Счетчик увеличивается после каждого внутреннего тактового импульса |
| `TIMER16_COUNTMODE_EXTERNAL` | 1 | Счетчик увеличивается после каждого действительного тактового импульса на внешнем выводе input1 |

#### `HAL_Timer16_ActiveEdgeTypeDef` — полярность синхронизации (активный фронт при тактировании от внешнего источника)

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_ACTIVEEDGE_RISING` | `0b00` | Нарастающий фронт является активным фронтом, используемым для подсчета |
| `TIMER16_ACTIVEEDGE_FOLLING` | `0b01` | Спадающий фронт является активным фронтом, используемым для подсчета |
| `TIMER16_ACTIVEEDGE_BOTH` | `0b10` | Оба фронта являются активными фронтами |

#### `HAL_Timer16_TriggerTypeDef` — источник триггера

Обратите внимание: коды `0b000`…`0b011` определены отдельно для каждого из трёх таймеров (значение поля TRIGSEL интерпретируется по привязке к конкретному таймеру); коды `0b100`…`0b111` — общие внутренние источники.

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_TRIGGER_TIM0_GPIO0_7` | `0b000` | GPIO0_7 источник триггера для Timer16_0 |
| `TIMER16_TRIGGER_TIM0_GPIO0_4` | `0b001` | GPIO0_4 источник триггера для Timer16_0 |
| `TIMER16_TRIGGER_TIM0_GPIO0_15` | `0b010` | GPIO0_15 источник триггера для Timer16_0 |
| `TIMER16_TRIGGER_TIM0_GPIO0_14` | `0b011` | GPIO0_14 источник триггера для Timer16_0 |
| `TIMER16_TRIGGER_TIM1_GPIO1_9` | `0b000` | GPIO1_9 источник триггера для Timer16_1 |
| `TIMER16_TRIGGER_TIM1_GPIO1_8` | `0b001` | GPIO1_8 источник триггера для Timer16_1 |
| `TIMER16_TRIGGER_TIM1_GPIO1_7` | `0b010` | GPIO1_7 источник триггера для Timer16_1 |
| `TIMER16_TRIGGER_TIM1_GPIO1_6` | `0b011` | GPIO1_6 источник триггера для Timer16_1 |
| `TIMER16_TRIGGER_TIM2_GPIO2_3` | `0b000` | GPIO2_3 источник триггера для Timer16_2 |
| `TIMER16_TRIGGER_TIM2_GPIO2_2` | `0b001` | GPIO2_2 источник триггера для Timer16_2 |
| `TIMER16_TRIGGER_TIM2_GPIO2_1` | `0b010` | GPIO2_1 источник триггера для Timer16_2 |
| `TIMER16_TRIGGER_TIM2_GPIO2_0` | `0b011` | GPIO2_0 источник триггера для Timer16_2 |
| `TIMER16_TRIGGER_TEMPERATURE` | `0b100` | Источник триггера — термосенсор |
| `TIMER16_TRIGGER_ADC` | `0b101` | Источник триггера — окончание преобразования АЦП |
| `TIMER16_TRIGGER_RTC` | `0b110` | Источник триггера — прерывание RTC |
| `TIMER16_TRIGGER_ALARM` | `0b111` | Источник триггера — Будильник |

#### `HAL_Timer16_Trigger_ActiveEdgeTypeDef` — активный фронт триггера

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_TRIGGER_ACTIVEEDGE_SOFTWARE` | `0b00` | Программный триггер. Запускается при установленном CNTSTRT или SNGSTRT |
| `TIMER16_TRIGGER_ACTIVEEDGE_RISING` | `0b01` | Нарастающий фронт является активным фронтом |
| `TIMER16_TRIGGER_ACTIVEEDGE_FOLLING` | `0b10` | Спадающий фронт является активным фронтом |
| `TIMER16_TRIGGER_ACTIVEEDGE_BOTH` | `0b11` | Оба фронта являются активными фронтами |

#### `HAL_Timer16_TimeoutTypeDef` — функция тайм-аут

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_TIMEOUT_DISABLE` | 0 | Триггерное событие, поступающее, когда таймер уже запущен, будет проигнорировано |
| `TIMER16_TIMEOUT_ENABLE` | 1 | Триггерное событие, поступающее, когда таймер уже запущен, сбросит и перезапустит счетчик |

#### `HAL_Timer16_PreloadTypeDef` — режим обновления регистров ARR и CMP

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_PRELOAD_AFTERWRITE` | 0 | Регистры обновляются после каждого доступа к записи на шине APB |
| `TIMER16_PRELOAD_ENDPERIOD` | 1 | Регистры обновляются в конце текущего периода Timer16 |

#### `HAL_Timer16_FilterTypeDef` — фильтр для внешнего тактового генератора/триггера

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_FILTER_NONE` | `0b00` | Фильтр отключен |
| `TIMER16_FILTER_2CLOCK` | `0b01` | Фильтр на 2 такта |
| `TIMER16_FILTER_4CLOCK` | `0b10` | Фильтр на 4 такта |
| `TIMER16_FILTER_8CLOCK` | `0b11` | Фильтр на 8 тактов |

#### `HAL_Timer16_EncoderTypeDef` — режим энкодера

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_ENCODER_DISABLE` | 0 | Режим энкодера выключен |
| `TIMER16_ENCODER_ENABLE` | 1 | Режим энкодера включен |

#### `HAL_Timer16_WaveformGenTypeDef` — генерация волновой формы

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_WAVEFORM_GENERATION_DISABLE` | 0 | Выключить генерацию волновой формы |
| `TIMER16_WAVEFORM_GENERATION_ENABLE` | 1 | Включить генерацию волновой формы |

#### `HAL_Timer16_WaveformPolarityTypeDef` — полярность волновой формы

| Значение | Код | Назначение |
|---|---|---|
| `TIMER16_WAVEFORM_POLARITY_NONINVERTED` | 0 | Неинвертированная полярность волновой формы |
| `TIMER16_WAVEFORM_POLARITY_INVERTED` | `TIMER16_CFGR_WAVPOL_M` (бит 21 CFGR) | Инвертированная полярность волновой формы |

### 1.4. Макросы

| Макрос | Описание |
|---|---|
| `__HAL_TIMER16_START_CONTINUOUS(__HANDLE__)` | Запустить таймер16 в продолжительном режиме (`CR |= TIMER16_CR_CNTSTRT_M`) |
| `__HAL_TIMER16_START_SINGLE(__HANDLE__)` | Запустить таймер16 в однократном режиме (`CR |= TIMER16_CR_SNGSTRT_M`) |
| `__HAL_TIMER16_GET_FLAG(__HANDLE__, __FLAG__)` | Проверка установлен ли флаг Timer16: `((ISR & FLAG) == FLAG)`. `__FLAG__` — один из `TIMER16_FLAG_*` |
| `__HAL_TIMER16_GET_FLAG_IT(__HANDLE__, __FLAG__)` | То же, но с учётом маски разрешённых прерываний: `((ISR & IER & FLAG) == FLAG)` |
| `__HAL_TIMER16_CLEAR_FLAG(__HANDLE__, __FLAG__)` | Сбросить флаг Timer16 (`ICR = FLAG`) |

### 1.5. `HAL_TIMER16_MspInit` — инициализация выводов и тактирования

```c
__attribute__((weak)) void HAL_TIMER16_MspInit(Timer16_HandleTypeDef* htimer16);
```

Weak-функция, вызывается из `HAL_Timer16_Init`. Включает тактирование модуля (`__HAL_PCC_TIMER16_0/1/2_CLK_ENABLE()`) и настраивает выводы GPIO в режим `HAL_GPIO_MODE_TIMER_SERIAL` без подтяжек — в зависимости от настроек дескриптора:

| Экземпляр | Внешний такт / внешний счёт (`TIMER16_SOURCE_EXTERNAL_INPUT1` или `TIMER16_COUNTMODE_EXTERNAL`) | Режим энкодера | Генерация волновой формы (вывод Output) |
|---|---|---|---|
| `TIMER16_0` | GPIO0_5 | GPIO0_5 + GPIO0_6 | GPIO0_7 |
| `TIMER16_1` | GPIO0_8 | GPIO0_8 + GPIO0_9 | GPIO0_10 |
| `TIMER16_2` | GPIO0_11 | GPIO0_11 + GPIO0_12 | GPIO0_13 |

Комментарий в коде: «Вывод ШИМ не переводится в нужный режим» (т.е. при вызове MspInit напрямую из пользовательского кода вывод ШИМ настраивается только при `Waveform.Enable == TIMER16_WAVEFORM_GENERATION_ENABLE`). Функцию можно переопределить в приложении.

### 1.6. Функции базовой настройки

#### `HAL_Timer16_Disable` / `HAL_Timer16_Enable`

```c
void HAL_Timer16_Disable(Timer16_HandleTypeDef *htimer16);
void HAL_Timer16_Enable(Timer16_HandleTypeDef *htimer16);
```

- `Disable` — выключить таймер (сброс бита `ENABLE` в регистре `CR`). Комментарий в коде: «Может использоваться для отключения таймера или при записи в регистр CFGR».
- `Enable` — включить таймер (установка бита `ENABLE`).

Возврат: `void`.

#### `HAL_Timer16_SetActiveEdge`

```c
void HAL_Timer16_SetActiveEdge(Timer16_HandleTypeDef *htimer16, uint8_t ActiveEdge);
```

Установить активный фронт для подсчёта или задать подрежим энкодера (биты `CKPOL` в `CFGR`). Используется при тактировании Timer16 от внешнего источника тактового сигнала на выводе Input1.

- `ActiveEdge`: `TIMER16_ACTIVEEDGE_RISING` (подрежим энкодера 1), `TIMER16_ACTIVEEDGE_FOLLING` (подрежим энкодера 2), `TIMER16_ACTIVEEDGE_BOTH` (подрежим энкодера 3).
- Особенности (из комментариев): если оба фронта сконфигурированы как активные, необходимо также обеспечить внутренний тактовый сигнал, причём его частота должна быть как минимум в четыре раза выше частоты внешнего тактового сигнала. При тактировании от Input1 счетчик может обновляться либо по нарастающему, либо по спадающему фронту, но не по двум одновременно.
- **Внимание**: функция выключает таймер (необходимо для записи в `CFGR`). Возврат: `void`.

#### `HAL_Timer16_SetSourceClock`

```c
void HAL_Timer16_SetSourceClock(Timer16_HandleTypeDef *htimer16, uint8_t SourceClock);
```

Выбрать источник тактирования Timer16 (`SourceClock` — значения `HAL_Timer16_SourceTypeDef`).

- При `TIMER16_SOURCE_EXTERNAL_INPUT1`: устанавливается бит `CKSEL` в `CFGR` (внешний источник), дополнительно вызывается `HAL_Timer16_SetActiveEdge` с сохранённым фронтом из дескриптора.
- Для внутренних источников: источник выбирается в регистре `PM->TIMER_CFG` (Power Manager) через поле мультиплексора конкретного таймера (`PM_TIMER_CFG_MUX_TIMER16_0/1/2`), затем в `CFGR` сбрасывается бит `CKSEL` (внутренний источник).
- Сохраняет значение в `htimer16->Clock.Source`. **Внимание**: таймер выключается (запись в `CFGR`). Возврат: `void`.

#### `HAL_Timer16_SetCountMode`

```c
void HAL_Timer16_SetCountMode(Timer16_HandleTypeDef *htimer16, uint8_t CountMode);
```

Выбрать источник тактового сигнала для синхронизации счетчика (`CFGR.COUNTMODE`): `TIMER16_COUNTMODE_INTERNAL` или `TIMER16_COUNTMODE_EXTERNAL`.

- Примечание из комментариев: при тактировании от Input1 Timer16 не нуждается во внутреннем источнике синхронизации (за исключением случаев, когда включены фильтры глиттов). Сигнал на Input1 используется как системный тактовый генератор Timer16; счетчик может обновляться либо по нарастающему, либо по спадающему фронту, но не по обоим одновременно.
- **Внимание**: таймер выключается. Возврат: `void`.

#### `HAL_Timer16_ClockInit`

```c
void HAL_Timer16_ClockInit(Timer16_HandleTypeDef *htimer16);
```

Инициализация тактирования в соответствии с параметрами дескриптора: вызывает `HAL_Timer16_SetSourceClock(htimer16, htimer16->Clock.Source)` и `HAL_Timer16_SetCountMode(htimer16, htimer16->CountMode)`. **Внимание**: таймер выключается. Возврат: `void`.

#### `HAL_Timer16_SetPreload`

```c
void HAL_Timer16_SetPreload(Timer16_HandleTypeDef *htimer16, uint8_t Preload);
```

Задать режим обновления регистров ARR (значение автоматической перезагрузки) и CMP (значение сравнения) — бит `PRELOAD` в `CFGR`: `TIMER16_PRELOAD_AFTERWRITE` или `TIMER16_PRELOAD_ENDPERIOD`.

- Комментарий-предупреждение в коде: «Для записи в ARR и CMP таймер должен быть включен. При использовании данной функции таймер выключается. Это необходимо для записи в регистр CFGR». Возврат: `void`.

#### `HAL_Timer16_WaitARROK` / `HAL_Timer16_WaitCMPOK`

```c
void HAL_Timer16_WaitARROK(Timer16_HandleTypeDef *htimer16);
void HAL_Timer16_WaitCMPOK(Timer16_HandleTypeDef *htimer16);
```

- `WaitARROK` — ожидание флага `ARROK` (признак успешной записи в регистр ARR) в цикле `while`; после выхода флаг сбрасывается (`__HAL_TIMER16_CLEAR_FLAG`).
- `WaitCMPOK` — то же для флага `CMPOK` (успешная запись в регистр CMP).

Возврат: `void`. Функции блокирующие, без тайм-аута.

#### `HAL_Timer16_SetARR`

```c
void HAL_Timer16_SetARR(Timer16_HandleTypeDef *htimer16, uint16_t Period);
```

Задать значение автоматической перезагрузки (ARR) — верхний предел счета счетчика Timer16.

- `Period` — 16-битное число от 0 до 65535.
- Если прерывание `ARROK` не разрешено (`IER.ARROKIE == 0`), после записи выполняется ожидание `HAL_Timer16_WaitARROK`.
- **Внимание (из комментария)**: значение ARR должно быть всегда больше значения CMP.
- Возврат: `void`.

#### `HAL_Timer16_SetCMP`

```c
void HAL_Timer16_SetCMP(Timer16_HandleTypeDef *htimer16, uint16_t Compare);
```

Задать значение сравнения (CMP). Текущее значение счетчика (CNT) сравнивается со значением CMP; при совпадении устанавливается флаг `CMPM`.

- `Compare` — 16-битное число от 0 до 65534.
- Если прерывание `CMPOK` не разрешено, выполняется ожидание `HAL_Timer16_WaitCMPOK`.
- **Внимание (из комментария)**: в режиме генерации волновой формы при совпадении значений регистров CMP и CNT сигнал на выводе output меняет свое состояние. Значение ARR должно быть всегда больше значения CMP.
- Возврат: `void`.

#### `HAL_Timer16_SelectTrigger`

```c
void HAL_Timer16_SelectTrigger(Timer16_HandleTypeDef *htimer16, uint8_t TriggerSource);
```

Выбрать источник триггера (поле `TRIGSEL` в `CFGR`; `TriggerSource` — значения `HAL_Timer16_TriggerTypeDef`). Счетчик Timer16 может быть запущен либо программно, либо после обнаружения активного фронта импульса на одном из 8 триггерных входов.

- **Внимание**: таймер выключается (запись в `CFGR`). Возврат: `void`.

#### `HAL_Timer16_SetTriggerEdge`

```c
void HAL_Timer16_SetTriggerEdge(Timer16_HandleTypeDef *htimer16, uint8_t TriggerEdge);
```

Выбрать разрешение работы и активный фронт триггера (поле `TRIGEN` в `CFGR`; значения `HAL_Timer16_Trigger_ActiveEdgeTypeDef`).

- **Внимание**: таймер выключается. Возврат: `void`.

#### `HAL_Timer16_SetTimeOut`

```c
void HAL_Timer16_SetTimeOut(Timer16_HandleTypeDef *htimer16, uint8_t TimeOut);
```

Включить или выключить функцию time-out (бит `TIMOUT` в `CFGR`; значения `HAL_Timer16_TimeoutTypeDef`).

- Из комментариев: с включенной функцией time-out активный фронт триггера может перезапустить отсчет таймера, иначе повторное срабатывание триггера во время счета будет проигнорировано. Может быть реализована функция time-out с низким энергопотреблением: значение time-out соответствует значению сравнения CMP; если в течение ожидаемого периода времени триггер не срабатывает, MCU пробуждается по событию совпадения сравнения.
- **Внимание**: таймер выключается. Возврат: `void`.

#### `HAL_Timer16_SetFilterExternalClock`

```c
void HAL_Timer16_SetFilterExternalClock(Timer16_HandleTypeDef *htimer16, uint8_t FilterExternalClock);
```

Задать чувствительность фильтра для внешнего тактового генератора (поле `CKFLT` в `CFGR`; значения `HAL_Timer16_FilterTypeDef`).

- Из комментариев: прежде чем активировать цифровые фильтры, на Timer16 сначала должен быть подан внутренний источник синхронизации. В случае отсутствия внутреннего тактового сигнала цифровой фильтр должен быть деактивирован.
- **Внимание**: таймер выключается. Возврат: `void`.

#### `HAL_Timer16_SetFilterTrigger`

```c
void HAL_Timer16_SetFilterTrigger(Timer16_HandleTypeDef *htimer16, uint8_t FilterTrigger);
```

Задать чувствительность фильтра для триггера (поле `TRGFLT` в `CFGR`; значения `HAL_Timer16_FilterTypeDef`).

- Примечание: в комментарии функции упоминается «LPTIM» — по-видимому, остаток от заимствованного текста; по коду настраивается поле `TRGFLT` таймера Timer16. Требование то же: перед активацией фильтров должен быть подан внутренний источник синхронизации, иначе фильтр должен быть деактивирован.
- **Внимание**: таймер выключается. Возврат: `void`.

#### `HAL_Timer16_SetEncoderMode`

```c
void HAL_Timer16_SetEncoderMode(Timer16_HandleTypeDef *htimer16, uint8_t EncoderMode);
```

Включить или выключить режим энкодера (бит `ENC` в `CFGR`; `TIMER16_ENCODER_DISABLE`/`TIMER16_ENCODER_ENABLE`).

- Из комментариев: режим энкодера доступен только если Timer16 работает от внутреннего источника синхронизации. Частота сигналов на обоих входах Input1 и Input2 не должна превышать частоту внутреннего тактового генератора Timer16, деленную на 4. Кроме того, коэффициент деления предделителя должен быть равен его начальному значению, которое равно 1.
- **Внимание**: таймер выключается. Возврат: `void`.

#### `HAL_Timer16_WaveformPolarity`

```c
void HAL_Timer16_WaveformPolarity(Timer16_HandleTypeDef *htimer16, HAL_Timer16_WaveformPolarityTypeDef WaveformPolarity);
```

Задать полярность формы волны на выводе Output (бит `WAVPOL` в `CFGR`): неинвертированная или инвертированная.

- Особенности: значение маскируется `TIMER16_CFGR_WAVPOL_M`; перед записью таймер выключается. Возврат: `void`.

#### `HAL_Timer16_SetPrescaler`

```c
void HAL_Timer16_SetPrescaler(Timer16_HandleTypeDef *htimer16, uint8_t Prescaler);
```

Установить делитель частоты (поле `PRESC` в `CFGR`; значения `HAL_Timer16_PrescalerTypeDef`, делят частоту на 1…128). Сохраняет значение в `htimer16->Clock.Prescaler`. Перед записью таймер выключается. Возврат: `void`.

#### `HAL_Timer16_Init`

```c
void HAL_Timer16_Init(Timer16_HandleTypeDef *htimer16);
```

Инициализировать Timer16 в соответствии с настройками дескриптора. Последовательность вызовов:

1. `HAL_TIMER16_MspInit` (тактирование модуля, вывод GPIO);
2. `HAL_Timer16_Disable`;
3. `HAL_Timer16_ClockInit` (источник тактирования + режим счета);
4. `HAL_Timer16_SetPrescaler`;
5. `HAL_Timer16_SetFilterExternalClock`, `HAL_Timer16_SetFilterTrigger`;
6. `HAL_Timer16_SetPreload`;
7. `HAL_Timer16_SelectTrigger`, `HAL_Timer16_SetTriggerEdge`, `HAL_Timer16_SetTimeOut`;
8. `HAL_Timer16_WaveformPolarity`.

Особенности реализации (видно по коду): вызов `HAL_Timer16_SetEncoderMode` закомментирован — режим энкодера из дескриптора в `Init` не применяется (энкодер включается функцией `HAL_Timer16_Encoder_Start`); включение таймера и установка ARR в `Init` также закомментированы — таймер не запускается, ARR не задаётся. Возврат: `void`.

#### Функции чтения счётчика и сравнения

```c
uint16_t HAL_Timer16_GetCounterValue(Timer16_HandleTypeDef *htimer16);
uint8_t  HAL_Timer16_CheckCMP(Timer16_HandleTypeDef *htimer16);
void     HAL_Timer16_WaitCMP(Timer16_HandleTypeDef *htimer16);
```

- `HAL_Timer16_GetCounterValue` — получить текущее значение счетчика из регистра CNT. Возврат: текущее значение счетчика.
- `HAL_Timer16_CheckCMP` — проверить состояние флага сравнения `CMPM`. Возврат: 1, если флаг установлен, иначе 0.
- `HAL_Timer16_WaitCMP` — ожидание (блокирующий цикл), пока счетчик не достигнет значения сравнения CMP (флаг `CMPM` не сбрасывается). Возврат: `void`.

#### `HAL_Timer16_WaitTrigger`

```c
void HAL_Timer16_WaitTrigger(Timer16_HandleTypeDef *htimer16);
```

Ожидать флаг триггера `EXTTRIG` (блокирующий цикл), затем сбросить этот флаг. Возврат: `void`.

### 1.7. Функции запуска и остановки

Все функции запуска возвращают `void`. Во всех функциях вида `*_Start` значения CMP и ARR записываются только если выполняется условие `Period >= Compare`; иначе запись молча пропускается (особенность реализации).

#### `HAL_Timer16_Counter_Start`

```c
void HAL_Timer16_Counter_Start(Timer16_HandleTypeDef *htimer16, uint32_t Period);
```

Запустить таймер в продолжительном режиме. Счетчик будет считать от 0 до значения `Period`, а затем начнет сначала.

- `Period` — значение автоматической перезагрузки (формально `uint32_t`, но регистр ARR 16-битный).
- Последовательность: `HAL_Timer16_Enable` → `HAL_Timer16_SetARR` → `__HAL_TIMER16_START_CONTINUOUS` (бит `CNTSTRT`).

#### `HAL_Timer16_StartPWM`

```c
void HAL_Timer16_StartPWM(Timer16_HandleTypeDef *htimer16, uint16_t Period, uint16_t Compare);
```

Запустить таймер с ШИМ сигналом (непрерывный режим).

- `Period` — период ШИМ сигнала, число от 0 до 65535;
- `Compare` — значение, при достижении которого сигнал на выводе Output сменит свое состояние; число от 0 до 65534, всегда должно быть меньше значения `Period`.
- Последовательность: выключить таймер → сбросить бит `WAVE` в `CFGR` → включить таймер → записать CMP и ARR (если `Period >= Compare`) → `CNTSTRT`.

#### `HAL_Timer16_StartOneShot`

```c
void HAL_Timer16_StartOneShot(Timer16_HandleTypeDef *htimer16, uint16_t Period, uint16_t Compare);
```

Запустить таймер в одноимпульсном режиме. Счетчик будет считать от 0 до значения в регистре ARR. При достижении значения CMP сигнал на выводе Output сменит свое состояние. При достижении значения ARR сигнал на выводе Output вернется в исходное состояние.

- Параметры те же, что у `HAL_Timer16_StartPWM`.
- Последовательность: выключить таймер → сбросить бит `WAVE` в `CFGR` → включить таймер → записать CMP и ARR (если `Period >= Compare`) → `__HAL_TIMER16_START_SINGLE` (бит `SNGSTRT`).

#### `HAL_Timer16_StartSetOnes`

```c
void HAL_Timer16_StartSetOnes(Timer16_HandleTypeDef *htimer16, uint16_t Period, uint16_t Compare);
```

Запустить таймер в однократном режиме. При достижении значения CMP сигнал на выводе Output сменит свое состояние.

- Параметры те же. Отличие от `HAL_Timer16_StartOneShot`: в `CFGR` **устанавливается** бит `WAVE` (генерация волновой формы), затем одиночный запуск (`SNGSTRT`).

> Замечание по коду: в `StartPWM`/`StartOneShot` бит `CFGR.WAVE` сбрасывается, а в `StartSetOnes` — устанавливается. По определениям из `shared/periphery/timer16.h` бит `WAVE` — «генерация волновой формы». Точный смысл поведения бита в этих режимах по коду не подтверждается дополнительно — описано ровно то, что делает реализация.

#### `HAL_Timer16_Encoder_Start` / `HAL_Timer16_Encoder_Stop`

```c
void HAL_Timer16_Encoder_Start(Timer16_HandleTypeDef *htimer16, uint32_t Period);
void HAL_Timer16_Encoder_Stop(Timer16_HandleTypeDef *htimer16);
```

- `Encoder_Start` — запустить Timer16 в режиме энкодера. Последовательность: выключить таймер → включить режим энкодера (`SetEncoderMode(ENABLE)`) → включить таймер → сбросить флаги `ICR` (`ARROK | DOWN | UP`) → записать ARR (`Period` — верхнее значение счета) → `CNTSTRT`.
- `Encoder_Stop` — выключить таймер и режим энкодера (`SetEncoderMode(DISABLE)`).

#### `HAL_Timer16_Stop`

```c
void HAL_Timer16_Stop(Timer16_HandleTypeDef *htimer16);
```

Выключить таймер (вызывает `HAL_Timer16_Disable`).

### 1.8. Прерывания Timer16

Флаги событий — в регистре `ISR`, разрешение — в `IER`, сброс — в `ICR` (биты см. в п. 1.3). Линия прерывания каждого таймера в контроллере прерываний EPIC: маски `HAL_EPIC_TIMER16_0_MASK`, `HAL_EPIC_TIMER16_1_MASK`, `HAL_EPIC_TIMER16_2_MASK`; проверка источника — `EPIC_CHECK_TIMER16_0()` и аналогичные.

#### Функции разрешения отдельных прерываний

Все функции имеют вид `void HAL_Timer16_SetInterrupt<ИМЯ>(Timer16_HandleTypeDef *htimer16)`, выполняют чтение-модификацию-запись регистра `IER` (сначала сбрасывают, затем устанавливают свой бит):

| Функция | Разрешаемое прерывание (бит IER) | Когда возникает (по комментариям) |
|---|---|---|
| `HAL_Timer16_SetInterruptDOWN` | `DOWNIE` | Режим энкодера: смена направления с вверх на вниз |
| `HAL_Timer16_SetInterruptUP` | `UPIE` | Режим энкодера: смена направления (в комментарии опечатка — указано «с вверх на вниз»; по названию — с вниз на вверх) |
| `HAL_Timer16_SetInterruptARROK` | `ARROKIE` | Успешная запись в регистр ARR |
| `HAL_Timer16_SetInterruptCMPOK` | `CMPOKIE` | Успешная запись в регистр CMP |
| `HAL_Timer16_SetInterruptEXTTRIG` | `EXTTRIGIE` | Возникновение достоверного фронта импульса на выбранном входе внешнего триггера; если триггер игнорируется (таймер уже запущен), флаг не устанавливается |
| `HAL_Timer16_SetInterruptARRM` | `ARRMIE` | Совпадение счетчика со значением ARR |
| `HAL_Timer16_SetInterruptCMPM` | `CMPMIE` | Совпадение счетчика со значением CMP |

#### `HAL_Timer16_SetInterruptMask`

```c
void HAL_Timer16_SetInterruptMask(Timer16_HandleTypeDef *htimer16, uint32_t InterruptMask);
```

Установить маску прерываний в регистр `IER` **прямой записью** (`IER = InterruptMask`) — ранее установленные биты при этом перезаписываются.

#### `HAL_Timer16_InterruptInit`

```c
void HAL_Timer16_InterruptInit(Timer16_HandleTypeDef *htimer16);
```

Объявлена в заголовочном файле, но **в файле `mik32_hal_timer16.c` (и во всем SDK) реализации не найдено** — при обращении к ней возникнет ошибка компоновки. Практически инициализация прерываний выполняется функциями `HAL_Timer16_SetInterrupt*` и `*_Start_IT`.

#### Функции запуска с прерываниями

##### `HAL_Timer16_Counter_Start_IT`

```c
void HAL_Timer16_Counter_Start_IT(Timer16_HandleTypeDef *htimer16, uint32_t Period);
```

Запустить таймер в продолжительном режиме с использованием прерываний. Используются прерывания успешной записи в регистр автозагрузки ARR (`ARROK`) и достижения верхнего значения (`ARRM`).

- Последовательность: `Enable` → сброс флагов `ICR` (`ARROK | ARRM`) → `SetARR(Period)` → `IER |= ARROKIE | ARRMIE` → `CNTSTRT`.

##### `HAL_Timer16_StartPWM_IT`

```c
void HAL_Timer16_StartPWM_IT(Timer16_HandleTypeDef *htimer16, uint16_t Period, uint16_t Compare);
```

Запустить ШИМ с использованием прерываний. Используются прерывания:

- обновление регистра автозагрузки успешно завершено (`ARROK`);
- обновление регистра сравнения успешно завершено (`CMPOK`);
- значение регистра счета CNT достигло значения регистра ARR (`ARRM`);
- значение регистра счета CNT достигло значения регистра CMP (`CMPM`);
- на выбранном входе внешнего триггера возник достоверный фронт импульса (`EXTTRIG`). Если триггер игнорируется (таймер уже запущен), этот флаг не устанавливается.

Последовательность: выключить таймер → сбросить бит `WAVE` → включить → сбросить флаги `ICR` (все пять перечисленных) → записать CMP/ARR (если `Period >= Compare`) → `IER |= ARROKIE | CMPOKIE | ARRMIE | CMPMIE`, а если `Trigger.ActiveEdge != TIMER16_TRIGGER_ACTIVEEDGE_SOFTWARE` — также `EXTTRIGIE` → `CNTSTRT`.

##### `HAL_Timer16_StartOneShot_IT` / `HAL_Timer16_StartSetOnes_IT`

```c
void HAL_Timer16_StartOneShot_IT(Timer16_HandleTypeDef *htimer16, uint16_t Period, uint16_t Compare);
void HAL_Timer16_StartSetOnes_IT(Timer16_HandleTypeDef *htimer16, uint16_t Period, uint16_t Compare);
```

Аналогично `HAL_Timer16_StartPWM_IT`, но один запуск (`SNGSTRT`). `StartOneShot_IT` сбрасывает бит `WAVE`, `StartSetOnes_IT` — устанавливает бит `WAVE` в `CFGR`.

##### `HAL_Timer16_Encoder_Start_IT` / `HAL_Timer16_Encoder_Stop_IT`

```c
void HAL_Timer16_Encoder_Start_IT(Timer16_HandleTypeDef *htimer16, uint32_t Period);
void HAL_Timer16_Encoder_Stop_IT(Timer16_HandleTypeDef *htimer16);
```

- `Encoder_Start_IT` — запуск в режиме энкодера с прерываниями: изменение направления счетчика с вверх на вниз (`DOWN`) и с вниз на вверх (`UP`). Последовательность: выключить таймер → включить режим энкодера → включить таймер → сбросить флаги `ICR` (`ARROK | DOWN | UP`) → `SetARR(Period)` → выключить таймер → `IER |= DOWNIE | UPIE` → включить таймер → `CNTSTRT`.
- `Encoder_Stop_IT` — выключить таймер, режим энкодера и прерывания (`IER &= ~(DOWNIE | UPIE)`).

##### `HAL_Timer16_Stop_IT`

```c
void HAL_Timer16_Stop_IT(Timer16_HandleTypeDef *htimer16);
```

Выключить таймер и снять разрешение прерываний: `IER &= ~(ARROKIE | CMPOKIE | ARRMIE | CMPMIE)`; если триггер не программный (`Trigger.ActiveEdge != TIMER16_TRIGGER_ACTIVEEDGE_SOFTWARE`), дополнительно сбрасывается `EXTTRIGIE`.

### 1.9. Функции системного времени на Timer16

Модуль содержит внутренний статический объект-обработчик (структура `HAL_Time_TIM16_Handler`): дескриптор таймера, делитель `pt`, счётчик тиков `ticks` (обновляется прерыванием) и частота тактирования `clock_freq`.

#### `HAL_Time_TIM16_Init`

```c
void HAL_Time_TIM16_Init(TIMER16_TypeDef* timer);
```

Инициализация 16-р таймера для работы в качестве системных часов. `timer` — `TIMER16_0`, `TIMER16_1` или `TIMER16_2`.

- Конфигурация: источник `TIMER16_SOURCE_INTERNAL_SYSTEM`, счет внутренний (`TIMER16_COUNTMODE_INTERNAL`), preload `AFTERWRITE`, триггер программный, фильтры отключены, энкодер и волновая форма выключены.
- Вычисляется делитель: берётся `HAL_PCC_GetSysClockFreq()`; если частота не кратна 1 МГц — предделитель 1 (`pt = 1`), иначе подбирается ближайший из 1…128 (`pt_raw = clock_freq / 1000000`, варианты 1, 2, 4, …, 128; по умолчанию 1).
- Далее: `HAL_Timer16_Init`, сброс CNT и `ticks`, разрешение маски EPIC (`HAL_EPIC_MaskLevelSet(HAL_EPIC_TIMER16_x_MASK)`), `HAL_IRQ_EnableInterrupts()`, запуск с прерываниями `HAL_Timer16_Counter_Start_IT(…, 0xFFFF)`.
- Предупреждения из комментариев: после инициализации **не рекомендуется изменять делители тактовой частоты AHB, APB_P и APB_M**; если делители изменены или MCU переключился на другой источник тактирования — таймер необходимо переинициализировать, при этом прежнее значение системного времени потеряется. Время переполнения системных часов зависит от частоты тактирования; минимальное время переполнения — 4295 с. При работе в качестве системных часов используются прерывания по переполнению — **не рекомендуется запрещать глобальные прерывания**.

#### `HAL_Time_TIM16_InterruptHandler`

```c
void HAL_Time_TIM16_InterruptHandler();
```

Обработчик прерывания системного таймера. Проверяет флаг источника в EPIC (`EPIC_CHECK_TIMER16_0/1/2` в зависимости от экземпляра); если прерывание чужое — выход. При установленном флаге `ARRM` (с учетом маски разрешённых прерываний, `__HAL_TIMER16_GET_FLAG_IT`) добавляет к `ticks` инкремент `0x00010000` (переполнение 16-битного счетчика), затем сбрасывает **все** флаги (`ICR = 0xFFFFFFFF`).

Функцию нужно вызывать из обработчика прерывания соответствующего таймера (готового обработчика в модуле нет — см. также замечание о `HAL_Timer16_InterruptInit`).

#### Функции чтения времени

```c
uint32_t HAL_Time_TIM16_Micros();
uint32_t HAL_Time_TIM16_Millis();
```

- `Micros` — системное время в микросекундах: `(ticks + CNT) * (1000000 * pt) / clock_freq` (промежуточное вычисление в 64 бита, результат — `uint32_t`).
- `Millis` — системное время в миллисекундах: аналогично с множителем 1000.

Функция `HAL_Time_TIM16_GetTick()` в заголовочном файле закомментирована — не предоставляется.

#### Функции задержки

```c
void HAL_Time_TIM16_DelayUs(uint32_t time_us);
void HAL_Time_TIM16_DelayMs(uint32_t time_ms);
```

Задержка в микросекундах/миллисекундах: фиксация метки (`Micros`/`Millis`) и вращающийся цикл ожидания пока разность не достигнет заданной величины (переполнение `uint32_t` учитывается корректно за счёт арифметики по модулю).

- **Внимание (из комментария)**: при работе 16-р таймера в качестве системных часов используются прерывания по переполнению. Если запретить глобальные прерывания, данная функция может вызвать зависание микроконтроллера.

---

## 2. Timer32 (модуль mik32_hal_timer32)

### 2.1. Назначение

Timer32 — 32-битный таймер. Доступны **три экземпляра**: `TIMER32_0`, `TIMER32_1`, `TIMER32_2` (линии EPIC с индексами 0, 12, 13 — маски `HAL_EPIC_TIMER32_0_MASK`, `HAL_EPIC_TIMER32_1_MASK`, `HAL_EPIC_TIMER32_2_MASK`, проверки `EPIC_CHECK_TIMER32_0()` … `EPIC_CHECK_TIMER32_2()`).

Особенности архитектуры, видимые из кода:

- **`TIMER32_0` — базовый таймер без каналов**: все функции работы с каналами для него возвращают `HAL_ERROR`.
- **`TIMER32_1` и `TIMER32_2` имеют по 4 канала** (`TIMER32_CHANNEL_TypeDef CHANNELS[4]`, смещение каналов от базы — 0x80; у канала регистры `CNTRL`, `OCR`, `ICR`). Канал может работать в режиме **сравнения** (`TIMER32_CHANNEL_MODE_COMPARE`), **захвата** (`TIMER32_CHANNEL_MODE_CAPTURE`) или **ШИМ** (`TIMER32_CHANNEL_MODE_PWM`).
- счётчик 32-битный (регистр `VALUE`), верхний предел задаётся регистром `TOP`, предделитель — регистр `PRESCALER` (32 бита, «частота делится на Prescaler + 1»).
- режимы счета: вперед, назад, двунаправленный;
- прерывания: переполнение, недобег (underflow), захват и сравнение по каждому каналу;
- функции системного времени (`HAL_Time_TIM32_*`).

В отличие от Timer16, у Timer32 **нет** триггерного входа, режима энкодера, функции time-out и функции однократного запуска; **есть** режим захвата и многоканальный ШИМ.

Аппаратные регистры (`TIMER32_TypeDef`, `shared/periphery/timer32.h`): `VALUE` (0x00), `TOP` (0x04), `PRESCALER` (0x08), `CONTROL` (0x0C), `ENABLE` (0x10), `INT_MASK` (0x14), `INT_CLEAR` (0x18), `INT_FLAGS` (0x1C), затем зарезервированная область 0x60 и массив `CHANNELS[4]`.

### 2.2. Конфигурация: структуры

#### `TIMER32_ClockConfigTypeDef` — настройки тактирования

| Поле | Тип | Назначение |
|---|---|---|
| `Source` | `HAL_TIMER32_SourceTypeDef` | Источник тактирования таймера для счета |
| `Prescaler` | `uint32_t` | Делитель частоты. Частота делится на `Prescaler + 1` |

#### `TIMER32_HandleTypeDef` — настройки таймера

| Поле | Тип | Назначение |
|---|---|---|
| `Instance` | `TIMER32_TypeDef *` | Базовый адрес регистров таймера |
| `Clock` | `TIMER32_ClockConfigTypeDef` | Настройки тактирования |
| `CountMode` | `HAL_TIMER32_CountModeTypeDef` | Режим счета |
| `Top` | `uint32_t` | Максимальное значение счета |
| `State` | `HAL_TIMER32_StateTypeDef` | Состояние таймера (включен/выключен) |
| `InterruptMask` | `uint32_t` | Текущая маска прерываний (ведется в ПО, дублирует `INT_MASK`) |

#### `TIMER32_CHANNEL_HandleTypeDef` — настройки канала

| Поле | Тип | Назначение |
|---|---|---|
| `TimerInstance` | `TIMER32_TypeDef *` | Базовый адрес таймера, которому принадлежит канал |
| `Instance` | `TIMER32_CHANNEL_TypeDef *` | Указатель на регистры канала (заполняется в `HAL_Timer32_Channel_Init`) |
| `ChannelIndex` | `HAL_TIMER32_CHANNEL_IndexTypeDef` | Номер канала (0…3) |
| `PWM_Invert` | `HAL_TIMER32_CHANNEL_PWMInvertTypeDef` | Инверсия ШИМ |
| `Mode` | `HAL_TIMER32_CHANNEL_ModeTypeDef` | Режим канала (сравнение/захват/ШИМ) |
| `CaptureEdge` | `HAL_TIMER32_CHANNEL_CaptureEdgeTypeDef` | Активный фронт в режиме захвата |
| `OCR` | `uint32_t` | Значение сравнения канала |
| `Noise` | `HAL_TIMER32_CHANNEL_NoiseTypeDef` | Фильтр |
| `State` | `uint8_t` | Состояние канала (в коде присваиваются значения `TIMER32_STATE_ENABLE`/`TIMER32_STATE_DISABLE`) |

### 2.3. Таблицы enum и #define (полные)

#### `HAL_TIMER32_SourceTypeDef` — источник тактирования

| Значение | Код (порядковый) | Назначение |
|---|---|---|
| `TIMER32_SOURCE_PRESCALER` | 0 | Выход с делителя — частота шины AHB (hclk) |
| `TIMER32_SOURCE_TIM1_SYS_CLK` | 1 | Системная частота |
| `TIMER32_SOURCE_TIM1_HCLK` | 2 | Частота шины AHB |
| `TIMER32_SOURCE_TIM2_OSC32K` | 3 | Внешний источник 32 кГц |
| `TIMER32_SOURCE_TIM2_LSI32K` | 4 | Внутренний источник 32 кГц |
| `TIMER32_SOURCE_TX_PAD` | 5 | Внешний вывод TX_PAD |

Связанные #define: сдвиг настройки тактирования в регистре `PM->TIMER_CFG`: `MUX_TIM32_0 = 0`, `MUX_TIM32_1 = 3`, `MUX_TIM32_2 = 6`; значения в поле мультиплексора: `TIMER32_TIM1_SYS_CLK = 0b00`, `TIMER32_TIM1_HCLK = 0b01`, `TIMER32_TIM2_OSC32K = 0b00`, `TIMER32_TIM2_LSI32K = 0b10`. В регистре `CONTROL` поле выбора тактового сигнала (`TIMER32_CONTROL_CLOCK`, биты 2–3): `APB_CLK = 0b00`, `TIM1 = 0b01`, `TX_PIN = 0b10`, `TIM2 = 0b11`.

#### `HAL_TIMER32_CountModeTypeDef` — режим счета

| Значение | Код | Назначение |
|---|---|---|
| `TIMER32_COUNTMODE_FORWARD` | `0b00` | счет вперед (в `shared`-заголовке: `TIMER32_CONTROL_MODE_UP_M`) |
| `TIMER32_COUNTMODE_REVERSE` | `0b01` | счет назад (`MODE_DOWN`) |
| `TIMER32_COUNTMODE_BIDIRECTIONAL` | `0b10` | двунаправленный счет (`MODE_BIDIR`) |

#### `HAL_TIMER32_StateTypeDef` — состояние таймера

| Значение | Код |
|---|---|
| `TIMER32_STATE_DISABLE` | `0b00` |
| `TIMER32_STATE_ENABLE` | `0b01` |

#### `HAL_TIMER32_CHANNEL_StateTypeDef` — состояние канала

| Значение | Код |
|---|---|
| `TIMER32_CHANNEL_STATE_DISABLE` | 0 |
| `TIMER32_CHANNEL_STATE_ENABLE` | 1 |

(В реализаций каналы используют для поля `State` значения `TIMER32_STATE_*`; сам enum в коде не применяется.)

#### `HAL_TIMER32_CHANNEL_PWMInvertTypeDef` — инверсия ШИМ

| Значение | Код | Назначение |
|---|---|---|
| `TIMER32_CHANNEL_NON_INVERTED_PWM` | 0 | неинвертированный ШИМ |
| `TIMER32_CHANNEL_INVERTED_PWM` | 1 | инвертированный ШИМ |

#### `HAL_TIMER32_CHANNEL_ModeTypeDef` — режим канала

| Значение | Код | Назначение |
|---|---|---|
| `TIMER32_CHANNEL_MODE_COMPARE` | `0b01` | Режим сравнения |
| `TIMER32_CHANNEL_MODE_CAPTURE` | `0b10` | Режим захвата |
| `TIMER32_CHANNEL_MODE_PWM` | `0b11` | ШИМ |

#### `HAL_TIMER32_CHANNEL_CaptureEdgeTypeDef` — фронт захвата

| Значение | Код | Назначение |
|---|---|---|
| `TIMER32_CHANNEL_CAPTUREEDGE_RISING` | 0 | нарастающий фронт |
| `TIMER32_CHANNEL_CAPTUREEDGE_FALLING` | 1 | спадающий фронт |

#### `HAL_TIMER32_CHANNEL_NoiseTypeDef` — фильтр канала

| Значение | Код | Назначение |
|---|---|---|
| `TIMER32_CHANNEL_FILTER_OFF` | 0 | фильтр выключен |
| `TIMER32_CHANNEL_FILTER_ON` | 1 | фильтр включен |

#### `HAL_TIMER32_CHANNEL_IndexTypeDef` — номер канала

| Значение | Код |
|---|---|
| `TIMER32_CHANNEL_0` | 0 |
| `TIMER32_CHANNEL_1` | 1 |
| `TIMER32_CHANNEL_2` | 2 |
| `TIMER32_CHANNEL_3` | 3 |

#### Прерывания и прочее

| Макрос / бит | Значение | Назначение |
|---|---|---|
| `TIMER32_TIMEOUT` | `10000000` | определен в заголовке, в коде модуля не используется |
| `TIMER32_INTERRUPT_CLEAR_MASK` | `0x3FF` | маска сброса всех флагов прерываний |
| `TIMER32_INT_OVERFLOW_M` | бит 0 `INT_FLAGS`/`INT_MASK` | переполнение |
| `TIMER32_INT_UNDERFLOW_M` | бит 1 | недобег (счет вниз через нуль) |
| `TIMER32_INT_IC_M(ch)` | бит `2 + ch` | захват канала `ch` |
| `TIMER32_INT_OC_M(ch)` | бит `6 + ch` | сравнение канала `ch` |

### 2.4. Макросы и inline-функции

| Имя | Описание |
|---|---|
| `HAL_TIMER32_VALUE_GET(timer)` | чтение значения счетчика (`Instance->VALUE`) |
| `HAL_TIMER32_INTERRUPTFLAGS_CLEAR(timer)` | сброс всех флагов прерываний (`INT_CLEAR = 0x3FF`) |
| `HAL_TIMER32_VALUE_CLEAR(timer)` | очистка значения счетчика (`ENABLE |= TIMER32_ENABLE_TIM_CLR_M`, бит 1) |
| `HAL_Timer32_Channel_ICR_Get(ch)` | получить регистр захвата канала `ICR` |
| `HAL_Timer32_InterruptFlags_Get(timer)` | прочитать `INT_FLAGS` |
| `HAL_Timer32_Value_Get(timer)` | прочитать `VALUE` |
| `HAL_Timer32_InterruptFlags_Clear(timer)` | сбросить все флаги (`INT_CLEAR = 0x3FF`) |
| `HAL_Timer32_Value_Clear(timer)` | очистить счетчик (бит `TIM_CLR` в `ENABLE`) |
| `HAL_Timer32_Channel_WaitFlagCapture(ch, timeout)` | ожидание флага захвата канала; декремент `timeout`; возврат `HAL_OK` при установке флага `INT_IC_M(ch)`, иначе `HAL_TIMEOUT` |
| `HAL_Timer32_Channel_WaitFlagCompare(ch, timeout)` | ожидание флага сравнения канала `INT_OC_M(ch)`; `HAL_OK`/`HAL_TIMEOUT` |
| `HAL_Timer32_WaitFlagOverflow(timer, timeout)` | ожидание флага переполнения `INT_OVERFLOW_M`; `HAL_OK`/`HAL_TIMEOUT` |
| `HAL_Timer32_WaitFlagUnderflow(timer, timeout)` | ожидание флага недобега `INT_UNDERFLOW_M`; `HAL_OK`/`HAL_TIMEOUT` |

Все inline-функции помечены `__attribute__((always_inline))`. Функции ожидания не используют аппаратный тайм-аут, а считают заданный параметр `timeout` как число итераций.

### 2.5. MspInit

```c
__attribute__((weak)) void HAL_TIMER32_MspInit(TIMER32_HandleTypeDef* htimer32);
__attribute__((weak)) void HAL_TIMER32_Channel_MspInit(TIMER32_CHANNEL_HandleTypeDef* timerChannel);
```

- `HAL_TIMER32_MspInit`: включает тактирование модуля (`__HAL_PCC_TIMER32_0/1/2_CLK_ENABLE()`). Если источник тактирования `TIMER32_SOURCE_TX_PAD`, настраивает входной вывод: для `TIMER32_1` — GPIO0_4, для `TIMER32_2` — GPIO1_4 (режим `HAL_GPIO_MODE_TIMER_SERIAL`, без подтяжки). Для `TIMER32_0` выводов нет.
- `HAL_TIMER32_Channel_MspInit`: настраивает вывод канала: каналы 0…3 соответствуют выводам 0…3; для `TIMER32_1` — GPIO_0, для `TIMER32_2` — GPIO_1 (режим `HAL_GPIO_MODE_TIMER_SERIAL`, без подтяжки).

### 2.6. Функции таймера

Все функции, возвращающие `HAL_StatusTypeDef`, при недопустимом экземпляре (`TIMER32_0` для каналов) возвращают `HAL_ERROR`, иначе `HAL_OK`.

#### Инициализация и настройка

```c
HAL_StatusTypeDef HAL_Timer32_Init(TIMER32_HandleTypeDef *timer);
```

Проверяет, что `Instance` — один из `TIMER32_0/1/2` (иначе `HAL_ERROR`); вызывает `HAL_TIMER32_MspInit`; применяет из дескриптора: `Top`, `Prescaler`, `CountMode`, `Source`; очищает флаги прерываний; устанавливает `State`; вызывает `HAL_Timer32_InterruptMask_Set(timer, 0)`. Возврат: `HAL_OK`.

```c
void HAL_Timer32_State_Set(TIMER32_HandleTypeDef *timer, HAL_TIMER32_StateTypeDef state);
```

Установить состояние таймера: `TIMER32_STATE_DISABLE` — сброс бита `TIM_EN` в регистре `ENABLE`; иначе — установка. Сохраняет в `timer->State`.

```c
void HAL_Timer32_Top_Set(TIMER32_HandleTypeDef *timer, uint32_t top);
void HAL_Timer32_Prescaler_Set(TIMER32_HandleTypeDef *timer, uint32_t prescaler);
```

Записать `TOP` (максимальное значение счета) и `PRESCALER` (делитель; частота делится на `prescaler + 1`). Значения сохраняются в дескрипторе.

```c
void HAL_Timer32_Source_Set(TIMER32_HandleTypeDef *timer, HAL_TIMER32_SourceTypeDef source);
```

Выбрать источник тактирования. Алгоритм по коду:

1. вычисляется сдвиг мультиплексора `PM->TIMER_CFG` для экземпляра (`MUX_TIM32_0/1/2`);
2. «В начале настройки переключается на hclk»: в `CONTROL` устанавливается поле `CLOCK = APB_CLK`;
3. в зависимости от `source`:
   - `TIMER32_SOURCE_TIM1_SYS_CLK` / `TIMER32_SOURCE_TIM1_HCLK`: в поле мультиплексора `TIMER_CFG` записывается `TIMER32_TIM1_SYS_CLK (0b00)` / `TIMER32_TIM1_HCLK (0b01)`, в `CONTROL` — `CLOCK = TIM1`;
   - `TIMER32_SOURCE_TIM2_OSC32K` / `TIMER32_SOURCE_TIM2_LSI32K`: в мультиплексор `TIMER32_TIM2_OSC32K (0b00)` / `TIMER32_TIM2_LSI32K (0b10)`, в `CONTROL` — `CLOCK = TIM2`;
   - `TIMER32_SOURCE_TX_PAD`: в `CONTROL` — `CLOCK = TX_PIN` (мультиплексор `TIMER_CFG` не изменяется);
   - `TIMER32_SOURCE_PRESCALER`: case закомментирован — фактически таймер остается на hclk (APB-такт), который установлен на шаге 2.

```c
void HAL_Timer32_CountMode_Set(TIMER32_HandleTypeDef *timer, uint8_t countMode);
```

Установить режим счета (поле `MODE` в `CONTROL`, биты 0–1): вперед/назад/двунаправленно. Сохраняет в дескриптор.

```c
void HAL_Timer32_InterruptMask_Set(TIMER32_HandleTypeDef *timer, uint32_t intMask);
void HAL_Timer32_InterruptMask_Clear(Timer32_HandleTypeDef *timer, uint32_t intMask);
```

- `Set`: **добавляет** биты маски (`timer->InterruptMask |= intMask; INT_MASK |= intMask`).
- `Clear`: **убирает** биты (`&= ~intMask` в дескрипторе и регистре).

> Важная особенность: в `HAL_Timer32_Init` вызывается `HAL_Timer32_InterruptMask_Set(timer, 0)` — поскольку это операция ИЛИ, она **не обнуляет** уже установленную маску. Обнуления маски через Init не происходит.

```c
void HAL_Timer32_InterruptFlags_ClearMask(TIMER32_HandleTypeDef *timer, uint32_t clearMask);
```

Записать маску в `INT_CLEAR` — сбросить соответствующие флаги прерываний.

#### Функции запуска/остановки таймера

```c
void HAL_Timer32_Start(TIMER32_HandleTypeDef *timer);
void HAL_Timer32_Stop(TIMER32_HandleTypeDef *timer);
```

Установить/сбросить бит `TIM_EN` в регистре `ENABLE` и обновить поле `State` дескриптора.

#### Запуск/остановка с прерываниями

```c
void HAL_Timer32_Base_Start_IT(TIMER32_HandleTypeDef *timer);
void HAL_Timer32_Base_Stop_IT(TIMER32_HandleTypeDef *timer);
```

- `Base_Start_IT`: разрешить прерывание по переполнению (`INT_MASK |= TIMER32_INT_OVERFLOW_M`) и запустить счет.
- `Base_Stop_IT`: запретить прерывание по переполнению (`INT_MASK &= ~TIMER32_INT_OVERFLOW_M`) и остановить счет. (В комментарии к функции написано «Включить прерывание по переполнению», но по коду маска снимается.)

```c
HAL_StatusTypeDef HAL_Timer32_PWM_Start_IT(TIMER32_HandleTypeDef *timer, TIMER32_CHANNEL_HandleTypeDef *timerChannel);
void HAL_Timer32_PWM_Stop_IT(TIMER32_HandleTypeDef *timer, TIMER32_CHANNEL_HandleTypeDef *timerChannel);
```

- `PWM_Start_IT`: ошибки `HAL_ERROR`, если таймер `TIMER32_0` или режим канала не `TIMER32_CHANNEL_MODE_PWM`. Далее: разрешение прерывания по переполнению → включение канала → запуск счета. Возврат `HAL_OK`.
- `PWM_Stop_IT`: снятие маски переполнения → выключение канала → остановка счета.

```c
HAL_StatusTypeDef HAL_Timer32_Compare_Start_IT(TIMER32_HandleTypeDef *timer, TIMER32_CHANNEL_HandleTypeDef *timerChannel);
void HAL_Timer32_Compare_Stop_IT(TIMER32_HandleTypeDef *timer, TIMER32_CHANNEL_HandleTypeDef *timerChannel);
```

Аналогично, но проверяется режим `TIMER32_CHANNEL_MODE_COMPARE`, разрешается прерывание сравнения канала `TIMER32_INT_OC_M(ch)`.

```c
HAL_StatusTypeDef HAL_Timer32_Capture_Start_IT(TIMER32_HandleTypeDef *timer, TIMER32_CHANNEL_HandleTypeDef *timerChannel);
void HAL_Timer32_Capture_Stop_IT(TIMER32_HandleTypeDef *timer, TIMER32_CHANNEL_HandleTypeDef *timerChannel);
```

Аналогично, проверяется режим `TIMER32_CHANNEL_MODE_CAPTURE`, разрешается прерывание захвата канала `TIMER32_INT_IC_M(ch)`.

```c
void HAL_Timer32_Start_IT(TIMER32_HandleTypeDef *timer, uint32_t intMask);
void HAL_Timer32_Stop_IT(TIMER32_HandleTypeDef *timer, uint32_t intMask);
```

Универсальные: `Start_IT` добавляет переданную маску в `INT_MASK` и запускает счет; `Stop_IT` убирает маску и останавливает счет. (Комментарии «Включить/Запустить счет» в Stop-функциях не соответствуют фактическим действиям — счет именно останавливается.)

### 2.7. Функции канала

```c
HAL_StatusTypeDef HAL_Timer32_Channel_Init(TIMER32_CHANNEL_HandleTypeDef *timerChannel);
```

Инициализация канала: проверка (для `TIMER32_0` — `HAL_ERROR`), вызов `HAL_TIMER32_Channel_MspInit`, вычисление указателя `Instance = &TIMER32_1/2->CHANNELS[ChannelIndex]`, применение из дескриптора: `PWM_Invert`, `Mode`, `CaptureEdge`, `OCR`, сброс `ICR`, `Noise`. Возврат: `HAL_OK`.

```c
HAL_StatusTypeDef HAL_Timer32_Channel_DeInit(TIMER32_CHANNEL_HandleTypeDef *timerChannel);
```

Деинициализация: выключить канал и сбросить в ноль `CaptureEdge`, `ICR`, `Mode`, `Noise`, `OCR`, `PWM_Invert`. Возврат: `HAL_OK` (`HAL_ERROR` для `TIMER32_0`).

```c
HAL_StatusTypeDef HAL_Timer32_Channel_Enable(TIMER32_CHANNEL_HandleTypeDef *timerChannel);
HAL_StatusTypeDef HAL_Timer32_Channel_Disable(TIMER32_CHANNEL_HandleTypeDef *timerChannel);
```

Включить/выключить канал (бит `ENABLE` в регистре `CNTRL` канала), обновить поле `State`.

```c
HAL_StatusTypeDef HAL_Timer32_Channel_PWM_Invert_Set(TIMER32_CHANNEL_HandleTypeDef *timerChannel, HAL_TIMER32_CHANNEL_PWMInvertTypeDef PWM_Invert);
HAL_StatusTypeDef HAL_Timer32_Channel_Mode_Set(TIMER32_CHANNEL_HandleTypeDef *timerChannel, HAL_TIMER32_CHANNEL_ModeTypeDef mode);
HAL_StatusTypeDef HAL_Timer32_Channel_CaptureEdge_Set(TIMER32_CHANNEL_HandleTypeDef *timerChannel, HAL_TIMER32_CHANNEL_CaptureEdgeTypeDef captureEdge);
HAL_StatusTypeDef HAL_Timer32_Channel_Noise_Set(TIMER32_CHANNEL_HandleTypeDef *timerChannel, uint8_t noise);
```

Устанавливают в регистре `CNTRL` канала соответственно: инверсию ШИМ (бит 8), режим (биты 5–6), фронт захвата (бит 4), фильтр помех (бит 0). Значения сохраняются в дескрипторе.

```c
HAL_StatusTypeDef HAL_Timer32_Channel_OCR_Set(TIMER32_CHANNEL_HandleTypeDef *timerChannel, uint32_t OCR);
HAL_StatusTypeDef HAL_Timer32_Channel_ICR_Set(TIMER32_CHANNEL_HandleTypeDef *timerChannel, uint32_t ICR);
HAL_StatusTypeDef HAL_Timer32_Channel_ICR_Clear(TIMER32_CHANNEL_HandleTypeDef *timerChannel);
```

- `OCR_Set` — записать значение сравнения канала (регистр `OCR`), сохранить в дескриптор.
- `ICR_Set` — записать регистр `ICR` канала.
- `ICR_Clear` — записать ноль в `ICR` (очистка). Значение захвата читается функцией `HAL_Timer32_Channel_ICR_Get` (см. 2.4).

### 2.8. Прерывания Timer32

- Флаги событий — регистр `INT_FLAGS` (только чтение): переполнение (бит 0), недобег (бит 1), захват канала (биты 2…5), сравнение канала (биты 6…9).
- Разрешение — регистр `INT_MASK` (функции `HAL_Timer32_InterruptMask_Set/Clear`, а также маски в `*_Start_IT`/`*_Stop_IT`).
- Сброс флагов — запись в `INT_CLEAR`: по маске (`HAL_Timer32_InterruptFlags_ClearMask`) или всех сразу (`HAL_Timer32_InterruptFlags_Clear`, маска `0x3FF`).
- Линии EPIC: `HAL_EPIC_TIMER32_0_MASK`, `HAL_EPIC_TIMER32_1_MASK`, `HAL_EPIC_TIMER32_2_MASK`; проверка `EPIC_CHECK_TIMER32_0()` и аналогичные.
- **Готового обработчика прерываний Timer32 в модуле нет** — обработчик прикладного кода должен самостоятельно проверять `INT_FLAGS`, сбрасывать флаги через `INT_CLEAR` и читать захваченные значения из `ICR` каналов.

### 2.9. Функции системного времени на Timer32

Внутренний объект-обработчик `HAL_Time_TIM32_Handler` содержит: дескриптор `tim32`, `presc` (произведение делителей AHB и APB), `pt` (предделитель таймера).

#### `HAL_Time_TIM32_Init`

```c
void HAL_Time_TIM32_Init(TIMER32_TypeDef* timer);
```

Инициализация 32-р таймера в качестве системных часов. `timer` — `TIMER32_0`, `TIMER32_1` или `TIMER32_2`.

- `Top = 0xFFFFFFFF`, источник `TIMER32_SOURCE_PRESCALER`, режим счета `TIMER32_COUNTMODE_FORWARD`.
- Вычисление предделителя: `clock_freq = HAL_PCC_GetSysClockFreq()`; `presc = (PM->DIV_AHB + 1) * (PM->DIV_APB_M + 1)` для `TIMER32_0` («TIMER32_0 тактируется от APB_M, а не APB_P»), иначе `(PM->DIV_AHB + 1) * (PM->DIV_APB_P + 1)`. Если `clock_freq` не делится на `presc * 1000000` — `pt = 1`; иначе `pt_raw = clock_freq / (presc * 1000000)`: если `pt_raw < 2`, то `pt = 1`, иначе `pt = pt_raw`. В регистр предделителя записывается `pt - 1`.
- Далее: `HAL_Timer32_Init`, очистка счетчика (`HAL_Timer32_Value_Clear`), запуск (`HAL_Timer32_Start`).
- Предупреждения из комментариев: после инициализации не рекомендуется изменять делители AHB, APB_P и APB_M; при изменении делителей или смене источника тактирования требуется переинициализация, прежнее значение системного времени потеряется. Минимальное время переполнения системных часов — 4295 с.

#### Чтение времени и задержки

```c
uint32_t HAL_Time_TIM32_Micros();
uint32_t HAL_Time_TIM32_Millis();
void HAL_Time_TIM32_DelayUs(uint32_t time_us);
void HAL_Time_TIM32_DelayMs(uint32_t time_ms);
```

- `Micros`: `VALUE * (1000000 * presc * pt) / clock_freq` (промежуточная арифметика в 64 бита, результат `uint32_t`).
- `Millis`: то же с множителем 1000 (в комментарии к функции опечатка — написано «в микросекундах»).
- `DelayUs`/`DelayMs`: блокирующие циклы ожидания по разности меток, как и у Timer16. Прерывания для работы задержек не используются — счетчик читается напрямую.

### 2.10. Отличия Timer32 от Timer16 (сводно, по коду)

| Признак | Timer16 | Timer32 |
|---|---|---|
| Разрядность счетчика | 16 бит (ARR/CMP/CNT) | 32 бита (VALUE/TOP/PRESCALER) |
| Каналы | нет | 4 канала у TIMER32_1 и TIMER32_2 (сравнение, захват, ШИМ) |
| Захват (capture) | нет | есть (режим канала + фронт + фильтр) |
| ШИМ | генерация волновой формы на одном выводе Output | по каналам, с инверсией |
| Энкодер | есть | нет |
| Триггерный запуск, time-out, фильтры глиттов | есть | нет (у каналов есть только фильтр `Noise`) |
| Предделитель | 3 бита, деление 1…128 | 32 бита, деление `Prescaler + 1` |
| Возврат функций | `void` | часто `HAL_StatusTypeDef` (`HAL_OK`/`HAL_ERROR`/`HAL_TIMEOUT`) |
| Ожидание событий | циклы `while` без тайм-аута | inline-функции с параметром `timeout` и возвратом `HAL_TIMEOUT` |
| Системное время | через прерывания по переполнению (ARRM), тики в ПО | прямое чтение 32-битного счетчика, прерывания не нужны |

---

## 3. RTC (модуль mik32_hal_rtc)

### 3.1. Назначение

RTC (Real-Time Clock) — часы реального времени с:

- текущими датой и временем (секунды, минуты, часы, день недели; в регистрах поддерживаются и десятые доли секунды — поле `TOS`, но см. замечания ниже);
- **будильником** с независимой настройкой времени и даты и масками сравнения по отдельным полям (часы/минуты/секунды/день недели; число/месяц/год/век);
- флагом срабатывания будильника `ALRM` и разрешением прерывания `INTE` в регистре `CTRL`;
- 16 резервными (backup) регистрами `REG[16]` в `RTC_TypeDef` (функций доступа к ним в модуле нет);
- сбросом модуля через контроллер пробуждения: макрос `__HAL_RTC_RESET()` пишет в `WU->RTC_CONTROL` (`RESET_SET`, затем `RESET_CLEAR`).

Единственный экземпляр; линия прерывания EPIC — индекс 15 (`HAL_EPIC_RTC_MASK`, `EPIC_CHECK_RTC()`).

Регистры (`RTC_TypeDef`, `shared/periphery/rtc.h`): `TIME` (объединение битовых полей: `TOS:4, S:4, TS:3, M:4, TM:3, H:4, TH:2, DOW:3`), `DATE`, `TALRM` (время будильника + маски), `DALRM` (дата будильника + маски), `CTRL`, `_space[3]`, `REG[16]`.

Биты `CTRL`: `EN` (31) — включение модуля; `ALRM` (30) — флаг будильника; `INTE` (29) — разрешение прерывания будильника; `FLAG` (28) — флаг завершения записи/синхронизации; `RESET_STROBE` (27).

Биты масок сравнения будильника: `TALRM` — `CDOW` (31, день недели), `CH` (30, часы), `CM` (29, минуты), `CS` (28, секунды), `CTOS` (27, десятые секунды); `DALRM` — `CC` (30, век), `CY` (29, год), `CM` (28, месяц), `CD` (27, число).

### 3.2. Конфигурация: структуры

#### `RTC_IRQnTypeDef` — прерывания RTC

| Поле | Тип | Назначение |
|---|---|---|
| `Alarm` | `uint8_t` | Разрешение прерывания при наличии установленного бита ALRM (`RTC_ALARM_IRQ_DISABLE`/`RTC_ALARM_IRQ_ENABLE`) |

#### `RTC_HandleTypeDef` — настройки RTC

| Поле | Тип | Назначение |
|---|---|---|
| `Instance` | `RTC_TypeDef *` | Базовый адрес регистров RTC |
| `Interrupts` | `RTC_IRQnTypeDef` | Прерывания RTC |

#### `RTC_TimeTypeDef` — время и день недели

| Поле | Тип | Диапазон | Назначение |
|---|---|---|---|
| `Dow` | `uint8_t` | 1…7 | День недели (`RTC_WEEKDAY_*`) |
| `Hours` | `uint8_t` | 0…23 | Часы |
| `Minutes` | `uint8_t` | 0…59 | Минуты |
| `Seconds` | `uint8_t` | 0…59 | Секунды |

#### `RTC_DateTypeDef` — дата

| Поле | Тип | Диапазон | Назначение |
|---|---|---|---|
| `Century` | `uint8_t` | 0…99 | Век (в комментарии заголовка опечатка: подписано «Секунды») |
| `Day` | `uint8_t` | 1…31 | Число |
| `Month` | `uint8_t` | 1…12 | Месяц (`RTC_MONTH_*`; в комментарии заголовка к полям Month/Year попало имя «Variable: Day») |
| `Year` | `uint8_t` | 0…99 | Год |

#### `RTC_AlarmTypeDef` — дата и время будильника

| Поле | Тип | Назначение |
|---|---|---|
| `AlarmTime` | `RTC_TimeTypeDef` | Время и день недели будильника |
| `AlarmDate` | `RTC_DateTypeDef` | Дата будильника |
| `MaskAlarmTime` | `uint32_t` | Маска сравнений будильника по времени (OR-является к значению `TALRM`) |
| `MaskAlarmDate` | `uint32_t` | Маска сравнений будильника по дате (OR-является к значению `DALRM`) |

### 3.3. Таблицы #define (полные)

#### Месяцы

| Макрос | Значение |
|---|---|
| `RTC_MONTH_JANUARY` | 1 (Январь) |
| `RTC_MONTH_FEBRUARY` | 2 (Февраль) |
| `RTC_MONTH_MARCH` | 3 (Март) |
| `RTC_MONTH_APRIL` | 4 (Апрель) |
| `RTC_MONTH_MAY` | 5 (Май) |
| `RTC_MONTH_JUNE` | 6 (Июнь) |
| `RTC_MONTH_JULY` | 7 (Июль) |
| `RTC_MONTH_AUGUST` | 8 (Август) |
| `RTC_MONTH_SEPTEMBER` | 9 (Сентябрь) |
| `RTC_MONTH_OCTOBER` | 10 (Октябрь) |
| `RTC_MONTH_NOVEMBER` | 11 (Ноябрь) |
| `RTC_MONTH_DECEMBER` | 12 (Декабрь) |

#### День недели

| Макрос | Значение |
|---|---|
| `RTC_WEEKDAY_MONDAY` | 1 (Понедельник) |
| `RTC_WEEKDAY_TUESDAY` | 2 (Вторник) |
| `RTC_WEEKDAY_WEDNESDAY` | 3 (Среда) |
| `RTC_WEEKDAY_THURSDAY` | 4 (Четверг) |
| `RTC_WEEKDAY_FRIDAY` | 5 (Пятница) |
| `RTC_WEEKDAY_SATURDAY` | 6 (Суббота) |
| `RTC_WEEKDAY_SUNDAY` | 7 (Воскресенье) |

#### Прерывание будильника и сброс

| Макрос | Значение | Назначение |
|---|---|---|
| `RTC_ALARM_IRQ_DISABLE` | 0 | Запретить прерывание Alarm |
| `RTC_ALARM_IRQ_ENABLE` | 1 | Разрешить прерывание Alarm |
| `__HAL_RTC_RESET()` | — | Сброс RTC: запись `WU_RTC_CONTROL_RESET_SET_M`, затем `WU_RTC_CONTROL_RESET_CLEAR_M` в `WU->RTC_CONTROL` |

### 3.4. Функции

#### `HAL_RTC_MspInit`

```c
__attribute__((weak)) void HAL_RTC_MspInit(RTC_HandleTypeDef* hrtc);
```

Weak-функция: включает тактирование модуля (`__HAL_PCC_RTC_CLK_ENABLE()`). GPIO не настраивает.

#### `HAL_RTC_WaitFlag`

```c
void HAL_RTC_WaitFlag(RTC_HandleTypeDef *hrtc);
```

Ожидать после записи в регистр RTC установку флага `FLAG` (`CTRL.FLAG`) в 0.

- Из комментария: «Сигнал проведения синхронизации между тактовыми доменами. После записи в любой регистр и пока данный флаг читается равным 1, запрещено выполнять любую новую запись».
- Реализация: цикл на 10000 итераций с проверкой `CTRL.FLAG == 0` (при выполнении — быстрый выход); если флаг не обнулился, далее выполняется **бесконечное** ожидание `while (CTRL.FLAG)`. Под определением `MIK32_RTC_DEBUG` после выхода из цикла выводится сообщение «Ожидание установки CTRL.FLAG в 0 превышено».
- Возврат: `void`.

#### `HAL_RTC_Disable` / `HAL_RTC_Enable`

```c
void HAL_RTC_Disable(RTC_HandleTypeDef *hrtc);
void HAL_RTC_Enable(RTC_HandleTypeDef *hrtc);
```

- `Disable` — сбросить бит `EN` в регистре `CTRL` («Для записи даты нужно сбросить бит EN в регистре CTRL»), затем `HAL_RTC_WaitFlag`.
- `Enable` — установить бит `EN` («Установка бита EN включает модуль RTC»), затем `HAL_RTC_WaitFlag`.
- Особенность реализации: обе функции работают с **глобальным указателем `RTC`**, а не с `hrtc->Instance` (параметр `hrtc` используется только для `WaitFlag`). Возврат: `void`.

#### `HAL_RTC_SetTime`

```c
void HAL_RTC_SetTime(RTC_HandleTypeDef *hrtc, RTC_TimeTypeDef *sTime);
```

Установить время и день недели RTC в соответствии с параметрами `sTime`.

- Значения распаковываются на десятки/единицы и упаковываются в регистр `TIME`: `DOW` (биты 24…), `TH` — десятки часов, `H` — единицы часов, `TM`/`M` — десятки/единицы минут, `TS`/`S` — десятки/единицы секунд; поле десятых долей секунды `TOS` всегда записывается нулем.
- После записи вызывается `HAL_RTC_WaitFlag`. Под `MIK32_RTC_DEBUG` выводится «Установка времени RTC». Возврат: `void`.

#### `HAL_RTC_SetDate`

```c
void HAL_RTC_SetDate(RTC_HandleTypeDef *hrtc, RTC_DateTypeDef *sDate);
```

Установить дату в соответствии с параметрами `sDate`. Аналогично времени: поле Century раскладывается на `TC` (десятки века) и `C` (единицы века), Year — на `TY`/`Y`, Month — на `TM`/`M`, Day — на `TD`/`D`; результат записывается в регистр `DATE`, затем `HAL_RTC_WaitFlag`. Возврат: `void`.

#### `HAL_RTC_Alarm_SetTime` / `HAL_RTC_Alarm_SetDate`

```c
void HAL_RTC_Alarm_SetTime(RTC_HandleTypeDef *hrtc, RTC_AlarmTypeDef *sAlarm);
void HAL_RTC_Alarm_SetDate(RTC_HandleTypeDef *hrtc, RTC_AlarmTypeDef *sAlarm);
```

- `Alarm_SetTime` — установить время будильника из `sAlarm->AlarmTime`; значение OR-является с `sAlarm->MaskAlarmTime` и записывается в регистр `TALRM`; затем `HAL_RTC_WaitFlag`.
- `Alarm_SetDate` — установить дату будильника из `sAlarm->AlarmDate`; OR-является с `sAlarm->MaskAlarmDate`, запись в `DALRM`; затем `HAL_RTC_WaitFlag`.
- Маски позволяют исключать из сравнения отдельные поля будильника (биты масок см. в 3.1). Возврат: `void`.

#### `HAL_RTC_SetAlarm`

```c
void HAL_RTC_SetAlarm(RTC_HandleTypeDef *hrtc, RTC_AlarmTypeDef *sAlarm);
```

Установить дату и время будильника: вызывает `HAL_RTC_Alarm_SetTime` и `HAL_RTC_Alarm_SetDate`. Возврат: `void`.

#### `HAL_RTC_AlarmDisable`

```c
void HAL_RTC_AlarmDisable(RTC_HandleTypeDef *hrtc);
```

Запретить все сравнения будильника: из `TALRM` сбрасываются биты `CS | CM | CH | CDOW` (секунды, минуты, часы, день недели), из `DALRM` — `CD | CM | CY | CC` (число, месяц, год, век); после каждой записи — `HAL_RTC_WaitFlag`. Возврат: `void`.

#### `HAL_RTC_ClearAlrmFlag` / `HAL_RTC_GetAlrmFlag`

```c
void HAL_RTC_ClearAlrmFlag(RTC_HandleTypeDef *hrtc);
int  HAL_RTC_GetAlrmFlag(RTC_HandleTypeDef *hrtc);
```

- `ClearAlrmFlag` — сбросить флаг будильника `ALRM` в регистре `CTRL`, затем `HAL_RTC_WaitFlag`. Возврат: `void`.
- `GetAlrmFlag` — получить значение флага будильника `ALRM` (0 или 1). (В комментарии к функции в разделе «Returns» ошибочно указано `void`, фактически возвращается `int`.)

#### `HAL_RTC_GetDate` / `HAL_RTC_GetTime`

```c
RTC_DateTypeDef HAL_RTC_GetDate(RTC_HandleTypeDef *hrtc);
RTC_TimeTypeDef HAL_RTC_GetTime(RTC_HandleTypeDef *hrtc);
```

- `GetDate` — получить текущую дату RTC: читает регистр `DATE`, распаковывает поля (десятки/единицы: `Century = TC*10 + C`, `Year = TY*10 + Y`, `Month = TM*10 + M`, `Day = TD*10 + D`) и возвращает структуру **по значению**. Под `MIK32_RTC_DEBUG` выводит век и дату.
- `GetTime` — получить текущее время RTC: читает раздельные регистры-поля `DOW`, `TH`, `H`, `TM`, `M`, `TS`, `S` и возвращает `RTC_TimeTypeDef` **по значению** (`Hours = TH*10 + H` и т.д.). Поле десятых долей секунды не читается. Вызов `HAL_RTC_WaitFlag` отсутствует. Под `MIK32_RTC_DEBUG` выводит день недели и время.

#### `HAL_RTC_SetInterruptAlarm` / `HAL_RTC_InterruptInit` / `HAL_RTC_GetINTE`

```c
void HAL_RTC_SetInterruptAlarm(RTC_HandleTypeDef *hrtc, uint32_t InterruptEnable);
void HAL_RTC_InterruptInit(RTC_HandleTypeDef *hrtc);
int  HAL_RTC_GetINTE(RTC_HandleTypeDef *hrtc);
```

- `SetInterruptAlarm` — задать разрешение прерывания будильника (`InterruptEnable`: `RTC_ALARM_IRQ_DISABLE` или `RTC_ALARM_IRQ_ENABLE`): сохраняет в `hrtc->Interrupts.Alarm`, записывает бит `INTE` в `CTRL`, затем `HAL_RTC_WaitFlag`. Возврат: `void`.
- `InterruptInit` — инициализировать прерывания RTC в соответствии с настройками `hrtc`: вызывает `HAL_RTC_SetInterruptAlarm(hrtc, hrtc->Interrupts.Alarm)`. Возврат: `void`.
- `GetINTE` — получить текущее значение бита разрешения прерывания Alarm `INTE` (0/1). Возврат: `int`.

### 3.5. Прерывания RTC

- Единственное прерывание — по срабатыванию будильника: бит `ALRM` (флаг) и `INTE` (разрешение) в регистре `CTRL`.
- Порядок настройки: `HAL_RTC_SetAlarm` (время/дата/маски) → `HAL_RTC_SetInterruptAlarm(hrtc, RTC_ALARM_IRQ_ENABLE)` (или `HAL_RTC_InterruptInit` при заполненном `hrtc->Interrupts.Alarm`) → разрешение линии в EPIC (`HAL_EPIC_RTC_MASK`) → в обработчике проверка `EPIC_CHECK_RTC()`, чтение `HAL_RTC_GetAlrmFlag()` и сброс `HAL_RTC_ClearAlrmFlag()`.
- **Готового обработчика прерывания RTC в модуле нет** — только настройка флага/разрешения и очистка; обработчик прикладного кода пишется пользователем.

---

## 4. Особенности и ограничения

Всё перечисленное ниже извлечено из кода и комментариев модулей.

### 4.1. Timer16

1. **Запись в `CFGR` только при выключенном таймере.** Практически все конфигурирующие функции (`SetActiveEdge`, `SetSourceClock`, `SetCountMode`, `SetPreload`, `SelectTrigger`, `SetTriggerEdge`, `SetTimeOut`, `SetFilterExternalClock`, `SetFilterTrigger`, `SetEncoderMode`, `WaveformPolarity`, `SetPrescaler`) сначала вызывают `HAL_Timer16_Disable` — в комментариях везде повторяется «При использовании данной функции таймер выключается. Это необходимо для записи в регистр CFGR». После конфигурации таймер нужно включить заново (`HAL_Timer16_Enable` или функции запуска).
2. **ARR всегда должно быть больше CMP** (предупреждение в комментариях к `SetARR` и `SetCMP`); `Compare` — от 0 до 65534.
3. **Функции запуска с ШИМ** (`StartPWM`, `StartOneShot`, `StartSetOnes` и их IT-версии) записывают CMP и ARR только при `Period >= Compare`; иначе запись просто не выполняется — ошибки не возвращаются.
4. **`HAL_Timer16_Init` не применяет режим энкодера** из дескриптора (`SetEncoderMode` закомментирован), не включает таймер и не задаёт ARR (тоже закомментировано). Энкодер включается только через `HAL_Timer16_Encoder_Start(_IT)`.
5. **Ожидания `WaitARROK`, `WaitCMPOK`, `WaitCMP`, `WaitTrigger` — блокирующие, без тайм-аута.** При этом `SetARR`/`SetCMP` ожидают `ARROK`/`CMPOK` только если прерывание соответствующего имени не разрешено в `IER` (иначе расчёт на асинхронную обработку прерыванием).
6. **Ограничения режима энкодера** (комментарий к `SetEncoderMode`): только внутренний источник синхронизации; частота сигналов на Input1 и Input2 не выше частоты внутреннего генератора, делённой на 4; предделитель должен быть равен 1.
7. **Ограничения внешнего тактирования/активного фронта** (комментарии к `SetActiveEdge`, `SetCountMode`): при обоих активных фронтах нужен внутренний тактовый сигнал частотой минимум в 4 раза выше внешнего; при тактировании от Input1 счётчик обновляется либо по нарастающему, либо по спадающему фронту, но не по обоим одновременно.
8. **Фильтры требуют внутреннего такта** (комментарии к функциям фильтров): без внутреннего источника синхронизации цифровой фильтр должен быть деактивирован.
9. **Системное время:** минимальное время переполнения — 4295 с; не рекомендуется менять делители AHB/APB_P/APB_M и запрещать глобальные прерывания после `HAL_Time_TIM16_Init` (иначе задержки могут зависнуть, а время — потеряться при переинициализации).
10. **`HAL_Timer16_GetTick()` не предоставляется** (закомментирована в заголовке и исходнике).
11. **`HAL_Timer16_InterruptInit` объявлена, но не реализована** ни в одном файле SDK.
12. Мелкие неточности комментариев: у `HAL_Timer16_SetInterruptUP` в описании указано «при смене направления с вверх на вниз» (вероятно, опечатка — должно быть «с вниз на вверх»); у `HAL_Timer16_SetFilterTrigger` упоминается «LPTIM» (чужое имя модуля).

### 4.2. Timer32

1. **`TIMER32_0` не имеет каналов:** все каналные функции (`Channel_Init`, `Channel_DeInit`, `Channel_Enable/Disable`, `PWM_Invert_Set`, `Mode_Set`, `CaptureEdge_Set`, `OCR_Set`, `ICR_Set`, `ICR_Clear`, `Noise_Set`, а также `PWM/Compare/Capture_Start_IT`) для него возвращают `HAL_ERROR`.
2. **Предделитель 32-битный, деление равно `Prescaler + 1`** (комментарий к полю структуры); в функциях системного времени в регистр записывается `pt - 1`.
3. **Источник `TIMER32_SOURCE_PRESCALER` не обрабатывается явно** — case закомментирован; таймер остаётся на hclk (APB-такт), который выставляется в начале `HAL_Timer32_Source_Set`.
4. **`HAL_Timer32_InterruptMask_Set` выполняет побитовое ИЛИ**, поэтому вызов `HAL_Timer32_InterruptMask_Set(timer, 0)` внутри `HAL_Timer32_Init` не обнуляет маску, а `HAL_Timer32_Init` не гарантирует чистую маску прерываний. Для гарантированного сброса используйте `HAL_Timer32_InterruptMask_Clear`.
5. **Несоответствия комментариев и кода:** в `Base_Stop_IT`, `PWM_Stop_IT`, `Compare_Stop_IT`, `Capture_Stop_IT`, `Stop_IT` комментарии говорят «Включить прерывание по переполнению»/«Запустить счет», тогда как код маску снимает и счет останавливает; у `HAL_Time_TIM32_Millis` в комментарии указано «в микросекундах».
6. **`TIMER32_TIMEOUT` (10000000)** определен в заголовке, но в коде модуля не используется; функции ожидания используют параметр `timeout` как число итераций.
7. **Готового обработчика прерываний Timer32 нет** — в отличие от Timer16, где для системного времени реализован `HAL_Time_TIM16_InterruptHandler`.
8. Системное время Timer32 не использует прерывания (счётчик 32-битный, читается напрямую), поэтому, в отличие от Timer16, не зависит от глобального разрешения прерываний; предупреждение о минимальном времени переполнения 4295 с присутствует в комментарии к `HAL_Time_TIM32_Init`.

### 4.3. RTC

1. **Синхронизация доменов:** после записи в любой регистр RTC нельзя выполнять новую запись, пока флаг `CTRL.FLAG` равен 1 (комментарий к `HAL_RTC_WaitFlag`); все записи в TIME/DATE/TALRM/DALRM/CTRL сопровождаются ожиданием `HAL_RTC_WaitFlag`.
2. **`HAL_RTC_WaitFlag` может ждать бесконечно:** первые 10000 итераций — быстрая проверка, затем неограниченный цикл ожидания сброса флага. Аппаратного тайм-аута нет.
3. **`HAL_RTC_Disable`/`HAL_RTC_Enable` обращаются к глобальному регистру `RTC`**, а не к `hrtc->Instance` (параметр используется только для `WaitFlag`).
4. **Запись даты возможна только при сброшенном бите `EN`** (комментарий в `HAL_RTC_Disable`: «Для записи даты нужно сбросить бит EN в регистре CTRL»).
5. **Десятые доли секунды (`TOS`)** есть в регистре `TIME` (поле 4 бита) и в маске `TALRM.CTOS`, но `HAL_RTC_SetTime` всегда записывает `TOS = 0`, а `HAL_RTC_GetTime` его не читает.
6. **Резервные регистры `REG[16]`** присутствуют в `RTC_TypeDef`, но функций доступа к ним в модуле RTC нет.
7. **Единственное прерывание — будильник** (`ALRM`/`INTE`); готового обработчика прерывания в модуле нет.
8. Опечатки в комментариях заголовка: поле `Century` структуры `RTC_DateTypeDef` описано как «Секунды»; к полям `Month` и `Year` относится имя «Variable: Day»; у `HAL_RTC_GetAlrmFlag` и `HAL_RTC_GetTime` в разделе «Returns» указаны типы, не соответствующие фактическим (`void` / `RTC_DateTypeDef` для функции времени).

### 4.4. Общее

1. Все три модуля используют контроллер прерываний EPIC: маски `HAL_EPIC_TIMER16_0/1/2_MASK`, `HAL_EPIC_TIMER32_0/1/2_MASK`, `HAL_EPIC_RTC_MASK`; проверка источника — макросы `EPIC_CHECK_*`.
2. MspInit-функции всех трёх модулей объявлены как `__attribute__((weak))` и могут быть переопределены прикладным кодом.
3. Тактирование модулей включается через PCC: `__HAL_PCC_TIMER16_0/1/2_CLK_ENABLE()`, `__HAL_PCC_TIMER32_0/1/2_CLK_ENABLE()`, `__HAL_PCC_RTC_CLK_ENABLE()`.
4. Выбор внутренних источников тактирования Timer16 и Timer32 выполняется через регистр `PM->TIMER_CFG` (Power Manager) — соответствующие поля-мультиплексоры для каждого таймера.

