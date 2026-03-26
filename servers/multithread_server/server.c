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
#include <errno.h>
#include <pthread.h>

int sigC = 0;
int threathNum = 0;

void handler(int sig){
    if (sig == SIGINT){
        fprintf(stderr, "Signal SIGINT received\n");
        sigC = 1;

    } else if (sig == SIGTERM){
        fprintf(stderr, "Signal SIGTERM received\n");
    }
}

typedef struct {
    int newSocket;
} ThreadArgs;

void *hundleClients(void *args){
    ThreadArgs *threadArgs = (ThreadArgs *)args;
    int newSocket = threadArgs->newSocket;
    char buffer[1024] = {0};

    memset(buffer, 0, sizeof(buffer));

    if (recv(newSocket, buffer, 1024, 0) < 0){
        perror("recv failed");
        free(threadArgs);
        exit(EXIT_FAILURE);
    }

    printf(">%s", buffer);

    srand(time(NULL));

    // Random number between 0.5 and 2
    double randomDouble = (double)rand() / RAND_MAX;
    double numeroAleatorio = 0.5 + randomDouble * (2.0 - 0.5);

	sleep(numeroAleatorio);
	if (send(newSocket, "Hello client!", strlen("Hello client!"), 0) < 0) {
		perror("send");
	}

	close(newSocket);
	free(threadArgs);
	return NULL;    
}

int main(int argc, char *argv[]){
    char *argPort = argv[1];
    int port = atoi(argPort);

    printf("Server port: %d\n", port);

    setbuf(stdout, NULL);
    signal(SIGINT, handler);

    struct sockaddr_in servaddr;

	servaddr.sin_family = AF_INET;
	servaddr.sin_addr.s_addr = htonl(INADDR_ANY); 
	servaddr.sin_port = htons(port);

    int tcp_socket;
    int addrlen = sizeof(servaddr);

    // Creating socket file descriptor
    if((tcp_socket = socket(AF_INET, SOCK_STREAM, 0)) == 0){
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    printf("Socket successfully created...\n");

    // Forcefully attaching socket to the port 8080
    const int enable = 1;
    if(setsockopt(tcp_socket, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int)) < 0){
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }


    // Forcefully attaching socket to the port 8080
    if(bind(tcp_socket, (struct sockaddr *)&servaddr, sizeof(servaddr)) < 0){
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    printf("Socket successfully binded...\n");

    if(listen(tcp_socket, 1024) < 0){
        perror("listen failed");
        exit(EXIT_FAILURE);
    }

    printf("Server listening...\n");
    pthread_t threads[1024];

    while(!sigC){
        int *new_socket;

        // Accept the data packet from client and verification for only 100 clients at a time
        if (threathNum < 100){
            new_socket = malloc(sizeof(int));

            if((*new_socket = accept(tcp_socket, (struct sockaddr *)&servaddr, (socklen_t*)&addrlen)) < 0){
                perror("accept");
                free(new_socket);
                exit(EXIT_FAILURE);
            }
            
            ThreadArgs *threadArgs = (ThreadArgs *)malloc(sizeof(ThreadArgs));
            threadArgs->newSocket = *new_socket;

            // Creating client thread
            if (pthread_create(&threads[threathNum], NULL, &hundleClients, (void *)threadArgs) != 0){
                perror("pthread_create");
                free(threadArgs);
                free(new_socket);
            } else {
                threathNum++;
            }

        } else {
            fprintf(stderr, "Max number of clients reached\n");

            // Join threads
            for (int i = 0; i < threathNum; i++){
                printf("Joining thread %d\n", i);
                if (pthread_join(threads[i], NULL) != 0){
                    perror("pthread_join");
                    continue;
                }
            }

            threathNum = 0;
            continue;
        }

        free(new_socket);
    }

    printf("Closing connection\n");

    // Join threads
    for(int i = 0; i < threathNum; i++){
        if (pthread_join(threads[i], NULL) != 0){
            perror("pthread_join");
            return -1;
        }
    }

    close(tcp_socket);
    printf("Connection closed\n");
    exit(EXIT_SUCCESS);
    return 0;
}