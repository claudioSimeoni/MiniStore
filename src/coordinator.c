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
    char remote_name[MAX_REMOTE_NAME_LENGTH + 1];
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
int next_idx = 0;

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

int register_storage(conn_t* strg, char** tokens){
    if(tokens[2] != NULL) return custom_error("register_storage: REGISTER has too many arguments");
    int strg_port = validate_port(tokens[1]);
    if(strg_port == -1) return custom_error("register_storage: invalid storage port"); 
    
    pthread_mutex_lock(&lock);

    if(next_idx >= MAX_STORAGES) return custom_error("register_storage: maximum number of storages");
    int idx = next_idx++;

    strg_list[idx].storage_id = idx + 1;
    strg_list[idx].storage_port = strg_port;
    strg_list[idx].next_file = 0; 
    strg_list[idx].active = 1;

    pthread_mutex_unlock(&lock);
    
    char registered_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(registered_msg, sizeof(registered_msg), "REGISTERED %d\n", idx + 1);
    if(n < 0 || n > MAX_CTRL_MSG) return custom_error("register_storage: invalid REGISTERED message");
    if(send_all(strg, registered_msg, strlen(registered_msg)) == -1) return custom_error("register_storage: send_all");

    return idx; 
}

int ack(conn_t* strg, char** tokens, int idx){
    if(tokens[3] != NULL) return custom_error("ack: STORED has too many arguments"); // Are these checks necessary? 
    if(validate_remote_name(tokens[1]) == -1) return custom_error("ack: invalid remote file"); 
    int sz = validate_size(tokens[2]);
    if(sz == -1) return custom_error("ack: invalid file size");

    pthread_mutex_lock(&lock);

    if(strg_list[idx].next_file >= MAX_STORAGE_FILES) return custom_error("ack: maximum number of files");
    int fidx = strg_list[idx].next_file++;
    strcpy(strg_list[idx].files[fidx].remote_name, tokens[1]);
    strg_list[idx].files[fidx].sz = sz;

    pthread_mutex_unlock(&lock);

    if(send_all(strg, "ACK\n", strlen("ACK\n")) == -1) return custom_error("ack: send_all");
    return 0; 
}

int store(conn_t* cli, char** tokens){
    if(tokens[3] != NULL) return custom_error("store: PUT has too many arguments");
    if(validate_remote_name(tokens[1]) == -1) return custom_error("store: invalid remote file"); 
    if(validate_size(tokens[2]) == -1) return custom_error("store: invalid file size");

    int id = -1, port = -1; 

    pthread_mutex_lock(&lock);
    for(int i=0; i<next_idx; i++){
        if(strg_list[i].active){
            id = strg_list[i].storage_id;
            port = strg_list[i].storage_port;

            break; 
        }
    }
    pthread_mutex_unlock(&lock);

    if(id == -1) return custom_error("store: no storage available");

    char store_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(store_msg, sizeof(store_msg), "STORE %d %s %d\n", id, LOCAL_HOST, port);
    if(n < 0 || n > MAX_CTRL_MSG) return custom_error("store: invalid STORE message");
    if(send_all(cli, store_msg, strlen(store_msg)) == -1) custom_error("store: send_all");  
    return 0; 
}

// TODO: store storage index in order to remove it from active ones once the connection is closed 
void* connection_handler(void* arg){
    conn_t* cli = (conn_t*)arg;
    int storage_idx = -1; 

    while(1){
        // recv control message
        char ctrl_msg[MAX_CTRL_MSG + 1]; 
        if(recv_ctrl_msg(cli, ctrl_msg) <= 0){
            fprintf(stderr, "connection handler: recv_ctrl_msg\n");
            break;
        } 

        // tokenization
        char* tokens[MAX_TOKENS] = {NULL};
        tokenize_control_msg(ctrl_msg, tokens, MAX_TOKENS);
        if(!tokens[0]){
            fprintf(stderr, "connection handler: first token is null\n");
            break;
        }

        if(strcmp(tokens[0], "REGISTER") == 0 && storage_idx == -1){
            storage_idx = register_storage(cli, tokens);
        }
        else if(strcmp(tokens[0], "PUT") == 0 && storage_idx == -1){
            store(cli, tokens);
            break; 
        }
        else if(strcmp(tokens[0], "STORED") == 0 && storage_idx >= 0){
            ack(cli, tokens, storage_idx);
        }
        else{
            fprintf(stderr, "connection handler: invalid control message\n");
            break;
        }
    }

    if(storage_idx >= 0){
        pthread_mutex_lock(&lock);
        strg_list[storage_idx].active = 0;
        pthread_mutex_unlock(&lock);
    }

    close(cli->fd);
    free(cli);
}

int main(int argc, char **argv){
    if(argc != 2) fatal_error("invalid number of arguments");
    int coord_port = validate_port(argv[1]);
    if(coord_port == -1) fatal_error("invalid coordinator port"); 

    if(initialize_conn(&lis, socket(AF_INET, SOCK_STREAM, 0)) < 0) fatal_perror("socket"); 
    struct sockaddr_in addr = make_addr(LOCAL_HOST, coord_port);
    if (bind(lis.fd, (struct sockaddr*)&addr, sizeof(addr)) == -1) fatal_perror("bind");
    if (listen(lis.fd, LISTEN_QUEUE_LENGTH) == -1) fatal_perror("listen");

    while(1){
        conn_t* cli = malloc(sizeof(*cli));
        if(!cli){
            perror("malloc");
            continue;
        }
        if(initialize_conn(cli, accept(lis.fd, NULL, NULL)) < 0){
            perror("accept");
            free(cli); 
            continue;
        }

        pthread_t tid;
        int err = pthread_create(&tid, NULL, connection_handler, cli); 
        if(err != 0){
            close(cli->fd);
            free(cli);
        }
        else{
            pthread_detach(tid); 
        }
    }
}