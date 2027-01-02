#include <sys/socket.h> 
#include <sys/stat.h> 
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#include "net_utils.h"

conn_t lis; 

typedef struct{
    char remote_name[MAX_REMOTE_NAME_LENGTH];
    int sz;
} stored_file;

typedef struct{
    int storage_id;
    in_port_t storage_port;
    int active;
    int next_file;
    stored_file files[MAX_STORAGE_FILES];
} storage;

storage strg_list[MAX_STORAGES];
int next_id = 0;

void register_storage(conn_t* strg, char** tokens){
    if(tokens[2] != NULL) custom_error("The REGISTER control message has too many arguments!");
    int strg_port = validate_port(tokens[1]);
    if(strg_port == -1) custom_error("Storage port is invalid!"); 

    // check maximum number of storages

    strg_list[next_id].storage_id = next_id;
    strg_list[next_id].storage_port = strg_port;
    strg_list[next_id].next_file = 0; 
    strg_list[next_id].active = 1;
    
    char registered_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(registered_msg, sizeof(registered_msg), "REGISTERED %d\n", next_id);
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid REGISTERED msg!");
    if(send_all(strg, registered_msg, strlen(registered_msg)) == -1) custom_error("send_all");
    next_id++;
}

void ack(conn_t* cli, char* stored_msg, int st_id){
    // tokenization
    char* tokens[MAX_TOKENS] = {NULL};
    tokenize_control_msg(stored_msg, tokens, MAX_TOKENS);

    if(tokens[3] != NULL) custom_error("The STORED control message has too many arguments!"); // Are these checks necessary? 
    if(validate_remote_name(tokens[2]) == -1) custom_error("remote_file is invalid!"); 
    int sz = validate_size(tokens[2]);
    if(sz == -1) custom_error("File size is invalid!");

    strcpy(strg_list[st_id].files[strg_list[st_id].next_file].remote_name, tokens[1]);
    strg_list[st_id].files[strg_list[st_id].next_file].sz = sz;
    strg_list[st_id].next_file++; 
    
    char ack_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(ack_msg, sizeof(ack_msg), "ACK\n");
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid ACK msg!");
    if(send_all(cli, ack_msg, strlen(ack_msg)) == -1) custom_perror("send_all");
}

void store(conn_t* cli, char** tokens){
    if(tokens[3] != NULL) custom_error("The PUT control message has too many arguments!");
    if(validate_remote_name(tokens[1]) == -1) custom_error("remote_file is invalid!"); 
    if(validate_size(tokens[2]) == -1) custom_error("File size is invalid!");

    for(int i=0; i<next_id; i++){
        if(strg_list[i].active){
            char store_msg[MAX_FILE_SIZE + 1];
            int n = snprintf(store_msg, sizeof(store_msg), "STORE %d 127.0.0.1 %d\n", strg_list[i].storage_id, strg_list[i].storage_port);
            if(n < 0 || n > MAX_FILE_SIZE) custom_error("Invalid STORE msg!");
            if(send_all(cli, store_msg, strlen(store_msg)) == -1) custom_perror("send_all");

            char stored_msg[MAX_FILE_SIZE + 1]; 
            if(recv_control_msg(cli, stored_msg) <= 0) custom_error("recv_control_msg");
        
            ack(cli, stored_msg, i);
            return; 
        }
    }

    exit(1);
}

void* connection_handler(void* arg){
    conn_t* cli = (conn_t*)arg;
    int client = -1; 

    while(1){
        if(client == 1){
            close(cli->fd);
            break;
        }

        // recv control message
        char ctrl_msg[MAX_FILE_SIZE + 1]; 
        if(recv_control_msg(cli, ctrl_msg) <= 0) custom_error("recv_control_msg");

        // tokenization
        char* tokens[10] = {NULL};
        tokenize_control_msg(ctrl_msg, tokens, 10);

        if(!tokens[0]) custom_error("Missing first argument in control message!");
        if(strcmp(tokens[0], "REGISTER") == 0){
            client = 0;
            register_storage(cli, tokens);
        }
        else if(strcmp(tokens[0], "PUT") == 0 && client == -1){
            client = 1;
            store(cli, tokens);
        }
    }
}

int main(int argc, char **argv){
    if(argc != 2) custom_error("Invalid number of arguments!");
    int coord_port = validate_port(argv[1]);
    if(coord_port == -1) custom_error("Coordinator port is invalid!"); 

    initialize_conn(&lis, socket(AF_INET, SOCK_STREAM, 0));
    struct sockaddr_in addr = make_addr(LOCAL_HOST, coord_port);
    if (bind(lis.fd, (struct sockaddr*)&addr, sizeof(addr)) == -1) custom_perror("bind");
    if (listen(lis.fd, LISTEN_QUEUE_LENGTH) == -1) custom_perror("listen");

    while(1){
        conn_t* cli = malloc(sizeof(*cli));
        initialize_conn(cli, accept(lis.fd, NULL, NULL));

        pthread_t tid;
        int err = pthread_create(&tid, NULL, connection_handler, cli); 
        if(err != 0){
            free(cli);
            close(cli->fd);
        }
        else{
            pthread_detach(tid); 
        }
    }
}