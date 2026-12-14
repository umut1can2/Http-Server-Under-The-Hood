#include "../inc/HttpRequest.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int
http_request_parse(const char *raw, HttpRequest *req){
    char temp_buffer[8];
    if(sscanf(raw, "%7s %511s %15s", temp_buffer, req->path, req->version) != 3)
        return -1;
    
    if(strcmp(temp_buffer, "GET") == 0) { req->method = HTTP_GET; }
    else if(strcmp(temp_buffer, "POST") == 0) { req->method = HTTP_POST; }
    else if(strcmp(temp_buffer, "PUT") == 0) {req->method = HTTP_PUT; }
    else if(strcmp(temp_buffer, "HEAD") == 0) { req->method = HTTP_HEAD; }
    else { req->method = HTTP_UNKNOWN; }

    return 0;
}

void
http_request_print(const HttpRequest* req){
    printf("[HTTP_REQUEST OUTPUT]\n=============================\nMethod: ");
    switch(req->method){
        case HTTP_GET:
            printf("GET");
            break;
        case HTTP_POST:
            printf("POST");
            break;
        case HTTP_PUT:
            printf("PUT");
            break;
        case HTTP_HEAD:
            printf("HEAD");
            break;
        case HTTP_UNKNOWN:
            printf("UNKNOWN");
            break;
        default:
            break;
    }
    printf("\n");
    printf("Path: %s\n", req->path);
    printf("Version: %s\n", req->version);
    printf("=============================\n");
}


int 
read_http_requests(int fd, char* buffer, size_t buffer_size){
    size_t total = 0;

    while(total < buffer_size - 1){
        ssize_t n = read(fd, buffer + total, (buffer_size - 1) - total);
        if(n < 0){
            perror("read error");
            return 1;
        }
        if(n == 0){
            //hatali
            //break;
            return -1;
        }

        total += (size_t) n;
        buffer[total] = (char)0;
    
        if(strstr(buffer, "\r\n\r\n") != NULL){
            return 0;
        }
    }

    return -1;
}
