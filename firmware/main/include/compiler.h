/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* The MIK32 startup code copies .ram_text from flash to SRAM. */
#if defined(__riscv)
#define RAM_FUNC __attribute__((section(".ram_text"), noinline))
#else
#define RAM_FUNC
#endif
#define FORCE_INLINE static inline __attribute__((always_inline))
