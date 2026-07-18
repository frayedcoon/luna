#include "srv/vfs.h"
#include "common/log.h"
#include "common/sys.h"
#include "lib/parser.h"
#include "kernel/socket.h"
#include "kernel/memory.h"
#include "arch/svc.h"
#include "platform/clock.h"
#include "fs/fs.h"
#include "fs/mbr.h"
#include "fs/ext2.h"
#include "platform/spi.h"
#include "driver/sd_spi.h"
#include "app/terminal.h"
#include "srv/kernel_api.h"

#define VFS_CONNECTIONS_MAX        0x08

#define VFS_SOCK_BUFFER_SIZE       (sizeof(vfs_command) + VFS_BUF_MAX)

#define VFS_REPL_BUFFER_SIZE       (sizeof(vfs_reply) + VFS_BUF_MAX)

typedef int (*vfs_handler)(const void *conn, vfs_command *command, file_desc *root, fs_ifc *fs);

typedef struct vfs_fd_t {
    int        fd;
    file_desc *file;
    uint32_t   fpos;
} vfs_fd;

static list_ifc *open_fd = NULL;

static int current_fd = 0;

static const spi_config cfg = {
    .prescaler = SPI_PRESCALER_2,
    .mode      = SPI_MODE_MASTER,
    .cpol      = 0,
    .cpha      = 0,

    .port      = SPI2_GPIO_PORT,
    .cs_pin    = SPI2_CS_PIN,
    .sck_pin   = SPI2_CSK_PIN,
    .miso_pin  = SPI2_MISO_PIN,
    .mosi_pin  = SPI2_MOSI_PIN,
};



static int fd_find(int fd) {
    const list_node *node = open_fd->get_front(open_fd);
    while (node) {
        vfs_fd *vfs_fd = node->ptr;
        if (fd == vfs_fd->fd) {
            return fd;
        }

        node = node->nxt;
    }

    return 0;
}

static inline int gen_fd(void) {
    do {
        current_fd++;
        if (current_fd <= 0) {
            current_fd = 1;
        }
    } while (fd_find(current_fd));

    return current_fd;
}

static int vfs_send_reply(const void *conn, int ret_code, const char *reply_buf, uint32_t buf_sz) {
    vfs_reply * reply = cell_alloc(sizeof(vfs_reply) + buf_sz);
    if (!reply) {
        LOG_ERR("vfs_send_reply: cell_alloc failed, size=%u", sizeof(vfs_reply) + buf_sz);
        return -1;
    }

    reply->ret = ret_code;

    if (buf_sz) {
        memcpy(reply->buf, reply_buf, buf_sz);
    }

    int ret = 0;
    uint32_t offset = 0;
    char *buf = (void *) reply;
    do {
        ret =  kwrite(conn, buf + offset, sizeof(vfs_reply) + buf_sz - offset);
        if (ret < 0) {
            LOG_ERR("vfs_send_reply: kwrite failed, ret=%d", ret);
            break;
        }
        offset += ret;
        ksleep(1);
    } while (ret >= 0 && offset < sizeof(vfs_reply) + buf_sz);

    cell_free(reply);

    return ret;
}

static const list_node *fd_get(int fd) {
    const list_node *node = open_fd->get_front(open_fd);
    while (node) {
        vfs_fd *vfs_fd = node->ptr;
        if (fd == vfs_fd->fd) {
            return node;
        }

        node = node->nxt;
    }

    return NULL;
}

static const list_node *fd_get_by_desc(file_desc *file) {
    const list_node *node = open_fd->get_front(open_fd);
    while (node) {
        vfs_fd *fd = node->ptr;
        if (file == fd->file) {
            return node;
        }

        node = node->nxt;
    }

    return NULL;
}

static file_desc *resolve_helper(list_ifc *entries, file_desc *root) {
    file_desc *to_find = NULL;

    if (!entries->size(entries)) {
        return root;
    }

    const list_node *entry  = entries->get_front(entries);
    while (entry) {
        const char *entry_str = entry->ptr;

        to_find = NULL;

        const list_node *dirent = root->child->get_front(root->child);
        while (dirent) {
            file_desc *desc = dirent->ptr;

            if (strlen(entry_str) == strlen(desc->name) && !strcmp(desc->name, entry_str)) {
                to_find = desc;

                if (desc->type == F_TYPE_DIR) {
                    if (desc->link) {
                        if (desc->link->child) {
                            entry = entry->nxt;
                            entry_str = entry->ptr;
                            dirent = desc->link->child->get_front(desc->link->child);
                            continue;
                        } else if (entry->nxt) {
                            to_find = NULL;
                            break;
                        }
                    }
                    root = desc;
                } else if (desc->type == F_TYPE_REG) {
                    if (entry->nxt) {
                        //! file should be last
                        dirent = dirent->nxt;
                        to_find = NULL;
                        continue;
                    }
                } else {
                    //! smth wrong
                    goto exit;
                }

                break;
            }

            dirent = dirent->nxt;
        }

        if (!to_find) {
            return NULL;
        }

        entry = entry->nxt;
    }

    exit:

    return to_find;
}

static int vfs_open(const void *conn, vfs_command *command, file_desc *root, fs_ifc *fs) {
    (void) fs;
    file_desc *to_open = NULL;
    int ret = -1;

    LOG_DBG("vfs_open: opening path='%s'", command->buf);

    list_ifc *entries = parse_buffer(command->buf, '/', 0);
    if (!entries) {
        LOG_ERR("vfs_open: failed to parse path");
        goto reply;
    }

    to_open = resolve_helper(entries, root);
    if (to_open) {
        const list_node *existing = fd_get_by_desc(to_open);
        if (!existing) {
            vfs_fd *fd = cell_alloc(sizeof(vfs_fd));
            if (fd) {
                fd->fd = gen_fd();
                fd->file = to_open;
                fd->fpos = 0;

                if (!open_fd->insert_after(open_fd, NULL, fd)) {
                    LOG_ERR("vfs_open: failed to insert fd into open_fd list");
                    cell_free(fd);
                } else {
                    ret = fd->fd;
                    LOG_DBG("vfs_open: successfully opened '%s', fd=%d", command->buf, ret);
                }
            } else {
                LOG_ERR("vfs_open: failed to allocate memory for vfs_fd");
            }
        } else {
            vfs_fd *fd = existing->ptr;
            ret = fd->fd;
            LOG_DBG("vfs_open: file '%s' already open, reusing fd=%d", command->buf, ret);
        }
    } else {
        LOG_ERR("vfs_open: resolve_helper failed to find path '%s'", command->buf);
    }

    reply:

    if (entries) {
        entries->destroy(entries, cell_free);
    }

    return vfs_send_reply(conn, ret, NULL, 0);
}

static int vfs_stat(const void *conn, vfs_command *command, file_desc *root, fs_ifc *fs) {
    (void) root;
    (void) fs;

    int ret = -1;

    vfs_fd_req *req = (void *) &command->buf;

    file_stat *stat = (void *) (req + 1);

    const list_node *node = fd_get(req->fd);
    if (node) {
        vfs_fd *fd = node->ptr;

        stat->type = fd->file->type;
        stat->size = fd->file->size;

        ret = 0;
    }

    return vfs_send_reply(conn, ret, (char *) stat, sizeof(file_stat));
}

static int vfs_read(const void *conn, vfs_command *command, file_desc *root, fs_ifc *fs) {
    (void) root;

    int ret = -1;

    vfs_rw_req *req = (void *) &command->buf;

    uint8_t *read_buf = cell_alloc(VFS_BUF_MAX);
    if (!read_buf) {
        return vfs_send_reply(conn, -1, NULL, 0);
    }

    int read = 0;

    uint32_t read_sz = req->size;
    if (read_sz > VFS_BUF_MAX) {
        read_sz = VFS_BUF_MAX;
    }

    const list_node *node = fd_get(req->fd);
    if (node) {
        vfs_fd *fd = node->ptr;
        read = fs->read(fs, fd->file, read_buf, read_sz, fd->fpos);
        if (read < 0) {
            read = 0;
        } else {
            fd->fpos += fd->file->type == F_TYPE_DIR ? 1 : read;

            ret = read;
        }
    } else {
        LOG_ERR("vfs_read: fd %d not found in open_fd!", req->fd);
        const list_node *curr = open_fd->get_front(open_fd);
        while (curr) {
            vfs_fd *v_fd = curr->ptr;
            LOG_ERR("  open_fd entry: fd=%d, file=%s", v_fd->fd, v_fd->file->name);
            curr = curr->nxt;
        }
    }

    int send_ret = vfs_send_reply(conn, ret, (char *) read_buf, read);
    cell_free(read_buf);
    return send_ret;
}

static int vfs_seek(const void *conn, vfs_command *command, file_desc *root, fs_ifc *fs) {
    (void) root;
    (void) fs;

    int ret = -1;

    vfs_rw_req *req = (void *) &command->buf;

    const list_node *node = fd_get(req->fd);
    if (node) {
        vfs_fd *fd = node->ptr;

        fd->fpos = req->size;

        ret = 0;
    }

    return vfs_send_reply(conn, ret, NULL, 0);
}

static int vfs_write(const void *conn, vfs_command *command, file_desc *root, fs_ifc *fs) {
    (void) fs;
    (void) command;
    (void) root;
    return vfs_send_reply(conn, -1, NULL, 0);
}

static int vfs_close(const void *conn, vfs_command *command, file_desc *root, fs_ifc *fs) {
    (void) root;
    (void) fs;
    int ret = -1;

    vfs_fd_req *req = (void *) &command->buf;

    const list_node *node = fd_get(req->fd);
    if (node) {
        open_fd->delete(open_fd, node, cell_free);
        ret = 0;
    }

    return vfs_send_reply(conn, ret, NULL, 0);
}

static int vfs_get_cwd(const void *conn, vfs_command *command, file_desc *root, fs_ifc *fs) {
    (void) command;
    (void) root;
    (void) fs;

    const char *path = fs_current_path_get();
    int len = strsize(path);
    return vfs_send_reply(conn, len, path, len);
}

static int vfs_set_cwd(const void *conn, vfs_command *command, file_desc *root, fs_ifc *fs) {
    (void) root;
    (void) fs;

    int ret = -1;
    if (command->buf[0] != '\0') {
        fs_current_path_set(command->buf);
        ret = 0;
    }

    return vfs_send_reply(conn, ret, NULL, 0);
}

static vfs_handler handlers[] = {
    [VFS_OPEN]    = vfs_open,
    [VFS_STAT]    = vfs_stat,
    [VFS_READ]    = vfs_read,
    [VFS_SEEK]    = vfs_seek,
    [VFS_WRITE]   = vfs_write,
    [VFS_CLOSE]   = vfs_close,
    [VFS_GET_CWD] = vfs_get_cwd,
    [VFS_SET_CWD] = vfs_set_cwd,
};

int fstat(int fd, file_stat *stat) {
    if (!stat) {
        return -1;
    }

    int ret = -1;

    const void *conn = kconnect(VFS_PORT, sizeof(vfs_reply) + sizeof(file_stat));
    if (conn) {
        vfs_command cmd = {
            .command = VFS_STAT,
        };
        vfs_fd_req req = {
            .fd = fd,
        };

        if (kwrite(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command) &&
            kwrite(conn, &req, sizeof(vfs_fd_req)) == sizeof(vfs_fd_req)) {

            vfs_reply reply;
            if (ktimed_read(conn, &reply, sizeof(vfs_reply), 5000) == sizeof(vfs_reply) &&
                ktimed_read(conn, stat, sizeof(file_stat), 5000) == sizeof(file_stat)) {
                ret = reply.ret;
            }
        }

        kclose(conn);
    }

    return ret;
}

int fopen(const char *path) {
    if (!path || strsize(path) > VFS_BUF_MAX) {
        return -1;
    }

    int ret = -1;

    uint32_t conn_buf_sz = sizeof(vfs_command) + strsize(path);
    if (conn_buf_sz < sizeof(vfs_reply)) {
        conn_buf_sz = sizeof(vfs_reply);
    }

    const void *conn = kconnect(VFS_PORT, conn_buf_sz);
    if (conn) {
        vfs_command cmd = {
            .command = VFS_OPEN,
        };
        int w1 = kwrite(conn, &cmd, sizeof(vfs_command));
        int w2 = kwrite(conn, path, strsize(path));
        if (w1 == sizeof(vfs_command) && w2 == strsize(path)) {
            vfs_reply reply;
            int r_read = ktimed_read(conn, &reply, sizeof(vfs_reply), 5000);
            if (r_read == sizeof(vfs_reply)) {
                ret = reply.ret;
            }
        }

        kclose(conn);
    }

    return ret;
}

int fread(int fd, char *buf, uint32_t buf_size) {
    if (!buf || !buf_size) {
        return -1;
    }

    if (buf_size > VFS_BUF_MAX) {
        buf_size = VFS_BUF_MAX;
    }

    int ret = -1;

    uint32_t conn_buf_sz = sizeof(vfs_command) + sizeof(vfs_rw_req);
    if (conn_buf_sz < sizeof(vfs_reply) + buf_size) {
        conn_buf_sz = sizeof(vfs_reply) + buf_size;
    }

    const void *conn = kconnect(VFS_PORT, conn_buf_sz);
    if (conn) {
        vfs_command cmd = {
            .command = VFS_READ,
        };
        vfs_rw_req req = {
            .fd = fd,
            .size = buf_size,
        };
        int w1 = kwrite(conn, &cmd, sizeof(vfs_command));
        int w2 = kwrite(conn, &req, sizeof(vfs_rw_req));
        if (w1 == sizeof(vfs_command) && w2 == sizeof(vfs_rw_req)) {

            vfs_reply reply;
            int r_read = ktimed_read(conn, &reply, sizeof(vfs_reply), 5000);
            if (r_read == sizeof(vfs_reply)) {
                if (reply.ret <= 0) {
                    LOG_ERR("fread: server returned EOF/error: %d", reply.ret);
                }
                int offset = 0;
                while (offset < reply.ret) {
                    ret = ktimed_read(conn, buf + offset, reply.ret - offset, 5000);
                    if (ret < 0) {
                        LOG_ERR("fread: ktimed_read data failed, ret=%d", ret);
                        break;
                    }

                    offset += ret;

                    ret = offset;
                }
            } else {
                LOG_ERR("fread: ktimed_read reply failed, returned %d instead of %d", r_read, sizeof(vfs_reply));
            }
        } else {
            LOG_ERR("fread: kwrite failed, w1=%d (expected %d), w2=%d (expected %d)", w1, sizeof(vfs_command), w2, sizeof(vfs_rw_req));
        }

        kclose(conn);
    } else {
        LOG_ERR("fread: kconnect to VFS_PORT failed");
    }

    return ret;
}

int fread_all(int fd, void *buf, uint32_t buf_size) {
    int read = 0;
    int ret = -1;
    do {
        char *chr_buf = buf;
        ret = fread(fd, chr_buf + read, buf_size);
        if (ret > 0) {
            read += ret;
            buf_size -= ret;
        } else {
            return ret;
        }
    } while (buf_size);

    return read;
}

int fseek(int fd, uint32_t pos) {
    int ret = -1;

    const void *conn = kconnect(VFS_PORT, sizeof(vfs_command) + sizeof(vfs_rw_req));
    if (conn) {
        vfs_command cmd = {
            .command = VFS_SEEK,
        };
        vfs_rw_req req = {
            .fd = fd,
            .size = pos,
        };
        if (kwrite(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command) &&
            kwrite(conn, &req, sizeof(vfs_rw_req)) == sizeof(vfs_rw_req)) {

            vfs_reply reply;
            if (ktimed_read(conn, &reply, sizeof(vfs_reply), 5000) == sizeof(vfs_reply)) {
                ret = reply.ret;
            }
        }

        kclose(conn);
    }

    return ret;
}

int fwrite(int fd, const char *buf, uint32_t buf_size) {
    (void) fd;
    (void) buf;
    (void) buf_size;
    return -1;
}

int fclose(int fd) {
    int ret = -1;

    const void *conn = kconnect(VFS_PORT, sizeof(vfs_reply) + sizeof(vfs_fd_req));
    if (conn) {
        vfs_command cmd = {
            .command = VFS_CLOSE,
        };
        vfs_fd_req req = {
            .fd = fd,
        };

        if (kwrite(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command) &&
            kwrite(conn, &req, sizeof(vfs_fd_req)) == sizeof(vfs_fd_req)) {

            vfs_reply reply;
            if (ktimed_read(conn, &reply, sizeof(vfs_reply), 5000) == sizeof(vfs_reply)) {
                ret = reply.ret;
            }
        }

        kclose(conn);
    }

    return ret;
}

static int vfs_read_command(const void *connection, char *io_buffer, uint32_t max_size) {
    int ret = ktimed_read(connection, io_buffer, 1, 100);
    if (ret != 1) {
        LOG_ERR("vfs_read_command: cmd byte read failed, ret=%d", ret);
        return -1;
    }

    uint8_t cmd_val = io_buffer[0];
    uint32_t expected_extra = 0;

    if (cmd_val == VFS_OPEN || cmd_val == VFS_SET_CWD) {
        uint32_t len = 0;
        char c = '\0';
        do {
            ret = ktimed_read(connection, &c, 1, 100);
            if (ret != 1) {
                LOG_ERR("vfs_read_command: path byte read failed, ret=%d", ret);
                return -2;
            }
            if (len < max_size - 2) {
                io_buffer[1 + len] = c;
                len++;
            } else {
                LOG_ERR("vfs_read_command: path size overflow");
                return -3;
            }
        } while (c != '\0');
        return 1 + len;
    } else {
        if (cmd_val == VFS_STAT || cmd_val == VFS_CLOSE) {
            expected_extra = sizeof(vfs_fd_req);
        } else if (cmd_val == VFS_READ || cmd_val == VFS_SEEK || cmd_val == VFS_WRITE) {
            expected_extra = sizeof(vfs_rw_req);
        } else if (cmd_val == VFS_GET_CWD) {
            expected_extra = 0;
        } else {
            LOG_ERR("vfs_read_command: junk command ID %02x", cmd_val);
            return -4;
        }

        if (expected_extra > 0) {
            uint32_t offset = 0;
            while (offset < expected_extra) {
                ret = ktimed_read(connection, io_buffer + 1 + offset, expected_extra - offset, 100);
                if (ret > 0) {
                    offset += ret;
                } else {
                    LOG_ERR("vfs_read_command: extra read failed, ret=%d, offset=%u", ret, offset);
                    return -5;
                }
            }
        }
        return 1 + expected_extra;
    }
}

void vfs_loop(void) {
    file_desc *root = NULL;
    fs_ifc *fs = NULL;
    while (!root) {
        disk_ifc *disk = sd_spi_init(&cfg);
        if (disk) {
            disk_stat stat;
            uint8_t *buf = cell_alloc(512);
            if (buf) {
                if (!disk->read(disk, 0, buf)) {
                    disk->get_stat(disk, &stat);
                    for (unsigned i = 0; i < MBR_PART_COUNT; ++i) {
                        part_info info;
                        if (mbr_get_part_info(buf, i, &info)) {
                            LOG_ERR("Failed to get partition %u", i);
                            continue;
                        }

                        fs = ext2_init(disk, info.start_sector);
                        if (fs) {
                            root = fs->mount(fs, "/");
                        } else {
                            LOG_ERR("Failed to mount partition %u", i);
                        }

                        if (root) {
                            printf("\nrootfs mounted\nsize: %u MB\n", info.size_mb);
                            fs_current_path_set(root->name);
                            break;
                        }
                    }
                } else {
                    LOG_ERR("Failed to read disk");
                }
                cell_free(buf);
            } else {
                LOG_ERR("Failed to allocate mount buffer");
            }
        }

        ksleep(1000);
    }

    int ret = ksocket(VFS_PORT);
    ASSERT(!ret);

    open_fd = list_create(cell_alloc, cell_free);
    ASSERT(open_fd);

    while (1) {
        ksleep(1);

        const void *client = klisten(VFS_PORT);
        if (client) {
            const void * conn = kaccept(VFS_PORT, client, VFS_REPL_BUFFER_SIZE);
            if (!conn) {
                LOG_DBG("Failed to accept sock connection");
            }
        }

        const void *connection = kselect(VFS_PORT);
        if (connection) {
            const void *connection_peer = kpeer(connection);
            if (!connection_peer) {
                LOG_ERR("sock peer not found");
                continue;
            }

            char *io_buffer = cell_alloc(VFS_SOCK_BUFFER_SIZE);
            if (io_buffer) {
                int cmd_len = vfs_read_command(connection, io_buffer, VFS_SOCK_BUFFER_SIZE);
                if (cmd_len > 0) {
                    vfs_command *command = (void *) io_buffer;
                    if (command->command < sizeof(handlers) / sizeof(handlers[0])) {
                        int ret = handlers[command->command](connection, command, root, fs);
                        if (ret < 0) {
                            LOG_ERR("Failed to respond control signal");
                        }
                    }
                } else {
                    LOG_ERR("Junk command");
                }
                cell_free(io_buffer);
            } else {
                LOG_ERR("Failed to allocate IO buffer");
            }
        }
    }
}

KERNEL_SRV(vfs, vfs_loop, 1024, 15);
