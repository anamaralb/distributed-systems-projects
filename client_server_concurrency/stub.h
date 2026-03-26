#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>

enum operations {
    WRITE = 0,
    READ
};

enum mode {
    WRITER = 0,
    READER
};

struct request {
    enum operations action;
    unsigned int id;
};

struct response {
    enum operations action;
    unsigned int counter;
    long latency_time;
};

typedef struct {
    struct sockaddr_in *servaddr;
    int *addrlen;
    enum mode priority;
} ThreadArgs;

typedef struct {
    int fd;
    int position;
    enum mode priority;
} server_info;

typedef struct {
    int socket_fd;
    int client_id;
} ClientReceiveArgs;

void handler(int sig);
int start_server(long port, enum mode priority);
void *accept_clients(void *args);
void *recv_server(void *args);
int write_counter_to_file();
int get_free_position();

int start_client(char *ip, long port);
void *receive_messages(void *args);

extern int finish;
extern pthread_mutex_t rw_mutex;
extern pthread_mutex_t count_mutex;
extern pthread_cond_t cond_writers;
extern pthread_cond_t cond_readers;