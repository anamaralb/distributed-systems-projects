#include "stub.h"

#define ID_PROCESS "P1"

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: ./P1 IP PORT\n");
        return 1;
    }

    char *ip = argv[1];
    int port = atoi(argv[2]);

    // Connect to the server
    init(ip, port, ID_PROCESS);

    int status = send_action(READY_TO_SHUTDOWN, 2);

    while (get_clock_lamport() < 1) {
        usleep(500);
        continue;
    }

    waiting_response();

    while (get_clock_lamport() < 5) {
        usleep(500);
        continue;
    }

    status = send_action(SHUTDOWN_ACK, 2);
    shutdown_process();

    exit(status);
}
