#include "../inc/HttpResponse.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../inc/Client.h"
#include <fcntl.h>

/**
 * Yanit basligini formatlar ve write_buffer alanina yazar, bu yonden kolaylik sagliyor.
 * Kucuk hatalar icin(404....) kisa bodyler ile write_buffer alanina yazabilir.
 * Body yollanma islemleri -> /src/client.c->client_handle_write ile yapilamli
 * aksi taktirde boyut kontrolu ile client closed moda sokulup return edilir.
 */
void
prepare_status_response(Client* client, int status_code, const char* status_text,
                                    const char* mime_type, const char *extra_header,
                                    const char* body, size_t body_length)
{
    if(body != NULL && body_length ==0){
        body_length = strlen(body);
    }
    
    /* header'i write_buffer alanina yaziyor. */
    int n = snprintf(client->write_buffer, sizeof(client->write_buffer),
            "HTTP/1.1 %d %s\r\n"
            "Content-type: %s\r\n"
            "%s"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n"
            "\r\n"
            "%s",
            status_code, status_text,
            mime_type ? mime_type : MIME_BIN,
            extra_header ? extra_header : "",
            body_length,
            body ? body : ""
            );

    if(n < 0 || (size_t)n>= sizeof(client->write_buffer)){
        client->state = CLIENT_STATE_CLOSED;
        return;
    }

    client->write_len = n;
    client->write_current = 0;
    client->file_fd = -1;
    client->state = CLIENT_STATE_WRITING_HEADER; /* Client'i HEADER yazma moduna sokuyoruz. */
}


__attribute__((unused)) static inline void
prepare_400_bad_request(Client* c)
{
    prepare_status_response(c, HTTP_BAD_REQUEST, "Bad Request", MIME_HTML, NULL, "<h3>Bad Request</h3>", 0);
}

__attribute__((unused)) static inline void
prepare_401_unauthorized(Client* c)
{
    prepare_status_response(c, HTTP_UNAUTHORIZED, "Unauthorized", MIME_HTML, NULL, "<h3>Unauthorized</h3>", 0);
}


static inline void
prepare_403_forbidden(Client* c)
{
    prepare_status_response(c, 403, "Forbidden", MIME_HTML, NULL,
                         "<h3>403 Forbidden</h3>", 0);
}

static inline void
prepare_404_not_found(Client* c)
{
    prepare_status_response(c, 404, "Not Found", MIME_HTML, NULL,
                         "<h3>404 Not Found</h3>", 0);
}

static inline void
prepare_405_method_not_allowed(Client* c)
{
    prepare_status_response(c, 405, "Method Not Allowed", MIME_HTML,
                         "Allow: GET, HEAD\r\n",
                         "<h3>405 Method Not Allowed</h3>", 0);
}


/* strrchr ile dosyanin sonundaki '.' tespit edip, dosyanin tipini ogrenip
 * ilgili mime-type a donusturume islemi
 * */
static const char*
get_mime_type(const char* path)
{
    const char* e = strrchr(path, '.');
    if(!e) return "application/octet-stream";
    if(strcmp(e, ".html") == 0) return "text/html; charset=utf-8";
    if(strcmp(e, ".css") == 0) return "text/css; charset=utf-8";
    if(strcmp(e, ".js") == 0) return "application/javascript; charset=utf-8";
    if(strcmp(e, ".png") == 0) return "image/png";
    if(strcmp(e, ".jpg") == 0 || strcmp(e, ".jpeg") == 0) return "image/jpeg";
    if(strcmp(e, ".ico") == 0) return "image/x-icon";
    return "application/octet-stream";
}

void
http_response_prepare(Client* client, const char *www_dir)
{
    /* metod kontrolu get ve head 
     * web sayfasi statik oldugu icin RCF dokumanlarinda belirtildigi gibi.
     * sadece get ve head metodlarina izin verilior
     * */
    if(client->request.method != HTTP_GET && client->request.method != HTTP_HEAD){
        prepare_405_method_not_allowed(client);
        return;
    }

    /* yasakli path(../) gibi erisimleri engelle */
    if(client->request.path[0] != '/' || strstr(client->request.path, "..") != NULL){
        prepare_403_forbidden(client);
        return;
    }

    /* request ile gelen istek dosyanin 'path' string'inin olusturulmasi */
    char path[1024];
    if(strcmp(client->request.path, "/") == 0){
        /* '/' icin kok dosyaya yolla */ 
        snprintf(path, sizeof(path), "%s/index.html", www_dir);
    }else{
        snprintf(path, sizeof(path), "%s%s", www_dir, client->request.path);
    }

    /* request ile istenilen dosyanin ilgili 'dir' altinda mevcut olip olmadiginin kontrolu */
    struct stat st;
    if(stat(path, &st) < 0 || !S_ISREG(st.st_mode)){
        prepare_404_not_found(client);
        return;
    }

    /* dosyanin acilmasi -> O_RDONLY ile minimum izin */
    int file_fd = open(path, O_RDONLY);
    if(file_fd < 0) {
        prepare_403_forbidden(client);
    }
    
    /* client'a gerekli bilgilerin doldurulup state machine de bir adim ileri gidilmesi */
    prepare_status_response(client, HTTP_OK, "OK", get_mime_type(path),
                            NULL, NULL, (size_t)st.st_size);

    /* prepare_status_response sonrasi overflow kontrlu */
    if(client->state == CLIENT_STATE_CLOSED){
        close(file_fd);
        return;
    }

    /* sadece get istegi ile body yollanacak eger istek head ise body gonderilmeyecek. */
    if(client->request.method == HTTP_GET){
        client->file_fd = file_fd;
    }else{
        close(file_fd);
        client->file_fd = -1;
    }
}

