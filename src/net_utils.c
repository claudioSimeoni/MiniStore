#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#include "net_utils.h"

ssize_t send_all(int fd, const void* buf, size_t len){
    size_t sent = 0;
    while(sent < len){
        ssize_t n = send(fd, (const char*)buf + sent, len - sent, 0);
        if(n <= 0) return -1;
        sent += (size_t)n;
    }
    return (ssize_t)sent;
}

ssize_t recv_all(int fd, void* buf, size_t len){
    size_t rec = 0;
    while(rec < len){
        ssize_t n = recv(fd, (char*)buf + rec, len - rec, 0);
        if(n == 0) return 0;
        if(n < 0) return -1;
        rec += (size_t)n;
    }
    return (ssize_t)rec; 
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

void custom_error(const char* str){
    fprintf(stderr, str);
    exit(1); 
}

void custom_perror(const char* str){
    perror(str);
    exit(1);
}

ssize_t recv_control_msg(int fd, void* buf, size_t len){
    size_t rec = 0;
    while(rec < len){
        ssize_t n = recv(fd, (char*)buf + rec, len - rec, 0);
        size_t end = strcspn(buf, "\n");

        if(n == 0) return 0;
        if(n < 0) return -1;
        rec += (size_t)n;

        if(end < len) return rec;
    }
    return -1;
}

void tokenize_control_msg(char* buf, int end, char** tokens){
    char *patt1 = strstr(buf, " \n"), *patt2 = strstr(buf, "  "); 
    if(patt1 && patt1 < buf + end) return; 
    if(patt2 && patt2 < buf + end) return;
    if(buf[0] == ' ') return; 

    printf("%s, %d, %c\n", buf, end, buf[end]);
    buf[end] = '\0'; 
    for(int i=0; i<10; i++){
        tokens[i] = strtok(i == 0 ? buf : NULL, " "); 
        if(!tokens[i]) break;
    }
    return; 
}

int validate_remote_name(const char* rn){
    size_t len = strlen(rn);
    if(len < 1 || len > 64) return -1;
    if(strcmp(rn, ".") == 0) return -1;
    if(strstr(rn, "..") != NULL) return -1; 
    if(len > 4 && (strstr((char*)rn + len - 5, ".part") != NULL)) return -1;

    for(char* c = rn; *c; c++){
        if((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || 
           (*c >= '0' && *c <= '9') || (*c == '.') || (*c == '_') || (*c == '-')) continue;
        else return -1; 
    }
    return 0; 
}

in_port_t validate_port(const char* str){
    for(char *c = str; *c; c++){
        if((*c >= '0' && *c <= '9')) continue;
        else return 0; 
    }

    in_port_t port = atoi(str);
    if(port < 1 || port > 65535) return 0;
    return port; 
}