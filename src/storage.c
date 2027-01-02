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
int id;

conn_t lis; 
conn_t coord;

void upload(conn_t* cli, char** tokens){
    if(tokens[3] != NULL) custom_error("The UPLOAD control message has too many arguments!");
    if(validate_remote_name(tokens[1]) == -1) custom_error("remote_file is invalid!"); 
    int sz = validate_size(tokens[2]);
    if(sz == -1) custom_error("File size is invalid!");

    char path[MAX_DIR_LENGTH + MAX_REMOTE_NAME_LENGTH + 2]; // leaving space for / and null terminator
    char path_part[sizeof(path) + 5]; // leaving space for .part
    snprintf(path, sizeof(path), "%s/%s", dir, tokens[1]);
    snprintf(path_part, sizeof(path_part), "%s.part", path);
    FILE* rf = fopen(path_part, "wb");
    if(!rf) custom_error("remote_file could not be open!"); 

    char ready_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(ready_msg, sizeof(ready_msg), "READY\n");
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid READY msg!");
    if(send_all(cli, ready_msg, strlen(ready_msg)) == -1) custom_perror("send_all");

    if(recv_file(cli, rf, (size_t)sz) == -1){
        fprintf(stderr, "File was not received!"); 
        if(unlink(path_part) == -1) custom_error("Couldn't delete the .part file!");
        exit(1);
    }   

    if(fclose(rf) == EOF) custom_perror("fclose"); 
    if(rename(path_part, path) == -1) custom_perror("rename");

    char stored_msg[MAX_CTRL_MSG + 1];
    n = snprintf(stored_msg, sizeof(stored_msg), "STORED %s %s\n", tokens[1], tokens[2]);
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid STORED msg!");
    if(send_all(&coord, stored_msg, strlen(stored_msg)) == -1) custom_perror("send_all");

    char ack_msg[MAX_CTRL_MSG + 1]; 
    if(recv_control_msg(&coord, ack_msg) <= 0) custom_error("recv_control_msg");
    if(strcmp(ack_msg, "ACK\n") != 0) custom_error("Expecting ACK message!"); 

    if(send_all(cli, stored_msg, strlen(stored_msg)) == -1) custom_perror("send_all");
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
    if(send_all(&coord, register_msg, strlen(register_msg)) == -1) custom_perror("send_all");

    char registered_msg[MAX_CTRL_MSG + 1]; 
    if(recv_control_msg(&coord, registered_msg) <= 0) custom_error("recv_control_msg");
    
    // tokenization 
    char* tokens[MAX_TOKENS] = {NULL};
    tokenize_control_msg(registered_msg, tokens, MAX_TOKENS);

    if(strcmp(tokens[0], "REGISTERED") != 0) custom_error("Expecting REGISTERED message!");
    int id_check = validate_storage_id(tokens[1]);
    if(id_check == -1) custom_error("Invalid storage id received from coordinator!");
    id = id_check;
}

int main(int argc, char **argv){
    if(argc != 4) custom_error("Invalid number of arguments!");
    int coord_port = validate_port(argv[1]);
    if(coord_port == -1) custom_error("Coordinator port is invalid!"); 

    // TODO: maybe check the dir
    strcpy(dir, argv[3]);
    port = validate_port(argv[2]); 
    if(port == -1) custom_error("Storage port is invalid!"); 


    // ero qui bro
    initialize_conn(&lis, socket(AF_INET, SOCK_STREAM, 0));
    struct sockaddr_in addr = make_addr(LOCAL_HOST, port);
    if (bind(lis.fd, (struct sockaddr*)&addr, sizeof(addr)) == -1) custom_perror("bind");
    if (listen(lis.fd, LISTEN_QUEUE_LENGTH) == -1) custom_perror("listen");

    coord.start = coord.end = 0;
    coord.fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in coord_addr = make_addr(LOCAL_HOST, coord_port);
    if(connect(coord.fd, (const struct sockaddr *)&coord_addr, sizeof(coord_addr)) == -1) custom_perror("connect");
    register_storage(); 

    while(1){
        conn_t cli;

        initialize_conn(&cli, accept(lis.fd, NULL, NULL));
        connection_handler(&cli);
        close(cli.fd); 
    }
}