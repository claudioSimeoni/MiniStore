#include <sys/socket.h> 
#include <sys/stat.h> 
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#include "net_utils.h"

char dir[MAX_DIR_LENGTH + 1]; 
int port; 

conn_t lis; 
conn_t coord;

void upload(conn_t* cli, char** tokens){
    if(tokens[3] != NULL) custom_error("The UPLOAD control message has too many arguments!");
    if(validate_remote_name(tokens[1]) == -1) custom_error("remote_file is invalid!"); 
    int sz = validate_size(tokens[2]);
    if(sz == -1) custom_error("File size is invalid!");
    
    
    char path_part[MAX_DIR_LENGTH + MAX_REMOTE_NAME_LENGTH + 7]; // leaving space for /, null terminator and .part
    char path[MAX_DIR_LENGTH + MAX_REMOTE_NAME_LENGTH + 2];
    strcpy(path_part, dir);
    strcat(path_part, "/");
    strcat(path_part, tokens[1]);

    strncpy(path, path_part, strlen(path_part));
    path[strlen(path_part)] = '\0';

    strcat(path_part, ".part");
    FILE* rf = fopen(path_part, "wb");


    char ready_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(ready_msg, sizeof(ready_msg), "READY\n");
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid READY msg!");
    if(send_all(cli, ready_msg, sizeof(ready_msg)) == -1) custom_perror("send_all");

    if(!rf) custom_error("remote_file could not be open!"); 
    if(recv_file(cli, rf, (size_t)sz) == -1){
        fprintf(stderr, "File was not received!"); 
        if(unlink(path_part) == -1) custom_error("Couldn't delete the file!");
        exit(1);
    }   

    rename(path_part, path);
}

void connection_handler(conn_t* cli){
    char ctrl_msg[MAX_CTRL_MSG + 1]; 
    if(recv_control_msg(cli, ctrl_msg) <= 0) custom_error("recv_control_msg");
 
    // tokenization 
    char* tokens[MAX_TOKENS] = {NULL};
    tokenize_control_msg(ctrl_msg, tokens, MAX_TOKENS);

    if(!tokens[0]) custom_error("Missing first argument in control message!");
    if(strcmp(tokens[0], "UPLOAD") == 0){
        upload(cli, tokens);
    }
}

void register_storage(){
    char register_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(register_msg, sizeof(register_msg), "REGISTER %d\n", port);
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid REGISTER msg!");
    if(send_all(&coord, register_msg, sizeof(register_msg)) == -1) custom_perror("send_all");

    char registered_msg[MAX_CTRL_MSG + 1]; 
    int rec = recv_control_msg(&coord, registered_msg);
    if(rec <= 0) custom_error("recv_control_msg");
}

int main(int argc, char **argv){
    if(argc != 4) custom_error("Invalid number of arguments!");
    int coord_port = validate_port(argv[1]);
    if(coord_port == -1) custom_error("Coordinator port is invalid!"); 

    // TODO: maybe check the dir
    strcpy(dir, argv[3]);
    port = validate_port(argv[2]); 
    if(port == -1) custom_error("Storage port is invalid!"); 

    lis.start = lis.end = 0; 
    lis.fd = socket(AF_INET, SOCK_STREAM, 0);
    if(listen(lis.fd, LISTEN_QUEUE_LENGTH) == -1) custom_perror("listen");

    coord.start = coord.end = 0;
    coord.fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in coord_addr = make_addr(LOCAL_HOST, coord_port);
    if(connect(coord.fd, (const struct sockaddr *)&coord_addr, sizeof(coord_addr)) == -1) custom_perror("connect");
    register_storage(); 

    while(1){
        conn_t cli;

        initialize_conn(&cli, accept(&cli, NULL, NULL));
        connection_handler(&cli);
    }
}