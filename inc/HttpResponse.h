#ifndef HTTP_RESPONSE_H
#define HTTP_RESPONSE_H
#include "HttpRequest.h"

void http_response_send(int fd, const HttpRequest* req, const char *www_dir);
#endif
