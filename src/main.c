#include "../inc/Server.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    int port = 8080;
    const char *www_dir = "./www";

    if (argc >= 2) {
        port = atoi(argv[1]);
        if (port <= 0 || port > 65535) {
            fprintf(stderr, "gecersiz port: %s\n", argv[1]);
            return 1;
        }
    }
    
    /* www farkli bir konumda veya isimde olabilir.*/
    if ( argc >= 3 ) {
        www_dir = argv[2];
    }
    


    server_run(port, www_dir);
    return 0;
}
