#include <stdlib.h>
#include <stdio.h>
#include <sys/select.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>    
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <time.h>
#include <math.h>
#include <semaphore.h>
#include "stub.h"

#define MAX_CLIENTS        600
#define MAX_CONNECTIONS    1000
#define NANO_MICRO         1000
#define SECS_NANO          1000000000
#define SECS_MILI          1000
#define OUTPUT_FILE_NAME   "server_output.txt"

int tcp_socket;
int finish = 0;
int sig_c = 0;
int counter = 0;
int pos = 0;
int pos_occupation[MAX_CLIENTS];

int writers_waiting = 0;
int writers_active = 0;
int readers_active = 0;

int nthreads_not_collected = 0;
pthread_t threads_not_collected[MAX_CLIENTS];

pthread_mutex_t rw_mutex;
pthread_mutex_t count_mutex;
pthread_cond_t cond_writers;
pthread_cond_t cond_readers;

sem_t sem;

void handler(int sig) {
    if (sig == SIGINT) {
        fprintf(stderr, "Signal SIGINT received\n");
        sig_c = 1;
    } else if (sig == SIGTERM) {
        fprintf(stderr, "Signal SIGTERM received\n");
    }
}

int start_server(long port, enum mode priority) {
    setbuf(stdout, NULL);

    pthread_mutex_init(&rw_mutex, NULL);
    pthread_mutex_init(&count_mutex, NULL);
    pthread_cond_init(&cond_writers, NULL);
    pthread_cond_init(&cond_readers, NULL);

    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(port);

    int addr_len = sizeof(server_addr);

    tcp_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (tcp_socket == -1) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    printf("Socket successfully created...\n");

    int enable = 1;
    if (setsockopt(tcp_socket, SOL_SOCKET, SO_REUSEADDR,
                   &enable, sizeof(int)) < 0) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }

    if (bind(tcp_socket, (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    printf("Socket successfully binded...\n");

    if (listen(tcp_socket, MAX_CONNECTIONS) < 0) {
        perror("listen failed");
        exit(EXIT_FAILURE);
    }

    printf("Server listening...\n");

    pthread_t accept_thread;
    ThreadArgs *accept_args = malloc(sizeof(ThreadArgs));
    if (accept_args == NULL) {
        fprintf(stderr, "Memory allocation for thread args failed\n");
        exit(EXIT_FAILURE);
    }

    accept_args->servaddr = &server_addr;
    accept_args->addrlen = &addr_len;
    accept_args->priority = priority;

    if (pthread_create(&accept_thread, NULL,
                       (void *)accept_clients, (void *)accept_args) != 0) {
        perror("pthread_create failed");
        exit(EXIT_FAILURE);
    }

    FILE *output_file = fopen(OUTPUT_FILE_NAME, "r");
    if (output_file == NULL) {
        output_file = fopen(OUTPUT_FILE_NAME, "w");
        if (output_file == NULL) {
            perror("Cannot create output file");
            exit(EXIT_FAILURE);
        }

        fprintf(output_file, "0");
        counter = 0;
    } else {
        if (fscanf(output_file, "%d", &counter) != 1) {
            counter = 0;
        }
    }

    fclose(output_file);

    pthread_join(accept_thread, NULL);

    return 0;
}

int get_free_position() {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (pos_occupation[i] == 0) {
            pos_occupation[i] = 1;
            return i;
        }
    }
    return -1;
}

void *accept_clients(void *args) {
    pthread_t threads_id[MAX_CLIENTS];
    ThreadArgs *accept_args = (ThreadArgs *)args;
    struct sockaddr_in *server_addr = accept_args->servaddr;
    int *addr_len = accept_args->addrlen;
    enum mode priority = accept_args->priority;

    if (sem_init(&sem, 0, MAX_CLIENTS) < 0) {
        perror("sem_init");
        exit(EXIT_FAILURE);
    }

    signal(SIGINT, handler);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        pos_occupation[i] = 0;
    }

    while (!finish && !sig_c) {
        int current_client_fd = accept(tcp_socket, (struct sockaddr *)server_addr,
                               (socklen_t *)addr_len);
        if (current_client_fd < 0) {
            if (sig_c) {
                break;
            }
            perror("accept");
            continue;
        }

        sem_wait(&sem);

        server_info *current_client_info = (server_info *)malloc(sizeof(server_info));
        if (current_client_info == NULL) {
            perror("malloc");
            close(current_client_fd);
            sem_post(&sem);
            continue;
        }

        current_client_info->fd = current_client_fd;
        current_client_info->position = get_free_position();
        current_client_info->priority = priority;

        if (current_client_info->position == -1) {
            close(current_client_fd);
            free(current_client_info);
            sem_post(&sem);
            continue;
        }

        pthread_create(&threads_id[current_client_info->position],
                       NULL, recv_server, current_client_info);
    }

    free(accept_args);
    return NULL;
}

int write_counter_to_file() {
    FILE *output_file = fopen(OUTPUT_FILE_NAME, "w");
    if (output_file == NULL) {
        perror("fopen");
        return -1;
    }

    counter++;

    if (fprintf(output_file, "%d", counter) < 0) {
        perror("fprintf");
        fclose(output_file);
        return -1;
    }

    fclose(output_file);
    return 0;
}

void *recv_server(void *args) {
    server_info *current_client_info = (server_info *)args;
    int current_client_fd = current_client_info->fd;
    int current_client_position = current_client_info->position;
    enum mode priority = current_client_info->priority;

    struct timespec start_time, end_time, time_stamp;
    long latency_time = 0;

    int sleep_duration_ms = rand() % (150 - 75 + 1) + 75;

    struct request *msg = malloc(sizeof(struct request));
    if (recv(current_client_fd, msg, sizeof(struct request), 0) <= 0) {
        perror("recv");
        close(current_client_fd);
        pos_occupation[current_client_position] = 0;
        sem_post(&sem);
        free(current_client_info);
        free(msg);
        pthread_exit(NULL);
    }

    struct response res;
    res.action = msg->action;

    if (msg->action == WRITE) {
        clock_gettime(CLOCK_MONOTONIC, &start_time);

        pthread_mutex_lock(&count_mutex);
        writers_waiting++;
        pthread_mutex_unlock(&count_mutex);

        pthread_mutex_lock(&rw_mutex);

        if (priority == WRITER) {
            while (readers_active > 0) {
                pthread_cond_wait(&cond_writers, &rw_mutex);
            }
        } else {
            while (readers_active > 0 || writers_active > 0) {
                pthread_cond_wait(&cond_writers, &rw_mutex);
            }
        }

        pthread_mutex_lock(&count_mutex);
        writers_waiting--;
        writers_active = 1;
        pthread_mutex_unlock(&count_mutex);

        clock_gettime(CLOCK_MONOTONIC, &end_time);
        latency_time = (end_time.tv_sec - start_time.tv_sec) * SECS_NANO +
                       (end_time.tv_nsec - start_time.tv_nsec);

        clock_gettime(CLOCK_MONOTONIC, &time_stamp);

        if (write_counter_to_file() < 0) {
            pthread_mutex_lock(&count_mutex);
            writers_active = 0;
            pthread_mutex_unlock(&count_mutex);
            pthread_mutex_unlock(&rw_mutex);

            close(current_client_fd);
            pos_occupation[current_client_position] = 0;
            sem_post(&sem);
            free(current_client_info);
            free(msg);
            pthread_exit(NULL);
        }

        printf("[%ld.%06ld][WRITER #%d] updated counter to %d\n",
               time_stamp.tv_sec, time_stamp.tv_nsec / NANO_MICRO, msg->id, counter);

        usleep(sleep_duration_ms * SECS_MILI);

        res.counter = counter;

        pthread_mutex_lock(&count_mutex);
        writers_active = 0;
        pthread_mutex_unlock(&count_mutex);

        if (priority == WRITER) {
            if (writers_waiting > 0) {
                pthread_cond_signal(&cond_writers);
            } else {
                pthread_cond_broadcast(&cond_readers);
            }
        } else {
            if (readers_active == 0) {
                pthread_cond_broadcast(&cond_readers);
            }
            if (readers_active == 0 && writers_waiting > 0) {
                pthread_cond_signal(&cond_writers);
            }
        }

        pthread_mutex_unlock(&rw_mutex);

    } else if (msg->action == READ) {
        clock_gettime(CLOCK_MONOTONIC, &start_time);

        pthread_mutex_lock(&rw_mutex);

        if (priority == WRITER) {
            while (writers_active > 0 || writers_waiting > 0) {
                pthread_cond_wait(&cond_readers, &rw_mutex);
            }
        } else {
            while (writers_active > 0) {
                pthread_cond_wait(&cond_readers, &rw_mutex);
            }
        }

        pthread_mutex_lock(&count_mutex);
        readers_active++;
        pthread_mutex_unlock(&count_mutex);

        clock_gettime(CLOCK_MONOTONIC, &end_time);
        latency_time = (end_time.tv_sec - start_time.tv_sec) * SECS_NANO +
                       (end_time.tv_nsec - start_time.tv_nsec);

        pthread_mutex_unlock(&rw_mutex);

        clock_gettime(CLOCK_MONOTONIC, &time_stamp);

        printf("[%ld.%06ld][READER #%d] read counter with value %d\n",
               time_stamp.tv_sec, time_stamp.tv_nsec / NANO_MICRO, msg->id, counter);

        usleep(sleep_duration_ms * SECS_MILI);

        res.counter = counter;

        pthread_mutex_lock(&rw_mutex);
        pthread_mutex_lock(&count_mutex);
        readers_active--;
        int remaining_readers = readers_active;
        pthread_mutex_unlock(&count_mutex);

        if (remaining_readers == 0 && writers_waiting > 0) {
            pthread_cond_signal(&cond_writers);
        }

        pthread_mutex_unlock(&rw_mutex);
    }

    res.latency_time = latency_time;

    if (send(current_client_fd, &res, sizeof(struct response), 0) < 0) {
        fprintf(stderr, "Error sending response to client %d\n", current_client_fd);
    }

    close(current_client_fd);
    pos_occupation[current_client_position] = 0;
    sem_post(&sem);
    free(current_client_info);
    free(msg);
    pthread_exit(NULL);
}

int start_client(char *ip, long port) {
    int socket_fd;

    socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        perror("Error creating socket");
        exit(EXIT_FAILURE);
    }

    struct in_addr ipv4_addr;
    if (inet_pton(AF_INET, ip, &ipv4_addr) != 1) {
        perror("Error configuring IPv4 address");
        close(socket_fd);
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = ipv4_addr.s_addr;
    server_addr.sin_port = htons(port);

    if (connect(socket_fd, (struct sockaddr *)&server_addr,
                sizeof(server_addr)) < 0) {
        perror("connect");
        close(socket_fd);
        exit(EXIT_FAILURE);
    }

    return socket_fd;
}

void *receive_messages(void *args) {
    ClientReceiveArgs *recv_args = (ClientReceiveArgs *)args;
    int socket_fd = recv_args->socket_fd;
    int client_id = recv_args->client_id;

    struct response *msg = malloc(sizeof(struct response));
    if (msg == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        return NULL;
    }

    if (recv(socket_fd, msg, sizeof(struct response), 0) <= 0) {
        perror("recv");
        close(socket_fd);
        free(msg);
        return NULL;
    }

    const char *mode = (msg->action == WRITE) ? "Writer" : "Reader";

    printf("[Client #%d] %s, counter=%d, latency=%ld ns\n",
           client_id, mode, msg->counter, msg->latency_time);

    free(msg);
    return NULL;
}
