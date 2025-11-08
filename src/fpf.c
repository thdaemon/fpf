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

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <assert.h>
#include <errno.h>
#include <signal.h>
#include <sys/uio.h>
#include <sys/types.h>
#include <sys/socket.h>

#include "connection.h"
#include "ring_buffer.h"
#include "poller.h"
#include "config.h"
#include "server.h"
#include "utils.h"

/**
 * Reset poller events for a connection
 * @param conn pointer to connection
 * @param v pointer to poller
 * @param v add or modify the sockfd in poller
 */
static void set_events_polling(struct connection *conn, struct poller *poller, int add)
{
    uint32_t events;
    struct stream *strm_dwnstrm = &conn->conn_dwnstrm,
        *strm_upstrm = &conn->conn_upstrm;

    if (!sockfd_is_hungup(&conn->conn_dwnstrm.st_sockfd)) {
        events = 0;

        assert(!rb_is_empty(&strm_upstrm->st_rb) ? strm_dwnstrm->st_sockfd.sf_wr : 1);

        if (strm_dwnstrm->st_sockfd.sf_rd && !rb_is_full(&strm_dwnstrm->st_rb))
            events |= POLLER_READ;
        if (!rb_is_empty(&strm_upstrm->st_rb))
            events |= POLLER_WRITE;

        if (add == 1) {
            poller_add_sockfd(poller, &strm_dwnstrm->st_sockfd, events);
        } else {
            poller_modify_sockfd(poller, &strm_dwnstrm->st_sockfd, events);
        }
    }

    if (!sockfd_is_hungup(&conn->conn_upstrm.st_sockfd)) {
        events = 0;

        switch (conn->conn_upsconnstat) {
        case CONN_UPSTRM_NOT_CONNECTED:
            events |= POLLER_WRITE;
            break;
        case CONN_UPSTRM_CONNECTED:
            assert(!rb_is_empty(&strm_dwnstrm->st_rb) ? strm_upstrm->st_sockfd.sf_wr : 1);

            if (strm_upstrm->st_sockfd.sf_rd && !rb_is_full(&strm_upstrm->st_rb))
                events |= POLLER_READ;
            if (!rb_is_empty(&strm_dwnstrm->st_rb))
                events |= POLLER_WRITE;
            break;
        }
    
        if (add == 1) {
            poller_add_sockfd(poller, &strm_upstrm->st_sockfd, events);
        } else {
            poller_modify_sockfd(poller, &strm_upstrm->st_sockfd, events);
        }
    }
}

/**
 * Close a direction of a connection.
 * For example, close dwnstrm's read endpoint and upstrm's write endpoint after dwnstrm sent EOF.
 * @param conn pointer to connection
 * @param strm pointer to strm which emited a event
 * @param strm_opposite pointer to opposite strm to strm
 * @param failure is any error occured
 */
static void close_dir(struct connection *conn, struct stream *strm, struct stream *strm_opposite, int failure)
{
    struct sockfd *from = &strm->st_sockfd,
        *to = &strm_opposite->st_sockfd;

    from->sf_err = (failure != 0);

    if (failure) {
        sockfd_shutdown(from, SHUT_RDWR);
        sockfd_shutdown(to, SHUT_RD);
    } else {
        sockfd_shutdown(from, SHUT_RD);
    }

    if (rb_is_empty(&strm->st_rb)) {
        sockfd_shutdown(to, SHUT_WR);
    }

    debug("close_dir: failure = %d, from = %d:%d:%d:%zu, to = %d:%d:%d:%zu\n",
        failure,
        from->sf_fd, from->sf_rd, from->sf_wr, rb_data_len_get(&strm->st_rb),
        to->sf_fd, to->sf_rd, to->sf_wr, rb_data_len_get(&strm_opposite->st_rb));
}

static void check_connection(struct connection *conn, struct poller *poller, struct connection **gc_list)
{
    struct sockfd *dwnstrm_sockfd = &conn->conn_dwnstrm.st_sockfd,
        *upstrm_sockfd = &conn->conn_upstrm.st_sockfd;
    int dwnstrm_fd __attribute__((unused)) = dwnstrm_sockfd->sf_fd,
        upstrm_fd __attribute__((unused)) = upstrm_sockfd->sf_fd;

    debug("check_connection: dwnstrm = %d:%d:%d:%zu, upstrm = %d:%d:%d:%zu\n",
        dwnstrm_fd, dwnstrm_sockfd->sf_rd, dwnstrm_sockfd->sf_wr, rb_data_len_get(&conn->conn_dwnstrm.st_rb),
        upstrm_fd, upstrm_sockfd->sf_rd, upstrm_sockfd->sf_wr, rb_data_len_get(&conn->conn_upstrm.st_rb));

    if (!connection_is_alive(conn)) {
        connection_gc_list_add(gc_list, conn);
    } else {
        if (sockfd_is_hungup(dwnstrm_sockfd))
            poller_remove_sockfd(poller, dwnstrm_sockfd);
        if (sockfd_is_hungup(upstrm_sockfd))
            poller_remove_sockfd(poller, upstrm_sockfd);

        set_events_polling(conn, poller, 0);
    }
}

// void on_exit_free_servers(int s, void *server)
// {
//     server_drop((struct server *)server);
// }

int main(int argc, char *argv[])
{
    signal(SIGPIPE, SIG_IGN);

    struct poller poller;
    poller_init(&poller);

    int cli_parse_error = (argc == 1 ? 1 : 0);

    for (int i = 1; i < argc; i++) {
        char const *src_addr = NULL, *src_port = NULL, *dst_addr = NULL, *dst_port = NULL;
        char *curr = argv[i], *pos = curr;
        int part = 0, in_inet6_addr = 0;

        while (1) {
            if (*pos == '[') {
                in_inet6_addr = 1;
                curr = pos = pos + 1;
                continue;
            } else if (*pos == ']') {
                in_inet6_addr = 0;
                *pos = 0;
                pos++;
                continue;
            } else if ((*pos == ':' && !in_inet6_addr) || *pos == 0) {
                if (part == 0) src_addr = curr;
                else if (part == 1) src_port = curr;
                else if (part == 2) dst_addr = curr;
                else if (part == 3) dst_port = curr;

                if (*pos == 0) {
                    part = 4;
                } else {
                    *pos = 0;
                    curr = pos + 1;
                    part++;
                }
            }
            if (part >= 4)
                break;
            pos++;
        }

        if (!src_addr
                || !src_port || *src_port == 0
                || !dst_addr || *dst_addr == 0
                || !dst_port || *dst_port == 0) {
            cli_parse_error = 1;
            break;
        }

        if (*src_addr == 0)
            src_addr = "::";

        debug("from [%s]:%s to [%s]:%s\n", src_addr, src_port, dst_addr, dst_port);

        int src_fami = AF_UNSPEC, dst_fami = AF_UNSPEC;
        struct sockaddr_storage src_saddr, dst_saddr;
        socklen_t src_saddrlen = 0, dst_saddrlen = 0;
        if (str2addr(src_addr, src_port, &src_fami, &src_saddr, &src_saddrlen) < 0) {
            fprintf(stderr, "invalid src address: %s:%s\n", src_addr, src_port);
        }
        if (str2addr(dst_addr, dst_port, &dst_fami, &dst_saddr, &dst_saddrlen) < 0) {
            fprintf(stderr, "invalid dest address: %s:%s\n", dst_addr, dst_port);
        }
    
        struct server *serv = server_new(dst_fami, dst_saddr, dst_saddrlen);
        if (server_bind(serv, src_fami, (struct sockaddr *)&src_saddr, src_saddrlen) < 0) {
            fprintf(stderr, "can not bind on %s:%s: %s\n", src_addr, src_port, strerror(errno));
            server_drop(serv);
        } else {
            poller_init_sockfd(&serv->ser_listen_sockfd);
            poller_add_sockfd(&poller, &serv->ser_listen_sockfd, POLLER_READ);
        }

        // TODO: server free: on_exit not exist on non-GNU
        // on_exit(on_exit_free_servers, serv);
    }

    if (cli_parse_error) {
        printf("fpf " PROJECT_VERSION "\n"
            "Copyright (c) 2025 thxdaemon@gmail.com, all rights reserved\n\n"
            "Usage: %s [[src_addr]:src_port:dst_addr:dst_port]...\n\n"
            "Examples:\n"
            "  %s :9000:10.0.0.1:8000\n"
            "  %s :9000:10.0.0.1:8000 :9001:10.0.0.1:8001\n"
            "  %s :9000:[fd01::1]:8000\n"
            "  %s :9000:[fd01::1]:8000 :9001:[fd01::2]:8000 :9002:10.0.0.1:8001\n"
            "  %s 192.168.2.1:9000:[fd01::1]:8000 0.0.0.0:9000:[fd01::2]:8000\n",
            argv[0], argv[0], argv[0], argv[0], argv[0], argv[0]);
        exit(1);
    }

    while (1) {
        struct connection *conn_gc_list = NULL;

        int n = poller_poll(&poller);
        for (int i = 0; i < n; i++) {
            struct poller_event pe = poller_event_nth(&poller, i);

            switch (pe.pe_sockfd->sf_type) {
            case SOCKFD_TYPE_LISTENER:
                {
                    struct server *serv = server_from_sockfd(pe.pe_sockfd);

                    struct connection *conn;
                    while ((conn = server_accept(serv)) != NULL) {
                        poller_init_sockfd(&conn->conn_dwnstrm.st_sockfd);
                        poller_init_sockfd(&conn->conn_upstrm.st_sockfd);

                        set_events_polling(conn, &poller, 1);
                    }
                }
                break;
            case SOCKFD_TYPE_DOWNSTREAM:
            case SOCKFD_TYPE_UPSTREAM:
                {
                    struct stream *strm = sockfd_get_stream(pe.pe_sockfd);
                    struct stream *strm_opposite = stream_get_opposite(strm);
                    struct connection *conn = stream_get_connection(strm);

                    if (pe.pe_event & POLLER_HUP || pe.pe_event & POLLER_ERROR) {
                        close_dir(conn, strm, strm_opposite, 1);
                        check_connection(conn, &poller, &conn_gc_list);
                        continue;
                    }

                    if (pe.pe_sockfd->sf_type == SOCKFD_TYPE_UPSTREAM &&
                            conn->conn_upsconnstat == CONN_UPSTRM_NOT_CONNECTED &&
                            (pe.pe_event & POLLER_WRITE)) {
                        int err = 0;
                        socklen_t len = sizeof(err);
                        getsockopt(pe.pe_sockfd->sf_fd, SOL_SOCKET, SO_ERROR, &err, &len);

                        if (err == 0) {
                            debug("upstrm connected, fd = %d\n", pe.pe_sockfd->sf_fd);
                            conn->conn_upsconnstat = CONN_UPSTRM_CONNECTED;
                        } else {
                            debug("upstrm connecting failed, fd = %d, errno = %d\n", pe.pe_sockfd->sf_fd, err);
                            close_dir(conn, strm, strm_opposite, 1);
                        }

                        check_connection(conn, &poller, &conn_gc_list);
                        continue;
                    }

                    if (pe.pe_event & POLLER_READ) {
                        while (!rb_is_full(&strm->st_rb)) {
                            struct iovec iov[2];
                            int iovc = rb_freespace_iovec(&strm->st_rb, iov);
                            ssize_t n = readv(strm->st_sockfd.sf_fd, iov, iovc);
                            debug("fd = %d, readv = %zd, errno = %d (%s)\n", strm->st_sockfd.sf_fd, n, errno, strerror(errno));
                            if (n > 0) {
                                rb_produce(&strm->st_rb, n);
                            } else if (n == 0) {
                                close_dir(conn, strm, strm_opposite, 0);
                                break;
                            } else {
                                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                                    break;
                                } else if (errno != EINTR) {
                                    close_dir(conn, strm, strm_opposite, 1);
                                    break;
                                }
                            }
                        }

                        check_connection(conn, &poller, &conn_gc_list);
                    }

                    if (pe.pe_event & POLLER_WRITE) {
                        while (!rb_is_empty(&strm_opposite->st_rb)) {
                            struct iovec iov[2];
                            int iovc = rb_data_iovec(&strm_opposite->st_rb, iov);
                            ssize_t n = writev(strm->st_sockfd.sf_fd, iov, iovc);
                            debug("fd = %d, writev = %zd, errno = %d (%s)\n", strm->st_sockfd.sf_fd, n, errno, strerror(errno));
                            if (n > 0) {
                                rb_consume(&strm_opposite->st_rb, n);
                            } else if (n == 0) {
                                break; // fixme?
                            } else {
                                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                                    break;
                                } else if (errno != EINTR) {
                                    strm->st_sockfd.sf_err = 1;
                                    break;
                                }
                            }
                        }

                        if (!strm_opposite->st_sockfd.sf_rd && rb_is_empty(&strm_opposite->st_rb)) {
                            sockfd_shutdown(&strm->st_sockfd, SHUT_WR);
                        }

                        check_connection(conn, &poller, &conn_gc_list);
                    }
                }
                break;
            }
        }

        struct connection *conn = conn_gc_list;
        while (conn) {
            struct sockfd *dwnstrm_sockfd = &conn->conn_dwnstrm.st_sockfd,
                *upstrm_sockfd = &conn->conn_upstrm.st_sockfd;
            int dwnstrm_fd __attribute__((unused)) = dwnstrm_sockfd->sf_fd,
                upstrm_fd __attribute__((unused)) = upstrm_sockfd->sf_fd;

            sockfd_close(dwnstrm_sockfd);
            sockfd_close(upstrm_sockfd);

            struct connection *next = connection_gc_list_iterate(conn);

            connection_drop(conn);
            debug("connection closed, dwnstrm fd = %d, upstrm fd = %d\n",
                dwnstrm_fd, upstrm_fd);

            conn = next;
        }
    }

    return 0;
}

