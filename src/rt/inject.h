/* The slot of an injectable interface, which the pass over the whole
   program fills. */

#ifndef ANTI_RT_INJECT_H
#define ANTI_RT_INJECT_H

/* The slot of one injectable interface, which every site calls through.
   It holds the function that gives the provider. */
struct anti_inject_slot {
    void *provider;
};

#endif
