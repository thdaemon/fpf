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

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#include "connection.h"
#include "utils.h"

#define BACKLOG 128

/* server structure */
struct server {
    int ser_target_family;
    socklen_t ser_target_addrlen;
    struct sockfd ser_listen_sockfd;
    struct sockaddr_storage ser_target_addr;
};

/**
 * Get which server owns the sockfd.
 * Only listener sockfds are owned by a server.
 * @param sockfd pointer to the sockfd
 * @return pointer to server which owns the sockfd, or NULL if the sockfd is not owned by any server
 */
static inline struct server *server_from_sockfd(struct sockfd *sockfd) {
    char *ptr = NULL;

    switch (sockfd->sf_type) {
    case SOCKFD_TYPE_LISTENER:
        ptr = (char *)sockfd;
        ptr -= offsetof(struct server, ser_listen_sockfd);
        break;
    }

    return (struct server *)ptr;
}

/**
 * Init the server struct
 * @param server pointer to the server struct
 * @param target_family address family (AF_*) of upstream target of the server
 * @param target_addr sockaddr of upstream target of the server
 * @param target_addrlen the length of sockaddr of upstream target of the server
 */
static inline void server_init(struct server *server, int target_family, struct sockaddr_storage target_addr, socklen_t target_addrlen)
{
    sockfd_init(&server->ser_listen_sockfd, SOCKFD_TYPE_LISTENER);
    server->ser_target_family = target_family;
    server->ser_target_addr = target_addr;
    server->ser_target_addrlen = target_addrlen;
}

/**
 * Allocate and init the server struct
 * @param target_family see server_init()
 * @param target_addr see server_init()
 * @param target_addrlen see server_init()
 * @return the pointer to the server struct
 */
static inline struct server *server_new(int target_family, struct sockaddr_storage target_addr, socklen_t target_addrlen) {
    struct server *server = malloc(sizeof(struct server));

    server_init(server, target_family, target_addr, target_addrlen);

    return server;
}

/**
 * Destory and dealloc the server.
 * @param server pointer to server
 */
static inline void server_drop(struct server *server)
{
    sockfd_close(&server->ser_listen_sockfd);
    free(server);
}

/**
 * Bind server to address and listen
 * @param server pointer to server
 * @param family address family of the address to bind, see AF_*
 * @param addr pointer to sockaddr of the address to bind
 * @param addr the length of the sockaddr of the address to bind
 * @return 1 if failed, otherwise 0
 */
static inline int server_bind(struct server *server, int family, struct sockaddr *addr, socklen_t addrlen)
{
    int errno_backup = 0;
    int listen_fd = -1;

    if ((listen_fd = socket(family, SOCK_STREAM, 0)) < 0)
        return -1;

    int opt = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
        goto error;

    if (bind(listen_fd, addr, addrlen) < 0)
        goto error;

    if (set_nonblocking(listen_fd) < 0)
        goto error;

    if (listen(listen_fd, BACKLOG) < 0)
        goto error;

    sockfd_set_fd(&server->ser_listen_sockfd, listen_fd);

    return 0;

error:
    errno_backup = errno;
    close(listen_fd);
    errno = errno_backup;
    return -1;
}

/**
 * Accept a downstream sockfd from server, create a upstream sockfd to connect to upstream target
 * @param server pointer to server
 * @return the connection which owns both downstream and upstream, or NULL if no available connection to accept
 */
static inline struct connection *server_accept(struct server *server)
{
    struct sockaddr_storage client_addr;
    socklen_t len = sizeof(client_addr);
    int client_fd = accept(server->ser_listen_sockfd.sf_fd, (struct sockaddr *)&client_addr, &len);
    if (client_fd < 0)
        return NULL;

    if (set_nonblocking(client_fd) < 0)
        goto err_set_nonblocking_client;

    int target_fd = socket(server->ser_target_family, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (target_fd < 0)
        goto err_socket;

    if (set_nonblocking(target_fd) < 0)
        goto err_set_nonblocking_target;

    int connstat = 0;
    int ret = connect(target_fd, (struct sockaddr *)&server->ser_target_addr, server->ser_target_addrlen);
    if (ret == 0) {
        connstat = CONN_UPSTRM_CONNECTED;
    } else if (ret < 0) {
        if (errno == EINPROGRESS) {
            connstat = CONN_UPSTRM_NOT_CONNECTED;
        } else {
            goto err_connect;
        }
    }

    struct connection *conn = connection_new();

    sockfd_set_fd(&conn->conn_dwnstrm.st_sockfd, client_fd);
    sockfd_set_fd(&conn->conn_upstrm.st_sockfd, target_fd);

    conn->conn_upsconnstat = connstat;

    debug("server_accept: new connection, dwnstrm fd = %d, upstrm fd = %d, connstat = %d\n",
        client_fd, target_fd, connstat);

    return conn;

err_connect:
err_set_nonblocking_target:
    while (target_fd >= 0 && close(target_fd) < 0 && errno == EINTR);
err_socket:
err_set_nonblocking_client:
    while (client_fd >= 0 && close(client_fd) < 0 && errno == EINTR);
    return NULL;
}