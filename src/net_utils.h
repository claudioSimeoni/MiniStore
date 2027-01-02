#ifndef NET_UTILS_H
#define NET_UTILS_H

#include <sys/socket.h>
#include <netinet/in.h>

#define MAX_CTRL_MSG 512
#define MAX_FILE_SIZE 10485760
#define MAX_PORT 65535
#define MAX_TOKENS 10
#define LISTEN_QUEUE_LENGTH 10
#define BUFFER_SIZE 4096
#define MAX_REMOTE_NAME_LENGTH 64
#define MAX_LOCAL_NAME_LENGTH 64
#define MAX_DIR_LENGTH 64
#define LOCAL_HOST "127.0.0.1"
#define MAX_STORAGE_FILES 1024
#define MAX_STORAGES 10

typedef struct {
    int fd;
    char buf[BUFFER_SIZE];
    size_t start;
    size_t end;
} conn_t;

int initialize_conn(conn_t* c, int fd);

ssize_t send_all(conn_t* c, const void *buf, size_t len);

ssize_t recv_all(conn_t* c, void *buf, size_t len);

int send_file(conn_t* c, FILE* fd, size_t len);

int recv_file(conn_t* c, FILE* fd, size_t len);

ssize_t recv_ctrl_msg(conn_t* c, char* buf);

void fatal_error(const char* str);

void fatal_perror(const char* str);

int custom_error(const char* str);

int custom_perror(const char* str);

struct sockaddr_in make_addr(const char* ip, in_port_t port);

int tokenize_control_msg(char* buf, char** tokens, size_t tokens_size);

int validate_remote_name(const char* rn);

int validate_port(const char* str);

int validate_size(const char* str);

int validate_storage_id(const char* str);

#endif