#ifndef NET_UTILS_H
#define NET_UTILS_H

#include <sys/socket.h>
#include <netinet/in.h>

#define MAX_CTRL_MSG 512

typedef struct {
    int fd;
    char buf[4096];
    size_t start;
    size_t end;
} conn_t;

ssize_t send_all(conn_t* c, const void *buf, size_t len);

ssize_t recv_all(conn_t* c, void *buf, size_t len);

ssize_t recv_control_msg(conn_t* c, char* buf);

void custom_error(const char* str);

void custom_perror(const char* str);

struct sockaddr_in make_addr(const char* ip, in_port_t port);

int tokenize_control_msg(char* buf, char** tokens, size_t tokens_size);

int validate_remote_name(const char* rn);

int validate_port(const char* str);

#endif