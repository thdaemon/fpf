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

/* poller event structure */
struct poller_event {
    int pe_event;               /* POLLER_EVENTS bitset */
    struct sockfd *pe_sockfd;   /* which sockfd polled */
};

/* abstract poller APIs */

struct poller;

/**
 * @brief Initializes a poller instance.
 *
 * @param poller A pointer to the struct poller to initialize.
 */
static void poller_init(struct poller *poller);

/**
 * @brief Initializes the poller-related fields within a sockfd structure.
 *
 * @param sockfd A pointer to the struct sockfd to initialize.
 */
static void poller_init_sockfd(struct sockfd *sockfd);

/**
 * @brief Adds a socket file descriptor to the poller for monitoring.
 *
 * @param poller A pointer to the poller instance.
 * @param sockfd The sockfd to add.
 * @param events A bitmask of events to monitor (e.g., POLLER_READ, POLLER_WRITE).
 */
static void poller_add_sockfd(struct poller *poller, struct sockfd *sockfd, int events);

/**
 * @brief Modifies the monitored events for a sockfd already in the poller.
 *
 * @param poller A pointer to the poller instance.
 * @param sockfd The sockfd to modify.
 * @param events The new set of events to monitor.
 */
static void poller_modify_sockfd(struct poller *poller, struct sockfd *sockfd, int events);

/**
 * @brief Removes a socket file descriptor from the poller.
 *
 * @param poller A pointer to the poller instance.
 * @param sockfd The sockfd to remove.
 */
static void poller_remove_sockfd(struct poller *poller, struct sockfd *sockfd);

/**
 * @brief Waits for events to occur on the monitored file descriptors.
 *
 * @param poller A pointer to the poller instance.
 * @return The number of file descriptors with events, or -1 on error.
 */
static int poller_poll(struct poller *poller);

/**
 * @brief Retrieves the nth event from the poller's event buffer after a poll.
 *
 * @param poller A pointer to the poller instance.
 * @param i The index of the event to retrieve (0 based).
 * @return A struct poller_event containing the event information.
 */
static struct poller_event poller_event_nth(struct poller *poller, int i);

/* poller implements */

//#ifdef FPF_POLLER_EPOLL
#include "pollers/poller_epoll.h"
//#endif

#define POLLER_READ POLLER_READ
#define POLLER_WRITE POLLER_WRITE
#define POLLER_HUP POLLER_HUP
#define POLLER_ERROR POLLER_ERROR
#define POLLER_REMOVED POLLER_REMOVED