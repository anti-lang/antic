/* The runtime of anti.lang.StackTrace and of the frames that `fail`
   captures. */

#ifndef ANTI_RT_TRACE_H
#define ANTI_RT_TRACE_H

#include <stdbool.h>
#include <stdint.h>

#include "str.h"

/* The layout of anti.lang.RawFrame. */
struct anti_raw_frame {
    uint64_t address;
    struct anti_text module;
    struct anti_text build_id;
    uint64_t base;
};

/* The layout of anti.lang.Frame. */
struct anti_frame {
    uint64_t address;
    struct anti_text function;
    struct anti_text file;
    int64_t line;
};

/* Whether `fail` captures the frames of the error it gives. The build
   decides, on in dev mode and off in release, and --anti.backtrace turns
   them on in a release build. */
bool anti_rt_backtrace_on(void);

/* The default of anti_rt_backtrace_on, which the pass over the whole
   program writes as `anti_rt_backtrace_default`: on is 1 in a dev build
   and 0 in release. */
struct anti_backtrace_default {
    int64_t on;
};

extern const struct anti_backtrace_default anti_rt_backtrace_default;

/* anti_rt_trace_walk, the walk of the frames, is a call of the platform
   layer in platform.h. */

/* Fill out with the module that address lies in, the build id of the
   module and its load base. Both texts are empty and the base is 0 for
   an address outside every module. */
void anti_rt_trace_frame(uint64_t address, struct anti_raw_frame *out);

/* The number of the module of frame i in the text of a trace: the count
   of distinct modules that frames before it reach first, or -1 outside
   every module. */
int64_t anti_rt_trace_module(const struct anti_raw_frame *frames, int64_t i);

/* The most frames that a trap writes, as anti.lang.StackTrace keeps. */
#define ANTI_RT_TRACE_FRAMES 64

/* Write the frames of the count return addresses to standard error, at
   most ANTI_RT_TRACE_FRAMES: one line per module, then one per frame. A
   dev build puts the function of a frame after it, and its place as
   `<file>:<line>` where the line table names one, and leaves out the
   functions of the runtime that made the trap. On Windows, in a program
   without its symbols and where the stack has little left it names none. It takes no memory of the
   heap and no lock of the runtime. */
void anti_rt_trace_write(const uint64_t *addresses, int64_t count);

/* Whether the frames of a trace that the program writes have names: in a dev
   build whose program keeps its symbols, where the stack has room for the
   readers. Never on Windows. */
bool anti_rt_trace_named(void);

/* Write to room what follows the raw form of the frame at address in such a
   trace: a blank and the function, then a blank and its place as
   `<file>:<line>` where the line table names one. Gives the count of bytes,
   at most size, and 0 for a frame without a name. A caller asks
   anti_rt_trace_named first. It takes no memory of the heap and no lock. */
int64_t anti_rt_trace_name(uint64_t address, unsigned char *room,
                           int64_t size);

/* Fill out with the function of the frame from the symbol table. Its
   file and line come from the line table when the build carries one.
   DESIGN: the image and its file come from the address, as the loader of
   this process knows it, never from the module and base the frame
   records. A program may write a StackTrace of its own, and a
   record that named them would let it choose the memory and the
   file symbolize reads. */
void anti_rt_trace_symbolize(const struct anti_raw_frame *frame,
                             struct anti_frame *out);

#endif
