#include <sys/socket.h> 
#include <sys/stat.h> 
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>

#include "net_utils.h"


void upload_file(int st_desc, FILE* lf){
    while(1){
        char* buf[4096];
        int tot_read = fread(buf, sizeof(buf), 1, lf); 
        if(send_all(st_desc, buf, sizeof(buf)) == -1) custom_perror("send");
        if(tot_read < 4096) break; 
    }
}


void upload(int coord_desc, char* store_msg, const char* local_file, const char* remote_file, FILE* lf, struct stat* st){
    // tokenization
    char* tokens[10] = {NULL};
    int ctrl_end = strcspn(store_msg, "\n");
    tokenize_control_msg(store_msg, ctrl_end, tokens);

    // error check
    if(strcmp(tokens[0], "STORE") != 0) custom_error("Expected control message: STORE!");
    if(tokens[4] != NULL) custom_error("The STORE control message has too many arguments!");
    int st_port = validate_port(tokens[3]);
    if(st_port == -1) custom_error("Storage port is invalid!"); 

    // connect
    int st_desc = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in st_addr = make_addr(tokens[3], st_port);
    if(connect(coord_desc, (const struct sockaddr *)&st_addr, sizeof(st_addr)) == -1) custom_perror("connect");

    // send UPLOAD
    char* upload_msg[513];
    int n = snprintf(upload_msg, sizeof(upload_msg), "UPLOAD %s %ld\n", remote_file, st->st_size);
    if(n < 0 || n > sizeof(upload_msg)) custom_error("Invalid UPLOAD msg!"); 
    if(send_all(coord_desc, upload_msg, sizeof(upload_msg)) == -1) custom_perror("send_all");

    // recv READY
    char* ready_msg[7]; 
    int received = recv_control_msg(st_desc, ready_msg, sizeof(ready_msg));
    if(received <= 0) custom_error("recv_control_msg");
    ready_msg[6] = '\0';
    if(strcmp(ready_msg, "READY\n") != 0) custom_error("Expected control message: READY!");
    
    upload_file(st_desc, lf);
}

void put(in_port_t coord_port, const char* local_file, const char* remote_file, FILE* lf){
    // connect
    int coord_desc = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in coord_addr = make_addr("127.0.0.1", coord_port);
    if(connect(coord_desc, (const struct sockaddr *)&coord_addr, sizeof(coord_addr)) == -1) custom_perror("connect");

    // send PUT
    struct stat st;
    if(fstat(fileno(lf), &st) == -1) custom_perror("fstat");
    char* put_msg[513];
    int n = snprintf(put_msg, sizeof(put_msg), "PUT %s %ld\n", remote_file, st.st_size);
    if(n < 0 || n > sizeof(put_msg)) custom_error("Invalid PUT msg!");
    if(send_all(coord_desc, put_msg, sizeof(put_msg)) == -1) custom_perror("send_all");

    // recv STORE
    char* store_msg[512]; 
    int received = recv_control_msg(coord_desc, store_msg, sizeof(store_msg));
    if(received <= 0) custom_error("recv_control_msg");
    upload(coord_desc, store_msg, local_file, remote_file, lf, &st);
}

void get(in_port_t coord_port, const char* remote_file, const char* local_file, FILE* lf){

}

void list(in_port_t coord_port){

}

int main(int argc, char **argv){
    if(argc < 3) custom_error("Invalid number of arguments!");
    int coord_port = validate_port(argv[1]);
    if(coord_port == -1) custom_error("Coordinator port is invalid!"); 

    if(strcmp(argv[2], "put") == 0){
        if(argc != 5) custom_error("Invalid number of arguments!");

        FILE *f = fopen(argv[3], "rb"); 
        if(!f) custom_error("local_file couldn't be opened!"); 
        if(validate_remote_name(argv[4]) == -1) custom_error("remote_file is invalid!"); 

        put(coord_port, argv[3], argv[4], f); 
    }
    else if(strcmp(argv[2], "get") == 0){
        if(argc != 5) custom_error("Invalid number of arguments!");

        if(validate_remote_name(argv[3]) == -1) custom_error("remote_file is invalid!"); 
        FILE *f = fopen(argv[4], "wb"); 
        if(!f) custom_error("local_file couldn't be opened!"); 

        get(coord_port, argv[3], argv[4], f); 
    }
    else if(strcmp(argv[2], "list") == 0){
        if(argc != 3) custom_error("Invalid number of arguments!");
        list(coord_port);
    }
    else{
        custom_error("Invalid control operation!");
    }
}