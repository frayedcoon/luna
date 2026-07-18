#ifndef COMMON_LOG_H
#define COMMON_LOG_H

#include "lib/string.h"

#if KERNEL
extern int kernel_log_level;
#define LOG_INF(fmt, ...)   do { if (kernel_log_level >= 1) printf("[INFO]  %s::%s():%d " fmt "\n", __FILE__, __func__, __LINE__, ##__VA_ARGS__); } while(0)
#define LOG_DBG(fmt, ...)   do { if (kernel_log_level >= 2) printf("[DEBUG] %s::%s():%d " fmt "\n", __FILE__, __func__, __LINE__, ##__VA_ARGS__); } while(0)
#define LOG_ERR(fmt, ...)   do { if (kernel_log_level >= 0) printf("[ERROR] %s::%s():%d " fmt "\n", __FILE__, __func__, __LINE__, ##__VA_ARGS__); } while(0)
#define LOG_TRACE()         do { if (kernel_log_level >= 3) printf("[TRACE] %s::%s():%d\n", __FILE__, __func__, __LINE__); } while(0)
#else
#include "lib/syscall.h"
#define LOG_INF(fmt, ...)   do { if (debug_level(-1) >= 1) printf("[INFO]  %s::%s():%d " fmt "\n", __FILE__, __func__, __LINE__, ##__VA_ARGS__); } while(0)
#define LOG_DBG(fmt, ...)   do { if (debug_level(-1) >= 2) printf("[DEBUG] %s::%s():%d " fmt "\n", __FILE__, __func__, __LINE__, ##__VA_ARGS__); } while(0)
#define LOG_ERR(fmt, ...)   do { if (debug_level(-1) >= 0) printf("[ERROR] %s::%s():%d " fmt "\n", __FILE__, __func__, __LINE__, ##__VA_ARGS__); } while(0)
#define LOG_TRACE()         do { if (debug_level(-1) >= 3) printf("[TRACE] %s::%s():%d\n", __FILE__, __func__, __LINE__); } while(0)
#endif

#endif
