#include "stub.h"
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

typedef struct {
    char *ip;
    long port;
    enum operations action;
    int id;
} client_thread_args;

void *client_thread(void *args) {
    client_thread_args *thread_args = (client_thread_args *)args;
    char *ip = thread_args->ip;
    long port = thread_args->port;
    enum operations action = thread_args->action;
    int id = thread_args->id;

    int socket_fd = start_client(ip, port);
    if (socket_fd < 0) {
        perror("error initializing client");
        free(args);
        pthread_exit(NULL);
    }

    struct request req;
    req.action = action;
    req.id = id;

    if (send(socket_fd, &req, sizeof(struct request), 0) < 0) {
        perror("error sending request");
        close(socket_fd);
        free(args);
        pthread_exit(NULL);
    }

    receive_messages(&socket_fd);

    close(socket_fd);
    free(args);
    pthread_exit(NULL);
}

int main(int argc, char *argv[]) {
    char *ip = NULL, *endptr = NULL;
    long port = 0;
    enum operations action;
    int num_threads = 0;

    if (argc < 8) {
        printf("Usage: %s --ip IP --port PORT --mode writer/reader --threads NUM\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int opt;
    struct option long_options[] = {
        {"ip", required_argument, 0, 'i'},
        {"port", required_argument, 0, 'p'},
        {"mode", required_argument, 0, 'm'},
        {"threads", required_argument, 0, 't'},
        {0, 0, 0, 0}
    };

    while ((opt = getopt_long(argc, argv, "i:p:m:t:", long_options, NULL)) != -1) {
        switch (opt) {
            case 'i':
                ip = optarg;
                break;

            case 'p':
                port = strtol(optarg, &endptr, 10);
                if (*endptr != '\0' && *endptr != '\n') {
                    printf("Incorrect port format\n");
                    return EXIT_FAILURE;
                }
                break;

            case 'm':
                if (strcmp(optarg, "writer") == 0) {
                    action = WRITE;
                } else if (strcmp(optarg, "reader") == 0) {
                    action = READ;
                } else {
                    printf("Invalid mode %s, valid modes: writer / reader\n", optarg);
                    exit(EXIT_FAILURE);
                }
                break;

            case 't':
                num_threads = atoi(optarg);
                if (num_threads <= 0) {
                    printf("Invalid number of threads\n");
                    return EXIT_FAILURE;
                }
                break;

            default:
                printf("Usage: %s --ip IP --port PORT --mode writer/reader --threads NUM\n", argv[0]);
                exit(EXIT_FAILURE);
        }
    }

    if (ip == NULL || port == 0 || num_threads == 0) {
        printf("Usage: %s --ip IP --port PORT --mode writer/reader --threads NUM\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    pthread_t *threads = malloc(sizeof(pthread_t) * num_threads);
    if (threads == NULL) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < num_threads; i++) {
        client_thread_args *args = malloc(sizeof(client_thread_args));
        if (args == NULL) {
            perror("malloc failed");
            continue;
        }

        args->ip = ip;
        args->port = port;
        args->action = action;
        args->id = i;

        if (pthread_create(&threads[i], NULL, client_thread, args) != 0) {
            perror("error creating thread");
            free(args);
            continue;
        }
    }

    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], NULL);
    }

    free(threads);
    exit(EXIT_SUCCESS);
}
