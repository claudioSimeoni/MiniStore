#include <sys/socket.h> 
#include <sys/stat.h> 
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>

#include "net_utils.h"

conn_t coord;
conn_t strg; 

void upload_file(FILE* lf){
    while(1){
        char* buf[4096];
        int tot_read = fread(buf, sizeof(buf), 1, lf); 
        if(send_all(&strg, buf, tot_read) == -1) custom_perror("send");
        if(tot_read < 4096) break; 
    }
}

void upload(char* store_msg, const char* local_file, const char* remote_file, FILE* lf, struct stat* st){
    // tokenization
    char* tokens[10] = {NULL};
    tokenize_control_msg(store_msg, tokens, 10);

    // error check
    if(strcmp(tokens[0], "STORE") != 0) custom_error("Expected control message: STORE!");
    if(tokens[4] != NULL) custom_error("The STORE control message has too many arguments!");
    int strg_port = validate_port(tokens[3]);
    if(strg_port == -1) custom_error("Storage port is invalid!"); 

    // connect
    strg.start = strg.end = 0;
    strg.fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in strg_addr = make_addr(tokens[3], strg_port);
    if(connect(strg.fd, (const struct sockaddr *)&strg_addr, sizeof(strg_addr)) == -1) custom_perror("connect");

    // send UPLOAD
    char* upload_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(upload_msg, sizeof(upload_msg), "UPLOAD %s %ld\n", remote_file, st->st_size);
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid UPLOAD msg!"); 
    if(send_all(strg.fd, upload_msg, sizeof(upload_msg)) == -1) custom_error("send_all");

    // recv READY
    char* ready_msg[MAX_CTRL_MSG + 1]; 
    if(recv_control_msg(&strg, ready_msg) <= 0) custom_error("recv_control_msg");
    if(strcmp(ready_msg, "READY\n") != 0) custom_error("Expected control message: READY!");
    
    upload_file(lf);
}

void put(const char* local_file, const char* remote_file){
    FILE *lf = fopen(local_file, "rb"); 
    if(!lf) custom_error("local_file couldn't be opened!"); 
    if(validate_remote_name(remote_file) == -1) custom_error("remote_file is invalid!"); 

    // checking file dimension
    struct stat st;
    if(fstat(fileno(lf), &st) == -1) custom_perror("fstat");
    if(st.st_size > 10458760 || st.st_size < 0) custom_error("File size must be between 0B and 10MB!"); 

    // send PUT
    char put_msg[MAX_CTRL_MSG + 1];
    int n = snprintf(put_msg, sizeof(put_msg), "PUT %s %ld\n", remote_file, st.st_size);
    if(n < 0 || n > MAX_CTRL_MSG) custom_error("Invalid PUT msg!");
    if(send_all(&coord, put_msg, strlen(put_msg)) == -1) custom_error("send_all");

    // recv STORE
    char store_msg[513]; 
    if(recv_control_msg(&coord, store_msg) <= 0) custom_error("recv_control_msg");
    upload(store_msg, local_file, remote_file, lf, &st);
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
    coord.start = coord.end = 0;
    coord.fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in coord_addr = make_addr("127.0.0.1", coord_port);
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