#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t *storage;
    uint16_t storage_size;
    volatile uint16_t read_index;
    volatile uint16_t write_index;
} RingBuffer_t;

void ringbuffer_init(RingBuffer_t *buffer, uint8_t *storage,
                     uint16_t storage_size);
void ringbuffer_clear(RingBuffer_t *buffer);
bool ringbuffer_write_isr(RingBuffer_t *buffer, uint8_t value);
bool ringbuffer_read(RingBuffer_t *buffer, uint8_t *value);
uint16_t ringbuffer_count(const RingBuffer_t *buffer);

#endif
