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

#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>

#ifndef debug
#define debug(...)
#endif

/**
 * Set the O_NONBLOCK bit for specified file descriptor
 * @param fd file descriptor
 * @return same as fcntl(2)
 */
static inline int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0)
        return -1;
    if (flags & O_NONBLOCK)
        return 0;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

/**
 * Parse address string to sockaddr
 * @param addr string representation of IPv4/IPv6 address
 * @param port string representation of port number
 * @param family pointer to int to receive address family (see AF_*)
 * @param sockaddr pointer to a sockaddr_storage struct to receive parsed sockaddr
 * @param sockaddrlen pointer to a sockaddrlen to receive parsed sockaddr length
 * @return -1 if failed, otherwise 0
 */
static inline int str2addr(char const *addr, char const *port,
    int *family, struct sockaddr_storage *sockaddr, socklen_t *sockaddrlen)
{
    int result = -1;
    struct addrinfo hints, *res, *rp;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(addr, port, &hints, &res) != 0) {
        return result;
    }

    for (rp = res; rp != NULL; rp = rp->ai_next) {
        if (rp->ai_family == AF_INET || rp->ai_family == AF_INET6) {
            *family = rp->ai_family;
            *sockaddrlen = rp->ai_addrlen;
            memcpy(sockaddr, rp->ai_addr, rp->ai_addrlen);
            result = 0;
            break;
        }
    }

    freeaddrinfo(res);
    return result;
}