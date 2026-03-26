#include "stub.h"

#define ID_PROCESS "P2"

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: ./P2 IP PORT\n");
        return 1;
    }

    char *ip = argv[1];
    int port = atoi(argv[2]);

    // Connect to the server
    init(ip, port, ID_PROCESS);

    while (get_clock_lamport() < 3) {
        usleep(500);
        continue;
    }

    send_action(SHUTDOWN_NOW, 1);

    while (get_clock_lamport() < 7) {
        usleep(500);
        continue;
    }

    send_action(SHUTDOWN_NOW, 3);

    while (get_clock_lamport() < 11) {
        usleep(500);
        continue;
    }

    printf("Los clientes fueron correctamente apagados en t(lamport) = %d\n", get_clock_lamport());
    shutdown_process();

    return 0;
}
