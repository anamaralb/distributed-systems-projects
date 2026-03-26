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


int sig_C = 0;

void handler(int sig) {
    if (sig == SIGINT) {
        fprintf(stderr, "Signal SIGINT received\n");
        sig_C = 1;
    } else if (sig == SIGTERM) {
        fprintf(stderr, "Signal SIGTERM received\n");
    }
}

int
main(int argc, char *argv[])
{
    char *id = argv[1];

    char *char_ip = argv[2];

    char *argPort = argv[3];

    int port = atoi(argPort);

    setbuf(stdout, NULL);
    
    char buffer[1024] = { 0 };

    char *msg = (char *)malloc(sizeof(char) * 1024);

    sprintf(msg,"Hello server! From client: %s\n", id);

    int tcp_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (tcp_socket < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    printf("Socket successfully created...\n");

    struct in_addr ipv4Addr;

    if (inet_pton(AF_INET, char_ip, &ipv4Addr) == 1) {
        printf("Dirección IPv4 configurada: %s\n", inet_ntoa(ipv4Addr));
    } else {
        perror("Error al configurar la dirección IPv4");
        return 1;
    }
    struct sockaddr_in servaddr;
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = ipv4Addr.s_addr;
    servaddr.sin_port = htons(port); 
    
    int addrlen = sizeof(servaddr);
    
    if(connect(tcp_socket, (struct sockaddr *) &servaddr, addrlen) < 0) {
        perror("connect");
        exit(EXIT_FAILURE);
    }

    printf("Connected to the server...\n");
    
    if (send(tcp_socket, msg, strlen(msg), 0) < 0) {
    perror("send");
    exit(EXIT_FAILURE);
    }

    memset(buffer, 0, sizeof(buffer));
    if (recv(tcp_socket, buffer, 1024, 0) < 0) {
                perror("recv");
                exit(EXIT_FAILURE);
    }
    printf(">%s\n", buffer);
            
    signal(SIGINT, handler);
    if (sig_C == 1) {
        printf("Exiting...\n");
        free(msg);
        close(tcp_socket);
        exit(EXIT_SUCCESS);
    }
    
    free(msg);
    close(tcp_socket);
    return  0;
}    
        
    

    
   
 