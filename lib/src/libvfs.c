#include "srv/vfs.h"
#include "lib/syscall.h"
#include "lib/string.h"
#include "common/sys.h"
#include "arch/lib.h"




int fstat(int fd, file_stat *stat) {
    ENTRY();
    if (!stat) {
        EXIT(-1);
    }

    int ret = -1;

    const void *conn = connect(VFS_PORT, sizeof(vfs_reply) + sizeof(file_stat));
    if (conn) {
        vfs_command cmd = {
            .command = VFS_STAT,
        };
        vfs_fd_req req = {
            .fd = fd,
        };

        if (write(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command) &&
            write(conn, &req, sizeof(vfs_fd_req)) == sizeof(vfs_fd_req)) {

            vfs_reply reply;
            if (timed_read(conn, &reply, sizeof(vfs_reply), 5000) == sizeof(vfs_reply) &&
                timed_read(conn, stat, sizeof(file_stat), 5000) == sizeof(file_stat)) {
                ret = reply.ret;
            }
        }

        close(conn);
    }

    EXIT(ret);
}

int fopen(const char *path) {
    ENTRY();
    if (!path || strsize(path) > VFS_BUF_MAX) {
        EXIT(-1);
    }

    int ret = -1;

    const void *conn = connect(VFS_PORT, sizeof(vfs_command) + strsize(path));
    if (conn) {
        vfs_command cmd = {
            .command = VFS_OPEN,
        };

        if (write(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command) &&
            write(conn, path, strsize(path)) == strsize(path)) {

            vfs_reply reply;
            if (timed_read(conn, &reply, sizeof(vfs_reply), 5000) == sizeof(vfs_reply)) {
                ret = reply.ret;
            }
        }

        close(conn);
    }

    EXIT(ret);
}

int fread(int fd, char *buf, uint32_t buf_size) {
    ENTRY();
    if (!buf || !buf_size) {
        EXIT(-1);
    }

    if (buf_size > VFS_BUF_MAX) {
        buf_size = VFS_BUF_MAX;
    }

    int ret = -1;

    const void *conn = connect(VFS_PORT, sizeof(vfs_command) + buf_size);
    if (conn) {
        vfs_command cmd = {
            .command = VFS_READ,
        };
        vfs_rw_req req = {
            .fd = fd,
            .size = buf_size,
        };
        if (write(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command) &&
            write(conn, &req, sizeof(vfs_rw_req)) == sizeof(vfs_rw_req)) {

            vfs_reply reply;
            if (timed_read(conn, &reply, sizeof(vfs_reply), 5000) == sizeof(vfs_reply)) {
                int offset = 0;
                while (offset < reply.ret) {
                    ret = timed_read(conn, buf + offset, reply.ret - offset, 5000);
                    if (ret < 0) {
                        break;
                    }

                    offset += ret;

                    ret = offset;
                }
            }
        }

        close(conn);
    }

    EXIT(ret);
}

int fread_all(int fd, void *buf, uint32_t buf_size) {
    ENTRY();
    int read = 0;
    int ret = -1;
    do {
        char *chr_buf = buf;
        ret = fread(fd, chr_buf + read, buf_size);
        if (ret > 0) {
            read += ret;
            buf_size -= ret;
        } else {
            EXIT(ret);
        }
    } while (buf_size);

    EXIT(read);
}

int fseek(int fd, uint32_t pos) {
    ENTRY();
    int ret = -1;

    const void *conn = connect(VFS_PORT, sizeof(vfs_command) + sizeof(vfs_rw_req));
    if (conn) {
        vfs_command cmd = {
            .command = VFS_SEEK,
        };
        vfs_rw_req req = {
            .fd = fd,
            .size = pos,
        };
        if (write(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command) &&
            write(conn, &req, sizeof(vfs_rw_req)) == sizeof(vfs_rw_req)) {

            vfs_reply reply;
            if (timed_read(conn, &reply, sizeof(vfs_reply), 5000) == sizeof(vfs_reply)) {
                ret = reply.ret;
            }
        }

        close(conn);
    }

    EXIT(ret);
}

int fwrite(int fd, const char *buf, uint32_t buf_size) {
    ENTRY();
    (void) fd;
    (void) buf;
    (void) buf_size;
    EXIT(-1);
}

int fclose(int fd) {
    ENTRY();
    int ret = -1;

    const void *conn = connect(VFS_PORT, sizeof(vfs_reply) + sizeof(vfs_fd_req));
    if (conn) {
        vfs_command cmd = {
            .command = VFS_CLOSE,
        };
        vfs_fd_req req = {
            .fd = fd,
        };

        if (write(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command) &&
            write(conn, &req, sizeof(vfs_fd_req)) == sizeof(vfs_fd_req)) {

            vfs_reply reply;
            if (timed_read(conn, &reply, sizeof(vfs_reply), 5000) == sizeof(vfs_reply)) {
                ret = reply.ret;
            }
        }

        close(conn);
    }

    EXIT(ret);
}

static char userspace_cwd[VFS_BUF_MAX] = "/";

const char *fs_current_path_get(void) {
    ENTRY();
    const void *conn = connect(VFS_PORT, sizeof(vfs_reply) + VFS_BUF_MAX);
    if (conn) {
        vfs_command cmd = {
            .command = VFS_GET_CWD,
        };
        if (write(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command)) {
            vfs_reply reply;
            if (timed_read(conn, &reply, sizeof(vfs_reply), 5000) == sizeof(vfs_reply)) {
                if (reply.ret > 0 && reply.ret < VFS_BUF_MAX) {
                    if (timed_read(conn, userspace_cwd, reply.ret, 100) == reply.ret) {
                        userspace_cwd[reply.ret - 1] = '\0';
                    }
                }
            }
        }
        close(conn);
    }
    EXIT((const char *)userspace_cwd);
}

void fs_current_path_set(const char *path) {
    ENTRY();
    if (!path || strsize(path) > VFS_BUF_MAX) {
        EXIT_VOID();
    }
    const void *conn = connect(VFS_PORT, sizeof(vfs_command) + strsize(path));
    if (conn) {
        vfs_command cmd = {
            .command = VFS_SET_CWD,
        };
        if (write(conn, &cmd, sizeof(vfs_command)) == sizeof(vfs_command) &&
            write(conn, path, strsize(path)) == strsize(path)) {
            vfs_reply reply;
            timed_read(conn, &reply, sizeof(vfs_reply), 5000);
        }
        close(conn);
    }
    EXIT_VOID();
}

void normalize_path(char *path) {
    ENTRY();
    if (!path || !*path) {
        EXIT_VOID();
    }
    
    char *src = path;
    char *dst = path;
    
    if (*src == '/') {
        *dst++ = '/';
        src++;
    }
    
    while (*src) {
        if (*src == '/') {
            src++;
            continue;
        }
        
        if (src[0] == '.') {
            if (src[1] == '/' || src[1] == '\0') {
                src += (src[1] == '/') ? 2 : 1;
                continue;
            } else if (src[1] == '.' && (src[2] == '/' || src[2] == '\0')) {
                src += (src[2] == '/') ? 3 : 2;
                if (dst > path + 1) {
                    dst--;
                    while (dst > path && *(dst - 1) != '/') {
                        dst--;
                    }
                }
                continue;
            }
        }
        
        while (*src && *src != '/') {
            *dst++ = *src++;
        }
        if (*src == '/') {
            *dst++ = '/';
            src++;
        }
    }
    
    if (dst > path + 1 && *(dst - 1) == '/') {
        dst--;
    }
    *dst = '\0';
    EXIT_VOID();
}
