/* A C library that leaves functions to its user, as sdk.h would declare
   them: app_init, app_step and app_event. The programs abi_sdk.anti and
   abi_sdk_called.anti define them. */

#include "../binary_stdio.h"
#include <stdint.h>

struct event {
    int32_t code;
    double at;
    uint8_t flags[3];
};

int32_t app_init(void);
int8_t app_step(int8_t by);
int32_t app_event(struct event e);

int32_t sdk_run(void);
int32_t sdk_send(int32_t code);

int32_t sdk_run(void)
{
    return app_init() * 10 + app_step(-2);
}

int32_t sdk_send(int32_t code)
{
    struct event e = {code, 0.5, {1, 2, 3}};

    return app_event(e);
}
