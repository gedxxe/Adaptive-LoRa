/* SPDX-License-Identifier: GPL-3.0-only */
/* Linker expressions resolve wrapped references to the wrapper's address.
   Fail if either SDK call resolves to its original implementation. */
ASSERT(esp_core_dump_init == __wrap_esp_core_dump_init,
       "SDK core dump initialization is not suppressed")
ASSERT(esp_core_dump_write == __wrap_esp_core_dump_write,
       "SDK panic core dump writer is not suppressed")
ASSERT(!DEFINED(esp_core_dump_store), "SDK core dump storage code linked into firmware")
