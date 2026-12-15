/**
 * @file esc.h
 * @brief Драйвер 4 каналов ESC (DShot300 в SRAM + PWM 400 Гц на TIMER32_1),
 *        переназначение каналов M1..M4 -> D3/D5/D6/D9 и реверс вращения по DShot (cmd 20/21).
 */
#ifndef ESC_H
#define ESC_H

#include "hw_regs.h"
#include "tune_cfg.h"

#define DSHOT_CMD_BEEP3     (3U)
#define DSHOT_CMD_SPIN_NORM (20U) /* Обычное вращение (BLHeli_S 16.7, без записи EEPROM) */
#define DSHOT_CMD_SPIN_REV  (21U) /* Реверс вращения  (BLHeli_S 16.7, без записи EEPROM) */

typedef enum {
    ESC_PROTO_DSHOT300 = 0,
    ESC_PROTO_PWM_400  = 1,
    ESC_PROTO_COUNT    = 2
} ESC_Proto_t;

typedef struct {
    ESC_Proto_t protocol;
    bool        armed;
    bool        slew_en;
    uint8_t     ch_map[ESC_MOTORS];      /* Логический луч (0=RR..3=FL) -> физ. выход (0=D3..3=D9) */
    bool        motor_rev[ESC_MOTORS];   /* false = cmd 20 (NORM), true = cmd 21 (REV)             */
    uint8_t     dir_cmd_rem;             /* Счётчик неблокирующей отправки cmd 20/21 в DISARMED    */
    uint16_t    target_us[ESC_MOTORS];   /* По логическим лучам M1(RR)..M4(FL)                     */
    uint16_t    current_us[ESC_MOTORS];  /* По логическим лучам M1(RR)..M4(FL)                     */
    uint16_t    dshot_val[ESC_MOTORS];   /* По логическим лучам M1(RR)..M4(FL)                     */
    uint16_t    dshot_frame[ESC_MOTORS]; /* По физическим пинам D3(0), D5(1), D6(2), D9(3)         */
    uint32_t    pwm_ocr[ESC_MOTORS];     /* По физическим каналам TIM32_1 CH[0..3]                 */
} ESC_t;

void          esc_init(ESC_t *drv, ESC_Proto_t proto);
void          esc_select_proto(ESC_t *drv, ESC_Proto_t proto);
const char   *esc_proto_name(ESC_Proto_t proto);
const char   *esc_pin_name(uint8_t phys_idx);
const char   *esc_motor_name(uint8_t motor_idx);
RAM_FUNC void esc_set_armed(ESC_t *drv, bool arm);
RAM_FUNC void esc_apply_dir_async(ESC_t *drv);
void          esc_toggle_dir(ESC_t *drv, uint8_t motor_idx);
void          esc_beep(ESC_t *drv, uint16_t cmd);
RAM_FUNC void esc_write_500hz(ESC_t *drv, const uint16_t m_us[ESC_MOTORS]);

#endif /* ESC_H */
