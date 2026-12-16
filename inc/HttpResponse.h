#ifndef HTTP_RESPONSE_H
#define HTTP_RESPONSE_H

#include <stddef.h>
#include "HttpRequest.h"

#define MIME_HTML "text/html; charset=utf-8"
#define MIME_BIN  "application/octet-stream"

struct Client;

typedef enum {
    HTTP_OK = 200,
    HTTP_BAD_REQUEST = 400,
    HTTP_UNAUTHORIZED = 401,
    HTTP_FORBIDDEN = 403,
    HTTP_NOT_FOUND = 404,
    HTTP_METHOD_NOT_ALLOWED = 405
} Http_Response_Status_Codes;

void http_response_prepare(struct Client* client, const char *www_dir);
void prepare_status_response(struct Client* client, int status_code, const char* status_text, const char* mime_type, const char *extra_header, const char* body, size_t body_length);

#endif