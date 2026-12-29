#include <sys/socket.h> 
#include <sys/stat.h> 
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "net_utils.h"

char* dir[100]; 
int port; 
int coord_desc; 

void upload(int conn_desc, char** tokens){
    if(tokens[3] != NULL) custom_error("The UPLOAD control message has too many arguments!");
    if(validate_remote_name(tokens[1]) == -1) custom_error("remote_file is invalid!"); 
    
    char* ready_msg[513];
    int n = snprintf(ready_msg, sizeof(ready_msg), "READY\n");
    if(n < 0 || n > sizeof(ready_msg)) custom_error("Invalid READY msg!");
    if(send_all(conn_desc, ready_msg, sizeof(ready_msg)) == -1) custom_perror("send_all");

    char* tempdir[100];
    strcpy(tempdir, dir);
    strcat(tempdir, "/");
    strcat(tempdir, tokens[1]);
    FILE* rf = fopen(tempdir, "wb");

    int received = 0; 
    int tot_bytes = atoi(tokens[2]); 
    while(1){
        char* buf[4096];
        if(recv_all(conn_desc, buf, sizeof(buf)) <= 0) custom_perror("recv");
        received += 4096;
        if(received > tot_bytes) break; 
    }
}

void connection_handler(int conn_desc){
    char* ctrl_msg[512]; 
    int received = recv_control_msg(conn_desc, ctrl_msg, sizeof(ctrl_msg));
    if(received <= 0) custom_error("recv_control_msg");
 
    // tokenization 
    char* tokens[10] = {NULL};
    int ctrl_end = strcspn(ctrl_msg, "\n");
    tokenize_control_msg(ctrl_msg, ctrl_end, tokens);

    if(!tokens[0]) custom_error("Missing first argument in control message!");
    if(strcmp(tokens[0], "UPLOAD") == 0){
        upload(conn_desc, tokens);
    }
}

void register_storage(int coord_desc){
    char* register_msg[513];
    int n = snprintf(register_msg, sizeof(register_msg), "REGISTER %d\n", port);
    if(n < 0 || n > sizeof(register_msg)) custom_error("Invalid REGISTER msg!");
    if(send_all(coord_desc, register_msg, sizeof(register_msg)) == -1) custom_perror("send_all");

    char* registered_msg[512]; 
    int received = recv_control_msg(coord_desc, registered_msg, sizeof(registered_msg));
    if(received <= 0) custom_error("recv_control_msg");
}

int main(int argc, char **argv){
    if(argc != 4) custom_error("Invalid number of arguments!");
    int coord_port = validate_port(argv[1]);
    if(coord_port == -1) custom_error("Coordinator port is invalid!"); 

    // TODO: maybe check the dir
    strcpy(dir, argv[3]);
    port = validate_port(argv[2]); 
    if(port == -1) custom_error("Storage port is invalid!"); 

    int lis_desc = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in lis_addr = make_addr("127.0.0.1", port);
    if(listen(lis_desc, 10) == -1) custom_perror("listen");

    coord_desc = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in coord_addr = make_addr("127.0.0.1", coord_port);
    if(listen(coord_desc, 10) == -1) custom_perror("listen");
    connect(coord_desc, (const struct sockaddr*)&coord_addr, sizeof(coord_addr));
    register_storage(coord_desc); 

    while(1){
        int conn_desc = accept(lis_desc, NULL, NULL);
        connection_handler(conn_desc);
    }
}