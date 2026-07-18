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
                elf_unload_exe(bin);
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

#ifndef TERMINAL_HISTORY_SIZE
#define TERMINAL_HISTORY_SIZE 10
#endif

#define MAX_CANDIDATES 64

static char history[TERMINAL_HISTORY_SIZE][TERMINAL_INPUT_BUFFER_SIZE];
static int history_count = 0;
static int history_write_idx = 0;
static char temp_buffer[TERMINAL_INPUT_BUFFER_SIZE];

static void history_add(const char *cmd) {
    if (strlen(cmd) == 0) return;
    if (history_count > 0) {
        int last_idx = (history_write_idx - 1 + TERMINAL_HISTORY_SIZE) % TERMINAL_HISTORY_SIZE;
        if (strcmp(history[last_idx], cmd) == 0) {
            return;
        }
    }
    strncpy(history[history_write_idx], cmd, TERMINAL_INPUT_BUFFER_SIZE - 1);
    history[history_write_idx][TERMINAL_INPUT_BUFFER_SIZE - 1] = 0;
    history_write_idx = (history_write_idx + 1) % TERMINAL_HISTORY_SIZE;
    if (history_count < TERMINAL_HISTORY_SIZE) {
        history_count++;
    }
}

static void trim_trailing_spaces(char *str) {
    int len = strlen(str);
    while (len > 0 && str[len - 1] == ' ') {
        str[len - 1] = 0;
        len--;
    }
}

static uint32_t reprint_prev_len = 0;

static void reprint_line(const char *buffer) {
    stdio->putc(stdio, '\r');
    stdio->puts(stdio, PROMPT_PREFIX);
    stdio->puts(stdio, fs_current_path_get());
    stdio->puts(stdio, PROMPT_POSTFIX);
    stdio->puts(stdio, buffer);

    uint32_t curr_len = strlen(buffer);
    if (reprint_prev_len > curr_len) {
        for (uint32_t i = 0; i < reprint_prev_len - curr_len; i++) {
            stdio->putc(stdio, ' ');
        }
        stdio->putc(stdio, '\r');
        stdio->puts(stdio, PROMPT_PREFIX);
        stdio->puts(stdio, fs_current_path_get());
        stdio->puts(stdio, PROMPT_POSTFIX);
        stdio->puts(stdio, buffer);
    }
    reprint_prev_len = curr_len;
}

static void terminal_read_line(char *buffer, uint32_t max_len) {
    uint32_t buf_idx = 0;
    buffer[0] = 0;
    int history_offset = -1;
    reprint_prev_len = 0;

    while (1) {
        char input = stdio->getc(stdio);

        //! Escape sequence (e.g. arrow keys)
        if (input == 27) {
            char next1 = stdio->getc(stdio);
            if (next1 == '[') {
                char next2 = stdio->getc(stdio);
                //! Up Arrow
                if (next2 == 'A') {
                    if (history_count > 0 && history_offset < history_count - 1) {
                        if (history_offset == -1) {
                            strncpy(temp_buffer, buffer, max_len - 1);
                            temp_buffer[max_len - 1] = 0;
                        }
                        history_offset++;
                        int idx = (history_write_idx - 1 - history_offset + TERMINAL_HISTORY_SIZE * 2) % TERMINAL_HISTORY_SIZE;
                        strncpy(buffer, history[idx], max_len - 1);
                        buffer[max_len - 1] = 0;
                        buf_idx = strlen(buffer);
                        reprint_line(buffer);
                    }
                //! Down Arrow
                } else if (next2 == 'B') {
                    if (history_offset >= 0) {
                        history_offset--;
                        if (history_offset == -1) {
                            strncpy(buffer, temp_buffer, max_len - 1);
                            buffer[max_len - 1] = 0;
                        } else {
                            int idx = (history_write_idx - 1 - history_offset + TERMINAL_HISTORY_SIZE * 2) % TERMINAL_HISTORY_SIZE;
                            strncpy(buffer, history[idx], max_len - 1);
                            buffer[max_len - 1] = 0;
                        }
                        buf_idx = strlen(buffer);
                        reprint_line(buffer);
                    }
                }
            }
            continue;
        }

        if (input == '\t') {
            int has_space = 0;
            for (uint32_t i = 0; i < buf_idx; i++) {
                if (buffer[i] == ' ') {
                    has_space = 1;
                    break;
                }
            }
            if (has_space) {
                //! Only autocomplete command name (first word)
                continue;
            }

            char prefix[TERMINAL_INPUT_BUFFER_SIZE];
            strncpy(prefix, buffer, buf_idx);
            prefix[buf_idx] = 0;

            char candidates[MAX_CANDIDATES][32];
            int candidate_count = 0;

            // Built-in commands
            foreach_cmd(cmd) {
                if (strncmp(cmd->terminal_command_string, prefix, strlen(prefix)) == 0) {
                    if (candidate_count < MAX_CANDIDATES) {
                        strncpy(candidates[candidate_count++], cmd->terminal_command_string, 31);
                    }
                }
            }

            // Executables in /bin
            int bin_fd = fopen("/bin");
            if (bin_fd > 0) {
                char dir_buf[VFS_BUF_MAX];
                int read_ret;
                while ((read_ret = fread(bin_fd, dir_buf, VFS_BUF_MAX - 1)) > 0) {
                    uint32_t displacement = 0;
                    while (read_ret > 0) {
                        dir_entry *entry = (void *) (dir_buf + displacement);
                        uint32_t entry_size = sizeof(dir_entry) + strsize(entry->name);

                        if (strncmp(entry->name, prefix, strlen(prefix)) == 0) {
                            int duplicate = 0;
                            for (int i = 0; i < candidate_count; i++) {
                                if (strcmp(candidates[i], entry->name) == 0) {
                                    duplicate = 1;
                                    break;
                                }
                            }
                            if (!duplicate && candidate_count < MAX_CANDIDATES) {
                                strncpy(candidates[candidate_count++], entry->name, 31);
                            }
                        }
                        displacement += entry_size;
                        read_ret -= entry_size;
                    }
                }
                fclose(bin_fd);
            }

            if (candidate_count == 1) {
                strncpy(buffer, candidates[0], max_len - 2);
                buffer[max_len - 2] = 0;
                strcat(buffer, " ");
                buf_idx = strlen(buffer);
                reprint_line(buffer);
            } else if (candidate_count > 1) {
                char lcp[32];
                strncpy(lcp, candidates[0], 31);
                lcp[31] = 0;
                for (int i = 1; i < candidate_count; i++) {
                    int j = 0;
                    while (lcp[j] && candidates[i][j] && lcp[j] == candidates[i][j]) {
                        j++;
                    }
                    lcp[j] = 0;
                }
                if (strlen(lcp) > strlen(prefix)) {
                    strncpy(buffer, lcp, max_len - 1);
                    buffer[max_len - 1] = 0;
                    buf_idx = strlen(buffer);
                    reprint_line(buffer);
                } else {
                    stdio->puts(stdio, "\r\n");
                    for (int i = 0; i < candidate_count; i++) {
                        stdio->puts(stdio, candidates[i]);
                        stdio->puts(stdio, "  ");
                    }
                    stdio->puts(stdio, "\r\n");
                    reprint_prev_len = 0;
                    reprint_line(buffer);
                }
            }
            continue;
        }

        if (input == '\b' || input == 127) {
            if (buf_idx > 0) {
                buf_idx--;
                buffer[buf_idx] = 0;
                reprint_line(buffer);
            }
            continue;
        }

        if (input == '\r' || input == '\n') {
            stdio->puts(stdio, "\r\n");
            break;
        }

        if (input >= 32 && input < 127) {
            if (buf_idx < max_len - 1) {
                buffer[buf_idx++] = input;
                buffer[buf_idx] = 0;
                reprint_line(buffer);
            }
        }
    }
}

static void terminal_loop(void) {
    stdio->puts(stdio, "\n");
    char cmd_buffer[TERMINAL_INPUT_BUFFER_SIZE];
    while (1) {
        terminal_new_cmd();
        terminal_read_line(cmd_buffer, TERMINAL_INPUT_BUFFER_SIZE);
        trim_trailing_spaces(cmd_buffer);
        if (strlen(cmd_buffer)) {
            history_add(cmd_buffer);
            if (terminal_process_command(cmd_buffer)) {
                LOG_ERR("Invalid command/arguments. "
                        "Type \"help\" for list of available commands.");
            }
        }
    }
}

KERNEL_SRV(terminal, terminal_loop, 1024, 1);
