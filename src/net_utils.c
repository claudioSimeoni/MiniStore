#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#include "net_utils.h"

int initialize_conn(conn_t* c, int fd){
    c->start = c->end = 0;
    c->fd = fd;
    return fd; 
}

size_t min(size_t a, size_t b) {
    return a < b ? a : b;
}

ssize_t send_all(conn_t* c, const void* buf, size_t len){
    size_t sent = 0;
    while(sent < len){
        ssize_t n = send(c->fd, (const char*)buf + sent, len - sent, 0);
        if(n <= 0) return -1;
        sent += (size_t)n;
    }
    return (ssize_t)sent;
}

ssize_t recv_all(conn_t* c, void* buf, size_t len){
    memmove(c->buf, c->buf + c->start, c->end - c->start);
    c->end -= c->start;
    c->start = 0; 

    while(c->end < len){
        ssize_t n = recv(c->fd, (char*)c->buf + c->end, len - (c->end - c->start), 0);
        if(n == 0) return 0;
        if(n < 0) return -1;
        c->end += (size_t)n;
    }

    memcpy(buf, c->buf, len);
    c->start += len; 
    return (ssize_t)len; 
}

int send_file(conn_t* c, FILE* fd, size_t len){
    char buf[BUFFER_SIZE];

    while(len > 0){
        size_t to_read = len < BUFFER_SIZE ? len : BUFFER_SIZE;
        if(fread(buf, 1, to_read, fd) != to_read) return -1;
        if(send_all(c, buf, to_read) != (ssize_t)to_read) return -1; 

        len -= to_read; 
    }

    return 0;
}

int recv_file(conn_t* c, FILE* fd, size_t len){
    char buf[BUFFER_SIZE];

    while(len > 0){
        size_t to_write = len < BUFFER_SIZE ? len : BUFFER_SIZE;
        if(recv_all(c, buf, to_write) != (ssize_t)to_write) return -1; 
        if(fwrite(buf, 1, to_write, fd) != to_write) return -1;

        len -= to_write; 
    }

    return 0;
}

ssize_t recv_ctrl_msg(conn_t* c, char* buf){
    memmove(c->buf, c->buf + c->start, c->end - c->start);
    c->end -= c->start;
    c->start = 0; 
    
    while(1){
        char* first_occ = memchr(c->buf + c->start, '\n', min(MAX_CTRL_MSG, c->end - c->start));
        if(first_occ != NULL){
            size_t len = first_occ - (c->buf + c->start) + 1;
            memcpy(buf, c->buf + c->start, len);
            buf[len] = '\0';
            c->start += len;
            return len; 
        }

        if(c->end - c->start >= MAX_CTRL_MSG) return -1;

        ssize_t n = recv(c->fd, (char*)c->buf + c->end, MAX_CTRL_MSG - (c->end - c->start), 0);
        if(n <= 0) return -1;
        c->end += (size_t)n;
    }
}

struct sockaddr_in make_addr(const char* ip, in_port_t port){
    struct sockaddr_in sa = {0};
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    if(inet_pton(AF_INET, ip, &sa.sin_addr) != 1){
        perror("make_addr");
        exit(1);
    }
    return sa;
}

void fatal_error(const char* str){
    fprintf(stderr, "%s\n", str);
    exit(1); 
}

void fatal_perror(const char* str){
    perror(str);
    exit(1);
}

int custom_error(const char* str){
    fprintf(stderr, "%s\n", str);
    return -1; 
}

int custom_perror(const char* str){
    perror(str);
    return -1; 
}

// returns the index of the '\n' before substituting it with a '\0' and -1 on error
int tokenize_control_msg(char* buf, char** tokens, size_t tokens_size){
    int end = strcspn(buf, "\n");
    char *patt1 = strstr(buf, " \n"), *patt2 = strstr(buf, "  "); 
    if(patt1 && patt1 < buf + end) return -1; 
    if(patt2 && patt2 < buf + end) return -1;
    if(buf[0] == ' ') return -1; 

    buf[end] = '\0'; 
    for(int i=0; i<tokens_size; i++){
        tokens[i] = strtok(i == 0 ? buf : NULL, " "); 
        if(!tokens[i]) break;
    }
    return end; 
}

int validate_remote_name(const char* rn){
    size_t len = strlen(rn);
    if(len < 1 || len > 64) return -1;
    if(strcmp(rn, ".") == 0) return -1;
    if(strstr(rn, "..") != NULL) return -1; 
    if(len > 4 && (strstr(rn + len - 5, ".part") != NULL)) return -1;

    for(char* c = rn; *c; c++){
        if((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || 
           (*c >= '0' && *c <= '9') || (*c == '.') || (*c == '_') || (*c == '-')) continue;
        else return -1; 
    }
    return 0; 
}

int validate_port(const char* str){
    for(char *c = str; *c; c++){
        if((*c >= '0' && *c <= '9')) continue;
        else return -1; 
    }
    int port = atoi(str);
    if(port < 1 || port > 65535) return -1;
    return port;
}

int validate_size(const char* str){
    for(char *c = str; *c; c++){
        if((*c >= '0' && *c <= '9')) continue;
        else return -1; 
    }
    int sz = atoi(str);
    if(sz < 0 || sz > MAX_FILE_SIZE) return -1;
    return sz; 
}

int validate_storage_id(const char* str){
    for(char *c = str; *c; c++){
        if((*c >= '0' && *c <= '9')) continue;
        else return -1; 
    }
    int sz = atoi(str);
    if(sz < 0 || sz >= MAX_STORAGES) return -1;
    return sz; 
}