#ifndef HTTP_RESPONSE_H
#define HTTP_RESPONSE_H
#include "HttpRequest.h"

#define MIME_HTML "text/html; charset=utf-8"
#define MIME_BIN  "application/octet-stream"

typedef enum {
    HTTP_OK = 200,
    HTTP_BAD_REQUEST = 400,
    HTTP_UNAUTHORIZED = 401,
    HTTP_FORBIDDEN = 403,
    HTTP_NOT_FOUND = 404,
    HTTP_METHOD_NOT_ALLOWED = 405

} Http_Response_Status_Codes;

void http_response_send(int fd, const HttpRequest* req, const char *www_dir);
#endif
