#include "lib/string.h"
#include "common/sys.h"
#include "arch/lib.h"
#include "lib/syscall.h"

#define alloc_fn malloc

static int putc(char **pbuffer, char *ebuffer, char ch) {
    if (ebuffer - *pbuffer <= 0) {
        return 0;
    }
    *(*pbuffer)++ = ch;
    **pbuffer = '\0';
    return 1;
}

static int puts(char **pbuffer, char *ebuffer, const char *s, unsigned int len) {
    if ((unsigned int)(ebuffer - *pbuffer) < len) {
        return 0;
    }

    for (unsigned int i = 0; i < len; i++) {
        *(*pbuffer)++ = s[i];
    }
    **pbuffer = '\0';
    return len;
}

int strncmp(const char *str1, const char *str2, int n) {
    ENTRY();
    while (n && *str1 && (*str1 == *str2)) {
        ++str1;
        ++str2;
        --n;
    }
    if (n == 0) {
        EXIT(0);
    } else {
        EXIT(*(unsigned char *) str1 - *(unsigned char *) str2);
    }
}

int strcmp(const char *str1, const char *str2) {
    ENTRY();
    if (strlen(str1) != strlen(str2)) {
        EXIT(-1);
    }
    while (*str1 && (*str1 == *str2)) {
        str1++;
        str2++;
    }
    EXIT(*(const unsigned char*)str1 - *(const unsigned char*)str2);
}

int strlen(const char *str) {
    ENTRY();
    const char *s;
    for (s = str; *s; ++s);
    EXIT(s - str);
}

int strnlen(const char *str, uint32_t size) {
    ENTRY();
    const char *s;
    for (s = str; *s && size--; ++s);
    EXIT(s - str);
}

char *strncpy(char *dest, const char *src, int n) {
    ENTRY();
    char *d = dest;
    while (n > 0 && *src) {
        *d++ = *src++;
        n--;
    }
    while (n > 0) {
        *d++ = '\0';
        n--;
    }
    EXIT(dest);
}

int vsnprintf(char *buffer, unsigned int buffer_len,
    const char *fmt, va_list va) {
    ENTRY();
    char *pbuffer = buffer;
    char *ebuffer = &buffer[buffer_len];
    char buf[STR_BUF_SIZE];
    char ch;

    while ((ch = *(fmt++))) {
        if ((unsigned int)((pbuffer - buffer) + 1) >= buffer_len) {
            break;
        }
        if (ch != '%') {
            putc(&pbuffer, ebuffer, ch);
        } else {
            int left_align = 0;
            int zero_pad_flag = 0;
            int width = 0;
            char *ptr;
            unsigned int len;

            ch = *(fmt++);

            while (1) {
                if (ch == '-') {
                    left_align = 1;
                    ch = *(fmt++);
                } else if (ch == '0') {
                    zero_pad_flag = 1;
                    ch = *(fmt++);
                } else {
                    break;
                }
            }

            while (ch >= '0' && ch <= '9') {
                width = width * 10 + (ch - '0');
                ch = *(fmt++);
            }

            switch (ch) {
                case 0:
                    goto end;
                case 'u':
                case 'd': {
                    len = itoa(va_arg(va, unsigned int), 10, 0, (ch == 'u'),
                        buf, zero_pad_flag ? width : 0);
                    int pad = width - len;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    puts(&pbuffer, ebuffer, buf, len);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    break;
                }
                case 'x':
                case 'X': {
                    len = itoa(va_arg(va, unsigned int), 16, (ch == 'X'), 1,
                        buf, zero_pad_flag ? width : 0);
                    int pad = width - len;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    puts(&pbuffer, ebuffer, buf, len);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    break;
                }
                case 'p': {
                    len = itoa(va_arg(va, unsigned int), 16, 0, 1,
                        buf, 8);
                    int total_len = len + 2;
                    int pad = width - total_len;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    puts(&pbuffer, ebuffer, "0x", 2);
                    puts(&pbuffer, ebuffer, buf, len);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    break;
                }
                case 'c' : {
                    char c_val = (char)(va_arg(va, int));
                    int pad = width - 1;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    putc(&pbuffer, ebuffer, c_val);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    break;
                }
                case 's' : {
                    ptr = va_arg(va, char*);
                    int s_len = strlen(ptr);
                    int pad = width - s_len;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    puts(&pbuffer, ebuffer, ptr, s_len);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            putc(&pbuffer, ebuffer, ' ');
                        }
                    }
                    break;
                }
                default:
                    putc(&pbuffer, ebuffer, ch);
                    break;
            }
        }
    }
    end:
    EXIT(pbuffer - buffer);
}

void vfprintf(usart io, const char *fmt, va_list va) {
    ENTRY();
    char buf[STR_BUF_SIZE];
    char ch;

    usart_iface *stdio_iface = NULL;
    switch (io) {
        case STDIO:
            std_io((void *) &stdio_iface);
            if (!stdio_iface) {
                EXIT_VOID();
            }
            break;
        default:
            EXIT_VOID();
    }

    while ((ch = *(fmt++))) {
        if (ch != '%') {
            stdio_iface->putc(stdio_iface, ch);
        } else {
            int left_align = 0;
            int zero_pad_flag = 0;
            int width = 0;
            char *ptr = NULL;
            unsigned int len = 0;

            ch = *(fmt++);

            while (1) {
                if (ch == '-') {
                    left_align = 1;
                    ch = *(fmt++);
                } else if (ch == '0') {
                    zero_pad_flag = 1;
                    ch = *(fmt++);
                } else {
                    break;
                }
            }

            while (ch >= '0' && ch <= '9') {
                width = width * 10 + (ch - '0');
                ch = *(fmt++);
            }

            switch (ch) {
                case 0:
                    EXIT_VOID();
                case 'u':
                case 'd': {
                    len = itoa(va_arg(va, unsigned int), 10, 0, (ch == 'u'),
                        buf, zero_pad_flag ? width : 0);
                    int pad = width - len;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    stdio_iface->nputs(stdio_iface, buf, len);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    break;
                }
                case 'x':
                case 'X': {
                    len = itoa(va_arg(va, unsigned int), 16, (ch == 'X'), 1,
                        buf, zero_pad_flag ? width : 0);
                    int pad = width - len;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    stdio_iface->nputs(stdio_iface, buf, len);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    break;
                }
                case 'p': {
                    len = itoa(va_arg(va, unsigned int), 16, 0, 1,
                        buf, 8);
                    int total_len = len + 2;
                    int pad = width - total_len;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    stdio_iface->nputs(stdio_iface, "0x", 2);
                    stdio_iface->nputs(stdio_iface, buf, len);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    break;
                }
                case 'c' : {
                    char c_val = (char)(va_arg(va, int));
                    int pad = width - 1;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    stdio_iface->putc(stdio_iface, c_val);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    break;
                }
                case 's' : {
                    ptr = va_arg(va, char*);
                    int s_len = strlen(ptr);
                    int pad = width - s_len;
                    if (pad < 0) pad = 0;
                    if (!left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    stdio_iface->nputs(stdio_iface, ptr, s_len);
                    if (left_align) {
                        for (int i = 0; i < pad; i++) {
                            stdio_iface->putc(stdio_iface, ' ');
                        }
                    }
                    break;
                }
                default:
                    stdio_iface->putc(stdio_iface, ch);
                    break;
            }
        }
    }
    EXIT_VOID();
}

int snprintf(char *buffer, unsigned int buffer_len, const char *fmt, ...) {
    ENTRY();
    int ret;
    va_list va;
    va_start(va, fmt);
    ret = vsnprintf(buffer, buffer_len, fmt, va);
    va_end(va);

    EXIT(ret);
}

unsigned int itoa(int value, unsigned int radix, unsigned int uppercase,
    unsigned int unsig, char *buffer, unsigned int zero_pad) {
    ENTRY();
    char *pbuffer = buffer;
    int negative = 0;
    unsigned int i, len;

    //! unsupported
    if (radix > 16)
        EXIT(0);

    if (value < 0 && !unsig) {
        negative = 1;
        value = -value;
    }

    do {
        int digit = value % radix;
        *(pbuffer++) =
            (digit < 10 ? '0' + digit : (uppercase ? 'A' : 'a') + digit - 10);
        value /= radix;
    } while (value > 0);

    for (i = (pbuffer - buffer); i < zero_pad; i++) {
        *(pbuffer++) = '0';
    }

    if (negative) {
        *(pbuffer++) = '-';
    }

    *(pbuffer) = '\0';

    len = (pbuffer - buffer);
    for (i = 0; i < len / 2; i++) {
        char j = buffer[i];
        buffer[i] = buffer[len-i-1];
        buffer[len-i-1] = j;
    }

    EXIT(len);
}

int atoi(const char *str) {
    ENTRY();
    int n = 0;
    int sign = 1;

    while (*str == ' ') {
        ++str;
    }
    if (*str == '-') {
        sign = -1;
        ++str;
    } else if (*str == '+') {
        sign = 1;
        ++str;
    }
    while (*str >= '0' && *str <= '9') {
        if (n > INT_MAX/10) {
            break;
        }
        n *= 10;
        int ch = *str - '0';

        if (n > INT_MAX - ch) {
            break;
        }
        n += ch;
        ++str;
    }
    if (*str >= '0' && *str <= '9') {
        EXIT(sign == 1 ? INT_MAX : INT_MIN);
    }
    EXIT(sign * n);
}

char *strtok(char *str, const char *delim) {
    ENTRY();
    static char *nxt;
    static int size;

    int i;

    if (str) {
        nxt = str;
        size = strlen(str);
    } else if (size > 0) {
        nxt++;
        size--;
        str = nxt;
    } else {
        EXIT(NULL);
    }

    while (*nxt) {
        i = strspn(nxt, delim);
        while (i > 1) {
            *nxt = '\0';
            nxt++;
            size--;
            i--;
        }
        if (i == 1) {
            *nxt = '\0';
            if (size > 1) {
                nxt--;
                size++;
            }
        }
        nxt++;
        size--;
    }
    EXIT(str);
}

int strspn(const char *str1,const char *str2) {
    ENTRY();
    const char *p;
    const char *a;
    int count = 0;

    for (p = str1; *p != '\0'; ++p) {
        for (a = str2; *a != '\0'; ++a) {
            if (*p == *a) {
                break;
            }
        }
        if (*a == '\0') {
            EXIT(count);
        } else {
            ++count;
        }
    }

    EXIT(count);
}

char *strcpy(char *dest, const char *src) {
    ENTRY();
    char *temp = dest;
    while ((*dest++ = *src++));
    EXIT(temp);
}

char* strstr(const char *str, const char *target) {
    ENTRY();
    if (!*target) {
        EXIT((char*) str);
    }
    char *p1 = (char*) str;
    while (*p1) {
        char *p1_begin = p1;
        char *p2 = (char*) target;
        while (*p1 && *p2 && *p1 == *p2) {
            p1++;
            p2++;
        }
        if (!*p2) {
            EXIT(p1_begin);
        }
        p1 = p1_begin + 1;
    }
    EXIT(NULL);
}

char *strdup(const char *src) {
    ENTRY();
    char *str = alloc_fn(strsize(src));
    if (!str) {
        EXIT(NULL);
    }

    char *dst = str;
    while (*src) {
        *dst++ = *src++;
    }
    *dst = '\0';
    EXIT(str);
}

char *strcat(char *dst, const char *src) {
    ENTRY();
    char *rdest = dst;

    while (*dst) {
      dst++;
    }

    while (*src) {
        *dst++ = *src++;
    }
    *dst = '\0';
    EXIT(rdest);
}

void printf(const char *fmt, ...) {
    ENTRY();
    va_list va;
    va_start(va, fmt);

    vfprintf(STDIO, fmt, va);

    va_end(va);
    EXIT_VOID();
}

char *strrchr(const char *s, char c) {
    ENTRY();
    char* ret = 0;
    do {
        if(*s == c) {
            ret = (char*) s;
        }
    } while(*s++);

    EXIT(ret);
}

char *strchr(const char *s, char c) {
    ENTRY();
    while (*s != c)
        if (!*s++) {
            EXIT(NULL);
        }
    EXIT((char*) s);
}

void *memchr(const void *s, int c, int n) {
    ENTRY();
    unsigned char *p = (unsigned char*) s;
    while(n--) {
        if(*p != (unsigned char) c) {
            p++;
        } else {
            EXIT(p);
        }
    }

    EXIT(NULL);
}

void hexdump(const void *buf, unsigned int len, unsigned int line_size) {
    ENTRY();
    if (!buf || !len) {
        EXIT_VOID();
    }

    const uint8_t *ptr = buf;

    if (!line_size) {
        line_size = 16;
    }

    for (const uint8_t *p = ptr; p < &ptr[len]; ++p) {
        printf("%02X ", *p);
        if ((p - ptr) % line_size == (line_size - 1)) {
            printf("\n");
        }
    }
    printf("\n");
    EXIT_VOID();
}
