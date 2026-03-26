#include "stub.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>

int main(int argc, char *argv[]) {
    long port;
    enum mode priority = 0;
    char *endptr = NULL;

    if (argc != 5) {
        printf("Usage: %s --port PORT --priority writer/reader\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int opt;
    struct option long_options[] = {
        {"port", required_argument, 0, 'p'},
        {"priority", required_argument, 0, 'r'},
        {0, 0, 0, 0}
    };

    while ((opt = getopt_long(argc, argv, "p:r:", long_options, NULL)) != -1) {
        switch (opt) {
            case 'p':
                port = strtol(optarg, &endptr, 10);
                if (*endptr != '\0' && *endptr != '\n') {
                    printf("Incorrect port format\n");
                    return EXIT_FAILURE;
                }
                break;

            case 'r':
                if (strcmp(optarg, "writer") == 0) {
                    priority = WRITER;
                } else if (strcmp(optarg, "reader") == 0) {
                    priority = READER;
                } else {
                    printf("Invalid priority %s, valid priorities: writer / reader\n", optarg);
                    exit(EXIT_FAILURE);
                }
                break;

            default:
                printf("Usage: %s --port PORT --priority writer/reader\n", argv[0]);
                exit(EXIT_FAILURE);
        }
    }

    start_server(port, priority);

    return EXIT_SUCCESS;
}
