#ifndef SRV_KERNEL_API_H
#define SRV_KERNEL_API_H

#include "common/common.h"

int ksocket(uint8_t port);

const void *kconnect(uint8_t port, uint32_t buffer_size);

const void *klisten(uint8_t port);

const void *kaccept(uint8_t port, const void *client, uint32_t buffer_size);

const void *kselect(uint8_t port);

int kread(const void *dest, void *data, uint32_t data_size);

int kwrite(const void *dest, const void *data, uint32_t data_size);

int kclose(const void *dest);

const void *kpeer(const void *dest);

int ktimed_read(const void *dest, void *data, uint32_t data_size, uint32_t ms);

void ksleep(int msec);

#endif
