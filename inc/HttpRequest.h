#ifndef HTTP_REQUEST_H
#define HTTP_REQUEST_H
#include <stddef.h>

typedef enum {
    HTTP_GET = 0,
    HTTP_POST,
    HTTP_PUT,
    HTTP_HEAD,
    HTTP_UNKNOWN
} eHttpMethod;


typedef struct {
    eHttpMethod method;
    char path[512];
    char version[16];
} HttpRequest;
int read_http_requests(int fd, char* buffer, size_t buffer_size);
int http_request_parse(const char* raw, HttpRequest *req);
void http_request_print(const HttpRequest* req);
#endif

