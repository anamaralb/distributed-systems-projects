#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/types.h>          
#include <sys/socket.h>
#include <signal.h>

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

int main(int argc, char *argv[]){

    setbuf(stdout, NULL);
    signal(SIGINT, handler);

    struct sockaddr_in servaddr;
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
    servaddr.sin_port = htons(PORT);

    int tcp_socket, new_socket;

    int addrlen = sizeof(servaddr);

    char buffer[1024] = {0};
    
    char *bufferMsg = (char *)malloc(1024);

    // Creating socket file descriptor
    if((tcp_socket = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    printf("Socket successfully created...\n");

    // Forcefully attaching socket to the port 8080
    const int enable = 1;
    if(setsockopt(tcp_socket, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int)) < 0) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }


    // Forcefully attaching socket to the port 8080
    if(bind(tcp_socket, (struct sockaddr *)&servaddr, sizeof(servaddr)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    printf("Socket successfully binded...\n");

    if(listen(tcp_socket, 5) < 0) {
        perror("listen failed");
        exit(EXIT_FAILURE);
    }

    printf("Server listening...\n");

    if((new_socket = accept(tcp_socket, (struct sockaddr *)&servaddr, (socklen_t*)&addrlen)) < 0) {
        perror("accept failed");
        exit(EXIT_FAILURE);
    }

    int recv_val = recv(new_socket, buffer, 1024, 0);
    if (recv_val == -1) {
        perror("recv failed");
        exit(EXIT_FAILURE);
    }

    if (recv_val > 0) {
        printf("+++%s", buffer);
        printf(">");

        while(fgets(bufferMsg, 1024, stdin) != NULL) {
            if(sig_C == 1) {
                printf("Closing connection\n");
                close(tcp_socket);
                free(bufferMsg);
                exit(EXIT_FAILURE);
            }

            if (send(new_socket, bufferMsg, strlen(bufferMsg), 0) < 0) {
                perror("send failed");
                exit(EXIT_FAILURE);
            }

            memset(buffer, 0, sizeof(buffer));

            if (recv(new_socket, buffer, 1024, 0) < 0) {
                perror("recv failed");
                exit(EXIT_FAILURE);
            }
            
            printf("+++%s", buffer);
            printf(">");
        }
    }

    return 0;
}