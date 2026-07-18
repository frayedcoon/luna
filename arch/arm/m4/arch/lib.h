#ifndef ARCH_LIB_H
#define ARCH_LIB_H

const void *pic_setup(void) __attribute__((used, naked, aligned(8), short_call, visibility("hidden")));

void pic_restore(const void * const prv_pic_base) __attribute__((naked, aligned(8), short_call, visibility("hidden")));



#define ENTRY()                                          \
    const void *_prv_pic_base = pic_setup();             \

#define EXIT(_ret)                                       \
    do {                                                 \
        __typeof__(_ret) _return_value = (_ret);         \
        pic_restore(_prv_pic_base);                      \
        return _return_value;                            \
    } while(0)

#define EXIT_VOID()                                      \
    do {                                                 \
        pic_restore(_prv_pic_base);                      \
        return;                                          \
    } while(0)

#endif
