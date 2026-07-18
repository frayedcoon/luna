#include "app/terminal.h"
#include "srv/vfs.h"
#include "common/sys.h"
#include "common/log.h"

#define IO_BUF_SIZE 64

int ls_cmd_handler(list_ifc *args) {
    const list_node *node = args->get_front(args);
    if (!node) {
        return -1;
    }

    int long_mode = 0;
    const char *target_path = NULL;

    node = node->nxt;
    while (node != NULL) {
        const char *arg = (const char *)node->ptr;
        if (!strcmp(arg, "-l")) {
            long_mode = 1;
        } else {
            if (target_path != NULL) {
                return -1;
            }
            target_path = arg;
        }
        node = node->nxt;
    }

    char path_buf[VFS_BUF_MAX];
    if (target_path) {
        if (target_path[0] == '/') {
            if (strsize(target_path) > VFS_BUF_MAX) {
                return -2;
            }
            strcpy(path_buf, target_path);
        } else {
            if (strsize(target_path) > VFS_BUF_MAX - strlen(fs_current_path_get())) {
                return -2;
            }
            snprintf(path_buf, VFS_BUF_MAX, "%s/%s", fs_current_path_get(), target_path);
        }
        normalize_path(path_buf);
    } else {
        if (strsize(fs_current_path_get()) > VFS_BUF_MAX) {
            return -2;
        }
        strcpy(path_buf, fs_current_path_get());
    }

    int fd = fopen(path_buf);
    if (fd > 0) {
        file_stat stat;
        int ret = fstat(fd, &stat);
        if (!ret) {
            if (stat.type == F_TYPE_DIR) {
                ret = fread(fd, path_buf, VFS_BUF_MAX - 1);

                uint32_t displacement = 0;
                while (ret > 0) {
                    dir_entry *entry = (void *) (path_buf + displacement);

                    if (long_mode) {
                        printf("0x%08x ", entry->size);
                    }

                    printf("%s%s\n", entry->name, entry->type == F_TYPE_DIR ? "/" : "");

                    displacement += sizeof(dir_entry) + strsize(entry->name);

                    ret -= sizeof(dir_entry) + strsize(entry->name);
                }
            } else {
                printf("Not a dir\n");
            }
        } else {
            LOG_ERR("Failed to read file data");
        }
        fclose(fd);
    } else {
        printf("Not found\n");
    }

    return 0;
}

#if KERNEL
TERMINAL_CMD(ls, ls_cmd_handler, "List directory contents");
#endif
