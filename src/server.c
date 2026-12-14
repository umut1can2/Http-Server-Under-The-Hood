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
#include "../inc/HttpRequest.h"
#include "../inc/HttpResponse.h"
#define SERVER_PORT 8080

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
        HttpRequest req = {0};
        http_request_parse(request, &req);
        http_request_print(&req);
        
        http_response_send(connfd, &req, "www");

        close(connfd);
    }

    return EXIT_SUCCESS;
}


