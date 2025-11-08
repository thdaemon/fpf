/* 
 * This file is part of the fpf (https://github.com/thdaemon/fpf).
 *
 * Copyright (c) 2025 Eric Tian <thxdaemon@gmail.com>
 * 
 * This program is free software: you can redistribute it and/or modify  
 * it under the terms of the GNU Affero General Public License as published by  
 * the Free Software Foundation, version 3.
 *
 * This program is distributed in the hope that it will be useful, but 
 * WITHOUT ANY WARRANTY; without even the implied warranty of 
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero
 * General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License 
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <sys/uio.h>
 
/* Ring buffer structure */
typedef struct {
    size_t rb_cap;       /* total buffer capacity with 1 more unused cell (MUST BE POWER OF 2) */
    size_t rb_head;      /* read position (first valid) */
    size_t rb_tail;      /* write position (next free) */
    char rb_buf[0];
} ring_buffer_t;

/**
 * Initialize the ring buffer.
 * @param rb       pointer to ring_buffer_t
 * @param capacity total capacity with 1 more unused cell in bytes (MUST BE POWER OF 2)
 */
static inline void rb_init(ring_buffer_t *rb, size_t capacity) {
    assert((capacity & (capacity - 1)) == 0);

    rb->rb_cap = capacity;
    rb->rb_head = rb->rb_tail = 0;
}

/**
 * Check ring buffer is empty
 * @param rb      pointer to ring_buffer_t
 * @return 1 if the ring buffer is empty, otherwise 0
 */
static inline int rb_is_empty(ring_buffer_t const *rb) {
    return rb->rb_tail == rb->rb_head;
}

/**
 * Check ring buffer is full
 * @param rb      pointer to ring_buffer_t
 */
 static inline int rb_is_full(ring_buffer_t const *rb) {
    return ((rb->rb_tail + 1) & (rb->rb_cap - 1)) == rb->rb_head;
}

/**
 * Return number of bytes currently stored (readable).
 * @param rb      pointer to ring_buffer_t
 */
static inline size_t rb_data_len_get(ring_buffer_t const *rb) {
    if (rb->rb_tail >= rb->rb_head)
        return rb->rb_tail - rb->rb_head;
    else
        return rb->rb_tail + rb->rb_cap - rb->rb_head;
}

/**
 * Return number of free bytes available for writing.
 * Always leave one byte unused to distinguish full vs empty.
 * @param rb      pointer to ring_buffer_t
 */
static inline size_t rb_free_len_get(ring_buffer_t const *rb) {
    return rb->rb_cap - 1 - rb_data_len_get(rb);
}

/**
 * Fill iovec array with contiguous readable data regions.
 * @param rb      pointer to ring_buffer_t
 * @param iov     array of struct iovec (length >= 2)
 * @return number of iov entries filled (0, 1 or 2)
 */
static inline int rb_data_iovec(ring_buffer_t *rb, struct iovec *iov) {
    if (rb_is_empty(rb))
        return 0;

    /* Two regions: from head to end, and from start to tail */
    if (rb->rb_tail < rb->rb_head) {
        int pos = 0;

        iov[pos].iov_base = rb->rb_buf + rb->rb_head;
        iov[pos].iov_len = rb->rb_cap - rb->rb_head;
        pos++;

        if (rb->rb_tail > 0) {
            iov[pos].iov_base = rb->rb_buf;
            iov[pos].iov_len = rb->rb_tail;
            pos++;
        }

        return pos;
    } else {
        /* Single contiguous region if tail > head */
        iov[0].iov_base = rb->rb_buf + rb->rb_head;
        iov[0].iov_len = rb->rb_tail - rb->rb_head;
        return 1;
    }
}

/**
 * Fill iovec array with contiguous free regions for writing to rb.
 * @param rb      pointer to ring_buffer_t
 * @param iov     array of struct iovec (length >= 2)
 * @return number of iov entries filled (0, 1 or 2)
 */
static inline int rb_freespace_iovec(ring_buffer_t *rb, struct iovec *iov) {
    if (rb_is_full(rb))
        return 0;

    /* Single contiguous region if tail < head */
    if (rb->rb_tail < rb->rb_head) {
        iov[0].iov_base = rb->rb_buf + rb->rb_tail;
        iov[0].iov_len = rb->rb_head - rb->rb_tail - 1;
        return 1;
    } else {
        /* Two regions: from tail to end, and from start to head */
        int pos = 0;

        iov[pos].iov_base = rb->rb_buf + rb->rb_tail;
        /* When head > 0, we can use all space up to the end of buffer because tail can 
           wrap around. When head == 0, we must be careful about wrapping, so we calculate
           total free space accounting for the "waste a cell" approach. */
        iov[pos].iov_len = (rb->rb_head > 0) ? rb->rb_cap - rb->rb_tail : rb_free_len_get(rb);
        pos++;

        if (rb->rb_head > 1) {
            iov[pos].iov_base = rb->rb_buf;
            iov[pos].iov_len = rb->rb_head - 1;
            pos++;
        }

        return pos;
    }
}

/**
 * Advance the head by count bytes (bytes consumed/read from rb).
 * @param rb    pointer to ring_buffer_t
 * @param count bytes to consume (<= data length)
 */
static inline void rb_consume(ring_buffer_t *rb, size_t count) {
    size_t avail = rb_data_len_get(rb);
    if (count > avail)
        count = avail;
    rb->rb_head = (rb->rb_head + count) & (rb->rb_cap - 1);
}

/**
 * Advance the tail by count bytes (bytes produced/written to rb).
 * @param rb    pointer to ring_buffer_t
 * @param count bytes to produce (<= free length)
 */
static inline void rb_produce(ring_buffer_t *rb, size_t count) {
    size_t avail = rb_free_len_get(rb);
    if (count > avail)
        count = avail;
    rb->rb_tail = (rb->rb_tail + count) & (rb->rb_cap - 1);
}
