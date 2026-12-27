#ifndef NET_UTILS_H
#define NET_UTILS_H

#include <sys/socket.h>
#include <netinet/in.h>

ssize_t send_all(int fd, const void *buf, size_t len);

ssize_t recv_all(int fd, void *buf, size_t len);

void custom_error(const char* str);

void custom_perror(const char* str);

struct sockaddr_in make_addr(const char* ip, in_port_t port);

ssize_t recv_control_msg(int fd, void* buf, size_t len);

void tokenize_control_msg(char* buf, int end, char** tokens);

int validate_remote_name(const char* rn);

in_port_t validate_port(const char* str);

#endif