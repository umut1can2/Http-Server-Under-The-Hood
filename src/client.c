#include "../inc/Client.h"
#include "../inc/HttpResponse.h"
#include <errno.h>
#include <string.h>
#include <unistd.h>

void client_init(Client* client, int fd)
{
    if(client == NULL) { return; }
    client->fd = fd;
    client->state = CLIENT_STATE_READING; /* her zaman olaya istegi okuyarak basliyoruz*/

    client->read_len = 0;
    client->write_len = 0;
    client->write_current = 0;

    client->file_fd = -1;

    memset(&client->request, 0, sizeof(client->request));
}

void client_reset(Client* client)
{
    if(client == NULL) { return; }
    if(client->fd >= 0) {
        close(client->fd);
        client->fd = -1;
    }

    if(client->file_fd >= 0){
        close(client->file_fd);
        client->file_fd = -1;
    }

    client->state = CLIENT_STATE_CLOSED;
    client->read_buffer[0] = (char)0;
    client->read_len = 0;
    client->write_len = 0;
    client->write_current = 0;
}
/*
 *  Client Response'u icin endpoint, write() burada yapiliyor.
 * */
void client_handle_write(Client* client){
    if(client == NULL || client->fd < 0){ return; }

    /* eger body asamasindaysak ve bufer bossa dosyadan okuyoruz */
    if(client->state == CLIENT_STATE_WRITING_BODY && client->write_current == client->write_len)
    {
        ssize_t n = read(client->file_fd, client->write_buffer, sizeof(client->write_buffer));
        if(n < 0) {
            if(errno == EINTR) { return; }
            client->state = CLIENT_STATE_CLOSED;
            return;
        }
        if(n == 0) {
            client->state = CLIENT_STATE_CLOSED;
            return;
        }

        client->write_len = (size_t)n;
        client->write_current = 0;
    }

    /* write_buffer da veri var ise */
    if(client->write_current < client->write_len){
        ssize_t n = write(  client->fd,
                            client->write_buffer + client->write_current,
                            client->write_len - client->write_current);

        if(n < 0){
            if(errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) { return; }
            client->state = CLIENT_STATE_CLOSED;
            return;
        }
        if(n == 0){
            client->state = CLIENT_STATE_CLOSED;
            return;
        }

        client->write_current += (size_t)n;
    }

    /* buffer yollandiysa state machine i guncelle */
    if(client->write_current == client->write_len){
        if(client->state == CLIENT_STATE_WRITING_HEADER){
            /* state-machine de header yollandiktan sonra eger body icin file belirtilmisse
             * state machine de body write a geciyoruz. Aksi halde baglanti closed duruma geciyor */
            if(client->file_fd >= 0) client->state = CLIENT_STATE_WRITING_BODY;
            else client->state = CLIENT_STATE_CLOSED;
        }
    }
}
/*
 * Client requestleri icin okuma yapan ?endpoint?
 *  gelen bilgileri 'http_request_parse' ile parse edip sonra
 *  client->request'e kaydediyor.
 * */
void
client_handle_read(Client* client, const char* www_dir){
    if(client == NULL || client->fd < 0){ return; }
    
    size_t empty_space = sizeof(client->read_buffer) - 1 - client->read_len;

    if(empty_space == 0){
        prepare_status_response(client, HTTP_BAD_REQUEST, "Bad Request", MIME_HTML, NULL, NULL, 0);
        return;
    }
    
    /* response'u socket buffer'indan kendi buffer alanimiza cekiyoruz */
    ssize_t n = read(client->fd, client->read_buffer + client->read_len, empty_space);

    if(n < 0){
        if(errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) { return; }
        client->state = CLIENT_STATE_CLOSED;
        return;
    }
    if(n == 0){
        client->state = CLIENT_STATE_CLOSED;
        return;
    }

    client->read_len += (size_t)n;
    client->read_buffer[client->read_len] = (char)0; /* overflow engeli */

    /* http bitirme \r\n\r\n kontrolu, read buffer'in en basindan itiaberen kontrol ediliyor.*/
    if(strstr(client->read_buffer, "\r\n\r\n") != NULL){
        if(http_request_parse(client->read_buffer, &client->request) < 0){
            prepare_status_response(client, HTTP_BAD_REQUEST, "BAD REQUEST", MIME_BIN, NULL, NULL, 0);
            return;
        }
        http_response_prepare(client, www_dir);
    }
}
