/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* The SDK startup copies .ram_text. Keep this explicit for measured paths. */
#if defined(__riscv)
#define RAM_CODE __attribute__((section(".ram_text")))
#else
#define RAM_CODE
#endif
