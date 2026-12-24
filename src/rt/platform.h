/* The platform layer of the runtime: what the rest of src/rt asks of the
   system it runs on.

   DESIGN: rule 22 of docs/c-guidelines.md. A `#if` on the host system
   stands only in this header, in platform_posix.c and in
   platform_windows.c, and in platform_entry.c and platform_stdio.c,
   whose comments say why each is a file of its own. The build keeps one
   list of runtime sources, so the posix and the windows file are both
   compiled for every target. Each holds its code inside one `#if` of
   its own system. The other file of a target then compiles to
   nothing. Every function below takes and gives
   text as UTF-8, whatever the system uses underneath, with one exception
   by decision 7 of "Decisions of 2026-10-11": a file name keeps the
   bytes the system holds, UTF-8 or not, so that it opens its file. Linux
   holds any bytes. Windows holds UTF-16, and a surrogate of a name that
   pairs with no other stands as the three bytes of its value. macOS
   holds UTF-8 alone. */

#ifndef ANTI_RT_PLATFORM_H
#define ANTI_RT_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* 1 in the runtime of a Windows target and 0 elsewhere. anti.os asks it. */
int64_t anti_rt_is_windows(void);

#if defined(_WIN32)
/* The start of a Windows program: the C runtime of ucrtbase.dll set up
   for the program and its initialisers run, then program called with the
   arguments of the command line and its status given to exit.
   mainCRTStartup of platform_entry.c, the entry point the linker names,
   calls it. */
_Noreturn void anti_rt_windows_start(int (*program)(int, char **));
#endif

/* The message of an errno value, as a NUL-terminated C string that the
   caller does not free. It stays valid on its thread until the next
   call. */
const unsigned char *anti_rt_errno_text(int32_t code);

/* Nanoseconds from a clock that never moves backwards, whose zero has no
   meaning of its own. */
int64_t anti_rt_monotonic(void);

/* Nanoseconds since 1970-01-01T00:00:00Z. */
int64_t anti_rt_wall(void);

/* Wait for the given nanoseconds, or return at once for a count that is
   not positive. */
void anti_rt_sleep(int64_t nanoseconds);

/* Mark the heap block at p as kept from start to exit, so the leak check
   of a program of --memory-checks leaves it out of its report. The
   module that links such a program defines the function and calls the
   leak checker's own `__lsan_ignore_object`. The runtime's definition in
   the platform layer does nothing. */
void anti_rt_memory_kept(const void *p);

/* Register the leak check of a program of --memory-checks, which runs at
   exit. The object of the module that links such a program names it as a
   constructor, and no other program links it. In src/rt/leaks.c. */
void anti_rt_leaks_start(void);

/* Report the blocks the program lost, and give 1 when there are any. The
   module that links a program of --memory-checks defines the function and
   calls the leak check of AddressSanitizer. The runtime's definition in
   the platform layer gives 0. */
int anti_rt_leaks_found(void);

/* The architecture the runtime is compiled for, as a name of the layer.
   clang names it the same on every system. */
#if defined(__x86_64__)
#define ANTI_RT_X86_64 1
#elif defined(__aarch64__)
#define ANTI_RT_ARM64 1
#endif

/* DESIGN: the C main of src/rt/start.c calls the main of the program
   through anti.rt.main, the entry symbol that antic defines. A symbol with
   a dot is no C identifier, so the declaration names it with an assembler
   label, which this macro gives. Mach-O adds `_` to the symbols of C and
   ELF does not. COFF spells the symbol as an identifier, which the label
   names as it stands. */
#if defined(_WIN32)
#define ANTI_RT_ENTRY_LABEL __asm__("_A4anti2rt_main")
#elif defined(__APPLE__)
#define ANTI_RT_ENTRY_LABEL __asm__("_anti.rt.main")
#else
#define ANTI_RT_ENTRY_LABEL __asm__("anti.rt.main")
#endif

/* DESIGN: a function of the runtime that stays a call in the program,
   also where the LTO of a release build could inline it. The allocation
   of `alloc [n]T` in src/rt/mem.c needs it, since LLVM removes a malloc
   that stands in the program with its free. */
#define ANTI_RT_NOINLINE __attribute__((noinline))

/* DESIGN: a function of the runtime that has no frame of its own. A report of
   the memory checks starts at the frame that asked, so the check of a read in
   src/rt/patterns.c stands in the function that reads. */
#define ANTI_RT_INLINE __attribute__((always_inline))

/* DESIGN: a function of the runtime whose own reads the memory checks leave
   alone. The check before a `free` in src/rt/object.c reads the byte that
   AddressSanitizer keeps before a block, which no other code may read. */
#define ANTI_RT_UNCHECKED __attribute__((no_sanitize("address")))

/* DESIGN: a function of the runtime that formats like printf, whose
   format is parameter f and whose arguments start at parameter a, or 0
   for a va_list. clang then checks the arguments of every call, and the
   test rt_format_attribute refuses such a function without it. */
#define ANTI_RT_PRINTF(f, a) __attribute__((format(printf, f, a)))

/* DESIGN: the C main of src/rt/start.c takes the arguments and the
   environment of the process from the layer, as strings of valid UTF-8
   ended by a NUL. macOS and Linux give bytes, argv and the environment of
   the C library, and the layer repairs a byte that is no UTF-8 into
   U+FFFD. Windows gives UTF-16, the command line split by the rules of
   the C runtime of Microsoft and GetEnvironmentStringsW. The argv of the
   C runtime there is in the ANSI code page and is not read. Each string
   is a block of its own that lives until exit, and the list one block
   the caller frees. NULL when memory runs out. */

/* The arguments of the process into a list of *count strings. argc and
   argv are the ones of main. */
char **anti_rt_process_arguments(int argc, char **argv, size_t *count);

/* The variables of the environment as name=value, into a list of *count
   strings. */
char **anti_rt_process_environment(size_t *count);

/* Make stdout and stderr write every byte as it stands. The C streams of
   Windows start in text mode, which writes CRLF for each LF, and the
   streams of macOS and Linux write bytes already. */
void anti_rt_streams_binary(void);

/* Hold a stream of C for this thread, so the calls until the release write
   without another thread between them. It is the lock that each call takes
   for itself, and the holds nest. */
void anti_rt_stream_hold(FILE *f);

/* Hold a stream as anti_rt_stream_hold does where no other thread holds it,
   and give whether this one does. Windows waits, since its C library can not
   ask. */
bool anti_rt_stream_try(FILE *f);

/* End one hold of the stream by this thread. */
void anti_rt_stream_release(FILE *f);

/* Memory of size bytes, at least 1, that `free` of C releases, or NULL.
   It stands at align, a power of two, where the platform has such memory.
   Windows has none, and its memory stands at the alignment of malloc. */
void *anti_rt_malloc_aligned(size_t size, size_t align);

/* DESIGN: the processor check of src/rt/cpu.c reads what the machine
   offers. x86_64 reads it with the instructions CPUID and XGETBV, the same
   on every system, which C has no words for, so the layer gives the two.
   ARM64 has the system answer by a query of its own, and the layer gives
   the level the answer means. */
#if defined(ANTI_RT_X86_64)
/* eax, ebx, ecx and edx of CPUID for leaf and sub-leaf, into out. */
void anti_rt_cpuid(uint32_t leaf, uint32_t sub, uint32_t out[4]);
/* XCR0, which says whether the system saves the SSE and the AVX state.
   Only a processor whose CPUID gives OSXSAVE runs the instruction. */
uint64_t anti_rt_xcr0(void);
#elif defined(ANTI_RT_ARM64)
/* The level of enum anti_cpu_level of src/rt/cpu_level.h that the system
   reports for the machine. */
int32_t anti_rt_arm64_level(void);
#endif

/* DESIGN: a monitor is a lock of the system with two condition
   variables, numbered 0 and 1. A thread waits on one while it holds the
   lock, and the wait gives the lock back until a wake. A monitor is the
   one form of a lock and a condition the runtime has: the pool of
   src/rt/threads.c, the channels of src/rt/sync.c and every lock at
   file scope. */
struct anti_rt_monitor;

/* The locks the runtime keeps at file scope. Each is a monitor with an
   initializer of the system, so it is ready before main, and the storage
   stands in the platform file. A new one is a new name here. */
enum anti_rt_lock {
    ANTI_RT_LOCK_POOL,          /* the pool and its jobs, src/rt/threads.c */
    ANTI_RT_LOCK_ORDERS,        /* the orders of the locks, src/rt/lock.c */
    ANTI_RT_LOCK_TRACE_TEXTS,   /* the kept texts of src/rt/trace.c */
    ANTI_RT_LOCK_TRACE_FILES,   /* the files and build ids, src/rt/trace.c */
    ANTI_RT_LOCK_DEBUG,         /* the debugger library of the system */
    ANTI_RT_LOCK_TEST,          /* the running test, src/rt/assert.c */
    ANTI_RT_LOCK_HANDLES,       /* the table of src/rt/handle.c */
    ANTI_RT_LOCK_COUNT
};

/* The monitor of the lock which, never NULL. */
struct anti_rt_monitor *anti_rt_monitor_of(enum anti_rt_lock which);

/* A monitor on the heap, or NULL when the system gives none. Memory
   that runs out stops the program. anti_rt_monitor_free ends it. */
struct anti_rt_monitor *anti_rt_monitor_new(void);

/* End a monitor of anti_rt_monitor_new and free it. No thread may hold
   it or wait on it then. */
void anti_rt_monitor_free(struct anti_rt_monitor *m);

/* Take the lock of m, and wait while another thread holds it. A thread
   that holds it already must not take it again. */
void anti_rt_monitor_hold(struct anti_rt_monitor *m);

/* Take the lock of m and give true, or give false at once while a thread
   holds it, this one too. */
bool anti_rt_monitor_try(struct anti_rt_monitor *m);

/* Give back the lock of m, which the thread holds. */
void anti_rt_monitor_release(struct anti_rt_monitor *m);

/* Wait on condition, 0 or 1, while the thread holds m. A wait may end
   without a wake, so the caller checks its own state in a loop. */
void anti_rt_monitor_wait(struct anti_rt_monitor *m, int condition);

/* Wake one thread that waits on condition of m, if one does. */
void anti_rt_monitor_wake_one(struct anti_rt_monitor *m, int condition);

/* Wake every thread that waits on condition of m. */
void anti_rt_monitor_wake_all(struct anti_rt_monitor *m, int condition);

/* Take the lock which, as anti_rt_monitor_hold takes its monitor. */
static inline void anti_rt_lock_hold(enum anti_rt_lock which)
{
    anti_rt_monitor_hold(anti_rt_monitor_of(which));
}

/* Give back the lock which, which the thread holds. */
static inline void anti_rt_lock_release(enum anti_rt_lock which)
{
    anti_rt_monitor_release(anti_rt_monitor_of(which));
}

/* DESIGN: the word of a lock is one word of the program's own memory, and
   the system keeps nothing for it until a thread has to wait: a futex
   word on Linux, os_unfair_lock on macOS and SRWLOCK on Windows. Zero is
   the unlocked state of all three, so memory that nothing wrote holds an
   unlocked word. The word is four bytes on Linux and macOS and eight on
   Windows, so the eight bytes of an `int` hold it on every target. The
   platform files check that the struct has the size and the alignment of
   the lock of the system. */
#if defined(_WIN32)
struct anti_rt_word {
    void *opaque;
};
#else
struct anti_rt_word {
    uint32_t opaque;
};
#endif

/* Take the word w, and wait while another thread holds it. The word
   is no recursive lock: a thread that holds it must not take it again. */
void anti_rt_word_lock(struct anti_rt_word *w);

/* Give back the word w, which the thread holds. */
void anti_rt_word_unlock(struct anti_rt_word *w);

/* Start a thread that runs body and ends with it. Nothing joins the
   thread. Returns 0, or -1 when the system starts none. Memory that runs
   out stops the program. */
int anti_rt_thread_start(void (*body)(void));

/* The block of the heap that holds the thread-local variables of the
   calling thread in the image of the runtime, made by the call, or NULL
   where the system keeps them elsewhere. Only macOS has one. */
const void *anti_rt_thread_block(void);

/* A number of the calling thread that no other running thread has. It
   makes no thread-local variable, so it takes no memory. */
uint64_t anti_rt_thread_number(void);

/* The processors the machine that runs the program has online, at
   least 1. */
int64_t anti_rt_processors(void);

/* The value of the environment variable name, in memory the caller
   frees, into *value. *value is NULL when the variable is unset or
   empty. Returns 0, or -1 when memory runs out. macOS and Linux give the
   bytes the system holds, so a path keeps the bytes of its file name.
   Windows reads the variable as UTF-16 and gives it as UTF-8, so a value
   of any length and any character comes through. A value that is no
   valid UTF-16 counts as unset there. */
int anti_rt_getenv(const char *name, char **value);

/* DESIGN: a path in the calls of files below is UTF-8 ended by a NUL.
   Each call reports a failure through errno alone, so anti.fs builds
   every error with os.SystemError.from_errno on every system. Windows takes
   its paths as UTF-16, through the wide functions of the C runtime,
   which set errno as well. The Win32 calls set an error of their own and
   are not used. A path that is no valid UTF-8 fails there with EINVAL. */

/* How anti_rt_file_open opens a file. Every mode is binary, so no byte
   is translated on Windows. Writing creates the file or empties the one
   that is there, and appending creates it or writes after its end. */
#define ANTI_FILE_READ 0
#define ANTI_FILE_WRITE 1
#define ANTI_FILE_APPEND 2

/* Open the file in mode, one of the three above. NULL with errno set
   when it fails, and EINVAL for any other mode. */
FILE *anti_rt_file_open(const char *path, int mode);

/* The offset of the stream in 64 bits, or -1 with errno set. */
int64_t anti_rt_file_tell(FILE *file);

/* Move the stream to offset from whence, SEEK_SET, SEEK_CUR or SEEK_END.
   Returns 0, or -1 with errno set. */
int anti_rt_file_seek(FILE *file, int64_t offset, int whence);

/* 1 when the stream reads a directory and 0 otherwise. macOS and Linux
   open a directory as a stream, and Windows opens none. */
int anti_rt_file_is_directory(FILE *file);

/* Remove the file at path. Returns 0, or -1 with errno set.

   DESIGN: a directory is refused before the call, with EISDIR on every
   system, by B-9 of docs/v2-spec.md. remove of C takes an empty one on
   macOS and Linux and gives EACCES on Windows. unlink gives EPERM on
   macOS and EISDIR on Linux, and root may unlink a directory on some
   file systems. A link to a directory is no directory on macOS and
   Linux, and the link goes. */
int anti_rt_file_remove(const char *path);

/* Give the file at from the path to. Returns 0, or -1 with errno set. */
int anti_rt_file_rename(const char *from, const char *to);

/* Make the directory at path, whose parent must be there, with the rights
   that the system gives by default. Returns 0, or -1 with errno set.
   errno is EEXIST for a path that names anything that is there. */
int anti_rt_directory_make(const char *path);

/* Remove the empty directory at path. Returns 0, or -1 with errno set.
   errno is EEXIST for a directory that holds an entry, and ENOTDIR for a
   path that names no directory.

   DESIGN: ENOTEMPTY has another number on macOS, on Linux and on Windows,
   and B-9 of docs/v2-spec.md asks for one. POSIX gives rmdir the choice
   between ENOTEMPTY and EEXIST here, and EEXIST is 17 on all three. */
int anti_rt_directory_remove(const char *path);

/* Call each with the name of every entry of the directory at path, as
   the file name above keeps it and in the order the system gives them,
   `.` and `..` included. A name is never repaired. each
   returns 0 to go on, or -1 with errno set to stop the listing. Returns
   0, or -1 with errno set, from each or from the system. An empty path
   names no directory and gives ENOENT, and a file gives ENOTDIR. On
   Windows `C:` names the current directory of the drive, as the system
   reads it. */
int anti_rt_directory_list(const char *path,
                           int (*each)(void *context,
                                       const unsigned char *name,
                                       size_t length),
                           void *context);

/* DESIGN: a stack trace asks the system three things: the walk of the
   frames, the module an address lies in and, on Windows, the debugger
   library for a name and a line. src/rt/trace.c reads the symbol tables
   and the line tables itself. The format of the module tells it which
   reader, a value of the run and not a `#if`. */

/* The return addresses of the caller and the calls above it, at most
   room of them into into, less the skip innermost. Gives the count. A
   room below one gives none, and a skip below zero counts as zero. The
   walk has no bound of its own: anti.lang.StackTrace, which calls it,
   gives the room of the frames it keeps. */
int64_t anti_rt_trace_walk(uint64_t *into, int64_t room, int64_t skip);

/* The bytes that the stack of this thread has left below its caller, or 0
   where the caller stands on another stack, as a handler of a signal may. */
size_t anti_rt_stack_left(void);

/* The bytes of a file in pages of the system, and the time of its last
   change in nanoseconds since 1970. */
struct anti_rt_pages {
    uint8_t *bytes;
    size_t size;
    int64_t changed;
};

/* Read the file at path whole into pages of the system, which the caller
   may change and gives back with anti_rt_pages_free. false for a path that
   is no regular file with bytes, and for a read that fails.

   DESIGN: a trap reads its files through this, since it may come while the
   heap is damaged or its lock is held. Windows gives false: no file is read
   there, since DbgHelp reads the PDB.

   DESIGN: antic refuses an `export fn` with the name of a C function that the
   runtime calls, and `close` is a plain word that a program may want. So
   fclose of a stream closes the descriptor. That stream takes the heap, which
   a trap must not touch. trap is true for a trap, which leaves its
   descriptors open, since the program aborts right after. */
bool anti_rt_pages_read(const char *path, bool trap,
                        struct anti_rt_pages *out);

/* Give the pages of p back, whose bytes are NULL after it. */
void anti_rt_pages_free(struct anti_rt_pages *p);

/* Whether a file that last changed at the time changed is older than both the
   file at path and the start of this process. false where the system gives one
   of them not. Mach-O alone asks. */
bool anti_rt_older_than_program(int64_t changed, const char *path);

enum anti_rt_image_format {
    /* The header of the image lies at base, and its symbol table is read
       in memory. The line table stands in the objects of its debug map. */
    ANTI_RT_IMAGE_MACHO,
    /* The file at path holds the symbol table and the line table, and
       base is the bias of its addresses in memory. */
    ANTI_RT_IMAGE_ELF,
    /* The debugger library reads the PDB, through anti_rt_debug_lookup. */
    ANTI_RT_IMAGE_PE
};

/* DESIGN: every module of one system has one format, so anti_rt_module_at
   gives this value alone. The frames of a trap choose their reader by it and
   not by the value of the run. A release program that links a trap then
   leaves the readers of the other two formats out, 2.5 KB on macOS. */
#if defined(__APPLE__)
#define ANTI_RT_IMAGE_SYSTEM ANTI_RT_IMAGE_MACHO
#elif defined(_WIN32)
#define ANTI_RT_IMAGE_SYSTEM ANTI_RT_IMAGE_PE
#else
#define ANTI_RT_IMAGE_SYSTEM ANTI_RT_IMAGE_ELF
#endif

/* The room of a path the layer gives, its NUL included. */
#define ANTI_RT_PATH_ROOM 4096

/* The module an address lies in, as the loader of the system knows it. */
struct anti_rt_module {
    enum anti_rt_image_format format;
    /* Where the module lies in memory, which the text of a trace counts
       offsets from. */
    uint64_t base;
    /* ELF alone: the program headers of the module in memory, 56 bytes
       each, and their count. */
    const void *headers;
    size_t header_count;
    /* true when the layer found the notice `anti_licenses` of the module,
       which notice then gives in memory or NULL for none. false leaves it
       to the reader of the format: Mach-O on macOS, and ELF on Linux for
       every module but the runtime's own. */
    bool notice_read;
    const char *notice;
    /* The path of the file in UTF-8, empty when it does not fit. */
    char path[ANTI_RT_PATH_ROOM];
};

/* Fill out with the module that holds the byte at address. false for an
   address outside every module. */
bool anti_rt_module_at(uint64_t address, struct anti_rt_module *out);

/* The room of the name of a symbol the debugger library gives, its NUL
   included. */
#define ANTI_RT_SYMBOL_ROOM 513

/* What the debugger library of the system knows of the code at an
   address. A text is empty and line 0 where it knows nothing. */
struct anti_rt_debug_answer {
    char function[ANTI_RT_SYMBOL_ROOM];   /* as the symbol table spells it */
    char file[ANTI_RT_PATH_ROOM];
    int64_t line;
};

/* Ask the debugger library of the system for the code at address in the
   module at base: DbgHelp on Windows, which reads the PDB of every
   Windows link. macOS and Linux have none, and the answer is empty. */
void anti_rt_debug_lookup(uint64_t address, uint64_t base,
                          struct anti_rt_debug_answer *out);

/* Write the absolute path of the executable of the process to out, which
   has room for ANTI_RT_PATH_ROOM bytes, with a NUL after it. A path that
   is longer, or that the system does not name, is empty. */
void anti_rt_program_path(char *out);

/* Fill the count bytes at out from the random source of the system:
   arc4random on macOS, getrandom on Linux and rand_s on Windows. Returns
   0, or -1 when the system gave fewer bytes. */
int anti_rt_entropy(void *out, size_t count);

/* DESIGN: a Sleep of Windows takes 32 bits of milliseconds, and the
   largest of them means to wait for ever. A long wait is therefore a
   loop of steps of at most a day. A step rounds up to the whole
   millisecond, so that a wait is never shorter than asked, as nanosleep
   guarantees on the other systems. */
#define ANTI_RT_SLEEP_STEP_MAX 86400000

/* The milliseconds of the next Sleep of a wait with nanoseconds left,
   which is above 0. */
static inline uint32_t anti_rt_sleep_step(int64_t nanoseconds)
{
    int64_t milliseconds = nanoseconds / 1000000 +
                           (nanoseconds % 1000000 != 0 ? 1 : 0);

    return milliseconds > ANTI_RT_SLEEP_STEP_MAX
               ? (uint32_t)ANTI_RT_SLEEP_STEP_MAX
               : (uint32_t)milliseconds;
}

#endif
