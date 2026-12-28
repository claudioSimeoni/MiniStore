#include <sys/socket.h> 
#include <sys/stat.h> 
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "net_utils.h"

typedef struct{
    char* local_file;
    char* remote_name;
} stored_file;

typedef struct{
    int storage_id;
    in_port_t storage_port;
    int active;
    int file_ptr;
    stored_file files[1024];
} storage;

storage stgs[10];
int next_id = 0;

char* dir[100]; 
int port; 


void register_storage(int conn_desc, char** tokens){
    if(tokens[2] != NULL) custom_error("The REGISTER control message has too many arguments!");
    int st_port = validate_port(tokens[1]);
    if(st_port == -1) custom_error("Storage port is invalid!"); 

    stgs[next_id].storage_id = next_id;
    stgs[next_id].storage_port = st_port;
    stgs[next_id].file_ptr = 0; 
    stgs[next_id].active = 1;
    
    char* registered_msg[513];
    int n = snprintf(registered_msg, sizeof(registered_msg), "REGISTERED %d\n", next_id);
    if(n < 0 || n > sizeof(registered_msg)) custom_error("Invalid REGISTERED msg!");
    if(send_all(conn_desc, registered_msg, sizeof(registered_msg)) == -1) custom_perror("send_all");
    next_id++;
}

void ack(int conn_desc, char* stored_msg, int st_id){
    // tokenization
    char* tokens[10] = {NULL};
    int stored_end = strcspn(stored_msg, "\n");
    tokenize_control_msg(stored_msg, stored_end, tokens);

    if(tokens[3] != NULL) custom_error("The STORED control message has too many arguments!");
    if(validate_remote_name(tokens[2]) == -1) custom_error("remote_file is invalid!"); 

    stgs[st_id].files[stgs[st_id].file_ptr].local_file = tokens[1];
    stgs[st_id].files[stgs[st_id].file_ptr].remote_name = tokens[2];
    stgs[st_id].file_ptr++; 
    
    char* ack_msg[513];
    int n = snprintf(ack_msg, sizeof(ack_msg), "ACK\n");
    if(n < 0 || n > sizeof(ack_msg)) custom_error("Invalid ACK msg!");
    if(send_all(conn_desc, ack_msg, sizeof(ack_msg)) == -1) custom_perror("send_all");
}

void store(int conn_desc, char** tokens){
    if(tokens[3] != NULL) custom_error("The PUT control message has too many arguments!");
    if(validate_remote_name(tokens[2]) == -1) custom_error("remote_file is invalid!"); 

    for(int i=0; i<next_id; i++){
        if(stgs[i].active){
            char* store_msg[513];
            int n = snprintf(store_msg, sizeof(store_msg), "STORE %d 127.0.0.1 %d\n", stgs[i].storage_id, stgs[i].storage_port);
            if(n < 0 || n > sizeof(store_msg)) custom_error("Invalid STORE msg!");
            if(send_all(conn_desc, store_msg, sizeof(store_msg)) == -1) custom_perror("send_all");

            char* stored_msg[512]; 
            int received = recv_control_msg(conn_desc, stored_msg, sizeof(stored_msg));
            if(received <= 0) custom_error("recv_control_msg");
        
            ack(conn_desc, stored_msg, i);
            return; 
        }
    }

    exit(1);
}



void* connection_handler(void* arg){
    int conn_desc = *(int *)arg;

    char* ctrl_msg[512]; 
    int received = recv_control_msg(conn_desc, ctrl_msg, sizeof(ctrl_msg));
    if(received <= 0) custom_error("recv_control_msg");
 
    // tokenization
    char* tokens[10] = {NULL};
    int ctrl_end = strcspn(ctrl_msg, "\n");
    tokenize_control_msg(ctrl_msg, ctrl_end, tokens);

    if(!tokens[0]) custom_error("Missing first argument in control message!");
    if(strcmp(tokens[0], "REGISTER") == 0){
        register_storage(conn_desc, tokens);
    }
    else if(strcmp(tokens[0], "PUT") == 0){
        store(conn_desc, tokens);
    }
}




int main(int argc, char **argv){
    if(argc != 4) custom_error("Invalid number of arguments!");
    int coord_port = validate_port(argv[1]);
    if(coord_port == -1) custom_error("Coordinator port is invalid!"); 

    // TODO: maybe check the dir
    strcpy(dir, argv[3]);
    port = validate_port(argv[2]); 
    if(port == -1) custom_error("Storage port is invalid!"); 

    int st_desc = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in st_addr = make_addr("127.0.0.1", port);
    if(listen(st_desc, 10) == -1) custom_perror("listen");

    int coord_desc = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in coord_addr = make_addr("127.0.0.1", coord_port);
    if(listen(coord_desc, 10) == -1) custom_perror("listen");
    connect(coord_desc, (const struct sockaddr*)&coord_addr, sizeof(coord_addr));



    
    while(1){
        int conn_desc = accept(lis_desc, NULL, NULL);

        int *arg = malloc(sizeof(*arg));
        *arg = conn_desc; 
        pthread_t tid;
        int err = pthread_create(&tid, NULL, connection_handler, arg); 

        if(err != 0){
            free(arg);
            close(conn_desc);
        }
        else{
            pthread_detach(tid); 
        }
    }
}