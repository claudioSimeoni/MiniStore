#include <sys/socket.h> 
#include <sys/stat.h> 
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "net_utils.h"

conn_t coord;
conn_t strg; 

// TODO: close all the fd / sd 

void upload(char* store_msg, const char* remote_file, FILE* lf, struct stat* st){
    // tokenization
    char* tokens[MAX_TOKENS] = {NULL};
    tokenize_control_msg(store_msg, tokens, MAX_TOKENS);

    // error check
    if(strcmp(tokens[0], "STORE") != 0) custom_error("Expected control message: STORE!");
    if(tokens[4] != NULL) custom_error("The STORE control message has too many arguments!");
    int strg_port = validate_port(tokens[3]);
    if(strg_port == -1) custom_error("Storage port is invalid!"); 

    // connect
    initialize_conn(&strg, socket(AF_INET, SOCK_STREAM, 0));
    struct sockaddr_in strg_addr = make_addr(tokens[2], strg_port);
    if(connect(strg.fd, (const struct sockaddr *)&strg_addr, sizeof(strg_addr)) == -1) custom_perror("connect");

    // send UPLOAD
    char upload_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(upload_msg, sizeof(upload_msg), "UPLOAD %s %ld\n", remote_file, st->st_size);
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid UPLOAD msg!"); 
    if(send_all(&strg, upload_msg, strlen(upload_msg)) == -1) custom_error("send_all");

    // recv READY
    char ready_msg[MAX_CTRL_MSG + 1]; 
    if(recv_control_msg(&strg, ready_msg) <= 0) custom_error("recv_control_msg");
    if(strcmp(ready_msg, "READY\n") != 0) custom_error("Expected control message: READY!");

    // uploading file
    if(send_file(&strg, lf, st->st_size) == -1) custom_error("File could not be sent!");

    char stored_msg[MAX_CTRL_MSG + 1]; 
    if(recv_control_msg(&strg, stored_msg) <= 0) custom_error("recv_control_msg");

    char expected_msg[MAX_CTRL_MSG + 1]; 
    snprintf(expected_msg, sizeof(expected_msg), "STORED %s %ld\n", remote_file, st->st_size);
    if(strcmp(stored_msg, expected_msg) != 0) custom_error("Expected STORAGE message invalid!");
    if(close(strg.fd) == -1) custom_perror("close");
}

void put(const char* local_file, const char* remote_file){
    FILE *lf = fopen(local_file, "rb"); 
    if(!lf) custom_error("local_file couldn't be opened!"); 
    if(validate_remote_name(remote_file) == -1) custom_error("remote_file is invalid!"); 

    // checking file dimension
    struct stat st;
    if(fstat(fileno(lf), &st) == -1) custom_perror("fstat");
    if(st.st_size > MAX_FILE_SIZE || st.st_size < 0) custom_error("File size must be between 0B and 10MB!"); 

    // send PUT
    char put_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(put_msg, sizeof(put_msg), "PUT %s %ld\n", remote_file, st.st_size);
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid PUT msg!");
    if(send_all(&coord, put_msg, strlen(put_msg)) == -1) custom_error("send_all");

    // recv STORE
    char store_msg[MAX_CTRL_MSG + 1]; 
    if(recv_control_msg(&coord, store_msg) <= 0) custom_error("recv_control_msg");
    if(close(coord.fd) == -1) custom_perror("close");

    upload(store_msg, remote_file, lf, &st);
    if(fclose(lf) == -1) custom_perror("fclose");
}

void get(in_port_t coord_port, const char* remote_file, const char* local_file, FILE* lf){

}

void list(in_port_t coord_port){

}

int main(int argc, char **argv){
    if(argc != 5 && argc != 3) custom_error("Invalid number of arguments!");
    int coord_port = validate_port(argv[1]);
    if(coord_port == -1) custom_error("Coordinator port is invalid!"); 

    // connect
    initialize_conn(&coord, socket(AF_INET, SOCK_STREAM, 0));
    struct sockaddr_in coord_addr = make_addr(LOCAL_HOST, coord_port);
    if(connect(coord.fd, (const struct sockaddr *)&coord_addr, sizeof(coord_addr)) == -1) custom_perror("connect");

    if(strcmp(argv[2], "put") == 0){
        if(argc != 5) custom_error("Invalid number of arguments!");
        put(argv[3], argv[4]); 
    }
    else if(strcmp(argv[2], "get") == 0){

    }
    else if(strcmp(argv[2], "list") == 0){

    }
    else{
        custom_error("Invalid control operation!");
    }
}