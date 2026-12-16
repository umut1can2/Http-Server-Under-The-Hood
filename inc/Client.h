#ifndef CLIENT_H
#define CLIENT_H

#include <stddef.h>
#include <sys/types.h>
#include "HttpRequest.h"

#define READ_BUFFER_SIZE 4096
#define WRITE_BUFFER_SIZE 4096

typedef enum {
    CLIENT_STATE_READING,
    CLIENT_STATE_WRITING_HEADER,
    CLIENT_STATE_WRITING_BODY,
    CLIENT_STATE_CLOSED
} ClientState;

typedef struct Client {
    int fd;
    ClientState state;

    /* read fasli */
    char read_buffer[READ_BUFFER_SIZE];
    size_t read_len;
    HttpRequest request;

    /* write fasli */
    char write_buffer[WRITE_BUFFER_SIZE];
    size_t write_len;
    size_t write_current;

    int file_fd;
} Client;

void client_init(Client* client, int fd);
void client_reset(Client* client);

void client_handle_write(Client* client);
void client_handle_read(Client* client, const char* www_dir);

#endif