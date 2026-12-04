#ifndef BUF_H
#define BUF_H

#include <stddef.h>
#include "../lib/string.h"

typedef struct {
    uint8_t* buffer;
    size_t size;
    size_t head, tail; 
} ring_buf_t;

int read_r_buf(ring_buf_t* buf, uint8_t* read_buf, size_t size) {
    size_t cur_size = (buf->tail - buf->head) & (buf->size - 1);
    if (cur_size < size) {
        return 0;
    }
    size_t first = buf->size - buf->head;
    if (first >= size) {
        memcpy(read_buf, &buf->buffer[buf->head], size);
    } else {
        memcpy(read_buf, &buf->buffer[buf->head], first);
        memcpy(read_buf+first, &buf->buffer[0], size-first);
    }
    buf->head = (buf->head + size) & (buf->size - 1);
    return 1;
}

int write_r_buf(ring_buf_t* buf, uint8_t* data, size_t size) {
    size_t cur_size = (buf->tail - buf->head) & (buf->size - 1);
    if (cur_size + size > buf->size -1) {
        return 0;
    }
    size_t remain = buf->size - buf->tail;
    if (remain >= size) {
        memcpy(&buf->buffer[buf->tail], data, size);
    } else {
        memcpy(&buf->buffer[buf->tail], data, remain);
        memcpy(&buf->buffer[0], data+remain, size-remain);
    }
    buf->tail = (buf->tail + size) & (buf->size - 1);
    return 1;
}

#endif