#include <stdlib.h>
#include <stdio.h>
#include <sys/select.h>
#include <unistd.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <errno.h>
#include <pthread.h>
#include <time.h>
#include <math.h>
#include "stub.h"

#define MAX_CLIENTS 2
#define PID_SIZE 5
#define MSG_IN 0

int tcp_sockets_clients[MAX_CLIENTS];
int tcp_socket;
int p1_socket;
int p3_socket;

char pid[PID_SIZE];
unsigned int clock_lamport = 0;
int client_counter = 0;

pthread_t threads_not_collected[MAX_CLIENTS];   
int nthreads_not_collected = 0;

int init(char *ip, long port, const char *id_process) {
    strcpy(pid, id_process);

    if (strcmp(pid, "P2") == 0) {
        start_server(port);
    } else if (strcmp(pid, "P1") == 0 || strcmp(pid, "P3") == 0) {
        start_client(ip, port);
    } else {
        printf("Invalid process id\n");
        return 1;
    }

    return 0;
}

int start_server(int port) {
    setbuf(stdout, NULL);

    struct sockaddr_in servaddr;
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
    servaddr.sin_port = htons(port);

    int addrlen = sizeof(servaddr);

    if ((tcp_socket = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }
    printf("Socket successfully created...\n");

    const int enable = 1;
    if (setsockopt(tcp_socket, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int)) < 0) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }

    if (bind(tcp_socket, (struct sockaddr *)&servaddr, sizeof(servaddr)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }
    printf("Socket successfully binded...\n");

    if (listen(tcp_socket, 1024) < 0) {
        perror("listen failed");
        exit(EXIT_FAILURE);
    }
    printf("Server listening...\n");

    pthread_t threads;
    ThreadArgs *thread_args = (ThreadArgs *)malloc(sizeof(ThreadArgs));

    thread_args->servaddr = &servaddr;
    thread_args->addrlen = &addrlen;

    if (pthread_create(&threads, NULL, (void *)accept_clients, (void *)thread_args) != 0) {
        perror("pthread_create");
    }

    threads_not_collected[nthreads_not_collected] = threads;
    nthreads_not_collected++;
    return 0;
}

void *accept_clients(void *args) {
    pthread_t threads_id[MAX_CLIENTS];
    ThreadArgs *thread_args = (ThreadArgs *)args;
    struct sockaddr_in *servaddr = thread_args->servaddr;
    int *addrlen = thread_args->addrlen;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if ((tcp_sockets_clients[i] = accept(tcp_socket, (struct sockaddr *)&servaddr, (socklen_t*)&addrlen)) < 0) {
            perror("accept");
            exit(EXIT_FAILURE);
        }
        pthread_create(&threads_id[i], NULL, recv_server, NULL);
    }

    free(thread_args);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (pthread_join(threads_id[i], NULL) != 0) {
            perror("pthread_join");
            continue;
        }
    }
    return 0;
}

void *recv_server() {
    int first_time_flag = 1;
    int close_flag = 1;
    int current_client = tcp_sockets_clients[client_counter];
    client_counter++;

    while (close_flag) {
        message *msg = malloc(sizeof(message));
        if (recv(current_client, msg, sizeof(message), 0) > 0) {
            update_clock_lamport(msg, NULL);
            fprintf(stderr, ">%s, %u, RECV (%s), %s\n", pid, clock_lamport, msg->origin, get_recieved_action(msg->action));
        }

        if (msg->action == SHUTDOWN_ACK) {
            close_flag = 0;
        }

        if (first_time_flag) {
            if (strcmp(msg->origin, "P1") == 0) {
                p1_socket = current_client;
            } else if (strcmp(msg->origin, "P3") == 0) {
                p3_socket = current_client;
            }
            first_time_flag = 0;
        }
        free(msg);
    }
}

int start_client(char *ip, int port) {
    if ((tcp_socket = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("Error creating socket");
        exit(EXIT_FAILURE);
    }

    struct in_addr ipv4_addr;
    if (inet_pton(AF_INET, ip, &ipv4_addr) != 1) {
        perror("Error configuring IPv4 address");
        return 1;
    }

    struct sockaddr_in servaddr;
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = ipv4_addr.s_addr;
    servaddr.sin_port = htons(port);

    int addrlen = sizeof(servaddr);
    if (connect(tcp_socket, (struct sockaddr *) &servaddr, addrlen) < 0) {
        perror("connect");
        exit(EXIT_FAILURE);
    }

    return tcp_socket;
}

char *get_recieved_action(enum operations action) {
    switch (action) {
        case READY_TO_SHUTDOWN:
            return "READY_TO_SHUTDOWN";
        case SHUTDOWN_NOW:
            return "SHUTDOWN_NOW";
        case SHUTDOWN_ACK:
            return "SHUTDOWN_ACK";
    }
}

int send_message(message *msg, int socket_dest) {
    if (socket_dest != 0) {
        if (socket_dest == 1) {
            tcp_socket = p1_socket;
        } else if (socket_dest == 3) {
            tcp_socket = p3_socket;
        }
    }

    if (send(tcp_socket, msg, sizeof(message), 0) < 0) {
        perror("send");
        return -1;
    }

    switch (msg->action) {
        case READY_TO_SHUTDOWN:
            fprintf(stderr, ">%s, %u, SEND, %s\n", pid, clock_lamport, "READY_TO_SHUTDOWN");
            break;
        case SHUTDOWN_NOW:
            fprintf(stderr, ">%s, %u, SEND, %s\n", pid, clock_lamport, "SHUTDOWN_NOW");
            break;
        case SHUTDOWN_ACK:
            fprintf(stderr, ">%s, %u, SEND, %s\n", pid, clock_lamport, "SHUTDOWN_ACK");
            break;
    }
    return 0;
}

int send_action(int action, int socket_dest) {
    message *msg = malloc(sizeof(message));
    strcpy(msg->origin, pid);
    msg->action = action;

    update_clock_lamport(NULL, msg);
    send_message(msg, socket_dest);

    free(msg);
}

int waiting_response() {
    pthread_t thread_id;
    pthread_create(&thread_id, NULL, receive_messages, NULL);
    threads_not_collected[nthreads_not_collected] = thread_id;
    nthreads_not_collected++;

    return 0;
}

void *receive_messages() {
    message *msg = malloc(sizeof(message));

    if (recv(tcp_socket, msg, sizeof(message), 0) > 0) {
        update_clock_lamport(msg, NULL);
        printf(">%s, %u, RECV (%s), %s\n", pid, clock_lamport, msg->origin, get_recieved_action(msg->action));
    }

    free(msg);
    return NULL;
}

int shutdown_process() {
    for (int i = 0; i < sizeof(threads_not_collected) / sizeof(pthread_t); i++) {
        if (threads_not_collected[i] == 0) {
            break;
        }
        pthread_join(threads_not_collected[i], NULL);
    }
    return 0;
}

unsigned int get_max_clock_lamport(unsigned int a, unsigned int b) {
    return (a > b) ? a : b;
}

void update_clock_lamport(message *clock_in, message *clock_out) {
    if (clock_out != NULL) {
        clock_lamport++;
        clock_out->clock_lamport = clock_lamport;
    } else {
        clock_lamport = get_max_clock_lamport(clock_lamport, clock_in->clock_lamport) + 1;
    }
}

unsigned int get_clock_lamport() {
    return clock_lamport;
}
