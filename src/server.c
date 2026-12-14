#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <unistd.h>
#include <assert.h>
#include <strings.h>
#include <arpa/inet.h>

#define SERVER_PORT 8080

int read_http_requests(int fd, char* buffer, size_t buffer_size);
int
main(int argc, char* argv[])
{
    
    int listenfd, connfd;
    struct sockaddr_in servaddr, cliaddr;
    socklen_t clilen = 0;

    listenfd = socket(AF_INET, SOCK_STREAM, 0);
    assert(listenfd != -1);

    bzero(&servaddr, sizeof(servaddr));

    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
    servaddr.sin_port = htons(SERVER_PORT);

    int opt = 1;
    
    /* we don't want TIME_WAIT issue */
    setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    bind(listenfd, (struct sockaddr*)&servaddr, sizeof(servaddr));

    listen(listenfd,SOMAXCONN);
    
    char ip[128] = {0};
    char request[8192] = {0};
    for(;;){
        clilen = sizeof(cliaddr);
        connfd = accept(listenfd, (struct sockaddr*)&cliaddr , &clilen);
        printf("Bir baglanti kuruldu. Istemci[%s:%d]\n",
                inet_ntop(AF_INET, &cliaddr.sin_addr, ip, sizeof(ip)),
                ntohs(cliaddr.sin_port));
        read_http_requests(connfd, request, sizeof(request));
        printf("[ISTEK]:\n%s", request);

        const char *resp =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html; charset=utf-8\r\n"
            "Content-Length: 25\r\n"
            "Connection: close\r\n"
            "\r\n"
            "<h1>Calisiyor musun?</h1>";
        write(connfd, resp, strlen(resp));
        printf("Response yollandi");
        close(connfd);
    }

    return EXIT_SUCCESS;
}


int 
read_http_requests(int fd, char* buffer, size_t buffer_size){
    size_t total = 0;

    while(total < buffer_size - 1){
        ssize_t n = read(fd, buffer + total, (buffer_size - 1) - total);
        if(n < 0){
            perror("read error");
            return EXIT_FAILURE;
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
