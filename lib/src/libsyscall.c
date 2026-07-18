#if !KERNEL
#include "lib/syscall.h"
#include "common/sys.h"
#include "arch/lib.h"



#define CONNECT_TIMEOUT_MS 500

static void *expect_answer(void * volatile * ptr, void *init_value, uint32_t timeout) {
    while (timeout--) {
        if (*ptr != init_value) {
            return (void *) *ptr;
        }

        sleep(1);
    }

    return NULL;
}

void sleep(int msec) {
    ENTRY();
    thread_sleep_request req = {
        .msec = msec,
    };

    sv_call(SVC_RESCHEDULE, &req);
    EXIT_VOID();
}

void yield(void) {
    ENTRY();
    thread_sleep_request req = {0};

    sv_call(SVC_RESCHEDULE, &req);
    EXIT_VOID();
}

void wait(const void *object) {
    ENTRY();
    thread_wait_request req = {
        .object        = object,
    };

    sv_call(SVC_WAIT, &req);
    EXIT_VOID();
}

void signal(const void * object) {
    ENTRY();
    thread_signal_request req = {
        .object        = object,
    };

    sv_call(SVC_WAKEUP, &req);
    EXIT_VOID();
}

void *malloc(uint16_t size) {
    ENTRY();
    memory_request req = {
        .size       = size,
        .ptr        = NULL,
    };

    sv_call(SVC_MEMORY, &req);

    EXIT(req.ptr);
}

void *zmalloc(uint16_t size) {
    ENTRY();
    memory_request req = {
        .size       = size,
        .ptr        = NULL,
    };

    sv_call(SVC_MEMORY, &req);

    if (req.ptr && req.size) {
        __builtin_bzero(req.ptr, req.size);
    }

    EXIT(req.ptr);
}

void *realloc(void *ptr, uint16_t size) {
    ENTRY();
    memory_request req = {
        .size       = size,
        .ptr        = ptr,
    };

    sv_call(SVC_MEMORY, &req);

    EXIT(req.ptr);
}

void free(void *ptr) {
    ENTRY();
    memory_request req = {
        .size       = 0,
        .ptr        = ptr,
    };

    sv_call(SVC_MEMORY, &req);
    EXIT_VOID();
}

const
void *create_thread(void (*task)(), const char *name, uint8_t priority) {
    ENTRY();
    thread_create_request req = {
        .name          = name,
        .task          = task,
        .priority      = priority,
        .thread        = NULL,
    };

    sv_call(SVC_THREAD_CREATE, &req);

    EXIT(req.thread);
}

const
void *get_thread(const char *name) {
    ENTRY();
    thread_get_request req = {
        .name          = name,
        .thread        = NULL,
    };

    sv_call(SVC_THREAD_PID, &req);

    EXIT(req.thread);
}

int destroy_thread(const void * thread) {
    ENTRY();
    thread_destroy_request req = {
        .thread        = thread,
        .result        = -21,
    };

    sv_call(SVC_THREAD_DESTROY, &req);

    EXIT(req.result);
}

const
void *popen(const void *dest_thread, uint8_t *buffer, uint32_t buffer_size) {
    ENTRY();
    pipe_create_request req = {
        .pipe           = NULL,
        .dest_thread    = dest_thread,
        .buffer         = buffer,
        .buffer_size    = buffer_size,
    };

    sv_call(SVC_PIPE_OPEN, &req);

    EXIT(req.pipe);
}

const
void *precv(void) {
    ENTRY();
    pipe_recv_request req = {
        .pipe          = NULL,
    };

    sv_call(SVC_PIPE_RECV, &req);

    EXIT(req.pipe);
}

int write(const void *dest, const void *data, uint32_t data_size) {
    ENTRY();
    rw_request req = {
        .result    = 0,
        .dest      = dest,
        .data      = (void *) data,
        .data_size = data_size,
    };

    sv_call(SVC_WRITE, &req);

    EXIT(req.result);
}

int read(const void *dest, void *data, uint32_t data_size) {
    ENTRY();
    rw_request req = {
        .result    = 0,
        .dest      = dest,
        .data      = (void *) data,
        .data_size = data_size,
    };

    sv_call(SVC_READ, &req);

    EXIT(req.result);
}

const
void *peer(const void *dest) {
    ENTRY();
    socket_peer_request req = {
        .peer      = NULL,
        .sock      = dest,
    };

    sv_call(SVC_PEER, &req);

    EXIT(req.peer);
}

int close(const void *dest) {
    ENTRY();
    socket_close_request req = {
        .result    = -21,
        .sock      = dest,
    };

    sv_call(SVC_CLOSE, &req);

    EXIT(req.result);
}

int socket(uint8_t port) {
    ENTRY();
    socket_open_request req = {
        .result             = -21,
        .port               = port,
    };

    sv_call(SVC_SOCK_OPEN, &req);

    EXIT(req.result);
}

const
void *connect(uint8_t port, uint32_t buffer_size) {
    ENTRY();
    void * volatile reply = connect;

    socket_connect_request req = {
        .result                = -21,
        .port                  = port,
        .buffer_size           = buffer_size,
        .reply_ptr             = (const void **) &reply,
    };

    sv_call(SVC_SOCK_CONN, &req);
    if (req.result) {
        EXIT(NULL);
    }

    EXIT(expect_answer(&reply, connect, CONNECT_TIMEOUT_MS));
}

const
void *listen(uint8_t port) {
    ENTRY();
    socket_port_request req = {
        .client    = NULL,
        .port      = port,
    };

    sv_call(SVC_SOCK_LISTEN, &req);

    EXIT(req.client);
}

const
void *accept(uint8_t port, const void *client, uint32_t buffer_size) {
    ENTRY();
    socket_reply_request req = {
        .conn                = NULL,
        .port                = port,
        .client              = client,
        .buffer_size         = buffer_size,
        .accept              = 1,
    };

    sv_call(SVC_SOCK_REPLY, &req);

    EXIT(req.conn);
}

const
void *decline(uint8_t port, const void *client) {
    ENTRY();
    socket_reply_request req = {
        .conn                = NULL,
        .port                = port,
        .client              = client,
        .buffer_size         = 0,
        .accept              = 0,
    };

    sv_call(SVC_SOCK_REPLY, &req);

    EXIT(req.conn);
}

const
void *select(uint8_t port) {
    ENTRY();
    socket_port_request req = {
        .client    = NULL,
        .port      = port,
    };

    sv_call(SVC_SOCK_SELECT, &req);

    EXIT(req.client);
}

void std_io(const void **stdio) {
    ENTRY();
    ptr_request req = {
        .ptr = *stdio,
    };

    sv_call(SVC_STDIO, &req);

    *stdio = req.ptr;
    EXIT_VOID();
}

int debug_level(int level) {
    ENTRY();
    dbg_level_request req = {
        .level = level,
        .result = -1,
    };

    sv_call(SVC_DBG_LEVEL, &req);

    EXIT(req.result);
}

#endif
