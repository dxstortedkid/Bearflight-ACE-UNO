# GPIO, прерывания и системный таймер

Раздел описывает модули HAL микроконтроллера MIK32V2 (К1948ВК018, АО «Микрон») в составе framework-mik32v2-sdk v0.3.0: GPIO и его прерывания, контроллер прерываний EPIC, карту выводов и системный таймер ядра SCR1.

Источники (описание построено только по коду и комментариям в нём):
- `packages/framework-mik32v2-sdk/hal/peripherals/Include/mik32_hal_gpio.h`, `.../Source/mik32_hal_gpio.c`
- `packages/framework-mik32v2-sdk/hal/peripherals/Include/mik32_hal_irq.h`, `.../Source/mik32_hal_irq.c`
- `packages/framework-mik32v2-sdk/hal/core/Include/mik32_hal_scr1_timer.h`, `.../Source/mik32_hal_scr1_timer.c`
- `packages/framework-mik32v2-sdk/shared/include/mik32_pinmap.h`
- `packages/framework-mik32v2-sdk/shared/periphery/gpio.h`, `gpio_irq.h`, `pad_config.h`, `epic.h`, `scr1_timer.h`
- `packages/framework-mik32v2-sdk/shared/include/mik32_memory_map.h` (номера линий EPIC, тактирование GPIO)

Возвращаемый статус всех функций HAL описывается типом `HAL_StatusTypeDef` (`mik32_hal_def.h`):

| Значение | Код |
|---|---|
| `HAL_OK` | `0x00U` |
| `HAL_ERROR` | `0x01U` |
| `HAL_BUSY` | `0x02U` |
| `HAL_TIMEOUT` | `0x03U` |

## 1. GPIO (модуль mik32_hal_gpio)

### 1.1. Назначение и возможности

Модуль `mik32_hal_gpio` обеспечивает:

- конфигурацию выводов трёх портов (`GPIO_0`, `GPIO_1`, `GPIO_2`): режим работы, внутренняя подтяжка, нагрузочная способность драйвера — через регистры блока `PAD_CONFIG`;
- настройку направления (вход/выход) для выводов в режиме GPIO;
- чтение состояния выводов, запись и переключение логического уровня;
- настройку восьми линий внешних прерываний GPIO: выбор входа мультиплексора линии, режима прерывания (низкий/высокий уровень, спад, фронт, любое изменение уровня);
- чтение состояния и флага срабатывания линии прерывания, сброс регистра прерываний.

### 1.2. Аппаратные структуры

Блок конфигурации выводов — `PAD_CONFIG_TypeDef` (`shared/periphery/pad_config.h`), у каждого порта 0..2 есть три регистра по 32 бита (по 2 бита на каждый из 16 выводов):

| Регистр | Назначение (из кода/enum-ов HAL) |
|---|---|
| `PORT_x_CFG` | режим вывода (2 бита на вывод: `Mode & 0b11`) |
| `PORT_x_DS` | нагрузочная способность драйвера (2 бита на вывод) |
| `PORT_x_PUPD` | подтяжка (2 бита на вывод) |

Макросы работы с полями:
- `PAD_CONFIG_PIN_M(pin)` = `(0b11 << ((pin) << 1))` — маска поля вывода;
- `PAD_CONFIG_PIN(pin, value)` = `((value) << ((pin) << 1))` — поле вывода со значением.

Регистры порта — `GPIO_TypeDef` (`shared/periphery/gpio.h`):

| Смещение | Регистр | Описание по коду |
|---|---|---|
| 0x00 | `SET` / `STATE` (union) | `SET` — установка единиц на выходе; `STATE` — текущее состояние (чтение) |
| 0x04 | `CLEAR` | сброс нулей на выходе |
| 0x08 | `DIRECTION_OUT` | конфигурация вывода как выход (запись 1 в нужных разрядах) |
| 0x0C | `DIRECTION_IN` | конфигурация вывода как вход |
| 0x10 | `OUTPUT` / `OUTPUT_` (union) | значение выхода (используется в `HAL_GPIO_TogglePin` через `OUTPUT_^=`) |
| 0x14 | `CONTROL` | в examined-коде HAL не используется |

Регистры прерываний GPIO — `GPIO_IRQ_TypeDef` (`shared/periphery/gpio_irq.h`): `STATE`, `LINE_MUX`, `INTERRUPT`, `ENABLE_SET`, `ENABLE_CLEAR`, `EDGE`, `LEVEL`, `LEVEL_SET`, `LEVEL_CLEAR`, `ANY_EDGE_SET`, `ANY_EDGE_CLEAR`, `CLEAR`.

Макросы (`gpio_irq.h`):
- `GPIO_IRQ_LINE_M(line_num)` = `(1 << (line_num))` — маска линии;
- `GPIO_IRQ_LINE_MUX_M(line_num)` = `(0xF << ((line_num) << 2))` — маска 4 бит номера входа мультиплексора линии;
- `GPIO_IRQ_LINE_MUX(mux, line_num)` = `(((mux) << ((line_num) << 2)) & GPIO_IRQ_LINE_MUX_M(line_num))` — сборка поля мультиплексора.

### 1.3. Перечисления, макросы и псевдонимы

#### Битовые позиции режима прерывания (`mik32_hal_gpio.h`)

| Макрос | Значение | Назначение (комментарий из кода) |
|---|---|---|
| `GPIO_MODE_BIT_LEVEL_S` | 0 | Позиция бита для режима LEVEL_SET (тип прерывания по уровню низкий/высокий или по событию фронт/спад) |
| `GPIO_MODE_BIT_EDGE_S` | 1 | Позиция бита для режима EDGE (тип прерывания уровень или событие) |
| `GPIO_MODE_BIT_ANYEDGE_S` | 2 | Позиция бита для режима ANYEDGE (режим прерывания по любому событию фронт/спад) |
| `GPIO_MODE_BIT_LEVEL_M` | `(1 << 0)` = 0b001 | Маска для режима LEVEL_SET |
| `GPIO_MODE_BIT_EDGE_M` | `(1 << 1)` = 0b010 | Маска для режима EDGE |
| `GPIO_MODE_BIT_ANYEDGE_M` | `(1 << 2)` = 0b100 | Маска для режима ANYEDGE |
| `GPIO_IRQ_LINE_S` | 4 | Позиция номера канала (линии) в перечислениях `HAL_GPIO_Line` и `HAL_GPIO_Line_Config` |

#### Короткие псевдонимы

| Псевдоним | Разворачивается в | Назначение |
|---|---|---|
| `__LOW` | `GPIO_PIN_LOW` | Низкий выходной уровень GPIO |
| `__HIGH` | `GPIO_PIN_HIGH` | Высокий выходной уровень GPIO |
| `__INPUT` | `HAL_GPIO_MODE_GPIO_INPUT` | Режим вывода — GPIO. Вход |
| `__OUTPUT` | `HAL_GPIO_MODE_GPIO_OUTPUT` | Режим вывода — GPIO. Выход |
| `__PULL_NONE` | `HAL_GPIO_PULL_NONE` | Подтяжка не подключается |
| `__PULL_UP` | `HAL_GPIO_PULL_UP` | Подтяжка к питанию |
| `__PULL_DOWN` | `HAL_GPIO_PULL_DOWN` | Подтяжка к земле |
| `__DS_2MA` | `HAL_GPIO_DS_2MA` | Режим драйвера 2 мА |
| `__DS_4MA` | `HAL_GPIO_DS_4MA` | Режим драйвера 4 мА |
| `__DS_8MA` | `HAL_GPIO_DS_8MA` | Режим драйвера 8 мА |

#### `HAL_PinsTypeDef` — маска выводов (полностью)

| Значение | Код | Назначение |
|---|---|---|
| `GPIO_PIN_0` | `1 << 0` | Выбран пин 0 |
| `GPIO_PIN_1` | `1 << 1` | Выбран пин 1 |
| `GPIO_PIN_2` | `1 << 2` | Выбран пин 2 |
| `GPIO_PIN_3` | `1 << 3` | Выбран пин 3 |
| `GPIO_PIN_4` | `1 << 4` | Выбран пин 4 |
| `GPIO_PIN_5` | `1 << 5` | Выбран пин 5 |
| `GPIO_PIN_6` | `1 << 6` | Выбран пин 6 |
| `GPIO_PIN_7` | `1 << 7` | Выбран пин 7 |
| `GPIO_PIN_8` | `1 << 8` | Выбран пин 8 |
| `GPIO_PIN_9` | `1 << 9` | Выбран пин 9 |
| `GPIO_PIN_10` | `1 << 10` | Выбран пин 10 |
| `GPIO_PIN_11` | `1 << 11` | Выбран пин 11 |
| `GPIO_PIN_12` | `1 << 12` | Выбран пин 12 |
| `GPIO_PIN_13` | `1 << 13` | Выбран пин 13 |
| `GPIO_PIN_14` | `1 << 14` | Выбран пин 14 |
| `GPIO_PIN_15` | `1 << 15` | Выбран пин 15 |
| `GPIO_PIN_ALL` | `0xFFFF` | Выбраны все пины порта |

Маска может применяться и к нескольким выводам сразу (битовое ИЛИ значений таблицы).

#### `GPIO_PinState` — состояние/уровень вывода (полностью)

| Значение | Код | Назначение |
|---|---|---|
| `GPIO_PIN_LOW` | 0 | Низкий выходной уровень GPIO |
| `GPIO_PIN_HIGH` | 1 | Высокий выходной уровень GPIO |

#### `HAL_GPIO_ModeTypeDef` — режим вывода (полностью)

Значения зависят от версии микроконтроллера (`#ifdef MIK32V0` / `#else` = MIK32V2):

| Значение | MIK32V0 | MIK32V2 | Назначение |
|---|---|---|---|
| `HAL_GPIO_MODE_GPIO_INPUT` | `0b101` | `0b100` | Режим вывода — GPIO. Вход |
| `HAL_GPIO_MODE_GPIO_OUTPUT` | `0b001` | `0b000` | Режим вывода — GPIO. Выход |
| `HAL_GPIO_MODE_SERIAL` | `0b00` | `0b01` | Режим вывода — последовательный интерфейс (функция 1, PIN_AS_SERIAL) |
| `HAL_GPIO_MODE_TIMER_SERIAL` | `0b10` | `0b10` | Режим вывода — последовательный интерфейс или таймер (функция 2, PIN_AS_TIMER) |
| `HAL_GPIO_MODE_ANALOG` | `0b11` | `0b11` | Аналоговый сигнал (функция 3, PIN_AS_ANALOG) |

При записи в `PORT_x_CFG` функция `HAL_GPIO_Init` использует младшие 2 бита (`Mode & 0b11`).

#### `HAL_GPIO_PullTypeDef` — режим подтяжки (полностью)

| Значение | Код | Назначение |
|---|---|---|
| `HAL_GPIO_PULL_NONE` | `0b00` | Подтяжка не подключаются |
| `HAL_GPIO_PULL_UP` | `0b01` | Подтяжка к питанию |
| `HAL_GPIO_PULL_DOWN` | `0b10` | Подтяжка к земле |

#### `HAL_GPIO_DSTypeDef` — нагрузочная способность (полностью)

| Значение | Код | Назначение |
|---|---|---|
| `HAL_GPIO_DS_2MA` | `0b00` | Режим драйвера 2 мА |
| `HAL_GPIO_DS_4MA` | `0b01` | Режим драйвера 4 мА |
| `HAL_GPIO_DS_8MA` | `0b10` | Режим драйвера 8 мА |

#### `HAL_GPIO_Line` — линии внешних прерываний (полностью)

Номер линии хранится в битах 7:4 (`GPIO_IRQ_LINE_S` = 4):

| Значение | Код | Номер линии |
|---|---|---|
| `GPIO_LINE_0` | `0 << 4` = 0x00 | Линия прерываний 0 |
| `GPIO_LINE_1` | `1 << 4` = 0x10 | Линия прерываний 1 |
| `GPIO_LINE_2` | `2 << 4` = 0x20 | Линия прерываний 2 |
| `GPIO_LINE_3` | `3 << 4` = 0x30 | Линия прерываний 3 |
| `GPIO_LINE_4` | `4 << 4` = 0x40 | Линия прерываний 4 |
| `GPIO_LINE_5` | `5 << 4` = 0x50 | Линия прерываний 5 |
| `GPIO_LINE_6` | `6 << 4` = 0x60 | Линия прерываний 6 |
| `GPIO_LINE_7` | `7 << 4` = 0x70 | Линия прерываний 7 |

#### `HAL_GPIO_InterruptMode` — режим прерывания линии (полностью)

| Значение | Формула | Код | Назначение (комментарий из кода) |
|---|---|---|---|
| `GPIO_INT_MODE_LOW` | 0 | 0b000 | Прерывание по низкому уровню на выводе |
| `GPIO_INT_MODE_HIGH` | `GPIO_MODE_BIT_LEVEL_M` | 0b001 | Прерывание по высокому уровню на выводе |
| `GPIO_INT_MODE_FALLING` | `GPIO_MODE_BIT_EDGE_M` | 0b010 | Прерывание по смене уровня на выводе с высокого на низкий |
| `GPIO_INT_MODE_RISING` | `LEVEL_M \| EDGE_M` | 0b011 | Прерывание по смене уровня на выводе с низкого на высокий |
| `GPIO_INT_MODE_CHANGE` | `EDGE_M \| ANYEDGE_M` | 0b110 | Прерывание по изменению уровня на выводе |

Примечание из заголовка: функция инициализации `HAL_GPIO_InitInterruptLine` не включает прерывания GPIO в EPIC (см. раздел 3).

#### `HAL_GPIO_Line_Config` — настройка мультиплексора линии прерывания

Значение представляется в виде `0b0LLLMMMM`, где LLLL — номер линии (биты 7:4), MMMM — код выбранного входа мультиплексора линии (биты 3:0). Для каждой линии 0..7 определены 10 входов мультиплексора (коды 0..9). Каждое значение определено ДВАЖДЫ под двумя именами с одинаковым кодом: `GPIO_MUX_LINE_<линия>_<вход>` и `GPIO_MUX_<вход>_LINE_<линия>` (например, `GPIO_MUX_LINE_0_PORT0_0` и `GPIO_MUX_PORT0_0_LINE_0` — оба равны `0 | GPIO_LINE_0`). Поэтому ниже приведена одна таблица кодов на линию; оба имени дают одно и то же значение.

Соответствие код мультиплексора → вход (порт.вывод) для каждой из 8 линий (по комментариям в заголовке):

| Код вх. | Линия 0 | Линия 1 | Линия 2 | Линия 3 | Линия 4 | Линия 5 | Линия 6 | Линия 7 |
|---|---|---|---|---|---|---|---|---|
| 0 | PORT0_0 | PORT0_1 | PORT0_2 | PORT0_3 | PORT0_4 | PORT0_5 | PORT0_6 | PORT0_7 |
| 1 | PORT0_8 | PORT0_9 | PORT0_10 | PORT0_11 | PORT0_12 | PORT0_13 | PORT0_14 | PORT0_15 |
| 2 | PORT1_0 | PORT1_1 | PORT1_2 | PORT1_3 | PORT1_4 | PORT1_5 | PORT1_6 | PORT1_7 |
| 3 | PORT1_8 | PORT1_9 | PORT1_10 | PORT1_11 | PORT1_12 | PORT1_13 | PORT1_14 | PORT1_15 |
| 4 | PORT2_0 | PORT2_1 | PORT2_2 | PORT2_3 | PORT2_4 | PORT2_5 | PORT2_6 | PORT2_7 |
| 5 | PORT0_4 | PORT0_5 | PORT0_6 | PORT0_7 | PORT0_0 | PORT0_1 | PORT0_2 | PORT0_3 |
| 6 | PORT0_12 | PORT0_13 | PORT0_14 | PORT0_15 | PORT0_8 | PORT0_9 | PORT0_10 | PORT0_11 |
| 7 | PORT1_4 | PORT1_5 | PORT1_6 | PORT1_7 | PORT1_0 | PORT1_1 | PORT1_2 | PORT1_3 |
| 8 | PORT1_12 | PORT1_13 | PORT1_14 | PORT1_15 | PORT1_8 | PORT1_9 | PORT1_10 | PORT1_11 |
| 9 | PORT2_4 | PORT2_5 | PORT2_6 | PORT2_7 | PORT2_0 | PORT2_1 | PORT2_2 | PORT2_3 |

Полный перечень имён констант: для каждой строки таблицы и каждого имени линии существуют константы вида
`GPIO_MUX_LINE_0_PORT0_0`, `GPIO_MUX_LINE_0_PORT0_8`, `GPIO_MUX_LINE_0_PORT1_0`, `GPIO_MUX_LINE_0_PORT1_8`, `GPIO_MUX_LINE_0_PORT2_0`, `GPIO_MUX_LINE_0_PORT0_4`, `GPIO_MUX_LINE_0_PORT0_12`, `GPIO_MUX_LINE_0_PORT1_4`, `GPIO_MUX_LINE_0_PORT1_12`, `GPIO_MUX_LINE_0_PORT2_4` (линия 0), аналогично `..._LINE_1_...` (линия 1), ..., `..._LINE_7_...` (линия 7), а также зеркальные имена `GPIO_MUX_PORT0_0_LINE_0` ... `GPIO_MUX_PORT2_3_LINE_7` с теми же кодами.

### 1.4. Структура инициализации `GPIO_InitTypeDef`

Все поля:

| Поле | Тип | Назначение | Допустимые значения |
|---|---|---|---|
| `Pin` | `HAL_PinsTypeDef` | Маска выводов, к которым применяется инициализация (маска из значений таблицы 1.3) | `GPIO_PIN_0`...`GPIO_PIN_15`, `GPIO_PIN_ALL` (комбинируются ИЛИ) |
| `Mode` | `HAL_GPIO_ModeTypeDef` | Режим выводов или направление GPIO | `HAL_GPIO_MODE_GPIO_INPUT`, `HAL_GPIO_MODE_GPIO_OUTPUT`, `HAL_GPIO_MODE_SERIAL`, `HAL_GPIO_MODE_TIMER_SERIAL`, `HAL_GPIO_MODE_ANALOG` |
| `Pull` | `HAL_GPIO_PullTypeDef` | Режим подтяжки | `HAL_GPIO_PULL_NONE`, `HAL_GPIO_PULL_UP`, `HAL_GPIO_PULL_DOWN` |
| `DS` | `HAL_GPIO_DSTypeDef` | Нагрузочная способность выводов | `HAL_GPIO_DS_2MA`, `HAL_GPIO_DS_4MA`, `HAL_GPIO_DS_8MA` |

### 1.5. Функции модуля

#### `HAL_StatusTypeDef HAL_GPIO_Init(GPIO_TypeDef *GPIO_x, GPIO_InitTypeDef *GPIO_Init)`

Инициализация модуля `GPIO_x` в соответствии с параметрами в `GPIO_Init`.

- `GPIO_x` — порт GPIO (0, 1 или 2; в коде сравнивается с `GPIO_0`, `GPIO_1`, `GPIO_2`).
- `GPIO_Init` — указатель на структуру `GPIO_InitTypeDef` с конфигурацией.

Возвращает статус HAL: `HAL_OK` при успехе, `HAL_ERROR`, если передан неизвестный порт (default в `switch`).

Особенности (из кода и комментария):
- функция не включает тактирование выбранного модуля GPIO; тактирование включается, например, макросом `__HAL_PCC_GPIO_2_CLK_ENABLE` (см. `mik32_hal_pcc.h`: `PM->CLK_APB_P_SET = PM_CLOCK_APB_P_GPIO_2_M` — включить тактирование GPIO_2);
- для выводов в режиме `HAL_GPIO_MODE_GPIO_INPUT`/`HAL_GPIO_MODE_GPIO_OUTPUT` дополнительно выставляется направление: запись `1` в `DIRECTION_IN` (вход) или `DIRECTION_OUT` (выход);
- режим записывается в `PORT_x_CFG` (2 бита, `Mode & 0b11`), DS — в `PORT_x_DS`, подтяжка — в `PORT_x_PUPD`;
- функция блокирующая, работает напрямую с регистрами.

#### `HAL_StatusTypeDef HAL_GPIO_PinConfig(GPIO_TypeDef *GPIO_x, HAL_PinsTypeDef pin, HAL_GPIO_ModeTypeDef mode, HAL_GPIO_PullTypeDef pull, HAL_GPIO_DSTypeDef driveStrength)`

Инициализация модуля `GPIO_x` по отдельным параметрам (обёртка над `HAL_GPIO_Init`): заполняет локальную `GPIO_InitTypeDef` и вызывает `HAL_GPIO_Init`.

- `pin` — маска выводов порта, к которым применяются настройки;
- `mode` — режим вывода;
- `pull` — режим подтяжки вывода;
- `driveStrength` — режим нагрузочной способности.

Возвращает статус `HAL_GPIO_Init`.

#### `GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *GPIO_x, HAL_PinsTypeDef pin)`

Считывает текущее состояние выводов порта `GPIO_x`.

- `pin` — маска выводов, с которых считывание.

Возвращает `GPIO_PIN_HIGH`, если с одного или больше выводов, указанных в `pin`, считалась 1, иначе `GPIO_PIN_LOW`.

Особенность: в коде используется регистр `SET` (union с `STATE`); проверка `(GPIO_x->SET & pin) != 0`. Функция возвращает `HIGH`, если хотя бы один из выбранных выводов равен 1 (а не посимвольно по каждому пину).

#### `void HAL_GPIO_WritePin(GPIO_TypeDef *GPIO_x, HAL_PinsTypeDef pin, GPIO_PinState pinState)`

Задает логический уровень выходного сигнала для указанных выводов порта.

- `pin` — маска выводов;
- `pinState` — `GPIO_PIN_LOW` или `GPIO_PIN_HIGH`.

При `GPIO_PIN_LOW` пишет маску в `CLEAR`, иначе — в `SET`. Возвращает `void`.

#### `void HAL_GPIO_TogglePin(GPIO_TypeDef *GPIO_x, HAL_PinsTypeDef pin)`

Переключает логический уровень выходного сигнала для указанных выводов: `GPIO_x->OUTPUT_ ^= pin`. Возвращает `void`.

#### `HAL_StatusTypeDef HAL_GPIO_InitInterruptLine(HAL_GPIO_Line_Config mux, HAL_GPIO_InterruptMode mode)`

Инициализация линии внешнего прерывания GPIO.

- `mux` — настройка мультиплексора линии прерывания (`HAL_GPIO_Line_Config`);
- `mode` — режим линии прерывания (`HAL_GPIO_InterruptMode`).

Возвращает `HAL_ERROR`, если номер линии > 7, иначе `HAL_OK`.

Особенности (из кода):
- номер линии извлекается как `mux >> GPIO_IRQ_LINE_S`;
- номер линии можно получить после настройки мультиплексора: введите в `mux` `GPIO_MUX_...` — появятся варианты констант для данного вывода, далее выберите константу для доступной линии; в `mode` введите `GPIO_INT_MODE` — появятся варианты типов прерываний канала (комментарий в коде);
- функция настраивает регистр `LINE_MUX` (через программную тень `current_irq_line_mux`, см. раздел 5), `LEVEL_SET`/`LEVEL_CLEAR` (по биту LEVEL), `EDGE`/`LEVEL` (по биту EDGE), `ANY_EDGE_SET`/`ANY_EDGE_CLEAR` (по биту ANYEDGE) и разрешает линию записью в `ENABLE_SET`;
- функция не включает прерывания GPIO в EPIC (см. примечание к `HAL_GPIO_InterruptMode` и раздел 3).

#### `HAL_StatusTypeDef HAL_GPIO_DeInitInterruptLine(HAL_GPIO_Line irqLine)`

Деинициализация линии прерывания: запрещает прерывание и возвращает настройки по умолчанию для указанной линии.

- `irqLine` — номер линии (`HAL_GPIO_Line`).

Возвращает `HAL_ERROR`, если номер линии > 7, иначе `HAL_OK`. Сбрасывает `ENABLE_CLEAR`, очищает поле мультиплексора в тени и записывает в `LINE_MUX`, переводит линию в режим уровня (`LEVEL`), сбрасывает `LEVEL_CLEAR` и `ANY_EDGE_CLEAR`.

#### `uint32_t HAL_GPIO_LineInterruptState(HAL_GPIO_Line irqLine)`

Получает состояние (флаг) линии прерывания.

- `irqLine` — номер линии.

Возвращает 1, если сработало прерывание данной линии, иначе 0 (читает бит `INTERRUPT`).

#### `GPIO_PinState HAL_GPIO_LinePinState(HAL_GPIO_Line irqLine)`

Чтение логического уровня вывода, подключенного к линии прерывания.

- `irqLine` — номер линии.

Возвращает логический уровень вывода (`STATE` линии, сдвинутый на номер линии).

#### `void HAL_GPIO_ClearInterrupts()`

Сброс регистра состояния прерываний GPIO: записывает `0b11111111` в `GPIO_IRQ->CLEAR` (сбрасывает все 8 линий).

Особенность (комментарий в коде): когда срабатывает прерывание на одной из линий, в регистре `INTERRUPT` выставляется 1 в разряде соответствующей линии. После обработки прерывания необходимо сбросить данный регистр в обработчике прерывания `trap_handler()`. Если после обработки прерывания регистр не был сброшен, обработчик будет вызван снова — программа будет бесконечно вызывать обработчик.

### 1.6. PAD_CONFIG (настройка выводов)

Настройка выводов выполняется через блок `PAD_CONFIG` (`PAD_CONFIG_TypeDef`), описанный в п. 1.2. Каждый порт имеет регистры `PORT_x_CFG`, `PORT_x_DS`, `PORT_x_PUPD` (x = 0, 1, 2). Функция `HAL_GPIO_Init` выбирает нужные регистры по значению `GPIO_x` и для каждого выбранного вывода `pin` обновляет три поля по 2 бита:

- `PORT_x_CFG`: `(*port_cfg & ~PAD_CONFIG_PIN_M(pos)) | PAD_CONFIG_PIN(pos, Mode & 0b11)`;
- `PORT_x_DS`: аналогично со значением `DS`;
- `PORT_x_PUPD`: аналогично со значением `Pull`.

Вспомогательные макросы для прямого доступа к регистрам портов определены в `mik32_pinmap.h` (см. раздел 2.4): `GPIO_PORT(port)`, `PAD_CFG(port)`, `PAD_DS(port)`, `PAD_PUPD(port)`.

## 2. Карта выводов (mik32_pinmap.h)

### 2.1. Формат нумерации PORT / PIN / DIO

В файле приведена схема нумерации (комментарий в начале файла):

```
Номер порта       : 00 ... 00 | 01 ... 01 | 02 ... 02
Номер пина        : 00 01 ... 15 | 00 01 ... 15 | 00 01 ... 07
Номер вывода GPIO : 00 01 ... 15 | 16 17 ... 31 | 32 33 ... 39
```

Правила:
- три порта: `PORT0` (0), `PORT1` (1), `PORT2` (2) — макросы `PORT0`...`PORT2`;
- в порту до 16 выводов: макросы `PIN0`...`PIN15` (значения 0..15);
- сквозная нумерация выводов GPIO (DIO): **порт 0 → DIO0..DIO15, порт 1 → DIO16..DIO31, порт 2 → DIO32..DIO39** (порт 2 имеет только 8 выводов: DIO32..DIO39, пины P2.0..P2.7).

Имена портов/пинов также задаются в виде `P<порт>_<пин>` (`P0_0`...`P0_15`, `P1_0`...`P1_15`, `P2_0`...`P2_7`) — это псевдонимы соответствующих `DIOx`:

| Имя | Равно | Имя | Равно |
|---|---|---|---|
| `P0_0` | `DIO0` | `P1_0` | `DIO16` |
| `P0_1` | `DIO1` | `P1_1` | `DIO17` |
| `P0_2` | `DIO2` | `P1_2` | `DIO18` |
| `P0_3` | `DIO3` | `P1_3` | `DIO19` |
| `P0_4` | `DIO4` | `P1_4` | `DIO20` |
| `P0_5` | `DIO5` | `P1_5` | `DIO21` |
| `P0_6` | `DIO6` | `P1_6` | `DIO22` |
| `P0_7` | `DIO7` | `P1_7` | `DIO23` |
| `P0_8` | `DIO8` | `P1_8` | `DIO24` |
| `P0_9` | `DIO9` | `P1_9` | `DIO25` |
| `P0_10` | `DIO10` | `P1_10` | `DIO26` |
| `P0_11` | `DIO11` | `P1_11` | `DIO27` |
| `P0_12` | `DIO12` | `P1_12` | `DIO28` |
| `P0_13` | `DIO13` | `P1_13` | `DIO29` |
| `P0_14` | `DIO14` | `P1_14` | `DIO30` |
| `P0_15` | `DIO15` | `P1_15` | `DIO31` |
| `P2_0` | `DIO32` | `P2_4` | `DIO36` |
| `P2_1` | `DIO33` | `P2_5` | `DIO37` |
| `P2_2` | `DIO34` | `P2_6` | `DIO38` |
| `P2_3` | `DIO35` | `P2_7` | `DIO39` |

### 2.2. Таблица соответствия DIO ↔ порт.пин (все 40 выводов)

Значения `DIOx` равны номеру вывода x; соответствие порту и пину — из комментариев файла:

| DIO | Знач. | Порт.пин | DIO | Знач. | Порт.пин |
|---|---|---|---|---|---|
| `DIO0` | 0 | P0.0 | `DIO20` | 20 | P1.4 |
| `DIO1` | 1 | P0.1 | `DIO21` | 21 | P1.5 |
| `DIO2` | 2 | P0.2 | `DIO22` | 22 | P1.6 |
| `DIO3` | 3 | P0.3 | `DIO23` | 23 | P1.7 |
| `DIO4` | 4 | P0.4 | `DIO24` | 24 | P1.8 |
| `DIO5` | 5 | P0.5 | `DIO25` | 25 | P1.9 |
| `DIO6` | 6 | P0.6 | `DIO26` | 26 | P1.10 |
| `DIO7` | 7 | P0.7 | `DIO27` | 27 | P1.11 |
| `DIO8` | 8 | P0.8 | `DIO28` | 28 | P1.12 |
| `DIO9` | 9 | P0.9 | `DIO29` | 29 | P1.13 |
| `DIO10` | 10 | P0.10 | `DIO30` | 30 | P1.14 |
| `DIO11` | 11 | P0.11 | `DIO31` | 31 | P1.15 |
| `DIO12` | 12 | P0.12 | `DIO32` | 32 | P2.0 |
| `DIO13` | 13 | P0.13 | `DIO33` | 33 | P2.1 |
| `DIO14` | 14 | P0.14 | `DIO34` | 34 | P2.2 |
| `DIO15` | 15 | P0.15 | `DIO35` | 35 | P2.3 |
| `DIO16` | 16 | P1.0 | `DIO36` | 36 | P2.4 |
| `DIO17` | 17 | P1.1 | `DIO37` | 37 | P2.5 |
| `DIO18` | 18 | P1.2 | `DIO38` | 38 | P2.6 |
| `DIO19` | 19 | P1.3 | `DIO39` | 39 | P2.7 |

### 2.3. Выводы периферийных интерфейсов

Для каждого вывода указана функция мультиплексора: 1 — `PIN_AS_SERIAL` (последовательный интерфейс), 2 — `PIN_AS_TIMER` (таймер), 3 — `PIN_AS_ANALOG` (аналоговый).

#### I2C

| Макрос | Вывод | Комментарий из файла |
|---|---|---|
| `PIN_I2C_0_SDA` | P0_9 | Интерфейс I2C 0, линия данных. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_I2C_0_SCL` | P0_10 | Интерфейс I2C 0, сигнал тактирования. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_I2C_1_SDA` | P0_12 | Интерфейс I2C 1, линия данных. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_I2C_1_SCL` | P0_13 | Интерфейс I2C 1, сигнал тактирования. Функция вывода 1 (PIN_AS_SERIAL) |

#### UART

| Макрос | Вывод | Комментарий из файла |
|---|---|---|
| `PIN_USART_0_RXD` | P0_5 | Интерфейс UART 0, принимаемые данные. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_USART_0_TXD` | P0_6 | Интерфейс UART 0, данные для передачи. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_USART_0_CTS` | P0_7 | Интерфейс UART 0, готовность передачи. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_USART_0_RTS` | P0_8 | Интерфейс UART 0, запрос на передачу. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_USART_0_CK` | P1_5 | Интерфейс UART_0, сигнал синхронизации для приема и передачи. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_USART_0_DTR` | P1_12 | Интерфейс UART_0, готовность данных приемника. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_USART_0_DCD` | P1_13 | Интерфейс UART_0, сигнал обнаружения несущей. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_USART_0_DSR` | P1_14 | Интерфейс UART_0, сигнал готовности источника данных. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_USART_0_RI` | P1_15 | Интерфейс UART_0, звонок (вызов) на телефонной линии. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_USART_1_RXD` | P1_8 | Интерфейс UART 1, принимаемые данные. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_USART_1_TXD` | P1_9 | Интерфейс UART 1, данные для передачи. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_USART_1_CTS` | P1_10 | Интерфейс UART 1, готовность передачи. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_USART_1_RTS` | P1_11 | Интерфейс UART 1, запрос на передачу. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_USART_1_CK` | P2_6 | Интерфейс UART_1, сигнал синхронизации для приема и передачи. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_USART_1_DTR` | P2_0 | Интерфейс UART_1, готовность данных приемника. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_USART_1_DCD` | P2_1 | Интерфейс UART_1, сигнал обнаружения несущей. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_USART_1_DSR` | P2_2 | Интерфейс UART_1, сигнал готовности источника данных. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_USART_1_RI` | P2_3 | Интерфейс UART_1, звонок (вызов) на телефонной линии. Функция вывода 2 (PIN_AS_TIMER) |

#### SPI

| Макрос | Вывод | Комментарий из файла |
|---|---|---|
| `PIN_SPI_0_MISO` | P0_0 | Интерфейс SPI 0, линия данных от ведомого к ведущему. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_0_MOSI` | P0_1 | Интерфейс SPI 0, линия данных от ведущего к ведомому. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_0_CLK` | P0_2 | Интерфейс SPI 0, тактовый сигнал. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_0_SS_IN` | P0_3 | Интерфейс SPI 0, сигнал выбора в режиме ведомого. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_0_SS_0` | P0_4 | Интерфейс SPI 0, сигнал выбора ведомого 0. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_0_SS_1` | P1_14 | Интерфейс SPI 0, сигнал выбора ведомого 1. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_0_SS_2` | P1_15 | Интерфейс SPI 0, сигнал выбора ведомого 2. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_0_SS_3` | P2_6 | Интерфейс SPI 0, сигнал выбора ведомого 3. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_1_MISO` | P1_0 | Интерфейс SPI 1, линия данных от ведомого к ведущему. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_1_MOSI` | P1_1 | Интерфейс SPI 1, линия данных от ведущего к ведомому. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_1_CLK` | P1_2 | Интерфейс SPI 1, тактовый сигнал. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_1_SS_IN` | P1_3 | Интерфейс SPI 1, сигнал выбора в режиме ведомого. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_1_SS_0` | P1_4 | Интерфейс SPI 1, сигнал выбора ведомого 0. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_1_SS_1` | P1_5 | Интерфейс SPI 1, сигнал выбора ведомого 1. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_1_SS_2` | P1_6 | Интерфейс SPI 1, сигнал выбора ведомого 2. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPI_1_SS_3` | P1_7 | Интерфейс SPI 1, сигнал выбора ведомого 3. Функция вывода 1 (PIN_AS_SERIAL) |

#### SPIFI

| Макрос | Вывод | Комментарий из файла |
|---|---|---|
| `PIN_SPIFI_CLK` | P2_0 | Интерфейс SPIFI, тактовый сигнал. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPIFI_CS` | P2_1 | Интерфейс SPIFI, сигнал выбора ведомого CS. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPIFI_DATA_0` | P2_2 | Интерфейс SPIFI, шина данных 0. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPIFI_DATA_1` | P2_3 | Интерфейс SPIFI, шина данных 1. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPIFI_DATA_2` | P2_4 | Интерфейс SPIFI, шина данных 2. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_SPIFI_DATA_3` | P2_5 | Интерфейс SPIFI, шина данных 3. Функция вывода 1 (PIN_AS_SERIAL) |

#### TIMER32

| Макрос | Вывод | Комментарий из файла |
|---|---|---|
| `PIN_TIMER32_1_CH0` | P0_0 | 32-разрядный таймер 1, канал 0. Выход-ШИМ, Вход — захват/сравнение. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER32_1_CH1` | P0_1 | 32-разрядный таймер 1, канал 1. Выход-ШИМ, Вход — захват/сравнение. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER32_1_CH2` | P0_2 | 32-разрядный таймер 1, канал 2. Выход-ШИМ, Вход — захват/сравнение. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER32_1_CH3` | P0_3 | 32-разрядный таймер 1, канал 3. Выход-ШИМ, Вход — захват/сравнение. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER32_1_TX` | P0_4 | 32-разрядный таймер 1, внешний вход тактирования. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER32_2_CH0` | P1_0 | 32-разрядный таймер 2, канал 0. Выход-ШИМ, Вход — захват/сравнение. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER32_2_CH1` | P1_1 | 32-разрядный таймер 2, канал 1. Выход-ШИМ, Вход — захват/сравнение. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER32_2_CH2` | P1_2 | 32-разрядный таймер 2, канал 2. Выход-ШИМ, Вход — захват/сравнение. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER32_2_CH3` | P1_3 | 32-разрядный таймер 2, канал 3. Выход-ШИМ, Вход — захват/сравнение. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER32_2_TX` | P1_4 | 32-разрядный таймер 2, внешний вход тактирования. Функция вывода 2 (PIN_AS_TIMER) |

#### TIMER16

| Макрос | Вывод | Комментарий из файла |
|---|---|---|
| `PIN_TIMER16_0_IN_1` | P0_5 | 16-разрядный таймер 0, вход 1. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER16_0_IN_2` | P0_6 | 16-разрядный таймер 0, вход 2. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER16_0_OUT` | P0_7 | 16-разрядный таймер 0, выход. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER16_1_IN_1` | P0_8 | 16-разрядный таймер 1, вход 1. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER16_1_IN_2` | P0_9 | 16-разрядный таймер 1, вход 2. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER16_1_OUT` | P0_10 | 16-разрядный таймер 1, выход. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER16_2_IN_1` | P0_11 | 16-разрядный таймер 2, вход 1. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER16_2_IN_2` | P0_12 | 16-разрядный таймер 2, вход 2. Функция вывода 2 (PIN_AS_TIMER) |
| `PIN_TIMER16_2_OUT` | P0_13 | 16-разрядный таймер 2, выход. Функция вывода 2 (PIN_AS_TIMER) |

#### JTAG

| Макрос | Вывод | Комментарий из файла |
|---|---|---|
| `PIN_JTAG_TDI` | P0_11 | Интерфейс JTAG, вход данных. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_JTAG_TCK` | P0_12 | Интерфейс JTAG, сигнал тактирования. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_JTAG_TMS` | P0_13 | Интерфейс JTAG, сигнал управления. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_JTAG_TRST` | P0_14 | Интерфейс JTAG, сигнал сброса. Функция вывода 1 (PIN_AS_SERIAL) |
| `PIN_JTAG_TDO` | P0_15 | Интерфейс JTAG, выход данных. Функция вывода 1 (PIN_AS_SERIAL) |

#### Аналоговые входы/выходы (ADC, ЦАП, опора)

| Макрос | Вывод | Комментарий из файла |
|---|---|---|
| `PIN_ADC_CH_0` | P1_5 | Вход АЦП, канал 0. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_ADC_CH_1` | P1_7 | Вход АЦП, канал 1. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_ADC_CH_2` | P0_2 | Вход АЦП, канал 2. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_ADC_CH_3` | P0_4 | Вход АЦП, канал 3. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_ADC_CH_4` | P0_7 | Вход АЦП, канал 4. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_ADC_CH_5` | P0_9 | Вход АЦП, канал 5. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_ADC_CH_6` | P0_11 | Вход АЦП, канал 6. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_ADC_CH_7` | P0_13 | Вход АЦП, канал 7. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_REF_ADC_DAC` | P1_11 | Вход источника опорного напряжения. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_DAC_0` | P1_12 | Выход ЦАП 0. Функция вывода 3 (PIN_AS_ANALOG) |
| `PIN_DAC_1` | P1_13 | Выход ЦАП 1. Функция вывода 3 (PIN_AS_ANALOG) |

### 2.4. Вспомогательные макросы

```c
#define _CONCAT(a, b)           a##b
#define EXPENDED_CONCAT(a, b)   _CONCAT(a, b)
#define GPIO_PORT(port)         EXPENDED_CONCAT(GPIO_, port)
#define PAD_CFG(port)           EXPENDED_CONCAT(PAD_CONFIG->PORT_, EXPENDED_CONCAT(port, _CFG))
#define PAD_DS(port)            EXPENDED_CONCAT(PAD_CONFIG->PORT_, EXPENDED_CONCAT(port, _DS))
#define PAD_PUPD(port)          EXPENDED_CONCAT(PAD_CONFIG->PORT_, EXPENDED_CONCAT(port, _PUPD))
```

Они позволяют получить указатель на регистры порта GPIO и блока PAD_CONFIG по номеру порта.

### 2.5. Макросы регистров DIOx_* (цифровые входы/выходы)

Для каждого вывода GPIO с номером x (x = 0..39) определён набор из 10 макросов (обозначения приведены в комментарии файла):

| Макрос | Значение (для DIOx) | Назначение (комментарий) |
|---|---|---|
| `DIOx_PIN` | номер пина в порту (`PIN0`...`PIN15`) | номер пина в порту |
| `DIOx_PORT` | `PORT0`/`PORT1`/`PORT2` | номер порта |
| `DIOx_RPORT` | `GPIO_PORT(DIOx_PORT)->STATE` | регистры текущего состояния, когда вывод сконфигурирован на вход |
| `DIOx_WPORT_SET` | `GPIO_PORT(DIOx_PORT)->SET` | регистр SET для установки логической единицы на выходе |
| `DIOx_WPORT_CLEAR` | `GPIO_PORT(DIOx_PORT)->CLEAR` | регистр CLEAR для установки логического нуля на выходе |
| `DIOx_DIROUT` | `GPIO_PORT(DIOx_PORT)->DIRECTION_OUT` | регистр для конфигурации вывода как выход |
| `DIOx_DIRIN` | `GPIO_PORT(DIOx_PORT)->DIRECTION_IN` | регистр для конфигурации вывода как вход |
| `DIOx_PUPD` | `PAD_PUPD(DIOx_PORT)` | регистр для конфигурации внутренней подтяжки |
| `DIOx_CFG` | `PAD_CFG(DIOx_PORT)` | регистр для конфигурации режима работы вывода |
| `DIOx_DS` | `PAD_DS(DIOx_PORT)` | регистр для конфигурации нагрузочной способности вывода |

Пример (DIO0): `DIO0_PIN = PIN0`, `DIO0_PORT = PORT0`, остальные — через `GPIO_PORT(0)` и `PAD_*`-макросы. Полный набор `DIO0_*`...`DIO39_*` присутствует в файле для всех 40 выводов; номер порта и пина соответствуют таблице 2.2.

### 2.6. Прочие группы определений

- Нумерация портов: `PORT0`=0, `PORT1`=1, `PORT2`=2.
- Нумерация пинов: `PIN0`=0 ... `PIN15`=15.
- Отдельной группы «IRQ-номера GPIO» в `mik32_pinmap.h` нет — номера линий внешних прерываний GPIO заданы перечислением `HAL_GPIO_Line` (раздел 1.3), а номер линии EPIC для блока GPIO-прерываний фиксирован (5, см. раздел 3).

## 3. Прерывания (mik32_hal_irq + EPIC)

### 3.1. Контроллер прерываний EPIC

EPIC (Interrupt Controller) — модуль, собирающий прерывания периферии и подключая их к ядру SCR1. Структура `EPIC_TypeDef` (`shared/periphery/epic.h`):

| Смещение | Регистр | Назначение |
|---|---|---|
| 0x00 | `MASK_EDGE_SET` | установка маски фронтальных прерываний |
| 0x04 | `MASK_EDGE_CLEAR` | сброс маски фронтальных прерываний |
| 0x08 | `MASK_LEVEL_SET` | установка маски уровневых прерываний |
| 0x0C | `MASK_LEVEL_CLEAR` | сброс маски уровневых прерываний |
| 0x10–0x14 | `reserved[2]` | зарезервировано |
| 0x18 | `CLEAR` | сброс прерываний |
| 0x1C | `STATUS` | текущий статус прерываний (с учётом масок разрешений) |
| 0x20 | `RAW_STATUS` | сырой статус прерываний (без учёта масок) |

Макросы смещений: `EPIC_MASK_EDGE_SET` (0x00), `EPIC_MASK_EDGE_CLEAR` (0x04), `EPIC_MASK_LEVEL_SET` (0x08), `EPIC_MASK_LEVEL_CLEAR` (0x0C), `EPIC_CLEAR` (0x18), `EPIC_STATUS` (0x1C), `EPIC_RAW_STATUS` (0x20).

#### Линии прерываний EPIC (полная таблица)

Номера линий заданы в `epic.h` (`EPIC_LINE_*_S`) и дублируются индексами `EPIC_*_INDEX` в `mik32_memory_map.h` (значения совпадают). Назначения — по комментариям в `mik32_hal_irq.h`. Для MIK32V2 используются все 32 линии:

| № | Линия (`EPIC_LINE_*_S` / `EPIC_*_INDEX`) | Устройство (комментарии из кода) |
|---|---|---|
| 0 | `TIMER32_0` | Timer32_0 |
| 1 | `UART_0` | USART_0 |
| 2 | `UART_1` | USART_1 |
| 3 | `SPI_0` | SPI_0 |
| 4 | `SPI_1` | SPI_1 |
| 5 | `GPIO_IRQ` | GPIO (внешние прерывания GPIO) |
| 6 | `I2C_0` | I2C_0 |
| 7 | `I2C_1` | I2C_1 |
| 8 | `WDT` | Сторожевой таймер |
| 9 | `TIMER16_0` | Timer16_0 |
| 10 | `TIMER16_1` | Timer16_1 |
| 11 | `TIMER16_2` | Timer16_2 |
| 12 | `TIMER32_1` | Timer32_1 |
| 13 | `TIMER32_2` | Timer32_2 |
| 14 | `SPIFI` | SPIFI |
| 15 | `RTC` | RTC |
| 16 | `EEPROM` | EEPROM |
| 17 | `WDT_DOM3` | Сторожевой таймер шины (периферийные устройства) |
| 18 | `WDT_SPIFI` | Сторожевой таймер шины (SPIFI) |
| 19 | `WDT_EEPROM` | Сторожевой таймер шины (EEPROM) |
| 20 | `DMA` | ПДП (в MIK32V0 — две линии: `DMA_GLB_ERR` «глобальное прерывание» и `DMA_CHANNELS` «локальное прерывание») |
| 21 | `FREQ_MON` | Монитор частоты |
| 22 | `PVD_AVCC_UNDER` | Монитор напряжения AVCC (ниже порога) |
| 23 | `PVD_AVCC_OVER` | Монитор напряжения AVCC (выше порога) |
| 24 | `PVD_VCC_UNDER` | Монитор напряжения VCC (ниже порога) |
| 25 | `PVD_VCC_OVER` | Монитор напряжения VCC (выше порога) |
| 26 | `BATTERY_NON_GOOD` | Недостаточное напряжение батареи |
| 27 | `BOR` | BrownOut детектор |
| 28 | `TSENS` | Монитор температуры |
| 29 | `ADC` | АЦП |
| 30 | `DAC0` | ЦАП 0 (только MIK32V2) |
| 31 | `DAC1` | ЦАП 1 (только MIK32V2) |

Макрос маски линии: `EPIC_LINE_M(interrupt_line)` = `(1 << interrupt_line)`.

Примечания:
- все 8 линий GPIO-прерываний объединены в одну линию EPIC №5 (`EPIC_GPIO_IRQ_INDEX`); отдельные флаги линий смотрятся в `GPIO_IRQ->INTERRUPT`;
- системный таймер ядра SCR1 (раздел 4) — это машинное прерывание ядра (бит `MTIE` в `mie`), а не линия EPIC.

### 3.2. Маски линий и проверка флагов (макросы)

#### Маски `HAL_EPIC_*_MASK` (MIK32V2, полный список)

Определены в ветке `#else // MIK32V2` файла `mik32_hal_irq.h`; каждая равна `(1 << EPIC_*_INDEX)`:

| Макрос | Линия |
|---|---|
| `HAL_EPIC_TIMER32_0_MASK` | Timer32_0 (0) |
| `HAL_EPIC_UART_0_MASK` | USART_0 (1) |
| `HAL_EPIC_UART_1_MASK` | USART_1 (2) |
| `HAL_EPIC_SPI_0_MASK` | SPI_0 (3) |
| `HAL_EPIC_SPI_1_MASK` | SPI_1 (4) |
| `HAL_EPIC_GPIO_IRQ_MASK` | GPIO (5) |
| `HAL_EPIC_I2C_0_MASK` | I2C_0 (6) |
| `HAL_EPIC_I2C_1_MASK` | I2C_1 (7) |
| `HAL_EPIC_WDT_MASK` | Сторожевой таймер (8) |
| `HAL_EPIC_TIMER16_0_MASK` | Timer16_0 (9) |
| `HAL_EPIC_TIMER16_1_MASK` | Timer16_1 (10) |
| `HAL_EPIC_TIMER16_2_MASK` | Timer16_2 (11) |
| `HAL_EPIC_TIMER32_1_MASK` | Timer32_1 (12) |
| `HAL_EPIC_TIMER32_2_MASK` | Timer32_2 (13) |
| `HAL_EPIC_SPIFI_MASK` | SPIFI (14) |
| `HAL_EPIC_RTC_MASK` | RTC (15) |
| `HAL_EPIC_EEPROM_MASK` | EEPROM (16) |
| `HAL_EPIC_WDT_DOM3_MASK` | Сторожевой таймер шины (периферийные устройства) (17) |
| `HAL_EPIC_WDT_SPIFI_MASK` | Сторожевой таймер шины (SPIFI) (18) |
| `HAL_EPIC_WDT_EEPROM_MASK` | Сторожевой таймер шины (EEPROM) (19) |
| `HAL_EPIC_DMA_MASK` | ПДП (20) |
| `HAL_EPIC_FREQ_MON_MASK` | Монитор частоты (21) |
| `HAL_EPIC_PVD_AVCC_MASK` | Монитор напряжения AVCC (ниже порога) (22) |
| `HAL_EPIC_PVD_AVCCMASK` | Монитор напряжения AVCC (выше порога) (23) |
| `HAL_EPIC_PVD_VCC_MASK` | Монитор напряжения VCC (ниже порога) (24) |
| `HAL_EPIC_PVD_VCCMASK` | Монитор напряжения VCC (выше порога) (25) |
| `HAL_EPIC_BATTERY_NONMASK` | Недостаточное напряжение батареи (26) |
| `HAL_EPIC_BOR_MASK` | BrownOut детектор (27) |
| `HAL_EPIC_TSENS_MASK` | Монитор температуры (28) |
| `HAL_EPIC_ADC_MASK` | АЦП (29) |
| `HAL_EPIC_DAC0_MASK` | ЦАП 0 (30) |
| `HAL_EPIC_DAC1_MASK` | ЦАП 1 (31) |

Замечание: имена `HAL_EPIC_PVD_AVCCMASK`, `HAL_EPIC_PVD_VCCMASK`, `HAL_EPIC_BATTERY_NONMASK` даны в коде именно так (без подчёркивания перед MASK).

В ветке `#ifdef MIK32V0` те же маски определены с другими именами: `HAL_EPIC_DMA_GLB_ERR_MASK` и `HAL_EPIC_DMA_CHANNELS_MASK` (вместо одной `HAL_EPIC_DMA_MASK`), `HAL_EPIC_PVD_AVCC_UNDER`, `HAL_EPIC_PVD_AVCC_OVER`, `HAL_EPIC_PVD_VCC_UNDER`, `HAL_EPIC_PVD_VCC_OVER`, `HAL_EPIC_BATTERY_NON_GOOD`; маски `HAL_EPIC_DAC0_MASK`/`HAL_EPIC_DAC1_MASK` в ветке MIK32V0 отсутствуют.

#### Макросы проверки флагов `EPIC_CHECK_*` (MIK32V2, полный список)

| Макрос | Регистр | Что проверяет |
|---|---|---|
| `EPIC_CHECK_TIMER32_0()` | `RAW_STATUS` | флаг Timer32_0 |
| `EPIC_CHECK_UART_0()` | `RAW_STATUS` | флаг USART_0 |
| `EPIC_CHECK_UART_1()` | `RAW_STATUS` | флаг USART_1 |
| `EPIC_CHECK_SPI_0()` | `RAW_STATUS` | флаг SPI_0 |
| `EPIC_CHECK_SPI_1()` | `RAW_STATUS` | флаг SPI_1 |
| `EPIC_CHECK_GPIO_IRQ()` | `RAW_STATUS` | флаг GPIO |
| `EPIC_CHECK_I2C_0()` | `RAW_STATUS` | флаг I2C_0 |
| `EPIC_CHECK_I2C_1()` | `RAW_STATUS` | флаг I2C_1 |
| `EPIC_CHECK_WDT()` | `STATUS` | флаг Сторожевой таймер |
| `EPIC_CHECK_TIMER16_0()` | `RAW_STATUS` | флаг Timer16_0 |
| `EPIC_CHECK_TIMER16_1()` | `RAW_STATUS` | флаг Timer16_1 |
| `EPIC_CHECK_TIMER16_2()` | `RAW_STATUS` | флаг Timer16_2 |
| `EPIC_CHECK_TIMER32_1()` | `RAW_STATUS` | флаг Timer32_1 |
| `EPIC_CHECK_TIMER32_2()` | `RAW_STATUS` | флаг Timer32_2 |
| `EPIC_CHECK_SPIFI()` | `RAW_STATUS` | флаг SPIFI |
| `EPIC_CHECK_RTC()` | `RAW_STATUS` | флаг RTC |
| `EPIC_CHECK_EEPROM()` | `RAW_STATUS` | флаг EEPROM |
| `EPIC_CHECK_WDT_DOM3()` | `RAW_STATUS` | флаг Сторожевой таймер шины (периферийные устройства) |
| `EPIC_CHECK_WDT_SPIFI()` | `RAW_STATUS` | флаг Сторожевой таймер шины (SPIFI) |
| `EPIC_CHECK_WDT_EEPROM()` | `RAW_STATUS` | флаг Сторожевой таймер шины (EEPROM) |
| `EPIC_CHECK_DMA()` | `RAW_STATUS` | флаг ПДП |
| `EPIC_CHECK_FREQ_MON()` | `STATUS` | флаг Монитор частоты |
| `EPIC_CHECK_PVD_AVCC_UNDER()` | `STATUS` | флаг Монитор напряжения AVCC (ниже порога) |
| `EPIC_CHECK_PVD_AVCC_OVER()` | `STATUS` | флаг Монитор напряжения AVCC (выше порога) |
| `EPIC_CHECK_PVD_VCC_UNDER()` | `STATUS` | флаг Монитор напряжения VCC (ниже порога) |
| `EPIC_CHECK_PVD_VCC_OVER()` | `STATUS` | флаг Монитор напряжения VCC (выше порога) |
| `EPIC_CHECK_BATTERY_NON_GOOD()` | `STATUS` | флаг Недостаточное напряжение батареи |
| `EPIC_CHECK_BOR()` | `STATUS` | флаг BrownOut детектор |
| `EPIC_CHECK_TSENS()` | `RAW_STATUS` | флаг Монитор температуры |
| `EPIC_CHECK_ADC()` | `STATUS` | флаг АЦП |
| `EPIC_CHECK_DAC0()` | `STATUS` | флаг ЦАП 0 |
| `EPIC_CHECK_DAC1()` | `STATUS` | флаг ЦАП 1 |

В ветке MIK32V0 аналогичные макросы, но вместо `EPIC_CHECK_DMA()` определены `EPIC_CHECK_DMA_GLB_ERR()` и `EPIC_CHECK_DMA_CHANNELS()`; макросы `EPIC_CHECK_DAC0()`/`EPIC_CHECK_DAC1()` отсутствуют.

### 3.3. Функции модуля mik32_hal_irq

#### `void HAL_IRQ_EnableInterrupts()`

Разрешить глобальные прерывания. Разрешается машинное программное прерывание: `set_csr(mstatus, MSTATUS_MIE)` и `set_csr(mie, MIE_MEIE)`. Возвращает `void`.

#### `void HAL_IRQ_DisableInterrupts()`

Запретить машинное программное прерывание: `clear_csr(mie, MIE_MEIE)`. В комментарии указано: «Глобальные прерывания не запрещаются» (бит `MIE` в `mstatus` не сбрасывается). Возвращает `void`.

#### `void HAL_EPIC_MaskEdgeSet(uint32_t InterruptMask)`

Задать маску разрешённых линий прерываний по фронту: `EPIC->MASK_EDGE_SET |= InterruptMask`. `InterruptMask` — маска разрешаемых линий. Возвращает `void`.

#### `void HAL_EPIC_MaskEdgeClear(uint32_t InterruptMask)`

Сбросить маску разрешённых линий прерываний по фронту: `EPIC->MASK_EDGE_CLEAR |= InterruptMask`. Возвращает `void`.

#### `void HAL_EPIC_MaskLevelSet(uint32_t InterruptMask)`

Задать маску разрешённых линий прерываний по уровню: `EPIC->MASK_LEVEL_SET = InterruptMask`. Возвращает `void`.

#### `void HAL_EPIC_MaskLevelClear(uint32_t InterruptMask)`

Сбросить маску разрешённых линий прерываний по уровню: `EPIC->MASK_LEVEL_CLEAR = InterruptMask`. Возвращает `void`.

Замечание по коду: `MaskEdgeSet`/`MaskEdgeClear` используют операцию `|=`, а `MaskLevelSet`/`MaskLevelClear` — присваивание `=`. Это поведение, заданное реализацией (для регистров SET/CLEAR это означает добавление/снятие соответствующих бит маски).

#### `static inline __attribute__((always_inline)) void HAL_EPIC_Clear(uint32_t InterruptMask)`

Сбросить прерывания: `EPIC->CLEAR = InterruptMask`. `InterruptMask` — маска сбрасываемых линий. Возвращает `void`. Определена в заголовке как inline-функция.

#### `uint32_t HAL_EPIC_GetStatus()`

Получить текущий статус прерываний в соответствии с маской разрешённых прерываний: возвращает `EPIC->STATUS`.

#### `uint32_t HAL_EPIC_GetRawStatus()`

Получить текущий (сырой) статус прерываний; маска разрешённых прерываний не учитывается: возвращает `EPIC->RAW_STATUS`.

### 3.4. Прерывания ядра SCR1 (CSR mstatus/mie)

Функции модуля работают с CSR-регистрами ядра SCR1 (см. `csr.h`, `scr1_csr_encoding.h`):

- `mstatus.MIE` (`MSTATUS_MIE`) — глобальное разрешение машинных прерываний;
- `mie.MEIE` (`MIE_MEIE`) — разрешение внешних прерываний (внешние линии EPIC приходят как машинное внешнее прерывание);
- `mie.MTIE` (`MIE_MTIE`) — разрешение прерывания машинного таймера (используется макросами `__HAL_SCR1_TIMER_IRQ_ENABLE/DISABLE`, раздел 4).

Чтение/запись выполняются макросами `set_csr(reg, bits)` / `clear_csr(reg, bits)`.

### 3.5. Подключение обработчиков и GPIO-прерывания

- В рассмотренных файлах (`mik32_hal_irq.h/.c`, `mik32_hal_gpio.h/.c`) макросы для регистрации обработчиков прерываний (векторов) не определены — только маски, статусы и работа с CSR ядра. Из комментария в `mik32_hal_gpio.c` известно, что обработка прерываний GPIO выполняется в обработчике `trap_handler()`, и именно там должен сбрасываться регистр `GPIO_IRQ->CLEAR` (см. `HAL_GPIO_ClearInterrupts()`).
- Доступны 8 линий внешних прерываний GPIO (`HAL_GPIO_Line`), для каждой мультиплексором выбирается один из 10 входов (порт.пин, таблица в п. 1.3). Тип прерывания (`HAL_GPIO_InterruptMode`): низкий уровень, высокий уровень, спад (фронт падения), фронт (возрастание), любое изменение уровня. Все 8 линий суммарно образуют одну линию EPIC №5 (`HAL_EPIC_GPIO_IRQ_MASK`), которую нужно разрешить в EPIC отдельно — `HAL_GPIO_InitInterruptLine` этого не делает.

## 4. Системный таймер ядра SCR1 (mik32_hal_scr1_timer)

### 4.1. Назначение

Системный таймер ядра SCR1 (`SCR1_TIMER_TypeDef`, `shared/periphery/scr1_timer.h`) — 64-битный таймер ядра с регистрами сравнения, используемый HAL как системные часы (`HAL_Time_SCR1TIM_*`). Прерывание таймера — машинное прерывание ядра (бит `MTIE`), не проходит через EPIC.

Регистры блока:

| Регистр | Описание (из комментария в заголовке) |
|---|---|
| `TIMER_CTRL` | Управление: бит 0 `ENABLE` — включение таймера (по умолчанию 1), бит 1 `CLKSRC` — источник тактирования (0 — тактирование ядра, 1 — внешний RTC), биты 31:2 — RZ |
| `TIMER_DIV` | Делитель `DIV`, биты 9:0 (по умолчанию 0): счёт идёт каждые DIV+1 такта частоты; биты 31:10 — RZ |
| `MTIME` / `MTIMEH` | Счётчик таймера, 64-битное число (`MTIMEH` — старшее слово, `MTIME` — младшее). По умолчанию равны нулю после перезагрузки ядра (которая также начинает подсчёт); альтернативно счёт можно начать с записи значения в `MTIME`/`MTIMEH` |
| `MTIMECMP` / `MTIMECMPH` | Регистр сравнения, 64-битное число (`MTIMECMPH` — старшее слово, `MTIMECMP` — младшее) |

Условия прерывания (комментарий в заголовке): прерывание машинного таймера срабатывает, когда `mtime` содержит значение, большее или равное `mtimecmp` (значения обрабатываются как целые без знака). Прерывание остаётся в состоянии ожидания, пока `mtimecmp` не станет больше `mtime` (обычно в результате записи `mtimecmp`). Прерывание будет выполнено только если прерывания разрешены и в регистре `mie` установлен бит `MTIE`.

### 4.2. Макросы конфигурации

| Макрос | Действие (комментарии/код) |
|---|---|
| `__HAL_SCR1_TIMER_ENABLE()` | Разрешить работу системного таймера: `SCR1_TIMER->TIMER_CTRL \|= SCR1_TIMER_CTRL_ENABLE_M` |
| `__HAL_SCR1_TIMER_DISABLE()` | Запретить работу системного таймера: `TIMER_CTRL &= ~SCR1_TIMER_CTRL_ENABLE_M` |
| `__HAL_SCR1_TIMER_SET_DIVIDER(__DIV__)` | Задать делитель частоты. Делитель рассчитывается как `__DIV__ + 1`; значение `__DIV__` от 0 до 1023 (`& 0x3FF`) |
| `__HAL_SCR1_TIMER_SET_TIME(__V__)` | Задать значение счётчика (64-битное число): сначала `MTIMEH = 0`, затем `MTIME = низшие 32 бита`, затем `MTIMEH = старшие 32 бита` |
| `__HAL_SCR1_TIMER_GET_TIME()` | Получить значение счётчика, тип `uint64_t`; читает CSR `timeh`/`time` в цикле, пока старшее слово не совпадёт при повторном чтении (защита от перехода через разряд) |
| `__HAL_SCR1_TIMER_SET_CMP(__CMP__)` | Задать значение сравнения (64-битное число): `MTIMECMPH = -1`, затем `MTIMECMP = низшие 32 бита`, затем `MTIMECMPH = старшие 32 бита`. Может использоваться для сброса прерывания по сравнению |
| `__HAL_SCR1_TIMER_GET_CMP()` | Получить значение сравнения (`uint64_t`): `(MTIMECMPH << 32) \| MTIMECMP` |
| `__HAL_SCR1_TIMER_IRQ_ENABLE()` | Разрешить глобальные прерывания и прерывание по сравнению таймера: `set_csr(mstatus, MSTATUS_MIE)`, `set_csr(mie, MIE_MTIE)` |
| `__HAL_SCR1_TIMER_IRQ_DISABLE()` | Запретить прерывание по сравнению таймера: `clear_csr(mie, MIE_MTIE)` |

### 4.3. Источник тактирования

Перечисление `HAL_SCR1_TIMER_ModeTypeDef` (полностью):

| Значение | Код | Назначение |
|---|---|---|
| `HAL_SCR1_TIMER_CLKSRC_INTERNAL` | `SCR1_TIMER_CTRL_CLKSRC_INTERNAL_M` (= 0) | Тактирование от ядра |
| `HAL_SCR1_TIMER_CLKSRC_EXTERNAL_RTC` | `SCR1_TIMER_CTRL_CLKSRC_RTC_M` (= `1 << 1`) | Тактирование от внешнего RTC |

### 4.4. Функции модуля

#### `static inline __attribute__((always_inline)) void HAL_SCR1_Timer_SetClockSource(HAL_SCR1_TIMER_ModeTypeDef clockSource)`

Установка источника тактирования системного таймера: для `HAL_SCR1_TIMER_CLKSRC_INTERNAL` сбрасывает бит `CLKSRC` в `TIMER_CTRL`, для `HAL_SCR1_TIMER_CLKSRC_EXTERNAL_RTC` — устанавливает. При ином значении — без действий (default: break). Возвращает `void`.

#### `static inline __attribute__((always_inline)) void HAL_SCR1_Timer_Reset()`

Сброс системного таймера. Во время сброса таймер останавливается, частота ядра выбирается как источник частоты. Значение счётчика `TIME` становится 0, а значение сравнения `CMP` — `0xFFFFFFFFFFFFFFFF`. Код: `TIMER_CTRL = 0`, `TIMER_DIV = 0`, `MTIME = 0`, `MTIMEH = 0`, `MTIMECMP = -1`, `MTIMECMPH = -1`. Возвращает `void`.

#### `static inline __attribute__((always_inline)) void HAL_SCR1_Timer_Init(HAL_SCR1_TIMER_ModeTypeDef clockSource, uint32_t divider)`

Инициализация системного таймера:

- `clockSource` — источник тактирования (`HAL_SCR1_TIMER_CLKSRC_INTERNAL` или `HAL_SCR1_TIMER_CLKSRC_EXTERNAL_RTC`);
- `divider` — делитель частоты; делитель таймера рассчитывается как `divider + 1`, значение от 0 до 1023.

Порядок: `__HAL_SCR1_TIMER_DISABLE()`, `HAL_SCR1_Timer_SetClockSource()`, `__HAL_SCR1_TIMER_SET_DIVIDER()`, `__HAL_SCR1_TIMER_SET_TIME(0)`, `__HAL_SCR1_TIMER_SET_CMP(-1)`, `__HAL_SCR1_TIMER_ENABLE()`. Возвращает `void`.

#### `void HAL_Time_SCR1TIM_Init()`

Инициализация таймера SCR1 для работы в качестве системных часов.

Особенности (комментарий в коде): после инициализации не рекомендуется изменять делитель тактовой частоты AHB. Если делитель такта был изменён или микроконтроллер переключился на другой источник тактирования, необходимо переинициализировать таймер; при этом прежнее значение системного времени потеряется. Время переполнения системных часов зависит от частоты тактирования; минимальное время переполнения — 4295 с (в комментарии: «4295c»).

Код: вычисляет `presc = PM->DIV_AHB + 1`, `clock_freq = HAL_PCC_GetSysClockFreq()`, подбирает делитель `pt` таймера (при недостижимости целого числа тактов в 1 МГц или `pt_raw < 2` ставит 1), выставляет `pt - 1` в `TIMER_DIV`, включает таймер и обнуляет счётчик. Возвращает `void`.

#### `uint32_t HAL_Time_SCR1TIM_Micros()`

Системное время в микросекундах (таймер SCR1 как системные часы). Возвращает `__HAL_SCR1_TIMER_GET_TIME() * (1000000UL * presc * pt) / clock_freq`, приведённое к `uint32_t`.

#### `uint32_t HAL_Time_SCR1TIM_Millis()`

Системное время в миллисекундах. Возвращает `__HAL_SCR1_TIMER_GET_TIME() * (1000UL * presc * pt) / clock_freq` как `uint32_t`. В коде функция помечена атрибутом `RAM_ATTR` при определении `__MIK32__` (размещение в ОЗУ).

#### `void HAL_Time_SCR1TIM_DelayUs(uint32_t time_us)`

Задержка в микросекундах (системные часы на SCR1). Реализация — блокирующий цикл опроса: запоминает метку `HAL_Time_SCR1TIM_Micros()` и в цикле `while` ждёт, пока `текущее - метка >= time_us`. Возвращает `void`.

#### `void HAL_Time_SCR1TIM_DelayMs(uint32_t time_ms)`

Задержка в миллисекундах. Аналогично: блокирующий цикл опроса `HAL_Time_SCR1TIM_Millis()`. Возвращает `void`.

### 4.5. Прерывания таймера

- Прерывание по сравнению (`mtime >= mtimecmp`) — машинное прерывание таймера ядра; разрешается макросом `__HAL_SCR1_TIMER_IRQ_ENABLE()` (бит `MTIE` в `mie` + `MIE` в `mstatus`), запрещается `__HAL_SCR1_TIMER_IRQ_DISABLE()`.
- Для сброса «ожидания» прерывания записывают новое значение сравнения (`__HAL_SCR1_TIMER_SET_CMP()`), пока `mtimecmp` не станет больше `mtime`.
- Отдельной линии EPIC для системного таймера SCR1 в коде нет (линия EPIC №0 — это периферийный Timer32_0).

## 5. Особенности и ограничения

Только то, что видно из кода и комментариев:

**GPIO:**
1. `HAL_GPIO_Init` не включает тактирование выбранного порта GPIO — это должна сделать пользователь (например, макросом `__HAL_PCC_GPIO_2_CLK_ENABLE`; в `mik32_memory_map.h` определены биты тактирования `PM_CLOCK_APB_P_GPIO_0/1/2` и `PM_CLOCK_APB_P_GPIO_IRQ`).
2. Обход бага МК: чтение из регистра `GPIO_IRQ->LINE_MUX` всегда возвращает 0, поэтому в `mik32_hal_gpio.c` используется программная тень `volatile uint32_t current_irq_line_mux` (комментарий: «Для обхода бага МК... Используется в функциях HAL_GPIO_InitInterruptLine и HAL_GPIO_DeInitInterruptLine»).
3. `HAL_GPIO_ReadPin` возвращает `GPIO_PIN_HIGH`, если хотя бы один из выбранных маской выводов равен 1 (чтение из union-регистра `SET`/`STATE`), а не побитово по каждому пину.
4. Направление (`DIRECTION_IN`/`DIRECTION_OUT`) выставляется только при режимах `HAL_GPIO_MODE_GPIO_INPUT`/`HAL_GPIO_MODE_GPIO_OUTPUT`.
5. `HAL_GPIO_ClearInterrupts()` сбрасывает флаг всех 8 линий сразу (`CLEAR = 0b11111111`); без сброса в обработчике `trap_handler()` обработчик будет вызываться бесконечно (комментарий в коде).
6. `HAL_GPIO_InitInterruptLine` не включает прерывание GPIO в EPIC (примечание в заголовке) — линию EPIC №5 нужно разрешать отдельно.
7. Коды режимов `HAL_GPIO_MODE_GPIO_INPUT`/`OUTPUT`/`SERIAL` различаются для MIK32V0 и MIK32V2 (см. таблицу 1.3); в регистр `PORT_x_CFG` записываются только младшие 2 бита (`Mode & 0b11`).
8. У порта 2 доступно только 8 выводов (P2.0..P2.7 → DIO32..DIO39), маска `GPIO_PIN_ALL` (0xFFFF) содержит биты до 15.

**Прерывания/EPIC:**
9. Все 8 линий GPIO-прерываний объединены в одну линию EPIC (№5); номера конкретных сработавших линий читаются из `GPIO_IRQ->INTERRUPT` (`HAL_GPIO_LineInterruptState`).
10. В `mik32_hal_irq.h` маски-макросы и `EPIC_CHECK_*` различаются для MIK32V0 и MIK32V2 (V0: две линии DMA и нет ЦАП; V2: одна линия DMA, добавлены DAC0/DAC1); имена некоторых масок V2 нестандартны (`HAL_EPIC_PVD_AVCCMASK`, `HAL_EPIC_PVD_VCCMASK`, `HAL_EPIC_BATTERY_NONMASK`).
11. `HAL_IRQ_DisableInterrupts()` сбрасывает только `mie.MEIE`; глобальные прерывания (`mstatus.MIE`) не запрещаются (комментарий в заголовке).
12. `HAL_EPIC_MaskEdgeSet/Clear` пишут в регистры через `|=`, а `HAL_EPIC_MaskLevelSet/Clear` — через `=` (как реализовано в коде).
13. Макросы регистрации обработчиков прерываний в рассмотренных файлах отсутствуют; сброс флагов GPIO-прерываний должен выполняться в `trap_handler()`.

**SCR1-таймер:**
14. `HAL_Time_SCR1TIM_Init/Millis/DelayUs/DelayMs` завязаны на текущий делитель AHB и частоту системных часов: при смене делителя AHB или источника тактирования требуется переинициализация, прежнее системное время теряется.
15. Минимальное время переполнения системных часов — 4295 с (зависит от частоты тактирования; комментарий в коде).
16. `HAL_Time_SCR1TIM_DelayUs/DelayMs` — блокирующие (активное ожидание в цикле `while`).
17. `__HAL_SCR1_TIMER_SET_TIME` записывает `MTIMEH = 0` перед записью `MTIME` (защита от ложного срабатывания сравнения при записи 64-битного значения), а `__HAL_SCR1_TIMER_SET_CMP` — `MTIMECMPH = -1` перед младшим словом; `__HAL_SCR1_TIMER_GET_CMP()` не защищает от перехода между словами (в отличие от `GET_TIME`, использующего CSR-чтение с проверкой).
18. `HAL_Time_SCR1TIM_Millis()` при сборке для `__MIK32__` размещается в ОЗУ (`RAM_ATTR`).