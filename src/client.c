#include <sys/socket.h> 
#include <sys/stat.h> 
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>

#include "net_utils.h"

void upload(int sd, char* store_msg, const char* local_file, const char* remote_file, FILE* lf){
    char* tokens[10] = {NULL};
    int ctrl_end = strcspn(store_msg, "\n");
    tokenize_control_msg(store_msg, ctrl_end, tokens);

    
}

void put(in_port_t coord_port, const char* local_file, const char* remote_file, FILE* lf){
    // int sd = socket(AF_INET, SOCK_STREAM, 0);
    // struct sockaddr_in svr_addr = make_addr("127.0.0.1", coord_port);
    // if(connect(sd, (const struct sockaddr *)&svr_addr, sizeof(svr_addr)) == -1) custom_perror("connect");

    // struct stat st;
    // if(fstat(fileno(lf), &st) == -1) custom_perror("fstat");

    // char* put_msg = printf("PUT %s %ld\n", remote_file, st.st_size);
    // if(send(sd, put_msg, sizeof(put_msg), 0) == -1) custom_perror("send");

    // char* store_msg[512]; 
    // int received = recv_control_msg(sd, store_msg, sizeof(store_msg));
    // if(received <= 0) custom_error("recv_control_msg");
    char store_msg[] = "STORE 1 127.0.0.1 6001\n";
    upload(1, store_msg, local_file, remote_file, lf);
}

void get(in_port_t coord_port, const char* remote_file, const char* local_file, FILE* lf){

}

void list(in_port_t coord_port){

}

int main(int argc, char **argv){
    if(argc < 3) custom_error("Invalid number of arguments!");
    in_port_t coord_port = validate_port(argv[1]);
    if(coord_port == 0) custom_error("Coordinator port is invalid!"); 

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