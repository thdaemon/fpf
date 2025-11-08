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

#include <stdlib.h>
#include <stddef.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>

#include "ring_buffer.h"
#include "config.h"

#define SOCKFD_TYPE_LISTENER 0
#define SOCKFD_TYPE_UPSTREAM 1
#define SOCKFD_TYPE_DOWNSTREAM 2

#define CONN_UPSTRM_NOT_CONNECTED 0
#define CONN_UPSTRM_CONNECTED 1

/* socket fd structure */
struct sockfd {
    char sf_type;             /* see SOCKFD_TYPE_* */
    unsigned char sf_rd:1;    /* is this socket read endpoint up */
    unsigned char sf_wr:1;    /* is this socket write endpoint up */
    unsigned char sf_err:1;   /* is this socket closed unexcepted */
    int sf_events;            /* events to poll, poller-related, see POLLER_EVENTS enum */
    int sf_fd;                /* file descriptor */
};

/* stream structure */
struct stream {
    struct sockfd st_sockfd;             /* socket fd structure */
    ring_buffer_t st_rb;                 /* ring buffer structure */
    char st_rb_buf[FPF_BUFFER_SIZE];   /* ring buffer data buffer */
};

/* connection structure */
struct connection {
    //char conn_refcount;
    char conn_upsconnstat;             /* see CONN_UPSTRM_* */

    struct connection *gc_next;        /* next node in current GC list */

    struct stream conn_upstrm;         /* upstream stream */
    struct stream conn_dwnstrm;        /* downstream stream */
};

/**
 * Initialize the socket fd.
 * @param sockfd pointer to struct sockfd
 * @param type   see SOCKFD_TYPE_*
 */
static inline void sockfd_init(struct sockfd *sockfd, char type)
{
    sockfd->sf_type = type;
    sockfd->sf_fd = -1;
    sockfd->sf_rd = 0;
    sockfd->sf_wr = 0;
    sockfd->sf_err = 0;
    sockfd->sf_events = 0;
}

/**
 * Alloc and initialize a socket fd.
 * @param type   see SOCKFD_TYPE_*
 */
static inline struct sockfd *sockfd_new(char type)
{
    struct sockfd *sock = malloc(sizeof(struct sockfd));

    sockfd_init(sock, type);

    return sock;
}

/**
 * Set socket fd to struct sockfd. The fd MUST NOT be closed.
 * @param sockfd pointer to struct sockfd
 * @param fd     file descriptor
 */
static inline void sockfd_set_fd(struct sockfd *sockfd, int fd)
{
    sockfd->sf_fd = fd;
    sockfd->sf_rd = 1;
    sockfd->sf_wr = 1;
    sockfd->sf_err = 0;
}

/**
 * Shutdown the socket fd.
 * @param sockfd pointer to struct sockfd
 * @param how    see shutdown(2) for SHUT_*
 */
static inline void sockfd_shutdown(struct sockfd *sockfd, int how)
{
    if (sockfd->sf_fd < 0)
        return;

    while (sockfd->sf_fd >= 0 && shutdown(sockfd->sf_fd, how) < 0 && errno == EINTR);
    
    if (how == SHUT_RD || how == SHUT_RDWR)
        sockfd->sf_rd = 0;

    if (how == SHUT_WR || how == SHUT_RDWR)
        sockfd->sf_wr = 0;
}

/**
 * Close the socket fd.
 * @param sockfd pointer to struct sockfd
 */
static inline void sockfd_close(struct sockfd *sockfd)
{
    if (sockfd->sf_fd < 0)
        return;

    if (sockfd->sf_err) {
        struct linger sl;
        sl.l_onoff = 1;
        sl.l_linger = 0;
        setsockopt(sockfd->sf_fd, SOL_SOCKET, SO_LINGER, &sl, sizeof(sl));
    }

    while (sockfd->sf_fd >= 0 && close(sockfd->sf_fd) < 0 && errno == EINTR);
    sockfd->sf_fd = -1;
    sockfd->sf_rd = 0;
    sockfd->sf_wr = 0;
}

/**
 * Check the socket is closed.
 * @param sockfd pointer to struct sockfd
 * @return 1 if the socket is closed, otherwise 0
 */
static inline int sockfd_is_closed(struct sockfd *sockfd)
{
    return sockfd->sf_fd < 0;
}

/**
 * Check the socket is hungup.
 * @param sockfd pointer to struct sockfd
 * @return 1 if the socket is hungup, otherwise 0
 */
static inline int sockfd_is_hungup(struct sockfd *sockfd)
{
    return sockfd_is_closed(sockfd) || (!sockfd->sf_rd && !sockfd->sf_wr);
}

/**
 * Check the socket is closed unexcepted.
 * @param sockfd pointer to struct sockfd
 * @return 1 if the socket is closed unexcepted, otherwise 0
 */
static inline int sockfd_is_error(struct sockfd *sockfd)
{
    return sockfd->sf_err;
}

/**
 * Destory and dealloc the socket fd.
 * @param sockfd pointer to struct sockfd
 */
static inline void sockfd_drop(struct sockfd *sockfd)
{
    sockfd_close(sockfd);
    free(sockfd);
}

/**
 * Init the stream.
 * @param strm pointer to struct stream
 * @param sockfd_type see SOCKFD_TYPE_*
 */
static inline void stream_init(struct stream *strm, char sockfd_type)
{
    sockfd_init(&strm->st_sockfd, sockfd_type);
    rb_init(&strm->st_rb, FPF_BUFFER_SIZE);
}

/**
 * Allocate and init a new connections.
 * @return the pointer to the connections
 */
static inline struct connection *connection_new()
{
    struct connection *conn = malloc(sizeof(struct connection));

    stream_init(&conn->conn_upstrm, SOCKFD_TYPE_UPSTREAM);
    stream_init(&conn->conn_dwnstrm, SOCKFD_TYPE_DOWNSTREAM);

    //conn->conn_refcount = 0;
    conn->conn_upsconnstat = CONN_UPSTRM_NOT_CONNECTED;

    conn->gc_next = NULL;

    return conn;
}

/**
 * Check the socket is alive.
 * Alive means that (a) the upstream has been connected,
 * and (b) at last one socket in this connection is not closed.
 * @param conn pointer to the connection
 * @return 1 if the connection is alive, otherwise 0
 */
static inline int connection_is_alive(struct connection *conn)
{
    return 
    !(sockfd_is_hungup(&conn->conn_dwnstrm.st_sockfd) &&
    sockfd_is_hungup(&conn->conn_upstrm.st_sockfd));
}

/**
 * Destory and dealloc the connection.
 * @param conn pointer to struct connection
 */
static inline void connection_drop(struct connection *conn)
{
    free(conn);
}

/**
 * Add a connection to a GC list.
 * If connection is already in *ANY* GC list, this function does nothing.
 * Re-adding a connection that already belongs to another GC list is
 * undefined behaviour if the implementation required moving it.
 * This implementation chooses to ignore duplicate adds rather than
 * tracking a previous list node (no gc_prev).
 * @param gc_list pointer to the head pointer of the GC list
 * @param conn    connection to add
 */
static inline void connection_gc_list_add(struct connection **gc_list, struct connection *conn)
{
    /* Duplicate adds are ignored (conn->gc_next != NULL). In practice there is
       only one GC list, so we tolerate this simple approach instead of
       maintaining a gc_prev pointer to support removal from another list. */
    if (conn->gc_next)
        return;

    if (*gc_list) {
        conn->gc_next = *gc_list;
    } else {
        /* Point to self to mark tail. */
        conn->gc_next = conn;
    }

    *gc_list = conn;
}

/**
 * Iterate a GC list.
 * The caller must not free conn (e.g. via connection_drop()) before calling.
 * @param conn current connection.
 * @return pointer to next connection, or NULL if at end
 */
static inline struct connection *connection_gc_list_iterate(struct connection *conn)
{
    if (conn == NULL || conn->gc_next == conn)
        return NULL;

    return conn->gc_next;
}

/**
 * Get which stream owns the sockfd
 * Only upstream/downstream sockfds are owned by a stream.
 * @param sockfd pointer to the sockfd
 * @return pointer to stream which owns the sockfd, or NULL if the sockfd is not owned by any stream
 */
static inline struct stream *sockfd_get_stream(struct sockfd *sockfd)
{
    char *ptr = NULL;

    switch (sockfd->sf_type) {
    case SOCKFD_TYPE_UPSTREAM:
    case SOCKFD_TYPE_DOWNSTREAM:
        ptr = (char *)sockfd;
        ptr -= offsetof(struct stream, st_sockfd);
        break;
    }

    return (struct stream *)ptr;
}

/**
 * Get which connection owns the stream
 * @param strm pointer to the stream
 * @return pointer to connection
 */
static inline struct connection *stream_get_connection(struct stream *strm)
{
    char *ptr = NULL;

    switch (strm->st_sockfd.sf_type) {
    case SOCKFD_TYPE_UPSTREAM:
        ptr = (char *)strm;
        ptr -= offsetof(struct connection, conn_upstrm);
        break;
    case SOCKFD_TYPE_DOWNSTREAM:
        ptr = (char *)strm;
        ptr -= offsetof(struct connection, conn_dwnstrm);
        break;
    }

    return (struct connection *)ptr;
}

/**
 * Get the opposite side of the stream (e.g. get upstream from downstream)
 * @param strm pointer to the stream
 * @return pointer to the opposite stream
 */
static inline struct stream *stream_get_opposite(struct stream *strm)
{
    struct stream *opposite = NULL;
    struct connection *conn = stream_get_connection(strm);

    switch (strm->st_sockfd.sf_type) {
    case SOCKFD_TYPE_UPSTREAM:
        opposite = &conn->conn_dwnstrm;
        break;
    case SOCKFD_TYPE_DOWNSTREAM:
        opposite = &conn->conn_upstrm;
        break;
    }

    return opposite;
}