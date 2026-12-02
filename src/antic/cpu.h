#ifndef ANTIC_CPU_H
#define ANTIC_CPU_H

/* The interface of cpu.c: the processor levels of the targets, their
   names and the default of each target. */

#include <stdbool.h>
#include <stdint.h>

/* The level ids are the ones the runtime reads, so they have one
   definition and this header takes it. */
#include "../rt/cpu_level.h"
#include "target.h"

/* A processor level is a code-generation setting and not a target. The
   six targets stay six, and each has a default level that --cpu
   overrides. docs/anti-language-additions.md settles the defaults under
   "CPU levels". */
enum cpu_level {
    CPU_V1,
    CPU_V2,
    CPU_V3,
    CPU_ARMV8_0,
    CPU_ARMV8_2,
    CPU_ARMV8_5,
    CPU_LEVEL_COUNT
};

/* The name of level as --cpu takes it, from the table of the runtime: v1,
   armv8.2 and the others. */
const char *cpu_name(enum cpu_level level);

/* The architecture whose level this is. */
enum target_arch cpu_arch(enum cpu_level level);

/* The id of level that the runtime reads, from src/rt/cpu_level.h. */
int32_t cpu_id(enum cpu_level level);

/* The -march= value of clang, which builds the native libraries of the
   runtime archive for a level. */
const char *cpu_clang_arch(enum cpu_level level);

/* The default level of a target: x86-64-v3 on both x86_64 targets, and
   per operating system on ARM64. */
enum cpu_level cpu_default(enum target t);

/* Store the level named name when it belongs to the architecture of
   target t. Returns false for a name that no level of that architecture
   carries. */
bool cpu_from_name(const char *name, enum target t, enum cpu_level *level);

#endif
