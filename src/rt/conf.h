/* The options of the runtime, which a program takes on its command line
   under the prefix --anti. */

#ifndef ANTI_RT_CONF_H
#define ANTI_RT_CONF_H

#include <stdint.h>

/* The largest count of workers that --anti.threads takes. */
#define ANTI_RT_THREADS_MAX INT32_MAX

/* Take the argument arg when it starts with --anti. and give 1, or leave
   it to the program and give 0. An option the runtime does not know and a
   value an option does not take end the program with status 70. The start
   of the program calls it on each argument, before main and on the one
   thread there is. */
int anti_rt_conf_option(const char *arg);

/* The count of --anti.threads, or 0 when the command line names none. */
int32_t anti_rt_conf_threads(void);

#endif
