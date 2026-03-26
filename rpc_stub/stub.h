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

enum operations {
    READY_TO_SHUTDOWN = 0,
    SHUTDOWN_NOW,
    SHUTDOWN_ACK
};

struct message {
    char origin[20];
    enum operations action;
    unsigned int clock_lamport;
}; 

typedef struct message message;

struct ThreadArgs {
    struct sockaddr_in * servaddr;
    int * addrlen;
};

typedef struct ThreadArgs ThreadArgs;

unsigned int get_clock_lamport();

int init(char *ip, long port, const char *id_process);
void * recv_server();
void * accept_clients(void *args);
int start_client(char *ip, int port);
int start_server(int port);
char * get_recieved_action(enum operations action);
int send_message(message *msg, int socket_dest);
int send_action(int action, int socket_dest);
int waiting_response();
void * receive_messages();
int shutdown_process();
unsigned int get_max_clock_lamport(unsigned int a, unsigned int b);
void update_clock_lamport(message* clock_lamport, message* msg_clock_lamport);
