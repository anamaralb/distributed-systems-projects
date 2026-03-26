#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <signal.h>
#include <arpa/inet.h>
#include <sys/select.h>


#define PORT 8080

int sig_C = 0;

void handler(int sig) {
    if (sig == SIGINT) {
        fprintf(stderr, "Signal SIGINT received\n");
        sig_C = 1;
    } else if (sig == SIGTERM) {
        fprintf(stderr, "Signal SIGTERM received\n");
    }
}

int main(int argc, char *argv[]) {

    setbuf(stdout, NULL);
    signal(SIGINT, handler);
    
    struct sockaddr_in servaddr;
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = inet_addr("127.0.0.1");
    servaddr.sin_port = htons(PORT);

    int addrlen = sizeof(servaddr);

    char buffer[1024] = {0};
    
    char *bufferMsg = (char *)malloc(1024);

    int tcp_socket;

     // Creating socket file descriptor
    if((tcp_socket = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    printf("Socket successfully created...\n");

    // Forcefully attaching socket to the port 8080
    if(connect(tcp_socket, (struct sockaddr *) &servaddr, addrlen) < 0) {
        perror("connection failed");
        exit(EXIT_FAILURE);
    }

    printf("Connected to the server...\n");
    printf(">");

    while(fgets(bufferMsg, 1024, stdin) != NULL) {

        if(sig_C == 1) {
            printf("Closing connection\n");
            close(tcp_socket);
            free(bufferMsg);
            break;
        }

        if(send(tcp_socket, bufferMsg, strlen(bufferMsg), 0) < 0) {
            printf("Message sent\n");
            printf(">");
        }

        fd_set readmask;
        struct timeval timeout;
        
        FD_ZERO(&readmask); // Reset la mascara
        FD_SET(tcp_socket, &readmask); // Asignamos el nuevo descriptor
        FD_SET(STDIN_FILENO, &readmask); // Entrada

        timeout.tv_sec=1; timeout.tv_usec=500000;

        if (select(tcp_socket+1, &readmask, NULL, NULL, &timeout) == -1) {
            exit(-1);
        }

        memset(buffer, 0, sizeof(buffer));

        if(FD_ISSET(tcp_socket, &readmask)) {
            if(recv(tcp_socket, buffer, 1024, 0) < 0) {
                perror("recv failed");
                exit(EXIT_FAILURE);
            }
            printf("+++%s", buffer);
        }

        printf(">");    
        
    }

    close(tcp_socket);
    return 0;
}
