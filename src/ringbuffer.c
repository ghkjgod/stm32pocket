#include "ringbuffer.h"

static uint16_t next_index(const RingBuffer_t *buffer, uint16_t index)
{
    ++index;
    return (index >= buffer->storage_size) ? 0u : index;
}

void ringbuffer_init(RingBuffer_t *buffer, uint8_t *storage,
                     uint16_t storage_size)
{
    buffer->storage = storage;
    buffer->storage_size = storage_size;
    buffer->read_index = 0u;
    buffer->write_index = 0u;
}

void ringbuffer_clear(RingBuffer_t *buffer)
{
    buffer->read_index = buffer->write_index;
}

bool ringbuffer_write_isr(RingBuffer_t *buffer, uint8_t value)
{
    const uint16_t next = next_index(buffer, buffer->write_index);

    if (next == buffer->read_index) {
        return false;
    }
    buffer->storage[buffer->write_index] = value;
    buffer->write_index = next;
    return true;
}

bool ringbuffer_read(RingBuffer_t *buffer, uint8_t *value)
{
    if (buffer->read_index == buffer->write_index) {
        return false;
    }
    *value = buffer->storage[buffer->read_index];
    buffer->read_index = next_index(buffer, buffer->read_index);
    return true;
}

uint16_t ringbuffer_count(const RingBuffer_t *buffer)
{
    const uint16_t read_index = buffer->read_index;
    const uint16_t write_index = buffer->write_index;

    return (write_index >= read_index) ? (uint16_t)(write_index - read_index) :
        (uint16_t)(buffer->storage_size - read_index + write_index);
}
