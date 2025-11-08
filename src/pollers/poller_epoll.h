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

#include <stdio.h>
#include <assert.h>
#include <sys/epoll.h>

#include "connection.h"
#include "poller.h"
#include "utils.h"

#define MAX_EVENTS 1024

enum POLLER_EVENTS {
    POLLER_READ = EPOLLIN,
    POLLER_WRITE = EPOLLOUT,
    POLLER_HUP = EPOLLHUP,
    POLLER_ERROR = EPOLLERR,

    POLLER_REMOVED = -1,
};

/* epoll poller structure */
struct poller {
    int po_epfd;                               /* epoll file descriptor */
    int po_num;                                /* number of events in buffer */
    struct epoll_event po_events[MAX_EVENTS];  /* events buffer */
};

static char const *strevents(int events)
{
    static char buf[255];
    buf[0] = 0;
    if (events & EPOLLIN) {
        strcat(buf, "IN|");
    }
    if (events & EPOLLOUT) {
        strcat(buf, "OUT|");
    }
    if (events & EPOLLHUP) {
        strcat(buf, "HUP|");
    }
    if (events & EPOLLRDHUP) {
        strcat(buf, "RDHUP|");
    }
    if (events & EPOLLERR) {
        strcat(buf, "ERR|");
    }
    return buf;
}

static inline void poller_init(struct poller *ep)
{
    ep->po_epfd = epoll_create1(EPOLL_CLOEXEC);
}

static inline void poller_init_sockfd(struct sockfd *sockfd)
{
    sockfd->sf_events = POLLER_REMOVED;
}

static inline void __poller_epoll_ctl(struct poller *ep, struct sockfd *sockfd, int op, int events)
{
    struct epoll_event ev = {
        .data.ptr = sockfd,
        .events = events
    };

    int ctl = 0;

    switch (op) {
    case EPOLL_CTL_DEL:
        if (sockfd->sf_events != POLLER_REMOVED) {
            sockfd->sf_events = POLLER_REMOVED;
            ctl = 1;
        }
        break;
    default:
        if (sockfd->sf_events != events) {
            sockfd->sf_events = events;
            ctl = 1;
        }
        break;
    }

    if (ctl) {
        assert(!sockfd_is_closed(sockfd));

        debug("poller_epoll_ctl: epfd = %d, fd = %d, op = %d, events = 0x%x (%s)\n",
            ep->po_epfd, sockfd->sf_fd, op, events, strevents(events));

        if (epoll_ctl(ep->po_epfd, op, sockfd->sf_fd, &ev) < 0)
            perror("epoll_ctl");
    }
}

static inline void poller_add_sockfd(struct poller *ep, struct sockfd *sockfd, int events)
{
    assert(sockfd->sf_events == POLLER_REMOVED);
    __poller_epoll_ctl(ep, sockfd, EPOLL_CTL_ADD, events);
}

static inline void poller_modify_sockfd(struct poller *ep, struct sockfd *sockfd, int events)
{
    assert(sockfd->sf_events != POLLER_REMOVED);
    __poller_epoll_ctl(ep, sockfd, EPOLL_CTL_MOD, events);
}

static inline void poller_remove_sockfd(struct poller *ep, struct sockfd *sockfd)
{
    __poller_epoll_ctl(ep, sockfd, EPOLL_CTL_DEL, 0);
}

static inline int poller_poll(struct poller *ep)
{
    debug("poller_poll: start epoll_wait\n");
    ep->po_num = epoll_wait(ep->po_epfd, ep->po_events, MAX_EVENTS, -1);
    return ep->po_num;
}

static inline struct poller_event poller_event_nth(struct poller *ep, int i)
{
    struct poller_event pe;

    pe.pe_sockfd = (struct sockfd *)ep->po_events[i].data.ptr;
    pe.pe_event = ep->po_events[i].events;

    debug("poller_event_nth: epfd = %d, i = %d, sockfd type = %d, fd = %d, events = 0x%x (%s) 0x%x\n",
        ep->po_epfd, i, pe.pe_sockfd->sf_type, pe.pe_sockfd->sf_fd, pe.pe_event, strevents(pe.pe_event), pe.pe_sockfd->sf_events);

    return pe;
}