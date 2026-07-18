#include "app/terminal.h"
#include "target/cfg.h"
#include "common/log.h"
#include "kernel/memory.h"
#include "lib/parser.h"
#include "fs/fs.h"
#include "fs/lib.h"
#include "fs/elf.h"
#include "srv/vfs.h"

#define TERMINAL_INPUT_BUFFER_SIZE  0x40

#define PROMPT_PREFIX  "luna "
#define PROMPT_POSTFIX ">"

#define foreach_cmd(_cmd) for(terminal_command_context *_cmd = &_terminal_start; _cmd < &_terminal_end; _cmd++)

extern terminal_command_context _terminal_start;
extern terminal_command_context _terminal_end;

static const usart_config stdio_config = {
    .baud_rate   = DEFAULT_BAUD_RATE,
    .buffer_size = TERMINAL_INPUT_BUFFER_SIZE,
    .port        = USART2_PORT,
    .tx_pin      = USART2_TX_PIN,
    .rx_pin      = USART2_RX_PIN,
};

usart_iface *stdio = NULL;

/**
 * @brief      prepare terminal before input
 */
static void terminal_new_cmd(void) {
    stdio->puts(stdio, PROMPT_PREFIX);
    stdio->puts(stdio, fs_current_path_get());
    stdio->puts(stdio, PROMPT_POSTFIX);
}

static int run_exe_entry(elf_entry entry, list_ifc *args, const void *pic_base) {
    register uint32_t r9_val asm("r9") = (uint32_t) pic_base;
    asm volatile("" : : "r"(r9_val));
    return entry(args);
}

/**
 * @brief      command-line parser/executor
 *
 * @param[in]  buffer  command buffer to parse
 *
 * @return     succes/failure of execution
 */
static int terminal_process_command(const char *buffer) {
    //! error flag
    int ret = -1;
    //! create arguments list
    list_ifc *command = parse_buffer(buffer, ' ', 1);
    if (!command) {
        return ret;
    }

    const list_node *arg = command->get_front(command);

    int found = 0;
    foreach_cmd(cmd) {
        if (!strcmp(arg->ptr, cmd->terminal_command_string)) {
            ret = cmd->terminal_cmd_handler(command);
            found = 1;
            break;
        }
    }

    if (!found) {
        char path_buf[VFS_BUF_MAX];
        snprintf(path_buf, VFS_BUF_MAX, "/bin/%s", (char *)arg->ptr);
        int fd = fopen(path_buf);
        if (fd > 0) {
            fclose(fd);
            const void *bin = elf_load_exe(path_buf);
            if (bin) {
                elf_entry entry = elf_get_entry(bin);
                if (entry) {
                    const void *got = elf_get_got(bin);
                    if (got) {
                        ret = run_exe_entry(entry, command, got);
                    } else {
                        ret = entry(command);
                    }
                } else {
                    LOG_ERR("No entry point in '%s'", path_buf);
                }
            } else {
                LOG_ERR("Failed to load '%s'", path_buf);
            }
        } else {
            LOG_ERR("Command '%s' not found (fd: %d)", (char *)arg->ptr, fd);
        }
    }

    //! free memory allocated for argument list
    command->destroy(command, cell_free);
    return ret;
}

void terminal_init(void) {
    //! initialize STDIO
    usart_init(STDIO, &stdio_config);
    stdio = usart_iface_get(STDIO);

    ptr_request req = {
        .ptr = stdio,
    };

    sv_call(SVC_STDIO, &req);

    init_dynamic_linker();
}

static void terminal_loop(void) {
    stdio->puts(stdio, "\n");
    terminal_new_cmd();
    while (1) {
        const char *cmd_buffer = stdio->buffer_drain(stdio);
        if (strlen(cmd_buffer) &&
            terminal_process_command(cmd_buffer)) {
            LOG_ERR("Invalid command/arguments. "
                    "Type \"help\" for list of available commands.");
        }
        terminal_new_cmd();
        stdio->set_buffer_locked(stdio, 0);
    }
}

KERNEL_SRV(terminal, terminal_loop, 4096, 1);
