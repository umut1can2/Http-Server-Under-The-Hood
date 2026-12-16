#include "../inc/HttpResponse.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void
send_status_resp(int fd, int status_code, const char* status_text, const char* mime_type,
        const char* extra_header,const char* body, size_t body_length)
{
    
    if(body != NULL && body_length == 0){
        body_length = strlen(body);
    }

    char header[512];
    int header_len = snprintf(header, sizeof(header),
            "HTTP/1.1 %d %s\r\n"
            "Content-Type: %s\r\n"
            "%s"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n"
            "\r\n",
            status_code, status_text, mime_type,
            extra_header ? extra_header : "", body_length
            );
    
    /* buffer can be owerfloed, so we gonna check */
    if(header_len <0 || (size_t)header_len >= sizeof(header))
    {
        return;
    }

    write(fd, header, (size_t)header_len);

    if(body != NULL && body_length > 0)
    {    
        write(fd, body, body_length); 
    }
}



__attribute__((unused)) static inline void
send_400_bad_request(int fd)
{
    send_status_resp(fd, HTTP_BAD_REQUEST, "Bad Request", MIME_HTML, NULL, "<h3>Bad Request</h3>", 0);
}

__attribute__((unused)) static inline void
send_401_unauthorized(int fd)
{
    send_status_resp(fd, HTTP_UNAUTHORIZED, "Unauthorized", MIME_HTML, NULL, "<h3>Unauthorized</h3>", 0);
}


static inline void
send_403_forbidden(int fd)
{
    send_status_resp(fd, 403, "Forbidden", MIME_HTML, NULL,
                         "<h3>403 Forbidden</h3>", 0);
}

static inline void
send_404_not_found(int fd)
{
    send_status_resp(fd, 404, "Not Found", MIME_HTML, NULL,
                         "<h3>404 Not Found</h3>", 0);
}

static inline void
send_405_method_not_allowed(int fd)
{
    send_status_resp(fd, 405, "Method Not Allowed", MIME_HTML,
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
http_response_send(int fd, const HttpRequest *req, const char *www_dir)
{
    /* harici metodu engelle */
    if(req->method != HTTP_GET && req->method != HTTP_HEAD)
    {
        send_405_method_not_allowed(fd);
        return;
    }
    /* izin verilen  www disinda bir klasore erisimi engelle */
    if(req->path[0] != '/' || strstr(req->path, "..") != NULL)
    {
        send_403_forbidden(fd);
        return;
    }
    
    /* aldigimizdosyayi kendi acik klasorumuz uzerinde tekrar dogru path i olusturuyoruz */
    char path[2048];
    if(strcmp(req->path, "/") == 0){
        snprintf(path, sizeof(path), "%s/index.html", www_dir);
    }else{
        snprintf(path, sizeof(path), "%s%s", www_dir, req->path);
    }
    
    
    /* dosyanin varligini kontrol edip, okunulabilir olmasini kontrol ediyoruz.. */
    struct stat st;
    if(stat(path, &st) < 0 || !S_ISREG(st.st_mode))
    {
        send_404_not_found(fd);
        return;
    }
    
    FILE* fp = fopen(path, "rb");

    if(!fp)
    {
        send_403_forbidden(fd);
        return;
    }
    
    /* hicbir hata yoksa header olusturup dosyayi chunklar halinde gondermeye basliyoruz.*/
    
    send_status_resp(fd, HTTP_OK, "OK", get_mime_type(path), NULL, NULL, (size_t)st.st_size);

    if(req->method == HTTP_GET)
    {
        /* ramin sismemesi icin veriyi blok blok gonderiyoruz..*/
        char buffer[4096];
        size_t n;
        while((n = fread(buffer, 1, sizeof(buffer), fp)) > 0){
            write(fd, buffer, n);        
        }
    }

    fclose(fp);
}

