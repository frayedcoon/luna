#include "kernel/mutex.h"
#include "arch/mutex.h"
#include "kernel/thread.h"

extern void sv_schedule_routine(void*);

static void kwait(const void *object) {
    thread_suspend(thread_get(NULL), object);
    sv_schedule_routine(NULL);
}

static void ksignal(const void *object) {
    thread_signal(object);
    sv_schedule_routine(NULL);
}

void mutex_lock(struct mutex_t *handle) {
    arch_mutex_lock(&handle->handle, kwait, handle);
}

void mutex_unlock(struct mutex_t *handle) {
    arch_mutex_unlock(&handle->handle, ksignal, handle);
}
